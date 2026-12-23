#include "QRWayCheck.h"
#include "QRWayRules.h"
#include "QRCrashClearing.h"
#include "QRWorldGenSubsystem.h"
#include "CollisionQueryParams.h"
#include "Engine/Brush.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace QRWayCheck
{
	// tan 50 degrees: animals climb that much, players a little more.
	static constexpr double Climb = 1.19;
	static constexpr int32 Tries = 4;          // cells of one kind to try
	static constexpr int32 ApartCells = 8;

	struct FGoal
	{
		FName Name;
		bool bBand = false;
		EQRDepthBand Band = EQRDepthBand::Surface;
		bool Is(const FQRWorldCell& C) const { return bBand ? C.DepthBand == Band : C.MacroBiome == Name; }
	};

	// One line of ground, sample by sample.
	struct FGround
	{
		UWorld* World = nullptr;
		double StepCm = 200.0;

		bool HeightAt(double X, double Y, double& Z) const
		{
			FCollisionObjectQueryParams Objects(ECC_WorldStatic);
			Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(QRWayGround), false);
			FHitResult Hit;
			if (!World->LineTraceSingleByObjectType(Hit, FVector(X, Y, 100000.0), FVector(X, Y, -100000.0), Objects, Query)) return false;
			const AActor* On = Hit.GetActor();
			const AQRCrashClearing* Site = Cast<AQRCrashClearing>(On);
			// A tree, a wreck or a wall can be walked round: no word about the ground.
			if (On && ((Site && Site->IsTerrain(Hit.GetComponent())) || On->IsA<AStaticMeshActor>() || On->IsA<ABrush>()
				|| On->GetClass()->GetName().Contains(TEXT("Landscape")))) Z = Hit.ImpactPoint.Z;
			return true;
		}

		bool Line(const FVector2D& A, const FVector2D& B) const
		{
			const int32 Count = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(A, B) / StepCm));
			double Last = TNumericLimits<double>::Max(), Since = 0.0;
			for (int32 I = 0; I <= Count; ++I)
			{
				const FVector2D At = FMath::Lerp(A, B, double(I) / Count);
				double Z = TNumericLimits<double>::Max();
				if (!HeightAt(At.X, At.Y, Z)) return false;   // a hole
				Since += StepCm;
				if (Z == TNumericLimits<double>::Max()) continue;
				if (Last != TNumericLimits<double>::Max() && FMath::Abs(Z - Last) > Climb * Since) return false;
				Last = Z;
				Since = 0.0;
			}
			return true;
		}
	};

	void Run(UWorld* World, double Seconds, bool bList)
	{
		const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		if (!Grid || !Grid->bGenerated || Grid->Cells.Num() == 0) return;
		const int32 W = Grid->GridW, H = Grid->GridH;
		int32 Sx = 0, Sy = 0;
		if (!Grid->WorldToCell(Grid->GetSurfaceStartXY(), Sx, Sy)) return;
		const int32 Start = Sy * W + Sx;
		const double Begun = FPlatformTime::Seconds();
		const double CellCm = Grid->CellSizeMeters * 100.0;

		TArray<FGoal> Goals;
		static const TCHAR* const Bands[] = {TEXT("the surface"), TEXT("the middle depth"), TEXT("the deep"), TEXT("the Remnant depth")};
		for (const TPair<EQRDepthBand, FQRBiomeBandPool>& Pool : Grid->BandPools)
		{
			Goals.Add({FName(Bands[FMath::Clamp(int32(Pool.Key), 0, 3)]), true, Pool.Key});
			for (const FName& Biome : Pool.Value.Biomes)
				if (!Goals.ContainsByPredicate([&Biome](const FGoal& G) { return !G.bBand && G.Name == Biome; })) Goals.Add({Biome, false, Pool.Key});
		}

		const FName Belt(TEXT("HazardBelt"));
		const auto Middle = [&](int32 Cell)
		{
			return FVector2D((Cell % W - W * 0.5 + 0.5) * CellCm, (Cell / W - H * 0.5 + 0.5) * CellCm);
		};
		// Finer than the ground is made: 2 m on the test plate, 8 m on 64 km.
		const FGround Ground{World, FMath::Clamp(double(Grid->WorldMapSizeKm) / 8.0, 2.0, 8.0) * 100.0};
		QRWays::FSearch Search(W, H);
		const auto May = [&](int Cell) { return Grid->Cells[Cell].MacroBiome != Belt; };
		const auto Stop = [&] { return FPlatformTime::Seconds() - Begun > Seconds; };
		const auto Walks = [&](int A, int B)
		{
			// The straight line, and one a quarter of a cell to either hand.
			const FVector2D P = Middle(A), Q = Middle(B);
			const FVector2D Aside = FVector2D(-(Q - P).Y, (Q - P).X) * 0.25;
			return Ground.Line(P, Q) || Ground.Line(P + Aside, Q + Aside) || Ground.Line(P - Aside, Q - Aside);
		};

		int32 Reached = 0, Left = 0;
		std::vector<int> Way;
		for (const FGoal& Goal : Goals)
		{
			TArray<int32> Failed;
			bool bSome = false, bDone = false;
			while (!bDone && Failed.Num() < Tries && !Stop())
			{
				// The nearest cell of the kind, well away from those that failed.
				int32 Nearest = INDEX_NONE;
				int32 Best = MAX_int32;
				for (int32 I = 0; I < Grid->Cells.Num(); ++I)
				{
					if (!May(I) || !Goal.Is(Grid->Cells[I])) continue;
					const int32 D = FMath::Abs(I % W - Sx) + FMath::Abs(I / W - Sy);
					if (D < Best && !Failed.ContainsByPredicate([&](int32 F) { return FMath::Abs(F % W - I % W) + FMath::Abs(F / W - I / W) < ApartCells; }))
					{
						Best = D;
						Nearest = I;
					}
				}
				if (Nearest == INDEX_NONE) break;
				bSome = true;
				const QRWays::EFound Found = Search.Find(Start, Nearest, May, Walks, Stop, Way);
				if (Found == QRWays::EFound::OutOfTime) break;
				if (Found == QRWays::EFound::Yes)
				{
					bDone = true;
					if (bList) UE_LOG(LogTemp, Log, TEXT("[QRWays] %s: %.1f km on foot"), *Goal.Name.ToString(), (Way.size() - 1) * CellCm / 100000.0);
				}
				else Failed.Add(Nearest);
			}
			if (bDone) ++Reached;
			else if (!bSome && !Stop())
			{
				UE_LOG(LogTemp, Warning, TEXT("[QRWays] this world has no %s (seed %d)"), *Goal.Name.ToString(), Grid->WorldSeed);
			}
			else if (Stop()) ++Left;
			else
			{
				const FVector2D At = Middle(Failed.Num() ? Failed[0] : Start) / 100.0;
				UE_LOG(LogTemp, Warning, TEXT("[QRWays] no way on foot from the start to %s (seed %d), nearest at %.0f, %.0f m"),
					*Goal.Name.ToString(), Grid->WorldSeed, At.X, At.Y);
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[QRWays] %d of %d depths and kinds of land can be walked to from the start%s (%d stretches of ground, %d too steep, %.0f ms)"),
			Reached, Goals.Num(), Left > 0 ? *FString::Printf(TEXT(", %d not looked at in time"), Left) : TEXT(""),
			Search.Asked, Search.Blocked, (FPlatformTime::Seconds() - Begun) * 1000.0);
	}

	static void WaysCommand(const TArray<FString>& Args, UWorld* World) { Run(World, 10.0, true); }
	static FAutoConsoleCommandWithWorldAndArgs WaysConsoleCommand(
		TEXT("qr.Ways"),
		TEXT("Is there a way on foot from the start to every depth and every kind of land? The answer is in the log (host)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WaysCommand));
}
