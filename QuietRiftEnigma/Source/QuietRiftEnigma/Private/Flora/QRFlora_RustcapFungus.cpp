#include "Flora/QRFlora_RustcapFungus.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

AQRFlora_RustcapFungus::AQRFlora_RustcapFungus()
{
	SpeciesId      = FName("PLT_RustcapFungus");
	DisplayName    = FText::FromString("Rustcap Fungus");
	PreferredBiome = EQRBiomeType::Cave;
	MaxHarvestCharges = 4;
	RegrowthTimeHours = 36.0f;
	// Body (2026-12-10): mesh, height, walk-through.
	// Photoreal nature-pass mesh (qr_flora_catalog.py); the old mesh is the
	// fallback until qr_apply_pbr_manifest.py has imported it.
	DefaultMesh    = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_RUSTCAP_FUNGUS.SM_FLR_RUSTCAP_FUNGUS")));
	FallbackMesh   = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Spore1.SM_Jungle_Spore1")));
	TargetHeightCm = 70.0f;
	// Codex Shelf03 Rustcap habitats: the tiered stump, caps on fallen
	// wood, caps on wet rock. Gatherable visuals only live on this actor;
	// toxicity stays a separate roll, never readable from the look.
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_RustcapStump.SM_QR_RustcapStump"))), 70.0f, 1.0f });
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_RustcapLog.SM_QR_RustcapLog"))),     35.0f, 2.0f });
	BodyVariants.Add({ TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_QR_RustcapCave.SM_QR_RustcapCave"))),   30.0f, 1.0f });

	HarvestYields.Add({ FName("FOD_RUSTCAP_CAP"),       2, 5, 1.0f,  FGameplayTag() });
	HarvestYields.Add({ FName("MAT_FUNGAL_SPORE"),       1, 3, 0.7f,  FGameplayTag() }); // Medicine ingredient
	HarvestYields.Add({ FName("MAT_MUSHROOM_MYCELIUM"),  0, 2, 0.5f,  FGameplayTag() });
}

void AQRFlora_RustcapFungus::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
		bIsToxicVariant = FMath::FRand() < ToxicVariantChance;
}

void AQRFlora_RustcapFungus::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AQRFlora_RustcapFungus, bIsToxicVariant);
}
