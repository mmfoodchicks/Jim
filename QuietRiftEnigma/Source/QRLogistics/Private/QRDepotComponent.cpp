#include "QRDepotComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "Net/UnrealNetwork.h"

UQRDepotComponent::UQRDepotComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQRDepotComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRDepotComponent, StoredItems);
}

bool UQRDepotComponent::CanAccept(const UQRItemDefinition* ItemDef) const
{
	if (!ItemDef) return false;
	return ItemDef->DepotCategory == AcceptedCategory && GetTotalStoredCount() < MaxCapacity;
}

bool UQRDepotComponent::DepositItem(UQRItemInstance* Item)
{
	if (!Item || !CanAccept(Item->Definition)) return false;

	// Clamp everything to the free capacity FIRST (S4-P14). The old merge
	// loop filled stacks with no capacity check; when the remainder was
	// then refused it restored the caller's full quantity while the
	// merged units stayed here -- a dupe -- and an accepted remainder
	// could overflow MaxCapacity.
	int32 Free = MaxCapacity - GetTotalStoredCount();
	if (Free <= 0 || Item->Quantity <= 0) return false;

	bool bStoredAny = false;
	const int32 StackMax = FMath::Max(Item->Definition->MaxStackSize, 1);
	for (UQRItemInstance* Existing : StoredItems)
	{
		if (Free <= 0 || Item->Quantity <= 0) break;
		if (!Existing || Existing->Definition != Item->Definition || Existing->Quantity >= StackMax)
			continue;

		const int32 ToAdd = FMath::Min3(StackMax - Existing->Quantity, Item->Quantity, Free);
		Existing->Quantity += ToAdd;
		Item->Quantity     -= ToAdd;
		Free               -= ToAdd;
		bStoredAny = true;
	}

	if (Item->Quantity > 0 && Free > 0)
	{
		// Store a NEW instance (a copy, so durability / spoil state carry
		// over) for the accepted part; the caller's instance keeps only
		// the leftover. Never adopting the caller's object keeps one rule
		// for every outcome: afterwards Item->Quantity is what didn't fit.
		const int32 Accepted = FMath::Min(Item->Quantity, Free);
		UQRItemInstance* Part = DuplicateObject<UQRItemInstance>(Item, GetOwner());
		Part->Quantity = Accepted;
		StoredItems.Add(Part);
		Item->Quantity -= Accepted;
		Free           -= Accepted;
		bStoredAny = true;
	}

	if (bStoredAny) OnDepotChanged.Broadcast();
	// True = something was stored; Item->Quantity is the leftover (0 when
	// all of it fit) for the caller to place elsewhere.
	return bStoredAny;
}

UQRItemInstance* UQRDepotComponent::WithdrawItem(FName ItemId, int32 Quantity)
{
	if (Quantity <= 0 || CountItem(ItemId) < Quantity) return nullptr;

	// Outer to GetOwner so the item survives if this component is later destroyed
	UQRItemInstance* Result = NewObject<UQRItemInstance>(GetOwner());

	int32 Remaining = Quantity;
	for (int32 i = StoredItems.Num() - 1; i >= 0 && Remaining > 0; --i)
	{
		UQRItemInstance* Inst = StoredItems[i];
		// Guard Definition — may be null on a replicated instance that hasn't fully resolved
		if (!Inst || !Inst->Definition || Inst->Definition->ItemId != ItemId) continue;

		if (!Result->IsValid())
		{
			Result->Initialize(Inst->Definition, 0);
			Result->CopyStateFrom(Inst);   // a stored canteen keeps its water
		}

		int32 ToTake = FMath::Min(Inst->Quantity, Remaining);
		Inst->Quantity -= ToTake;
		Result->Quantity += ToTake;
		Remaining -= ToTake;

		if (Inst->Quantity <= 0)
			StoredItems.RemoveAt(i);
	}

	OnDepotChanged.Broadcast();
	return Result;
}

int32 UQRDepotComponent::CountItem(FName ItemId) const
{
	int32 Total = 0;
	for (const UQRItemInstance* Inst : StoredItems)
	{
		if (Inst && Inst->Definition && Inst->Definition->ItemId == ItemId)
			Total += Inst->Quantity;
	}
	return Total;
}

int32 UQRDepotComponent::GetTotalStoredCount() const
{
	int32 Total = 0;
	for (const UQRItemInstance* Inst : StoredItems)
	{
		if (Inst) Total += Inst->Quantity;
	}
	return Total;
}

bool UQRDepotComponent::IsFull() const
{
	return GetTotalStoredCount() >= MaxCapacity;
}

bool UQRDepotComponent::IsWithinPullRadius(const AActor* StationActor) const
{
	if (!StationActor || !GetOwner()) return false;
	float DistSq = FVector::DistSquared(GetOwner()->GetActorLocation(), StationActor->GetActorLocation());
	return DistSq <= FMath::Square(PullRadiusCm);
}
