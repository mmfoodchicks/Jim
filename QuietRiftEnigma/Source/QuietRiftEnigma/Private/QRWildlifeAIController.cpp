#include "QRWildlifeAIController.h"
#include "QRCarcassSite.h"
#include "QRWildlifeBase.h"
#include "QRForaging.h"
#include "Wildlife/QRWildlife_ShellmawAmbusher.h"
#include "QRWaterSource.h"
#include "Components/CapsuleComponent.h"
#include "Wildlife/QRWildlife_ColonyDog.h"
#include "QRSurvivalComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"

AQRWildlifeAIController::AQRWildlifeAIController()
{
	// Think stays at 4 Hz. Only a short, grounded fallback needs input per frame.
	PrimaryActorTick.bCanEverTick=true;
	PrimaryActorTick.bStartWithTickEnabled=false;
	bWantsPlayerState = false;
}


void AQRWildlifeAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	SetActorTickEnabled(false);
	ProgressAt=-1.f;
	FailedLegs=0;
	FoodSite.Reset();
	WildlifePawn = Cast<AQRWildlifeBase>(InPawn);
	if (!WildlifePawn || !GetWorld()) return;

	HomeLocation = WildlifePawn->GetActorLocation();
	WaterSource.Reset();
	Pursued.Reset();
	RestUntil = 0;
	NextWaterSec = GetWorld()->GetTimeSeconds() + FMath::FRandRange(22.f,47.f);
	NextGrazeSec = 0;

	// Adopt the species' per-pawn combat tuning so each animal hits for its
	// own damage / reach / cadence rather than the controller's generic
	// defaults. Perception scales with the pawn's authored detection radius.
	if (WildlifePawn->AttackDamage > 0.0f)          AttackDamage = WildlifePawn->AttackDamage;
	if (WildlifePawn->AttackRange >= 50.0f)         AttackRange = WildlifePawn->AttackRange;
	if (WildlifePawn->AttackIntervalSeconds >= 0.25f) AttackIntervalSeconds = WildlifePawn->AttackIntervalSeconds;
	if (WildlifePawn->ThreatDetectionRadius >= 100.0f) PerceptionRadius = WildlifePawn->ThreatDetectionRadius;

	// Stagger initial dwell so a freshly-spawned herd doesn't all step
	// off in the same tick.
	const float Now = GetWorld()->GetTimeSeconds();
	DwellUntilSec = Now + FMath::FRandRange(IdleDwellMin, IdleDwellMax);

	SetState(IsHazardRole()
		? EQRWildlifeAIState::Idle    // hazards never move
		: EQRWildlifeAIState::Idle);  // everyone else starts idle then wanders

	GetWorld()->GetTimerManager().SetTimer(
		ThinkTimerHandle, this, &AQRWildlifeAIController::Think,
		ThinkIntervalSeconds, /*loop*/ true,
		/*first fire delay*/ FMath::FRandRange(0.0f, ThinkIntervalSeconds));
}


void AQRWildlifeAIController::OnUnPossess()
{
	SetActorTickEnabled(false);
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ThinkTimerHandle);
	}
	WildlifePawn = nullptr;
	CurrentTarget = nullptr;
	bMoveOutstanding = false;
	Super::OnUnPossess();
}


bool AQRWildlifeAIController::IsActorDead(const AActor* Actor)
{
	if (!IsValid(Actor)) return true;
	if (const AQRWildlifeBase* W = Cast<AQRWildlifeBase>(Actor)) return W->IsDead();
	if (const UQRSurvivalComponent* S = Actor->FindComponentByClass<UQRSurvivalComponent>())
	{
		return S->bIsDead;
	}
	return false;
}


void AQRWildlifeAIController::SetThreatTarget(AActor* Threat)
{
	if (!WildlifePawn || !GetWorld() || !Threat || IsActorDead(Threat)) return;
	const bool bNewTarget = (CurrentTarget != Threat);
	CurrentTarget = Threat;
	// A long-range shot from beyond DormantDistance must still get a
	// reaction: count as near until the next LOD check.
	bFarFromPlayers = false;
	PushedTargetUntilSec = GetWorld()->GetTimeSeconds() + PushedTargetMemorySeconds;
	// Stay awake while reacting, even if the threat is a long-range shot
	// from beyond DormantDistance.
	NextLODCheckSec = FMath::Max(NextLODCheckSec, PushedTargetUntilSec);
	if (bNewTarget)
	{
		// Drop a wander path in progress so the state branch re-kicks a
		// flee / chase move on its next think.
		StopMovement();
		bMoveOutstanding = false;
	}
}


void AQRWildlifeAIController::UpdateDormancy(float Now)
{
	if (!WildlifePawn || Now < NextLODCheckSec) return;
	NextLODCheckSec = Now + 1.0f;   // distance check once a second is plenty

	// Falling for 30 s straight means there is no ground under it (spawned
	// past the edge of a small level). It never lands, so it never sleeps,
	// and it burns a falling-movement tick all the way to KillZ. Remove it.
	// Lifespan, not Destroy: we're inside this controller's own Think.
	if (const UCharacterMovementComponent* Move = WildlifePawn->GetCharacterMovement())
	{
		if (!Move->IsFalling())
		{
			FallingSinceSec = -1.0f;
		}
		else if (FallingSinceSec < 0.0f)
		{
			FallingSinceSec = Now;
		}
		else if (Now - FallingSinceSec > 30.0f && WildlifePawn->GetLifeSpan() <= 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Wildlife] %s fell for 30 s with no ground -- removed "
				"(herd=%d home=%s current=%s velocityZ=%.1f)"),
				*WildlifePawn->GetName(), WildlifePawn->HerdGroupId, *HomeLocation.ToString(),
				*WildlifePawn->GetActorLocation().ToString(), Move->Velocity.Z);
			WildlifePawn->SetLifeSpan(0.1f);
			return;
		}
	}

	float NearestSq = FLT_MAX;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* P = PC ? PC->GetPawn() : nullptr;
		if (!P) continue;
		NearestSq = FMath::Min(NearestSq,
			(float)FVector::DistSquared(P->GetActorLocation(), WildlifePawn->GetActorLocation()));
	}
	if (NearestSq == FLT_MAX) return;   // no player pawn yet (loading): leave as is

	bFarFromPlayers = NearestSq > DormantDistance * DormantDistance;
	if (!WildlifePawn->IsDormant() && bFarFromPlayers)
	{
		WildlifePawn->SetDormant(true);   // refuses while falling; retried next check
		if (WildlifePawn->IsDormant())
		{
			StopMovement();
			bMoveOutstanding = false;
			CurrentTarget = nullptr;
		}
	}
	else if (WildlifePawn->IsDormant() && NearestSq < WakeDistance * WakeDistance)
	{
		WaterSource.Reset();
		Pursued.Reset();
		WildlifePawn->SetDormant(false);
		HomeLocation = WildlifePawn->GetActorLocation();
		SetState(EQRWildlifeAIState::Idle);
		DwellUntilSec = Now + FMath::FRandRange(0.0f, IdleDwellMax);
	}

	// Nav tiles only around animals that are awake near a player (the
	// invoker spawns inactive; SetDormant(true) switches it off again).
	if (!WildlifePawn->IsDormant() && !bFarFromPlayers)
	{
		WildlifePawn->SetNavInvokerActive(true);
	}
}


void AQRWildlifeAIController::SetState(EQRWildlifeAIState NewState)
{
	if (!WildlifePawn) return;
	// SetAIState on the pawn already handles speed change + blackboard
	// propagation. Reuse rather than duplicate that logic.
	WildlifePawn->SetAIState(NewState);
}


bool AQRWildlifeAIController::IsPredatorRole() const
{
	return WildlifePawn &&
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Predator;
}


bool AQRWildlifeAIController::IsAmbientRole() const
{
	return WildlifePawn &&
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Ambient;
}


bool AQRWildlifeAIController::IsHazardRole() const
{
	return WildlifePawn &&
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Hazard;
}


bool AQRWildlifeAIController::IsPawnBTDriven() const
{
	// AQRWildlifeBase::BeginPlay calls RunBehaviorTree if BehaviorTree
	// is set. If designer wires one up later, this controller stays
	// quiet and lets the BT drive.
	return WildlifePawn && WildlifePawn->BehaviorTree != nullptr;
}


AActor* AQRWildlifeAIController::ScanForThreat() const
{
	if (!WildlifePawn || !GetWorld()) return nullptr;

	const FVector Origin = WildlifePawn->GetActorLocation();
	const float PerceptionSq = PerceptionRadius * PerceptionRadius;

	AActor* Best = nullptr;
	float BestDistSq = FLT_MAX;

	// Nearby predators count as threats for everyone -- prey runs from any
	// predator; a small predator runs from a noticeably bigger predator
	// ("there's always a bigger fish": the bigger-MassKg rule below).
	const bool bSelfIsPredator =
		WildlifePawn->BehaviorRole == EQRWildlifeBehaviorRole::Predator;
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* Other = *It;
		if (!Other || Other == WildlifePawn || Other->IsDead()) continue;
		if (Other->BehaviorRole != EQRWildlifeBehaviorRole::Predator) continue;
		if (const auto* Shell = Cast<AQRWildlife_ShellmawAmbusher>(Other))
			if (Shell->bIsBuried) continue;
		if (bSelfIsPredator)
		{
			// Predator-on-predator: only meaningfully bigger predators
			// (60%+ heavier) are threatening. A pack of equal-mass wolves
			// shouldn't all flee each other.
			if (Other->MassKg < WildlifePawn->MassKg * 1.6f) continue;
		}

		const float D2 = FVector::DistSquared(Other->GetActorLocation(), Origin);
		if (D2 <= PerceptionSq && D2 < BestDistSq)
		{
			Best = Other;
			BestDistSq = D2;
		}
	}

	// The player counts as a threat too (closest wins) -- but not to a
	// predator. Predators ran this scan first and fled from the player
	// every think, so no predator could ever attack the player (and the
	// close-range player clause in ScanForPrey was unreachable). A hurt
	// predator still runs via Fleeing_Injured. A dead player is no threat.
	if (!bSelfIsPredator)
	{
		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
			if (!PlayerPawn || IsActorDead(PlayerPawn)) continue;
			const float D2 = FVector::DistSquared(PlayerPawn->GetActorLocation(), Origin);
			if (D2 <= PerceptionSq && D2 < BestDistSq)
			{
				Best = PlayerPawn;
				BestDistSq = D2;
			}
		}
	}

	return Best;
}


AActor* AQRWildlifeAIController::ScanForPrey(bool bAmbush) const
{
	if (!WildlifePawn || !GetWorld()) return nullptr;

	const FVector Origin = WildlifePawn->GetActorLocation();
	const float PerceptionSq = PerceptionRadius * PerceptionRadius;

	AActor* Best = nullptr;
	float BestDistSq = FLT_MAX;

	// Huntable = prey/scavenger/ambient, OR a noticeably smaller predator
	// (the "bigger fish" rule -- a pack predator gladly takes a smaller
	// scavenger but not an equal-mass rival).
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
	{
		AQRWildlifeBase* Other = *It;
		if (!Other || Other == WildlifePawn || Other->IsDead()) continue;

		bool bHuntable = false;
		switch (Other->BehaviorRole)
		{
		case EQRWildlifeBehaviorRole::Prey:
		case EQRWildlifeBehaviorRole::Scavenger:
		case EQRWildlifeBehaviorRole::Ambient:
			bHuntable = true;
			break;
		case EQRWildlifeBehaviorRole::Predator:
			// Smaller predators are fair game. 0.6x threshold mirrors the
			// 1.6x threshold in ScanForThreat: A hunts B iff B hunts no A.
			bHuntable = Other->MassKg < WildlifePawn->MassKg * 0.6f;
			break;
		default:
			break;
		}
		if (!bHuntable || Other->IsDormant()) continue;
		if (const auto* Shell = Cast<AQRWildlife_ShellmawAmbusher>(Other))
			if (Shell->bIsBuried) continue;
		if (WildlifePawn->HerdGroupId > 0 && WildlifePawn->HerdGroupId == Other->HerdGroupId) continue;
		if (const auto* Dog = Cast<AQRWildlife_ColonyDog>(Other))
			if (Dog->bFollowHost) continue;

		const float D2 = FVector::DistSquared(Other->GetActorLocation(), Origin);
		if (D2 <= PerceptionSq && D2 < BestDistSq && LineOfSightTo(Other))
		{
			Best = Other;
			BestDistSq = D2;
		}
	}

	if (Best) return Best;

	// The normal 20% player threshold would put a buried Shellmaw's
	// detection point inside its own collision capsule.
	const float CloseRadius = bAmbush ? PerceptionRadius : PerceptionRadius * .20f;
	for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
		if (!PlayerPawn || IsActorDead(PlayerPawn)) continue;
		const double D2 = FVector::DistSquared(PlayerPawn->GetActorLocation(), Origin);
		if (D2 <= CloseRadius * CloseRadius && D2 < BestDistSq && LineOfSightTo(PlayerPawn))
		{
			Best = PlayerPawn;
			BestDistSq = D2;
		}
	}
	return Best;
}


bool AQRWildlifeAIController::CanForage() const
{
	const FName Id = WildlifePawn->SpeciesId;
	// Keep the drifters, burrowers, dog and custom AI on their own routines.
	return Id == TEXT("ANM_RidgebackGrazer") || Id == TEXT("ANM_GlasshornRunner") ||
		Id == TEXT("ANI_SHARDBACK_GRAZER") || Id == TEXT("ANI_SILT_STRIDER") ||
		Id == TEXT("ANI_PILLARBACK_HAULER") || Id == TEXT("ANI_RIDGE_COURSER") ||
		Id == TEXT("ANI_VAULTBACK_DRAY") || Id == TEXT("ANM_AshbackBoar") ||
		Id == TEXT("ANM_ThornhideDray");
}

bool AQRWildlifeAIController::StartWaterTrip(float Now)
{
	NextWaterSec = Now + FMath::FRandRange(28.f,45.f);
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav) return false;
	const FVector Here = WildlifePawn->GetActorLocation();
	const double Feet = Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	double Best = 7000.;
	AQRWaterSource* Choice = nullptr;
	for (TActorIterator<AQRWaterSource> It(GetWorld()); It; ++It)
	{
		if (It->bBrine) continue;
		const FVector Pivot = It->GetActorLocation();
		FVector Point, Facing;
		if (const auto* Creek = Cast<AQRWaterSource_Runoff>(*It))
		{
			const FVector Local = (Here-Pivot)*.01;
			if (FMath::Abs(Local.Y)>192 || FMath::Abs(Local.X-124)>120) continue;
			const auto G = QRForaging::BankGoal(Creek->LayoutSeed,Local.X,Local.Y,FMath::FRandRange(-5.f,5.f));
			Point = Pivot + FVector(G.X,G.Y,G.Z)*100;
			Facing = FVector(G.Facing,0,0);
		}
		else
		{
			Facing = (Pivot-Here).GetSafeNormal2D();
			if (Facing.IsNearlyZero()) Facing = FVector::ForwardVector;
			Point = Pivot-Facing*(It->TargetWidthCm*.5+50);
		}
		const double Distance = FVector::Dist2D(Here,Point);
		if (Distance >= Best || FMath::Abs(Point.Z-Feet)>1800) continue;
		FNavLocation Spot;
		if (!Nav->ProjectPointToNavigation(Point,Spot,FVector(70,70,75)) ||
			FVector::Dist2D(Spot.Location,Point)>55) continue;
		Best = Distance;
		DrinkGoal = Point;
		DrinkFacing = Facing;
		Choice = *It;
	}
	if (!Choice) return false;
	const auto Request = MoveToLocation(DrinkGoal,45.f,false,true,true,false,nullptr,false);
	if (Request == EPathFollowingRequestResult::Failed) return false;
	WaterSource = Choice;
	WaterDeadline = Now + FMath::Clamp(float(Best)/FMath::Max(WildlifePawn->MoveSpeedWalk,50.f)*1.7f+5.f,8.f,65.f);
	SetState(EQRWildlifeAIState::Wandering);
	bMoveOutstanding = true;
	return true;
}

void AQRWildlifeAIController::FinishRoam(float Now)
{
	bMoveOutstanding = false;
	const FVector Here = WildlifePawn->GetActorLocation();
	const double Feet = Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (WaterSource.IsValid() && QRForaging::AtWater(FVector::Dist2D(DrinkGoal,Here),
		DrinkGoal.Z-Feet,!WaterSource->bBrine))
	{
		WildlifePawn->SetActorRotation(DrinkFacing.Rotation());
		SetState(EQRWildlifeAIState::Drinking);
		DwellUntilSec = Now + 4.f;
		NextWaterSec = Now + FMath::FRandRange(95.f,145.f);
		return;
	}
	WaterSource.Reset();
	// Nestweavers skim between glides without joining a land herd or
	// walking to water. Their capsule still follows the ground mesh.
	const bool bDrifter = WildlifePawn->SpeciesId == TEXT("ANI_NESTWEAVER_DRIFTER");
	if ((bDrifter || CanForage()) && Now >= NextGrazeSec && WildlifePawn->GetCharacterMovement()->IsMovingOnGround())
	{
		SetState(EQRWildlifeAIState::Grazing);
		DwellUntilSec = Now + 5.f;
		NextGrazeSec = Now + FMath::FRandRange(13.f,26.f);
		return;
	}
	SetState(EQRWildlifeAIState::Idle);
	DwellUntilSec = Now + FMath::FRandRange(IdleDwellMin, IdleDwellMax);
}

FVector AQRWildlifeAIController::PickWanderTarget() const
{
	if (!WildlifePawn) return HomeLocation;

	const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Dist  = FMath::FRandRange(WanderRadius * 0.3f, WanderRadius);
	FVector Raw = HomeLocation + FVector(
		FMath::Cos(Angle) * Dist,
		FMath::Sin(Angle) * Dist,
		0.0f);

	// Drift toward the local herd, with a short personal-space push.
	// Solitary animals keep their own home range.
	if (WildlifePawn->HerdGroupId && CanForage())
	{
		const FVector Here = WildlifePawn->GetActorLocation();
		FVector Sum = FVector::ZeroVector, Push = FVector::ZeroVector;
		int32 Count = 0;
		for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		{
			if (*It == WildlifePawn.Get() || It->HerdGroupId != WildlifePawn->HerdGroupId ||
				It->SpeciesId!=WildlifePawn->SpeciesId || It->IsDormant() || It->IsDead()) continue;
			const FVector Offset = Here-It->GetActorLocation();
			const double D = Offset.Size2D();
			if (D>3800) continue;
			++Count;
			Sum += It->GetActorLocation();
			if (D<380) Push += Offset.GetSafeNormal2D()*(380-D);
		}
		if (Count) Raw += (Sum/Count-HomeLocation)*.52 + Push.GetClampedToMaxSize(450.);
	}

	// Project to navmesh -- if the point lands on a hill or off-mesh,
	// we get a reachable nearest neighbour instead.
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (Nav)
	{
		FNavLocation Out;
		if (Nav->ProjectPointToNavigation(Raw, Out, FVector(200.0f, 200.0f, 400.0f)))
		{
			return Out.Location;
		}
	}
	return Raw;
}


FVector AQRWildlifeAIController::PickFleeTarget(const AActor* Threat) const
{
	if (!WildlifePawn || !Threat) return HomeLocation;

	FVector Away = WildlifePawn->GetActorLocation() - Threat->GetActorLocation();
	Away.Z = 0.0f;
	if (Away.IsNearlyZero())
	{
		// Threat is exactly on top of us -- pick a random direction.
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		Away = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
	}
	FVector Raw = WildlifePawn->GetActorLocation() + Away.GetSafeNormal() * FMath::Min(SafeFleeDistance,1100.f);

	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (Nav)
	{
		FNavLocation Out;
		if (Nav->ProjectPointToNavigation(Raw, Out, FVector(400.0f, 400.0f, 400.0f)))
		{
			return Out.Location;
		}
	}
	return Raw;
}


void AQRWildlifeAIController::RequestRoam(const FVector& Goal)
{
	// A projection can fail while runtime navigation tiles are building.
	// Short legs let us re-evaluate grades and nearby obstacles.
	const auto Result=MoveToLocation(Goal,70.f,false,true,true,false,nullptr,true);
	if (Result==EPathFollowingRequestResult::Failed ||
		(Result==EPathFollowingRequestResult::AlreadyAtGoal && CurrentTarget))
		SteerAround(Goal);
}

void AQRWildlifeAIController::SteerAround(const FVector& Goal)
{
	const FVector Here=WildlifePawn->GetActorLocation();
	const auto* Move=WildlifePawn->GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround()) return;
	StopMovement();
	const FVector Forward=(Goal-Here).GetSafeNormal2D();
	const FVector Desired=Forward.IsNearlyZero() ? WildlifePawn->GetActorForwardVector() : Forward;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRRoamStep),false,WildlifePawn.Get());
	const int32 Side=FailedLegs%2 ? -1 : 1;
	const int32 First=FMath::Min(FailedLegs,2);
	FailedLegs=FailedLegs<5 ? FailedLegs+1 : 0;
	const float Seconds=GetWorld()->GetTimeSeconds();
	if (FailedLegs>=3 && Seconds>=LogStallAfter)
	{
		LogStallAfter=Seconds+30.f;
		UE_LOG(LogTemp,Log,TEXT("[QRRoam] %s retrying blocked path at %s, state=%d"),
			*WildlifePawn->GetName(),*Here.ToString(),int32(WildlifePawn->AIState));
	}
	for (int32 I=0; I<5; ++I)
	{
		const double Angles[]={0.,40.,-40.,78.,-78.};
		const FVector Dir=Desired.RotateAngleAxis(Angles[(I+First)%5]*Side,FVector::UpVector);
		const FVector Ahead=Here+Dir*220.;
		if (GetWorld()->LineTraceTestByChannel(Here,Ahead,ECC_Pawn,Query)) continue;
		const double Feet=Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByObjectType(Floor,FVector(Ahead.X,Ahead.Y,Feet+130.),
			FVector(Ahead.X,Ahead.Y,Feet-130.),FCollisionObjectQueryParams(ECC_WorldStatic),Query)
			|| !Move->IsWalkable(Floor)) continue;
		Steering=Dir;
		SteerUntil=GetWorld()->GetTimeSeconds()+FMath::Clamp(200.f/FMath::Max(Move->MaxWalkSpeed,100.f),.25f,.85f);
		SetActorTickEnabled(true);
		return;
	}
}

void AQRWildlifeAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!WildlifePawn || WildlifePawn->IsDead() || WildlifePawn->IsDormant() || bFarFromPlayers ||
		GetWorld()->GetTimeSeconds()>=SteerUntil ||
		(WildlifePawn->AIState!=EQRWildlifeAIState::Fleeing &&
		 WildlifePawn->AIState!=EQRWildlifeAIState::Fleeing_Injured &&
		 WildlifePawn->AIState!=EQRWildlifeAIState::Wandering))
	{
		SetActorTickEnabled(false);
		return;
	}
	WildlifePawn->AddMovementInput(Steering,1.f);
}

bool AQRWildlifeAIController::RecoverRoam(float Now,EQRWildlifeAIState State)
{
	const bool bRunning=State==EQRWildlifeAIState::Fleeing || State==EQRWildlifeAIState::Fleeing_Injured;
	if (!bRunning && (State!=EQRWildlifeAIState::Wandering || CurrentTarget))
	{
		ProgressAt=-1.f;
		SetActorTickEnabled(false);
		return false;
	}
	const FVector Here=WildlifePawn->GetActorLocation();
	if (ProgressAt<0 || FVector::DistSquared2D(Here,Checkpoint)>45.*45.)
	{
		Checkpoint=Here;
		ProgressAt=Now;
		FailedLegs=0;
	}
	if (IsActorTickEnabled() && Now<SteerUntil) return true;
	if (Now-ProgressAt<1.75f) return false;
	ProgressAt=Now;
	WaterSource.Reset();
	FoodSite.Reset();
	SteerAround(bRunning && CurrentTarget ? Here+(Here-CurrentTarget->GetActorLocation()) : PickWanderTarget());
	return IsActorTickEnabled();
}

void AQRWildlifeAIController::TryAttack(AActor* Target)
{
	if (!WildlifePawn || !Target) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextAttackAtSec || !LineOfSightTo(Target)) return;
	NextAttackAtSec = Now + AttackIntervalSeconds;

	// Apply damage. If the target is a wildlife pawn, route through its
	// damage handler so death drops + state propagation happens; if it's
	// the player or anything else, use generic UGameplayStatics.
	if (AQRWildlifeBase* OtherWildlife = Cast<AQRWildlifeBase>(Target))
	{
		OtherWildlife->TakeDamage_Wildlife(AttackDamage, WildlifePawn);
	}
	else
	{
		// Player or NPC -- standard UE damage pipeline.
		FDamageEvent DamageEvent;
		Target->TakeDamage(AttackDamage, DamageEvent, this, WildlifePawn);
	}
}


// Called after perception. A genuine threat or pursuit always interrupts
// a meal. Never insert a dead actor into the combat targeting machinery.
bool AQRWildlifeAIController::FollowScent(float Now)
{
	const bool bHunter=IsPredatorRole();
	if (!bHunter && WildlifePawn->BehaviorRole!=EQRWildlifeBehaviorRole::Scavenger) return false;
	const FVector Here=WildlifePawn->GetActorLocation();
	if (!FoodSite.IsValid())
	{
		if (Now<NextScentCheck || Now<RestUntil) return false;
		NextScentCheck=Now+FMath::FRandRange(4.f,7.f);
		auto* Site=AQRCarcassSite::FindFood(GetWorld(),Here,bHunter);
		if (!Site) return false;
		const FVector Goal=Site->GetActorLocation();
		if (MoveToLocation(Goal,95.f,false,true,true,false,nullptr,false)==EPathFollowingRequestResult::Failed)
			return false;
		FoodSite=Site;
		FoodDeadline=Now+FMath::Clamp(float(FVector::Dist2D(Here,Goal))/FMath::Max(WildlifePawn->MoveSpeedWalk,60.f)*2.f+9.f,14.f,80.f);
		EatAt=0;
		bMoveOutstanding=true;
		SetState(EQRWildlifeAIState::Wandering);
		return true;
	}

	const FVector Goal=FoodSite->GetActorLocation();
	const double Feet=Here.Z-WildlifePawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bAtFood=FVector::DistSquared2D(Here,Goal)<175.*175. && FMath::Abs(Feet-Goal.Z)<120.;
	if (FoodSite->HasFood() && Now<FoodDeadline)
	{
		if (!bAtFood && GetMoveStatus()!=EPathFollowingStatus::Idle) return true;
		if (bAtFood)
		{
			if (EatAt<=0)
			{
				StopMovement();
				bMoveOutstanding=false;
				WildlifePawn->SetActorRotation((Goal-Here).GetSafeNormal2D().Rotation());
				SetState(EQRWildlifeAIState::Idle);
				EatAt=Now+4.f;
			}
			if (Now<EatAt) return true;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(QRFeeding),false,WildlifePawn.Get());
			Query.AddIgnoredActor(FoodSite->GetOwner());
			if (!GetWorld()->LineTraceTestByChannel(Here,Goal+FVector(0,0,30),ECC_WorldStatic,Query)
				&& FoodSite->Feed()) NextScentCheck=Now+40.f;
		}
	}
	FoodSite.Reset();
	StopMovement();
	bMoveOutstanding=false;
	SetState(EQRWildlifeAIState::Idle);
	DwellUntilSec=Now+2.f;
	return true;
}

void AQRWildlifeAIController::Think()
{
	// Pre-flight: pawn dead / hazard / BT-driven -- nothing to do.
	if (!WildlifePawn || WildlifePawn->IsDead()) return;
	if (IsHazardRole()) return;
	if (IsPawnBTDriven())
	{
		// A designer-supplied BT is active. Don't fight it.
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// One designated companion must be able to catch up across the
	// dormancy boundary. Retain the normal short threat response.
	if (AQRWildlife_ColonyDog* Dog = Cast<AQRWildlife_ColonyDog>(WildlifePawn))
	{
		if (Dog->bFollowHost)
		{
			const bool bFlee = Dog->AIState == EQRWildlifeAIState::Fleeing ||
				Dog->AIState == EQRWildlifeAIState::Fleeing_Injured;
			if (!bFlee || (CurrentTarget && (Now >= PushedTargetUntilSec || IsActorDead(CurrentTarget))))
			{
				CurrentTarget = nullptr;
				bMoveOutstanding = false;
				NoTargetFleeUntilSec = 0;
				Dog->ThinkCompanion(this, Now);
				return;
			}
			// A blind flee picks its destination relative to home.
			HomeLocation = Dog->GetActorLocation();
			bFarFromPlayers = false;
		}
	}

	// AI LOD: hundreds of animals each running whole-world scans at 4 Hz
	// is the cost; a sleeping animal skips all of it.
	UpdateDormancy(Now);
	// Asleep, or far and not asleep yet (fresh spawn still settling onto
	// the ground): no scans, no wandering.
	if (WildlifePawn->IsDormant() || bFarFromPlayers) { FoodSite.Reset(); return; }
	// Any animal that thinks may path, so it needs nav tiles. Covers a far
	// animal that SetThreatTarget woke (the LOD check that would switch
	// the invoker on is postponed while it reacts). No-op when already on.
	WildlifePawn->SetNavInvokerActive(true);

	const EQRWildlifeAIState CurState = WildlifePawn->AIState;
	const bool bAmbient = IsAmbientRole();
	if (CurrentTarget || (CurState != EQRWildlifeAIState::Wandering && CurState != EQRWildlifeAIState::Drinking))
		WaterSource.Reset();

	// Drop a target the instant it dies, otherwise the predator stands on
	// the corpse swinging forever (the "animal won't die" log spam was a
	// dead target still being attacked). Works for wildlife prey and the
	// player alike.
	if (CurrentTarget)
	{
		// Covers a dead player too (survival component): predators used to
		// keep mauling the player's corpse through the death screen.
		if (IsActorDead(CurrentTarget))
		{
			if (IsPredatorRole()) RestUntil = Now + 12.f;
			Pursued.Reset();
			CurrentTarget = nullptr;
			StopMovement();
			SetState(EQRWildlifeAIState::Idle);
			DwellUntilSec = Now + FMath::FRandRange(IdleDwellMin, IdleDwellMax);
			return;
		}
	}

	// A concealed ambusher never picks a wander path. Let the species
	// override own the snap and the usual threat dispatch own the target.
	if (auto* Shell = Cast<AQRWildlife_ShellmawAmbusher>(WildlifePawn))
	{
		const bool bFlee = CurState == EQRWildlifeAIState::Fleeing_Injured ||
			CurState == EQRWildlifeAIState::Fleeing;
		const auto Action = QRForaging::Ambush(Shell->bIsBuried, bFlee, CurrentTarget != nullptr,
			Now, Shell->SurfacedAt, Shell->ReburyCooldownSeconds, RestUntil);
		if (Action == QRForaging::EAmbush::Surface) Shell->Emerge();
		if (Action == QRForaging::EAmbush::Settle) Shell->Rebury();
		PerceptionRadius = Shell->bIsBuried ? Shell->BuriedDetectionRadius : Shell->SurfacedDetectionRadius;
		if (Shell->bIsBuried)
		{
			if (GetMoveStatus() != EPathFollowingStatus::Idle) StopMovement();
			CurrentTarget = nullptr;
			Pursued.Reset();
			bMoveOutstanding = false;
			SetState(EQRWildlifeAIState::Idle);
			if (Action == QRForaging::EAmbush::Watch)
			{
				if (AActor* Prey = ScanForPrey(true)) Shell->NotifyThreat(Prey);
			}
			return;
		}
		NextAttackAtSec = FMath::Max(NextAttackAtSec, float(Shell->SurfacedAt) + AttackIntervalSeconds);
	}

	// Perception step: refresh CurrentTarget for non-ambient roles.
	// Ambient animals (bone lantern drifters, lantern mite swarms) just
	// wander; they don't react to anything.
	bool bFleeingBiggerFish = false;
	if (!bAmbient)
	{
		if (IsPredatorRole())
		{
			// Bigger-fish check FIRST: even a predator runs from a
			// noticeably bigger predator. ScanForThreat with a predator
			// pawn only returns 1.6x-heavier hunters (and the player when
			// they're closer than that). If something scary is around,
			// switch to flee mode regardless of what we were doing.
			if (AActor* Hunter = ScanForThreat())
			{
				CurrentTarget = Hunter;
				bFleeingBiggerFish = true;
			}
			else if (Now >= RestUntil && CurState != EQRWildlifeAIState::Fleeing &&
			         CurState != EQRWildlifeAIState::Fleeing_Injured &&
			         CurState != EQRWildlifeAIState::Stalking &&
			         CurState != EQRWildlifeAIState::Charging &&
			         CurState != EQRWildlifeAIState::Attacking)
			{
				// Keep a pushed target (damage / herd alert) through its
				// memory window instead of overwriting it with "nothing".
				AActor* Seen = ScanForPrey();
				if (Seen || Now >= PushedTargetUntilSec) CurrentTarget = Seen;
			}
		}
		else
		{
			// Prey & scavenger -- look for threats. Don't repeatedly
			// reset CurrentTarget while already fleeing.
			if (CurState != EQRWildlifeAIState::Fleeing &&
				CurState != EQRWildlifeAIState::Fleeing_Injured)
			{
				// Same memory rule as predators: a herd-mate told about a
				// threat outside its own perception keeps it for a while.
				AActor* Seen = ScanForThreat();
				if (Seen || Now >= PushedTargetUntilSec) CurrentTarget = Seen;
			}
		}
	}

	if (RecoverRoam(Now,CurState)) return;
	if (CurrentTarget || WaterSource.IsValid() ||
		(CurState!=EQRWildlifeAIState::Idle && CurState!=EQRWildlifeAIState::Wandering))
	{
		FoodSite.Reset();
	}
	else if (FollowScent(Now)) return;

	// A predator that just spotted a bigger predator drops everything and
	// bolts -- it's the same behaviour prey runs when threatened.
	if (bFleeingBiggerFish && CurrentTarget && CurState!=EQRWildlifeAIState::Fleeing && CurState!=EQRWildlifeAIState::Fleeing_Injured)
	{
		StopMovement();
		RequestRoam(PickFleeTarget(CurrentTarget));
		SetState(EQRWildlifeAIState::Fleeing);
		bMoveOutstanding = true;
		return;
	}

	// Break pursuit after lost sight or a long chase. Don't cancel an
	// explicit defensive reaction until the pushed-threat memory expires.
	if (CurrentTarget && IsPredatorRole() && (CurState == EQRWildlifeAIState::Stalking ||
		CurState == EQRWildlifeAIState::Charging || CurState == EQRWildlifeAIState::Attacking))
	{
		if (Pursued.Get() != CurrentTarget.Get())
		{
			Pursued = CurrentTarget.Get();
			HuntStart = LastSeen = Now;
		}
		if (LineOfSightTo(CurrentTarget)) LastSeen = Now;
		if (QRForaging::AbandonHunt(Now,LastSeen,HuntStart,PushedTargetUntilSec))
		{
			StopMovement();
			CurrentTarget = nullptr;
			Pursued.Reset();
			RestUntil = DwellUntilSec = Now + 6.f;
			SetState(EQRWildlifeAIState::Idle);
			return;
		}
	}
	else Pursued.Reset();

	// Apply state. Each branch is a single tick of the FSM; movement is
	// driven via MoveToLocation which itself does the navmesh pathing
	// asynchronously over many frames -- we don't tick the actor per
	// frame, just kick a move and re-evaluate on the next think.

	switch (CurState)
	{
	case EQRWildlifeAIState::Idle:
	{
		if (CurrentTarget && !bAmbient)
		{
			SetState(IsPredatorRole()
				? EQRWildlifeAIState::Stalking
				: EQRWildlifeAIState::Alert);
			// Detection edge: let the species react (its override used to
			// run only on herd-mates, never on the animal that saw the
			// threat) and alert the herd. After our SetState so the
			// override's choice wins.
			WildlifePawn->NotifyThreat(CurrentTarget);
			break;
		}
		if (Now >= DwellUntilSec)
		{
			if (CanForage() && Now >= NextWaterSec && StartWaterTrip(Now)) break;
			RequestRoam(PickWanderTarget());
			SetState(EQRWildlifeAIState::Wandering);
			bMoveOutstanding = true;
		}
		break;
	}

	case EQRWildlifeAIState::Wandering:
	{
		if (CurrentTarget && !bAmbient)
		{
			StopMovement();
			SetState(IsPredatorRole()
				? EQRWildlifeAIState::Stalking
				: EQRWildlifeAIState::Alert);
			bMoveOutstanding = false;
			WildlifePawn->NotifyThreat(CurrentTarget);   // detection edge
			break;
		}
		if (WaterSource.IsStale() || (WaterSource.IsValid() && Now>WaterDeadline))
		{
			WaterSource.Reset();
			StopMovement();
		}
		if (GetMoveStatus() == EPathFollowingStatus::Idle) FinishRoam(Now);
		break;
	}

	case EQRWildlifeAIState::Alert:
	{
		if (!CurrentTarget)
		{
			AlertStartSec = 0.0f;
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		// Brief alert before transitioning to flee -- gives the player
		// a beat to read what's happening. ~0.5s from ENTERING the state.
		// (The old check reused the stale idle DwellUntilSec, which could
		// freeze prey ~6.5s or skip the beat entirely.)
		if (AlertStartSec <= 0.0f) AlertStartSec = Now;
		if (Now >= AlertStartSec + 0.5f)
		{
			AlertStartSec = 0.0f;
			RequestRoam(PickFleeTarget(CurrentTarget));
			SetState(EQRWildlifeAIState::Fleeing);
			bMoveOutstanding = true;
			// (The herd was already alerted by NotifyThreat on the
			// detection edge.)
		}
		break;
	}

	case EQRWildlifeAIState::Fleeing:
	case EQRWildlifeAIState::Fleeing_Injured:
	{
		// Hit from OUTSIDE perception (sniped): no CurrentTarget. Flee
		// blind for a fixed window — the old code stood down on the very
		// next 0.25s think, so long-range shots barely moved the animal.
		if (!CurrentTarget)
		{
			if (NoTargetFleeUntilSec <= 0.0f)
			{
				NoTargetFleeUntilSec = Now + BlindFleeSeconds;
				RequestRoam(PickWanderTarget());
				bMoveOutstanding = true;
			}
			if (Now < NoTargetFleeUntilSec)
			{
				if (GetMoveStatus() == EPathFollowingStatus::Idle)
				{
					RequestRoam(PickWanderTarget());
					bMoveOutstanding = true;
				}
				break;
			}
			NoTargetFleeUntilSec = 0.0f;
			// fall through into the stand-down below
		}
		else
		{
			NoTargetFleeUntilSec = 0.0f;
		}

		// Reached safe distance? Stand down. A pushed threat (damage / herd
		// alert) keeps the animal running for its memory window even when
		// the source is already beyond SafeFleeDistance (a long-range shot).
		const bool bPushedLive = Now < PushedTargetUntilSec;
		if (!CurrentTarget ||
			(!bPushedLive &&
			 FVector::DistSquared(CurrentTarget->GetActorLocation(),
			                      WildlifePawn->GetActorLocation()) >
			 SafeFleeDistance * SafeFleeDistance))
		{
			// Re-anchor home wherever we ended up so wandering resumes
			// here rather than dragging us back into the threat zone.
			HomeLocation = WildlifePawn->GetActorLocation();
			CurrentTarget = nullptr;
			SetState(EQRWildlifeAIState::Wandering);
			RequestRoam(PickWanderTarget());
			bMoveOutstanding = true;
			break;
		}
		// Still in danger -- repick flee target periodically.
		if (GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			RequestRoam(PickFleeTarget(CurrentTarget));
			bMoveOutstanding = true;
		}
		break;
	}

	case EQRWildlifeAIState::Stalking:
	{
		if (!CurrentTarget)
		{
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		const float DistSq = FVector::DistSquared(
			CurrentTarget->GetActorLocation(), WildlifePawn->GetActorLocation());

		if (DistSq <= AttackRange * AttackRange)
		{
			StopMovement();
			SetState(EQRWildlifeAIState::Attacking);
			break;
		}
		// Lost line of sight / too far -- give up after the perception
		// 4x buffer.
		if (DistSq > PerceptionRadius * PerceptionRadius * 16.0f && Now >= PushedTargetUntilSec)
		{
			CurrentTarget = nullptr;
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		// If close enough to commit, switch to a faster charge.
		if (DistSq <= (PerceptionRadius * 0.5f) * (PerceptionRadius * 0.5f))
		{
			SetState(EQRWildlifeAIState::Charging);
			MoveToActor(CurrentTarget, /*acceptance*/ AttackRange * 0.5f);
			break;
		}
		if (GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			MoveToActor(CurrentTarget, /*acceptance*/ PerceptionRadius * 0.3f);
		}
		break;
	}

	case EQRWildlifeAIState::Charging:
	{
		if (!CurrentTarget)
		{
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		const float DistSq = FVector::DistSquared(
			CurrentTarget->GetActorLocation(), WildlifePawn->GetActorLocation());
		if (DistSq <= AttackRange * AttackRange)
		{
			StopMovement();
			SetState(EQRWildlifeAIState::Attacking);
			break;
		}
		if (DistSq > PerceptionRadius * PerceptionRadius * 16.0f && Now >= PushedTargetUntilSec)
		{
			CurrentTarget = nullptr;
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		if (GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			MoveToActor(CurrentTarget, /*acceptance*/ AttackRange * 0.5f);
		}
		break;
	}

	case EQRWildlifeAIState::Attacking:
	{
		if (!CurrentTarget)
		{
			SetState(EQRWildlifeAIState::Wandering);
			break;
		}
		const float DistSq = FVector::DistSquared(
			CurrentTarget->GetActorLocation(), WildlifePawn->GetActorLocation());
		if (DistSq > (AttackRange * 1.5f) * (AttackRange * 1.5f))
		{
			// Drifted out -- chase again.
			SetState(EQRWildlifeAIState::Charging);
			break;
		}
		TryAttack(CurrentTarget);
		break;
	}

	case EQRWildlifeAIState::Dead:
	{
		// Nothing to do; pawn's OnDied detaches the controller, but if
		// for some reason we're still possessing, just stop.
		StopMovement();
		break;
	}

	case EQRWildlifeAIState::Grazing:
	case EQRWildlifeAIState::Drinking:
	case EQRWildlifeAIState::Scavenging:
	{
		if (Now >= DwellUntilSec || (CurState==EQRWildlifeAIState::Drinking && !WaterSource.IsValid()))
		{
			WaterSource.Reset();
			SetState(EQRWildlifeAIState::Idle);
			DwellUntilSec = Now;
		}
		// Bail to flee if threat appears.
		if (CurrentTarget && !bAmbient && !IsPredatorRole())
		{
			SetState(EQRWildlifeAIState::Alert);
			DwellUntilSec = Now;
			WildlifePawn->NotifyThreat(CurrentTarget);   // detection edge
		}
		break;
	}

	default:
		break;
	}
}
