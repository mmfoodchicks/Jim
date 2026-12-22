#pragma once
#include "Wildlife/QRWildlife_ShellmawAmbusher.h"
#include "QRWildlife_SiltHounds.generated.h"

// PRD_SILT_HOUNDS: flat marsh hunter with stabbing limbs. One actor is one
// hound. Biomes: WetBasins, ShallowFens. Packs of 3 to 7, at the water pools.
// Habit: the pack lies in the mud with only its backs showing. Step near one
// and it calls the whole pack up at once. The burst nearly keeps up with a
// sprint for three seconds; after that a walking person is faster.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_SiltHounds : public AQRWildlife_ShellmawAmbusher
{
	GENERATED_BODY()
public:
	AQRWildlife_SiltHounds();

	virtual void BeginPlay() override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;

protected:
	virtual void ShowBuried(bool bBuried) override;

private:
	void CallPack(AActor* Threat, double Now);

	float HealthSeen = 0.0f;
	// Server clock: a mate has risen and called until then.
	double CalledUntil = 0.0;
};
