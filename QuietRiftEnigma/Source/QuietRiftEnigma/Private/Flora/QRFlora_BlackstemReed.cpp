#include "Flora/QRFlora_BlackstemReed.h"
#include "Engine/StaticMesh.h"

AQRFlora_BlackstemReed::AQRFlora_BlackstemReed()
{
	SpeciesId      = FName("PLT_BlackstemReed");
	DisplayName    = FText::FromString("Blackstem Reed");
	PreferredBiome = EQRBiomeType::RiverFlat;
	MaxHarvestCharges = 8;
	RegrowthTimeHours = 12.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_BLACKSTEM_REED.SM_FLR_BLACKSTEM_REED")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_LongLeaf_Bush1.SM_Jungle_LongLeaf_Bush1")));
	TargetHeightCm = 140.0f;

	HarvestYields.Add({ FName("MAT_REED_FIBER"),   3, 6, 1.0f,   FGameplayTag() });
	HarvestYields.Add({ FName("MAT_REED_THATCH"),  2, 4, 0.9f,   FGameplayTag() });
	HarvestYields.Add({ FName("MAT_REED_STALK"),   1, 3, 0.8f,   FGameplayTag() });
	HarvestYields.Add({ FName("FOD_REED_PORRIDGE"), 0, 1, 0.3f,  FGameplayTag() }); // Edible pith
}
