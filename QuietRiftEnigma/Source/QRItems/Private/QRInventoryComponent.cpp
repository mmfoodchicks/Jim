#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRCartridgeRules.h"
#include "QRItemDefinition.h"
#include "QRMath.h"
#include "QRGridPlan.h"
#include "QRReachRules.h"
#include "TimerManager.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"
#include "Engine/ActorChannel.h"
#include <algorithm>

UQRInventoryComponent::UQRInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 5.0f; // spoil ticks every 5 real-seconds
	SetIsReplicatedByDefault(true);
}

void UQRInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRInventoryComponent, Items);
	DOREPLIFETIME(UQRInventoryComponent, HandSlot);
	DOREPLIFETIME(UQRInventoryComponent, OffhandSlot);
	DOREPLIFETIME(UQRInventoryComponent, HandsSlotState);
	DOREPLIFETIME(UQRInventoryComponent, ShoulderStackMax);
	DOREPLIFETIME(UQRInventoryComponent, MaxCarryWeightKg);
	DOREPLIFETIME(UQRInventoryComponent, MaxVolumeLiters);
	DOREPLIFETIME(UQRInventoryComponent, MaxSlots);
	DOREPLIFETIME(UQRInventoryComponent, EquippedChestRig);
	DOREPLIFETIME(UQRInventoryComponent, EquippedBackpack);
	DOREPLIFETIME(UQRInventoryComponent, EquippedHelm);
	DOREPLIFETIME(UQRInventoryComponent, EquippedChestArmour);
	DOREPLIFETIME(UQRInventoryComponent, EquippedLegsArmour);
	DOREPLIFETIME(UQRInventoryComponent, BaseCarryWeightKg);
	DOREPLIFETIME(UQRInventoryComponent, BaseVolumeLiters);
	DOREPLIFETIME(UQRInventoryComponent, BaseSlots);
	DOREPLIFETIME_CONDITION(UQRInventoryComponent, Answered, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQRInventoryComponent, ReachItem, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQRInventoryComponent, ReachLength, COND_OwnerOnly);
}

bool UQRInventoryComponent::ReplicateSubobjects(UActorChannel* Channel, FOutBunch* Bunch,
	FReplicationFlags* RepFlags)
{
	bool bWrote = Super::ReplicateSubobjects(Channel, Bunch, RepFlags);
	for (UQRItemInstance* Item : Items)
	{
		if (Item) bWrote |= Channel->ReplicateSubobject(Item, *Bunch, *RepFlags);
	}
	TArray<UQRItemInstance*> Equipped;
	GetEquippedInstances(Equipped);
	for (UQRItemInstance* Item : Equipped)
	{
		bWrote |= Channel->ReplicateSubobject(Item, *Bunch, *RepFlags);
	}
	return bWrote;
}

void UQRInventoryComponent::GetEquippedInstances(TArray<UQRItemInstance*>& Out) const
{
	auto Add = [&Out](UQRItemInstance* I) { if (I) Out.Add(I); };
	Add(HandSlot);
	Add(OffhandSlot);
	Add(EquippedHelm);
	Add(EquippedChestArmour);
	Add(EquippedLegsArmour);
	Add(EquippedChestRig);
	Add(EquippedBackpack);
}

namespace QRInventoryCells
{
	struct FFound
	{
		EQRContainerKind Kind = EQRContainerKind::None;
		QRGridPlan::Spot At{};
	};

	static QRGridPlan::Piece PieceOf(int32 Index, const UQRItemDefinition& Def)
	{
		return { Index, FMath::Max(Def.GridFootprintW, 1), FMath::Max(Def.GridFootprintH, 1), int(Def.Category) };
	}

	// First free cells for one of these, as if Leaving were already gone:
	// the grid asked for first, then rig, pockets, pack.
	static bool Find(const UQRInventoryComponent& Inv, const UQRItemDefinition* Def,
		const UQRItemInstance* Leaving, FFound& Out, EQRContainerKind First = EQRContainerKind::None)
	{
		if (!Def) return false;
		const QRGridPlan::Piece P = PieceOf(0, *Def);
		for (const EQRContainerKind Kind : { First, EQRContainerKind::ChestRig, EQRContainerKind::Body, EQRContainerKind::Backpack })
		{
			int32 W = 0, H = 0;
			if (!Inv.GetGridSize(Kind, W, H)) continue;
			if (!QRGridPlan::FirstFit(P, W, H,
				[&](int X, int Y, int SX, int SY) { return Inv.IsRectFree(Kind, X, Y, SX, SY, Leaving); }, Out.At)) continue;
			Out.Kind = Kind;
			return true;
		}
		return false;
	}

	static void Put(UQRItemInstance& Item, EQRContainerKind Kind, int32 X, int32 Y, bool bRotated)
	{
		Item.ContainerKind = Kind;
		Item.GridX = X;
		Item.GridY = Y;
		Item.bRotated = bRotated;
	}

	// Whether the hands could take Item once Leaving has left them.
	static bool HandsFree(const UQRInventoryComponent& Inv, const UQRItemDefinition* Def, const UQRItemInstance* Leaving = nullptr)
	{
		if (!Def || Inv.HandsSlotState == EQRHandsSlotState::LockedByAction) return false;
		if (Inv.HandSlot && Inv.HandSlot != Leaving) return false;
		return !Def->bIsTwoHanded || !Inv.OffhandSlot || Inv.OffhandSlot == Leaving;
	}
}

void UQRInventoryComponent::Detach(UQRItemInstance* Item)
{
	if (!Item) return;
	Items.Remove(Item);
	if (HandSlot == Item)
	{
		HandSlot = nullptr;
		HandsSlotState = EQRHandsSlotState::Empty;
	}
	if (OffhandSlot == Item) OffhandSlot = nullptr;
	Item->ContainerKind = EQRContainerKind::None;
	Item->GridX = -1;
	Item->GridY = -1;
}

bool UQRInventoryComponent::PlaceInFreeCells(UQRItemInstance* Item)
{
	QRInventoryCells::FFound C;
	if (!Item || !QRInventoryCells::Find(*this, Item->Definition, Item, C)) return false;
	QRInventoryCells::Put(*Item, C.Kind, C.At.X, C.At.Y, C.At.Rotated);
	return true;
}

bool UQRInventoryComponent::HasUnplacedItem() const
{
	return Items.ContainsByPredicate([](const UQRItemInstance* I)
		{ return I && I->ContainerKind == EQRContainerKind::None; });
}

void UQRInventoryComponent::SettleUnplaced()
{
	for (UQRItemInstance* Item : Items)
	{
		if (Item && Item->ContainerKind == EQRContainerKind::None) PlaceInFreeCells(Item);
	}
}

bool UQRInventoryComponent::CarryInHands(UQRItemInstance* Item)
{
	if (!Item || !QRInventoryCells::HandsFree(*this, Item->Definition)) return false;
	HandSlot = Item;
	HandsSlotState = EQRHandsSlotState::Occupied;
	return true;
}

bool UQRInventoryComponent::MergeStacks(UQRItemInstance* From, UQRItemInstance* Into)
{
	if (!From || !Into || !Into->CanMergeWith(From)) return false;
	const int32 Moved = Into->Absorb(*From, From->Quantity);
	if (Moved <= 0) return false;
	From->Quantity -= Moved;
	if (From->Quantity <= 0) Detach(From);
	return true;
}

void UQRInventoryComponent::ReturnInstanceToGrid(UQRItemInstance* Item)
{
	if (!Item) return;
	Items.AddUnique(Item);
	// The placement it had before being equipped is stale: those cells may
	// be occupied by something else now. Clear and re-place fresh.
	Item->ContainerKind = EQRContainerKind::None;
	Item->GridX = -1;
	Item->GridY = -1;
	PlaceInFreeCells(Item);
}

EQRInventoryResult UQRInventoryComponent::TryAddItem(UQRItemInstance* Item, int32& OutRemainder)
{
	return AddStack(Item,OutRemainder,true);
}

int32 UQRInventoryComponent::TransferStackTo(UQRInventoryComponent* Destination,UQRItemInstance* Item,int32 Limit)
{
	// A stack in the hands may go too (ConsumeInstance empties the hand).
	const bool bMine=Items.Contains(Item) || (Item && (Item==HandSlot || Item==OffhandSlot));
	if (!Destination || Destination==this || !Item || !Item->IsValid() || !bMine ||
		!GetOwner() || !GetOwner()->HasAuthority() || !Destination->GetOwner() ||
		!Destination->GetOwner()->HasAuthority()) return 0;
	const int32 Count=FMath::Min(Limit,Item->Quantity);
	if (Count<=0) return 0;
	UQRItemInstance* Batch=Item;
	if (Count!=Item->Quantity)
	{
		Batch=NewObject<UQRItemInstance>(this);
		Batch->Initialize(Item->Definition,Count);
		Batch->CopyStateFrom(Item);
	}
	int32 Left=Count;
	Destination->AddStack(Batch,Left,false);
	if (Count>Left) ConsumeInstance(Item,Count-Left);
	return Count-Left;
}

TArray<UQRItemInstance*> UQRInventoryComponent::GetLooseGoods() const
{
	TArray<UQRItemInstance*> Out;
	for (UQRItemInstance* Item : Items) if (Item && Item->IsValid()) Out.Add(Item);
	for (UQRItemInstance* Held : {HandSlot.Get(),OffhandSlot.Get()})
	{
		if (Held && Held->IsValid() && Held->Definition->MaxDurability<=0.0f && Held->Definition->LiquidCapacityML<=0
			&& Held->Definition->Category!=EQRItemCategory::Weapon) Out.AddUnique(Held);
	}
	return Out;
}

EQRInventoryResult UQRInventoryComponent::AddStack(UQRItemInstance* Item,int32& OutRemainder,bool bAcquired)
{
	if (!Item || !Item->Definition)
	{
		OutRemainder = Item ? Item->Quantity : 0;
		return EQRInventoryResult::InvalidItem;
	}
	if (!Takes(Item->Definition))
	{
		OutRemainder = Item->Quantity;
		return EQRInventoryResult::WrongSlot;
	}

	// Clamp at runtime so malformed CSV data (negative MassKg/VolumeLiters) can't bypass limits
	const float MassKg    = FMath::Max(Item->Definition->MassKg,    0.001f);
	const float VolLiters = FMath::Max(Item->Definition->VolumeLiters, 0.001f);

	// Guard against 0 or negative stack size from malformed definition (would cause infinite loop)
	const int32 StackMax = FMath::Max(Item->Definition->MaxStackSize, 1);

	// Compute how many units capacity actually allows right now
	const float FreeWeight = FMath::Max(MaxCarryWeightKg - GetCurrentWeightKg(), 0.0f);
	const float FreeVolume = FMath::Max(MaxVolumeLiters  - GetCurrentVolumeLiters(), 0.0f);
	const int32 MaxByWeight = FMath::FloorToInt(FreeWeight / MassKg);
	const int32 MaxByVolume = FMath::FloorToInt(FreeVolume / VolLiters);
	const int32 MaxFit = FMath::Min(Item->Quantity, FMath::Min(MaxByWeight, MaxByVolume));

	if (MaxFit <= 0)
	{
		OutRemainder = Item->Quantity;
		return MaxByWeight <= 0 ? EQRInventoryResult::TooHeavy : EQRInventoryResult::Full;
	}

	int32 Remaining = MaxFit;

	// Fill every part-used stack of the same thing first: the grids, then
	// what is in hand.
	if (StackMax > 1)
	{
		auto TopUp = [&](UQRItemInstance* Into)
		{
			if (Remaining > 0 && Into && Into->CanMergeWith(Item)) Remaining -= Into->Absorb(*Item, Remaining);
		};
		for (UQRItemInstance* Into : Items) TopUp(Into);
		TopUp(HandSlot);
		TopUp(OffhandSlot);
	}

	// Open new stacks for the rest, checking capacity again each time. A person
	// is limited by cells, and may owe some to what was stowed without room;
	// anything else by the number of stacks.
	const bool bSpaceOwed = bNeedsFreeCells && HasUnplacedItem();
	while (Remaining > 0 && (bNeedsFreeCells ? !bSpaceOwed : Items.Num() < MaxSlots))
	{
		// Re-check capacity so partial adds stay honest (bulk of guard already done above, but
		// protecting against future multi-threaded callers and accumulated rounding drift)
		const float FreeW = FMath::Max(MaxCarryWeightKg - GetCurrentWeightKg(), 0.0f);
		const float FreeV = FMath::Max(MaxVolumeLiters  - GetCurrentVolumeLiters(), 0.0f);
		const int32 SlotMax = FMath::Min(StackMax, FMath::Min(FMath::FloorToInt(FreeW / MassKg),
		                                                        FMath::FloorToInt(FreeV / VolLiters)));
		if (SlotMax <= 0) break;

		UQRItemInstance* NewInst = NewObject<UQRItemInstance>(this);
		NewInst->Initialize(Item->Definition, FMath::Min(Remaining, SlotMax));
		// Durability / spoil / edibility / canteen water / loaded rounds
		// (durability was once reset to new on every pickup).
		NewInst->CopyStateFrom(Item);

		// Auto-place the new instance in the first free cells across grids.
		// Where only stacks are counted it stays in Items without a cell when
		// the grid is full; a person has to have the room.
		int32 SlotIdx = Items.Add(NewInst);
		if (!PlaceInFreeCells(NewInst) && bNeedsFreeCells)
		{
			Items.RemoveAt(SlotIdx);
			SlotIdx = INDEX_NONE;
			if (!CarryInHands(NewInst)) break;
		}
		Remaining -= NewInst->Quantity;
		OnInventoryChanged.Broadcast();
		OnItemAdded.Broadcast(NewInst, SlotIdx);
	}

	// Any quantity that couldn't fit (slots full or capacity hit mid-loop)
	OutRemainder = Item->Quantity - MaxFit + Remaining;
	if (Remaining == MaxFit) return EQRInventoryResult::Full;   // nothing changed
	if (bAcquired && MaxFit - Remaining > 0)
	{
		OnItemQuantityAdded.Broadcast(Item->Definition->ItemId, MaxFit - Remaining);
	}
	OnInventoryChanged.Broadcast();
	return OutRemainder == 0 ? EQRInventoryResult::Success : EQRInventoryResult::Full;
}

EQRInventoryResult UQRInventoryComponent::TryAddByDefinition(const UQRItemDefinition* Def, int32 Quantity, int32& OutRemainder)
{
	if (!Def)
	{
		OutRemainder = Quantity;
		return EQRInventoryResult::InvalidItem;
	}

	// Reject nonsensical quantities up-front — prevents INT_MAX overflow in mass*qty
	if (Quantity <= 0 || Quantity > 9999)
	{
		OutRemainder = Quantity;
		return EQRInventoryResult::InvalidItem;
	}

	// Parent to this component (not the owning actor) so the staging
	// instance has a stable outer while TryAddItem copies it into real
	// stacks; it becomes unreferenced garbage afterwards either way.
	UQRItemInstance* Temp = NewObject<UQRItemInstance>(this);
	Temp->Initialize(Def, Quantity);
	return TryAddItem(Temp, OutRemainder);
}

UQRItemInstance* UQRInventoryComponent::ForceAddByDefinition(const UQRItemDefinition* Def, int32 Quantity)
{
	if (!Def || Quantity <= 0 || Quantity > 9999) return nullptr;

	// Sidestep the weight/volume check — Wildlife items in particular
	// weigh 50 kg and bust the player's default carry limit, so the
	// regular TryAddByDefinition path returns TooHeavy and the creative
	// hotbar slot stays empty. Here we just construct an instance and
	// drop it into Items[] directly.
	UQRItemInstance* Inst = NewObject<UQRItemInstance>(this);
	Inst->Initialize(Def, Quantity);
	const int32 SlotIdx = Items.Add(Inst);

	// Try to place into a grid cell for the inventory UI; harmless if
	// the grid is full.
	PlaceInFreeCells(Inst);
	OnItemAdded.Broadcast(Inst, SlotIdx);
	OnItemQuantityAdded.Broadcast(Def->ItemId, Quantity);
	OnInventoryChanged.Broadcast();
	return Inst;
}

bool UQRInventoryComponent::TryRemoveItem(FName ItemId, int32 Quantity)
{
	if (CountItem(ItemId) < Quantity)
		return false;

	int32 Remaining = Quantity;
	for (int32 i = Items.Num() - 1; i >= 0 && Remaining > 0; --i)
	{
		UQRItemInstance* Inst = Items[i];
		// Guard Definition — replicated instances may arrive before their Definition asset resolves
		if (!Inst || !Inst->Definition || Inst->Definition->ItemId != ItemId) continue;

		int32 ToRemove = FMath::Min(Inst->Quantity, Remaining);
		Inst->Quantity -= ToRemove;
		Remaining -= ToRemove;
		OnItemRemoved.Broadcast(Inst, ToRemove);

		if (Inst->Quantity <= 0)
			Items.RemoveAt(i);
	}

	// Grid stacks exhausted — drain equipped/held instances last so loose
	// copies are always consumed before the one you're wearing/wielding.
	if (Remaining > 0)
	{
		auto DrainSlot = [&](TObjectPtr<UQRItemInstance>& SlotRef)
		{
			if (Remaining <= 0 || !SlotRef || !SlotRef->Definition) return;
			if (SlotRef->Definition->ItemId != ItemId) return;
			const int32 ToRemove = FMath::Min(SlotRef->Quantity, Remaining);
			SlotRef->Quantity -= ToRemove;
			Remaining -= ToRemove;
			OnItemRemoved.Broadcast(SlotRef, ToRemove);
			if (SlotRef->Quantity <= 0)
			{
				if (SlotRef == HandSlot) HandsSlotState = EQRHandsSlotState::Empty;
				SlotRef = nullptr;
			}
		};
		DrainSlot(HandSlot);
		DrainSlot(OffhandSlot);
		DrainSlot(EquippedHelm);
		DrainSlot(EquippedChestArmour);
		DrainSlot(EquippedLegsArmour);
		// Worn rig/backpack are deliberately NOT drainable here — destroying
		// an equipped container would orphan the items placed in its grid.
		// Unequip first; the loose container is then a normal grid item.
	}

	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return Remaining == 0;
}

namespace QRRoundsByLoad
{
	static bool Is(const UQRItemInstance* Item, FName ItemId, FName Load)
	{
		return Item && Item->IsValid() && Item->Definition->ItemId == ItemId && Item->GetLoad() == Load;
	}
}

int32 UQRInventoryComponent::CountLoad(FName ItemId, FName Load) const
{
	int32 Total = 0;
	for (const UQRItemInstance* Item : Items) if (QRRoundsByLoad::Is(Item, ItemId, Load)) Total += Item->Quantity;
	for (const UQRItemInstance* Held : {HandSlot.Get(), OffhandSlot.Get()})
		if (QRRoundsByLoad::Is(Held, ItemId, Load)) Total += Held->Quantity;
	return Total;
}

UQRItemInstance* UQRInventoryComponent::DeepRounds(FName ItemId, FName Load) const
{
	for (const UQRItemInstance* Held : {HandSlot.Get(), OffhandSlot.Get()})
		if (QRRoundsByLoad::Is(Held, ItemId, Load)) return nullptr;
	UQRItemInstance* Deep = nullptr;
	for (UQRItemInstance* Item : Items)
	{
		if (!QRRoundsByLoad::Is(Item, ItemId, Load)) continue;
		if (ReachSeconds(Item) <= 0.0f) return nullptr;
		Deep = Item;
	}
	return Deep;
}

int32 UQRInventoryComponent::TakeLoad(FName ItemId, FName Load, int32 Count)
{
	int32 Taken = 0;
	while (Taken < Count)
	{
		UQRItemInstance* Stack = nullptr;
		for (int32 At = Items.Num() - 1; At >= 0 && !Stack; --At) if (QRRoundsByLoad::Is(Items[At], ItemId, Load)) Stack = Items[At];
		if (!Stack && QRRoundsByLoad::Is(HandSlot, ItemId, Load)) Stack = HandSlot;
		if (!Stack && QRRoundsByLoad::Is(OffhandSlot, ItemId, Load)) Stack = OffhandSlot;
		const int32 Part = Stack ? FMath::Min(Stack->Quantity, Count - Taken) : 0;
		if (Part <= 0 || !ConsumeInstance(Stack, Part)) break;
		Taken += Part;
	}
	return Taken;
}

int32 UQRInventoryComponent::AddLoad(const UQRItemDefinition* Def, int32 Count, FName Load)
{
	if (!Def || Count <= 0) return FMath::Max(Count, 0);
	UQRItemInstance* Rounds = NewObject<UQRItemInstance>(this);
	Rounds->Initialize(Def, Count);
	Rounds->SetLoad(Load);
	int32 Left = Count;
	TryAddItem(Rounds, Left);
	return Left;
}

int32 UQRInventoryComponent::TakeRounds(FName ItemId, int32 Count, FName& OutLoad)
{
	OutLoad = NAME_None;
	for (const QRCartridge::ELoad Load : {QRCartridge::ELoad::Good, QRCartridge::ELoad::Rough, QRCartridge::ELoad::Match})
	{
		const FName Word = Load == QRCartridge::ELoad::Good ? FName(NAME_None) : FName(QRCartridge::WordOf(Load).data());
		const int32 Got = TakeLoad(ItemId, Word, Count);
		if (Got <= 0) continue;
		OutLoad = Word;
		return Got;
	}
	return 0;
}

bool UQRInventoryComponent::ConsumeInstance(UQRItemInstance* Item, int32 Quantity)
{
	if (!Item || Quantity <= 0 || Item->Quantity <= 0) return false;
	const bool bInGrid = Items.Contains(Item);
	if (!bInGrid && HandSlot != Item && OffhandSlot != Item) return false;

	const int32 ToRemove = FMath::Min(Quantity, Item->Quantity);
	Item->Quantity -= ToRemove;
	OnItemRemoved.Broadcast(Item, ToRemove);

	if (Item->Quantity <= 0)
	{
		if (bInGrid) Items.Remove(Item);
		if (HandSlot == Item)
		{
			HandSlot = nullptr;
			HandsSlotState = EQRHandsSlotState::Empty;
		}
		if (OffhandSlot == Item) OffhandSlot = nullptr;
		SettleUnplaced();
	}

	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::TryEquipToHandSlot(UQRItemInstance* Item)
{
	if (!Item || !Item->IsValid()) return false;
	if (HandsSlotState == EQRHandsSlotState::LockedByAction) return false;
	if (Item->Definition && Item->Definition->bIsBulkItem && HandsSlotState == EQRHandsSlotState::Occupied)
		return false;

	// Already holding this exact instance — nothing to do.
	if (HandSlot == Item) return true;

	// Worn gear is taken off through its own slot first; equipping it to
	// the hand from here would leave it worn AND held.
	if (Item == EquippedHelm || Item == EquippedChestArmour || Item == EquippedLegsArmour
		|| Item == EquippedChestRig || Item == EquippedBackpack) return false;

	// The new one leaves its cells before the old one looks for some.
	// Offhand to hand is a move (a hotbar pick of the offhand item), not a
	// copy: it was held in both and counted twice.
	UQRItemInstance* Previous=HandSlot;
	Detach(Item);

	HandSlot = Item;
	HandsSlotState = EQRHandsSlotState::Occupied;
	if (Previous && Previous->IsValid()) ReturnInstanceToGrid(Previous);

	// Two-handed primary forces the offhand back into the grid -- you can't
	// hold a shield while wielding a rifle. Return it to Items so it's still
	// in the inventory, just no longer wielded.
	if (Item->Definition && Item->Definition->bIsTwoHanded && OffhandSlot)
	{
		UQRItemInstance* Was = OffhandSlot;
		OffhandSlot = nullptr;
		if (Was->IsValid()) ReturnInstanceToGrid(Was);
	}

	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::TryEquipToOffhand(UQRItemInstance* Item)
{
	if (!Item || !Item->IsValid()) return false;
	// Block when the primary is two-handed.
	if (HandSlot && HandSlot->Definition && HandSlot->Definition->bIsTwoHanded)
	{
		return false;
	}
	if (OffhandSlot == Item) return true;
	if (Item == EquippedHelm || Item == EquippedChestArmour || Item == EquippedLegsArmour
		|| Item == EquippedChestRig || Item == EquippedBackpack) return false;

	UQRItemInstance* Was = OffhandSlot;
	Detach(Item);      // from the grid, or from the main hand (a move, not a copy)
	OffhandSlot = Item;
	if (Was && Was->IsValid()) ReturnInstanceToGrid(Was);
	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return true;
}

void UQRInventoryComponent::ClearOffhand()
{
	// Same instance returns to the grid — NOT TryAddItem, which would copy
	// quantity into fresh stacks and silently drop per-instance state like
	// durability while orphaning the original object.
	UQRItemInstance* Was = OffhandSlot;
	OffhandSlot = nullptr;
	if (Was && Was->IsValid()) ReturnInstanceToGrid(Was);
	OnInventoryChanged.Broadcast();
}

void UQRInventoryComponent::ClearHandSlot()
{
	// Same instance returns to the grid (see ClearOffhand note) — preserves
	// durability/spoil and keeps hotbar slots pointing at a live instance.
	UQRItemInstance* Was = HandSlot;
	HandSlot = nullptr;
	HandsSlotState = EQRHandsSlotState::Empty;
	if (Was && Was->IsValid()) ReturnInstanceToGrid(Was);
	OnInventoryChanged.Broadcast();
}

void UQRInventoryComponent::ForceUnlockHandsSlot()
{
	// Recovery path for interrupted actions (death, save-load, ability cancel)
	// Does NOT try to return a hand item — just drops the lock.
	if (HandsSlotState == EQRHandsSlotState::LockedByAction)
	{
		HandsSlotState = HandSlot ? EQRHandsSlotState::Occupied : EQRHandsSlotState::Empty;
		OnInventoryChanged.Broadcast();
	}
}

int32 UQRInventoryComponent::CountItem(FName ItemId) const
{
	int32 Total = 0;
	for (const UQRItemInstance* Inst : Items)
	{
		if (Inst && Inst->Definition && Inst->Definition->ItemId == ItemId)
			Total += Inst->Quantity;
	}
	// Equipped/held instances count too — otherwise "has the player got a
	// torch?" says no while one is literally in their hand, and crafting/
	// quest checks desync from TryRemoveItem (which can consume equipped).
	// Worn rig/backpack are excluded to mirror TryRemoveItem, which refuses
	// to drain them (destroying a worn container would orphan its contents).
	const UQRItemInstance* Countable[5] = {
		HandSlot, OffhandSlot, EquippedHelm, EquippedChestArmour, EquippedLegsArmour };
	for (const UQRItemInstance* Inst : Countable)
	{
		if (Inst && Inst->Definition && Inst->Definition->ItemId == ItemId)
			Total += Inst->Quantity;
	}
	return Total;
}

bool UQRInventoryComponent::HasItem(FName ItemId, int32 MinQuantity) const
{
	return CountItem(ItemId) >= MinQuantity;
}

float UQRInventoryComponent::GetCurrentWeightKg() const
{
	float Total = 0.0f;
	for (const UQRItemInstance* Inst : Items)
	{
		if (Inst && Inst->Definition)
			Total += Inst->Definition->MassKg * Inst->Quantity;
	}
	// Equipped gear lives outside Items[] but you're still carrying it — a
	// 4 kg rifle in hand or a 3 kg rig on your chest counts toward
	// encumbrance just like it would loose in the pack.
	TArray<UQRItemInstance*> Equipped;
	GetEquippedInstances(Equipped);
	for (const UQRItemInstance* Inst : Equipped)
	{
		if (Inst->Definition)
			Total += Inst->Definition->MassKg * Inst->Quantity;
	}
	return Total;
}

float UQRInventoryComponent::GetCurrentVolumeLiters() const
{
	float Total = 0.0f;
	for (const UQRItemInstance* Inst : Items)
	{
		if (Inst && Inst->Definition)
			Total += Inst->Definition->VolumeLiters * Inst->Quantity;
	}
	// Worn/held gear doesn't consume pack volume — it's on your body, not
	// in a bag. Weight counts (see above); volume intentionally does not.
	return Total;
}

bool UQRInventoryComponent::IsOverEncumbered() const
{
	return GetCurrentWeightKg() > MaxCarryWeightKg || GetCurrentVolumeLiters() > MaxVolumeLiters;
}

bool UQRInventoryComponent::IsSprintBlocked() const
{
	return UQRMath::EncumbranceRatio(GetCurrentWeightKg(), MaxCarryWeightKg) >= SprintEncumbranceRatio;
}

void UQRInventoryComponent::SetShoulderStackFromSTR(int32 STR)
{
	ShoulderStackMax = UQRMath::ShoulderStackMax(STR);
}

void UQRInventoryComponent::SetCarryCapacityFromSTR(int32 STR)
{
	BaseCarryWeightKg = UQRMath::CarryCapacityKg(STR);
	RecomputeCapacityFromContainers();
}

void UQRInventoryComponent::RecomputeCapacityFromContainers()
{
	float WeightBonus = 0.0f;
	float VolumeBonus = 0.0f;
	int32 SlotBonus   = 0;

	auto AddBonusFor = [&](UQRItemInstance* Container)
	{
		if (!Container || !Container->Definition) return;
		const UQRItemDefinition* Def = Container->Definition;
		if (Def->ContainerSlot == EQRContainerSlotType::None) return;
		WeightBonus += FMath::Max(Def->ContainerCarryBonusKg, 0.0f);
		VolumeBonus += FMath::Max(Def->ContainerVolumeBonusLiters, 0.0f);
		SlotBonus   += FMath::Max(Def->ContainerGridW * Def->ContainerGridH, 0);
	};

	AddBonusFor(EquippedChestRig);
	AddBonusFor(EquippedBackpack);

	MaxCarryWeightKg = BaseCarryWeightKg + WeightBonus;
	MaxVolumeLiters  = BaseVolumeLiters  + VolumeBonus;
	MaxSlots         = BaseSlots         + SlotBonus;

	OnInventoryChanged.Broadcast();
}

UQRItemInstance* UQRInventoryComponent::GetEquippedContainer(EQRContainerSlotType Slot) const
{
	switch (Slot)
	{
		case EQRContainerSlotType::ChestRig: return EquippedChestRig;
		case EQRContainerSlotType::Backpack: return EquippedBackpack;
		default:                              return nullptr;
	}
}

EQRInventoryResult UQRInventoryComponent::TryEquipContainer(UQRItemInstance* Item)
{
	if (!Item || !Item->Definition) return EQRInventoryResult::InvalidItem;
	const EQRContainerSlotType Slot = Item->Definition->ContainerSlot;
	if (Slot != EQRContainerSlotType::ChestRig && Slot != EQRContainerSlotType::Backpack)
		return EQRInventoryResult::WrongSlot;
	return ChangeContainer(Slot, Item);
}

EQRInventoryResult UQRInventoryComponent::TryUnequipContainer(EQRContainerSlotType Slot, UQRItemInstance*& OutRemovedContainer)
{
	OutRemovedContainer = nullptr;
	UQRItemInstance* Container = GetEquippedContainer(Slot);
	if (!Container || !Container->Definition) return EQRInventoryResult::InvalidItem;
	const EQRInventoryResult Result = ChangeContainer(Slot, nullptr);
	if (Result == EQRInventoryResult::Success) OutRemovedContainer = Container;
	return Result;
}

EQRInventoryResult UQRInventoryComponent::ChangeContainer(EQRContainerSlotType Slot, UQRItemInstance* New, bool bPlanOnly)
{
	const bool bRig = Slot == EQRContainerSlotType::ChestRig;
	const EQRContainerKind Kind  = bRig ? EQRContainerKind::ChestRig : EQRContainerKind::Backpack;
	const EQRContainerKind Other = bRig ? EQRContainerKind::Backpack : EQRContainerKind::ChestRig;
	UQRItemInstance* Old = GetEquippedContainer(Slot);
	if (Old == New) return EQRInventoryResult::Success;
	const UQRItemDefinition* NewDef = New ? New->Definition.Get() : nullptr;
	const UQRItemDefinition* OldDef = Old ? Old->Definition.Get() : nullptr;

	// Plan it all first; nothing below changes until every item has a place.
	std::vector<QRGridPlan::Grid> Grids;
	if (NewDef) Grids.push_back({ int(Kind), NewDef->ContainerGridW, NewDef->ContainerGridH });
	Grids.push_back({ int(EQRContainerKind::Body), InventoryGridW, InventoryGridH });
	int32 OtherW = 0, OtherH = 0;
	if (GetGridSize(Other, OtherW, OtherH)) Grids.push_back({ int(Other), OtherW, OtherH });

	// A larger pack takes everything over in the cells it lay in. Otherwise
	// the contents are repacked: the new one first, then pockets, then the
	// other container.
	const bool bKeepLayout = NewDef && OldDef
		&& NewDef->ContainerGridW >= OldDef->ContainerGridW && NewDef->ContainerGridH >= OldDef->ContainerGridH;
	TArray<UQRItemInstance*> Carried;
	std::vector<QRGridPlan::Piece> Moving;
	std::vector<QRGridPlan::Put> Lying;
	for (UQRItemInstance* Item : Items)
	{
		if (!Item || !Item->Definition || Item == New || Item->ContainerKind == EQRContainerKind::None) continue;
		const int32 Index = Carried.Add(Item);
		if (Item->ContainerKind == Kind && !bKeepLayout)
		{
			Moving.push_back(QRInventoryCells::PieceOf(Index, *Item->Definition));
			continue;
		}
		int32 W = 0, H = 0;
		GetItemFootprint(Item, W, H);
		Lying.push_back({ Index, int(Item->ContainerKind), Item->GridX, Item->GridY, W, H, Item->bRotated });
	}
	if (!QRGridPlan::PlaceAll(Moving, Grids, Lying)) return EQRInventoryResult::WouldNotFit;

	// The old one: pockets, the other container, inside the new one, or in
	// the hands when they are free.
	constexpr int32 OldIndex = -1;
	bool bOldInHands = false;
	if (OldDef)
	{
		if (NewDef) std::rotate(Grids.begin(), Grids.begin() + 1, Grids.end());
		if (!QRGridPlan::PlaceIn(QRInventoryCells::PieceOf(OldIndex, *OldDef), Grids, Lying))
		{
			if (!QRInventoryCells::HandsFree(*this, OldDef, New)) return EQRInventoryResult::WouldNotFit;
			bOldInHands = true;
		}

		// Never leave more weight or bulk over the limit than there was.
		auto Worse = [](float Load, float Cap, float LoadAfter, float CapAfter)
			{ return LoadAfter > CapAfter && LoadAfter - CapAfter > FMath::Max(Load - Cap, 0.0f) + 0.01f; };
		auto Bonus = [](const UQRItemDefinition* D, float UQRItemDefinition::* Field)
			{ return D ? FMath::Max(D->*Field, 0.0f) : 0.0f; };
		const float Kg = GetCurrentWeightKg(), Litres = GetCurrentVolumeLiters();
		const float KgAfter = Kg + (New && !Holds(New) ? NewDef->MassKg : 0.0f);
		const float LitresAfter = Litres - (New && Items.Contains(New) ? NewDef->VolumeLiters : 0.0f)
			+ (bOldInHands ? 0.0f : OldDef->VolumeLiters);
		if (Worse(Kg, MaxCarryWeightKg, KgAfter, MaxCarryWeightKg
				- Bonus(OldDef, &UQRItemDefinition::ContainerCarryBonusKg) + Bonus(NewDef, &UQRItemDefinition::ContainerCarryBonusKg))
			|| Worse(Litres, MaxVolumeLiters, LitresAfter, MaxVolumeLiters
				- Bonus(OldDef, &UQRItemDefinition::ContainerVolumeBonusLiters) + Bonus(NewDef, &UQRItemDefinition::ContainerVolumeBonusLiters)))
		{
			return EQRInventoryResult::WouldNotFit;
		}
	}

	if (bPlanOnly) return EQRInventoryResult::Success;

	// Do it. New may be loose, in a hand, or fresh from a bench or a save.
	Detach(New);
	if (bRig) EquippedChestRig = New;
	else      EquippedBackpack = New;
	if (Old && !bOldInHands) Items.Add(Old);
	for (const QRGridPlan::Put& P : Lying)
	{
		QRInventoryCells::Put(P.Index == OldIndex ? *Old : *Carried[P.Index],
			EQRContainerKind(P.Kind), P.X, P.Y, P.Rotated);
	}
	if (bOldInHands) CarryInHands(Old);
	SettleUnplaced();

	RecomputeCapacityFromContainers();   // broadcasts OnInventoryChanged
	if (Old) OnItemRemoved.Broadcast(Old, 1);
	if (New) OnItemAdded.Broadcast(New, INDEX_NONE);
	return EQRInventoryResult::Success;
}

TArray<UQRItemInstance*> UQRInventoryComponent::GetItemsByCategory(EQRItemCategory Category) const
{
	TArray<UQRItemInstance*> Result;
	for (UQRItemInstance* Inst : Items)
	{
		if (Inst && Inst->Definition && Inst->Definition->Category == Category)
			Result.Add(Inst);
	}
	return Result;
}

void UQRInventoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Accumulate real-time into GAME-hours. The old /3600 used REAL hours,
	// so at the 20-minute game day food spoiled ~72× slower than the
	// vitals sim assumes.
	AdvanceFoodByHours(DeltaTime * SpoilGameHoursPerRealSecond);
}

float (*UQRInventoryComponent::SpoilScaleFor)(const UObject*) = nullptr;

void UQRInventoryComponent::AdvanceFoodByHours(float Hours)
{
	if (Hours<=0.f) return;
	SpoilAccumulatedHours += Hours;
	if (SpoilAccumulatedHours >= 0.01f)
	{
		const float Aged = SpoilAccumulatedHours * (SpoilScaleFor ? SpoilScaleFor(this) : 1.0f)
			* FMath::Max(SpoilScale, 0.0f);
		for (UQRItemInstance* Inst : Items)
		{
			if (Inst) Inst->AdvanceSpoilByHours(Aged);
		}
		// Equipping moves an instance out of Items, so food held in the
		// hand / offhand never spoiled.
		if (HandSlot)    HandSlot->AdvanceSpoilByHours(Aged);
		if (OffhandSlot) OffhandSlot->AdvanceSpoilByHours(Aged);
		SpoilAccumulatedHours = 0.0f;
	}
}

// ── Spatial Placement (Tarkov-style) ────────────────────────────────────────

bool UQRInventoryComponent::GetGridSize(EQRContainerKind Kind, int32& OutW, int32& OutH) const
{
	OutW = 0; OutH = 0;
	if (Kind == EQRContainerKind::Body)
	{
		OutW = InventoryGridW;
		OutH = InventoryGridH;
		return OutW > 0 && OutH > 0;
	}
	const UQRItemInstance* Container = nullptr;
	if (Kind == EQRContainerKind::ChestRig) Container = EquippedChestRig;
	else if (Kind == EQRContainerKind::Backpack) Container = EquippedBackpack;
	if (!Container || !Container->Definition) return false;
	OutW = Container->Definition->ContainerGridW;
	OutH = Container->Definition->ContainerGridH;
	return OutW > 0 && OutH > 0;
}

void UQRInventoryComponent::GetItemFootprint(const UQRItemInstance* Item, int32& OutW, int32& OutH) const
{
	OutW = 1; OutH = 1;
	if (!Item || !Item->Definition) return;
	const int32 W = FMath::Max(Item->Definition->GridFootprintW, 1);
	const int32 H = FMath::Max(Item->Definition->GridFootprintH, 1);
	if (Item->bRotated) { OutW = H; OutH = W; }
	else                { OutW = W; OutH = H; }
}

bool UQRInventoryComponent::IsRectFree(EQRContainerKind Kind, int32 X, int32 Y, int32 W, int32 H,
                                        const UQRItemInstance* Ignore) const
{
	int32 GridW = 0, GridH = 0;
	if (!GetGridSize(Kind, GridW, GridH)) return false;
	if (X < 0 || Y < 0 || W <= 0 || H <= 0) return false;
	if (X + W > GridW || Y + H > GridH) return false;

	for (UQRItemInstance* Inst : Items)
	{
		if (!Inst || Inst == Ignore) continue;
		if (Inst->ContainerKind != Kind) continue;
		if (Inst->GridX < 0 || Inst->GridY < 0) continue;
		int32 IW = 0, IH = 0;
		GetItemFootprint(Inst, IW, IH);
		// Standard AABB overlap test in grid space.
		const bool bDisjoint = (X + W <= Inst->GridX) || (Inst->GridX + IW <= X)
		                     || (Y + H <= Inst->GridY) || (Inst->GridY + IH <= Y);
		if (!bDisjoint) return false;
	}
	return true;
}

UQRItemInstance* UQRInventoryComponent::GetItemAt(EQRContainerKind Kind, int32 X, int32 Y) const
{
	int32 GridW = 0, GridH = 0;
	if (!GetGridSize(Kind, GridW, GridH)) return nullptr;
	if (X < 0 || Y < 0 || X >= GridW || Y >= GridH) return nullptr;

	for (UQRItemInstance* Inst : Items)
	{
		if (!Inst || Inst->ContainerKind != Kind) continue;
		if (Inst->GridX < 0 || Inst->GridY < 0) continue;
		int32 IW = 0, IH = 0;
		GetItemFootprint(Inst, IW, IH);
		if (X >= Inst->GridX && X < Inst->GridX + IW &&
		    Y >= Inst->GridY && Y < Inst->GridY + IH)
		{
			return Inst;
		}
	}
	return nullptr;
}

EQRInventoryResult UQRInventoryComponent::TryPlaceItemAt(UQRItemInstance* Item, EQRContainerKind Kind,
                                                          int32 X, int32 Y, bool bRotated)
{
	if (!Item || !Item->Definition) return EQRInventoryResult::InvalidItem;
	if (!Items.Contains(Item))      return EQRInventoryResult::InvalidItem;
	if (Kind == EQRContainerKind::None) return EQRInventoryResult::WrongSlot;

	int32 GridW = 0, GridH = 0;
	if (!GetGridSize(Kind, GridW, GridH)) return EQRInventoryResult::WrongSlot;

	// Compute prospective footprint with the proposed rotation.
	const int32 BaseW = FMath::Max(Item->Definition->GridFootprintW, 1);
	const int32 BaseH = FMath::Max(Item->Definition->GridFootprintH, 1);
	const int32 W = bRotated ? BaseH : BaseW;
	const int32 H = bRotated ? BaseW : BaseH;

	if (!IsRectFree(Kind, X, Y, W, H, /*Ignore*/ Item)) return EQRInventoryResult::Full;

	Item->ContainerKind = Kind;
	Item->GridX         = X;
	Item->GridY         = Y;
	Item->bRotated      = bRotated;
	OnInventoryChanged.Broadcast();
	return EQRInventoryResult::Success;
}

EQRInventoryResult UQRInventoryComponent::TryAutoPlaceItem(UQRItemInstance* Item)
{
	if (!Item || !Item->Definition || !Items.Contains(Item)) return EQRInventoryResult::InvalidItem;
	if (!PlaceInFreeCells(Item)) return EQRInventoryResult::Full;
	OnInventoryChanged.Broadcast();
	return EQRInventoryResult::Success;
}

UQRItemInstance* UQRInventoryComponent::MergeTargetAt(const UQRItemInstance* Item, EQRContainerKind Kind,
	int32 X, int32 Y, bool bRotated) const
{
	int32 GridW = 0, GridH = 0;
	if (!Item || !Item->Definition || !GetGridSize(Kind, GridW, GridH)) return nullptr;
	const int32 BaseW = FMath::Max(Item->Definition->GridFootprintW, 1);
	const int32 BaseH = FMath::Max(Item->Definition->GridFootprintH, 1);
	const int32 W = bRotated ? BaseH : BaseW;
	const int32 H = bRotated ? BaseW : BaseH;

	// The one it covers most of, when it lies across two.
	UQRItemInstance* Best = nullptr;
	int32 BestCells = 0;
	for (UQRItemInstance* Inst : Items)
	{
		if (!Inst || Inst == Item || Inst->ContainerKind != Kind || !Inst->CanMergeWith(Item)
			|| Inst->Quantity >= Inst->Definition->MaxStackSize) continue;
		int32 IW = 0, IH = 0;
		GetItemFootprint(Inst, IW, IH);
		const int32 Across = FMath::Min(X + W, Inst->GridX + IW) - FMath::Max(X, Inst->GridX);
		const int32 Down   = FMath::Min(Y + H, Inst->GridY + IH) - FMath::Max(Y, Inst->GridY);
		if (Across <= 0 || Down <= 0 || Across * Down <= BestCells) continue;
		Best = Inst;
		BestCells = Across * Down;
	}
	return Best;
}

bool UQRInventoryComponent::TryRotateItem(UQRItemInstance* Item)
{
	if (!Item || !Item->Definition) return false;
	if (Item->ContainerKind == EQRContainerKind::None) return false;

	const int32 BaseW = FMath::Max(Item->Definition->GridFootprintW, 1);
	const int32 BaseH = FMath::Max(Item->Definition->GridFootprintH, 1);
	if (BaseW == BaseH) return true; // nothing to rotate

	const bool bNewRotated = !Item->bRotated;
	const int32 NewW = bNewRotated ? BaseH : BaseW;
	const int32 NewH = bNewRotated ? BaseW : BaseH;

	if (!IsRectFree(Item->ContainerKind, Item->GridX, Item->GridY, NewW, NewH, /*Ignore*/ Item))
		return false;

	Item->bRotated = bNewRotated;
	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::TryMoveItem(UQRItemInstance* Item, EQRContainerKind NewKind,
                                          int32 NewX, int32 NewY, bool bNewRotated)
{
	if (!Item || !Item->Definition || !Items.Contains(Item)) return false;

	// Put down on a stack of the same thing: pour it in. What does not fit
	// stays where it was.
	if (UQRItemInstance* Into = MergeTargetAt(Item, NewKind, NewX, NewY, bNewRotated))
	{
		if (!MergeStacks(Item, Into)) return false;
	}
	else
	{
		const int32 BaseW = FMath::Max(Item->Definition->GridFootprintW, 1);
		const int32 BaseH = FMath::Max(Item->Definition->GridFootprintH, 1);
		if (!IsRectFree(NewKind, NewX, NewY, bNewRotated ? BaseH : BaseW, bNewRotated ? BaseW : BaseH, Item)) return false;
		QRInventoryCells::Put(*Item, NewKind, NewX, NewY, bNewRotated);
	}
	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::Holds(const UQRItemInstance* Item) const
{
	if (!Item) return false;
	if (Items.ContainsByPredicate([Item](const UQRItemInstance* I) { return I == Item; })) return true;
	TArray<UQRItemInstance*> Equipped;
	GetEquippedInstances(Equipped);
	return Equipped.ContainsByPredicate([Item](const UQRItemInstance* I) { return I == Item; });
}

bool UQRInventoryComponent::Request(EQRInventoryRequest What, UQRItemInstance* Item,
	EQRContainerKind Kind, int32 X, int32 Y, bool bRotate)
{
	const AActor* Holder = GetOwner();
	if (!Holder) return false;
	if (Holder->HasAuthority())
	{
		LastRequestAt = Clock();
		return Perform(What, Item, Kind, X, Y, bRotate);
	}

	// Refuse what plainly cannot work, so the screen can say so at once.
	if (What != EQRInventoryRequest::Sort && !Holds(Item)) return false;
	if (What == EQRInventoryRequest::Move)
	{
		if (!Item->Definition) return false;
		const int32 W = FMath::Max(Item->Definition->GridFootprintW, 1);
		const int32 H = FMath::Max(Item->Definition->GridFootprintH, 1);
		if (!IsRectFree(Kind, X, Y, bRotate ? H : W, bRotate ? W : H, Item)
			&& !MergeTargetAt(Item, Kind, X, Y, bRotate)) return false;
	}
	if (What == EQRInventoryRequest::Repair && !CanRepair(Item)) return false;
	// Room is checked here as the server will check it, so a guest is told
	// "no room" by the same screen text as the host instead of hearing a
	// confirm and seeing nothing happen.
	if (What == EQRInventoryRequest::TakeOff && !CanTakeOff(Item)) return false;
	if (What == EQRInventoryRequest::EquipContainer)
	{
		const EQRContainerSlotType Slot = Item->Definition ? Item->Definition->ContainerSlot : EQRContainerSlotType::None;
		if ((Slot != EQRContainerSlotType::ChestRig && Slot != EQRContainerSlotType::Backpack)
			|| ChangeContainer(Slot, Item, /*bPlanOnly*/ true) != EQRInventoryResult::Success) return false;
	}
	if (What == EQRInventoryRequest::EquipArmour)
	{
		const EQRArmourSlot Slot = WearSlotOf(Item->Definition);
		UQRItemInstance* Was = GetEquippedArmour(Slot);
		QRInventoryCells::FFound Room;
		if (Slot == EQRArmourSlot::None) return false;
		if (Was && Was != Item && bNeedsFreeCells && !QRInventoryCells::Find(*this, Was->Definition, Item, Room)
			&& !QRInventoryCells::HandsFree(*this, Was->Definition, Item)) return false;
	}
	// The same thing again before the first press has an answer: wait for it.
	if (const int32 Number = Ask(Item))
		Server_Request(Number, What, Item, Kind, X, Y, bRotate, Item ? Item->Quantity : 0);
	return true;
}

void UQRInventoryComponent::Server_Request_Implementation(int32 Number, EQRInventoryRequest What, UQRItemInstance* Item,
	EQRContainerKind Kind, int32 X, int32 Y, bool bRotate, int32 Seen)
{
	if (!Accept(Number)) return;
	const bool bChanged = What == EQRInventoryRequest::Destroy && Item && Item->Quantity != Seen;
	if (!bChanged && Perform(What, Item, Kind, X, Y, bRotate)) return;
	// The screen thought it would work, so something moved in between.
	Refuse(NSLOCTEXT("QR", "PackMovedOn", "That changed in the meantime. Nothing was moved."));
}

double UQRInventoryComponent::Clock() const
{
	const UWorld* W = GetWorld();
	return W ? W->GetTimeSeconds() : 0.0;
}

int32 UQRInventoryComponent::Ask(const UObject* Subject)
{
	const int32 Number = Asker.Ask(static_cast<QRRequest::FKey>(reinterpret_cast<UPTRINT>(Subject)), Clock());
	if (Number && Subject) OnInventoryChanged.Broadcast();   // screens show it dimmed until the answer comes
	return Number;
}

bool UQRInventoryComponent::Accept(int32 Number)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	const double Now = Clock();
	const QRRequest::EVerdict Verdict = Book.Judge(Number, Now);
	Answered = Book.Answer();
	if (Verdict == QRRequest::EVerdict::TooFast && Now - LastFloodNote > 3.0)
	{
		LastFloodNote = Now;
		Refuse(NSLOCTEXT("QR", "PackTooFast", "Too much at once. Take a breath and try again."));
	}
	if (Verdict != QRRequest::EVerdict::Do) return false;
	LastRequestAt = Now;
	return true;
}

bool UQRInventoryComponent::IsWaitingFor(const UObject* Subject) const
{
	return Subject && Asker.Waits(static_cast<QRRequest::FKey>(reinterpret_cast<UPTRINT>(Subject)));
}

double UQRInventoryComponent::SecondsSinceRequest() const
{
	return Clock() - LastRequestAt;
}

bool (*UQRInventoryComponent::InDanger)(const AActor*) = nullptr;

float UQRInventoryComponent::ReachSeconds(const UQRItemInstance* Item) const
{
	if (!Item || Item->ContainerKind != EQRContainerKind::Backpack || !InDanger
		|| !Items.ContainsByPredicate([Item](const UQRItemInstance* I) { return I == Item; })) return 0.0f;
	int32 W = 0, H = 0;
	if (!GetGridSize(EQRContainerKind::Backpack, W, H) || !InDanger(GetOwner())) return 0.0f;
	return static_cast<float>(QRReach::Seconds(W * H));
}

void UQRInventoryComponent::ReachFor(UQRItemInstance* Item, TFunction<void()> Then, TFunction<void()> Lost)
{
	UWorld* W = GetWorld();
	if (!W || !GetOwner() || !GetOwner()->HasAuthority() || !Then) return;
	BreakReach(false);
	const float Length = ReachSeconds(Item);
	if (Length <= 0.0f) { Then(); return; }
	ReachItem = Item;
	ReachLength = Length;
	ReachBegan = Clock();
	ReachThen = MoveTemp(Then);
	ReachLost = MoveTemp(Lost);
	W->GetTimerManager().SetTimer(ReachTimer, this, &UQRInventoryComponent::EndReach, Length, false);
	OnInventoryChanged.Broadcast();
}

void UQRInventoryComponent::EndReach()
{
	const bool bStillThere = ReachItem && ReachItem->IsValid() && Holds(ReachItem);
	const TFunction<void()> Then = bStillThere ? MoveTemp(ReachThen) : MoveTemp(ReachLost);
	ReachItem = nullptr;
	ReachThen = nullptr;
	ReachLost = nullptr;
	if (Then) Then();
	OnInventoryChanged.Broadcast();
}

bool UQRInventoryComponent::BreakReach(bool bHit)
{
	if (!ReachItem) return false;
	if (UWorld* W = GetWorld()) W->GetTimerManager().ClearTimer(ReachTimer);
	const FText Name = ReachItem->Definition ? ReachItem->Definition->DisplayName : FText::GetEmpty();
	const TFunction<void()> Lost = MoveTemp(ReachLost);
	ReachItem = nullptr;
	ReachThen = nullptr;
	ReachLost = nullptr;
	if (Lost) Lost();
	if (bHit) Refuse(FText::Format(NSLOCTEXT("QR", "ReachHit", "Hit. Still in the pack: {0}."), Name));
	OnInventoryChanged.Broadcast();
	return true;
}

float UQRInventoryComponent::GetReachShare() const
{
	return ReachItem ? QRReach::Share(ReachBegan, ReachLength, Clock()) : -1.0f;
}

void UQRInventoryComponent::OnRep_Reach()
{
	ReachBegan = Clock();
	OnInventoryChanged.Broadcast();
}

void UQRInventoryComponent::OnRep_Answered()
{
	Asker.Answered(Answered);
	OnInventoryChanged.Broadcast();
}

bool UQRInventoryComponent::Perform(EQRInventoryRequest What, UQRItemInstance* Item,
	EQRContainerKind Kind, int32 X, int32 Y, bool bRotate)
{
	if (What == EQRInventoryRequest::Sort) return SortStorage();
	// The pointer came over the wire: it has to be something carried here.
	if (!Item || !Item->Definition || !Holds(Item)) return false;
	const bool bTakesOut = What == EQRInventoryRequest::EquipHand || What == EQRInventoryRequest::EquipOffhand
		|| What == EQRInventoryRequest::EquipArmour || What == EQRInventoryRequest::EquipContainer
		|| (What == EQRInventoryRequest::Move && Kind != EQRContainerKind::Backpack);
	if (!bTakesOut || ReachSeconds(Item) <= 0.0f) return Do(What, Item, Kind, X, Y, bRotate);
	ReachFor(Item, [this, What, Which = TWeakObjectPtr<UQRItemInstance>(Item), Kind, X, Y, bRotate]
	{
		if (Which.IsValid()) Do(What, Which.Get(), Kind, X, Y, bRotate);
	});
	return true;
}

bool UQRInventoryComponent::Do(EQRInventoryRequest What, UQRItemInstance* Item,
	EQRContainerKind Kind, int32 X, int32 Y, bool bRotate)
{
	const bool bLoose = Items.Contains(Item);
	switch (What)
	{
	case EQRInventoryRequest::EquipHand:      return TryEquipToHandSlot(Item);
	case EQRInventoryRequest::EquipOffhand:   return TryEquipToOffhand(Item);
	case EQRInventoryRequest::EquipArmour:    return TryEquipArmour(Item);
	case EQRInventoryRequest::EquipContainer: return TryEquipContainer(Item) == EQRInventoryResult::Success;
	case EQRInventoryRequest::TakeOff:        return !bLoose && TakeOff(Item);
	case EQRInventoryRequest::Move:           return bLoose && TryMoveItem(Item, Kind, X, Y, bRotate);
	case EQRInventoryRequest::Split:          return bLoose && SplitStack(Item, X);
	case EQRInventoryRequest::Repair:         return RepairItem(Item);
	case EQRInventoryRequest::Destroy:
		// Hand and offhand items are cleared by ConsumeInstance itself.
		if (!bLoose && Item != HandSlot && Item != OffhandSlot && !TakeOff(Item)) return false;
		return ConsumeInstance(Item, Item->Quantity);
	default:                                  return false;
	}
}

bool UQRInventoryComponent::CanTakeOff(UQRItemInstance* Item)
{
	if (!Item || !Item->Definition) return false;
	QRInventoryCells::FFound Room;
	const bool bCells = !bNeedsFreeCells || QRInventoryCells::Find(*this, Item->Definition, nullptr, Room);
	if (HandSlot == Item || OffhandSlot == Item) return bCells;
	if (EquippedHelm == Item || EquippedChestArmour == Item || EquippedLegsArmour == Item)
		return bCells || QRInventoryCells::HandsFree(*this, Item->Definition);
	if (EquippedChestRig == Item)
		return ChangeContainer(EQRContainerSlotType::ChestRig, nullptr, /*bPlanOnly*/ true) == EQRInventoryResult::Success;
	if (EquippedBackpack == Item)
		return ChangeContainer(EQRContainerSlotType::Backpack, nullptr, /*bPlanOnly*/ true) == EQRInventoryResult::Success;
	return false;
}

bool UQRInventoryComponent::TakeOff(UQRItemInstance* Item)
{
	UQRItemInstance* Removed = nullptr;
	if (HandSlot == Item || OffhandSlot == Item)
	{
		// The hotbar may stow something without room for a moment; a player
		// putting it away by hand is told that there is none.
		QRInventoryCells::FFound Room;
		if (bNeedsFreeCells && !QRInventoryCells::Find(*this, Item->Definition, nullptr, Room)) return false;
		if (HandSlot == Item) ClearHandSlot();
		else                  ClearOffhand();
		return true;
	}
	if (EquippedHelm == Item)        return TryUnequipArmour(EQRArmourSlot::Helm, Removed);
	if (EquippedChestArmour == Item) return TryUnequipArmour(EQRArmourSlot::Chest, Removed);
	if (EquippedLegsArmour == Item)  return TryUnequipArmour(EQRArmourSlot::Legs, Removed);
	if (EquippedChestRig == Item)
		return TryUnequipContainer(EQRContainerSlotType::ChestRig, Removed) == EQRInventoryResult::Success;
	if (EquippedBackpack == Item)
		return TryUnequipContainer(EQRContainerSlotType::Backpack, Removed) == EQRInventoryResult::Success;
	return false;
}

bool UQRInventoryComponent::CanRepair(const UQRItemInstance* Item) const
{
	const UQRItemDefinition* Def = Item ? Item->Definition.Get() : nullptr;
	return Def && !Def->RepairItemId.IsNone() && Def->RepairCount > 0 && Def->MaxDurability > 0.0f
		&& Item->Durability >= 0.0f && Item->Durability < Def->MaxDurability - 0.5f
		&& HasItem(Def->RepairItemId, Def->RepairCount);
}

bool UQRInventoryComponent::RepairItem(UQRItemInstance* Item)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Holds(Item) || !CanRepair(Item)) return false;
	const UQRItemDefinition* Def = Item->Definition;
	if (!TryRemoveItem(Def->RepairItemId, Def->RepairCount)) return false;
	Item->Durability = FMath::Min(Def->MaxDurability, Item->Durability + Def->MaxDurability * Def->RepairShare);
	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::SplitStack(UQRItemInstance* Source, int32 Take)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Source || !Source->Definition ||
		!Items.Contains(Source)) return false;
	const UQRItemDefinition* Def = Source->Definition;
	if (!QRGridPlan::SplitAllowed(Source->Quantity,Take,Def->MaxStackSize,Items.Num(),MaxSlots,
		Source->LiquidML,Source->LoadedRounds)) return false;
	QRInventoryCells::FFound C;
	if (!QRInventoryCells::Find(*this,Def,nullptr,C,Source->ContainerKind)) return false;
	auto* Part = NewObject<UQRItemInstance>(this);
	Part->Initialize(Def,Take);
	Part->CopyStateFrom(Source);
	QRInventoryCells::Put(*Part,C.Kind,C.At.X,C.At.Y,C.At.Rotated);
	Source->Quantity -= Take;
	Items.Add(Part);
	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::SortStorage()
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return false;
	bool bDone = false;

	// Part-used stacks of the same thing become full ones. A drained stack
	// leaves Items, so the later one always pours into the earlier.
	for (int32 I=0; I<Items.Num(); ++I)
	for (int32 J=Items.Num()-1; J>I; --J)
		if (MergeStacks(Items[J],Items[I])) bDone = true;

	// Then each grid on its own, biggest first. One that is too full to pack
	// that way keeps the layout it has.
	for (auto Kind : {EQRContainerKind::ChestRig,EQRContainerKind::Body,EQRContainerKind::Backpack})
	{
		std::vector<QRGridPlan::Piece> Pieces;
		for (int32 J=0; J<Items.Num(); ++J)
		{
			const auto* Item = Items[J].Get();
			if (Item && Item->Definition && Item->ContainerKind==Kind)
				Pieces.push_back(QRInventoryCells::PieceOf(J,*Item->Definition));
		}
		int32 W,H;
		std::vector<QRGridPlan::Spot> Plan;
		if (Pieces.empty() || !GetGridSize(Kind,W,H) || !QRGridPlan::Pack(Pieces,W,H,Plan)) continue;
		for (const auto& S : Plan) QRInventoryCells::Put(*Items[S.Index],Kind,S.X,S.Y,S.Rotated);
		bDone = true;
	}
	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return bDone || Items.Num()==0;
}

void UQRInventoryComponent::OnRep_Items()    { OnInventoryChanged.Broadcast(); }
void UQRInventoryComponent::OnRep_HandSlot() { OnInventoryChanged.Broadcast(); }
void UQRInventoryComponent::OnRep_EquippedContainers()
{
	// Server is authoritative on Max* values, but recompute on clients too so
	// local prediction sees the same totals during the rep window.
	RecomputeCapacityFromContainers();
}

// ── Worn-armour slots ──────────────────────────────────────────────

EQRArmourSlot UQRInventoryComponent::WearSlotOf(const UQRItemDefinition* Def)
{
	return Def ? Def->WearSlot : EQRArmourSlot::None;
}

float UQRInventoryComponent::ArmourProtection(const UQRItemDefinition* Def)
{
	return Def ? Def->Protection : 0.0f;
}

TObjectPtr<UQRItemInstance>& UQRInventoryComponent::_ArmourRef(EQRArmourSlot Slot)
{
	switch (Slot)
	{
	case EQRArmourSlot::Helm:  return EquippedHelm;
	case EQRArmourSlot::Chest: return EquippedChestArmour;
	case EQRArmourSlot::Legs:  return EquippedLegsArmour;
	default: return EquippedHelm; // unreachable for callers that pre-check
	}
}

UQRItemInstance* UQRInventoryComponent::GetEquippedArmour(EQRArmourSlot Slot) const
{
	switch (Slot)
	{
	case EQRArmourSlot::Helm:  return EquippedHelm;
	case EQRArmourSlot::Chest: return EquippedChestArmour;
	case EQRArmourSlot::Legs:  return EquippedLegsArmour;
	default: return nullptr;
	}
}

bool UQRInventoryComponent::TryEquipArmour(UQRItemInstance* Item)
{
	const EQRArmourSlot Slot = Item ? WearSlotOf(Item->Definition) : EQRArmourSlot::None;
	if (Slot == EQRArmourSlot::None) return false;
	UQRItemInstance* Was = GetEquippedArmour(Slot);
	if (Was == Item) return true;

	// The piece it replaces goes into free cells (the new one's count as
	// free), else into empty hands. Without either, nothing changes.
	QRInventoryCells::FFound Room;
	const bool bToHands = Was && bNeedsFreeCells && !QRInventoryCells::Find(*this, Was->Definition, Item, Room);
	if (bToHands && !QRInventoryCells::HandsFree(*this, Was->Definition, Item)) return false;

	Detach(Item);
	_ArmourRef(Slot) = Item;
	if (bToHands) CarryInHands(Was);
	else          ReturnInstanceToGrid(Was);
	SettleUnplaced();
	OnInventoryChanged.Broadcast();
	return true;
}

bool UQRInventoryComponent::TryUnequipArmour(EQRArmourSlot Slot, UQRItemInstance*& OutRemoved)
{
	OutRemoved = nullptr;
	UQRItemInstance* Was = GetEquippedArmour(Slot);
	if (!Was) return false;
	QRInventoryCells::FFound Room;
	const bool bToHands = bNeedsFreeCells && !QRInventoryCells::Find(*this, Was->Definition, nullptr, Room);
	if (bToHands && !QRInventoryCells::HandsFree(*this, Was->Definition)) return false;

	// Out of the slot before it goes anywhere else: a listener that found it
	// both worn and stowed counted it twice.
	_ArmourRef(Slot) = nullptr;
	if (bToHands) CarryInHands(Was);
	else          ReturnInstanceToGrid(Was);
	OutRemoved = Was;
	OnInventoryChanged.Broadcast();
	return true;
}

void UQRInventoryComponent::OnRep_EquippedArmour()
{
	OnInventoryChanged.Broadcast();
}
