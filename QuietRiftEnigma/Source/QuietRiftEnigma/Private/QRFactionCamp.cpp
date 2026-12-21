#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRLeaderComponent.h"
#include "QRFactionComponent.h"
#include "QRNPCActor.h"
#include "QRRaidPartyAI.h"
#include "QRRaidRules.h"
#include "QRCivilianReactionComponent.h"
#include "QRNPCMovement.h"
#include "QRGameMode.h"
#include "NavigationInvokerComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"


AQRFactionCamp::AQRFactionCamp()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	AreaSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AreaSphere"));
	SetRootComponent(AreaSphere);
	AreaSphere->InitSphereRadius(800.0f);
	AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	AreaSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	AreaSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	CampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CampMesh"));
	CampMesh->SetupAttachment(AreaSphere);
	CampMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Visible default — camps rendered as nothing (invisible sphere with
	// a sim ticking inside it).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultOutpost(
		TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_ForwardPost"));
	if (DefaultOutpost.Succeeded())
	{
		CampMesh->SetStaticMesh(DefaultOutpost.Object);
		const float MaxExtent = DefaultOutpost.Object->GetBounds().BoxExtent.GetMax();
		if (MaxExtent > 1.0f)
		{
			CampMesh->SetRelativeScale3D(FVector(800.0f / MaxExtent)); // ~16 m outpost
		}
	}

	Sim     = CreateDefaultSubobject<UQRCampSimComponent>(TEXT("Sim"));
	Leader  = CreateDefaultSubobject<UQRLeaderComponent>(TEXT("Leader"));
	Faction = CreateDefaultSubobject<UQRFactionComponent>(TEXT("Faction"));

	RaiderClass = AQRNPCActor::StaticClass();
	DisplayName = FText::FromString(TEXT("Enemy Camp"));
}


void AQRFactionCamp::BeginPlay()
{
	Super::BeginPlay();
	if (Sim)
	{
		Sim->OnRaidLaunched.AddDynamic(this, &AQRFactionCamp::HandleRaidLaunched);
		Sim->OnRaidArrived.AddDynamic(this, &AQRFactionCamp::HandleRaidArrived);
		Sim->OnRaidEnded.AddDynamic(this, &AQRFactionCamp::HandleRaidEnded);
	}
}


void AQRFactionCamp::HandleRaidLaunched(FQRRaidPlan Plan)
{
	if (!HasAuthority()) return;
	// A zero-length march (the QRForceRaid cheat) arrives next tick and
	// gets the arrival alert instead.
	if (Plan.TravelHours < 0.05f) return;

	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	FVector Anchor;
	if (!GM || !GM->GetColonyAnchor(Anchor)) return;
	// Only raids aimed at the colony are the player's business (inter-
	// camp raids are off by default but stay a designer option).
	if (FVector::DistSquared2D(Anchor, Plan.TargetLocation) > FMath::Square(50000.0f)) return;

	GM->BroadcastColonyAlert(FText::Format(
		NSLOCTEXT("QR", "RaidLaunched", "Scouts: {0} raiders left {1}. They could reach the colony in about {2} hour(s)."),
		FText::AsNumber(Plan.PartySize), DisplayName,
		FText::AsNumber(FMath::Max(1, FMath::RoundToInt(Plan.TravelHours)))));
}


FVector AQRFactionCamp::GroundAt(const FVector& XY, float FallbackZ) const
{
	FVector P(XY.X, XY.Y, FallbackZ);
	UWorld* W = GetWorld();
	if (!W) return P;
	FHitResult Hit;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRRaidStageGround), false, this);
	if (W->LineTraceSingleByObjectType(Hit, FVector(XY.X, XY.Y, FallbackZ + 200000.0f),
		FVector(XY.X, XY.Y, FallbackZ - 200000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), QP))
	{
		P.Z = Hit.ImpactPoint.Z;
	}
	return P;
}


void AQRFactionCamp::HandleRaidArrived(FQRRaidPlan Plan)
{
	if (!HasAuthority()) return;
	UWorld* W = GetWorld();
	if (!W || !RaiderClass)
	{
		// The sim already moved the party into DeployedMilitary; soldiers
		// that never spawn must come straight back or they leak for good.
		if (Sim)
		{
			for (int32 i = 0; i < Plan.PartySize; ++i) Sim->ReturnUnreportedRaider();
		}
		return;
	}

	// Ring radius around the camp mesh (M6): the old 250 cm ring sat
	// inside the ~16 m outpost, so raiders spawned on its roof.
	float MeshRadius = 250.0f;
	if (CampMesh && CampMesh->GetStaticMesh())
	{
		MeshRadius = FMath::Max(MeshRadius, CampMesh->Bounds.BoxExtent.Size2D());
	}

	// Staging point (S4-P4): the march is abstract, so the party appears
	// RaidStagingDistanceCm out from the target on the camp's side and
	// walks the last stretch. Raiders retreat to it and report home from
	// there. A camp nearer than that uses its own door.
	const FVector Origin = Plan.OriginLocation;
	FVector Dir = (Origin - Plan.TargetLocation).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = FVector::ForwardVector;
	const bool bFromDoor =
		FVector::Dist2D(Origin, Plan.TargetLocation) <= RaidStagingDistanceCm + MeshRadius;
	const FVector Stage = bFromDoor
		? Origin
		: GroundAt(Plan.TargetLocation + Dir * RaidStagingDistanceCm, Plan.TargetLocation.Z);
	const float RingRadius = bFromDoor ? MeshRadius + 150.0f : 300.0f;

	int32 Spawned = 0;
	for (int32 i = 0; i < Plan.PartySize; ++i)
	{
		const float Angle = (i / static_cast<float>(FMath::Max(1, Plan.PartySize))) * 2.0f * PI;
		const FVector Offset(FMath::Cos(Angle) * RingRadius, FMath::Sin(Angle) * RingRadius, 0.0f);
		// Each ring point finds its own ground: 300 m from the colony the
		// terrain can sit far above or below the target's height.
		const FVector At = GroundAt(Stage + Offset, Stage.Z) + FVector(0.0f, 0.0f, 120.0f);

		// Deferred so the raider kit is set before BeginPlay dresses it.
		const FTransform SpawnXf(FRotator(0.0f, (-Dir).Rotation().Yaw, 0.0f), At);
		AQRNPCActor* Raider = W->SpawnActorDeferred<AQRNPCActor>(RaiderClass, SpawnXf, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Raider)
		{
			if (Sim) Sim->ReturnUnreportedRaider();
			continue;
		}
		// The hostile tell (2026-12-18): the full dark kit -- vest,
		// pouches, holster, cap -- where villagers wear shirts and jeans.
		// Still on the mannequin, it falls back to the red tint.
		FQRNPCAppearance Look;
		Look.Preset   = QRAppearance::SurvivorPreset();
		Look.BodyType = EQRBodyType::Masculine;
		Look.Uniform  = EQRNPCUniform::Raider;
		Look.Seed     = QRAppearance::SeedForName(FString::Printf(TEXT("raider-%d-%d-%s"),
			Plan.RaidSerial, i, *Plan.SourceCampId.ToString()));
		Raider->SetAppearance(Look);
		Raider->FinishSpawning(SpawnXf);
		++Spawned;

		FQRNPCMovement::SnapToGround(Raider, this);

		// A marching party dragged three 50/65 m nav-generation bubbles
		// across kilometres of terrain it never paths on (the raid FSM
		// moves without nav) -- the invoker load slice 3 tied to freezes.
		if (Raider->NavInvoker) Raider->NavInvoker->Deactivate();
		// Raiders don't run the villager reaction (S4-P10).
		if (Raider->Reaction) Raider->Reaction->SetComponentTickEnabled(false);

		// Attach raid AI dynamically.
		UQRRaidPartyAI* AI = NewObject<UQRRaidPartyAI>(Raider);
		AI->TargetLocation     = Plan.TargetLocation;
		AI->CampOrigin         = Stage;
		AI->SourceCampId       = Plan.SourceCampId;
		AI->SourceCamp         = this;
		AI->RaidSerial         = Plan.RaidSerial;
		// The first raider of a big enough party is the camp's leader.
		if (!bLeaderInField && QRRaidRules::LeaderMarches(bLeaderAlive, Plan.PartySize, LeaderMarchPartySize))
		{
			bLeaderInField  = true;
			AI->bCampLeader = true;
			Raider->DisplayName = FText::Format(
				NSLOCTEXT("QR", "CampLeaderName", "Leader of {0}"), DisplayName);
		}
		AI->HomeArriveRadiusCm = RingRadius + 200.0f;
		AI->RegisterComponent();
		AI->ApplyExperienceTier(Plan.Experience);
	}

	// Open the party's tally before anyone can report: its last raider's
	// death or return is what ends the raid (HandleRaidEnded).
	if (Sim) Sim->NoteRaidFielded(Plan.RaidSerial, Spawned);

	if (Spawned > 0)
	{
		if (AQRGameMode* GM = W->GetAuthGameMode<AQRGameMode>())
		{
			GM->BroadcastColonyAlert(FText::Format(
				NSLOCTEXT("QR", "RaidArrived", "Raid! {0} raiders from {1} are closing on the colony."),
				FText::AsNumber(Spawned), DisplayName));
		}
	}
}


void AQRFactionCamp::OnLeaderDied()
{
	if (!bLeaderAlive) return;
	bLeaderAlive = false;
	if (Sim)
	{
		// Drop fallback leadership so subsequent raids are reckless.
		Sim->FallbackLeadership = 0.0f;
		// Knock hostility down — leaderless camps fragment internally
		// before resuming aggression.
		Sim->ModifyHostility(-0.20f);
	}
	if (Leader)
	{
		Leader->LeadershipAptitude = 0.0f;
	}
	UE_LOG(LogTemp, Log, TEXT("[AQRFactionCamp %s] leader died — camp regresses"),
		*GetName());
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		GM->BroadcastColonyAlert(FText::Format(
			NSLOCTEXT("QR", "CampLeaderDead", "The leader of {0} is dead. Their raids will be rash from now on."),
			DisplayName));
	}
}


void AQRFactionCamp::RestoreLeaderDead()
{
	bLeaderAlive   = false;
	bLeaderInField = false;
	if (Sim) Sim->FallbackLeadership = 0.0f;
	if (Leader) Leader->LeadershipAptitude = 0.0f;
}


void AQRFactionCamp::HandleRaidEnded(int32 RaidSerial, bool bDefeated, int32 Survivors)
{
	if (!HasAuthority()) return;
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM) return;
	GM->BroadcastColonyAlert(bDefeated
		? FText::Format(NSLOCTEXT("QR", "RaidWiped", "The raid from {0} is wiped out. They will think twice before the next."),
			DisplayName)
		: FText::Format(NSLOCTEXT("QR", "RaidWithdrew", "The raid is over: {0} raider(s) made it back to {1}."),
			FText::AsNumber(Survivors), DisplayName));
}
