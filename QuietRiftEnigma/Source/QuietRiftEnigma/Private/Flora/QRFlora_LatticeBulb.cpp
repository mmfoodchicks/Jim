#include "Flora/QRFlora_LatticeBulb.h"
#include "Engine/StaticMesh.h"

AQRFlora_LatticeBulb::AQRFlora_LatticeBulb()
{
	SpeciesId      = FName("PLT_LATTICE_BULB");
	DisplayName    = FText::FromString("Lattice Bulb");
	MaxHarvestCharges = BulbCount;
	RegrowthTimeHours = 18.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Flora/SM_PLT_LATTICE_BULB.SM_PLT_LATTICE_BULB")));
	TargetHeightCm = 70.0f;

	HarvestYields.Add({ FName("FOD_LATTICE_TUBER"), 1, 2, 1.0f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_HOLLOW_SHELL"),   0, 1, 0.4f,  FGameplayTag() });
}
