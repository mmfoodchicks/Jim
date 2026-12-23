#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "QRTypes.h"
#include "QRRequestRules.h"
#include "QRInventoryComponent.generated.h"

class UQRItemDefinition;
class UQRItemInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemAdded,   UQRItemInstance*, Item, int32, SlotIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemRemoved, UQRItemInstance*, Item, int32, Quantity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChanged);
// F6-8: how many of an item just arrived, whether it merged into an
// existing stack or opened a new slot. OnItemAdded only fires for new
// slots (and for equipping a container), so it under-counts pickups.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnItemQuantityAdded, FName, ItemId, int32, Delta);

// Result of an inventory transaction
UENUM(BlueprintType)
enum class EQRInventoryResult : uint8
{
	Success,
	Full,
	InvalidItem,
	NotEnough,
	TooHeavy,
	WrongSlot,        // tried to equip a non-container or wrong-slot item
	SlotOccupied,     // a container is already equipped in that slot
	WouldNotFit,      // unequipping would leave items with nowhere to go
};

// What an inventory screen can ask for. The screen runs on the player's own
// machine; the change happens on the server.
UENUM()
enum class EQRInventoryRequest : uint8
{
	EquipHand,
	EquipOffhand,
	EquipArmour,
	EquipContainer,
	TakeOff,          // from whichever slot it is worn or held in
	Move,             // to Kind, X, Y, rotated
	Split,            // X = how many to take off the stack
	Sort,             // no item
	Destroy,          // the whole stack, taken off first if worn
	Repair,           // paid for with the material its definition names
};

// Spatial inventory that tracks weight, volume, and item location
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QRITEMS_API UQRInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRInventoryComponent();

	// ── Config ───────────────────────────────
	// v1.17: CarryCapacityKg = 20 + 6*STR. Default assumes STR 3.
	// Replicated so clients can run accurate IsSprintBlocked checks locally.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Inventory")
	float MaxCarryWeightKg = 38.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Inventory")
	float MaxVolumeLiters = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Inventory")
	int32 MaxSlots = 4;   // pockets-only until a rig/pack is equipped

	// Spatial grid dimensions for UI layout (W columns × H rows).
	// Tarkov-style: the body is POCKETS ONLY (4×1). Real storage space
	// comes from an equipped chest rig / backpack — without one, four
	// pocket cells is all you carry. (Design call 2026-06-11.)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 InventoryGridW = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	int32 InventoryGridH = 1;

	// A person carries what fits in the cells of their pockets, rig and pack.
	// Set on the player. Depots, benches and colonists count stacks instead
	// (their grid is only a layout), so they leave it off.
	// When on: a new stack needs free cells; one that finds none goes into
	// empty hands; and nothing new is picked up while something stowed is
	// still waiting for space.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	bool bNeedsFreeCells = false;

	// Sprint is blocked when CurrentWeightKg / MaxCarryWeightKg >= 0.85
	// (enforced by owning character movement component)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory",
		meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float SprintEncumbranceRatio = 0.85f;

	// Game-hours that pass per real second, used by the spoilage clock.
	// Default matches AQRGameMode's 20-minute game day (24h / 1200s);
	// keep in sync if the day length changes. (QRItems can't reach the
	// game module's GameMode to read it directly.)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory",
		meta = (ClampMin = "0.0001", ClampMax = "1.0"))
	float SpoilGameHoursPerRealSecond = 24.0f / 1200.0f;
	void AdvanceFoodByHours(float Hours);
	// How fast food goes off here, 1 = as listed. The game module sets it from
	// the colony's food study; this module cannot see research.
	static float (*SpoilScaleFor)(const UObject* WorldContext);

	// How fast food goes off inside THIS inventory: 1 = as listed, 0.25 = keeps
	// four times as long, 0 = not at all. A pantry, a sealed crate or a cold
	// store sets it on the server; a pack or a plain shelf leaves it at 1.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory", meta = (ClampMin = "0.0"))
	float SpoilScale = 1.0f;

	// What may go in here, unset = everything. A drying rack or a food crate
	// sets it on every machine, so a screen can ask before the server refuses.
	TFunction<bool(const UQRItemDefinition&)> Accepts;
	bool Takes(const UQRItemDefinition* Def) const { return Def && (!Accepts || Accepts(*Def)); }
	bool IsGeneral() const { return !Accepts; }

	// ── State ────────────────────────────────
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Items, Category = "Inventory")
	TArray<TObjectPtr<UQRItemInstance>> Items;

	// Hand slot (currently equipped/held item — typically a weapon or tool)
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_HandSlot, Category = "Inventory")
	TObjectPtr<UQRItemInstance> HandSlot = nullptr;

	// Offhand slot -- shield, torch, secondary tool. Cleared whenever the
	// primary HandSlot holds an item with bIsTwoHanded; TryEquipToOffhand
	// rejects new items while the primary is two-handed.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_HandSlot, Category = "Inventory")
	TObjectPtr<UQRItemInstance> OffhandSlot = nullptr;

	// v1.17: Hands slot occupancy FSM, tracks bulk-item carry state separately from HandSlot ptr
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_HandSlot, Category = "Inventory")
	EQRHandsSlotState HandsSlotState = EQRHandsSlotState::Empty;

	// v1.17: max items that can be shoulder-stacked. = 1 + floor(STR/4), clamped 1..3.
	// Updated by the owning character when STR changes.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Inventory")
	int32 ShoulderStackMax = 1;

	// ── Equipped Containers ──────────────────
	// Currently equipped chest rig (extends grid, carry weight, volume).
	// Null when nothing is worn on the chest. Set via TryEquipContainer.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_EquippedContainers, Category = "Inventory|Equipment")
	TObjectPtr<UQRItemInstance> EquippedChestRig = nullptr;

	// Currently equipped backpack (extends grid, carry weight, volume).
	// Null when nothing is worn on the back. Set via TryEquipContainer.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_EquippedContainers, Category = "Inventory|Equipment")
	TObjectPtr<UQRItemInstance> EquippedBackpack = nullptr;

	// ── Worn armour (Clothing category, no container payload) ──────
	// Three dedicated slots that hold a single ARM_<METAL>_<SLOT> item
	// each. They contribute to UQRSurvivalComponent::ArmourDamageReduction
	// via AQRCharacter::RefreshArmour. Equip via TryEquipArmour.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_EquippedArmour, Category = "Inventory|Equipment")
	TObjectPtr<UQRItemInstance> EquippedHelm = nullptr;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_EquippedArmour, Category = "Inventory|Equipment")
	TObjectPtr<UQRItemInstance> EquippedChestArmour = nullptr;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_EquippedArmour, Category = "Inventory|Equipment")
	TObjectPtr<UQRItemInstance> EquippedLegsArmour = nullptr;

	// Player's base STR-derived carry capacity, separate from the container bonus.
	// MaxCarryWeightKg is recomputed as BaseCarryWeightKg + sum of container bonuses
	// every time a container is equipped/unequipped or STR changes.
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Inventory")
	float BaseCarryWeightKg = 38.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Inventory")
	float BaseVolumeLiters = 60.0f;

	UPROPERTY(BlueprintReadOnly, Replicated, Category = "Inventory")
	int32 BaseSlots = 4;  // pockets

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
	FOnItemAdded OnItemAdded;

	UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
	FOnItemQuantityAdded OnItemQuantityAdded;

	UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
	FOnItemRemoved OnItemRemoved;

	UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
	FOnInventoryChanged OnInventoryChanged;

	// ── Transactions ─────────────────────────
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	EQRInventoryResult TryAddItem(UQRItemInstance* Item, int32& OutRemainder);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	EQRInventoryResult TryAddByDefinition(const UQRItemDefinition* Def, int32 Quantity, int32& OutRemainder);

	// Host-only stockpile move. Preserve item state and do not count a transfer
	// as a fresh gather for quantity-based missions.
	int32 TransferStackTo(UQRInventoryComponent* Destination, UQRItemInstance* Item, int32 Limit=MAX_int32);

	// What a person can put down somewhere: every loose stack, and goods
	// carried in the hands because the pack was full. Tools and weapons in the
	// hands stay there.
	TArray<UQRItemInstance*> GetLooseGoods() const;

	// Bypasses weight/volume capacity checks. Used by the creative-mode
	// hotbar so the user can spawn any item (including heavy wildlife)
	// regardless of carry limits. Returns the freshly-created instance,
	// or nullptr on failure.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	UQRItemInstance* ForceAddByDefinition(const UQRItemDefinition* Def, int32 Quantity);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	bool TryRemoveItem(FName ItemId, int32 Quantity);

	// ── Cartridges by how they are loaded (QRCartridgeRules.h) ──
	// Load is LOAD_ROUGH or LOAD_MATCH, NAME_None for good rounds. For an item
	// that is not a cartridge they do what CountItem and TryRemoveItem do.
	int32 CountLoad(FName ItemId, FName Load) const;
	// Takes up to Count of them and returns how many it got.
	int32 TakeLoad(FName ItemId, FName Load, int32 Count);
	// Adds new rounds loaded that way and returns how many did not fit.
	int32 AddLoad(const UQRItemDefinition* Def, int32 Count, FName Load);
	// For those who don't choose (colonists, racks): up to Count rounds that
	// are all loaded the same way, the good ones first, then rough, then match.
	int32 TakeRounds(FName ItemId, int32 Count, FName& OutLoad);

	// Remove Quantity units from THIS instance (eat / use / drop the stack
	// actually in hand). Unlike TryRemoveItem(id), which drains loose grid
	// stacks first, this never touches a different stack. At 0 the
	// instance leaves Items / HandSlot / OffhandSlot. Worn armour and
	// containers are not consumable here. Returns false if the instance
	// isn't held by this inventory. Callers that keep their own pointers
	// (hotbar slots) must drop them when the instance empties.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	bool ConsumeInstance(UQRItemInstance* Item, int32 Quantity = 1);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	bool TryEquipToHandSlot(UQRItemInstance* Item);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	void ClearHandSlot();

	// Offhand: shield / torch / secondary tool. Fails if the current primary
	// HandSlot is two-handed -- caller should swap the primary first.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	bool TryEquipToOffhand(UQRItemInstance* Item);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	void ClearOffhand();

	// Equip a chest rig or backpack. Item must have ContainerSlot != None.
	// On success the slot is filled and capacity is recomputed; the item is
	// removed from the flat Items array if it was sitting there. One already
	// worn there is swapped: its contents go into the new one (then pockets,
	// then the other container) and it goes back to the grid, or into empty
	// hands. Returns:
	//   Success      — equipped, capacity expanded
	//   InvalidItem  — null or no Definition
	//   WrongSlot    — Definition.ContainerSlot is None or doesn't match a slot
	//   WouldNotFit  — something would be left without a place, or the load
	//                  would go further over the limit; nothing changed
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Equipment")
	EQRInventoryResult TryEquipContainer(UQRItemInstance* Item);

	// Unequip the container in the given slot. What it holds moves to the
	// pockets and the other container. Fails with WouldNotFit, changing
	// nothing, if that or the container itself has nowhere to go, or if the
	// load would go over the smaller limit: the player must drop or stash
	// items first. On success the container is a regular item again, in the
	// grid or in the hands (returned in OutRemovedContainer).
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Equipment")
	EQRInventoryResult TryUnequipContainer(EQRContainerSlotType Slot, UQRItemInstance*& OutRemovedContainer);

	// Worn-armour slots: Helm / Chest / Legs. Equips anything WearSlotOf
	// gives a slot: metal armour, vests, a jacket, a respirator. The piece
	// worn there before goes back to the grid.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Equipment")
	bool TryEquipArmour(UQRItemInstance* Item);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Equipment")
	bool TryUnequipArmour(EQRArmourSlot Slot, UQRItemInstance*& OutRemoved);

	UFUNCTION(BlueprintPure, Category = "Inventory|Equipment")
	UQRItemInstance* GetEquippedArmour(EQRArmourSlot Slot) const;

	// Read-only query — current container in a slot (null if empty).
	UFUNCTION(BlueprintPure, Category = "Inventory|Equipment")
	UQRItemInstance* GetEquippedContainer(EQRContainerSlotType Slot) const;

	// ── Spatial Placement (Tarkov-style) ─────
	// Returns true and fills OutW/OutH with the grid dimensions of the kind.
	// Body uses InventoryGridW × InventoryGridH; ChestRig and Backpack
	// require the matching slot to be equipped.
	UFUNCTION(BlueprintPure, Category = "Inventory|Placement")
	bool GetGridSize(EQRContainerKind Kind, int32& OutW, int32& OutH) const;

	// Effective footprint of an item, accounting for its bRotated flag.
	UFUNCTION(BlueprintPure, Category = "Inventory|Placement")
	void GetItemFootprint(const UQRItemInstance* Item, int32& OutW, int32& OutH) const;

	// Returns the item occupying cell (X, Y) in the given grid, or null.
	// Cell test uses each item's footprint, not just its top-left cell.
	UFUNCTION(BlueprintPure, Category = "Inventory|Placement")
	UQRItemInstance* GetItemAt(EQRContainerKind Kind, int32 X, int32 Y) const;

	// True if every cell of rect (X, Y, W, H) is in-bounds for Kind and not
	// occupied by any item except optional Ignore (used during move/rotate).
	UFUNCTION(BlueprintPure, Category = "Inventory|Placement")
	bool IsRectFree(EQRContainerKind Kind, int32 X, int32 Y, int32 W, int32 H,
	                const UQRItemInstance* Ignore = nullptr) const;

	// Place an item at an exact (X, Y) in a grid, optionally rotated. Item
	// must already be tracked by this inventory (in Items). On success,
	// records ContainerKind/GridX/GridY/bRotated on the instance.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Placement")
	EQRInventoryResult TryPlaceItemAt(UQRItemInstance* Item, EQRContainerKind Kind,
	                                  int32 X, int32 Y, bool bRotated);

	// Find any free cell where the item fits and place it there. Search
	// preference: ChestRig (chest-fast access) → Body → Backpack (deep stow).
	// Returns Success on placement, Full when no kind has room.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Placement")
	EQRInventoryResult TryAutoPlaceItem(UQRItemInstance* Item);

	// Rotate an already-placed item 90° in place. Fails (returns false)
	// when the rotated footprint would not fit at the current top-left.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Placement")
	bool TryRotateItem(UQRItemInstance* Item);

	// Move a loose item to a new (X, Y) in any grid kind, or pour it into the
	// stack of the same thing that lies there (what does not fit stays where
	// it was). Changes nothing when neither is possible.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory|Placement")
	bool TryMoveItem(UQRItemInstance* Item, EQRContainerKind NewKind,
	                 int32 NewX, int32 NewY, bool bNewRotated);

	// ── Requests from a screen (any role) ────
	// Runs on this machine when it has authority; otherwise asks the server
	// and returns whether the request looked possible from here. The change
	// comes back by replication, which broadcasts OnInventoryChanged. The
	// functions above change only the local copy, so a co-op guest's screen
	// must come through here (before 2026-12-21 it did not, and a guest's
	// equip, move or drop never reached the host).
	bool Request(EQRInventoryRequest What, UQRItemInstance* Item,
		EQRContainerKind Kind = EQRContainerKind::None, int32 X = 0, int32 Y = 0, bool bRotate = false);

	// Loose in a grid, held or worn here.
	bool Holds(const UQRItemInstance* Item) const;

	// Rearrangement is not an acquisition. Neither action fires pickup,
	// research or quest events. Only mutate on the owning authority.
	bool SplitStack(UQRItemInstance* Source, int32 Take);
	bool SortStorage();

	// The stack Item would pour into if it were put down on these cells: the
	// only thing under its footprint, of the same kind, with room left. Null
	// when there is none. A screen asks before it shows a drop as possible.
	UQRItemInstance* MergeTargetAt(const UQRItemInstance* Item, EQRContainerKind Kind,
		int32 X, int32 Y, bool bRotated) const;

	// Where an item is worn (None = it isn't), and the share of damage it stops.
	static EQRArmourSlot WearSlotOf(const UQRItemDefinition* Def);
	static float ArmourProtection(const UQRItemDefinition* Def);

	// Something stowed from the hand or taken off that found no cells.
	bool HasUnplacedItem() const;

	// Worn down, mendable, and the material for it is carried. The cost is on
	// the definition (RepairItemId, RepairCount, RepairShare).
	bool CanRepair(const UQRItemInstance* Item) const;
	bool RepairItem(UQRItemInstance* Item);

	// Force-clears LockedByAction state (call on death, save-load, or action interruption)
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	void ForceUnlockHandsSlot();

	// ── Queries ──────────────────────────────
	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 CountItem(FName ItemId) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool HasItem(FName ItemId, int32 MinQuantity = 1) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	float GetCurrentWeightKg() const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	float GetCurrentVolumeLiters() const;

	// All currently-equipped instances (hand, offhand, 3 armour, rig, pack)
	// in a flat list — the slots that live OUTSIDE Items[]. Used by weight
	// accounting, save capture, and replication.
	void GetEquippedInstances(TArray<UQRItemInstance*>& Out) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsOverEncumbered() const;

	// True when CurrentWeight/MaxCarryWeight >= SprintEncumbranceRatio
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsSprintBlocked() const;

	// v1.17: recompute ShoulderStackMax = Clamp(1 + floor(STR/4), 1, 3) when character STR changes
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	void SetShoulderStackFromSTR(int32 STR);

	// v1.17: Recalculate MaxCarryWeightKg = 20 + 6*STR when character STR changes
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	void SetCarryCapacityFromSTR(int32 STR);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	TArray<UQRItemInstance*> GetItemsByCategory(EQRItemCategory Category) const;

	// ── Tick (spoil advance) ─────────────────
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// UQRItemInstance is a plain UObject — without this, the replicated
	// TObjectPtr properties arrive null on co-op clients because the
	// instances themselves were never sent over the actor channel.
	virtual bool ReplicateSubobjects(UActorChannel* Channel, FOutBunch* Bunch,
		FReplicationFlags* RepFlags) override;

	// ── Asking the host (QRRequestRules.h) ───
	// A guest who wants goods moved asks the host, and every request carries a
	// number from the guest's own pack, whatever the goods lie in:
	//   guest     if (const int32 Number = Inventory->Ask(Item)) Server_X(Number, ...);
	//   Server_X  if (!Inventory->Accept(Number)) return;   // first line
	// All Server_ functions that carry one belong to the guest's body, so they
	// arrive in the order they were sent. The host does its own at once.
	//
	// 0 = the last press on Subject has no answer yet: send nothing. Subject
	// null = nothing in particular, never held back.
	int32 Ask(const UObject* Subject);
	// Authority. False = do nothing: done before, late, or far too many at once.
	bool Accept(int32 Number);
	// Asked for and not answered yet. Screens show such a thing dimmed.
	bool IsWaitingFor(const UObject* Subject) const;
	// Authority. Seconds since this person last had goods moved.
	double SecondsSinceRequest() const;

	// Authority. Something asked for was not done: why, for the person asking.
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnRefused, const FText&);
	FOnRefused OnRefused;
	void Refuse(const FText& Why) { OnRefused.Broadcast(Why); }

	// ── Reaching into the pack (QRReachRules.h) ──
	// Authority. Whether this person has a reason to hurry, set by the game.
	// Unset = never, and then the pack is as quick as a pocket.
	static bool (*InDanger)(const AActor* Who);
	// Authority. Seconds until Item is in the hand; 0 unless it lies in the
	// worn pack and there is a reason to hurry.
	float ReachSeconds(const UQRItemInstance* Item) const;
	// The stack to get out for a reload: null when some rounds of this load
	// are at hand, or none lies in the pack.
	UQRItemInstance* DeepRounds(FName ItemId, FName Load) const;
	// Authority. Gets Item out, then does Then. Another one ends the first.
	// Lost is called instead when a blow or another choice ended it.
	void ReachFor(UQRItemInstance* Item, TFunction<void()> Then, TFunction<void()> Lost = nullptr);
	// Authority. True when something was being got out. It stays in the pack.
	bool BreakReach(bool bHit);
	// The owner's screen: what is being got out and how far along (-1 = nothing).
	UQRItemInstance* GetReachItem() const { return ReachItem; }
	float GetReachShare() const;

private:
	UPROPERTY(ReplicatedUsing = OnRep_Reach)
	TObjectPtr<UQRItemInstance> ReachItem = nullptr;
	UPROPERTY(Replicated)
	float ReachLength = 0.0f;
	double ReachBegan = 0.0;     // this machine's clock
	FTimerHandle ReachTimer;
	TFunction<void()> ReachThen, ReachLost;
	UFUNCTION()
	void OnRep_Reach();
	void EndReach();
	bool Do(EQRInventoryRequest What, UQRItemInstance* Item,
		EQRContainerKind Kind, int32 X, int32 Y, bool bRotate);

	QRRequest::FAsker Asker;     // the asking machine
	QRRequest::FBook Book;       // authority
	double LastRequestAt = -1.0e9;
	double LastFloodNote = -1.0e9;
	double Clock() const;

	// The host has dealt with every request up to this number. Sent with the
	// goods themselves, so the answer and the change arrive together.
	UPROPERTY(ReplicatedUsing = OnRep_Answered)
	int32 Answered = 0;
	UFUNCTION()
	void OnRep_Answered();

	// Seen = the stack as the asker saw it. Destroying asks for exactly that.
	UFUNCTION(Server, Reliable)
	void Server_Request(int32 Number, EQRInventoryRequest What, UQRItemInstance* Item,
		EQRContainerKind Kind, int32 X, int32 Y, bool bRotate, int32 Seen);
	// Authority. Checks that Item is really carried here before touching it.
	bool Perform(EQRInventoryRequest What, UQRItemInstance* Item,
		EQRContainerKind Kind, int32 X, int32 Y, bool bRotate);
	bool TakeOff(UQRItemInstance* Item);

	float SpoilAccumulatedHours = 0.0f;

	// Put an instance that was living in an equip slot back into the flat
	// Items array: clears its (now stale) grid placement so it can't overlap
	// whatever was placed in those cells while it was equipped, then
	// places it fresh. No broadcast: the caller does that once, at the end.
	void ReturnInstanceToGrid(UQRItemInstance* Item);

	// Out of the grids and both hands, with no placement left behind.
	void Detach(UQRItemInstance* Item);

	// First free cells in rig, pockets, pack order. No broadcast.
	bool PlaceInFreeCells(UQRItemInstance* Item);

	// Gives cells to whatever was waiting for them. No broadcast.
	void SettleUnplaced();

	// Into empty hands, when no cells can take it.
	bool CarryInHands(UQRItemInstance* Item);

	// Pours From into Into and drops From when it is used up.
	bool MergeStacks(UQRItemInstance* From, UQRItemInstance* Into);

	// Wears New in Slot (null = nothing) and finds room for what was worn
	// there and everything in it, or changes nothing.
	// bPlanOnly answers whether it would work and changes nothing (a guest's
	// screen asks before it sends the request).
	EQRInventoryResult ChangeContainer(EQRContainerSlotType Slot, UQRItemInstance* New, bool bPlanOnly = false);
	// Whether TakeOff would find the room. Changes nothing.
	bool CanTakeOff(UQRItemInstance* Item);

	// Internal helper: reference into the right EquippedHelm / Chest / Legs
	// slot. Returns EquippedHelm for None (caller pre-checks).
	TObjectPtr<UQRItemInstance>& _ArmourRef(EQRArmourSlot Slot);

	UFUNCTION()
	void OnRep_Items();

	UFUNCTION()
	void OnRep_HandSlot();

	UFUNCTION()
	void OnRep_EquippedContainers();

	UFUNCTION()
	void OnRep_EquippedArmour();

	// Recompute MaxCarryWeightKg / MaxVolumeLiters / MaxSlots from
	// BaseCarryWeightKg + BaseVolumeLiters + BaseSlots plus the bonuses
	// contributed by EquippedChestRig and EquippedBackpack. Called whenever
	// a container is equipped, unequipped, or STR changes.
	EQRInventoryResult AddStack(UQRItemInstance* Item,int32& OutRemainder,bool bAcquired);
	void RecomputeCapacityFromContainers();
};
