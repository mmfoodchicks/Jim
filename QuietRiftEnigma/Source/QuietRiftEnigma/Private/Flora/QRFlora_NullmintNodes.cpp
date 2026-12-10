#include "Flora/QRFlora_NullmintNodes.h"
#include "Engine/StaticMesh.h"

AQRFlora_NullmintNodes::AQRFlora_NullmintNodes()
{
	SpeciesId      = FName("PLT_NULLMINT_NODES");
	DisplayName    = FText::FromString("Nullmint Nodes");
	MaxHarvestCharges = NodeCount;
	RegrowthTimeHours = 20.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_RoundFernBush1.SM_Jungle_RoundFernBush1")));
	TargetHeightCm = 80.0f;

	HarvestYields.Add({ FName("MED_NULLMINT"), 1, 1, 1.0f, FGameplayTag() });
}
