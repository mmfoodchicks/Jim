#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_SutureWisp.generated.h"

// PRD_SUTURE_WISP: ambush hunter with a ribbon body, oil sheen and a tail of
// filaments. Biomes: RidgeShadows, CanyonWebs. Attack: Lunge_Bind.
// Elite: PRD_SUTURE_WISP_PRIME (QRWildlife_Elites.h).
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_SutureWisp : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_SutureWisp();

	// It throws filaments round the legs of what it hunts and closes in while
	// they hold. Needs a clear line, and a pause between two throws.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SutureWisp")
	float BindRangeCm = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SutureWisp")
	float BindSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SutureWisp")
	float BindEverySeconds = 12.0f;

	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual void OnThreatDetected_Implementation(AActor* Threat) override;
	virtual void OnDied_Implementation(AActor* Killer) override;

private:
	void Throw(AActor* At);
	double NextBindAt = 0.0;
	TWeakObjectPtr<class AQRCharacter> Held;
};
