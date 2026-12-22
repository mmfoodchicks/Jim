#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_MilkbladderHerdling.generated.h"

// ANI_MILKBLADDER_HERDLING: docile herd animal with a milk bladder.
// Biomes: MeltlineEdges, WindPlains. Herds of 4 to 10.
// Habit: lets a person who is not running walk up, and gives milk on F:
// 0.9 a day each (bible). Latchfin Mites on it stop the milk.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_MilkbladderHerdling : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_MilkbladderHerdling();

	// What one milking gives (the living animal, not the carcass).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilkbladderHerdling")
	TArray<FQRWildlifeDrop> MilkDrops;

	// Server, called by a Latchfin Mite on this animal.
	void NoteMites(double Now) { MitesUntil = Now + 4.0; }

	virtual void BeginPlay() override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual bool ToleratesPerson(const APawn* Person, bool bHurtByThem) const override;
	virtual bool CanInteract_Implementation(AQRCharacter* By) const override;
	virtual FText GetInteractPrompt_Implementation(AQRCharacter* By) const override;
	virtual void Interact_Implementation(AQRCharacter* By) override;

private:
	// Game hours. Server only; a wild herd is not saved.
	double LastMilkedHour = -1.0;
	double MitesUntil = 0.0;
};
