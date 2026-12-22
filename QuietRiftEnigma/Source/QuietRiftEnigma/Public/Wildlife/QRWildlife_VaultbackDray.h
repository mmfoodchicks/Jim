#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_VaultbackDray.generated.h"

class UQRInventoryComponent;
class UQRMountHusbandryComponent;

// ANI_VAULTBACK_DRAY — Primary heavy transport mount; dorsal vault depression with harness ribs
// Biomes: CraterFloors, BasaltShelf | Role: Heavy Mount / Cargo
// Elite: ANI_VAULTBACK_DRAY_BASTION, "Stonevault" (QRWildlife_Elites.h)
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_VaultbackDray : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_VaultbackDray();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VaultbackDray")
	TObjectPtr<UQRMountHusbandryComponent> Husbandry;

	// What a pack frame on its back carries. Saved with the mount record.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "VaultbackDray")
	TObjectPtr<UQRInventoryComponent> Packs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VaultbackDray")
	float TamingDifficultyScore = 0.4f;
};
