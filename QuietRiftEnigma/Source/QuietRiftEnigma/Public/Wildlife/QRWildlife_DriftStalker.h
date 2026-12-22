#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_DriftStalker.generated.h"

// PRD_DRIFT_STALKER: low sled of a body with vent vanes, skimming over the
// ground on gusts. Biomes: WindPlains, GlassDunes. Alone.
// Habit: the longer it runs straight, the faster it gets, until it outruns a
// sprint. A sharp turn spills the speed. Its bite goes for the legs: an
// animal is slowed, a person may break a leg.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_DriftStalker : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_DriftStalker();

	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual void OnAttackLanded(AActor* Target) override;

private:
	double GustScale = 1.0;
	double LastHeading = 0.0;
	double LastThinkAt = 0.0;
};
