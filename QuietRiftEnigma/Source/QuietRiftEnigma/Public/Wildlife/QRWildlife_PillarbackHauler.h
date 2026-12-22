#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_PillarbackHauler.generated.h"

// ANI_PILLARBACK_HAULER: the biggest thing on legs; stacked column vertebrae
// with minerals in the cavities along the back. Biomes: BasaltShelf,
// CraterFloors. Elite: ANI_PILLARBACK_TITAN (QRWildlife_Elites.h).
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_PillarbackHauler : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_PillarbackHauler();

	// One stamp hurts everybody near its feet, less with distance. It
	// stamps when something that hurt it, or a hunter, is that close.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PillarbackHauler")
	float StompDamageRadius = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PillarbackHauler")
	float StompDamage = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PillarbackHauler")
	float StompEverySeconds = 5.0f;

	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;

protected:
	void Stamp(double Now);

private:
	double NextStampAt = 0.0;
};
