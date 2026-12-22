#pragma once
#include "Wildlife/QRWildlife_ShellmawAmbusher.h"
#include "QRWildlife_NeedleMaw.generated.h"

class APawn;

// PRD_NEEDLE_MAW: cone buried to its tips and ringed with needle plates.
// Biomes: MossFields, ColdBasins. Alone or two, beside a herd's feeding ground.
// Habit: a trap. It never leaves its spot; a footfall in its ring makes it
// erupt, stab everything in reach once and be gone again within a second.
// Creeping and standing still are safe. The ring of tips is all there is to see.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_NeedleMaw : public AQRWildlife_ShellmawAmbusher
{
	GENERATED_BODY()
public:
	AQRWildlife_NeedleMaw();

	virtual void BeginPlay() override;
	// It answers footfalls, not sightings.
	virtual void OnThreatDetected_Implementation(AActor* /*Threat*/) override {}
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;

protected:
	virtual void ShowBuried(bool bBuried) override;

private:
	// Erupts if anything in the ring can be felt. A hurt one feels everything.
	void Strike(bool bAngry);
	void Stab(APawn* Who);

	float HealthSeen = 0.0f;
	double AngryUntil = 0.0;
	double ReadyAt = 0.0;
};
