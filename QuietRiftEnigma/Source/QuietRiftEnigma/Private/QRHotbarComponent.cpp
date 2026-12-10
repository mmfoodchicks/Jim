#include "QRHotbarComponent.h"
#include "QRWorldItem.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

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

	const AActor* Owner = GetOwner();
	UQRInventoryComponent* Inv = GetOwnerInventory();
	if (Owner && Owner->HasAuthority() && Inv)
	{
		TArray<UQRItemInstance*> Equipped;
		Inv->GetEquippedInstances(Equipped);

		bool bHandPruned = false;
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			UQRItemInstance* S = Slots[i];
			if (!S) continue;
			const bool bLive = S->IsValid()
				&& (Inv->Items.Contains(S) || Equipped.Contains(S));
			if (bLive) continue;

			Slots[i] = nullptr;
			OnSlotChanged.Broadcast(i, nullptr);
			if (Inv->HandSlot == S) bHandPruned = true;
		}
		if (bHandPruned)
		{
			Inv->ClearHandSlot();
		}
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

void UQRHotbarComponent::AssignSlot(int32 SlotIndex, UQRItemInstance* Item)
{
	if (!Slots.IsValidIndex(SlotIndex)) return;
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

void UQRHotbarComponent::RestoreActiveSlot(int32 SlotIndex, bool bSyncHand)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	ActiveSlotIndex = Slots.IsValidIndex(SlotIndex) ? SlotIndex : -1;
	if (bSyncHand) ApplyActiveSlotToHand();
	OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
}

void UQRHotbarComponent::SelectSlot(int32 SlotIndex)
{
	if (!GetOwner()) return;
	if (!GetOwner()->HasAuthority())
	{
		Server_SelectSlot(SlotIndex);
		return;
	}

	// Re-selecting the active slot toggles back to "hands empty".
	const int32 NewIndex = (SlotIndex == ActiveSlotIndex) ? -1 : SlotIndex;
	if (NewIndex != -1 && !Slots.IsValidIndex(NewIndex)) return;

	ActiveSlotIndex = NewIndex;
	ApplyActiveSlotToHand();
	OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
}

void UQRHotbarComponent::Server_SelectSlot_Implementation(int32 SlotIndex)
{
	SelectSlot(SlotIndex);
}

void UQRHotbarComponent::SelectNext()
{
	int32 Next = ActiveSlotIndex + 1;
	if (Next >= NumSlots) Next = 0;
	SelectSlot(Next);
}

void UQRHotbarComponent::SelectPrev()
{
	int32 Prev = ActiveSlotIndex - 1;
	if (Prev < 0) Prev = NumSlots - 1;
	SelectSlot(Prev);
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

AQRWorldItem* UQRHotbarComponent::DropActiveItem(int32 QuantityToDrop)
{
	return DropInstance(GetActiveItem(), QuantityToDrop);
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
	if (!Inv->ConsumeInstance(Held, Qty))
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
