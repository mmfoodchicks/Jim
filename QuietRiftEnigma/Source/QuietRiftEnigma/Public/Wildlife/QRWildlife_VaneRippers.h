#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_VaneRippers.generated.h"

// PRD_VANE_RIPPERS: pack hunters, knife-thin with vanes along the back.
// Biomes: WindPlains, BasaltShelf. Attack: Scout_Flank_Drag.
// Elite: PRD_VANE_RIPPERS_GALEPACK (QRWildlife_Elites.h).
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_VaneRippers : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_VaneRippers();

	// A bite from beside or behind.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VaneRippers")
	float FlankDamageMultiplier = 1.5f;

	// The whole pack comes from both sides and nobody from the front.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VaneRippers")
	bool bDoubleFlank = false;

	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual float AttackDamageAgainst(const AActor* Target, float Base) const override;

private:
	// The run round to the prey's side: until when, and where to.
	double FlankUntil = 0.0;
	FVector FlankGoal = FVector::ZeroVector;
};
