#include "Flora/QRFlora_NullmintNodes.h"
#include "Engine/StaticMesh.h"

AQRFlora_NullmintNodes::AQRFlora_NullmintNodes()
{
	SpeciesId      = FName("PLT_NULLMINT_NODES");
	DisplayName    = FText::FromString("Nullmint Nodes");
	MaxHarvestCharges = NodeCount;
	RegrowthTimeHours = 20.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_NULLMINT_NODES.SM_FLR_NULLMINT_NODES")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_RoundFernBush1.SM_Jungle_RoundFernBush1")));
	TargetHeightCm = 80.0f;
	TargetWidthCm  = 100.0f;   // flat moss mat: scale by width, not height

	HarvestYields.Add({ FName("MED_NULLMINT"), 1, 1, 1.0f, FGameplayTag() });
}
