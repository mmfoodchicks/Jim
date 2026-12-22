#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_RidgeCourser.generated.h"

class UQRInventoryComponent;
class UQRMountHusbandryComponent;

// ANI_RIDGE_COURSER — Primary fast mount; long-bodied six-limbed runner with vane tail
// Biomes: WindPlains, BasaltShelf, RidgeShadows | Role: Mount
// Elite: ANI_RIDGE_COURSER_STORMLINE, "Gale" (QRWildlife_Elites.h)
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_RidgeCourser : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_RidgeCourser();

	// Taming, stress and riding all live here.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RidgeCourser")
	TObjectPtr<UQRMountHusbandryComponent> Husbandry;

	// What a pack frame on its back carries. Saved with the mount record.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RidgeCourser")
	TObjectPtr<UQRInventoryComponent> Packs;

	// Ridden run speed as a multiple of its walk (set on Husbandry).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RidgeCourser")
	float MountedSpeedMultiplier = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RidgeCourser")
	float TamingDifficultyScore = 0.6f;

	UFUNCTION(BlueprintCallable, Category = "RidgeCourser")
	bool TryMount(AActor* Rider);

	UFUNCTION(BlueprintCallable, Category = "RidgeCourser")
	void Dismount();
};
