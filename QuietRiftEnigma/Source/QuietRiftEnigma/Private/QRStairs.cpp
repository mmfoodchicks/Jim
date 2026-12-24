#include "QRStairs.h"
#include "QRFramePiece.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace QRStairs
{
	static TArray<TWeakObjectPtr<AQRFramePiece>>& Flights()
	{
		static TArray<TWeakObjectPtr<AQRFramePiece>> All;
		return All;
	}

	static FAt Seen(const AQRFramePiece& From, const FVector& V)
	{
		const FVector L = From.GetActorTransform().InverseTransformPosition(V);
		return { L.X, L.Y, L.Z };
	}

	// The cabin floor under a place, if it is on one.
	static bool FloorUnder(const UWorld& World, const FVector& At, double& OutZ)
	{
		TArray<FHitResult> Hits;
		World.LineTraceMultiByObjectType(Hits, At + FVector(0, 0, 60), At - FVector(0, 0, 200),
			FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(QRStairFloor), false));
		for (const FHitResult& Hit : Hits)
		{
			const AQRFramePiece* Floor = Cast<AQRFramePiece>(Hit.GetActor());
			if (!Floor || !Floor->IsFloor() || Hit.ImpactNormal.Z < 0.7) continue;
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}
		return false;
	}

	static bool InUse(const TWeakObjectPtr<AQRFramePiece>& One, const UWorld* World)
	{
		return One.IsValid() && One->GetWorld() == World && !One->Unfinished();
	}

	void Built(AQRFramePiece& Piece)
	{
		Flights().RemoveAll([](const TWeakObjectPtr<AQRFramePiece>& One) { return !One.IsValid(); });
		Flights().AddUnique(&Piece);
	}

	void Gone(const AQRFramePiece& Piece)
	{
		Flights().RemoveAll([&Piece](const TWeakObjectPtr<AQRFramePiece>& One) { return !One.IsValid() || One.Get() == &Piece; });
	}

	bool Via(const AActor& Who, const FVector& Goal, FVector& OutAim, bool& bOutStraight)
	{
		const UWorld* World = Who.GetWorld();
		if (!World || Flights().Num() == 0) return false;
		const FVector Feet = Who.GetActorLocation() - FVector(0, 0, SoleCm);
		bool bAsked = false, bUpstairs = false;
		FVector There = Goal;
		double Least = TNumericLimits<double>::Max();
		for (const TWeakObjectPtr<AQRFramePiece>& One : Flights())
		{
			if (!InUse(One, World)) continue;
			const FAt Me = Seen(*One, Feet);
			const double Away = FMath::Max(FMath::Abs(Me.X), FMath::Abs(Me.Y));
			if (Away > NearCm) continue;
			// Goals are given as a floor or as the middle of a body; a goal on the
			// same floor is the usual case and costs nothing.
			const bool bHere = Away < Half + 20.0;
			const double Raw = Goal.Z - Feet.Z;
			if (!bHere && Raw > -110.0 && Raw < 200.0) continue;
			if (!bAsked)
			{
				bAsked = true;
				double Z = 0.0;
				if (FloorUnder(*World, Goal, Z)) { There.Z = Z; bUpstairs = true; }
			}
			const FAt Want = Seen(*One, There);
			if (WantsUp(Want.Z) && (!bUpstairs || FMath::Max(FMath::Abs(Want.X), FMath::Abs(Want.Y)) > NearCm)) continue;
			if (!Lead(Me, Want)) continue;
			// As high as the floor above, but out on the hill beside the house?
			double Mine = 0.0;
			if (!bHere && Above(Me) && !FloorUnder(*World, Feet, Mine)) continue;
			const double Walk = OnFlight(Me) ? -1.0 : FMath::Sqrt(Me.X * Me.X + Me.Y * Me.Y) + FMath::Sqrt(Want.X * Want.X + Want.Y * Want.Y);
			if (Walk >= Least) continue;
			Least = Walk;
			const FAt Go = Next(Me, Want, bOutStraight);
			OutAim = One->GetActorTransform().TransformPosition(FVector(Go.X, Go.Y, Go.Z + SoleCm));
		}
		return Least < TNumericLimits<double>::Max();
	}

	double Street(const UWorld& World, const FVector& At)
	{
		TArray<FHitResult> Hits;
		World.LineTraceMultiByObjectType(Hits, At + FVector(0, 0, 60), At - FVector(0, 0, Rise * 4.0),
			FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(QRStairStreet), false));
		double Z = At.Z;
		for (const FHitResult& Hit : Hits)
		{
			// Floors and the ground. A shelf or a bench is nothing to stand on.
			const AActor* What = Hit.GetActor();
			const AQRFramePiece* Piece = Cast<AQRFramePiece>(What);
			if (Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.7 || (Piece && !Piece->IsFloor())) continue;
			Z = Lower(Z, Hit.ImpactPoint.Z);
		}
		return Z;
	}

	bool Reaches(const UWorld* World, const FVector& Here, const FVector& There)
	{
		if (!World || There.Z - Here.Z < 200.0 || FVector::DistSquared2D(Here, There) > FMath::Square(NearCm)) return true;
		double Z = 0.0;
		if (!FloorUnder(*World, There - FVector(0, 0, SoleCm), Z)) return true;
		for (const TWeakObjectPtr<AQRFramePiece>& One : Flights())
		{
			if (!InUse(One, World)) continue;
			const FAt Want = Seen(*One, FVector(There.X, There.Y, Z));
			if (FMath::Abs(Want.Z - Rise) < 90.0 && FMath::Max(FMath::Abs(Want.X), FMath::Abs(Want.Y)) < NearCm) return true;
		}
		return false;
	}
}
