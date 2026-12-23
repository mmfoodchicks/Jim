#pragma once

#include "CoreMinimal.h"
#include "QREdgeRules.h"

class AActor;

// The belt of dust round the world and the wall behind it (QREdgeRules.h), as
// the game asks about them. Every machine lays the same grid, so all of them
// get the same answers. Without a generated world (the ship, a test level)
// there is no edge.
namespace QRWorldEdge
{
	QREdge::FRim RimOf(const UObject* Context);
	inline double OutM(const FVector& At) { return At.Size2D() / 100.0; }

	// 0 on good land, 1 at the wall.
	double Depth(const UObject* Context, const FVector& At);
	// How thick the belt's dust hangs here, 0..1.
	float  Dust(const UObject* Context, const FVector& At);
	// A step as the wind leaves it.
	FVector Lean(const UObject* Context, const FVector& At, const FVector& Wish);
	// "north": the way that leads out from here.
	FString WayOut(const FVector& At);

	// Server. Something carried this one through the wall: back in front of it.
	bool KeepIn(AActor& Who);
	// The first solid ground at or below a spot, 0.5 m of headroom above it.
	bool GroundBelow(const AActor& Who, const FVector& From, double DownCm, FVector& Out);
}
