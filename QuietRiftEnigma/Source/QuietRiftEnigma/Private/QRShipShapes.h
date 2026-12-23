#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;
class USceneComponent;

// The Meridian's Threshold from outside, and a cradle in pod mode, out of plain
// boxes and pipes: what the prologue shows until the ship has models
// (ART_NEEDED.md). X runs along the ship towards the bow; the rings stand round
// it. Centimetres. Each is one component; null only without a host.
namespace QRShipShapes
{
	constexpr double RingRadius = 11200.0;   // to the lowest deck

	UProceduralMeshComponent* RingAhead(AActor* Host, USceneComponent* On, bool bPower);
	// The stub of the spine with the mast the first beacon stands on.
	UProceduralMeshComponent* ForeSpine(AActor* Host, USceneComponent* On, bool bPower);
	// Ring B, tanks and engines, the engines burning.
	UProceduralMeshComponent* AftHalf(AActor* Host, USceneComponent* On);
	// A torn piece of its framework, so long.
	UProceduralMeshComponent* TrussPiece(AActor* Host, USceneComponent* On, double Long);
	// 2.7 m of cradle with its lid shut and a green beacon.
	UProceduralMeshComponent* PodHull(AActor* Host, USceneComponent* On);
	// The small parachute that opens first, over a pod at the origin.
	UProceduralMeshComponent* Drogue(AActor* Host, USceneComponent* On);
}
