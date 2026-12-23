#include "QRFactionCamp.h"
#include "QRArrowEffects.h"
#include "QRCampLife.h"
#include "QRCreedRules.h"
#include "QRCampFood.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRTradeRules.h"
#include "QRWorldItem.h"
#include "Engine/World.h"

// The camp's side of a trade and of a gift. The numbers are in
// QRTradeRules.h and QRCampRules.h; this moves the things.

namespace QRCampShelf
{
	static int32 Worth(FName ItemId)
	{
		const FString Id = ItemId.ToString(), Grade = FQRItemCatalog::Grade(ItemId);
		return QRTrade::Worth(TCHAR_TO_UTF8(*Id), TCHAR_TO_UTF8(*Grade));
	}

	static UQRItemInstance* Stack(const UQRInventoryComponent* Inv, const FGuid& Id)
	{
		if (!Inv || !Id.IsValid()) return nullptr;
		for (const auto& Entry : Inv->Items)
		{
			if (Entry && Entry->IsValid() && Entry->InstanceGuid == Id) return Entry.Get();
		}
		return nullptr;
	}

	static bool IsFood(const UQRItemInstance* Item)
	{
		return Item->Definition->Category == EQRItemCategory::Food;
	}

	static float Kcal(const UQRItemDefinition* Def)
	{
		return FMath::Max(Def->FoodStats.CaloriesRaw, Def->FoodStats.CaloriesCooked);
	}
}


int32 AQRFactionCamp::PriceOf(const UQRItemInstance* Item, bool bTheirs) const
{
	if (!Item || !Item->IsValid()) return 0;
	const bool bAllied = Stance() == EQRFactionStance::Allied;
	const float Mult = bTheirs ? QRTrade::Asks(bAllied) : QRTrade::Gives(bAllied);
	// Nobody takes food that has gone off.
	if (!bTheirs && QRCampShelf::IsFood(Item) && !QRCampFood::Usable(Item->SpoilProgress)) return 0;
	const float Order = QRTrade::Condition(Item->Durability, Item->Definition->MaxDurability);
	int32 Basis = QRCampShelf::Worth(Item->Definition->ItemId);
	// Rough rounds bring half, match rounds twice as much (ours). Good ones, and all else, stay.
	if (Item->IsCartridge() && Basis > 0) Basis = FMath::Max(1, FMath::RoundToInt32(Basis * UQRItemInstance::LoadWorth(Item->GetLoad())));
	// Kits and reference parts have no price. They only lie here because they
	// were taken from us, and this is what it costs to get one back (ours).
	if (bTheirs && Basis <= 0) Basis = 40;
	int32 Price = QRTrade::FinalPrice(Basis, Order, Mult);
	// Whatever is fitted to a gun goes with it, and is paid for.
	if (!QRCampShelf::IsFood(Item))   // a dish keeps its raw foods there, not parts worth money
		for (const FName Part : Item->FittedParts) Price += QRTrade::FinalPrice(QRCampShelf::Worth(Part), 1.0f, Mult);
	// A shelf never gives anything away.
	return bTheirs ? FMath::Max(1, Price) : Price;
}


int32 AQRFactionCamp::WantsMore(const UQRItemInstance* Item) const
{
	if (!Item || !Item->IsValid() || !Goods) return 0;
	const FName Id = Item->Definition->ItemId;
	return FMath::Max(0, QRTrade::Appetite(QRCampShelf::Worth(Id)) - Goods->CountItem(Id));
}


int32 AQRFactionCamp::RoomForGift(const UQRItemInstance* Item) const
{
	float Each = 0.0f;
	const int32 To = HelpFrom(Item, 1, Each);
	if (To >= QRCamp::Stores || Each <= 0.0f) return 0;
	// From the replicated days, so that a guest's panel says the same.
	const float Empty = QRCamp::CapDays - static_cast<float>(QRCamp::DaysIn(Larder, To));
	return FMath::Max(0, FMath::CeilToInt(Empty * QRCamp::PeopleIn(Larder) / Each));
}


int32 AQRFactionCamp::HelpFrom(const UQRItemInstance* Item, int32 Count, float& OutPersonDays)
{
	OutPersonDays = 0.0f;
	if (!Item || !Item->IsValid() || Count <= 0) return QRCamp::Stores;
	const FString Id = Item->Definition->ItemId.ToString();
	const QRCamp::Supply Help = QRCamp::Helps(TCHAR_TO_UTF8(*Id), QRCampShelf::Kcal(Item->Definition),
		Item->bLiquidSafe ? Item->LiquidML : 0);
	if (Help.To == QRCamp::Food && !QRCampFood::Usable(Item->SpoilProgress)) return QRCamp::Stores;
	// A worn filter has fewer days left in it. A canteen counts by its water.
	const float Left = Item->LiquidML > 0 ? 1.0f : QRTrade::Condition(Item->Durability, Item->Definition->MaxDurability);
	OutPersonDays = Help.Days * Left * static_cast<float>(Count);
	return OutPersonDays > 0.0f ? static_cast<int32>(Help.To) : static_cast<int32>(QRCamp::Stores);
}


void AQRFactionCamp::NoteStores()
{
	if (!Sim) return;
	const float People = static_cast<float>(FMath::Max(1, Sim->State.Population));
	const int32 Now = QRCamp::Larder(Sim->StoredDays(QRCamp::Food) * People, Sim->StoredDays(QRCamp::Water) * People,
		Sim->StoredDays(QRCamp::Medicine) * People, Sim->State.Population);
	if (Now != Larder) Larder = Now;
}


void AQRFactionCamp::ClearShelf()
{
	if (!Goods) return;
	// What can be eaten, drunk or used on a wound goes back into the stores,
	// yours among it. The rest is put away, but not what they took in a raid:
	// that can be bought back until somebody does.
	TMap<FName, int32> Keep = Spoils;
	const TArray<TObjectPtr<UQRItemInstance>> Left = Goods->Items;
	for (const TObjectPtr<UQRItemInstance>& Entry : Left)
	{
		UQRItemInstance* Item = Entry.Get();
		if (!Item || !Item->IsValid()) continue;
		int32 Count = Item->Quantity;
		if (int32* Taken = Keep.Find(Item->Definition->ItemId))
		{
			const int32 Stays = FMath::Min(*Taken, Count);
			*Taken -= Stays;
			Count -= Stays;
		}
		if (Count <= 0) continue;
		float PersonDays = 0.0f;
		const int32 To = HelpFrom(Item, Count, PersonDays);
		if (Sim && To < QRCamp::Stores) Sim->AddToStore(To, PersonDays);
		Goods->ConsumeInstance(Item, Count);
	}
}


void AQRFactionCamp::SettleSpoils()
{
	for (auto It = Spoils.CreateIterator(); It; ++It)
	{
		It->Value = FMath::Min(It->Value, Goods ? Goods->CountItem(It->Key) : 0);
		if (It->Value <= 0) It.RemoveCurrent();
	}
}


void AQRFactionCamp::KeepShelf()
{
	if (!HasAuthority() || !Goods || !Sim || !QRCamp::Talks(Kind())) return;
	const UWorld* W = GetWorld();
	const AQRGameMode* GM = W ? W->GetAuthGameMode<AQRGameMode>() : nullptr;
	const int32 Today = GM ? FMath::Max(1, GM->DayNumber) : 1;
	if (ShelfDay == Today) return;
	ClearShelf();
	ShelfDay   = Today;
	AidToday   = 0.0f;
	TradeToday = 0.0f;
	for (int32 Row = 0; Row < QRTrade::GoodsCount; ++Row)
	{
		const QRTrade::Good& Offer = QRTrade::Goods[Row];
		if (Offer.Who != Kind()) continue;
		int32 Count = QRTrade::OutToday(Row, Sim->CampSeed(), Today);
		if (Count <= 0) continue;
		const FName Id(ANSI_TO_TCHAR(Offer.Id));
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Id);
		if (!Def) continue;
		if (Offer.Of != QRCamp::Stores)
		{
			// Only from what the camp does not need itself.
			const float Each = QRCamp::Helps(Offer.Id, QRCampShelf::Kcal(Def), 0).Days;
			const float Spare = (Sim->StoredDays(Offer.Of) - QRCamp::EnoughDays) * Sim->State.Population;
			Count = Each > 0.0f ? FMath::Min(Count, FMath::FloorToInt(Spare / Each)) : 0;
			if (Count <= 0) continue;
			Sim->AddToStore(Offer.Of, -Each * Count);
		}
		int32 Over = 0;
		Goods->TryAddByDefinition(Def, Count, Over);
	}
	NoteStores();
}


void AQRFactionCamp::TrimTable(const AQRCharacter* Player, TArray<FQRTradeLine>& Table) const
{
	for (int32 I = Table.Num() - 1; I >= 0; --I)
	{
		const UQRItemInstance* Item = QRCampShelf::Stack(Table[I].bTheirs ? Goods.Get() : Player->Inventory.Get(), Table[I].Item);
		Table[I].Count = Item ? FMath::Min(Table[I].Count, Item->Quantity) : 0;
		if (Table[I].Count <= 0) Table.RemoveAt(I);
	}
}


FString AQRFactionCamp::RunParley(AQRCharacter* Player, int32 Action, const FGuid& Item, TArray<FQRTradeLine>& Table, bool& bDone)
{
	bDone = false;
	if (!HasAuthority() || !Player || !Player->Inventory || !Goods) return TEXT("They are not ready to talk.");
	KeepShelf();
	TrimTable(Player, Table);

	if (Action == QRParley::ClearTable)
	{
		Table.Reset();
		bDone = true;
		return FString();
	}
	if (Action == QRParley::Deal) return Bargain(Player, Table, bDone);
	if (Action == QRParley::Gift) return TakeGift(Player, Table, bDone);

	const int32 At = Table.IndexOfByPredicate([&Item](const FQRTradeLine& L) { return L.Item == Item; });
	const bool bBack = Action == QRParley::BackOne || Action == QRParley::BackFive || Action == QRParley::BackAll;
	const bool bPut  = Action == QRParley::PutOne || Action == QRParley::PutFive || Action == QRParley::PutAll;
	const int32 Step = Action == QRParley::PutOne || Action == QRParley::BackOne ? 1
		: Action == QRParley::PutFive || Action == QRParley::BackFive ? 5 : MAX_int16;
	if (bBack)
	{
		if (At == INDEX_NONE) return FString();
		Table[At].Count -= Step;
		if (Table[At].Count <= 0) Table.RemoveAt(At);
		bDone = true;
		return FString();
	}
	if (!bPut) return TEXT("They do not know what you mean.");

	const UQRItemInstance* Yours  = QRCampShelf::Stack(Player->Inventory, Item);
	const UQRItemInstance* Theirs = Yours ? nullptr : QRCampShelf::Stack(Goods, Item);
	const UQRItemInstance* Thing  = Yours ? Yours : Theirs;
	if (!Thing) return TEXT("That has changed. Look again.");
	if (Theirs && !OnGoodTerms()) return TEXT("They do not trade with strangers yet. Help them first.");

	int32 Room = Thing->Quantity;
	if (Yours)
	{
		const int32 Gift = RoomForGift(Yours);
		if (PriceOf(Yours, false) <= 0 && Gift <= 0)
		{
			return QRCampShelf::IsFood(Yours) ? TEXT("That has gone off. They will not take it.")
				: TEXT("They have no use for that.");
		}
		// What lies on the table counts, whichever stack it came from. A gift
		// may be more than they would buy; the deal checks that again.
		int32 Wanted = FMath::Max(OnGoodTerms() ? WantsMore(Yours) : 0, Gift);
		for (const FQRTradeLine& L : Table)
		{
			const UQRItemInstance* Other = L.bTheirs ? nullptr : QRCampShelf::Stack(Player->Inventory, L.Item);
			if (Other && Other->Definition->ItemId == Yours->Definition->ItemId) Wanted -= L.Count;
		}
		if (Wanted <= 0) return TEXT("They have all they want of that until tomorrow.");
		Room = FMath::Min(Room, Wanted + (At == INDEX_NONE ? 0 : Table[At].Count));
	}
	const int32 Before = At == INDEX_NONE ? 0 : Table[At].Count;
	const int32 After  = FMath::Min(Room, Before + Step);
	if (After <= Before) return TEXT("That is all there is of it.");
	if (At == INDEX_NONE)
	{
		if (Table.Num() >= 24) return TEXT("The table is full. Make this deal first.");
		FQRTradeLine Line;
		Line.Item    = Item;
		Line.bTheirs = Theirs != nullptr;
		Line.Count   = After;
		Table.Add(Line);
	}
	else Table[At].Count = After;
	bDone = true;
	return FString();
}


FString AQRFactionCamp::Bargain(AQRCharacter* Player, TArray<FQRTradeLine>& Table, bool& bDone)
{
	if (!OnGoodTerms()) return TEXT("They do not trade with strangers yet. Help them first.");
	UQRInventoryComponent* Pack = Player->Inventory;
	int32 Yours = 0, Theirs = 0;
	TMap<FName, int32> Sold;
	for (const FQRTradeLine& L : Table)
	{
		const UQRItemInstance* Item = QRCampShelf::Stack(L.bTheirs ? Goods.Get() : Pack, L.Item);
		if (!Item) continue;
		(L.bTheirs ? Theirs : Yours) += L.Count * PriceOf(Item, L.bTheirs);
		if (L.bTheirs) continue;
		int32& Many = Sold.FindOrAdd(Item->Definition->ItemId);
		Many += L.Count;
		if (Many > WantsMore(Item))
		{
			return FString::Printf(TEXT("They will not buy that much %s in one day. Take some back, or give it freely."),
				*FQRItemCatalog::DisplayNameOf(Item->Definition->ItemId).ToString());
		}
	}
	if (Theirs <= 0) return TEXT("Put something of theirs on the table too, or give yours freely.");
	if (!QRTrade::Fair(Yours, Theirs)) return FString::Printf(TEXT("Not for that. They want %d more on your side."), Theirs - Yours);
	if (Goods->Items.Num() + Table.Num() >= Goods->MaxSlots) return TEXT("Their stall is full today. Come back tomorrow.");

	// Yours first: it makes room in the pack.
	for (const FQRTradeLine& L : Table)
	{
		if (!L.bTheirs) Pack->TransferStackTo(Goods, QRCampShelf::Stack(Pack, L.Item), L.Count);
	}
	bool bOver = false;
	const FVector Feet = Player->GetActorLocation() + Player->GetActorForwardVector() * 70.0f;
	for (const FQRTradeLine& L : Table)
	{
		UQRItemInstance* Item = L.bTheirs ? QRCampShelf::Stack(Goods, L.Item) : nullptr;
		if (!Item) continue;
		const FName Id = Item->Definition->ItemId;
		const int32 Left = L.Count - Goods->TransferStackTo(Pack, Item, L.Count);
		if (Left <= 0) continue;
		// No room: it lies at the player's feet, with its wear and its water.
		if (AQRWorldItem* Drop = UQRArrowEffects::DropOnGround(GetWorld(), Id, Left, Feet, Player))
		{
			Drop->CaptureInstanceState(Item);
			Goods->ConsumeInstance(Item, Left);
			bOver = true;
		}
	}
	Table.Reset();
	SettleSpoils();
	NoteContact();
	++Dealings;
	const float Won = QRTrade::TradeTrust(Yours, TradeToday);
	TradeToday += Won;
	ChangeTrust(Won);
	if (UQRCampLife* Life = Won > 0.0f ? UQRCampLife::Get(this) : nullptr) Life->Deed(QRCreed::EDeed::Traded);
	bDone = true;
	return bOver ? TEXT("Done. Your pack is full, so the rest lies at your feet.") : TEXT("Done.");
}


FString AQRFactionCamp::TakeGift(AQRCharacter* Player, TArray<FQRTradeLine>& Table, bool& bDone)
{
	if (!Sim || Table.IsEmpty()) return TEXT("Put on the table what you want to give them.");
	UQRInventoryComponent* Pack = Player->Inventory;
	for (const FQRTradeLine& L : Table)
	{
		if (L.bTheirs) return TEXT("Put theirs back first, if this is a gift.");
		float PersonDays = 0.0f;
		const UQRItemInstance* Item = QRCampShelf::Stack(Pack, L.Item);
		if (HelpFrom(Item, L.Count, PersonDays) < QRCamp::Stores) continue;
		return Item && Item->Definition->LiquidCapacityML > 0
			? TEXT("There is no clean water in that. Filter it or boil it first.")
			: TEXT("Food, clean water and medicine are what they need. Keep the rest.");
	}

	const int32 People = Sim->State.Population;
	float Won = 0.0f, Landed = 0.0f;
	for (const FQRTradeLine& L : Table)
	{
		UQRItemInstance* Item = QRCampShelf::Stack(Pack, L.Item);
		float PersonDays = 0.0f;
		const int32 To = HelpFrom(Item, L.Count, PersonDays);
		if (To >= QRCamp::Stores) continue;
		const float Before = Sim->StoredDays(To);
		if (Before >= QRCamp::CapDays - 0.05f) continue;   // no room for it: it stays yours
		Sim->AddToStore(To, PersonDays);
		const float After = Sim->StoredDays(To);
		Won    += QRCamp::AidTrust(Before * People, After * People, People, AidToday + Won);
		Landed += After - Before;
		if (Item->Definition->LiquidCapacityML > 0)
		{
			// The water is poured into their butt; the canteen stays yours.
			Item->LiquidML    = 0;
			Item->bLiquidSafe = false;
			Pack->OnInventoryChanged.Broadcast();
		}
		else Pack->ConsumeInstance(Item, L.Count);
	}
	Table.Reset();
	NoteStores();
	if (Landed <= 0.0f) return TEXT("Their stores are full of that. They thank you, and you keep it.");
	NoteContact();
	++Dealings;
	AidToday += Won;
	ChangeTrust(Won);
	bDone = true;
	return Won > 0.0f ? TEXT("They needed that.")
		: TEXT("They thank you. Today it was more than they needed.");
}
