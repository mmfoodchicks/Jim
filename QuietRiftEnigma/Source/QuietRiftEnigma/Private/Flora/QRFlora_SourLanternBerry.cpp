#include "Flora/QRFlora_SourLanternBerry.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_SourLanternBerry::AQRFlora_SourLanternBerry()
{
	SpeciesId      = FName("PLT_SourLanternBerry");
	DisplayName    = FText::FromString("Sour Lantern Berry");
	PreferredBiome = EQRBiomeType::ForestEdge;
	MaxHarvestCharges = 10;
	RegrowthTimeHours = 18.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_SOUR_LANTERN_BERRY.SM_FLR_SOUR_LANTERN_BERRY")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_BigLeaf_Bush1.SM_Jungle_BigLeaf_Bush1")));
	TargetHeightCm = 150.0f;

	// Berry drops; edibility depends on ripeness (Blueprint handles the actual swap)
	HarvestYields.Add({ FName("FOD_LANTERN_BERRY_RIPE"),   2, 5, 1.0f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_LANTERN_SEED"),          0, 2, 0.4f,  FGameplayTag() }); // Planting
}

void AQRFlora_SourLanternBerry::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_SourLanternBerry, Ripeness);
}

void AQRFlora_SourLanternBerry::AdvanceRipeness(float GameHoursElapsed)
{
	// Simple state machine — tracked via accumulated hours in Blueprint tick
	// C++ just defines the states; timing managed by a timer in BP or GameMode
}
