#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_Crackrunner.generated.h"

// ANI_CRACKRUNNER: small solitary prey of the thermal cracks.
// Biomes: ThermalCracks, BasaltShelf. Alone.
// Habit: crawls, then curls into a hoop and rolls when chased. Fast
// downhill, poor uphill.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_Crackrunner : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_Crackrunner();

	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
};
