#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_NestweaverDrifter.generated.h"

class UQRMountHusbandryComponent;

// ANI_NESTWEAVER_DRIFTER: small floater on gliding membrane fins.
// Biomes: CanyonWebs, MossFields | Role: Husbandry/Livestock
// Habit: a tame one lays eggs, 0.6 a day in a pen (bible).
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_NestweaverDrifter : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_NestweaverDrifter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NestweaverDrifter")
	TObjectPtr<UQRMountHusbandryComponent> Husbandry;
};
