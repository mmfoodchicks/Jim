#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRCaptiveDirector.h"
#include "QRCaptiveRules.h"
#include "QRFactionCamp.h"
#include "QRFactionComponent.h"
#include "QRGameMode.h"
#include "QRGameplayTags.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMissionDirector.h"
#include "QRStoryDirector.h"
#include "QRNPCActor.h"
#include "QRNPCAppearance.h"
#include "QRNPCMovement.h"
#include "QRNeighbourDirector.h"
#include "QRSaveTypes.h"
#include "QRSurvivalComponent.h"
#include "QRVanguardColony.h"
#include "QRWorldGenSubsystem.h"
#include "NavigationInvokerComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

static_assert(static_cast<int32>(EQRVanguardHardpointTier::ListeningPost) == static_cast<int32>(QROutpost::Ring::Listening) &&
	static_cast<int32>(EQRVanguardHardpointTier::InnerSanctum) == static_cast<int32>(QROutpost::Ring::Sanctum) &&
	static_cast<int32>(EQRVanguardHardpointTier::Concordat) == QROutpost::RingCount, "QROutpost::Ring follows EQRVanguardHardpointTier");

namespace QRCapitalPosts
{
	struct FLook
	{
		const TCHAR* Body;
		float BodyCm;            // longest side, whatever size the model came in at
		const TCHAR* Works;      // stand-ins, see the report
		float WorksCm;
	};
	static const FLook Looks[QROutpost::RingCount] = {
		{ TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_ListeningPost.SM_VAN_OUT_ListeningPost"), 600.0f,
			TEXT("/Game/Meshes/stations/SM_ST_ELECTRONICS_BENCH.SM_ST_ELECTRONICS_BENCH"), 180.0f },
		{ TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_ForwardPost.SM_VAN_OUT_ForwardPost"), 1000.0f,
			TEXT("/Game/Meshes/Vanguard/SM_VAN_PRP_Barricade.SM_VAN_PRP_Barricade"), 220.0f },
		{ TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_Hardpoint.SM_VAN_OUT_Hardpoint"), 1100.0f,
			TEXT("/Game/Meshes/stations/SM_ST_ARMORY_BENCH.SM_ST_ARMORY_BENCH"), 200.0f },
		{ TEXT("/Game/Meshes/Vanguard/SM_VAN_OUT_InnerSanctum.SM_VAN_OUT_InnerSanctum"), 1600.0f,
			TEXT("/Game/Meshes/Remnant/SM_REM_STR_PowerCore.SM_REM_STR_PowerCore"), 300.0f },
	};
	static const TCHAR* FlagPath = TEXT("/Game/Meshes/Vanguard/SM_VAN_PRP_Banner.SM_VAN_PRP_Banner");

	// A post keeps this far from the colony in a world that never knew it.
	constexpr double ColonyCm = 30000.0;
	// A guard further off than this is not in anybody's way.
	constexpr double NearPostCm = 4500.0;
	// Two machines a few seconds apart draw the same thing.
	constexpr float BeatSeconds = 0.5f;

	static void SetShape(UStaticMeshComponent* Part, const TCHAR* Path, float LongestCm)
	{
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Part || !Shape || Part->GetStaticMesh() == Shape) return;
		Part->SetStaticMesh(Shape);
		const double Half = Shape->GetBounds().BoxExtent.GetMax();
		if (Half > 1.0) Part->SetRelativeScale3D(FVector(LongestCm / (2.0 * Half)));
	}

	// Stand a part on the ground under it, on a slope too.
	static void Settle(const AActor* Site, USceneComponent* Part, const FVector& Beside)
	{
		FVector At = Site->GetActorTransform().TransformPosition(Beside);
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(QRPostGround), false, Site);
		if (Site->GetWorld() && Site->GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 400.0),
			At - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic), Query)) At.Z = Hit.ImpactPoint.Z;
		Part->SetWorldLocation(At);
	}

	static bool Alive(const AQRNPCActor* Guard)
	{
		return Guard && !Guard->IsActorBeingDestroyed() && !(Guard->Survival && Guard->Survival->bIsDead);
	}
}


// ─── A guard ─────────────────────────────────────────────────────────

void UQRPostGuardAI::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	AActor* Me = GetOwner();
	const UQRSurvivalComponent* Life = Me ? Me->FindComponentByClass<UQRSurvivalComponent>() : nullptr;
	if (!Life || Life->bIsDead || State == EQRRaidPartyState::Dead)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		return;
	}
	if (bRunsOff)
	{
		FQRNPCMovement::StepToward(Me, Post, FMath::Max(EngageSpeed, 380.0f), DeltaTime, 200.0f);
		return;
	}
	Angry = FMath::Max(0.0f, Angry - DeltaTime);
	if (LastHealth >= 0.0f && Life->Health < LastHealth - 0.5f) Angry = QROutpost::AngrySeconds;
	LastHealth = Life->Health;

	const double Away = FVector::Dist2D(Me->GetActorLocation(), Post);
	if (!bGoingBack && State == EQRRaidPartyState::Engage &&
		Away > RoundCm + (Angry > 0.0f ? QROutpost::AngryLeashCm : QROutpost::LeashCm))
	{
		bGoingBack = true;
		Stuck = 0.0f;
	}
	if (bGoingBack)
	{
		// Nobody is worth leaving the post empty for.
		const EQRNPCMoveResult Went = FQRNPCMovement::StepToward(Me, Post, EngageSpeed, DeltaTime, RoundCm);
		Stuck = Went == EQRNPCMoveResult::Blocked ? Stuck + DeltaTime : 0.0f;
		if (Went != EQRNPCMoveResult::Arrived && Stuck < 8.0f) return;
		bGoingBack = false;
		State = EQRRaidPartyState::Marching;
	}
	if (State != EQRRaidPartyState::Engage)
	{
		Rest -= DeltaTime;
		if (Rest <= 0.0f)
		{
			float X = 0.0f, Y = 0.0f;
			QROutpost::Beat(Number, Many, Leg, RoundCm, X, Y);
			TargetLocation = Post + FVector(X, Y, 0.0);
			Rest = 16.0f + static_cast<float>((Number * 7 + Leg * 5) % 13);
			++Leg;
		}
		// Close enough: stand there and look about.
		if (FVector::DistSquared2D(Me->GetActorLocation(), TargetLocation) < FMath::Square(150.0)) TargetLocation = Me->GetActorLocation();
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// A raider who has arrived, or cannot get on, goes home. A guard is home.
	if (State == EQRRaidPartyState::Retreat) State = EQRRaidPartyState::Marching;
}


void UQRPostGuardAI::TakeCommand()
{
	bCommands = true;
	bMarksman = true;
	const int32 Tier = FMath::Min(static_cast<int32>(ExperienceTier) + 1, static_cast<int32>(EQRRaidExperienceTier::Fanatic));
	ApplyExperienceTier(static_cast<EQRRaidExperienceTier>(Tier));
	AActor* Me = GetOwner();
	if (UQRSurvivalComponent* Life = Me ? Me->FindComponentByClass<UQRSurvivalComponent>() : nullptr)
	{
		Life->MaxHealth *= QRCaptive::CommanderHealth;
		Life->Health = Life->MaxHealth;
	}
}


// ─── The post ────────────────────────────────────────────────────────

AQRCapitalOutpost::AQRCapitalOutpost()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = QRCapitalPosts::BeatSeconds;
	bAlwaysRelevant = true;       // eight at most, and they hardly ever change

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Works = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Works"));
	Works->SetupAttachment(RootComponent);
	Flag = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flag"));
	Flag->SetupAttachment(RootComponent);
}


void AQRCapitalOutpost::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRCapitalOutpost, WorkPercent);
	DOREPLIFETIME(AQRCapitalOutpost, bWorking);
	DOREPLIFETIME(AQRCapitalOutpost, GuardsUp);
	DOREPLIFETIME(AQRCapitalOutpost, bBurned);
}


void AQRCapitalOutpost::Plan(const UQRWorldGenSubsystem& Grid, TArray<FSpot>& Out)
{
	Out.Reset();
	const FQRPOIPlacement* Capital = Grid.POIPlacements.FindByPredicate([](const FQRPOIPlacement& P)
		{ return P.ArchetypeId == TEXT("ConcordatCapital"); });
	if (!Capital) return;
	const float HalfM = Grid.WorldMapSizeKm * 500.0f;
	// As UQRWorldGenSubsystem::GenerateCellRows lays the hazard belt.
	const float PlayableM = HalfM - FMath::Min(Grid.HazardBeltMeters, HalfM * 0.15f);
	const FVector Middle = Capital->WorldLocation;
	const FVector Start = Grid.GetSurfaceStartXY();
	auto IsFree = [&Grid, &Middle, &Start](float X, float Y)
	{
		const FVector At = Middle + FVector(X, Y, 0.0f) * 100.0f;
		if (FVector::DistSquared2D(At, Start) < FMath::Square(double(Grid.StartSafeRadiusMeters) * 100.0)) return false;
		for (const FQRPOIPlacement& P : Grid.POIPlacements)
		{
			if (FVector::DistSquared2D(At, P.WorldLocation) < FMath::Square(double(QROutpost::ClearM) * 100.0 + P.RadiusCm)) return false;
		}
		return true;
	};
	QROutpost::Place Found[QROutpost::MostPosts];
	const int32 Num = QROutpost::Plan(static_cast<uint32>(Grid.WorldSeed) ^ 0x51A7E000u, PlayableM, IsFree, Found);
	for (int32 I = 0; I < Num; ++I)
	{
		FSpot& Spot = Out.AddDefaulted_GetRef();
		Spot.Id  = FName(*FString::Printf(TEXT("Post_%d_%d"), Found[I].Tier, Found[I].Index));
		Spot.At  = Middle + FVector(Found[I].X, Found[I].Y, 0.0f) * 100.0f;
		// It looks outward, where trouble comes from.
		Spot.Yaw = static_cast<float>((Spot.At - Middle).Rotation().Yaw);
	}
}


void AQRCapitalOutpost::BeginPlay()
{
	Super::BeginPlay();   // the capital learns of it, the distance decides the ring
	Dress();
	if (!HasAuthority())
	{
		SetActorTickEnabled(false);
		return;
	}
	if (const UQRNeighbourDirector* Director = UQRNeighbourDirector::Get(this)) Director->RestorePost(*this);
}


void AQRCapitalOutpost::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed) CallGuardsIn();
	Super::EndPlay(EndPlayReason);
}


void AQRCapitalOutpost::Dress()
{
	const int32 Ring = FMath::Clamp(Tier(), 0, QROutpost::RingCount - 1);
	const QRCapitalPosts::FLook& Look = QRCapitalPosts::Looks[Ring];
	OutpostName = FText::FromString(ANSI_TO_TCHAR(QROutpost::Of(Ring).Name));
	QRCapitalPosts::SetShape(Body, Look.Body, Look.BodyCm);
	QRCapitalPosts::SetShape(Works, Look.Works, Look.WorksCm);
	QRCapitalPosts::SetShape(Flag, QRCapitalPosts::FlagPath, 380.0f);

	double Half = Look.BodyCm * 0.5;
	if (Body && Body->GetStaticMesh())
	{
		const FVector Extent = Body->GetStaticMesh()->GetBounds().BoxExtent * Body->GetRelativeScale3D();
		Half = FMath::Max(Extent.X, Extent.Y);
	}
	RoundCm = static_cast<float>(Half * 1.2 + 380.0);
	QRCapitalPosts::Settle(this, Works, FVector(Half + 130.0, 0.0, 0.0));
	QRCapitalPosts::Settle(this, Flag, FVector(Half + 60.0, -260.0, 0.0));
	if (Flag) Flag->SetVisibility(!bIsDestroyed && !bEmpty);
	if (Works) Works->SetVisibility(!bEmpty, true);
	if (Works) Works->SetCollisionEnabled(bEmpty ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	// What was broken lies on its side.
	if (Works) Works->SetRelativeRotation(FRotator(0.0f, 0.0f, bIsDestroyed ? 78.0f : 0.0f));
}


double AQRCapitalOutpost::NearestPlayerCm() const
{
	double Best = 1.0e12;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (Player) Best = FMath::Min(Best, FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()));
	}
	return Best;
}


void AQRCapitalOutpost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AQRGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode || Mode->IsWorldBuildActive())
	{
		LastHours = -1.0;
		return;
	}
	if (!bSettled)
	{
		// A world from before the posts: none may stand on top of the colony.
		bSettled = true;
		FVector Colony;
		if (Mode->GetColonyAnchor(Colony) && FVector::Dist2D(Colony, GetActorLocation()) < QRCapitalPosts::ColonyCm)
		{
			if (ParentColony) ParentColony->ForgetOutpost(this);
			Destroy();
			return;
		}
	}
	const double Now = Mode->GetTotalGameHours();
	const float Hours = LastHours < 0.0 ? 0.0f : static_cast<float>(FMath::Clamp(Now - LastHours, 0.0, 24.0));
	LastHours = Now;
	TendGuards(Hours);
	KeepWorking(DeltaSeconds);
	if (Work >= 1.0f && !bIsDestroyed) PutOutOfAction(*Mode);
	if (Burn >= 1.0f && !bBurned)
	{
		bBurned = true;
		Worker  = nullptr;
		if (Mode->MissionDirector) Mode->MissionDirector->TellAll(FText::Format(
			NSLOCTEXT("QR", "PostBurned", "{0}    /    Burned out. Nobody can move back in."), OutpostName));
	}
	GuardsUp    = static_cast<uint8>(FMath::Clamp(bIsDestroyed || bEmpty ? 0 : InTheWay(), 0, 255));
	WorkPercent = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt((bIsDestroyed ? Burn : Work) * 100.0f), 0, 100));
	bWorking    = Worker.IsValid();
}


// ─── Its guards ──────────────────────────────────────────────────────

int32 AQRCapitalOutpost::InTheWay() const
{
	int32 Near = GuardsLeft < 0 ? QROutpost::Of(Tier()).Guards : GuardsLeft - Guards.Num();
	for (const TWeakObjectPtr<AQRNPCActor>& Who : Guards)
	{
		const AQRNPCActor* Guard = Who.Get();
		if (QRCapitalPosts::Alive(Guard) &&
			FVector::Dist2D(Guard->GetActorLocation(), GetActorLocation()) < QRCapitalPosts::NearPostCm) ++Near;
	}
	return FMath::Max(0, Near);
}


void AQRCapitalOutpost::CallGuardsIn()
{
	for (const TWeakObjectPtr<AQRNPCActor>& Who : Guards)
	{
		AQRNPCActor* Guard = Who.Get();
		if (QRCapitalPosts::Alive(Guard)) Guard->Destroy();
	}
	Guards.Reset();
}


void AQRCapitalOutpost::TendGuards(float Hours)
{
	// Once somebody asks around for the capital, its posts are watched better.
	const int32 Full = QROutpost::Of(Tier()).Guards + (UQRStoryDirector::CapitalIsWary(this) ? QROutpost::WaryGuards : 0);
	if (bEmpty) { GuardsLeft = 0; return; }
	if (GuardsLeft < 0) GuardsLeft = Full;
	for (int32 I = Guards.Num() - 1; I >= 0; --I)
	{
		const AQRNPCActor* Guard = Guards[I].Get();
		if (QRCapitalPosts::Alive(Guard)) continue;
		// One that a load wiped out of the world is not dead.
		if (Guard && Guard->Survival && Guard->Survival->bIsDead)
		{
			GuardsLeft = FMath::Max(0, GuardsLeft - 1);
			const UQRPostGuardAI* AI = Guard->FindComponentByClass<UQRPostGuardAI>();
			bBossGone |= AI && AI->bCommands;
		}
		Guards.RemoveAtSwap(I);
	}
	const double Near = NearestPlayerCm();
	if (bIsDestroyed)
	{
		// Those still about are put away unseen. The rest is UQRCampMoves'.
		GuardsLeft = 0;
		if (Near > QROutpost::LeaveCm) CallGuardsIn();
		if (Guards.IsEmpty() && bBurned) SetActorTickEnabled(false);
		return;
	}
	QROutpost::Relieve(GuardsLeft, Relief, Full, Hours, Near > QROutpost::LeaveCm);
	// The Director gave his word, or nobody gives orders any more: they keep
	// their posts and leave us alone, until somebody shoots at them.
	const bool bPeace = AQRFactionCamp::CapitalAtPeace(this);
	if (bPeace != bAtPeace)
	{
		bAtPeace = bPeace;
		for (const TWeakObjectPtr<AQRNPCActor>& Who : Guards)
		{
			UQRPostGuardAI* AI = Who.IsValid() ? Who->FindComponentByClass<UQRPostGuardAI>() : nullptr;
			if (AI) AI->bPeaceful = bPeace;
		}
	}
	if (Near > QROutpost::LeaveCm) CallGuardsIn();
	// One a beat: dressing somebody takes a while.
	else if (Near < QROutpost::SeeCm && Guards.Num() < GuardsLeft) PostGuard(Guards.Num());
}


void AQRCapitalOutpost::PostGuard(int32 Number)
{
	UWorld* World = GetWorld();
	const int32 Many = FMath::Max(1, GuardsLeft);
	float X = 0.0f, Y = 0.0f;
	QROutpost::Beat(Number, Many, 0, RoundCm, X, Y);
	FVector At = GetActorLocation() + FVector(X, Y, 0.0f);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRPostGuardGround), false, this);
	if (World->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 1500.0), At - FVector(0.0, 0.0, 1500.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query)) At.Z = Hit.ImpactPoint.Z;

	const FTransform Pose(FRotator(0.0f, static_cast<float>(FVector(X, Y, 0.0f).Rotation().Yaw), 0.0f), At + FVector(0.0, 0.0, 100.0));
	AQRNPCActor* Guard = World->SpawnActorDeferred<AQRNPCActor>(AQRNPCActor::StaticClass(), Pose, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Guard) return;
	Guard->SetReplicateMovement(true);
	// The raiders' dark kit: these are the capital's own.
	FQRNPCAppearance Look;
	Look.Preset   = QRAppearance::SurvivorPreset();
	Look.BodyType = EQRBodyType::Masculine;
	Look.Uniform  = EQRNPCUniform::Raider;
	Look.Seed     = QRAppearance::SeedForName(FString::Printf(TEXT("guard-%s-%d"), *PostId.ToString(), Number));
	Guard->SetAppearance(Look);
	Guard->DisplayName = NSLOCTEXT("QR", "PostGuardName", "Guard of the capital");
	Guard->FinishSpawning(Pose);
	if (Guard->Faction) Guard->Faction->FactionTag = QRGameplayTags::Faction_Vanguard;
	FQRNPCMovement::SnapToGround(Guard);
	if (Guard->NavInvoker) Guard->NavInvoker->Deactivate();
	if (Guard->Reaction) Guard->Reaction->SetComponentTickEnabled(false);

	UQRPostGuardAI* AI = NewObject<UQRPostGuardAI>(Guard);
	AI->Post           = GetActorLocation();
	AI->RoundCm        = RoundCm;
	AI->Number         = Number;
	AI->Many           = Many;
	AI->TargetLocation = At;
	AI->CampOrigin     = GetActorLocation();
	// Nobody's raid: no camp has this id, so no camp is told of losses.
	AI->SourceCampId   = FName(TEXT("CapitalPost"));
	AI->SourceCamp     = nullptr;
	AI->RegisterComponent();
	AI->ApplyExperienceTier(GetRaidTier());
	bool bLed = bBossGone;
	for (const TWeakObjectPtr<AQRNPCActor>& One : Guards)
	{
		const UQRPostGuardAI* Other = One.IsValid() ? One->FindComponentByClass<UQRPostGuardAI>() : nullptr;
		bLed |= Other && Other->bCommands;
	}
	if (!bLed)
	{
		AI->TakeCommand();
		Guard->DisplayName = FText::Format(NSLOCTEXT("QR", "PostCommander", "Commander of the {0}"), FText::FromString(FString(ANSI_TO_TCHAR(QROutpost::Of(Tier()).Name)).ToLower()));
	}
	AI->MarchSpeed        = QROutpost::StrollCmS;
	AI->RetreatHealthFrac = 0.0f;
	AI->bPeaceful         = bAtPeace;
	TWeakObjectPtr<AQRCapitalOutpost> WeakThis(this);
	const bool bCommands = AI->bCommands;
	AI->GaveUp = [WeakThis, bCommands]()
	{
		AQRCapitalOutpost* Self = WeakThis.Get();
		if (!Self) return;
		Self->GuardsLeft = FMath::Max(0, Self->GuardsLeft - 1);
		Self->bBossGone |= bCommands;
	};
	AI->Crossed = [WeakThis](AActor* By)
	{
		AQRFactionCamp* Home = By && By->IsA<AQRCharacter>() ? AQRFactionCamp::Garrison(WeakThis.Get()) : nullptr;
		if (Home) Home->BreakTerms();
	};
	Guards.Add(Guard);
}


// ─── The job ─────────────────────────────────────────────────────────

void AQRCapitalOutpost::KeepWorking(float Seconds)
{
	AQRCharacter* Player = Worker.Get();
	if (!Player) return;
	const bool bAble = !bBurned && !bEmpty && (!bIsDestroyed || HoldsTorch(Player)) && !(Player->Survival && Player->Survival->bIsDead);
	if (!bAble || InTheWay() > 0 || FVector::Dist2D(Player->GetActorLocation(), WorkFrom) > QROutpost::WorkReachCm)
	{
		Worker = nullptr;
		if (bAble) Player->NotifyHUD(NSLOCTEXT("QR", "PostStopped", "You stopped. What you have done so far still counts."));
		return;
	}
	if (bIsDestroyed) Burn = FMath::Min(1.0f, Burn + Seconds / QROutpost::BurnSeconds);
	else Work = QROutpost::Worked(Work, Seconds, Tier());
}


bool AQRCapitalOutpost::HoldsTorch(const AQRCharacter* By)
{
	const UQRItemInstance* Held = By && By->Inventory ? By->Inventory->HandSlot.Get() : nullptr;
	return Held && Held->IsValid() && !Held->IsBroken() && Held->Definition->ItemId == TEXT("TOL_CUTTING_TORCH");
}


float AQRCapitalOutpost::LostFor(float MoreHours)
{
	if (!bIsDestroyed || bBurned || Worker.IsValid()) return 0.0f;
	LostHours += MoreHours;
	return NearestPlayerCm() > QROutpost::LeaveCm ? LostHours : 0.0f;
}


void AQRCapitalOutpost::Man()
{
	bWasDown   = WasDown();
	SetHeld();
	bEmpty     = false;
	GuardsLeft = QROutpost::WakeCrew;
	Relief     = 0.0f;
	Work       = 0.0f;
	Burn       = 0.0f;
	LostHours  = 0.0f;
	bBossGone  = false;
	Dress();
	SetActorTickEnabled(true);
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("[QRPost] %s is manned"), *PostId.ToString());
}


void AQRCapitalOutpost::PutOutOfAction(const AQRGameMode& Mode)
{
	Worker = nullptr;
	Burn = LostHours = 0.0f;
	SetDestroyed();
	Dress();
	const QROutpost::Post& Kind = QROutpost::Of(Tier());
	if (Mode.MissionDirector)
	{
		Mode.MissionDirector->TellAll(FText::FromString(FString::Printf(TEXT("%s    /    Out of action    /    %s"),
			ANSI_TO_TCHAR(Kind.Name), ANSI_TO_TCHAR(Kind.Lost))));
	}
	// Not everybody in the holding pen ran for the hills.
	const uint32 Dice = GetTypeHash(PostId.ToString());
	if (Tier() == static_cast<int32>(QROutpost::Ring::Forward))
		if (UQRCaptiveDirector* Captives = UQRCaptiveDirector::Get(this)) Captives->SetFree(GetActorLocation(), QRCaptive::Penned(Dice), Dice);
	UE_LOG(LogTemp, Log, TEXT("[QRPost] %s out of action"), *PostId.ToString());
}


bool AQRCapitalOutpost::CanInteract_Implementation(AQRCharacter* By) const
{
	return By && !bEmpty && !bWorking && GuardsUp == 0 && (!bIsDestroyed || (!bBurned && HoldsTorch(By)));
}


FText AQRCapitalOutpost::GetInteractPrompt_Implementation(AQRCharacter* By) const
{
	const QROutpost::Post& Kind = QROutpost::Of(Tier());
	const FText Title = FText::FromString(ANSI_TO_TCHAR(Kind.Name));
	if (bEmpty) return FText::Format(NSLOCTEXT("QR", "PostEmpty", "{0}    /    Empty. The capital has nobody here yet."), Title);
	if (bBurned) return FText::Format(NSLOCTEXT("QR", "PostBurnedOut", "{0}    /    Burned out"), Title);
	if (bIsDestroyed && !HoldsTorch(By)) return FText::Format(NSLOCTEXT("QR", "PostDown", "{0}    /    Out of action. A cutting torch would keep them from moving back in."), Title);
	if (bIsDestroyed) return bWorking
		? FText::Format(NSLOCTEXT("QR", "PostBurning", "Burning it out    /    {0} %    /    Stay close"), FText::AsNumber(static_cast<int32>(WorkPercent)))
		: FText::Format(NSLOCTEXT("QR", "PostBurn", "Burn it out    /    {0} seconds, stay close"), FText::AsNumber(FMath::RoundToInt(QROutpost::BurnSeconds)));
	if (GuardsUp > 0) return GuardsUp == 1
		? FText::Format(NSLOCTEXT("QR", "PostHeldByOne", "{0}    /    One guard still holds it"), Title)
		: FText::Format(NSLOCTEXT("QR", "PostHeld", "{0}    /    {1} guards still hold it"), Title, FText::AsNumber(static_cast<int32>(GuardsUp)));
	if (bWorking) return FText::Format(NSLOCTEXT("QR", "PostWorking", "{0}    /    {1} %    /    Stay close"),
		FText::FromString(ANSI_TO_TCHAR(Kind.Doing)), FText::AsNumber(static_cast<int32>(WorkPercent)));
	const FText Do = FText::FromString(ANSI_TO_TCHAR(Kind.Do));
	return WorkPercent > 0
		? FText::Format(NSLOCTEXT("QR", "PostResume", "{0}    /    {1} % done    /    Stay close while you work"), Do, FText::AsNumber(static_cast<int32>(WorkPercent)))
		: FText::Format(NSLOCTEXT("QR", "PostStart", "{0}    /    {1} seconds, stay close"), Do, FText::AsNumber(FMath::RoundToInt(Kind.WorkSeconds)));
}


void AQRCapitalOutpost::Interact_Implementation(AQRCharacter* By)
{
	if (!HasAuthority() || !By || bEmpty || bBurned || (bIsDestroyed && !HoldsTorch(By)) || Worker.IsValid()) return;
	if (InTheWay() > 0)
	{
		By->NotifyHUD(NSLOCTEXT("QR", "PostGuarded", "Not while the guards are here."));
		return;
	}
	Worker   = By;
	WorkFrom = By->GetActorLocation();
	bWorking = true;
}


// ─── The save ────────────────────────────────────────────────────────

void AQRCapitalOutpost::Capture(FQRPostSaveData& Out) const
{
	Out.Id         = PostId;
	Out.bDown      = bIsDestroyed;
	Out.GuardsLeft = GuardsLeft;
	Out.Relief     = Relief;
	Out.Work       = bIsDestroyed ? 1.0f : Work;
	Out.bBossGone  = bBossGone;
	Out.bEmpty     = bEmpty;
	Out.bBurned    = bBurned;
	Out.bWasDown   = WasDown();
	Out.LostHours  = LostHours;
}


// In a world that knows nothing of the post yet: half of them stand empty.
bool AQRCapitalOutpost::EmptyAtFirst() const
{
	const UQRWorldGenSubsystem* Grid = GetWorld() ? GetWorld()->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	FString Ring, Number;
	return Grid && PostId.ToString().RightChop(5).Split(TEXT("_"), &Ring, &Number) &&
		QROutpost::EmptyAtFirst(static_cast<uint32>(Grid->WorldSeed), FCString::Atoi(*Ring), FCString::Atoi(*Number));
}


void AQRCapitalOutpost::Restore(const FQRPostSaveData* In)
{
	CallGuardsIn();
	Worker     = nullptr;
	GuardsLeft = In ? In->GuardsLeft : -1;
	Relief     = In ? FMath::Max(0.0f, In->Relief) : 0.0f;
	bBossGone  = In && In->bBossGone;
	bBurned    = In && In->bBurned;
	bWasDown   = In && In->bWasDown;
	LostHours  = In ? FMath::Max(0.0f, In->LostHours) : 0.0f;
	Burn       = 0.0f;
	bEmpty     = In ? In->bEmpty : EmptyAtFirst();
	Work       = In ? FMath::Clamp(In->Work, 0.0f, 1.0f) : 0.0f;
	LastHours  = -1.0;
	bSettled   = In != nullptr;
	if (In && In->bDown) SetDestroyed(/*bRestored*/ true);
	else SetHeld();
	Dress();
	SetActorTickEnabled(true);
}
