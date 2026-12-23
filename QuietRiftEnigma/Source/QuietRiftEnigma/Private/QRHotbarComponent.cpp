#include "QRHotbarComponent.h"
#include "QRCharacter.h"
#include "QRGameState.h"
#include "QRWorldItem.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include "QRHotbarLogic.h"

UQRHotbarComponent::UQRHotbarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	Slots.SetNum(NumSlots);
}

void UQRHotbarComponent::BeginPlay()
{
	Super::BeginPlay();
	if (Slots.Num() != NumSlots) Slots.SetNum(NumSlots);

	if (UQRInventoryComponent* Inv = GetOwnerInventory())
	{
		Inv->OnInventoryChanged.AddDynamic(this, &UQRHotbarComponent::HandleOwnerInventoryChanged);
	}
}

void UQRHotbarComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* W = GetWorld()) W->GetTimerManager().ClearTimer(SwapTimer);
	if (UQRInventoryComponent* Inv = GetOwnerInventory())
	{
		Inv->OnInventoryChanged.RemoveDynamic(this, &UQRHotbarComponent::HandleOwnerInventoryChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void UQRHotbarComponent::HandleOwnerInventoryChanged()
{
	if (bPruning) return;
	TGuardValue<bool> Guard(bPruning, true);

	const AActor* OwnerActor = GetOwner();
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (OwnerActor && OwnerActor->HasAuthority() && Inv)
	{
		TArray<UQRItemInstance*> Equipped;
		Inv->GetEquippedInstances(Equipped);

		bool bHandPruned = false;
		UQRItemInstance* ReEquip = nullptr;
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			UQRItemInstance* S = Slots[i];
			if (!S) continue;
			const bool bLive = S->IsValid()
				&& (Inv->Items.Contains(S) || Equipped.Contains(S));
			if (bLive) continue;

			// Eaten, used up, crafted away or moved out: the slot carries
			// on with another stack of the same thing if there is one. A
			// dropped item just leaves the bar (bSuppressRefill).
			UQRItemInstance* Refill = (!bSuppressRefill && S->Definition)
				? FindRefill(S->Definition->ItemId) : nullptr;
			Slots[i] = Refill;
			OnSlotChanged.Broadcast(i, Refill);
			if (Inv->HandSlot == S) bHandPruned = true;
			else if (i == ActiveSlotIndex && Refill && !Inv->HandSlot
				&& SwapPhase == QRHotbarLogic::PhaseNone)
			{
				// The last one in hand was eaten: take up the next stack.
				ReEquip = Refill;
			}
		}
		if (bHandPruned)
		{
			Inv->ClearHandSlot();
		}
		if (ReEquip)
		{
			Inv->TryEquipToHandSlot(ReEquip);
		}
		SyncActiveToHand();
	}

	// Stack counts may have moved outside the hotbar (eating from the grid,
	// a gather topping up the same stack). -1 = re-read every slot.
	OnSlotChanged.Broadcast(-1, nullptr);
}

void UQRHotbarComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRHotbarComponent, Slots);
	DOREPLIFETIME(UQRHotbarComponent, ActiveSlotIndex);
	DOREPLIFETIME(UQRHotbarComponent, SwapPhase);
	DOREPLIFETIME(UQRHotbarComponent, SwapTargetSlot);
}

UQRInventoryComponent* UQRHotbarComponent::GetOwnerInventory() const
{
	const AActor* O = GetOwner();
	return O ? O->FindComponentByClass<UQRInventoryComponent>() : nullptr;
}

UQRItemInstance* UQRHotbarComponent::GetSlot(int32 SlotIndex) const
{
	if (!Slots.IsValidIndex(SlotIndex)) return nullptr;
	return Slots[SlotIndex];
}

UQRItemInstance* UQRHotbarComponent::GetActiveItem() const
{
	return GetSlot(ActiveSlotIndex);
}

int32 UQRHotbarComponent::FindSlotOf(const UQRItemInstance* Item) const
{
	if (!Item) return -1;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i].Get() == Item) return i;
	}
	return -1;
}

int32 UQRHotbarComponent::FirstEmptySlot() const
{
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (!Slots[i]) return i;
	}
	return -1;
}

int32 UQRHotbarComponent::HandSlotIndex() const
{
	const UQRInventoryComponent* Inv = GetOwnerInventory();
	return Inv ? FindSlotOf(Inv->HandSlot.Get()) : -1;
}

bool UQRHotbarComponent::IsQuickUsable(const UQRItemInstance* Item)
{
	const UQRItemDefinition* Def = (Item && Item->IsValid()) ? Item->Definition.Get() : nullptr;
	if (!Def) return false;
	// Rigs and packs are worn, not held.
	if (Def->ContainerSlot != EQRContainerSlotType::None) return false;
	switch (Def->Category)
	{
	case EQRItemCategory::Weapon:
	case EQRItemCategory::Tool:
	case EQRItemCategory::Food:
	case EQRItemCategory::Medicine:
	case EQRItemCategory::Seed:
	case EQRItemCategory::Wildlife:    // creative: drop to spawn
		return true;
	default:
		break;
	}
	// Build pieces: holding one and pressing G opens build mode with it.
	// Anything else with a use of its own: pellets, a cleaning kit, a pouch
	// that carries water.
	return Def->ItemId.ToString().StartsWith(TEXT("BLD_")) || Def->LiquidCapacityML > 0
		|| !AQRCharacter::UseVerb(Item).IsEmpty();
}

bool UQRHotbarComponent::CarriesLoose(UQRItemInstance* Item) const
{
	const UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv || !Item) return false;
	return Inv->Items.Contains(Item) || Inv->HandSlot.Get() == Item || Inv->OffhandSlot.Get() == Item;
}

UQRItemInstance* UQRHotbarComponent::FindRefill(FName ItemId) const
{
	const UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv || ItemId.IsNone()) return nullptr;
	auto Fits = [this, ItemId](UQRItemInstance* I)
	{
		return I && I->IsValid() && I->Definition && I->Definition->ItemId == ItemId
			&& !I->IsBroken() && FindSlotOf(I) < 0;
	};
	if (Fits(Inv->HandSlot.Get())) return Inv->HandSlot.Get();
	for (UQRItemInstance* I : Inv->Items)
	{
		if (Fits(I)) return I;
	}
	return Fits(Inv->OffhandSlot.Get()) ? Inv->OffhandSlot.Get() : nullptr;
}

void UQRHotbarComponent::SyncActiveToHand()
{
	if (SwapPhase != QRHotbarLogic::PhaseNone) return;   // the swap sets it at its midpoint
	const int32 Idx = HandSlotIndex();
	if (Idx != ActiveSlotIndex)
	{
		ActiveSlotIndex = Idx;
		OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
	}
}

void UQRHotbarComponent::RequestBind(int32 SlotIndex, UQRItemInstance* Item)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor) return;
	if (!OwnerActor->HasAuthority())
	{
		Server_RequestBind(SlotIndex, Item);
		return;
	}
	BindItem(SlotIndex, Item);
}

void UQRHotbarComponent::Server_RequestBind_Implementation(int32 SlotIndex, UQRItemInstance* Item)
{
	if (AQRCharacter::MayAct(GetOwner())) BindItem(SlotIndex, Item);
}

bool UQRHotbarComponent::BindItem(int32 SlotIndex, UQRItemInstance* Item)
{
	if (!Slots.IsValidIndex(SlotIndex)) return false;
	if (!Item)
	{
		if (!Slots[SlotIndex]) return true;
		// The hand keeps the item; the bar just stops pointing at it.
		Slots[SlotIndex] = nullptr;
		OnSlotChanged.Broadcast(SlotIndex, nullptr);
		SyncActiveToHand();
		return true;
	}
	if (!CarriesLoose(Item) || !IsQuickUsable(Item)) return false;
	if (Slots[SlotIndex] == Item) return true;

	// One slot per item: binding it again moves it.
	const int32 Old = FindSlotOf(Item);
	if (Old >= 0)
	{
		Slots[Old] = nullptr;
		OnSlotChanged.Broadcast(Old, nullptr);
	}
	// Whatever the slot held stays where it is in the pack or hand.
	Slots[SlotIndex] = Item;
	OnSlotChanged.Broadcast(SlotIndex, Item);
	SyncActiveToHand();
	return true;
}

void UQRHotbarComponent::AssignSlot(int32 SlotIndex, UQRItemInstance* Item)
{
	if (!Slots.IsValidIndex(SlotIndex)) return;
	const int32 Old = FindSlotOf(Item);
	if (Item && Old >= 0 && Old != SlotIndex)
	{
		Slots[Old] = nullptr;
		OnSlotChanged.Broadcast(Old, nullptr);
	}
	Slots[SlotIndex] = Item;
	OnSlotChanged.Broadcast(SlotIndex, Item);
	if (SlotIndex == ActiveSlotIndex) ApplyActiveSlotToHand();
}

bool UQRHotbarComponent::AssignDefinitionToSlot(int32 SlotIndex, const UQRItemDefinition* Definition,
	int32 Quantity)
{
	if (!Slots.IsValidIndex(SlotIndex) || !Definition) return false;

	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv) return false;

	// Use the force-add path so creative-mode assignment works even for
	// heavy items (Wildlife = 50 kg per unit, busts the player's default
	// carry weight and would silently fail with TooHeavy via the regular
	// TryAddByDefinition path).
	UQRItemInstance* Added = Inv->ForceAddByDefinition(Definition, Quantity);
	if (!Added) return false;

	AssignSlot(SlotIndex, Added);
	return true;
}

bool UQRHotbarComponent::RequestCreative(int32 SlotIndex, const UQRItemDefinition* Definition)
{
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv || !Definition || !Slots.IsValidIndex(SlotIndex) || !AQRGameState::IsCreativeMode(this)) return false;
	if (GetOwner()->HasAuthority()) return AssignDefinitionToSlot(SlotIndex, Definition, 1);
	const int32 Number = Inv->Ask(nullptr);
	if (Number) Server_RequestCreative(Number, SlotIndex, Definition);
	return Number != 0;
}

void UQRHotbarComponent::Server_RequestCreative_Implementation(int32 Number, int32 SlotIndex, const UQRItemDefinition* Definition)
{
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (Inv && Inv->Accept(Number)) RequestCreative(SlotIndex, Definition);
}

void UQRHotbarComponent::RestoreActiveSlot(int32 SlotIndex, bool bSyncHand)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	if (UQRInventoryComponent* Bag = GetOwnerInventory()) Bag->BreakReach(false);
	if (UWorld* W = GetWorld()) W->GetTimerManager().ClearTimer(SwapTimer);
	SwapPhase = QRHotbarLogic::PhaseNone;
	SetLocalVisPhase(QRHotbarLogic::PhaseNone);
	LocalVisAlpha0 = 0.f;
	ActiveSlotIndex = Slots.IsValidIndex(SlotIndex) ? SlotIndex : -1;
	if (bSyncHand) ApplyActiveSlotToHand();
	else SyncActiveToHand();
	OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
}

void UQRHotbarComponent::SelectSlot(int32 SlotIndex)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor) return;
	if (SlotIndex != -1 && !Slots.IsValidIndex(SlotIndex)) return;
	if (!OwnerActor->HasAuthority())
	{
		Server_SelectSlot(SlotIndex);
		return;
	}

	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv) return;

	const int32 InHand = HandSlotIndex();
	const bool bHasItem = Slots.IsValidIndex(SlotIndex) && Slots[SlotIndex] != nullptr;
	const int32 Target = QRHotbarLogic::ResolveSelect(SlotIndex, bHasItem, InHand,
		Inv->HandSlot == nullptr, SwapPhase, SwapTargetSlot);
	if (Target == QRHotbarLogic::NoChange) return;
	BeginOrRetargetSwap(Target);
}

void UQRHotbarComponent::Server_SelectSlot_Implementation(int32 SlotIndex)
{
	if (AQRCharacter::MayAct(GetOwner())) SelectSlot(SlotIndex);
}

void UQRHotbarComponent::SelectNext()
{
	StepSelection(+1);
}

void UQRHotbarComponent::SelectPrev()
{
	StepSelection(-1);
}

void UQRHotbarComponent::Server_StepSelection_Implementation(int32 Direction)
{
	if (AQRCharacter::MayAct(GetOwner())) StepSelection(Direction);
}

void UQRHotbarComponent::StepSelection(int32 Direction)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || Direction == 0) return;
	if (!OwnerActor->HasAuthority())
	{
		Server_StepSelection(Direction > 0 ? 1 : -1);
		return;
	}
	bool Filled[NumSlots] = {};
	for (int32 i = 0; i < NumSlots && i < Slots.Num(); ++i) Filled[i] = Slots[i] != nullptr;
	const int32 Next = QRHotbarLogic::StepFrom(GetDisplaySlot(), Direction, Filled, NumSlots);
	if (Next >= 0) SelectSlot(Next);
}

void UQRHotbarComponent::BeginOrRetargetSwap(int32 Target)
{
	UWorld* W = GetWorld();
	if (!W) return;
	// Still feeling for the last choice in the pack: that ends, and the swap
	// turns round from there.
	if (UQRInventoryComponent* Bag = GetOwnerInventory()) Bag->BreakReach(false);
	SwapTargetSlot = Target;
	if (SwapPhase == QRHotbarLogic::PhaseLower)
	{
		const UQRInventoryComponent* Inv = GetOwnerInventory();
		if (Inv && QRHotbarLogic::KeepsHand(Target, HandSlotIndex(), Inv->HandSlot == nullptr))
		{
			// Cancelled on the way down: bring the same item back up from
			// where it is, nothing changes hands.
			SwapPhase = QRHotbarLogic::PhaseRaise;
			const float Up = QRHotbarLogic::RaiseTimeFrom(GetLowerAlpha(), SwapRaiseSeconds);
			SetLocalVisPhase(QRHotbarLogic::PhaseRaise);
			W->GetTimerManager().SetTimer(SwapTimer, this, &UQRHotbarComponent::OnSwapFinished, Up, false);
		}
		// Otherwise still going down; the midpoint reads the new target.
		OnActiveSlotChanged.Broadcast(GetDisplaySlot());
		return;
	}
	// From rest the full lower; mid-raise, turn around from where it is.
	const float Remaining = QRHotbarLogic::LowerTimeFrom(GetLowerAlpha(), SwapLowerSeconds);
	SwapPhase = QRHotbarLogic::PhaseLower;
	SetLocalVisPhase(QRHotbarLogic::PhaseLower);
	W->GetTimerManager().SetTimer(SwapTimer, this, &UQRHotbarComponent::OnSwapMidpoint, Remaining, false);
	OnActiveSlotChanged.Broadcast(GetDisplaySlot());
}

void UQRHotbarComponent::OnSwapMidpoint()
{
	UQRInventoryComponent* Inv = GetOwnerInventory();
	UWorld* W = GetWorld();
	if (!Inv || !W)
	{
		OnSwapFinished();
		return;
	}

	// The item is out of view: change the hand now. A target that went
	// missing mid-swap (dropped, used up) keeps what is in hand.
	UQRItemInstance* Previous = Inv->HandSlot.Get();
	if (SwapTargetSlot < 0)
	{
		if (Previous) Inv->ClearHandSlot();
	}
	else
	{
		UQRItemInstance* Want = Slots.IsValidIndex(SwapTargetSlot) ? Slots[SwapTargetSlot].Get() : nullptr;
		if (Want && Want != Previous && Want->IsValid() && CarriesLoose(Want))
		{
			// It lies in the pack and somebody is near: the hands stay down
			// until it is out. A blow brings the old item back up.
			if (!bReached && Inv->ReachSeconds(Want) > 0.f)
			{
				Inv->ReachFor(Want,
					[this] { TGuardValue<bool> Got(bReached, true); OnSwapMidpoint(); },
					[this] { SwapTargetSlot = NumSlots; OnSwapMidpoint(); });   // no such slot: keeps what is in hand
				return;
			}
			Inv->TryEquipToHandSlot(Want);
		}
	}
	// No room in the grids: the stowed item is still carried, in the
	// inventory's "Needs space" tray. Tell the owner.
	if (Previous && Previous != Inv->HandSlot.Get() && Inv->Items.Contains(Previous)
		&& (Previous->ContainerKind == EQRContainerKind::None || Previous->GridX < 0))
	{
		Client_StowedWithoutRoom(Previous);
	}

	ActiveSlotIndex = HandSlotIndex();
	SwapTargetSlot = ActiveSlotIndex;
	SwapPhase = QRHotbarLogic::PhaseRaise;
	SetLocalVisPhase(QRHotbarLogic::PhaseRaise);
	W->GetTimerManager().SetTimer(SwapTimer, this, &UQRHotbarComponent::OnSwapFinished,
		QRHotbarLogic::RaiseTimeFrom(1.f, SwapRaiseSeconds), false);
	OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
}

void UQRHotbarComponent::OnSwapFinished()
{
	SwapPhase = QRHotbarLogic::PhaseNone;
	SyncActiveToHand();
	OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
}

void UQRHotbarComponent::Client_StowedWithoutRoom_Implementation(UQRItemInstance* Item)
{
	OnStowedWithoutRoom.Broadcast(Item);
}

double UQRHotbarComponent::NowSeconds() const
{
	const UWorld* W = GetWorld();
	return W ? W->GetTimeSeconds() : 0.0;
}

float UQRHotbarComponent::GetLowerAlpha() const
{
	return QRHotbarLogic::LowerAlpha(LocalVisPhase, LocalVisAlpha0,
		float(NowSeconds() - LocalVisStart), SwapLowerSeconds, SwapRaiseSeconds);
}

float UQRHotbarComponent::GetSwapProgress() const
{
	return QRHotbarLogic::SwapProgress(LocalVisPhase, GetLowerAlpha());
}

void UQRHotbarComponent::SetLocalVisPhase(uint8 Phase)
{
	LocalVisAlpha0 = GetLowerAlpha();
	LocalVisStart  = NowSeconds();
	LocalVisPhase  = Phase;
}

void UQRHotbarComponent::OnRep_Swap()
{
	// Remote machines run the same lower / raise on their own clock. A
	// swap the server ended while still lowering turns back up.
	if (SwapPhase == QRHotbarLogic::PhaseLower && LocalVisPhase != QRHotbarLogic::PhaseLower)
		SetLocalVisPhase(QRHotbarLogic::PhaseLower);
	else if (SwapPhase == QRHotbarLogic::PhaseRaise && LocalVisPhase != QRHotbarLogic::PhaseRaise)
		SetLocalVisPhase(QRHotbarLogic::PhaseRaise);
	else if (SwapPhase == QRHotbarLogic::PhaseNone && LocalVisPhase == QRHotbarLogic::PhaseLower)
		SetLocalVisPhase(QRHotbarLogic::PhaseRaise);
	OnActiveSlotChanged.Broadcast(GetDisplaySlot());
}

void UQRHotbarComponent::ApplyActiveSlotToHand()
{
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv) return;

	if (ActiveSlotIndex >= 0 && Slots.IsValidIndex(ActiveSlotIndex) && Slots[ActiveSlotIndex])
	{
		Inv->TryEquipToHandSlot(Slots[ActiveSlotIndex]);
	}
	else
	{
		Inv->ClearHandSlot();
	}
}

AQRWorldItem* UQRHotbarComponent::DropInstance(UQRItemInstance* Held, int32 QuantityToDrop)
{
	if (!Held || !Held->IsValid()) return nullptr;

	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Inv) return nullptr;

	// Only drop what the owner actually holds loose or in hand — a worn
	// item would be spawned on the ground and also stay worn.
	if (!Inv->Items.Contains(Held) && Inv->HandSlot != Held && Inv->OffhandSlot != Held)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner) return nullptr;

	const int32 Qty = (QuantityToDrop <= 0) ? Held->Quantity : FMath::Min(QuantityToDrop, Held->Quantity);
	if (Qty <= 0) return nullptr;

	// Spawn just in front of the owner so the dropped item doesn't clip into
	// their capsule. Half a meter forward + a bit up.
	FVector SpawnLoc = Owner->GetActorLocation()
		+ Owner->GetActorForwardVector() * 80.0f
		+ FVector(0, 0, 20.0f);
	// Settle the drop onto the ground — the fixed offset left items
	// hovering at knee height on any slope.
	if (UWorld* TraceWorld = Owner->GetWorld())
	{
		FHitResult Ground;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(QRItemDropGround), false, Owner);
		if (TraceWorld->LineTraceSingleByChannel(Ground,
			SpawnLoc + FVector(0, 0, 200.0f), SpawnLoc - FVector(0, 0, 2000.0f),
			ECC_Visibility, QP))
		{
			SpawnLoc.Z = Ground.ImpactPoint.Z + 10.0f;
		}
	}
	const FRotator SpawnRot = FRotator::ZeroRotator;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.Owner = Owner;

	AQRWorldItem* World_Item = World->SpawnActor<AQRWorldItem>(
		AQRWorldItem::StaticClass(), SpawnLoc, SpawnRot, Params);
	if (!World_Item) return nullptr;

	World_Item->InitializeFrom(Held->Definition, Qty);
	World_Item->CaptureInstanceState(Held);   // keep wear / spoil on the ground

	// Remove from THIS instance. TryRemoveItem(id) drained a loose pack
	// stack of the same id first, so the held stack stayed in hand.
	bool bConsumed = false;
	{
		TGuardValue<bool> NoRefill(bSuppressRefill, true);
		bConsumed = Inv->ConsumeInstance(Held, Qty);
	}
	if (!bConsumed)
	{
		// Nothing left the inventory — don't leave a duplicate on the ground.
		World_Item->Destroy();
		return nullptr;
	}

	if (!Held->IsValid())
	{
		// Stack emptied — drop the slot binding and refresh the held mesh.
		ForgetInstance(Held);
	}

	return World_Item;
}

bool UQRHotbarComponent::RequestDrop(UQRItemInstance* Item)
{
	const AActor* Holder = GetOwner();
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (!Holder || !Inv || !Inv->Holds(Item)) return false;
	if (!Holder->HasAuthority())
	{
		if (const int32 Number = Inv->Ask(Item)) Server_RequestDrop(Number, Item);
		return true;
	}
	const bool bWorn = !Inv->Items.Contains(Item) && Inv->HandSlot != Item && Inv->OffhandSlot != Item;
	if (bWorn && !Inv->Request(EQRInventoryRequest::TakeOff, Item))
	{
		// Said from here so a guest, whose screen only asked, hears it too.
		if (AQRCharacter* Carrier = Cast<AQRCharacter>(GetOwner()))
		{
			Carrier->NotifyHUD(NSLOCTEXT("QR", "DropWornNoRoom",
				"Cannot drop that while you wear it: no room for it or for what it holds. Empty it or free your hands first."),
				EQRNote::Refused);
		}
		return false;
	}
	if (Inv->ReachSeconds(Item) > 0.f)
	{
		Inv->ReachFor(Item, [this, Which = TWeakObjectPtr<UQRItemInstance>(Item)] { DropInstance(Which.Get(), -1); });
		return true;
	}
	return DropInstance(Item, -1) != nullptr;
}

void UQRHotbarComponent::Server_RequestDrop_Implementation(int32 Number, UQRItemInstance* Item)
{
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (Inv && Inv->Accept(Number)) RequestDrop(Item);
}

void UQRHotbarComponent::ForgetInstance(UQRItemInstance* Item)
{
	if (!Item) return;
	bool bActiveCleared = false;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i] == Item)
		{
			Slots[i] = nullptr;
			OnSlotChanged.Broadcast(i, nullptr);
			if (i == ActiveSlotIndex) bActiveCleared = true;
		}
	}
	if (bActiveCleared) ApplyActiveSlotToHand();
}

void UQRHotbarComponent::OnRep_Slots()
{
	// Broadcast a generic refresh — UI bound to OnSlotChanged for any change
	// can re-pull all 9. We use -1 to mean "any/all".
	OnSlotChanged.Broadcast(-1, nullptr);
}

void UQRHotbarComponent::OnRep_ActiveSlot()
{
	OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
}
