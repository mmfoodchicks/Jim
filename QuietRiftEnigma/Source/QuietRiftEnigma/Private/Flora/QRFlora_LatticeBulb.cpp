#include "Flora/QRFlora_LatticeBulb.h"
#include "Engine/StaticMesh.h"

AQRFlora_LatticeBulb::AQRFlora_LatticeBulb()
{
	SpeciesId      = FName("PLT_LATTICE_BULB");
	DisplayName    = FText::FromString("Lattice Bulb");
	MaxHarvestCharges = BulbCount;
	RegrowthTimeHours = 18.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_LATTICE_BULB.SM_FLR_LATTICE_BULB")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Flora/SM_PLT_LATTICE_BULB.SM_PLT_LATTICE_BULB")));
	TargetHeightCm = 70.0f;
	// Codex Shelf02 Lattice Bulb patches at their real heights: the
	// 18-bulb stand, the low 24-bulb edge patch, the 6-bulb sprout.
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_LatticeStand.SM_QR_LatticeStand"))),   70.0f, 2.0f });
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_LatticeLow.SM_QR_LatticeLow"))),       50.0f, 2.0f });
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_LatticeSprout.SM_QR_LatticeSprout"))), 35.0f, 1.0f });

	HarvestYields.Add({ FName("FOD_LATTICE_TUBER"), 1, 2, 1.0f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_HOLLOW_SHELL"),   0, 1, 0.4f,  FGameplayTag() });
}
