#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_BoneLantern.generated.h"

class UPointLightComponent;

// ANI_BONE_LANTERN: floating gas bladder with a cold blue light.
// Biomes: any, near carcasses. Alone or in threes.
// Habit: a night scavenger. Dark and almost still by day; at night it
// lights up and drifts wide, to carrion when there is some.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_BoneLantern : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_BoneLantern();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "BoneLantern")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Glowing, Category = "BoneLantern")
	bool bGlowing = false;

	UFUNCTION()
	void OnRep_Glowing();

	virtual void BeginPlay() override;
	virtual bool SpeciesThink(AQRWildlifeAIController& Brain, float Now) override;
	virtual void OnDied_Implementation(AActor* Killer) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
