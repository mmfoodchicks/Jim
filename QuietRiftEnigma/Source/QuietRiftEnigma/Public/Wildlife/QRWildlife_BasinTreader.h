#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_BasinTreader.generated.h"

// ANI_BASIN_TREADER: wide disc body on eight piston legs; reads like
// moving machinery. Biomes: ColdBasins, WindPlains. Herds of 2 to 6.
// Habit: placid. Its herds move from pasture to pasture (QRHerdRules.h).
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_BasinTreader : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_BasinTreader();

	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
};
