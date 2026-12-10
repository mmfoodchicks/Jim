#include "Flora/QRFlora_ResinChimney.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_ResinChimney::AQRFlora_ResinChimney()
{
	SpeciesId      = FName("PLT_RESIN_CHIMNEY");
	DisplayName    = FText::FromString("Resin Chimney");
	MaxHarvestCharges = 4;
	RegrowthTimeHours = 16.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Spore2.SM_Jungle_Spore2")));
	TargetHeightCm = 140.0f;

	HarvestYields.Add({ FName("MAT_RESIN_BLOCK"), 1, 3, 1.0f, FGameplayTag::RequestGameplayTag("Tool.Knife") });
}

void AQRFlora_ResinChimney::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_ResinChimney, CollarThickness);
}
