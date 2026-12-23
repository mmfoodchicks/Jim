#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "QRHotbarComponent.generated.h"

class UQRItemInstance;
class UQRInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHotbarSlotChanged, int32, SlotIndex, UQRItemInstance*, NewItem);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarActiveSlotChanged, int32, NewActiveSlot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHotbarStowNoRoom, UQRItemInstance*, Item);

/**
 * Minecraft-style hotbar living on AQRCharacter.
 *
 * 9 slots, each pointing into an item already in the owner's inventory
 * (no parallel ownership — clearing a slot doesn't destroy the item, it
 * just stops the hotbar referencing it). SelectSlot(i) routes the slot's
 * item into UQRInventoryComponent::HandSlot, which the held-item mesh on
 * the character watches so the world view updates automatically.
 *
 * Authoring path:
 *   - Creative browser drags an UQRItemDefinition onto a slot widget →
 *     widget calls AssignDefinitionToSlot, which spawns a fresh instance
 *     into the inventory and registers it in the slot.
 *   - Player presses 1–9 → SelectSlot(i) is called.
 *   - Held mesh updates from HandSlot's Definition.WorldMesh.
 */
UCLASS(ClassGroup=(QuietRift), meta=(BlueprintSpawnableComponent))
class QUIETRIFTENIGMA_API UQRHotbarComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQRHotbarComponent();

	static constexpr int32 NumSlots = 9;

	// ── State ────────────────────────────────
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Slots, Category = "Hotbar")
	TArray<TObjectPtr<UQRItemInstance>> Slots;

	// -1 = nothing active (hands empty). 0..8 = slot index.
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ActiveSlot, Category = "Hotbar")
	int32 ActiveSlotIndex = -1;

	// ── Events ───────────────────────────────
	UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
	FOnHotbarSlotChanged OnSlotChanged;

	UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
	FOnHotbarActiveSlotChanged OnActiveSlotChanged;

	// ── API ──────────────────────────────────
	// Bind an existing item instance to a slot. Item must already be in the
	// owner's inventory. Pass nullptr to clear. Authority only.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hotbar")
	void AssignSlot(int32 SlotIndex, UQRItemInstance* Item);

	// Convenience: spawn a fresh instance from a definition into the
	// inventory and bind it to the slot in one call. Used by the creative
	// browser drag-drop path. Authority only.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hotbar")
	bool AssignDefinitionToSlot(int32 SlotIndex, const class UQRItemDefinition* Definition,
		int32 Quantity = 1);

	// The previous item could not be stowed in a grid (no room). It is
	// still carried, in the inventory's "Needs space" tray. Owner only.
	UPROPERTY(BlueprintAssignable, Category = "Hotbar|Events")
	FOnHotbarStowNoRoom OnStowedWithoutRoom;

	// Activate a slot with the visible swap: the held item lowers and is
	// stowed, the hand changes at the midpoint, then the new item rises
	// (SwapLowerSeconds + SwapRaiseSeconds, about 1 s). Re-selecting the
	// active slot puts the hands away; an empty slot does the same. During
	// a swap a new pick only retargets it (rapid scrolling swaps once), and
	// picking the slot already in hand cancels it. Any role -- clients RPC.
	UFUNCTION(BlueprintCallable, Category = "Hotbar")
	void SelectSlot(int32 SlotIndex);

	// Quick access binding (2026-12-18). Bind an instance the owner carries
	// (pockets, rig, pack, hand or offhand) to SlotIndex. The slot points
	// at that item, so its weight, wear and stack count are its own. An
	// instance sits in one slot at most: binding it again moves it, and
	// binding the item a slot already holds clears it. Item = nullptr
	// clears the slot. Worn gear (armour, rigs, packs) is refused. Any
	// role -- clients RPC.
	UFUNCTION(BlueprintCallable, Category = "Hotbar")
	void RequestBind(int32 SlotIndex, UQRItemInstance* Item);

	// Things worth holding: weapons, tools, food, medicine, seeds, build
	// pieces (creative wildlife too). Not worn gear or raw materials.
	UFUNCTION(BlueprintPure, Category = "Hotbar")
	static bool IsQuickUsable(const UQRItemInstance* Item);

	// Slot holding Item, or -1.
	UFUNCTION(BlueprintPure, Category = "Hotbar")
	int32 FindSlotOf(const UQRItemInstance* Item) const;

	UFUNCTION(BlueprintPure, Category = "Hotbar")
	int32 FirstEmptySlot() const;

	// ── Tool swap ───────────────────────────
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hotbar|Swap", meta = (ClampMin = "0.05"))
	float SwapLowerSeconds = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hotbar|Swap", meta = (ClampMin = "0.05"))
	float SwapRaiseSeconds = 0.55f;

	// True from the first frame of the lower to the end of the raise.
	// Attacks, swings and item use are refused while it is true.
	UFUNCTION(BlueprintPure, Category = "Hotbar|Swap")
	bool IsSwapping() const { return SwapPhase != 0; }

	// The slot the bar should light: the swap's target while one runs.
	UFUNCTION(BlueprintPure, Category = "Hotbar|Swap")
	int32 GetDisplaySlot() const { return SwapPhase == 1 ? SwapTargetSlot : ActiveSlotIndex; }

	// 0 = held up, 1 = lowered out of view. Driven by each machine's own
	// clock from the replicated phase, so it is smooth for every viewer.
	UFUNCTION(BlueprintPure, Category = "Hotbar|Swap")
	float GetLowerAlpha() const;

	// The whole swap as 0..1 (lowering is the first half), -1 when none is
	// showing. The hotbar HUD's draw indicator reads it.
	UFUNCTION(BlueprintPure, Category = "Hotbar|Swap")
	float GetSwapProgress() const;

	// Save-restore path: set the active slot WITHOUT the SelectSlot toggle
	// (SelectSlot(i) on an already-active i deactivates). -1 = no active
	// slot. bSyncHand re-routes the hand to the slot (and empties it for
	// -1); pass false to leave a restored hand item alone. Authority only.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hotbar")
	void RestoreActiveSlot(int32 SlotIndex, bool bSyncHand = true);

	// Mouse wheel: step to the next / previous slot that holds an item,
	// counting from the swap's target while one runs, so rapid scrolling
	// lands on one item and swaps once. Empty slots are skipped.
	UFUNCTION(BlueprintCallable, Category = "Hotbar")
	void SelectNext();

	UFUNCTION(BlueprintCallable, Category = "Hotbar")
	void SelectPrev();

	UFUNCTION(BlueprintPure, Category = "Hotbar")
	UQRItemInstance* GetSlot(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Hotbar")
	UQRItemInstance* GetActiveItem() const;

	// Drop the currently-held item into the world. Fails (returns nullptr)
	// if nothing held. Authority only — call from a Server RPC on the
	// character. Returns the spawned world actor on success.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hotbar")
	class AQRWorldItem* DropActiveItem(int32 QuantityToDrop = -1);

	// Drop any instance the owner holds in Items / hand / offhand (the
	// grid's Drop action, UI-4). QuantityToDrop <= 0 drops the whole stack.
	// Worn armour and containers must be unequipped by the caller first.
	// Shares the ground snap, wear / spoil capture and slot cleanup with
	// DropActiveItem. Authority only.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hotbar")
	class AQRWorldItem* DropInstance(UQRItemInstance* Item, int32 QuantityToDrop = -1);

	// The inventory screen's Drop, any role: a guest asks the server. Worn
	// gear is taken off first. True when it was dropped, or asked for.
	bool RequestDrop(UQRItemInstance* Item);

	// Clear every slot bound to Item (call after it was used up), and
	// re-sync the hand if the active slot was one of them.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hotbar")
	void ForgetInstance(UQRItemInstance* Item);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// UI-5: the hotbar holds raw instance pointers, and crafting, depot
	// deposits, grid Destroy and death drops all remove instances without
	// telling it. On every owner-inventory change (authority) any slot whose
	// instance is empty or no longer in Items / an equip slot is cleared.
	// The hand is only touched when the hand holds the pruned instance, so
	// a rifle equipped from the grid is never put away by an unrelated
	// prune. Always ends with OnSlotChanged(-1) so the HUD re-reads stack
	// counts that changed outside the hotbar.
	UFUNCTION()
	void HandleOwnerInventoryChanged();

	// ClearHandSlot broadcasts OnInventoryChanged; this stops the prune
	// from re-entering itself.
	bool bPruning = false;

	// Choosing and binding only point at things, so they carry no number
	// (UQRInventoryComponent::Ask): the last one sent is the one that counts.
	UFUNCTION(Server, Reliable)
	void Server_SelectSlot(int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void Server_RequestBind(int32 SlotIndex, UQRItemInstance* Item);

	UFUNCTION(Server, Reliable)
	void Server_RequestDrop(int32 Number, UQRItemInstance* Item);

	// The wheel steps on the server so rapid scrolling counts from the
	// server's current target, not a stale replicated one.
	UFUNCTION(Server, Reliable)
	void Server_StepSelection(int32 Direction);
	void StepSelection(int32 Direction);

	UFUNCTION(Client, Unreliable)
	void Client_StowedWithoutRoom(UQRItemInstance* Item);

	// Authority. Validates ownership + usability, then moves the binding.
	bool BindItem(int32 SlotIndex, UQRItemInstance* Item);

	// In Items, the hand or the offhand (not worn).
	bool CarriesLoose(UQRItemInstance* Item) const;

	// Another live, unbound stack of ItemId to take over a used-up slot.
	UQRItemInstance* FindRefill(FName ItemId) const;

	// Set while DropInstance runs: a dropped item's slot empties instead
	// of being refilled from a second stack.
	bool bSuppressRefill = false;

	// ActiveSlotIndex follows the hand (grid equips, eating the last
	// unit, a broken stack). Authority; skipped mid-swap.
	void SyncActiveToHand();

	// ── Swap state ──────────────────────────
	// 0 none, 1 lowering, 2 raising.
	UPROPERTY(ReplicatedUsing = OnRep_Swap)
	uint8 SwapPhase = 0;

	// -1 = put the hands away.
	UPROPERTY(ReplicatedUsing = OnRep_Swap)
	int32 SwapTargetSlot = -1;

	FTimerHandle SwapTimer;
	bool bReached = false;   // the thing wanted has just been got out of the pack
	void BeginOrRetargetSwap(int32 Target);
	void OnSwapMidpoint();
	void OnSwapFinished();
	int32 HandSlotIndex() const;

	UFUNCTION()
	void OnRep_Swap();

	// Local visual clock: phase 0 idle, 1 lowering, 2 raising, with the
	// alpha it started from so a retarget mid-raise turns smoothly.
	uint8  LocalVisPhase = 0;
	double LocalVisStart = 0.0;
	float  LocalVisAlpha0 = 0.f;
	void SetLocalVisPhase(uint8 Phase);
	double NowSeconds() const;

	UFUNCTION()
	void OnRep_Slots();

	UFUNCTION()
	void OnRep_ActiveSlot();

	void ApplyActiveSlotToHand();

	UQRInventoryComponent* GetOwnerInventory() const;
};
