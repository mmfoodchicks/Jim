#include "Flora/QRFlora_FarPlants.h"
#include "QRCharacter.h"
#include "QRGameplayTags.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRPlantRules.h"
#include "QRPlantTouch.h"
#include "QRSurvivalComponent.h"
#include "QRUISound.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

// ── Knifeleaf Fan ───────────────────────────────────────────────

AQRFlora_KnifeleafFan::AQRFlora_KnifeleafFan()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;

	SpeciesId         = FName("PLT_KNIFELEAF_FAN");
	DisplayName       = FText::FromString("Knifeleaf Fan");
	MaxHarvestCharges = 2;
	RegrowthTimeHours = 40.0f;
	DefaultMesh       = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_KNIFELEAF_FAN.SM_FLR_KNIFELEAF_FAN")));
	FallbackMesh      = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_FinBush1.SM_Jungle_FinBush1")));
	TargetHeightCm    = 95.0f;

	HarvestYields.Add({ FName("MAT_FIBER_LONG"),  1, 3, 1.0f, FGameplayTag() });
	HarvestYields.Add({ FName("MAT_GLASS_SHARD"), 1, 1, 0.6f, FGameplayTag() });
}

void AQRFlora_KnifeleafFan::OnHarvest_Implementation(AActor* Harvester)
{
	Super::OnHarvest_Implementation(Harvester);
	QRPlantTouch::Reach(Harvester, QRPlant::KnifeleafBites,
		NSLOCTEXT("QR", "KnifeleafHand", "The leaves cut your hands. Work gloves would stop that."));
}

void AQRFlora_KnifeleafFan::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!HasAuthority() || bIsDepleted || GetWorld()->GetTimeSeconds() < NextCutAt) return;
	TArray<AQRCharacter*> People;
	QRPlantTouch::Near(this, QRPlant::CutsCm, People);
	for (AQRCharacter* Person : People)
	{
		const UQRItemInstance* Legs = Person->Inventory ? Person->Inventory->EquippedLegsArmour.Get() : nullptr;
		if (!QRPlant::Cuts(0.0f, float(Person->GetVelocity().Size2D()), Legs && !Legs->IsBroken())) continue;
		NextCutAt = GetWorld()->GetTimeSeconds() + QRPlant::CutAgainSeconds;
		if (Person->Survival) Person->Survival->ApplyDamage(QRPlant::CutHealth);
		Person->NotifyHUD(NSLOCTEXT("QR", "KnifeleafLegs", "The leaves cut your legs. Walk through them, or wear leg armour."), EQRNote::Refused);
	}
}

// ── Silk Cyst Vine ──────────────────────────────────────────────

AQRFlora_SilkCystVine::AQRFlora_SilkCystVine()
{
	SpeciesId         = FName("PLT_SILK_CYST_VINE");
	DisplayName       = FText::FromString("Silk Cyst Vine");
	MaxHarvestCharges = 2;
	RegrowthTimeHours = 72.0f;
	DefaultMesh       = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_SILK_CYST_VINE.SM_FLR_SILK_CYST_VINE")));
	FallbackMesh      = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Swamp/SM_Swamp_Blop1.SM_Swamp_Blop1")));
	TargetHeightCm    = 70.0f;

	const FGameplayTag Knife(QRGameplayTags::Tool_Knife);
	HarvestYields.Add({ FName("MAT_FILAMENT_CORD"), 1, 1, 1.0f, Knife });
	HarvestYields.Add({ FName("MAT_FIBER_BUNDLE"),  1, 2, 0.8f, Knife });
}

// ── Threadmold Sheet ────────────────────────────────────────────

AQRFlora_ThreadmoldSheet::AQRFlora_ThreadmoldSheet()
{
	SpeciesId          = FName("PLT_THREADMOLD_SHEET");
	DisplayName        = FText::FromString("Threadmold Sheet");
	MaxHarvestCharges  = 3;
	RegrowthTimeHours  = 60.0f;
	DefaultMesh        = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_THREADMOLD_SHEET.SM_FLR_THREADMOLD_SHEET")));
	FallbackMesh       = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Waterlily4.SM_Jungle_Waterlily4")));
	BodyVariants.Reset();
	TargetHeightCm     = 60.0f;
	TargetWidthCm      = 260.0f;
	MeshZOffsetCm      = 3.0f;
	SporeBurstRadius   = 280.0f;
	SporeStrength      = 0.45f;
	SporeCloudDuration = 8.0f;
	TreadRadiusCm      = 130.0f;
	bCrouchHelps       = false;
	TreadLine          = NSLOCTEXT("QR", "ThreadmoldStep", "The mold gives off spores where you step. Go round it, or wear a respirator.");

	HarvestYields.Reset();
	const FGameplayTag Knife(QRGameplayTags::Tool_Knife);
	HarvestYields.Add({ FName("MAT_FIBER_BUNDLE"), 1, 1, 0.9f, Knife });
	HarvestYields.Add({ FName("MAT_SPORE_DUST"),   1, 2, 1.0f, Knife });
}

void AQRFlora_ThreadmoldSheet::BeginPlay()
{
	Super::BeginPlay();
	for (int32 I = 0; NodeMesh && I < NodeMesh->GetNumMaterials(); ++I)
		if (UMaterialInstanceDynamic* Skin = NodeMesh->CreateDynamicMaterialInstance(I))
			Skin->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.03f, 0.03f, 0.035f));
}

// ── Ember Lace ──────────────────────────────────────────────────

AQRFlora_EmberLace::AQRFlora_EmberLace()
{
	SpeciesId         = FName("PLT_EMBER_LACE");
	DisplayName       = FText::FromString("Ember Lace");
	MaxHarvestCharges = 1;
	RegrowthTimeHours = 60.0f;
	DefaultMesh       = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_EMBER_LACE.SM_FLR_EMBER_LACE")));
	FallbackMesh      = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeLeaf1.SM_Jungle_PolypeLeaf1")));
	TargetHeightCm    = 35.0f;

	HarvestYields.Add({ FName("FOD_EMBER_LACE"), 1, 2, 1.0f, FGameplayTag() });
}

void AQRFlora_EmberLace::OnHarvest_Implementation(AActor* Harvester)
{
	Super::OnHarvest_Implementation(Harvester);
	QRPlantTouch::Reach(Harvester, QRPlant::LaceStings,
		NSLOCTEXT("QR", "LaceHand", "The sap stings your fingers. Work gloves would stop that."));
}

// ── Crystal Lichen ──────────────────────────────────────────────

AQRFlora_CrystalLichen::AQRFlora_CrystalLichen()
{
	SpeciesId         = FName("PLT_CRYSTAL_LICHEN");
	DisplayName       = FText::FromString("Crystal Lichen");
	MaxHarvestCharges = 2;
	RegrowthTimeHours = 72.0f;
	DefaultMesh       = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Meshes/Flora/SM_FLR_CRYSTAL_LICHEN.SM_FLR_CRYSTAL_LICHEN")));
	FallbackMesh      = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/ScifiJungle/Models/Nature/Foliage/Shrooms/SM_Shroom_Plate1.SM_Shroom_Plate1")));
	TargetHeightCm    = 45.0f;
	WorkPerYield      = 2;

	HarvestYields.Add({ FName("FOD_LICHEN_GEL"),     1, 1, 1.0f, FGameplayTag() });
	HarvestYields.Add({ FName("MAT_BITTER_CRYSTAL"), 1, 2, 1.0f, FGameplayTag(QRGameplayTags::Tool_Pickaxe) });
}
