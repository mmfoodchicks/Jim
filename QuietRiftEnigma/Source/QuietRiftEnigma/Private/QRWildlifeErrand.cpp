// AQRWildlifeAIController, part two: the walk to the camp and home again.
// UQRPredatorDirector says where to; fights and frights go on as in the wild.
#include "QRWildlifeAIController.h"
#include "QRPredatorDirector.h"
#include "QRWildlifeBase.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "NavigationSystem.h"

void AQRWildlifeAIController::DropErrand()
{
	Errand = EErrand::None;
	ErrandGoal.Reset();
	ErrandEatAt = 0.f;
	ErrandBest = TNumericLimits<double>::Max();
	ErrandMark = FVector::ZeroVector;
	ErrandSince = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	ErrandUntil = 0.f;
}

void AQRWildlifeAIController::SendTo(AActor* Goal)
{
	DropErrand();
	if (!Goal) return;
	Errand = EErrand::Goal;
	ErrandGoal = Goal;
}

void AQRWildlifeAIController::SendTo(const FVector& Spot, bool bAway)
{
	DropErrand();
	Errand = bAway ? EErrand::Away : EErrand::Prowl;
	ErrandSpot = Spot;
}

bool AQRWildlifeAIController::CanTouch(const AActor& Goal, FVector& OutSpot, double& OutGap) const
{
	const FVector Here = WildlifePawn->GetActorLocation();
	const UCapsuleComponent* Body = WildlifePawn->GetCapsuleComponent();
	const double Radius = Body->GetScaledCapsuleRadius();
	const double HalfHeight = Body->GetScaledCapsuleHalfHeight();

	// The solid part of it: a store also has a wide sphere to be used from.
	FBox Solid(ForceInit);
	TInlineComponentArray<UPrimitiveComponent*> Parts;
	Goal.GetComponents(Parts);
	for (const UPrimitiveComponent* Part : Parts)
	{
		if (Part && Part->IsCollisionEnabled() && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
			Solid += Part->Bounds.GetBox();
	}
	if (!Solid.IsValid) Solid = FBox::BuildAABB(Goal.GetActorLocation(), FVector(15.0));

	const FVector Edge = Solid.GetClosestPointTo(Here);
	OutGap = FMath::Max(0.0, FVector::Dist2D(Edge, Here) - Radius);
	FVector Out = (Here - Edge).GetSafeNormal2D();
	if (Out.IsNearlyZero()) Out = -WildlifePawn->GetActorForwardVector().GetSafeNormal2D();
	OutSpot = FVector(Edge.X, Edge.Y, Solid.Min.Z + 20.0) + Out * (Radius + 30.0);
	if (OutGap > 140.0 || Here.Z - HalfHeight > Solid.Max.Z + 90.0 || Here.Z + HalfHeight < Solid.Min.Z - 90.0) return false;

	// Not through a wall. The rest of the pack crowding round it is none.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRErrandReach), false, WildlifePawn.Get());
	Query.AddIgnoredActor(&Goal);
	if (Goal.GetOwner()) Query.AddIgnoredActor(Goal.GetOwner());   // the body under a carcass
	FVector At = Solid.GetCenter();
	At.Z = FMath::Max(At.Z, Solid.Min.Z + 35.0);
	for (int32 Try = 0; Try < 6; ++Try)
	{
		FHitResult Between;
		if (!GetWorld()->LineTraceSingleByChannel(Between, Here, At, ECC_WorldStatic, Query)) return true;
		const APawn* Neighbour = Cast<APawn>(Between.GetActor());
		if (!Neighbour) return false;
		Query.AddIgnoredActor(Neighbour);
	}
	return false;
}

void AQRWildlifeAIController::LegTo(const FVector& Spot, double Gap)
{
	// The nav mesh is built 50 m round an animal: further than that it goes
	// by legs of half as much, straight for it.
	constexpr double LegCm = 2500.0;
	FVector Next = Spot;
	if (Gap > LegCm)
	{
		const FVector Here = WildlifePawn->GetActorLocation();
		Next = Here + (Spot - Here).GetSafeNormal2D() * LegCm;
		if (const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
		{
			FNavLocation On;
			if (Nav->ProjectPointToNavigation(Next, On, FVector(400.0, 400.0, 1200.0))) Next = On.Location;
		}
	}
	SetState(EQRWildlifeAIState::Wandering);
	WalkTo(Next);
}

bool AQRWildlifeAIController::RunErrand(float Now, bool bBigger)
{
	UQRPredatorDirector* Keeper = UQRPredatorDirector::Get(this);
	if (!Keeper) { DropErrand(); return false; }

	const EQRWildlifeAIState State = WildlifePawn->AIState;
	const bool bFighting = State == EQRWildlifeAIState::Stalking || State == EQRWildlifeAIState::Charging ||
		State == EQRWildlifeAIState::Attacking;
	if (CurrentTarget && !bBigger && !bFighting && !WasHurtBy(CurrentTarget, Now))
	{
		// On the way home it leaves everybody alone, on the way in the wild
		// animals: it came for something better.
		const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(CurrentTarget.Get());
		if (Errand == EErrand::Away || (Animal && !Keeper->StillWorth(*Animal))) CurrentTarget = nullptr;
	}
	if (CurrentTarget || State == EQRWildlifeAIState::Fleeing || State == EQRWildlifeAIState::Fleeing_Injured)
	{
		// Something nearer to its heart. It has not been standing in front
		// of a wall in the meantime.
		ErrandSince = Now;
		ErrandUntil = 0.f;
		ErrandEatAt = 0.f;
		return false;
	}

	// Whatever it does next, what it was doing before is over.
	FoodSite.Reset();
	WaterSource.Reset();
	const FVector Here = WildlifePawn->GetActorLocation();
	FVector Spot = ErrandSpot;
	double Gap = FVector::Dist2D(Here, Spot);
	AActor* const Goal = ErrandGoal.Get();

	if (Errand == EErrand::Goal)
	{
		if (Keeper->IsLit(Here)) { Keeper->Dazzled(*WildlifePawn, Goal); return true; }
		if (!Goal || !Keeper->StillWorth(*Goal))
		{
			const AQRWildlifeBase* Prey = Cast<AQRWildlifeBase>(Goal);
			if (Prey && Prey->IsDead()) Keeper->Reached(*WildlifePawn, *Goal);
			else Keeper->NextFor(*WildlifePawn);
			return true;
		}
		if (AQRWildlifeBase* Prey = Cast<AQRWildlifeBase>(Goal))
		{
			// Hunted like any other animal once it is near enough to be seen.
			Spot = Prey->GetActorLocation();
			Gap = FVector::Dist2D(Here, Spot);
			if (Gap < FMath::Min(2500.0, double(PerceptionRadius)) && LineOfSightTo(Prey))
			{
				if (IsUnreachable(Prey, Now)) { Keeper->NoWay(*WildlifePawn, Goal); return true; }
				SetState(EQRWildlifeAIState::Stalking);
				WildlifePawn->Voice(AQRWildlifeBase::EVoice::Stalk);
				SetThreatTarget(Prey);
				ErrandSince = Now;
				ErrandUntil = 0.f;
				return true;
			}
		}
		else if (CanTouch(*Goal, Spot, Gap))
		{
			if (ErrandEatAt <= 0.f)
			{
				Halt();
				WildlifePawn->SetActorRotation((Goal->GetActorLocation() - Here).GetSafeNormal2D().Rotation());
				SetState(EQRWildlifeAIState::Scavenging);
				ErrandEatAt = Now + QRPressure::EatSeconds;
			}
			else if (Now >= ErrandEatAt)
			{
				ErrandEatAt = 0.f;
				Keeper->Reached(*WildlifePawn, *Goal);
			}
			return true;
		}
		ErrandEatAt = 0.f;
	}
	else if (Gap < 250.0)
	{
		if (Errand == EErrand::Away)
		{
			// Far enough. It lives here until nobody looks.
			HomeLocation = Here;
			DropErrand();
		}
		else Keeper->NextFor(*WildlifePawn);
		return true;
	}

	if (ErrandUntil <= 0.f)
		ErrandUntil = Now + 40.f + float(Gap) / FMath::Max(0.6f * WildlifePawn->MoveSpeedWalk, 60.f);
	// Headway: nearer than ever, or at least getting about (round a house to
	// its door). Not for ever, though.
	if (Gap < ErrandBest - 60.0 || FVector::DistSquared2D(Here, ErrandMark) > 600.0 * 600.0)
	{
		ErrandBest = FMath::Min(ErrandBest, Gap);
		ErrandMark = Here;
		ErrandSince = Now;
	}
	if (Now - ErrandSince > QRPressure::NoWaySeconds || Now > ErrandUntil)
	{
		Keeper->NoWay(*WildlifePawn, Goal);
		return true;
	}
	LegTo(Spot, Gap);
	return true;
}
