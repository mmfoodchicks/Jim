#include "Flora/QRFlora_GlasbarkTree.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_GlasbarkTree::AQRFlora_GlasbarkTree()
{
	SpeciesId      = FName("TRE_GLASSBARK");
	DisplayName    = FText::FromString("Glassbark");
	MaxHarvestCharges = 3;
	RegrowthTimeHours = 240.0f;
	// Body (2026-12-10): mesh, height, blocks pawns and bullets like a trunk.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_GLASSBARK.SM_FLR_GLASSBARK")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK.SM_TRE_GLASSBARK")));
	TargetHeightCm = 800.0f;
	bBlocksPawns   = true;
	// Codex Shelf02 Glassbark ages (Art/Forest/Shelf02) at their real
	// heights, mature twice as often. No UCX: the base adds a trunk
	// capsule. The 240 cm Whip stays dressing -- never a harvest tree.
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_GlassbarkMature.SM_QR_GlassbarkMature"))), 800.0f, 2.0f });
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_GlassbarkYoung.SM_QR_GlassbarkYoung"))),   600.0f, 1.0f });
	// Shelf01's 12 m forked canopy tree: an occasional old giant.
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_GlassbarkFork.SM_QR_GlassbarkFork"))),  1200.0f, 0.5f });

	HarvestYields.Add({ FName("MAT_GLASSBARK_LOG"),   2, 4, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.Axe") });
	HarvestYields.Add({ FName("MAT_GLASSBARK_FLAKE"), 2, 5, 0.8f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_BRANCH"),           1, 3, 1.0f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_RESIN_NODULE"),     1, 2, 0.5f,  FGameplayTag() });  // Polymers / Tanning research
}

void AQRFlora_GlasbarkTree::Fell()
{
	if (bIsFelled || bIsDepleted) return;
	bIsFelled = true;
	RemainingCharges = FMath::Max(RemainingCharges, 5);
}

void AQRFlora_GlasbarkTree::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_GlasbarkTree, bIsFelled);
}
