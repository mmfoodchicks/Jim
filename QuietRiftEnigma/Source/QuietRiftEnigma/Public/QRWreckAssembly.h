#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

/**
 * Codex's multi-mesh wreck sets (Art/Crash/Rib02 Ring B, Art/Crash/Bore03
 * Bore Eight), imported by qr_import_art_packs.py into /Game/Meshes/POIProps.
 * Every piece of a set shares one pivot: the set goes in at ONE transform,
 * scale 1 -- never through the 18 m landmark fitter, never recentred piece
 * by piece. qr.CodexArt 0 turns the sets off (hosts keep their old mesh).
 */
namespace QRWreckAssembly
{
	enum class ESet : uint8
	{
		None      = 0,
		RingB     = 1,   // Galley Three (B3) to Whitebox (B4), 56 m of ring arc
		BoreEight = 2,   // Bore Eight engineering bay, 47 x 26 m
	};

	// qr.CodexArt is on and the set's structural pieces are imported.
	QUIETRIFTENIGMA_API bool IsAvailable(ESet Set);

	// Union bounds of the imported pieces in the set's own space
	// (invalid when nothing is imported). LocalBounds and Build ignore
	// qr.CodexArt: they follow the host's replicated choice, so the host
	// must check IsAvailable before choosing a set.
	QUIETRIFTENIGMA_API FBox LocalBounds(ESet Set);

	// Adds every imported piece under Parent at Relative (scale is
	// forced to 1). Pieces with UCX hulls block and affect navigation;
	// the rest are visual only. Empty when the set is unavailable.
	QUIETRIFTENIGMA_API TArray<UStaticMeshComponent*> Build(AActor* Owner, USceneComponent* Parent,
		ESet Set, const FTransform& Relative);

	// Ring B: the hull rides a 112 m walking radius, so its ends lift
	// about 3.5 m off flat ground. Two basalt flow beds (Shelf04) under
	// the ends carry it. Height of the hull underside above its lowest
	// point at arc distance X (cm).
	inline double RingRise(double XCm)
	{
		constexpr double R = 11200.0;
		const double X = FMath::Min(FMath::Abs(XCm), R);
		return R - FMath::Sqrt(R * R - X * X);
	}
}
