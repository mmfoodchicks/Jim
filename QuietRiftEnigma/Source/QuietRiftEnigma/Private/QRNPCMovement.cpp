#include "QRNPCMovement.h"
#include "QRNPCStep.h"
#include "QRWayfinder.h"
#include "QRStairs.h"
#include "GameFramework/Actor.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "CollisionQueryParams.h"

namespace
{
	constexpr float QRClearanceCm = 2.5f;    // keep the capsule off the seams
	constexpr float QRSkinCm      = 1.5f;    // gap left between capsule and a wall it hit
	constexpr float QRMaxDropCm   = 150.0f;  // per step; more = a fall
	constexpr float QRMinWalkableZ = 0.55f;  // ~57 degrees
	constexpr float QRLowLiftCm   = 10.0f;   // where there is no head room for a real step

	void GetCapsuleSize(const AActor* Actor, float& OutRadius, float& OutHalfHeight)
	{
		OutRadius = 40.0f;
		OutHalfHeight = 90.0f;   // AQRNPCActor capsule
		if (const UCapsuleComponent* Cap = Cast<UCapsuleComponent>(Actor->GetRootComponent()))
		{
			OutRadius     = Cap->GetScaledCapsuleRadius();
			OutHalfHeight = Cap->GetScaledCapsuleHalfHeight();
		}
	}

	FCollisionResponseParams MakeResponses()
	{
		FCollisionResponseParams RP;
		RP.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);         // other pawns
		RP.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);  // ragdolls / loose props
		return RP;
	}

	bool Sweep(UWorld* W, FHitResult& Hit, const FVector& From, const FVector& To,
		const FCollisionShape& Shape, const FCollisionQueryParams& QP)
	{
		return W->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, Shape, QP, MakeResponses());
	}
}

FQRNPCStep::FQRNPCStep(const AActor& Who, const AActor* Ignore)
	: World(Who.GetWorld()), Query(SCENE_QUERY_STAT(QRNPCMove), false, &Who)
{
	float Radius;
	GetCapsuleSize(&Who, Radius, HalfHeight);
	// Slightly thinner than the real capsule so grazing a wall doesn't
	// count as a hit on every step.
	Shape = FCollisionShape::MakeCapsule(FMath::Max(Radius - 2.0f, 5.0f), FMath::Max(HalfHeight - 2.0f, 10.0f));
	if (Ignore) Query.AddIgnoredActor(Ignore);
}

// A level sweep with one slide along a blocking wall. Every contact is backed
// off by a skin: an exact-contact end left the next sweep starting IN the wall,
// which either took the step unswept (through the wall) or zeroed the slide
// (false Blocked on every oblique wall).
FVector FQRNPCStep::Slide(const FVector& Start, const FVector& Way) const
{
	const FVector Target = Start + Way;
	FCollisionQueryParams Params = Query;
	for (int32 Attempt = 0; Attempt < 2; ++Attempt)
	{
		FHitResult Hit;
		if (!Sweep(World, Hit, Start, Target, Shape, Params)) return Target;
		if (Hit.bStartPenetrating)
		{
			// Starting inside something (spawned into a wall, lifted into a low
			// roof): ignore just that one component and try once more, so the
			// NPC can leave it but still stops on every other wall. Still stuck
			// -> stay put and let the caller's Blocked timers decide.
			if (!Hit.GetComponent()) return Start;
			Params.AddIgnoredComponent(Hit.GetComponent());
			continue;
		}
		FVector N = Hit.ImpactNormal;
		N.Z = 0.0f;
		N = N.GetSafeNormal();
		if (N.IsNearlyZero()) return Hit.Location - Way.GetSafeNormal() * QRSkinCm;
		const FVector Reached = Hit.Location + N * QRSkinCm;

		FVector Along = FVector::VectorPlaneProject(Target - Hit.Location, N);
		Along.Z = 0.0f;
		if (Along.SizeSquared() <= 1.0f) return Reached;
		FHitResult SlideHit;
		if (!Sweep(World, SlideHit, Reached, Reached + Along, Shape, Params)) return Reached + Along;
		if (SlideHit.bStartPenetrating) return Reached;
		return Reached + Along.GetSafeNormal() * FMath::Max(0.0f, SlideHit.Distance - QRSkinCm);
	}
	return Start;
}

// Lands a capsule centred at Top by sweeping down at most MaxDown.
// Returns false when nothing walkable is in range.
bool FQRNPCStep::Land(const FVector& Top, float MaxDown, FVector& Out) const
{
	FHitResult Hit;
	if (!Sweep(World, Hit, Top, Top - FVector(0, 0, MaxDown), Shape, Query)) return false;
	if (Hit.bStartPenetrating) return false;
	if (Hit.ImpactNormal.Z < QRMinWalkableZ) return false;   // too steep to stand on
	Out = Hit.Location + FVector(0, 0, QRClearanceCm);
	return true;
}

bool FQRNPCStep::Take(const FVector& From, const FVector& Way, float HighCm, float DropCm, FVector& Out) const
{
	// Lifted, so that a kerb or a root is no wall. A doorway is 2.2 m high and
	// has no room for that: then just off the ground, whichever gets further.
	float LiftCm = HighCm;
	FVector End = Slide(From + FVector(0, 0, HighCm), Way);
	if (HighCm > QRLowLiftCm && FVector::DistSquared2D(End, From) < 0.25 * Way.SizeSquared2D())
	{
		const FVector Low = Slide(From + FVector(0, 0, QRLowLiftCm), Way);
		if (FVector::DistSquared2D(Low, From) > FVector::DistSquared2D(End, From))
		{
			End = Low;
			LiftCm = QRLowLiftCm;
		}
	}
	if (Land(End, LiftCm + DropCm, Out)) return true;
	Out = End - FVector(0, 0, LiftCm);
	return false;
}

bool FQRNPCStep::Stand(const FVector& At, float UpCm, float DownCm, FVector& Out) const
{
	return Land(At + FVector(0, 0, UpCm), UpCm + DownCm, Out);
}

bool FQRNPCStep::Clear(const FVector& From, const FVector& To) const
{
	if (FMath::Abs(To.Z - From.Z) > 60.0) return false;
	const FVector Lift(0, 0, QRLowLiftCm + 15.0);
	FHitResult Hit;
	return !Sweep(World, Hit, From + Lift, To + Lift, Shape, Query);
}

EQRNPCMoveResult FQRNPCMovement::StepToward(AActor* Actor, const FVector& Dest,
	float Speed, float DeltaSeconds, float AcceptRadiusCm, const AActor* IgnoreActor, float StepHeightCm, bool bFindWay)
{
	if (!Actor) return EQRNPCMoveResult::Blocked;
	UWorld* W = Actor->GetWorld();
	if (!W) return EQRNPCMoveResult::Blocked;

	const FVector Cur = Actor->GetActorLocation();
	// Another floor: the stairs first. Then the goal is where those are.
	FVector Want = Dest;
	bool bStraight = false;
	const bool bStairs = QRStairs::Via(*Actor, Dest, Want, bStraight);
	if (bStairs)
	{
		bFindWay = !bStraight;
		AcceptRadiusCm = 1.0f;
	}
	else if (FVector::Dist2D(Dest, Cur) <= AcceptRadiusCm)
	{
		QRWayfinder::Forget(*Actor);
		return EQRNPCMoveResult::Arrived;
	}

	// Straight there, or to the next point of the way round (QRWayfinder.h).
	FVector To = (bFindWay ? QRWayfinder::Aim(*Actor, Want) : Want) - Cur;
	To.Z = 0.0f;
	const float Dist = To.Size();
	const FVector Dir = Dist > KINDA_SMALL_NUMBER ? To / Dist : FVector::ZeroVector;
	const float StepLen = FMath::Min(Speed * DeltaSeconds, Dist);
	if (StepLen <= KINDA_SMALL_NUMBER) return EQRNPCMoveResult::Blocked;

	const FQRNPCStep Body(*Actor, IgnoreActor);
	FVector NewLoc;
	if (!Body.Take(Cur, Dir * StepLen, StepHeightCm, QRMaxDropCm, NewLoc))
	{
		// Ledge or steep face: look further down with a line trace (a
		// short fall). Nothing there -> keep the old height.
		FHitResult Far;
		const FVector Top = NewLoc + FVector(0, 0, StepHeightCm);
		if (W->LineTraceSingleByChannel(Far, Top, Top - FVector(0, 0, 3000.0f),
			ECC_Pawn, Body.Query, MakeResponses()) && Far.ImpactNormal.Z >= QRMinWalkableZ)
		{
			NewLoc.Z = Far.ImpactPoint.Z + Body.HalfHeight + QRClearanceCm;
		}
		else
		{
			NewLoc.Z = Cur.Z;
		}
	}

	const float Progress = FVector::Dist2D(NewLoc, Cur);
	Actor->SetActorLocation(NewLoc);
	FVector Face = NewLoc - Cur;
	Face.Z = 0.0f;
	if (Face.SizeSquared() < 1.0f) Face = Dir;
	Actor->SetActorRotation(FRotator(0.0f, Face.Rotation().Yaw, 0.0f));

	const bool bMoved = Progress >= StepLen * 0.15f;
	// Still looking for a way round: not hopeless yet.
	const bool bLooking = bFindWay && QRWayfinder::Note(*Actor, Want, Speed, bStairs ? 60.0f : AcceptRadiusCm, IgnoreActor);
	return bMoved || bLooking ? EQRNPCMoveResult::Moved : EQRNPCMoveResult::Blocked;
}

void FQRNPCMovement::SnapToGround(AActor* Actor, const AActor* IgnoreActor)
{
	if (!Actor) return;
	UWorld* W = Actor->GetWorld();
	if (!W) return;
	float Radius, HalfHeight;
	GetCapsuleSize(Actor, Radius, HalfHeight);
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRNPCSnap), false, Actor);
	if (IgnoreActor) QP.AddIgnoredActor(IgnoreActor);
	const FVector Loc = Actor->GetActorLocation();
	FHitResult Hit;
	if (W->LineTraceSingleByChannel(Hit, Loc + FVector(0, 0, 500.0f), Loc - FVector(0, 0, 5000.0f),
		ECC_Pawn, QP, MakeResponses()))
	{
		Actor->SetActorLocation(FVector(Loc.X, Loc.Y, Hit.ImpactPoint.Z + HalfHeight + QRClearanceCm));
	}
}
