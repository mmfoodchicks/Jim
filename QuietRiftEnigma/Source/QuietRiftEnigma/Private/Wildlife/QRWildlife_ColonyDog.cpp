#include "Wildlife/QRWildlife_ColonyDog.h"
#include "QRWildlifeAIController.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRSurvivalComponent.h"
#include "QRFaunaPlacement.h"
#include "QRRaidPartyAI.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

AQRWildlife_ColonyDog::AQRWildlife_ColonyDog()
{
	SpeciesId          = FName("ANM_ColonyDog");
	SpeciesDisplayName = FText::FromString("German Shepherd");
	BehaviorRole       = EQRWildlifeBehaviorRole::Ambient;
	PreferredBiome     = EQRBiomeType::Grassland;
	MaxHealth          = 60.0f;
	MassKg             = 32.0f;
	MoveSpeedWalk      = 220.0f;
	MoveSpeedFlee      = 850.0f;   // shepherds sprint ~45 km/h
	MoveSpeedCharge    = 700.0f;
	ThreatDetectionRadius = 1800.0f;
	NoiseFactor        = 0.5f;

	// Real-world shepherd proportions (nose-to-tail ~1.1 m, ~0.62 m at
	// the withers). Never fights, so attack stats stay at prey floor.
	BodyLengthMeters   = 1.1f;
	BodyHeightMeters   = 0.62f;
	AttackDamage       = 0.0f;

	// The Fab pack ships mesh + loops on its own SKEL_Dogs_type1
	// skeleton, so the whole visual wires up in the constructor --
	// no Python stamping, no retarget, no AnimBP.
	DefaultBodyMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Models/SK_GermanShepherd_01.SK_GermanShepherd_01")));
	IdleAnim = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Animations/A_type1_Idle_Playing_v01.A_type1_Idle_Playing_v01")));
	WalkAnim = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Animations/A_type1_Walk_Loop_v01.A_type1_Walk_Loop_v01")));
	RunAnim = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/German_Shepherd_3D_Model/Animations/A_type1_Run_Loop_v01.A_type1_Run_Loop_v01")));
	// Pack ships no death anim; the base holds the last pose instead.

	// The pack's loops are authored around walking gait speeds --
	// swap to run earlier than the default so the sprint reads right.
	RunAnimSpeedThreshold = 400.0f;

	// Companion animal: no drops. The colony remembers.
	DeathDrops.Reset();
	HarvestDrops.Reset();
}

void AQRWildlife_ColonyDog::OnThreatDetected_Implementation(AActor* Threat)
{
	// Dogs don't fight raiders (yet) -- they bolt for a moment and
	// circle back once the reaction cooldown clears.
	SetAIState(EQRWildlifeAIState::Fleeing);
}

// Spawn and catch-up use the same ground and clearance rules. Do not put
// the companion on a roof above the player, under a ledge or inside a prop.
bool AQRWildlife_ColonyDog::FindCompanionSpot(UWorld* World, const FVector& Center, double Yaw,
	const AQRWildlife_ColonyDog* Existing, FVector& Out)
{
	if (!World) return false;
	const AQRWildlife_ColonyDog* Model = Existing ? Existing : GetDefault<AQRWildlife_ColonyDog>();
	const UCapsuleComponent* Cap = Model->GetCapsuleComponent();
	FQRFaunaCapsule Body = FQRFaunaCapsule::FromBody(Model->BodyLengthMeters, Model->BodyHeightMeters);
	Body.IncludeInitial(Cap->GetScaledCapsuleRadius(), Cap->GetScaledCapsuleHalfHeight());
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Body.Radius, Body.HalfHeight);
	const FCollisionObjectQueryParams StaticGround(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDogSpot), false, Existing);
	// Start in view, but rejoin from behind after long-distance travel.
	const double Preferred = Existing ? 145.0 : 32.0;
	for (double Turn : {Preferred, -Preferred, 180.0, 100.0, -100.0, 65.0, -65.0, 0.0})
	{
		const FVector At = Center + FRotator(0, Yaw + Turn, 0).Vector() * 360.0;
		FHitResult Ground;
		if (!World->LineTraceSingleByObjectType(Ground, At + FVector(0,0,80), At - FVector(0,0,330),
			StaticGround, Params) || Ground.ImpactNormal.Z < 0.75 || !Ground.GetComponent() ||
			Ground.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) continue;
		const FVector Spot = Ground.ImpactPoint + FVector(0,0,Body.LiftCm(Ground.ImpactNormal.Z));
		if (World->OverlapBlockingTestByChannel(Spot, FQuat::Identity, ECC_Pawn, Shape, Params)) continue;
		if (World->LineTraceTestByObjectType(Center, Spot, StaticGround, Params)) continue;
		Out = Spot;
		return true;
	}
	return false;
}

void AQRWildlife_ColonyDog::ThinkCompanion(AQRWildlifeAIController* AI, double Now)
{
	UWorld* World = GetWorld();
	const AQRGameMode* GM = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	AQRCharacter* Host = GM ? GM->GetHostCharacter() : nullptr;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!AI || !Move) return;
	if (!GM || !IsValid(Host) || GM->IsWorldBuildActive() || (Host->Survival && Host->Survival->bIsDead))
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
		SetAIState(EQRWildlifeAIState::Idle);
		Follow = {};
		return;
	}

	if (IsDormant()) SetDormant(false);
	SetNavInvokerActive(true);
	// Nose first. While it points at something it holds still, unless the
	// host is leaving it behind.
	if (Sniff(Host, Now) || (Now < PointUntil && GetDistanceTo(Host) < 900.f))
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
		SetAIState(EQRWildlifeAIState::Alert);
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector Leader = Host->GetActorLocation();
	const double Gap = FVector::Dist(Here, Leader);
	Follow.Update(Gap, GetVelocity().Size2D(), Now);
	if (!Follow.Moving)
	{
		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle) AI->StopMovement();
		SetAIState(EQRWildlifeAIState::Idle);
		Move->MaxWalkSpeed = MoveSpeedWalk;
		return;
	}

	const FRotator Facing(0, Host->GetActorRotation().Yaw, 0);
	if (Now >= NextRecovery && Follow.NeedsRecovery(Gap, Now) &&
		Host->GetCharacterMovement()->IsMovingOnGround())
	{
		NextRecovery = Now + 3.0;
		FVector Spot;
		if (FindCompanionSpot(World, Leader, Facing.Yaw, this, Spot) &&
			TeleportTo(Spot, Facing, false, false))
		{
			AI->StopMovement();
			Move->StopMovementImmediately();
			SetAIState(EQRWildlifeAIState::Idle);
			Follow = {};
			UE_LOG(LogTemp, Log, TEXT("[QRDog] Rejoined host after %.1f m separation"), Gap / 100.0);
			return;
		}
	}

	SetAIState(EQRWildlifeAIState::Wandering);
	Move->MaxWalkSpeed = Follow.Running ? MoveSpeedCharge : MoveSpeedWalk;
	if (Now < NextMove || !Move->IsMovingOnGround()) return;
	NextMove = Now + 0.5;
	// Aim for the trailing shoulder. Avoid restarting movement every AI
	// tick when the player is standing still or moving only slightly.
	const FVector Goal = Leader + Facing.RotateVector(FVector(-170,120,0));
	if (AI->GetMoveStatus() == EPathFollowingStatus::Moving &&
		FVector::DistSquared(Goal, LastGoal) < 120.0 * 120.0) return;
	LastGoal = Goal;
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	FNavLocation Projected;
	if (Nav && Nav->ProjectPointToNavigation(Goal, Projected, FVector(130,130,250)) &&
		AI->MoveToLocation(Projected.Location, 45.f, false, true, false, false, nullptr, false)
			!= EPathFollowingRequestResult::Failed) return;

	// A tree, wall or narrow door can block the shoulder position.
	// Approach on the player's path and leave enough room to turn.
	if (AI->MoveToActor(Host, 190.f, false, true, false, nullptr, true)
		!= EPathFollowingRequestResult::Failed) return;

	// Invoker tiles may still be arriving. Only allow a short direct
	// step on continuous, level ground. CharacterMovement sweeps it.
	// Inside ~2.6 m the step below would point away from the host (the dog
	// backing off from the person it follows).
	if (Gap > 1500 || Gap < 260.0 || FMath::Abs(Leader.Z - Here.Z) > 180.0) return;
	const FVector Toward = (Leader - Here).GetSafeNormal2D();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(QRDogStep), false, this);
	const FVector Step = Here + Toward * FMath::Min(180.0, Gap - 200.0);
	const double FeetZ = Here.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (World->LineTraceTestByChannel(Here, Step, ECC_Pawn, Params)) return;
	for (double T : {0.33, 0.66, 1.0})
	{
		const FVector XY = Here + (Step - Here) * T;
		FHitResult Ground;
		if (!World->LineTraceSingleByObjectType(Ground, XY + FVector(0,0,40), XY - FVector(0,0,130),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params) || !Ground.GetComponent() ||
			Ground.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block ||
			Ground.ImpactNormal.Z < 0.75 || FMath::Abs(Ground.ImpactPoint.Z - FeetZ) > 35.0) return;
	}
	AI->MoveToLocation(Step, 20.f, false, false, false);
}

bool AQRWildlife_ColonyDog::Sniff(AQRCharacter* Host, double Now)
{
	if (Now < NextSniff) return false;
	NextSniff = Now + 1.5;
	UWorld* World = GetWorld();
	const FVector Nose = GetActorLocation();
	AActor* Danger = nullptr;
	double Best = TNumericLimits<double>::Max();
	bool bRaiders = false;
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		// Dormant animals are 300 m off. Buried ones still smell.
		if (It->IsDead() || It->IsDormant() || It->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
		const double D = FVector::Dist(Nose, It->GetActorLocation());
		const bool bHunting = It->AIState == EQRWildlifeAIState::Stalking ||
			It->AIState == EQRWildlifeAIState::Charging || It->AIState == EQRWildlifeAIState::Attacking;
		if (D < Best && QRDogWarn::Smells(D, bHunting, false))
		{
			Best = D;
			Danger = *It;
		}
	}
	// Raiders outrank an animal: they are coming for the camp.
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		const double D = FVector::Dist(Nose, It->GetActorLocation());
		if (!QRDogWarn::Smells(D, true, true) || It->IsA<AQRWildlifeBase>()) continue;
		if (!It->FindComponentByClass<UQRRaidPartyAI>()) continue;
		const UQRSurvivalComponent* Vitals = It->FindComponentByClass<UQRSurvivalComponent>();
		if (Vitals && Vitals->bIsDead) continue;
		if (!bRaiders || D < Best)
		{
			Best = D;
			Danger = *It;
			bRaiders = true;
		}
	}
	if (!Danger)
	{
		LastDanger.Reset();
		return false;
	}
	if (!QRDogWarn::ShouldWarn(LastDanger.Get() == Danger, Now, LastWarnAt)) return false;
	LastDanger = Danger;
	LastWarnAt = Now;
	PointUntil = Now + 3.0;

	const FVector ToDanger = Danger->GetActorLocation() - Nose;
	SetActorRotation(FRotator(0.0, ToDanger.Rotation().Yaw, 0.0));
	Voice(EVoice::Warn);
	const FVector Facing = Host->GetActorForwardVector();
	const FVector FromHost = Danger->GetActorLocation() - Host->GetActorLocation();
	static const TCHAR* const Sides[] = { TEXT("ahead of you"), TEXT("to your right"),
		TEXT("behind you"), TEXT("to your left") };
	const int32 Side = QRDogWarn::Side(Facing.X, Facing.Y, FromHost.X, FromHost.Y);
	Tell(Host, FText::FromString(FString::Printf(TEXT("The dog growls at %s %s, about %d m."),
		bRaiders ? TEXT("people") : TEXT("something"), Sides[Side],
		FMath::Max(5, FMath::RoundToInt(float(FromHost.Size2D()) / 500.0f) * 5))));
	UE_LOG(LogTemp, Log, TEXT("[QRDog] warned of %s at %.0f m"), *Danger->GetName(), Best / 100.0);
	return true;
}
