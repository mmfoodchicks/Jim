#include "QRWreckRooms.h"
#include "QRWreckHatch.h"
#include "QRWreckRules.h"
#include "QRWorldGenSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"

namespace QRWreckRooms
{
	namespace
	{
		constexpr double Deep = AQRWreckHatch::HalfDeep, Wide = AQRWreckHatch::HalfWide;
		constexpr double StandCm = 60.0;        // somebody working stands this far off the door
		constexpr double ApartCm = 280.0;       // between two rooms
		constexpr int32 OnHull = 72, Around = 24;   // directions tried, 5 and 15 degrees apart

		// What stops a person, other people and animals left out.
		FCollisionResponseParams Solid()
		{
			FCollisionResponseParams Only;
			Only.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
			Only.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
			return Only;
		}

		bool GroundAt(const UWorld& World, const FVector& At, double Above, double Below, double& OutZ, double Steepest = 0.75)
		{
			FHitResult Hit;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRWreckRoomGround), false);
			if (!World.LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, Above), At - FVector(0.0, 0.0, Below), ECC_Pawn, Query, Solid())
				|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < Steepest) return false;
			OutZ = Hit.ImpactPoint.Z;
			return true;
		}

		// The door's front at Front (any height), looking along Out: is there
		// level ground to stand on, room to stand, and nobody else's door?
		bool Fits(const UWorld& World, const FSite& Site, const FVector& Front, const FVector& Out, double GroundZ,
			bool bRaised, const TArray<FVector>& Taken, FTransform& Place)
		{
			const FVector Foot(Front.X, Front.Y, GroundZ);
			for (const FVector& Other : Taken)
				if (FVector::DistSquared2D(Other, Foot) < FMath::Square(ApartCm)) return false;
			const FVector Stand = Foot + Out * StandCm;
			double Near = 0.0, Under = 0.0;
			if (!GroundAt(World, Foot + Out * 6.0, 120.0, 200.0, Near) || !GroundAt(World, Stand, 120.0, 200.0, Under)
				|| FMath::Abs(Near - Under) > 40.0 || FMath::Abs(Near - GroundZ) > 90.0) return false;
			const FCollisionQueryParams Everything(SCENE_QUERY_STAT(QRWreckRoomStand), false);
			if (World.OverlapBlockingTestByChannel(FVector(Stand.X, Stand.Y, Under + 97.0), FQuat::Identity, ECC_Pawn,
				FCollisionShape::MakeCapsule(34.0f, 88.0f), Everything, Solid())) return false;
			const FQuat Turn = FRotationMatrix::MakeFromX(Out).ToQuat();
			const FVector Middle = FVector(Foot.X, Foot.Y, FMath::Min(Near, Under) - 2.0) - Out * Deep;
			// A tree or a rock in the same place. The wreck itself may touch it.
			FCollisionQueryParams NotTheHull(SCENE_QUERY_STAT(QRWreckRoomBody), false, Site.Host);
			const double Base = bRaised ? AQRWreckHatch::RaisedCm : 0.0;
			if (World.OverlapBlockingTestByChannel(Middle + FVector(0.0, 0.0, Base + 25.0 + AQRWreckHatch::High * 0.5), Turn, ECC_Pawn,
				FCollisionShape::MakeBox(FVector(Deep, Wide, AQRWreckHatch::High * 0.5 - 12.0)), NotTheHull, Solid())) return false;
			Place = FTransform(Turn, Middle);
			return true;
		}

		// A place on the hull's wall in this direction.
		bool OnWall(const UWorld& World, const FSite& Site, double Bearing, bool bRaised, const TArray<FVector>& Taken, FTransform& Place)
		{
			const FVector Dir(FMath::Cos(Bearing), FMath::Sin(Bearing), 0.0);
			const FVector Far = Site.Middle + Dir * (Site.RadiusCm + 300.0);
			const FVector From = Site.bFromInside ? Site.Middle + Dir * 250.0 : Far;
			const FVector To = Site.bFromInside ? Far : Site.Middle;
			double GroundZ = 0.0;
			if (!GroundAt(World, From, 250.0, 400.0, GroundZ)) return false;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRWreckRoomWall), false);
			FHitResult Wall;
			const double Chest = GroundZ + 110.0;
			if (!World.LineTraceSingleByChannel(Wall, FVector(From.X, From.Y, Chest), FVector(To.X, To.Y, Chest), ECC_Pawn, Query, Solid())
				|| Wall.bStartPenetrating || Wall.GetActor() != Site.Host || FMath::Abs(Wall.ImpactNormal.Z) > 0.7) return false;
			const FVector Out = Wall.ImpactNormal.GetSafeNormal2D();
			if (FVector::DotProduct(Out, (From - To).GetSafeNormal2D()) < 0.35) return false;   // a glancing wall

			// Hulls bulge: the door stands off as far as the wall does between
			// knee and head, and not at all where that is a wide step.
			const double Lift = bRaised ? AQRWreckHatch::RaisedCm : 0.0;
			double Nearest = 1.0e6, Farthest = -1.0e6;
			int32 Found = 0;
			for (const double Up : {30.0, 110.0, 190.0})
			{
				const FVector Start = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, GroundZ + Lift + Up) + Out * 220.0;
				FHitResult Skin;
				if (!World.LineTraceSingleByChannel(Skin, Start, Start - Out * 330.0, ECC_Pawn, Query, Solid())
					|| Skin.bStartPenetrating || Skin.GetActor() != Site.Host) continue;
				Nearest = FMath::Min(Nearest, static_cast<double>(Skin.Distance));
				Farthest = FMath::Max(Farthest, static_cast<double>(Skin.Distance));
				++Found;
			}
			if (Found < 2 || Farthest - Nearest > 80.0) return false;
			const FVector Skin = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, GroundZ) + Out * (220.0 - Nearest);
			return Fits(World, Site, Skin + Out * (Deep * 2.0 - 8.0), Out, GroundZ, bRaised, Taken, Place);
		}

		// Torn off and standing by itself, just outside the hull.
		bool InTheOpen(const UWorld& World, const FSite& Site, double Bearing, bool bRaised, const TArray<FVector>& Taken, FTransform& Place)
		{
			const FVector Dir(FMath::Cos(Bearing), FMath::Sin(Bearing), 0.0);
			const FVector Front = Site.Middle + Dir * (Site.RadiusCm + 80.0);
			double GroundZ = 0.0;
			return GroundAt(World, Front + Dir * StandCm, 250.0, 400.0, GroundZ)
				&& Fits(World, Site, Front, Dir, GroundZ, bRaised, Taken, Place);
		}

		// No place is a good one: the most even ground round the wreck will do.
		void Anywhere(const UWorld& World, const FSite& Site, const TArray<FVector>& Taken, FTransform& Place)
		{
			double Least = 1.0e9;
			for (int32 K = 0; K < Around; ++K)
			{
				const double Bearing = FMath::DegreesToRadians(360.0 / Around * K);
				const FVector Dir(FMath::Cos(Bearing), FMath::Sin(Bearing), 0.0);
				const FVector Front = Site.Middle + Dir * (Site.RadiusCm + 80.0);
				double Near = Site.Middle.Z, Under = Site.Middle.Z;
				double Bad = 0.0;
				if (!GroundAt(World, Front, 1500.0, 3000.0, Near, 0.2)) Bad += 2000.0;
				if (!GroundAt(World, Front + Dir * StandCm, 1500.0, 3000.0, Under, 0.2)) Bad += 2000.0;
				Bad += FMath::Abs(Near - Under) + 0.25 * FMath::Abs(Near - Site.Middle.Z);
				for (const FVector& Other : Taken)
					if (FVector::DistSquared2D(Other, Front) < FMath::Square(ApartCm)) Bad += 5000.0;
				if (Bad >= Least) continue;
				Least = Bad;
				Place = FTransform(FRotationMatrix::MakeFromX(Dir).ToQuat(),
					FVector(Front.X, Front.Y, FMath::Min(Near, Under) - 2.0) - Dir * Deep);
			}
		}
	}

	uint32 SeedOf(const AActor* InWorld, const FGuid& Site, const QRWreck::FRoom& Room)
	{
		const UWorld* World = InWorld ? InWorld->GetWorld() : nullptr;
		const UQRWorldGenSubsystem* Land = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		// From strings and numbers only: an FName hashes differently every session.
		const uint32 Mine = HashCombine(GetTypeHash(Site.ToString()), GetTypeHash(FString(ANSI_TO_TCHAR(Room.Id))));
		return HashCombine(Mine, Land ? static_cast<uint32>(Land->WorldSeed) : 0u);
	}

	bool Furnish(const FSite& Site, TArray<TWeakObjectPtr<AQRWreckHatch>>& Standing, bool bLastTry)
	{
		UWorld* World = Site.Host ? Site.Host->GetWorld() : nullptr;
		if (!World || !Site.Host->HasAuthority()) return true;
		TArray<FVector> Taken;
		TSet<int32> Have;
		for (const TWeakObjectPtr<AQRWreckHatch>& Entry : Standing)
			if (const AQRWreckHatch* Hatch = Entry.Get())
			{
				Taken.Add(Hatch->GetActorLocation() + Hatch->GetActorForwardVector() * Deep);
				Have.Add(Hatch->GetRoom());
			}

		const double First = FMath::DegreesToRadians(static_cast<double>(GetTypeHash(Site.Guid.ToString()) % 360u));
		int32 Nth = 0, Missing = 0;
		for (int32 I = 0; I < QRWreck::RoomCount; ++I)
		{
			const QRWreck::FRoom& Room = QRWreck::Rooms[I];
			if (Site.Id != FName(ANSI_TO_TCHAR(Room.Site))) continue;
			const int32 Order = Nth++;
			if (Have.Contains(I) || !QRWreck::InThisWorld(Room, SeedOf(Site.Host, Site.Guid, Room))) continue;

			const bool bRaised = (Room.Tags & QRWreck::TagClimb) != 0;
			FTransform Place;
			bool bFound = false;
			if (Site.Known.IsValidIndex(Order))
			{
				Place = Site.Known[Order];
				bFound = true;
			}
			// Around the wreck in a fixed order: the rooms of one wreck start a
			// third of the way round from each other.
			for (int32 K = 0; K < OnHull + Around && !bFound; ++K)
			{
				const bool bHull = K < OnHull;
				const int32 Turn = bHull ? K : K - OnHull;
				const double Bearing = First + FMath::DegreesToRadians(120.0 * Order
					+ (bHull ? 5.0 : 15.0) * (Turn % 2 ? (Turn + 1) / 2 : -(Turn / 2)));
				bFound = bHull ? OnWall(*World, Site, Bearing, bRaised, Taken, Place)
					: InTheOpen(*World, Site, Bearing, bRaised, Taken, Place);
			}
			if (!bFound && bLastTry && Room.Sure.Num > 0)
			{
				Anywhere(*World, Site, Taken, Place);
				bFound = true;
				UE_LOG(LogTemp, Warning, TEXT("[QRWreck] %s: no good place for %s, it stands on the most even ground there is"),
					*Site.Id.ToString(), ANSI_TO_TCHAR(Room.Id));
			}
			if (!bFound)
			{
				++Missing;
				continue;
			}
			AQRWreckHatch* Hatch = World->SpawnActorDeferred<AQRWreckHatch>(AQRWreckHatch::StaticClass(), Place, Site.Host, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Hatch) continue;
			Hatch->Setup(I, Site.Guid);
			Hatch->FinishSpawning(Place);
			Taken.Add(Place.GetLocation() + Place.GetRotation().GetForwardVector() * Deep);
			Standing.Add(Hatch);
		}
		return Missing == 0;
	}
}
