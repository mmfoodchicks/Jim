#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "QRTypes.h"
#include "QRItemInstance.generated.h"

class UQRItemDefinition;

// Runtime instance of an item — tracks quantity, durability, spoil, and per-instance state
UCLASS(BlueprintType)
class QRITEMS_API UQRItemInstance : public UObject
{
	GENERATED_BODY()

public:
	// ── Data ─────────────────────────────────
	// Replicated so clients can read item properties without a separate asset lookup;
	// avoids null-deref window between Items array replication and Definition loading.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Item")
	TObjectPtr<const UQRItemDefinition> Definition = nullptr;

	// The same thing by name. A definition the runtime catalog built (an item
	// with no seeded asset) has no path to send, so its pointer reaches a
	// guest as null; the guest builds its own from this.
	UPROPERTY(ReplicatedUsing = OnRep_DefinitionId)
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Item", ReplicatedUsing = OnRep_Quantity)
	int32 Quantity = 1;

	// Current durability (0 = broken; -1 = N/A for consumables)
	UPROPERTY(BlueprintReadOnly, Category = "Item", ReplicatedUsing = OnRep_Durability)
	float Durability = -1.0f;

	// Spoil progress [0..1], 1 = fully rotten
	UPROPERTY(BlueprintReadOnly, Category = "Item", ReplicatedUsing = OnRep_Spoil)
	float SpoilProgress = 0.0f;

	// Derived from SpoilProgress via OnRep_Spoil — not replicated separately
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	EQRSpoilState SpoilState = EQRSpoilState::Fresh;

	// Per-instance edibility override (research can change this from the default)
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Item")
	EQREdibilityState EdibilityState = EQREdibilityState::Unknown;

	// Liquid carried (canteens, F10 W2). 0 on every other item. Save v9.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Liquid, Category = "Item|Liquid")
	int32 LiquidML = 0;

	// True when the carried liquid is safe to drink (filtered / boiled).
	// Mixing rule on a fill: (LiquidML == 0) ? bNewSafe : (bLiquidSafe && bNewSafe).
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Liquid, Category = "Item|Liquid")
	bool bLiquidSafe = false;

	// Rounds in this weapon's magazine (F10-3), so swapping guns keeps
	// each one's count. -1 = never loaded; survival fills the magazine on
	// first equip. Creative ignores it. Save v9.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Item|Weapon")
	int32 LoadedRounds = -1;

	// This gun is jammed: it stays so in the pack and on the ground until
	// someone clears it. Save v16.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Item|Weapon")
	bool bJammed = false;

	// What is fitted to this weapon: ATT_ ids, at most one per slot
	// (QRArmoryRules), and for a bow or crossbow the AMO_ id of the arrow
	// type it is set to shoot. Changed only through UQRWeaponComponent
	// (RequestFit / RequestUnfit / RequestLoadAmmo). A stack of cartridges
	// and the gun they are in say here how they are loaded: LOAD_ROUGH or
	// LOAD_MATCH, nothing for good ones (QRCartridgeRules.h). Save v16.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Fitted, Category = "Item|Weapon")
	TArray<FName> FittedParts;

	// Unique runtime ID for save/load and network tracking
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Item")
	FGuid InstanceGuid;

	// ── Spatial Placement (Tarkov-style) ─────
	// Which logical grid this instance currently occupies. Body / ChestRig /
	// Backpack are valid; None means the instance hasn't been placed yet
	// (newly created or being moved). Updated through UQRInventoryComponent
	// placement APIs — never set this directly.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Placement, Category = "Item|Placement")
	EQRContainerKind ContainerKind = EQRContainerKind::None;

	// Top-left grid cell of this item's footprint within ContainerKind. -1
	// when unplaced. Combined with the definition's GridFootprintW/H (and
	// bRotated) it determines which cells the item occupies.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Placement, Category = "Item|Placement")
	int32 GridX = -1;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Placement, Category = "Item|Placement")
	int32 GridY = -1;

	// True when the item is rotated 90°, swapping its W and H footprint.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Placement, Category = "Item|Placement")
	bool bRotated = false;

	// ── Accessors ────────────────────────────
	UFUNCTION(BlueprintPure, Category = "Item")
	bool IsValid() const { return Definition != nullptr && Quantity > 0; }

	UFUNCTION(BlueprintPure, Category = "Item")
	bool IsBroken() const { return Durability >= 0.0f && Durability < KINDA_SMALL_NUMBER; }

	UFUNCTION(BlueprintPure, Category = "Item")
	bool IsSpoiled() const { return SpoilState == EQRSpoilState::Rotten || SpoilProgress >= 1.0f; }

	UFUNCTION(BlueprintCallable, Category = "Item")
	void AdvanceSpoilByHours(float GameHoursElapsed);

	UFUNCTION(BlueprintCallable, Category = "Item")
	void ApplyDurabilityDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Item")
	void Initialize(const UQRItemDefinition* InDefinition, int32 InQuantity = 1);

	// Copies the per-instance state (durability, spoil, edibility, liquid,
	// loaded rounds) from another instance -- not the id, quantity, guid or
	// grid placement. Every path that rebuilds an instance (pickup, stack
	// split, transfer) goes through this so new fields can't be dropped.
	void CopyStateFrom(const UQRItemInstance* Other);

	// Whether two stacks may become one: the same item, equally worn, nothing
	// poured or loaded into either, good food never with food gone off, and
	// rough rounds never with match rounds.
	// Ignores how much room is left.
	bool CanMergeWith(const UQRItemInstance* Other) const;

	// What the whole stack weighs, with the rounds in a spare magazine.
	float GetMassKg() const;

	// ── Spare magazines (QRMagazineRules.h) ──
	// Rounds and their kind lie in LoadedRounds and FittedParts, as in a gun.
	bool IsMagazine() const;
	int32 RoundsInside() const;          // 0 for everything that is no magazine
	FName RoundsOf() const;              // the AMO_ id of what is or goes in it
	void SetRounds(int32 Count, FName RoundId, FName Load);
	FString GetRoundsLabel() const;      // "24/30"; empty for everything else

	// Takes up to Count of From into this stack and returns how many fitted.
	// The caller takes them off From. Freshness averages by amount, so one old
	// berry no longer ages nineteen fresh ones, and mixing never resets rot.
	int32 Absorb(const UQRItemInstance& From, int32 Count);

	// ── Food (QRFoodRules.h) ─────────────────
	// A dish remembers the raw foods that went into it, because some poisons
	// stay in after cooking. Kept in FittedParts, which saves, drops, trades
	// and replicates like everything else about an item. Only raw foods and
	// Earth crops are kept; on anything but a dish this does nothing.
	void RememberIngredients(const TArray<FName>& Inputs);
	const TArray<FName>& GetIngredients() const { return FittedParts; }
	bool IsDish() const;   // cooked or dried

	// Earth rations and ship food are safe while the package is whole
	// (integrity above 0.80). A pack that has begun to spoil has leaked.
	bool IsSealed() const;

	// ── Cartridges (QRCartridgeRules.h) ──────
	// How this stack of rounds is loaded, or the rounds in this gun: LOAD_ROUGH,
	// LOAD_MATCH, or none for good ones.
	FName GetLoad() const;
	void SetLoad(FName Load);
	static bool IsLoadWord(FName Word);
	bool IsCartridge() const;
	// "Rough Pistol Rounds": the name with how it is loaded, for a list or a
	// tile. Every other item gives its plain name.
	FString GetShownName() const;
	// What such rounds do for a colonist who shoots them: times their chance
	// to hit, and the chance per shot that the gun stops for CrewJamSeconds().
	static float CrewHit(FName Load);
	static float CrewJam(FName Load);
	static float CrewJamSeconds();
	// Times the price of a good round.
	static float LoadWorth(FName Load);
	// For the item card: what kind of rounds these are and what that does, or
	// what is in this gun. "" when there is nothing to say.
	FString DescribeLoad() const;

	// F10-11: "600 mL, unsafe" / "empty" for a liquid container (canteen),
	// "" for anything else. Hotbar label + inventory inspect.
	FString GetLiquidLabel() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Required for UQRInventoryComponent::ReplicateSubobjects to ship these
	// instances over the actor channel — plain UObjects default to false and
	// silently never replicate, leaving null pointers on co-op clients.
	virtual bool IsSupportedForNetworking() const override { return true; }

private:
	UFUNCTION()
	void OnRep_DefinitionId();

	UFUNCTION()
	void OnRep_Quantity();

	UFUNCTION()
	void OnRep_Durability();

	UFUNCTION()
	void OnRep_Spoil();

	UFUNCTION()
	void OnRep_Liquid();
	UFUNCTION()
	void OnRep_Fitted();

	UFUNCTION()
	void OnRep_Placement();

	void RefreshSpoilState();

	// Tells the inventory carrying this that it changed. A guest's grid and
	// hotbar redraw from OnInventoryChanged, and a moved or half-used stack
	// changes only itself, never the inventory's Items array.
	void NotifyCarrier() const;
};
