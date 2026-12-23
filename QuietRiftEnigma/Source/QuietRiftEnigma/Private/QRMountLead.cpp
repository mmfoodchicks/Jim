#include "QRMountHusbandryComponent.h"
#include "Wildlife/QRFaunaTraits.h"
#include "Wildlife/QRMountRules.h"
#include "QRArrowEffects.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRDragSled.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRPenDirector.h"
#include "QRPenPiece.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"

// F on an animal somebody keeps or wants to: feeding, gear, medicine, the
// lead, what its back carries, and coming to a whistle.

namespace QRLeadLocal
{
	using QRPen::EGear;
	using QRPen::EPlace;

	static const FName HobbleKit(TEXT("EQP_HOBBLE_KIT"));
	constexpr double WhistleCm = 8000.0;
	constexpr double BesideCm  = 300.0;    // a called one stops here
	constexpr double LostCm    = 10000.0;  // and gives up here,
	constexpr double StuckSeconds = 10.0;  // or after standing before a wall that long,
	constexpr double CallSeconds  = 60.0;  // or when it isn't there by then

	static const UQRItemInstance* HeldBy(const AQRCharacter& By)
	{
		const UQRItemInstance* Held = By.Inventory ? By.Inventory->HandSlot.Get() : nullptr;
		return Held && Held->IsValid() ? Held : nullptr;
	}

	static int32 GearIn(const UQRItemInstance* Held)
	{
		return Held ? QRPen::GearOf(TCHAR_TO_ANSI(*Held->Definition->ItemId.ToString())) : -1;
	}

	static bool IsCure(const UQRItemInstance* Held)
	{
		return Held && QRPen::IsCure(TCHAR_TO_ANSI(*Held->Definition->ItemId.ToString()));
	}

	static FString Named(FName Item) { return FQRItemCatalog::DisplayNameOf(Item).ToString(); }

	// What goes on its back: materials, parts, fuel, seeds, hides and raw
	// meat. Tools, weapons, medicine, water and food that is ready to eat
	// stay with the person.
	static bool IsCargo(const UQRItemInstance* Stack)
	{
		const UQRItemDefinition* Def = Stack && Stack->IsValid() ? Stack->Definition.Get() : nullptr;
		if (!Def || Def->MaxDurability > 0.0f || Def->LiquidCapacityML > 0 ||
			Def->ContainerSlot != EQRContainerSlotType::None) return false;
		switch (Def->Category)
		{
		case EQRItemCategory::Resource:
		case EQRItemCategory::Component:
		case EQRItemCategory::Fuel:
		case EQRItemCategory::Seed:
		case EQRItemCategory::Flora:
		case EQRItemCategory::Wildlife:
			return true;
		case EQRItemCategory::Food:
			return Def->FoodStats.RawRiskChance > 0.0f && Def->ItemId.ToString().Contains(TEXT("MEAT"));
		default:
			return false;
		}
	}

	static bool CarriesCargo(const AQRCharacter& Person)
	{
		if (!Person.Inventory) return false;
		for (const UQRItemInstance* Stack : Person.Inventory->GetLooseGoods())
		{
			if (IsCargo(Stack)) return true;
		}
		return false;
	}

	// One more unit of something the person carries would still go on.
	static bool HasRoom(const UQRInventoryComponent& Load, const AQRCharacter& Person)
	{
		if (!Person.Inventory) return false;
		const float Kg = Load.MaxCarryWeightKg - Load.GetCurrentWeightKg();
		const float Litres = Load.MaxVolumeLiters - Load.GetCurrentVolumeLiters();
		for (const UQRItemInstance* Stack : Person.Inventory->GetLooseGoods())
		{
			if (!IsCargo(Stack) || Stack->Definition->MassKg > Kg || Stack->Definition->VolumeLiters > Litres) continue;
			if (Load.Items.Num() < Load.MaxSlots) return true;
			for (const UQRItemInstance* Into : Load.Items)
				if (Into && Into->CanMergeWith(Stack) && Into->Quantity < Into->Definition->MaxStackSize) return true;
		}
		return false;
	}

	// How many units went over.
	static int32 MoveAll(UQRInventoryComponent& From, UQRInventoryComponent& To, bool bCargoOnly)
	{
		int32 Moved = 0;
		for (UQRItemInstance* Stack : From.GetLooseGoods())
		{
			if (!bCargoOnly || IsCargo(Stack)) Moved += From.TransferStackTo(&To, Stack);
		}
		return Moved;
	}
}

// ── Gear ───────────────────────────────────────────────────────

QRPen::EGear UQRMountHusbandryComponent::Wears(QRPen::EPlace Where) const
{
	const int32 I = int32(Where);
	const int32 G = Gear.IsValidIndex(I) && !Gear[I].IsNone() ? QRPen::GearOf(TCHAR_TO_ANSI(*Gear[I].ToString())) : -1;
	return G >= 0 ? QRPen::Gears[G].What : QRPen::EGear::None;
}

float UQRMountHusbandryComponent::GearKg() const
{
	double Kg = 0.0;
	for (const FName& Id : Gear)
	{
		const int32 G = Id.IsNone() ? -1 : QRPen::GearOf(TCHAR_TO_ANSI(*Id.ToString()));
		if (G >= 0) Kg += QRPen::Gears[G].Kg;
	}
	return float(Kg);
}

float UQRMountHusbandryComponent::PackKg() const
{
	using namespace QRPen;
	const int32 Kind = Beast();
	const EGear Back = Wears(EPlace::Back);
	// The ridges of a Tetherback's back hold a load by themselves.
	const double Kg = Kind == Tetherback ? double(CarryCapacityKg) : Back == EGear::PackFrame ? QRPen::PackKg(Kind) : 0.0;
	return float(Kg * CapacityScale(Back));
}

void UQRMountHusbandryComponent::RefreshPack()
{
	if (!Packs) return;
	const float Kg = PackKg();
	Packs->MaxSlots = Packs->BaseSlots = 40;
	Packs->InventoryGridW = 10;
	Packs->InventoryGridH = 4;
	Packs->MaxCarryWeightKg = Packs->BaseCarryWeightKg = Kg;
	Packs->MaxVolumeLiters = Packs->BaseVolumeLiters = Kg * 1.7f;
}

void UQRMountHusbandryComponent::OnRep_Gear()
{
	RefreshPack();
	if (HasBegunPlay()) ShowGear();
}

float UQRMountHusbandryComponent::CargoKg() const { return Packs ? Packs->GetCurrentWeightKg() : 0.0f; }

void UQRMountHusbandryComponent::GiveOrDrop(AQRCharacter& By, FName Item)
{
	const UQRItemDefinition* Def = UQRItemDefinition::FindById(Item);
	int32 Left = 1;
	if (Def && By.Inventory) By.Inventory->TryAddByDefinition(Def, 1, Left);
	if (Left > 0) UQRArrowEffects::DropOnGround(GetWorld(), Item, 1, By.GetActorLocation() + By.GetActorForwardVector() * 60.0, GetOwner());
}

void UQRMountHusbandryComponent::PutOn(AQRCharacter& By, UQRItemInstance& Held)
{
	const int32 G = QRLeadLocal::GearIn(&Held);
	if (G < 0) return;
	const FName Id = Held.Definition->ItemId;
	const int32 Where = int32(QRPen::Gears[G].Where);
	Gear.SetNum(QRPen::PlaceCount);
	const FName Old = Gear[Where];
	if (Wears(QRPen::EPlace::Back) == QRPen::EGear::PackFrame && QRPen::Gears[G].Where == QRPen::EPlace::Back && CargoKg() > 0.0f)
	{
		Say(&By, TEXT("The load has to come off first."));
		return;
	}
	if (!By.Inventory->ConsumeInstance(&Held, 1)) return;
	Gear[Where] = Id;
	RefreshPack();
	ShowGear();
	if (!Old.IsNone()) GiveOrDrop(By, Old);
	Say(&By, FString::Printf(TEXT("%s wears the %s."), *Called(true), *QRLeadLocal::Named(Id).ToLower()));
}

void UQRMountHusbandryComponent::Strip(AQRCharacter& By)
{
	using QRPen::EPlace;
	for (const EPlace Where : { EPlace::Body, EPlace::Back, EPlace::Head, EPlace::Feet })
	{
		const int32 I = int32(Where);
		if (!Gear.IsValidIndex(I) || Gear[I].IsNone()) continue;
		if (Wears(Where) == QRPen::EGear::PackFrame && CargoKg() > 0.0f)
		{
			Say(&By, TEXT("The load has to come off first."));
			return;
		}
		const FName Id = Gear[I];
		Gear[I] = NAME_None;
		RefreshPack();
		ShowGear();
		GiveOrDrop(By, Id);
		Say(&By, FString::Printf(TEXT("You take the %s off."), *QRLeadLocal::Named(Id).ToLower()));
		return;
	}
}

void UQRMountHusbandryComponent::Shed()
{
	const AActor* Body = GetOwner();
	if (!Body || !Body->HasAuthority()) return;
	if (Packs) AQRDefencePiece::Scatter(Packs, Body->GetActorLocation());
	if (bHobbled) Gear.Add(QRLeadLocal::HobbleKit);
	int32 Number = 0;
	for (const FName& Id : Gear)
	{
		if (Id.IsNone()) continue;
		const double Turn = 0.7 + 1.3 * Number++;
		UQRArrowEffects::DropOnGround(GetWorld(), Id, 1,
			Body->GetActorLocation() + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * 160.0, Body);
	}
	Gear.Reset();
	ShowGear();
	bHobbled = false;
	Leader = nullptr;
}

// ── What F does ────────────────────────────────────────────────

FName UQRMountHusbandryComponent::FindFodder(const AQRCharacter* By) const
{
	if (!By || !By->Inventory) return NAME_None;
	// A wild one takes only a treat. One that lives with people eats from
	// the hand what it eats from the trough.
	const UQRItemInstance* Held = QRLeadLocal::HeldBy(*By);
	if (Held && (FodderItemIds.Contains(Held->Definition->ItemId) || ((bIsTamed || bPenned) &&
		QRPen::FodderOf(TCHAR_TO_ANSI(*Held->Definition->ItemId.ToString())) >= 0))) return Held->Definition->ItemId;
	for (const FName& Id : FodderItemIds)
	{
		if (By->Inventory->HasItem(Id, 1)) return Id;
	}
	return NAME_None;
}

bool UQRMountHusbandryComponent::CarriesFodder(const APawn* Person) const
{
	return !FindFodder(Cast<AQRCharacter>(Person)).IsNone();
}

bool UQRMountHusbandryComponent::WantsFood() const
{
	return !bIsTamed || CurrentStressPool >= 1.0f || HoursSinceLastCare >= QRMountRules::MinCareHours
		|| Worry == uint8(QRPen::EWorry::Hungry);
}

UQRMountHusbandryComponent::EDeed UQRMountHusbandryComponent::NextDeed(const AQRCharacter& By, AQRDepotActor*& Depot) const
{
	Depot = nullptr;
	const AQRWildlifeBase* Animal = Self();
	if (!Animal || Animal->IsDead()) return EDeed::Nothing;
	if (CurrentRider.Get() == &By) return EDeed::GetOff;
	if (CurrentRider) return EDeed::Taken;
	if (bPanicking) return EDeed::Frightened;

	const bool bYoung = Animal->bJuvenile;
	if (!By.bIsCrouched)
	{
		if (const UQRItemInstance* Held = QRLeadLocal::HeldBy(By))
		{
			const int32 G = QRLeadLocal::GearIn(Held);
			if (G >= 0 && bIsTamed && !bYoung && QRPen::Fits(QRPen::Gears[G].What, Beast())
				&& Wears(QRPen::Gears[G].Where) != QRPen::Gears[G].What) return EDeed::PutOn;
			if (bSick && !bTreated && QRLeadLocal::IsCure(Held)) return EDeed::Treat;
			if (Held->Definition->ItemId == QRLeadLocal::HobbleKit && !bIsTamed && !bPenned && !bHobbled
				&& QRPen::CanHobble(bYoung, Animal->GetHealthPercent())) return EDeed::Hobble;
		}
		if (Leader.Get() == &By) return EDeed::LetGo;
		if (Waiting > 0) return EDeed::Collect;
		if (bIsTamed && bRideable && !bYoung) return EDeed::Ride;
		return bIsTamed || bHobbled ? EDeed::Lead : EDeed::Feed;
	}

	const bool bFodder = !FindFodder(&By).IsNone();
	if (bIsTamed && Packs && PackKg() > 0.0f)
	{
		double Best = QRFaunaTraits::PackDepotCm + Animal->GetCapsuleComponent()->GetScaledCapsuleRadius();
		for (AQRDepotActor* Store : UQRColonyActorIndex::Depots(this))
		{
			const double Away = Store && Store->Storage ? FVector::Dist(Store->GetActorLocation(), Animal->GetActorLocation()) : Best;
			if (Away >= Best) continue;
			Best = Away;
			Depot = Store;
		}
		const bool bUpset = CurrentStressPool >= QRFaunaTraits::PackUpsetStress;
		switch (QRFaunaTraits::PackAct(bUpset, bFodder, Depot != nullptr, CargoKg() > 0.0f,
			QRLeadLocal::CarriesCargo(By), QRLeadLocal::HasRoom(*Packs, By)))
		{
		case QRFaunaTraits::EPackAct::Unload:   return EDeed::Unload;
		case QRFaunaTraits::EPackAct::Load:     return EDeed::Load;
		case QRFaunaTraits::EPackAct::GiveBack: return EDeed::GiveBack;
		case QRFaunaTraits::EPackAct::Feed:     if (bUpset) return EDeed::Feed; break;
		default: break;
		}
	}
	if (bFodder && WantsFood()) return EDeed::Feed;
	return Gear.ContainsByPredicate([](const FName& Id) { return !Id.IsNone(); }) ? EDeed::Strip : EDeed::Feed;
}

bool UQRMountHusbandryComponent::CanInteract(const AQRCharacter* By) const
{
	if (Drover.IsValid()) return false;   // out with a porter
	AQRDepotActor* Depot = nullptr;
	const EDeed What = By ? NextDeed(*By, Depot) : EDeed::Nothing;
	return What != EDeed::Nothing && What != EDeed::Taken && What != EDeed::Frightened;
}

bool UQRMountHusbandryComponent::ComesFirst(const AQRCharacter* By) const
{
	if (!By) return false;
	if (IsKept() || By->bIsCrouched) return true;
	AQRDepotActor* Depot = nullptr;
	const EDeed What = NextDeed(*By, Depot);
	return What == EDeed::Hobble || What == EDeed::Treat;
}

FText UQRMountHusbandryComponent::Prompt(const AQRCharacter* By) const
{
	if (!By) return FText::GetEmpty();
	AQRDepotActor* Depot = nullptr;
	FString Line;
	const FString Load = FString::Printf(TEXT("  (%d of %d kg)"), FMath::RoundToInt(CargoKg()), FMath::RoundToInt(PackKg()));
	const TCHAR* const Low = Packs && PackKg() > 0.0f ? TEXT("  (crouch to load)") : TEXT("  (crouch to feed)");
	switch (NextDeed(*By, Depot))
	{
	case EDeed::GetOff:     Line = TEXT("Get off"); break;
	case EDeed::Taken:      Line = TEXT("Being ridden"); break;
	case EDeed::Frightened: Line = TEXT("Frightened"); break;
	case EDeed::PutOn:
		Line = FString::Printf(TEXT("Put the %s on"), *QRLeadLocal::Named(QRLeadLocal::HeldBy(*By)->Definition->ItemId).ToLower());
		break;
	case EDeed::Treat:      Line = TEXT("Give the medicine to"); break;
	case EDeed::Hobble:     Line = TEXT("Put the hobble on"); break;
	case EDeed::LetGo:      Line = bHobbled ? FString(TEXT("Take the hobble off")) : TEXT("Let go of the lead") + FString(Low); break;
	case EDeed::Collect:
		Line = Beast() == QRPen::Herdling ? FString(TEXT("Milk"))
			: Waiting == 1 ? FString(TEXT("Take the egg from")) : FString::Printf(TEXT("Take %d eggs from"), Waiting);
		break;
	case EDeed::Ride:       Line = TEXT("Ride") + FString(Low); break;
	case EDeed::Lead:       Line = TEXT("Take the lead") + (bIsTamed ? FString(Low) : FString()); break;
	case EDeed::Unload:     Line = TEXT("Unload into the ") + Depot->DisplayName.ToString() + Load; break;
	case EDeed::Load:       Line = TEXT("Load your goods") + Load; break;
	case EDeed::GiveBack:   Line = TEXT("Take the load off") + Load; break;
	case EDeed::Strip:      Line = TEXT("Take the gear off"); break;
	case EDeed::Feed:
		Line = bIsTamed ? FString(TEXT("Feed")) : FString::Printf(TEXT("Feed  trust %d/%d"),
			FMath::FloorToInt(DaysTamed), FMath::CeilToInt(BaseTameDays));
		break;
	default: break;
	}
	return FText::FromString(Line);
}

bool UQRMountHusbandryComponent::Interact(AQRCharacter* By)
{
	AQRWildlifeBase* Animal = Self();
	if (!Animal || !By || !By->Inventory || !Animal->HasAuthority() || Animal->IsDead()) return false;
	if (Drover.IsValid())
	{
		Say(By, Called(true) + TEXT(" is out on a supply run with a porter."));
		return false;
	}
	AQRDepotActor* Depot = nullptr;
	const EDeed What = NextDeed(*By, Depot);
	if (What == EDeed::GetOff)
	{
		Dismount();
		return true;
	}
	// The client picked the target; check the reach here.
	const double Reach = By->InteractDistance + Animal->GetCapsuleComponent()->GetScaledCapsuleRadius() + 250.0;
	if (FVector::Dist(By->GetActorLocation(), Animal->GetActorLocation()) > Reach) return false;
	if (!By->Survival || By->Survival->bIsDead) return false;

	switch (What)
	{
	case EDeed::Taken:
		Say(By, Called(true) + TEXT(" already has a rider."));
		break;
	case EDeed::Frightened:
		Say(By, Called(true) + TEXT(" is too frightened. Give it time."));
		break;
	case EDeed::PutOn:
		PutOn(*By, *By->Inventory->HandSlot);
		break;
	case EDeed::Treat:
	{
		if (!By->Inventory->ConsumeInstance(By->Inventory->HandSlot, 1)) break;
		const double Hours = Treat(0.0, 0.0);
		Say(By, FString::Printf(TEXT("%s takes the medicine. It should be well in about %d hours."), *Called(true),
			FMath::Max(1, FMath::CeilToInt32(Hours))));
		break;
	}
	case EDeed::Hobble:
		if (!By->Inventory->ConsumeInstance(By->Inventory->HandSlot, 1)) break;
		bHobbled = true;
		CurrentStressPool = FMath::Max(CurrentStressPool, 55.0f);
		TakeLead(*By);
		Say(By, TEXT("The hobble holds. Lead it into a pen and let go of the rope there."));
		break;
	case EDeed::LetGo:
		if (bHobbled)
		{
			bHobbled = false;
			GiveOrDrop(*By, QRLeadLocal::HobbleKit);
			UQRPenDirector* Pens = UQRPenDirector::Get(this);
			AQRPenPiece* Pen = Pens ? Pens->PenAt(Animal->GetActorLocation()) : nullptr;
			DropLead();
			if (Pen)
			{
				// Time enough to walk out and shut the gate.
				Lure(*Pen, 0.5);
				Say(By, Pen->IsShut() ? TEXT("You take the hobble off.") : TEXT("You take the hobble off. Now get out and shut the gate."));
			}
			else
			{
				if (AQRWildlifeAIController* Will = Mind()) Will->Bolt(By->GetActorLocation());
				Say(By, TEXT("You take the hobble off, and it runs."));
			}
			break;
		}
		DropLead();
		Say(By, Called(true) + TEXT(" waits here."));
		break;
	case EDeed::Collect:
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(ProductId);
		int32 Left = Waiting;
		if (Def) By->Inventory->TryAddByDefinition(Def, Waiting, Left);
		const int32 Took = int32(Waiting) - Left;
		Waiting = uint8(Left);
		if (Took > 0) By->NotifyHUD(FText::FromString(FString::Printf(TEXT("+%d %s"), Took, *QRLeadLocal::Named(ProductId))), EQRNote::PickedUp);
		else Say(By, TEXT("You have no room for it."));
		break;
	}
	case EDeed::Ride:
		if (!TryMount(By)) Say(By, Called(true) + TEXT(" will not take a rider right now."));
		break;
	case EDeed::Lead:
		TakeLead(*By);
		Say(By, Called(true) + TEXT(" follows you."));
		break;
	case EDeed::Feed:
		HandFeed(*By);
		break;
	case EDeed::Unload:
	case EDeed::Load:
	case EDeed::GiveBack:
		WorkPack(*By, What, Depot);
		break;
	case EDeed::Strip:
		Strip(*By);
		break;
	default:
		return false;
	}
	Animal->ForceNetUpdate();
	return true;
}

void UQRMountHusbandryComponent::HandFeed(AQRCharacter& By)
{
	const AQRWildlifeBase* Animal = Self();
	const FString Kind = Animal->SpeciesDisplayName.ToString();
	const FName Fodder = FindFodder(&By);
	if (Fodder.IsNone())
	{
		Say(&By, Called(true) + TEXT(" wants fodder: lattice tuber, potato, grain or an aroma pod."));
		return;
	}
	const bool bCounts = QRMountRules::CareCounts(HoursSinceLastCare, bEverCared);
	const bool bHungry = Keep.Hunger >= QRPen::HungryAt;
	if (!bCounts && !bHungry && CurrentStressPool < 1.0f)
	{
		// Nothing to gain, so don't take the food.
		Say(&By, FString::Printf(TEXT("%s has eaten. Come back in about %d hours."), *Called(true),
			FMath::Max(1, FMath::CeilToInt(float(QRMountRules::MinCareHours) - HoursSinceLastCare))));
		return;
	}
	if (!By.Inventory->TryRemoveItem(Fodder, 1)) return;
	bEverCared = true;
	CurrentStressPool = FMath::Clamp(CurrentStressPool - 20.0f, 0.0f, 100.0f);
	const int32 Row = Beast(), Of = QRPen::FodderOf(TCHAR_TO_ANSI(*Fodder.ToString()));
	if (Row >= 0 && Of >= 0) Keep.Hunger = FMath::Max(0.0, Keep.Hunger - QRPen::Fodders[Of].Meals / QRPen::Beasts[Row].Meals);
	ShowNeeds();
	if (bCounts)
	{
		HoursSinceLastCare = 0.0f;
		if (!bIsTamed)
		{
			DaysTamed = FMath::Min(BaseTameDays, DaysTamed + 1.0f);
			if (DaysTamed >= BaseTameDays)
			{
				BecomeTame(&By);
				Say(&By, FString::Printf(TEXT("The %s trusts you. You call it %s. F to %s, crouch and F to %s."), *Kind, *MountName,
					bRideable && !Animal->bJuvenile ? TEXT("ride") : TEXT("take its lead"),
					Packs && PackKg() > 0.0f ? TEXT("load it") : TEXT("feed it")));
				return;
			}
			Say(&By, FString::Printf(TEXT("The %s takes the food. Trust %d of %d. Feed it again in %d hours."),
				*Kind, FMath::FloorToInt(DaysTamed), FMath::CeilToInt(BaseTameDays),
				FMath::CeilToInt(float(QRMountRules::MinCareHours))));
			return;
		}
	}
	Say(&By, Called(true) + TEXT(" eats and settles."));
}

void UQRMountHusbandryComponent::WorkPack(AQRCharacter& By, EDeed What, AQRDepotActor* Depot)
{
	if (!Packs || !By.Inventory) return;
	FString Line;
	if (What == EDeed::Unload && Depot && Depot->Storage)
	{
		const int32 Moved = QRLeadLocal::MoveAll(*Packs, *Depot->Storage, false);
		const FString Store = Depot->DisplayName.ToString();
		Line = CargoKg() <= 0.0f ? FString::Printf(TEXT("Unloaded into the %s."), *Store)
			: Moved > 0 ? FString::Printf(TEXT("The %s takes no more. %d kg stay on its back."), *Store, FMath::RoundToInt(CargoKg()))
			: FString::Printf(TEXT("The %s has no room for this load."), *Store);
	}
	else if (What == EDeed::Load)
	{
		Line = QRLeadLocal::MoveAll(*By.Inventory, *Packs, true) == 0 ? FString(TEXT("There is no room left on its back."))
			: FString::Printf(TEXT("%s carries %d of %d kg."), *Called(true), FMath::RoundToInt(CargoKg()), FMath::RoundToInt(PackKg()));
	}
	else
	{
		if (QRLeadLocal::MoveAll(*Packs, *By.Inventory, false) == 0) Line = TEXT("You cannot carry any of it.");
		else if (CargoKg() > 0.0f) Line = FString::Printf(TEXT("You take what you can. %d kg stay on its back."), FMath::RoundToInt(CargoKg()));
		else Line = TEXT("You take the whole load.");
	}
	Say(&By, Line);
}

// ── On the lead ────────────────────────────────────────────────

void UQRMountHusbandryComponent::TakeLead(AQRCharacter& By)
{
	if (Leader && Leader != &By) Say(Leader, TEXT("Someone else has taken ") + Called() + TEXT("'s lead."));
	SetPen(nullptr);
	Leader = &By;
	bCalled = false;
	AQRWildlifeBase* Animal = Self();
	if (Animal->IsDormant()) Animal->SetDormant(false);
	if (AQRWildlifeAIController* Will = Mind()) Will->YieldToRider();
	Animal->SetAIState(EQRWildlifeAIState::Idle);
}

UQRMountHusbandryComponent* UQRMountHusbandryComponent::LedBy(const AActor* Person)
{
	if (!Person || !Person->GetWorld()) return nullptr;
	// Whoever is led is close by.
	TArray<FOverlapResult> Near;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRLedBy), false, Person);
	Person->GetWorld()->OverlapMultiByObjectType(Near, Person->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(1500.0f), Query);
	for (const FOverlapResult& One : Near)
	{
		UQRMountHusbandryComponent* Care = One.GetActor() ? One.GetActor()->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		if (Care && Care->Leader.Get() == Person && !Care->bCalled) return Care;
	}
	return nullptr;
}

bool UQRMountHusbandryComponent::FreeForWork() const
{
	const AQRWildlifeBase* Animal = Self();
	return Animal && !Animal->IsDead() && !Animal->bJuvenile && bIsTamed && !bSick && !bHobbled && !bPanicking
		&& !Leader && !CurrentRider && !Drover.IsValid();
}

void UQRMountHusbandryComponent::SetDrover(AActor* Person)
{
	if (Drover.Get() == Person) return;
	Drover = Person;
	AQRWildlifeBase* Animal = Self();
	if (!Animal) return;
	if (!Person)
	{
		// The porter puts it back where they fetched it.
		AQRPenPiece* Pen = WorkPen.Get();
		WorkPen.Reset();
		if (Pen && !Animal->IsDead() && FVector::Dist2D(Pen->MiddleAt(), Animal->GetActorLocation()) < QRFaunaTraits::TetherSnapCm
			&& Animal->TeleportTo(Pen->MiddleAt() + FVector(0.0, 0.0, Animal->GetSimpleCollisionHalfHeight() + 10.0), Animal->GetActorRotation()))
			SetPen(Pen);
		else if (AQRWildlifeAIController* Will = Mind()) Will->StayNear(Animal->GetActorLocation());
		return;
	}
	WorkPen = HomePen;
	if (bPenned)
	{
		// Out through the gate, to the porter.
		Animal->TeleportTo(Person->GetActorLocation() - Person->GetActorForwardVector() * 280.0
			+ FVector(0.0, 0.0, Animal->GetSimpleCollisionHalfHeight() - Person->GetSimpleCollisionHalfHeight() + 10.0), Person->GetActorRotation());
	}
	SetPen(nullptr);
	if (Animal->IsDormant()) Animal->SetDormant(false);
	if (AQRWildlifeAIController* Will = Mind()) Will->YieldToRider();
	Animal->SetAIState(EQRWildlifeAIState::Idle);
}

void UQRMountHusbandryComponent::DropLead()
{
	Leader = nullptr;
	bCalled = false;
	if (AQRWildlifeAIController* Will = Mind()) Will->StayNear(GetOwner()->GetActorLocation());
}

bool UQRMountHusbandryComponent::ThinkKept(AQRWildlifeAIController& Brain)
{
	AQRWildlifeBase* Animal = Self();
	if (!Animal) return false;
	if (!Leader && Drover.IsValid())
	{
		// Behind a porter: as on a lead. It bolts like any other when it is
		// frightened, and comes back to them.
		if (bPanicking || Animal->AIState == EQRWildlifeAIState::Fleeing || Animal->AIState == EQRWildlifeAIState::Fleeing_Injured) return false;
		const FVector Off = Drover->GetActorLocation() - Animal->GetActorLocation();
		const double Behind = Off.Size2D();
		const QRFaunaTraits::ETether Go = QRFaunaTraits::Tether(FMath::Min(Behind, QRFaunaTraits::TetherSnapCm - 1.0), Animal->AIState == EQRWildlifeAIState::Wandering);
		if (Go == QRFaunaTraits::ETether::Wait) { Brain.Halt(); return true; }
		if (UCharacterMovementComponent* Legs = Animal->GetCharacterMovement())
			Legs->MaxWalkSpeed = float(QRFaunaTraits::LeadPace(Go, CargoKg() + GearKg(), FMath::Max(PackKg(), CarryCapacityKg)))
				* Animal->SlowScale * AQRDragSled::PaceFor(Animal, 1.0f);
		Brain.LegTo(Drover->GetActorLocation() - Off.GetSafeNormal2D() * QRFaunaTraits::TetherSideCm, Behind);
		return true;
	}
	if (!Leader) return LureSince > 0.0 && ThinkLured(Brain);

	const FVector Here = Animal->GetActorLocation();
	if (!IsValid(Leader) || !Leader->Survival || Leader->Survival->bIsDead)
	{
		DropLead();
		return true;
	}
	const EQRWildlifeAIState State = Animal->AIState;
	if (bPanicking || State == EQRWildlifeAIState::Fleeing || State == EQRWildlifeAIState::Fleeing_Injured)
	{
		if (!bCalled) Say(Leader, Called(true) + TEXT(" tears the lead from your hand and runs."));
		if (bHobbled)
		{
			bHobbled = false;
			UQRArrowEffects::DropOnGround(GetWorld(), QRLeadLocal::HobbleKit, 1, Here, Animal);
		}
		Leader = nullptr;
		bCalled = false;
		return false;
	}

	const FVector To = Leader->GetActorLocation() - Here;
	const double Gap = To.Size2D();
	if (bCalled)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (FVector::DistSquared2D(Here, CalledSpot) > FMath::Square(150.0))
		{
			CalledSpot = Here;
			HeadwayAt = Now;
		}
		const bool bNoWay = Now - HeadwayAt > QRLeadLocal::StuckSeconds || Now - CalledAt > QRLeadLocal::CallSeconds;
		if (Gap <= QRLeadLocal::BesideCm || Gap > QRLeadLocal::LostCm || bNoWay)
		{
			if (Gap > QRLeadLocal::BesideCm) Say(Leader, Called(true) + TEXT(" can't get to you. It waits where it is."));
			DropLead();
			return true;
		}
		if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
			Move->MaxWalkSpeed = (Gap > 1500.0 ? Animal->MoveSpeedFlee : Animal->MoveSpeedWalk) * Animal->SlowScale;
		Brain.LegTo(Leader->GetActorLocation() - To.GetSafeNormal2D() * (QRLeadLocal::BesideCm - 80.0), Gap);
		return true;
	}
	const QRFaunaTraits::ETether Want = QRFaunaTraits::Tether(Gap, State == EQRWildlifeAIState::Wandering);
	if (Want == QRFaunaTraits::ETether::Snap)
	{
		Say(Leader, Called(true) + TEXT(" is too far behind. The lead slips and it waits there."));
		DropLead();
		return true;
	}
	if (Want == QRFaunaTraits::ETether::Wait)
	{
		Brain.Halt();
		return true;
	}
	if (UCharacterMovementComponent* Move = Animal->GetCharacterMovement())
		Move->MaxWalkSpeed = float(QRFaunaTraits::LeadPace(Want, CargoKg() + GearKg(), FMath::Max(PackKg(), CarryCapacityKg))) * Animal->SlowScale
			* AQRDragSled::PaceFor(Animal, 1.0f);
	// To arm's length, not onto the person.
	Brain.LegTo(Leader->GetActorLocation() - To.GetSafeNormal2D() * QRFaunaTraits::TetherSideCm, Gap);
	return true;
}

// ── The whistle ────────────────────────────────────────────────

bool UQRMountHusbandryComponent::Whistle(AQRCharacter* By)
{
	UWorld* World = By && By->HasAuthority() ? By->GetWorld() : nullptr;
	if (!World) return false;
	const APlayerState* Player = By->GetPlayerState();
	const FString Me = Player ? Player->GetPlayerName() : FString();
	UQRMountHusbandryComponent* Best = nullptr;
	double BestAway = 0.0;
	for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
	{
		if (It->IsDead()) continue;
		UQRMountHusbandryComponent* Care = It->FindComponentByClass<UQRMountHusbandryComponent>();
		if (!Care || !Care->bIsTamed || Care->CurrentRider || Care->Leader || Care->Drover.IsValid() || Care->bPanicking) continue;
		const AQRPenPiece* Pen = Care->HomePen.Get();
		if (Pen && Pen->IsShut()) continue;
		double Away = FVector::Dist(It->GetActorLocation(), By->GetActorLocation());
		if (Away > QRLeadLocal::WhistleCm || Away < QRLeadLocal::BesideCm + 100.0) continue;
		// Their own first, then the nearest.
		if (Me.IsEmpty() || Care->KeeperName != Me) Away += QRLeadLocal::WhistleCm;
		if (Best && Away >= BestAway) continue;
		Best = Care;
		BestAway = Away;
	}
	if (!Best) return false;
	if (FMath::FRand() < QRPen::CallFails(Best->Keep.Training, 0.0, Best->Wears(QRPen::EPlace::Head) == QRPen::EGear::Reins))
	{
		Best->Say(By, Best->Called(true) + TEXT(" lifts its head and stays where it is."));
		return true;
	}
	Best->TakeLead(*By);
	Best->bCalled = true;
	Best->CalledAt = Best->HeadwayAt = World->GetTimeSeconds();
	Best->CalledSpot = Best->GetOwner()->GetActorLocation();
	Best->Say(By, Best->Called(true) + TEXT(" is coming."));
	Best->GetOwner()->ForceNetUpdate();
	return true;
}
