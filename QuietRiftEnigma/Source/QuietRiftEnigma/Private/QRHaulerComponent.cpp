#include "QRHaulerComponent.h"
#include "QRNPCMovement.h"
#include "QRNPCColonist.h"
#include "QRDepotActor.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRCraftingComponent.h"
#include "QRCivilianReactionComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "EngineUtils.h"


UQRHaulerComponent::UQRHaulerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;  // 10 Hz is plenty for routing
}


void UQRHaulerComponent::BeginPlay()
{
	Super::BeginPlay();
	SetState(EQRHaulerState::Idle);
}


void UQRHaulerComponent::SetState(EQRHaulerState NewState)
{
	State = NewState;
	StateTimer = 0.0f;
	BlockedSeconds = 0.0f;
}


void UQRHaulerComponent::ReturnCargo()
{
	AActor* Owner = GetOwner();
	UQRInventoryComponent* MyInv = Owner ? Owner->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!MyInv || ActiveItemId.IsNone() || CarriedQuantity <= 0)
	{
		CarriedQuantity = 0;
		return;
	}
	const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(ActiveItemId);
	const int32 InPack = FMath::Min(CarriedQuantity, MyInv->CountItem(ActiveItemId));
	if (!Def || InPack <= 0)
	{
		CarriedQuantity = 0;
		return;
	}

	AQRDepotActor* Depot = ActiveDepot.Get();
	if (!Depot || !Depot->Storage)
	{
		// The source depot is gone: the nearest live one takes it.
		Depot = nullptr;
		float BestD2 = TNumericLimits<float>::Max();
		for (TActorIterator<AQRDepotActor> It(GetWorld()); It; ++It)
		{
			if (!It->Storage) continue;
			const float D2 = FVector::DistSquared(Owner->GetActorLocation(), It->GetActorLocation());
			if (D2 < BestD2) { BestD2 = D2; Depot = *It; }
		}
	}
	if (!Depot) return;   // nowhere to put it: it stays in the pack

	if (MyInv->TryRemoveItem(ActiveItemId, InPack))
	{
		int32 Remainder = 0;
		Depot->Storage->TryAddByDefinition(Def, InPack, Remainder);
		if (Remainder > 0)
		{
			// The depot is full: what didn't fit goes back in the pack.
			int32 Lost = 0;
			MyInv->TryAddByDefinition(Def, Remainder, Lost);
			if (Lost > 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("[QRHauler] %d x %s fit nowhere on return"),
					Lost, *ActiveItemId.ToString());
			}
		}
		CarriedQuantity = Remainder;
	}
}


void UQRHaulerComponent::AbortRun()
{
	ReturnCargo();
	ActiveDepot    = nullptr;
	ActiveStation  = nullptr;
	ActiveItemId   = NAME_None;
	ActiveQuantity = 0;
	CarriedQuantity = 0;
	SetState(EQRHaulerState::Idle);
}


void UQRHaulerComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (const auto* Worker=Cast<AQRNPCColonist>(GetOwner()))
	{
		if (!Worker->HasAuthority()) return;
		if (!Worker->CanWorkJob() || Worker->ColonistRole!=EQRNPCRole::Hauler)
		{
			if (State!=EQRHaulerState::Idle) AbortRun();
			return;
		}
	}
	// A raid reaction (flee / hide / fight) owns the body: drop the run.
	if (State != EQRHaulerState::Idle && GetOwner())
	{
		if (const UQRCivilianReactionComponent* R = GetOwner()->FindComponentByClass<UQRCivilianReactionComponent>())
		{
			if (R->Mode != EQRCivilianMode::Normal && R->Mode != EQRCivilianMode::AlertCalm)
			{
				AbortRun();
				return;
			}
		}
	}

	switch (State)
	{
	case EQRHaulerState::Idle:          TickIdle(DeltaTime); break;
	case EQRHaulerState::SeekDemand:    TickSeekDemand(); break;
	case EQRHaulerState::MoveToDepot:   TickMoveTo(ActiveDepot.Get(),  EQRHaulerState::PickUp, DeltaTime); break;
	case EQRHaulerState::PickUp:        TickPickUp(); break;
	case EQRHaulerState::MoveToStation: TickMoveTo(ActiveStation.Get(), EQRHaulerState::Deliver, DeltaTime); break;
	case EQRHaulerState::Deliver:       TickDeliver(); break;
	}
}


void UQRHaulerComponent::TickIdle(float DeltaTime)
{
	StateTimer += DeltaTime;
	if (StateTimer >= IdleSeconds) SetState(EQRHaulerState::SeekDemand);
}


void UQRHaulerComponent::TickSeekDemand()
{
	FName WantedItem;
	int32 WantedQty = 0;
	AActor* Station = FindStationWithDemand(WantedItem, WantedQty);
	if (!Station || WantedItem.IsNone() || WantedQty <= 0)
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	AQRDepotActor* Depot = FindDepotWithItem(WantedItem, FMath::Min(WantedQty, CarryCapacity));
	if (!Depot)
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	ActiveDepot     = Depot;
	ActiveStation   = Station;
	ActiveItemId    = WantedItem;
	ActiveQuantity  = FMath::Min(WantedQty, CarryCapacity);
	SetState(EQRHaulerState::MoveToDepot);
}


void UQRHaulerComponent::TickMoveTo(AActor* Target, EQRHaulerState OnArrivedState,
	float DeltaTime)
{
	if (!Target)
	{
		AbortRun();
		return;
	}
	if (MoveToward(Target->GetActorLocation(), DeltaTime))
	{
		SetState(OnArrivedState);
		return;
	}
	// Stuck on a wall, or on a station mesh wider than InteractRange:
	// give up and put the cargo back instead of walking in place forever.
	if (BlockedSeconds >= BlockedGiveUpSeconds)
	{
		UE_LOG(LogTemp, Log, TEXT("[QRHauler] %s blocked for %.0fs, abandoning run"),
			GetOwner() ? *GetOwner()->GetName() : TEXT("?"), BlockedSeconds);
		AbortRun();
	}
}


void UQRHaulerComponent::TickPickUp()
{
	AQRDepotActor* Depot = ActiveDepot.Get();
	if (!Depot || !Depot->Storage)
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	UQRInventoryComponent* MyInv = GetOwner() ? GetOwner()->FindComponentByClass<UQRInventoryComponent>() : nullptr;
	if (!MyInv)
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	// Withdraw from the depot. UQRInventoryComponent has no transfer-
	// between-components API in v1, so we do the equivalent via remove
	// + add by id.
	const int32 Available = Depot->Storage->CountItem(ActiveItemId);
	const int32 ToMove = FMath::Min(ActiveQuantity, Available);
	if (ToMove <= 0)
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	// Resolve BEFORE removing — the old order removed from the depot and
	// then failed the flat-path LoadObject (defs live in bucket
	// subfolders), silently vaporizing up to CarryCapacity items from
	// the stockpile on every hauler cycle.
	const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(ActiveItemId);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("[QRHauler] no item def for '%s' — pickup aborted"),
			*ActiveItemId.ToString());
		SetState(EQRHaulerState::Idle);
		return;
	}

	if (!Depot->Storage->TryRemoveItem(ActiveItemId, ToMove))
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	int32 Remainder = 0;
	MyInv->TryAddByDefinition(Def, ToMove, Remainder);
	if (Remainder > 0)
	{
		// The pack was full: what didn't fit goes straight back.
		int32 Lost = 0;
		Depot->Storage->TryAddByDefinition(Def, Remainder, Lost);
	}

	ActiveQuantity  = ToMove - Remainder;
	CarriedQuantity = ActiveQuantity;
	if (ActiveQuantity <= 0)
	{
		AbortRun();
		return;
	}
	SetState(EQRHaulerState::MoveToStation);
}


void UQRHaulerComponent::TickDeliver()
{
	AActor* Station = ActiveStation.Get();
	if (!Station)
	{
		SetState(EQRHaulerState::Idle);
		return;
	}

	UQRInventoryComponent* MyInv      = GetOwner()->FindComponentByClass<UQRInventoryComponent>();
	UQRInventoryComponent* StationInv = Station->FindComponentByClass<UQRInventoryComponent>();
	if (!MyInv || !StationInv)
	{
		AbortRun();
		return;
	}

	const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(ActiveItemId);
	const int32 ToGive = FMath::Min(CarriedQuantity, MyInv->CountItem(ActiveItemId));
	if (Def && ToGive > 0 && MyInv->TryRemoveItem(ActiveItemId, ToGive))
	{
		int32 Remainder = 0;
		StationInv->TryAddByDefinition(Def, ToGive, Remainder);
		CarriedQuantity -= ToGive;
		if (Remainder > 0)
		{
			// The station was full: the leftover goes back to the depot
			// (via the pack) rather than vanishing.
			int32 Lost = 0;
			MyInv->TryAddByDefinition(Def, Remainder, Lost);
			CarriedQuantity += Remainder - Lost;
		}
	}

	// AbortRun returns anything still carried, then clears and idles.
	AbortRun();
}


bool UQRHaulerComponent::MoveToward(const FVector& Destination, float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner) return false;
	FVector Cur = Owner->GetActorLocation();
	FVector To  = Destination - Cur;
	To.Z = 0.0f;
	const float Dist = To.Size();
	if (Dist < InteractRange) return true;

	// Shared ground movement (S4-P8): the old Z-locked unswept step
	// hovered downhill and walked through walls.
	const EQRNPCMoveResult R =
		FQRNPCMovement::StepToward(Owner, Destination, MoveSpeed*
			(Cast<AQRNPCColonist>(Owner) ? CastChecked<AQRNPCColonist>(Owner)->TravelRate : 1.f), DeltaTime, InteractRange);
	BlockedSeconds = (R == EQRNPCMoveResult::Blocked) ? BlockedSeconds + DeltaTime : 0.0f;
	return R == EQRNPCMoveResult::Arrived;
}


AActor* UQRHaulerComponent::FindStationWithDemand(FName& OutItemId, int32& OutQuantity) const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;
	const FVector OwnerLoc = Owner->GetActorLocation();

	// Look for crafting stations with stalled recipes. The UQRCrafting
	// Component exposes RecipeQueue; if the head recipe has missing
	// ingredients we surface the first one as the demand.
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		AActor* A = *It;
		if (!A) continue;
		if (FVector::DistSquared(OwnerLoc, A->GetActorLocation()) > SearchRadiusCm * SearchRadiusCm) continue;

		UQRCraftingComponent* Crafting = A->FindComponentByClass<UQRCraftingComponent>();
		if (!Crafting) continue;
		if (Crafting->IsCrafting()) continue;
		if (Crafting->RecipeQueue.Num() == 0) continue;

		// Ask the station what its head recipe is actually missing —
		// scarcity-driven demand instead of the old hardcoded
		// RAW_METAL_SCRAP guess that kept delivering scrap to a station
		// stalled on copper.
		int32 MissingQty = 0;
		const FName Missing = Crafting->GetCurrentDemandItem(MissingQty);
		if (Missing.IsNone()) continue;   // head is craftable — not stalled on inputs

		OutItemId = Missing;
		OutQuantity = FMath::Clamp(MissingQty, 1, CarryCapacity);
		return A;
	}
	return nullptr;
}


AQRDepotActor* UQRHaulerComponent::FindDepotWithItem(FName ItemId, int32 MinQuantity) const
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;
	const FVector OwnerLoc = Owner->GetActorLocation();

	AQRDepotActor* Best = nullptr;
	float BestDistSq = SearchRadiusCm * SearchRadiusCm;
	int32 BestPriority = TNumericLimits<int32>::Min();

	for (TActorIterator<AQRDepotActor> It(W); It; ++It)
	{
		AQRDepotActor* D = *It;
		if (!D || !D->Storage) continue;
		const float DistSq = FVector::DistSquared(OwnerLoc, D->GetActorLocation());
		if (DistSq > BestDistSq) continue;
		if (D->Storage->CountItem(ItemId) < MinQuantity) continue;
		// Higher priority wins; ties go to nearest.
		if (D->PullPriority > BestPriority ||
			(D->PullPriority == BestPriority && DistSq < BestDistSq))
		{
			Best = D;
			BestPriority = D->PullPriority;
			BestDistSq   = DistSq;
		}
	}
	return Best;
}
