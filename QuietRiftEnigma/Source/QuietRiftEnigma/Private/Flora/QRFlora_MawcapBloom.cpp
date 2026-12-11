#include "Flora/QRFlora_MawcapBloom.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"

AQRFlora_MawcapBloom::AQRFlora_MawcapBloom()
{
	SpeciesId      = FName("PLT_MAWCAP_BLOOM");
	DisplayName    = FText::FromString("Mawcap Bloom");
	MaxHarvestCharges = 2;
	RegrowthTimeHours = 48.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_MAWCAP_BLOOM.SM_FLR_MAWCAP_BLOOM")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Flora/SM_PLT_MAWCAP_BLOOM.SM_PLT_MAWCAP_BLOOM")));
	TargetHeightCm = 90.0f;

	HarvestYields.Add({ FName("MAT_MAWCAP_CAP"),   1, 1, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.Knife") });
	HarvestYields.Add({ FName("MAT_SPORE_DUST"),    1, 3, 0.9f,  FGameplayTag::RequestGameplayTag("Tool.Knife") });
}

void AQRFlora_MawcapBloom::TriggerSporeBurst()
{
	// Blueprint handles VFX and the spore cloud actor spawn
	// C++ signals it by calling OnHarvest or a proximity overlap
}

void AQRFlora_MawcapBloom::OnHarvest_Implementation(AActor* Harvester)
{
	Super::OnHarvest_Implementation(Harvester);
	TriggerSporeBurst();
}
