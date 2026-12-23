#include "Flora/QRFlora_VelvetspineTree.h"
#include "QRPlantTouch.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_VelvetspineTree::AQRFlora_VelvetspineTree()
{
	SpeciesId      = FName("TRE_VELVETSPINE");
	DisplayName    = FText::FromString("Velvetspine");
	MaxHarvestCharges = 3;
	RegrowthTimeHours = 300.0f;
	// Body (2026-12-10): mesh, height, blocks pawns and bullets like a trunk.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_VELVETSPINE.SM_FLR_VELVETSPINE")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Trunk1.SM_Jungle_Trunk1")));
	TargetHeightCm = 800.0f;
	bBlocksPawns   = true;

	HarvestYields.Add({ FName("MAT_VELVETSPINE_LOG"),   2, 5, 1.0f,  FGameplayTag::RequestGameplayTag("Tool.Axe") });
	HarvestYields.Add({ FName("MAT_VELVETSPINE_SPINE"), 1, 3, 0.8f,  FGameplayTag::RequestGameplayTag("Tool.Gloves") });
	HarvestYields.Add({ FName("MAT_FIBER_LONG"),         1, 4, 0.7f,  FGameplayTag() });
}

void AQRFlora_VelvetspineTree::OnHarvest_Implementation(AActor* Harvester)
{
	Super::OnHarvest_Implementation(Harvester);
	QRPlantTouch::Reach(Harvester, SpinePierceDamage,
		NSLOCTEXT("QR", "VelvetspineHand", "Spines go into your hands. Work gloves would stop them."));
}

void AQRFlora_VelvetspineTree::Fell()
{
	if (bIsFelled || bIsDepleted) return;
	bIsFelled = true;
	RemainingCharges = FMath::Max(RemainingCharges, 5);
}

void AQRFlora_VelvetspineTree::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_VelvetspineTree, bIsFelled);
}
