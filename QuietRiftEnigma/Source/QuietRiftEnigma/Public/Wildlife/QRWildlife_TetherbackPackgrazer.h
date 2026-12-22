#pragma once
#include "QRWildlifeBase.h"
#include "QRWildlife_TetherbackPackgrazer.generated.h"

class UQRInventoryComponent;
class UQRMountHusbandryComponent;

// ANI_TETHERBACK_PACKGRAZER: long calm grazer with anchor ridges on its back.
// Biomes: BasaltShelf, CraterFloors. One to three.
// Habit: the pack animal. Tamed like a mount but never ridden: F takes its
// lead and it follows, crouch and F loads it. It carries 180 kg (bible) and
// unloads into a depot it stands beside. All of it: QRMountLead.cpp.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRWildlife_TetherbackPackgrazer : public AQRWildlifeBase
{
	GENERATED_BODY()
public:
	AQRWildlife_TetherbackPackgrazer();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TetherbackPackgrazer")
	TObjectPtr<UQRMountHusbandryComponent> Husbandry;

	// What it carries. Saved with the mount record.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TetherbackPackgrazer")
	TObjectPtr<UQRInventoryComponent> Packs;
};
