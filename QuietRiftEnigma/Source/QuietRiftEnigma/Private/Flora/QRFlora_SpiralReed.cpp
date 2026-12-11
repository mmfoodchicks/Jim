#include "Flora/QRFlora_SpiralReed.h"
#include "Engine/StaticMesh.h"

AQRFlora_SpiralReed::AQRFlora_SpiralReed()
{
	SpeciesId      = FName("PLT_SPIRAL_REED");
	DisplayName    = FText::FromString("Spiral Reed");
	MaxHarvestCharges = ReedCount / 3;
	RegrowthTimeHours = 12.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_SPIRAL_REED.SM_FLR_SPIRAL_REED")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED.SM_PLT_SPIRAL_REED")));
	TargetHeightCm = 160.0f;

	HarvestYields.Add({ FName("MAT_SPIRAL_FIBER"), 2, 4, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.Knife") });
	HarvestYields.Add({ FName("FOD_REED_GRAIN"),   0, 2, 0.5f,  FGameplayTag() });
}
