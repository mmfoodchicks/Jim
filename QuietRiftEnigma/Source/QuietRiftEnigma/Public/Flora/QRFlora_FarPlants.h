#pragma once
#include "QRHarvestableBase.h"
#include "Flora/QRFlora_MawcapBloom.h"
#include "QRFlora_FarPlants.generated.h"

// The last five plants of the bible (QRPlantRules.h has their numbers and where
// they stand). Bodies are stand-ins from the jungle pack (ART_NEEDED.md).

// PLT_KNIFELEAF_FAN: a fan of stiff glassy blades. Runs of it cut whoever runs
// through; legs in armour are safe. Biomes: GlassDunes, WindPlains.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_KnifeleafFan : public AQRHarvestableBase
{
	GENERATED_BODY()
public:
	AQRFlora_KnifeleafFan();
	virtual void OnHarvest_Implementation(AActor* Harvester) override;
	virtual void Tick(float DeltaTime) override;

private:
	double NextCutAt = 0.0;
};

// PLT_SILK_CYST_VINE: smooth cysts on a creeping vine, full of filament.
// Biome: CanyonWebs.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_SilkCystVine : public AQRHarvestableBase
{
	GENERATED_BODY()
public:
	AQRFlora_SilkCystVine();
};

// PLT_THREADMOLD_SHEET: black mold like painted cloth on the floor of caves and
// ruins. A step on it lifts spores, crouched or not.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_ThreadmoldSheet : public AQRFlora_MawcapBloom
{
	GENERATED_BODY()
public:
	AQRFlora_ThreadmoldSheet();
	virtual void BeginPlay() override;
};

// PLT_EMBER_LACE: foil-thin sheets on stone, medicine or poison. Its sap stings.
// Biomes: RidgeShadows, CraterFloors.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_EmberLace : public AQRHarvestableBase
{
	GENERATED_BODY()
public:
	AQRFlora_EmberLace();
	virtual void OnHarvest_Implementation(AActor* Harvester) override;
};

// PLT_CRYSTAL_LICHEN: plates that pass for mineral until they sweat gel.
// Biomes: HighRims, ColdBasins, caves in cold country.
UCLASS(BlueprintType, Blueprintable)
class QUIETRIFTENIGMA_API AQRFlora_CrystalLichen : public AQRHarvestableBase
{
	GENERATED_BODY()
public:
	AQRFlora_CrystalLichen();
};
