#include "Flora/QRFlora_FerricBloom.h"
#include "Engine/StaticMesh.h"

AQRFlora_FerricBloom::AQRFlora_FerricBloom()
{
	SpeciesId      = FName("PLT_FERRIC_BLOOM");
	DisplayName    = FText::FromString("Ferric Bloom");
	MaxHarvestCharges = 2;
	RegrowthTimeHours = 40.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_FERRIC_BLOOM.SM_FLR_FERRIC_BLOOM")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeFlower1.SM_Jungle_PolypeFlower1")));
	TargetHeightCm = 90.0f;

	HarvestYields.Add({ FName("MAT_FERRIC_PETAL"),   1, 3, 1.0f, FGameplayTag() });
	HarvestYields.Add({ FName("MAT_MAGNETIC_DUST"),  0, 2, 0.6f, FGameplayTag() });
}
