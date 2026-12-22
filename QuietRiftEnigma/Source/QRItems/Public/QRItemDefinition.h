#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "QRTypes.h"
#include "QRItemDefinition.generated.h"

// Per-item food stats (valid only when Category == Food)
USTRUCT(BlueprintType)
struct QRITEMS_API FQRFoodStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	float CaloriesRaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	float CaloriesCooked = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	float WaterContentML = 0.0f;

	// Above 0: raw food, eaten raw it gives CaloriesRaw. No longer rolled per
	// bite: what a food does to people comes from the world (QRFoodRules.h).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1"))
	float RawRiskChance = 0.0f;

	// Spoil rate percent per in-game hour (0..1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1"))
	float SpoilRatePerHour = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EQREdibilityState DefaultEdibility = EQREdibilityState::Unknown;

	// Tags that describe effects on consumption (e.g. Status.Toxin, Status.Bleeding heal)
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTagContainer ConsumeEffectTags;
};

// Physical item definition — the canonical data asset for every item in the game
UCLASS(BlueprintType, Const)
class QRITEMS_API UQRItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ── Identity ──────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EQRItemCategory Category = EQRItemCategory::None;

	// Gameplay tags for filtering and system queries
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FGameplayTagContainer ItemTags;

	// ── Physical Properties ───────────────────
	// Mass in kilograms (affects encumbrance)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical", meta = (ClampMin = "0.01"))
	float MassKg = 0.1f;

	// Volume in liters (affects pack space)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical", meta = (ClampMin = "0.01"))
	float VolumeLiters = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical", meta = (ClampMin = "1"))
	int32 MaxStackSize = 1;

	// Tarkov-style spatial footprint when laid out in an inventory grid.
	// The item occupies GridFootprintW × GridFootprintH cells. A placed item
	// can be rotated 90°, swapping these dimensions. Most items are 1×1;
	// long items (rifles, scopes) are 1×N or 2×N, and worn containers like
	// rigs and packs use larger footprints when stowed in another grid.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical", meta = (ClampMin = "1"))
	int32 GridFootprintW = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical", meta = (ClampMin = "1"))
	int32 GridFootprintH = 1;

	// v1.17: bulk items (e.g. Bulk Meat Sack, Fuel Barrel) occupy the hands slot and
	// cannot be placed in the grid inventory — requires HandsSlotState == Occupied.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical")
	bool bIsBulkItem = false;

	// True for items that need both hands (rifles, two-handed melee, logs).
	// Equipping a two-handed primary clears the offhand slot; trying to put
	// anything in the offhand while a two-handed primary is held is rejected
	// by UQRInventoryComponent::TryEquipToOffhand.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical")
	bool bIsTwoHanded = false;

	// ── Durability ────────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0"))
	float MaxDurability = 0.0f;   // 0 = indestructible / consumable

	// What it takes to mend it, and the share of MaxDurability that gives
	// back. None = it can't be mended (a flake, a gun: those have a cleaning
	// kit). All three come from DT_ItemStats.csv.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability")
	FName RepairItemId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0"))
	int32 RepairCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0", ClampMax = "1"))
	float RepairShare = 0.0f;

	// ── Liquid container (W2, 2026-12-10) ─────
	// > 0 = a canteen: the instance carries LiquidML / bLiquidSafe. F at a
	// water source fills it; use-held drinks from it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Liquid", meta = (ClampMin = "0"))
	int32 LiquidCapacityML = 0;

	// ── Food Properties ───────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food",
		meta = (EditCondition = "Category == EQRItemCategory::Food"))
	FQRFoodStats FoodStats;

	// v1.17: where this food originated — governs the "SafeKnown" rule.
	// EarthSealed / ShipRation items are always safe without research.
	// Native items require CodexDiscoveryState == Known before safe consumption.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food",
		meta = (EditCondition = "Category == EQRItemCategory::Food"))
	EQRFoodOriginClass FoodOriginClass = EQRFoodOriginClass::Unknown;

	// Integrity of sealed packaging [0..1]. Only meaningful for EarthSealed / ShipRation.
	// Safe to eat while it is above 0.80 (UQRItemInstance::IsSealed).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food",
		meta = (EditCondition = "Category == EQRItemCategory::Food",
			ClampMin = "0", ClampMax = "1"))
	float PackageIntegrity = 1.0f;

	// ── Visuals / Audio ───────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	TSoftObjectPtr<UStaticMesh> WorldMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
	TSoftObjectPtr<UTexture2D> InventoryIcon;

	// ── Depot/Logistics ───────────────────────
	// Which depot category this item belongs to for pull logic
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Logistics")
	FGameplayTag DepotCategory;

	// ── Reference Component specifics ─────────
	// If this item is a Reference Component, which tech unlock it gates
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression",
		meta = (EditCondition = "Category == EQRItemCategory::ReferenceComponent"))
	FName UnlocksRefComponentId;

	// ── Crafting ─────────────────────────────
	// True if this item can be used as crafting input without being consumed
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	bool bIsReusableCraftingInput = false;

	// ── Container (Chest Rig / Backpack) ──────
	// If non-None, equipping this item into the matching equipment slot
	// extends the owning inventory's grid + carry weight + carry volume
	// by ContainerGridW*ContainerGridH slots, ContainerCarryBonusKg kg,
	// and ContainerVolumeBonusLiters L. Items in those grid cells are
	// stored in the owning inventory's flat Items array; UI partitions
	// by metadata. Unequipping fails if remaining items wouldn't fit.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container")
	EQRContainerSlotType ContainerSlot = EQRContainerSlotType::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container",
		meta = (EditCondition = "ContainerSlot != EQRContainerSlotType::None", ClampMin = "1"))
	int32 ContainerGridW = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container",
		meta = (EditCondition = "ContainerSlot != EQRContainerSlotType::None", ClampMin = "1"))
	int32 ContainerGridH = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container",
		meta = (EditCondition = "ContainerSlot != EQRContainerSlotType::None", ClampMin = "0"))
	float ContainerCarryBonusKg = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container",
		meta = (EditCondition = "ContainerSlot != EQRContainerSlotType::None", ClampMin = "0"))
	float ContainerVolumeBonusLiters = 0.0f;

	// ── Worn gear (armour, vests, masks) ──────
	// None = not wearable. Protection is the share of damage this one piece
	// stops; the pieces worn add up. Both come from DT_ItemStats.csv.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Worn")
	EQRArmourSlot WearSlot = EQRArmourSlot::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Worn", meta = (ClampMin = "0", ClampMax = "1"))
	float Protection = 0.0f;

	// Seeded assets carry whatever number the seeder guessed. The item's
	// DT_ItemStats.csv row replaces weight, size, stack, wear, pack capacity
	// and food values as the asset loads (see FQRItemCatalog::ApplyStats).
	virtual void PostLoad() override;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("QRItem"), ItemId);
	}

	// The one item-id -> definition lookup (slice 6, S6-1). Checks the
	// Asset Manager's QRItem primary assets, then an asset-registry index of
	// every UQRItemDefinition (seeders nest them in Items/<Bucket>/), then
	// the legacy /Game/QuietRift/Data/Items/<Id> path. Sync-loads on a hit.
	// The index re-scans while the registry is still loading and, after a
	// miss, at most once a minute -- a partial early scan never sticks.
	// Game thread only. Plain C++ (not a UFUNCTION): this UCLASS is Const,
	// which UHT applies to every reflected function.
	static UQRItemDefinition* FindById(FName ItemId);
};
