#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_PebbleSkitter.generated.h"

// ANI_PEBBLE_SKITTER: palm-sized swarm prey on ten stilt legs.
// Biomes: BasaltShelf, stone fields. Swarms of 6 to 12 (the bible has up to
// 18; each one takes a place under the live animal cap).
// Habit: the swarm lies still like pebbles while a threat is far and
// scatters all at once when it comes underfoot.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_PebbleSkitter : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_PebbleSkitter();

	virtual void OnThreatDetected_Implementation(AActor* Threat) override;

private:
	// Server clock: the swarm has broken until then.
	double ScatterUntil = 0.0;
};
