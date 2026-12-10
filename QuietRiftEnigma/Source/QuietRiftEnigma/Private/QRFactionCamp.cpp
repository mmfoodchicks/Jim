#include "QRFactionCamp.h"
#include "QRCampSimComponent.h"
#include "QRLeaderComponent.h"
#include "QRFactionComponent.h"
#include "QRNPCActor.h"
#include "QRRaidPartyAI.h"
#include "QRCivilianReactionComponent.h"
#include "QRNPCMovement.h"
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
	}
}


void AQRFactionCamp::HandleRaidLaunched(FQRRaidPlan Plan)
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

	const FVector Origin = Plan.OriginLocation;

	// Spawn ring OUTSIDE the camp mesh (M6): the old 250 cm ring sat
	// inside the ~16 m outpost, so raiders spawned on its roof, and a
	// swept mover starting inside it could never leave. Home on retreat
	// is just outside the same ring.
	float MeshRadius = 250.0f;
	if (CampMesh && CampMesh->GetStaticMesh())
	{
		MeshRadius = FMath::Max(MeshRadius, CampMesh->Bounds.BoxExtent.Size2D());
	}
	const float RingRadius = MeshRadius + 150.0f;

	// Spawn the party in a ring around the camp so they don't pile on
	// top of each other. Each gets its own UQRRaidPartyAI.
	for (int32 i = 0; i < Plan.PartySize; ++i)
	{
		const float Angle = (i / static_cast<float>(FMath::Max(1, Plan.PartySize))) * 2.0f * PI;
		const FVector Offset(FMath::Cos(Angle) * RingRadius, FMath::Sin(Angle) * RingRadius, 0.0f);

		FActorSpawnParameters SP;
		SP.Owner = this;
		SP.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		AQRNPCActor* Raider = W->SpawnActor<AQRNPCActor>(RaiderClass,
			Origin + Offset, FRotator::ZeroRotator, SP);
		if (!Raider)
		{
			if (Sim) Sim->ReturnUnreportedRaider();
			continue;
		}

		FQRNPCMovement::SnapToGround(Raider, this);

		// A marching party dragged three 50/65 m nav-generation bubbles
		// across kilometres of terrain it never paths on (the raid FSM
		// moves without nav) -- the invoker load slice 3 tied to freezes.
		if (Raider->NavInvoker) Raider->NavInvoker->Deactivate();
		// Raiders don't run the villager reaction (S4-P10).
		if (Raider->Reaction) Raider->Reaction->SetComponentTickEnabled(false);
		// Same grey mannequin as the villagers: give the player a tell.
		Raider->ApplyHostileTint(FLinearColor(0.55f, 0.06f, 0.04f));

		// Attach raid AI dynamically.
		UQRRaidPartyAI* AI = NewObject<UQRRaidPartyAI>(Raider);
		AI->TargetLocation     = Plan.TargetLocation;
		AI->CampOrigin         = Origin;
		AI->SourceCampId       = Plan.SourceCampId;
		AI->SourceCamp         = this;
		AI->RaidSerial         = Plan.RaidSerial;
		AI->HomeArriveRadiusCm = RingRadius + 200.0f;
		AI->RegisterComponent();
		AI->ApplyExperienceTier(Plan.Experience);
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
}
