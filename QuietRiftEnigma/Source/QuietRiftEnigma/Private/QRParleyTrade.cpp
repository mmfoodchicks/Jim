#include "QRParleyWidget.h"
#include "QRFieldMenu.h"
#include "QRCampEnvoy.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRFactionCamp.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRCaptive.h"
#include "QRRefugee.h"
#include "QRTradeRules.h"
#include "QRUISound.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Input/Events.h"

// The trade page of the parley panel: your pack, their goods, and what lies
// on the table between. It only shows; every click is an order to the host.

namespace QRParleyTable
{
	static const TCHAR* const Hint = TEXT("Click to put one on the table, Shift for five. Your side has to be worth as much as theirs.");
	static const TCHAR* const GiftHint = TEXT("They do not trade with strangers yet. Food, clean water and medicine they need will win them over.");

	static const UQRItemInstance* Stack(const UQRInventoryComponent* Inv, const FGuid& Id)
	{
		if (!Inv) return nullptr;
		for (const auto& Entry : Inv->Items)
		{
			if (Entry && Entry->IsValid() && Entry->InstanceGuid == Id) return Entry.Get();
		}
		return nullptr;
	}

	static FString Name(const UQRItemInstance* Item, int32 Count)
	{
		FString Out = Item->GetShownName();   // "Rough Pistol Rounds"
		if (Count > 1) Out += FString::Printf(TEXT("    x %d"), Count);
		if (Item->Definition->LiquidCapacityML > 0 && Item->LiquidML > 0)
		{
			Out += FString::Printf(TEXT("    %d mL %s"), Item->LiquidML, Item->bLiquidSafe ? TEXT("clean") : TEXT("raw"));
		}
		if (Item->Definition->MaxDurability > 0.0f && Item->Durability >= 0.0f && Item->Durability < Item->Definition->MaxDurability)
		{
			Out += FString::Printf(TEXT("    %d %%"), FMath::RoundToInt(100.0f * Item->Durability / Item->Definition->MaxDurability));
		}
		return Out;
	}

	static const TCHAR* StoreWord(int32 What)
	{
		return What == QRCamp::Food ? TEXT("food") : What == QRCamp::Water ? TEXT("water") : TEXT("medicine");
	}
}


void UQRParleyButton::Press()
{
	if (UQRParleyWidget* Page = Panel.Get()) Page->Order(Action, Item);
}


void UQRParleyWidget::BuildTrade(UCanvasPanel* Canvas)
{
	UBorder* Panel = QRFieldUI::Sheet(WidgetTree, Canvas, 1080, 700, HAlign_Center, 20);
	TradeSheet = Panel->GetParent();
	TradeSheet->SetVisibility(ESlateVisibility::Collapsed);
	UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Body);
	QRFieldMenu::Wrap(WidgetTree, Body, TEXT("AT THE GATE    /    TRADE AND GIFTS"), 11, QRFieldUI::Ice, 3, 145);
	TradeTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(TradeTitle, 20, QRFieldUI::Paper, 30);
	Body->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree, TradeTitle))->SetPadding(FMargin(0, 0, 0, 4));
	StoresText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 12, QRFieldUI::Soft, 10);

	UHorizontalBox* Lists = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Body->AddChildToVerticalBox(Lists)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PackRows  = TradeColumn(Lists, TEXT("YOUR PACK"));
	ShelfRows = TradeColumn(Lists, TEXT("THEIR GOODS"));

	Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree, QRFieldUI::Action, 1))->SetPadding(FMargin(0, 8, 0, 8));
	UHorizontalBox* Between = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Height->SetHeightOverride(150);
	Height->SetContent(Between);
	Body->AddChildToVerticalBox(Height);
	GiveRows = TradeColumn(Between, TEXT("ON THE TABLE    /    FROM YOU"));
	GetRows  = TradeColumn(Between, TEXT("ON THE TABLE    /    FROM THEM"));

	SumText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 14, QRFieldUI::Paper, 2);
	CastChecked<UVerticalBoxSlot>(SumText->Slot)->SetPadding(FMargin(0, 8, 0, 2));
	NoteText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 13, QRFieldUI::Dawn, 8);

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Body->AddChildToVerticalBox(Buttons);
	DealButton = QRFieldMenu::Control(WidgetTree, Buttons, TEXT("Make the deal"), QRFieldUI::Action);
	DealButton->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleDeal);
	GiftButton = QRFieldMenu::Control(WidgetTree, Buttons, TEXT("Give it freely"), QRFieldUI::Action);
	GiftButton->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleGift);
	QRFieldMenu::Control(WidgetTree, Buttons, TEXT("Clear the table"), QRFieldUI::Well)
		->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleClear);
	QRFieldMenu::Control(WidgetTree, Buttons, TEXT("Back    /    F"), QRFieldUI::Well)
		->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleBack);
}


UVerticalBox* UQRParleyWidget::TradeColumn(UHorizontalBox* Into, const FString& Caption)
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBoxSlot* Cell = Into->AddChildToHorizontalBox(Column);
	Cell->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Cell->SetPadding(FMargin(6, 0));
	QRFieldUI::Line(WidgetTree, Column, Caption, 11, QRFieldUI::Ice, 90, 5);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Column->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Scroll->AddChild(Rows);
	return Rows;
}


void UQRParleyWidget::TradeWords(UVerticalBox* Into, const FString& Words)
{
	QRFieldMenu::Wrap(WidgetTree, Into, Words, 13, QRFieldUI::Soft, 4);
}


void UQRParleyWidget::TradeRow(UVerticalBox* Into, const FString& Left, const FString& Right, int32 OneAction, const FGuid& Item)
{
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Into->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 0, 0, 3));
	auto AddButton = [&](int32 Action, bool bFill) -> UQRParleyButton*
	{
		UQRParleyButton* B = WidgetTree->ConstructWidget<UQRParleyButton>(UQRParleyButton::StaticClass());
		B->Panel  = this;
		B->Action = Action;
		B->Item   = Item;
		B->OnClicked.AddDynamic(B, &UQRParleyButton::Press);
		QRFieldUI::Style(B, QRFieldUI::Well, 10, 5);
		UHorizontalBoxSlot* Cell = Line->AddChildToHorizontalBox(B);
		Cell->SetSize(FSlateChildSize(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic));
		Cell->SetPadding(FMargin(0, 0, 3, 0));
		return B;
	};

	UQRParleyButton* One = AddButton(OneAction, true);
	UHorizontalBox* Copy = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	CastChecked<UButtonSlot>(One->AddChild(Copy))->SetHorizontalAlignment(HAlign_Fill);
	UTextBlock* What = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(What, 13, QRFieldUI::Paper);
	What->SetText(FText::FromString(Left));
	Copy->AddChildToHorizontalBox(QRFieldUI::FitLine(WidgetTree, What))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UTextBlock* Price = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(Price, 12, QRFieldUI::Soft);
	Price->SetText(FText::FromString(Right));
	UHorizontalBoxSlot* PriceCell = Copy->AddChildToHorizontalBox(Price);
	PriceCell->SetVerticalAlignment(VAlign_Center);
	PriceCell->SetPadding(FMargin(10, 0, 0, 0));

	// The whole stack: the order after "one" and "five".
	QRFieldMenu::Caption(WidgetTree, AddButton(OneAction + 2, false), TEXT("All"), 12);
}


// Everything the rows show, as one number.
uint32 UQRParleyWidget::TradeState() const
{
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const AQRFactionCamp* Theirs = Camp();
	const UQRColonyRelayComponent* Wire = Relay.Get();
	if (!Me || !Theirs || !Wire) return 1;
	uint32 State = HashCombine(static_cast<uint32>(Theirs->Stance()) + 2u, static_cast<uint32>(Theirs->Larder));
	for (const UQRInventoryComponent* Inv : { Me->Inventory.Get(), Theirs->Goods.Get() })
	{
		if (!Inv) continue;
		State = HashCombine(State, static_cast<uint32>(Inv->Items.Num()));
		for (const auto& Entry : Inv->Items)
		{
			if (!Entry || !Entry->IsValid()) continue;
			State = HashCombine(State, GetTypeHash(Entry->InstanceGuid));
			State = HashCombine(State, static_cast<uint32>(Entry->Quantity * 4096 + Entry->LiquidML * 2 + (Entry->bLiquidSafe ? 1 : 0)));
			State = HashCombine(State, static_cast<uint32>(FMath::FloorToInt(Entry->SpoilProgress * 20.0f)));
		}
	}
	for (const FQRTradeLine& L : Wire->Table)
	{
		State = HashCombine(HashCombine(State, GetTypeHash(L.Item)), static_cast<uint32>(L.Count * 2 + (L.bTheirs ? 1 : 0)));
	}
	return State;
}


void UQRParleyWidget::RefreshTrade(bool bForce)
{
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const AQRFactionCamp* Theirs = Camp();
	const UQRColonyRelayComponent* Wire = Relay.Get();
	if (!Me || !Me->Inventory || !Theirs || !Theirs->Goods || !Wire || !PackRows) return;
	const uint32 State = TradeState();
	if (!bForce && State == ShownState) return;
	ShownState = State;

	const bool bTrade = Theirs->OnGoodTerms();
	const int32 People = FMath::Max(1, QRCamp::PeopleIn(Theirs->Larder));
	TradeTitle->SetText(FText::FromString(Theirs->Title()));
	StoresText->SetText(FText::FromString(FString::Printf(
		TEXT("%s    Trust %d.    %d people    •    food for %d day(s)    •    water for %d    •    medicine for %d.    %s"),
		*StandingWord(Theirs->Stance()), FMath::RoundToInt(Theirs->Trust()), People,
		QRCamp::DaysIn(Theirs->Larder, QRCamp::Food), QRCamp::DaysIn(Theirs->Larder, QRCamp::Water),
		QRCamp::DaysIn(Theirs->Larder, QRCamp::Medicine), *NeedsLine(Theirs->Larder))));

	for (UVerticalBox* Rows : { PackRows.Get(), ShelfRows.Get(), GiveRows.Get(), GetRows.Get() }) Rows->ClearChildren();
	auto OnTable = [Wire](const FGuid& Id) -> int32
	{
		for (const FQRTradeLine& L : Wire->Table) if (L.Item == Id) return L.Count;
		return 0;
	};

	// ── What you have that they would take ──
	int32 Shown = 0;
	for (const auto& Entry : Me->Inventory->Items)
	{
		const UQRItemInstance* Item = Entry.Get();
		if (!Item || !Item->IsValid()) continue;
		float Each = 0.0f;
		const int32 Helps = AQRFactionCamp::HelpFrom(Item, 1, Each);
		const int32 Price = bTrade ? Theirs->PriceOf(Item, false) : 0;
		const int32 Left  = Item->Quantity - OnTable(Item->InstanceGuid);
		if ((Price <= 0 && Helps >= QRCamp::Stores) || Left <= 0) continue;
		FString Right = Price > 0 ? FString::Printf(TEXT("worth %d"), Price) : FString();
		if (Helps < QRCamp::Stores) Right += (Right.IsEmpty() ? TEXT("") : TEXT("   •   ")) + FString(QRParleyTable::StoreWord(Helps));
		TradeRow(PackRows, QRParleyTable::Name(Item, Left), Right, QRParley::PutOne, Item->InstanceGuid);
		++Shown;
	}
	if (!Shown) TradeWords(PackRows, bTrade ? TEXT("Nothing in your pack that they could use. What you hold or wear is not shown.")
		: TEXT("No food, clean water or medicine in your pack."));

	// ── What they have out today ──
	Shown = 0;
	if (bTrade)
	{
		for (const auto& Entry : Theirs->Goods->Items)
		{
			const UQRItemInstance* Item = Entry.Get();
			const int32 Left = Item && Item->IsValid() ? Item->Quantity - OnTable(Item->InstanceGuid) : 0;
			if (Left <= 0) continue;
			TradeRow(ShelfRows, QRParleyTable::Name(Item, Left), FString::Printf(TEXT("they ask %d"), Theirs->PriceOf(Item, true)),
				QRParley::PutOne, Item->InstanceGuid);
			++Shown;
		}
	}
	if (!bTrade) TradeWords(ShelfRows, TEXT("They keep their goods covered. A camp trades once it trusts you."));
	else if (!Shown) TradeWords(ShelfRows, TEXT("Nothing left today. They put out more in the morning."));

	// ── The table ──
	int32 Yours = 0, TheirSum = 0;
	float Days[QRCamp::Stores] = {};
	bool bAllHelp = true;
	for (const FQRTradeLine& L : Wire->Table)
	{
		const UQRItemInstance* Item = QRParleyTable::Stack(L.bTheirs ? Theirs->Goods.Get() : Me->Inventory.Get(), L.Item);
		if (!Item) continue;
		const int32 Price = L.Count * Theirs->PriceOf(Item, L.bTheirs);
		(L.bTheirs ? TheirSum : Yours) += Price;
		float PersonDays = 0.0f;
		const int32 Helps = AQRFactionCamp::HelpFrom(Item, L.Count, PersonDays);
		if (L.bTheirs || Helps >= QRCamp::Stores) bAllHelp = false;
		else Days[Helps] += PersonDays;
		TradeRow(L.bTheirs ? GetRows : GiveRows, QRParleyTable::Name(Item, L.Count),
			bTrade ? FString::Printf(TEXT("%d"), Price) : FString(), QRParley::BackOne, L.Item);
	}
	const bool bEmpty = Wire->Table.IsEmpty();
	bAllHelp &= !bEmpty;
	FString Sum = TEXT("The table is empty.");
	if (!bEmpty)
	{
		Sum = bTrade ? FString::Printf(TEXT("Yours is worth %d, theirs %d."), Yours, TheirSum) : FString(TEXT("A gift."));
		if (bTrade && TheirSum > 0) Sum += QRTrade::Fair(Yours, TheirSum) ? TEXT("    They would take that.")
			: *FString::Printf(TEXT("    They want %d more from you."), TheirSum - Yours);
		if (bAllHelp)
		{
			TArray<FString> Lines;
			for (int32 What = 0; What < QRCamp::Stores; ++What)
			{
				if (Days[What] > 0.0f) Lines.Add(FString::Printf(TEXT("%s for %.1f day(s)"),
					QRParleyTable::StoreWord(What), Days[What] / static_cast<float>(People)));
			}
			Sum += FString::Printf(TEXT("    Given freely it brings the whole camp %s."), *FString::Join(Lines, TEXT(", ")));
		}
	}
	SumText->SetText(FText::FromString(Sum));
	DealButton->SetIsEnabled(bTrade && QRTrade::Fair(Yours, TheirSum));
	GiftButton->SetIsEnabled(bAllHelp);
}


void UQRParleyWidget::ShowTrade(bool bShow)
{
	if (!TalkSheet || !TradeSheet) return;
	bTrading = bShow;
	TalkSheet->SetVisibility(bShow ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	TradeSheet->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow) return;
	const AQRFactionCamp* Theirs = Camp();
	NoteText->SetText(FText::FromString(Theirs && Theirs->OnGoodTerms() ? QRParleyTable::Hint : QRParleyTable::GiftHint));
	RefreshTrade(true);
}


FReply UQRParleyWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Mouse)
{
	bByFives = Mouse.IsShiftDown();
	return Super::NativeOnPreviewMouseButtonDown(Geometry, Mouse);
}


void UQRParleyWidget::Order(int32 Action, const FGuid& Item)
{
	AQRNPCActor* Who = Envoy.Get();
	if (!Who) Who = Newcomer.Get();
	if (!Who) Who = Captive.Get();
	UQRColonyRelayComponent* Wire = Relay.Get();
	if (!Who || !Wire) { Close(); return; }
	const bool bFive = bByFives && (Action == QRParley::PutOne || Action == QRParley::BackOne);
	Wire->Server_Order(Who, static_cast<uint8>(bFive ? Action + 1 : Action), nullptr, Item, NAME_None);
}


void UQRParleyWidget::HandleTrade()
{
	ShowTrade(true);
	// Whatever was left lying there last time.
	Order(QRParley::ClearTable, FGuid());
}

void UQRParleyWidget::HandleDeal()  { Order(QRParley::Deal, FGuid()); }
void UQRParleyWidget::HandleGift()  { Order(QRParley::Gift, FGuid()); }
void UQRParleyWidget::HandleClear() { Order(QRParley::ClearTable, FGuid()); }

void UQRParleyWidget::HandleBack()
{
	QRUISound::PlayClick(this);
	ShowTrade(false);
}
