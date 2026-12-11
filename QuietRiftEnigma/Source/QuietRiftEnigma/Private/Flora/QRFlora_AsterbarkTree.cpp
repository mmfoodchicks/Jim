#include "Flora/QRFlora_AsterbarkTree.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_AsterbarkTree::AQRFlora_AsterbarkTree()
{
	SpeciesId      = FName("TRE_ASTERBARK");
	DisplayName    = FText::FromString("Asterbark");
	MaxHarvestCharges = 3;
	RegrowthTimeHours = 480.0f;
	// Body (2026-12-10): mesh, height, blocks pawns and bullets like a trunk.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_ASTERBARK.SM_FLR_ASTERBARK")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Trees/SM_TRE_ASTERBARK.SM_TRE_ASTERBARK")));
	TargetHeightCm = 900.0f;
	bBlocksPawns   = true;

	HarvestYields.Add({ FName("MAT_ASTERBARK_LOG"),   2, 4, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.Axe") });
	HarvestYields.Add({ FName("MAT_ASTERBARK_FLECK"), 2, 6, 0.9f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_RESIN_NODULE"),    1, 2, 0.6f,  FGameplayTag() });   // Polymers / Tanning research
}

void AQRFlora_AsterbarkTree::Fell()
{
	if (bIsFelled || bIsDepleted) return;
	bIsFelled = true;
	RemainingCharges = FMath::Max(RemainingCharges, 5);
}

void AQRFlora_AsterbarkTree::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_AsterbarkTree, bIsFelled);
}
