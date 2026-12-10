#include "QRNPCMovement.h"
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

	// Lands a capsule centred at Top by sweeping down at most MaxDown.
	// Returns false when nothing walkable is in range.
	bool FindGround(UWorld* W, const FVector& Top, float MaxDown, const FCollisionShape& Shape,
		const FCollisionQueryParams& QP, FVector& OutCentre)
	{
		FHitResult Hit;
		if (!Sweep(W, Hit, Top, Top - FVector(0, 0, MaxDown), Shape, QP)) return false;
		if (Hit.bStartPenetrating) return false;
		if (Hit.ImpactNormal.Z < QRMinWalkableZ) return false;   // too steep to stand on
		OutCentre = Hit.Location + FVector(0, 0, QRClearanceCm);
		return true;
	}
}

EQRNPCMoveResult FQRNPCMovement::StepToward(AActor* Actor, const FVector& Dest,
	float Speed, float DeltaSeconds, float AcceptRadiusCm, const AActor* IgnoreActor, float StepHeightCm)
{
	if (!Actor) return EQRNPCMoveResult::Blocked;
	UWorld* W = Actor->GetWorld();
	if (!W) return EQRNPCMoveResult::Blocked;

	const FVector Cur = Actor->GetActorLocation();
	FVector To = Dest - Cur;
	To.Z = 0.0f;
	const float Dist = To.Size();
	if (Dist <= AcceptRadiusCm) return EQRNPCMoveResult::Arrived;

	const FVector Dir = To / Dist;
	const float StepLen = FMath::Min(Speed * DeltaSeconds, Dist);
	if (StepLen <= KINDA_SMALL_NUMBER) return EQRNPCMoveResult::Blocked;

	float Radius, HalfHeight;
	GetCapsuleSize(Actor, Radius, HalfHeight);
	// Slightly thinner than the real capsule so grazing a wall doesn't
	// count as a hit on every step.
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(
		FMath::Max(Radius - 2.0f, 5.0f), FMath::Max(HalfHeight - 2.0f, 10.0f));
	FCollisionQueryParams QP(SCENE_QUERY_STAT(QRNPCMove), false, Actor);
	if (IgnoreActor) QP.AddIgnoredActor(IgnoreActor);

	// 1. Lifted horizontal sweep, with one slide along a blocking wall.
	// Every contact is backed off by a skin: an exact-contact end left the
	// next sweep starting IN the wall, which either took the step unswept
	// (through the wall) or zeroed the slide (false Blocked on every
	// oblique wall).
	const FVector Lift(0, 0, StepHeightCm);
	const FVector Start = Cur + Lift;
	const FVector Target = Start + Dir * StepLen;

	// False when the sweep starts inside something (OutPen = that component).
	auto SweepAndSlide = [&](const FCollisionQueryParams& Params, FVector& OutEnd,
		const UPrimitiveComponent*& OutPen) -> bool
	{
		FHitResult Hit;
		if (!Sweep(W, Hit, Start, Target, Shape, Params))
		{
			OutEnd = Target;
			return true;
		}
		if (Hit.bStartPenetrating)
		{
			OutPen = Hit.GetComponent();
			OutEnd = Start;
			return false;
		}
		FVector N = Hit.ImpactNormal;
		N.Z = 0.0f;
		N = N.GetSafeNormal();
		const FVector Reached = N.IsNearlyZero()
			? Hit.Location - Dir * QRSkinCm
			: Hit.Location + N * QRSkinCm;
		OutEnd = Reached;
		if (N.IsNearlyZero()) return true;

		FVector Slide = FVector::VectorPlaneProject(Target - Hit.Location, N);
		Slide.Z = 0.0f;
		if (Slide.SizeSquared() <= 1.0f) return true;
		FHitResult SlideHit;
		if (!Sweep(W, SlideHit, Reached, Reached + Slide, Shape, Params))
		{
			OutEnd = Reached + Slide;
		}
		else if (!SlideHit.bStartPenetrating)
		{
			OutEnd = Reached + Slide.GetSafeNormal() * FMath::Max(0.0f, SlideHit.Distance - QRSkinCm);
		}
		return true;
	};

	FCollisionQueryParams MoveQP = QP;
	FVector End = Start;
	const UPrimitiveComponent* Pen = nullptr;
	if (!SweepAndSlide(MoveQP, End, Pen))
	{
		// Starting inside something (spawned into a wall, lifted into a low
		// roof): ignore just that one component and try once more, so the
		// NPC can leave it but still stops on every other wall. Still stuck
		// -> stay put and let the caller's Blocked timers decide.
		const UPrimitiveComponent* Pen2 = nullptr;
		if (Pen)
		{
			MoveQP.AddIgnoredComponent(Pen);
			if (!SweepAndSlide(MoveQP, End, Pen2)) End = Start;
		}
		else
		{
			End = Start;
		}
	}

	// 2. Land: down from the lifted end, at most step height + a drop.
	FVector NewLoc = End - Lift;
	FVector Ground;
	if (FindGround(W, End, StepHeightCm + QRMaxDropCm, Shape, QP, Ground))
	{
		NewLoc = Ground;
	}
	else
	{
		// Ledge or steep face: look further down with a line trace (a
		// short fall). Nothing there -> keep the old height.
		FHitResult Far;
		if (W->LineTraceSingleByChannel(Far, End, End - FVector(0, 0, 3000.0f),
			ECC_Pawn, MoveQP, MakeResponses()) && Far.ImpactNormal.Z >= QRMinWalkableZ)
		{
			NewLoc.Z = Far.ImpactPoint.Z + HalfHeight + QRClearanceCm;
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

	return (Progress < StepLen * 0.15f) ? EQRNPCMoveResult::Blocked : EQRNPCMoveResult::Moved;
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
