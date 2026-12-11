#include "Flora/QRFlora_SlagrootTree.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_SlagrootTree::AQRFlora_SlagrootTree()
{
	SpeciesId      = FName("TRE_SLAGROOT");
	DisplayName    = FText::FromString("Slagroot");
	MaxHarvestCharges = 4;
	RegrowthTimeHours = 360.0f;
	// Body (2026-12-10): mesh, height, blocks pawns and bullets like a trunk.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_SLAGROOT.SM_FLR_SLAGROOT")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Trees/SM_TRE_SLAGROOT.SM_TRE_SLAGROOT")));
	TargetHeightCm = 700.0f;
	bBlocksPawns   = true;

	HarvestYields.Add({ FName("MAT_SLAGROOT_LOG"),     3, 6, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.HeavyAxe") });
	HarvestYields.Add({ FName("MAT_SLAGROOT_CINDER"),  1, 3, 0.6f,  FGameplayTag() });
}

void AQRFlora_SlagrootTree::Fell()
{
	if (bIsFelled || bIsDepleted) return;
	bIsFelled = true;
	RemainingCharges = FMath::Max(RemainingCharges, 6);
}

void AQRFlora_SlagrootTree::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_SlagrootTree, bIsFelled);
}
