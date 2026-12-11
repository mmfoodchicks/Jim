#include "Flora/QRFlora_MeltpodRind.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "QRSurvivalComponent.h"

AQRFlora_MeltpodRind::AQRFlora_MeltpodRind()
{
	SpeciesId      = FName("PLT_MELTPOD_RIND");
	DisplayName    = FText::FromString("Meltpod Rind");
	MaxHarvestCharges = 3;
	RegrowthTimeHours = 24.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_MELTPOD_RIND.SM_FLR_MELTPOD_RIND")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeFlower2.SM_Jungle_PolypeFlower2")));
	TargetHeightCm = 100.0f;

	HarvestYields.Add({ FName("FOD_MELTPOD_GEL"), 1, 2, 1.0f, FGameplayTag() });
}

void AQRFlora_MeltpodRind::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_MeltpodRind, bSeamsOpen);
}
