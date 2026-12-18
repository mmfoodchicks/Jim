#include "QRCodexWidget.h"
#include "QRFieldBrowser.h"
#include "Components/WrapBox.h"
#include "Components/EditableTextBox.h"
#include "QRCodexSubsystem.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"


// ─── Category button ──────────────────────────────────────────────

UQRCodexCategoryButton::UQRCodexCategoryButton()
{
	OnClicked.AddDynamic(this, &UQRCodexCategoryButton::HandleClicked);
}

void UQRCodexCategoryButton::HandleClicked()
{
	QRUISound::PlayClick(this);
	if (!Owner.IsValid()) return;
	if (EntryId.IsNone()) Owner->SetCategory(Category);
	else Owner->SelectEntry(EntryId);
}


// ─── Main widget ──────────────────────────────────────────────────

UQRCodexWidget::UQRCodexWidget(const FObjectInitializer& OI) : Super(OI)
{
	SetIsFocusable(true);
}


namespace QRJournal
{
	using State = EQRCodexDiscoveryState;
	const TCHAR* Stage(State Value)
	{
		switch (Value)
		{
		case State::Observed: return TEXT("Observed");
		case State::Sampled: return TEXT("Sampled");
		case State::Pending: return TEXT("Pending research");
		case State::Known: return TEXT("Researched");
		case State::Mastered: return TEXT("Mastered");
		default: return TEXT("Unknown");
		}
	}

	// Local reference pages never enter saves, research or mission counters.
	struct FGuide { FName Id; const TCHAR* Heading; const TCHAR* Note; const TCHAR* Art; };
	const FGuide Guides[] = {
		{TEXT("QRGuide_Tools"),TEXT("First cutting edge"),TEXT("Look for loose stone on open ground. Press B to check the stone flake recipe. A flake gives you a cutting edge for gathering bark and fiber. Keep a branch for your next tool."),TEXT("TOL_STONE_FLAKE")},
		{TEXT("QRGuide_Fiber"),TEXT("Gathering fiber"),TEXT("Look low around the landing site for ferns and fiber grass. Move close, aim at the plant and press F when prompted. Check hand crafting for bindings before spending your last fiber."),TEXT("MAT_FIBER_BUNDLE")},
		{TEXT("QRGuide_Study"),TEXT("Reading wildlife"),TEXT("Stay within 35 m and hold V while aiming at an animal or its remains. Keep your distance from young animals and watch the adults. Open Fauna to revisit the evidence."),nullptr},
		{TEXT("QRGuide_Water"),TEXT("Checking drinking water"),TEXT("Select your canteen and check the label on the belt. Safe and Unsafe describe the contents. Empty means you need a refill. Check again after filling from a new source."),nullptr},
		{TEXT("QRGuide_Wear"),TEXT("Tool condition"),TEXT("The strip below a tool shows its remaining condition. Red means 20% or less. Check the inventory tooltip for exact wear before leaving camp."),TEXT("TOL_STONE_PICK")}
	};

	const FGuide* Guide(FName Id)
	{
		for (const auto& Page : Guides) if (Page.Id==Id) return &Page;
		return nullptr;
	}

	FName Section(FName Cat)
	{
		if (Cat==TEXT("Remnants")) return TEXT("Remnant");
		if (Cat==TEXT("Final Clan") || Cat==TEXT("Final_Clan")) return TEXT("FinalClan");
		return Cat;
	}

	FString Label(FName Cat)
	{
		if (Cat.IsNone()) return TEXT("All");
		if (Cat==TEXT("Item")) return TEXT("Materials & gear");
		if (Cat==TEXT("Biome")) return TEXT("Biomes");
		if (Cat==TEXT("POI")) return TEXT("Places");
		if (Cat==TEXT("Remnant")) return TEXT("Remnants");
		if (Cat==TEXT("FinalClan")) return TEXT("Final Clan");
		return Cat.ToString();
	}

	TArray<FQRCodexEntry> Visible(UQRCodexSubsystem* Book)
	{
		TArray<FQRCodexEntry> Result;
		for (const auto& Page : Guides)
		{
			FQRCodexEntry E;
			E.Id=Page.Id;
			E.Category=TEXT("Survival");
			E.DisplayName=FText::FromString(Page.Heading);
			E.State=State::Known;
			Result.Add(E);
		}
		for (FName Cat : Book->GetKnownCategories())
		{
			if (Cat.IsNone()) continue;
			for (auto& E : Book->GetEntriesByCategory(Cat))
			{
				if (E.Id.IsNone() || E.State==State::Undiscovered || Guide(E.Id)) continue;
				E.Category=Section(Cat);
				Result.Add(MoveTemp(E));
			}
		}
		return Result;
	}

	FString Title(const FQRCodexEntry& E)
	{
		if (E.State==State::Undiscovered) return TEXT("Unidentified");
		return E.DisplayName.IsEmpty() ? E.Id.ToString() : E.DisplayName.ToString();
	}
}

TSharedRef<SWidget> UQRCodexWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		auto* Body = QRFieldBrowser::Panel(WidgetTree,Canvas,TEXT("FIELD JOURNAL"));
		CategoryTabs = WidgetTree->ConstructWidget<UWrapBox>(UWrapBox::StaticClass());
		CategoryTabs->SetInnerSlotPadding(FVector2D(5,5));
		Body->AddChildToVerticalBox(CategoryTabs)->SetPadding(FMargin(0,0,0,10));
		Search = QRFieldMenu::SearchBox(WidgetTree,Body,TEXT("Search records, guide text or discovery stage"));
		Search->OnTextChanged.AddDynamic(this,&UQRCodexWidget::HandleSearch);
		ProgressText = QRFieldUI::Line(WidgetTree,Body,TEXT(""),12,QRFieldUI::Dawn);
		auto* Row = QRFieldBrowser::Split(WidgetTree,Body);
		EntryList = QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,3));
		Detail = QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,4));
		QRFieldUI::MenuAction(WidgetTree,Body,TEXT("Close journal    /    Esc                  Hold V in the field to study wildlife"))->OnClicked.AddDynamic(this,&UQRCodexWidget::HandleClose);
	}
	return Super::RebuildWidget();
}

void UQRCodexWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (GetWorld()) Codex = GetWorld()->GetSubsystem<UQRCodexSubsystem>();
	if (Codex) Codex->OnEntryUpdated.AddUniqueDynamic(this,&UQRCodexWidget::HandleDiscovery);
	RefreshJournal();
}

void UQRCodexWidget::NativeDestruct()
{
	if (Codex) Codex->OnEntryUpdated.RemoveDynamic(this,&UQRCodexWidget::HandleDiscovery);
	Codex = nullptr;
	Super::NativeDestruct();
}

void UQRCodexWidget::HandleDiscovery(FName, EQRCodexDiscoveryState)
{
	RefreshJournal();
}

void UQRCodexWidget::HandleSearch(const FText& Text)
{
	Query = Text.ToString().TrimStartAndEnd();
	RefreshEntryList();
}

void UQRCodexWidget::SetCategory(FName Category)
{
	CurrentCategory = QRJournal::Section(Category);
	RefreshJournal();
}

void UQRCodexWidget::RefreshJournal()
{
	RefreshCategories();
	RefreshEntryList();
}

void UQRCodexWidget::RefreshCategories()
{
	if (!CategoryTabs || !Codex) return;
	CategoryTabs->ClearChildren();
	TArray<FName> Categories = {NAME_None,TEXT("Flora"),TEXT("Fauna"),TEXT("Survival"),
		TEXT("Item"),TEXT("Biome"),TEXT("POI")};
	const auto Records = QRJournal::Visible(Codex);
	TMap<FName,int32> Counts;
	for (const auto& E : Records)
	{
		Categories.AddUnique(E.Category);
		++Counts.FindOrAdd(E.Category);
	}
	if (!Categories.Contains(CurrentCategory)) CurrentCategory=NAME_None;
	for (FName Cat : Categories)
	{
		auto* B = WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
		B->Category = Cat;
		B->Owner = this;
		const bool bCurrent = Cat==CurrentCategory;
		QRFieldUI::Style(B,bCurrent ? QRFieldUI::Action : QRFieldUI::Well,10,6);
		const int32 Total = Cat.IsNone() ? Records.Num() : Counts.FindRef(Cat);
		auto* Tab = QRFieldMenu::Card(WidgetTree,B);
		QRFieldUI::Line(WidgetTree,Tab,QRJournal::Label(Cat)+FString::Printf(TEXT("   %d"),Total),
			12,bCurrent ? QRFieldUI::Dawn : QRFieldUI::Paper);
		Tab->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,bCurrent ? QRFieldUI::Dawn : QRFieldUI::Well,2));
		CategoryTabs->AddChild(B);
	}
}

void UQRCodexWidget::RefreshEntryList()
{
	if (!EntryList || !Codex || !ProgressText) return;
	auto Entries = QRJournal::Visible(Codex);
	using QRJournal::Title;
	using QRJournal::Stage;
	Entries.RemoveAll([this](const FQRCodexEntry& E)
	{
		if (!CurrentCategory.IsNone() && E.Category!=CurrentCategory) return true;
		if (Query.IsEmpty() || Title(E).Contains(Query) || QRJournal::Label(E.Category).Contains(Query)) return false;
		if (const auto* Page=QRJournal::Guide(E.Id))
			return !FString(Page->Note).Contains(Query) && !FString(TEXT("Guide")).Contains(Query);
		if (E.State>=EQRCodexDiscoveryState::Known && E.Description.ToString().Contains(Query)) return false;
		return !FString(Stage(E.State)).Contains(Query);
	});
	Entries.Sort([](const FQRCodexEntry& A,const FQRCodexEntry& B)
	{
		return QRJournal::Title(A)<QRJournal::Title(B);
	});
	if (!Entries.ContainsByPredicate([this](const FQRCodexEntry& E){return E.Id==SelectedId;}))
		SelectedId = Entries.IsEmpty() ? NAME_None : Entries[0].Id;

	EntryList->ClearChildren();
	EntryList->ScrollToStart();
	int32 Complete = 0, GuideCount = 0;
	for (const auto& E : Entries)
	{
		const bool bGuide = QRJournal::Guide(E.Id)!=nullptr;
		if (bGuide) ++GuideCount;
		else if (E.State>=EQRCodexDiscoveryState::Known) ++Complete;
		auto* B = WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
		B->EntryId = E.Id;
		B->Owner = this;
		QRFieldUI::Style(B,E.Id==SelectedId ? QRFieldUI::Action : QRFieldUI::Well);
		auto* Card = QRFieldMenu::Card(WidgetTree,B);
		QRFieldMenu::Wrap(WidgetTree,Card,Title(E),15,QRFieldUI::Paper,3);
		QRFieldMenu::Wrap(WidgetTree,Card,QRJournal::Label(E.Category)+TEXT("    /    ")+(bGuide ? TEXT("Guide") : Stage(E.State)),
			11,E.State>=EQRCodexDiscoveryState::Known ? QRFieldUI::Dawn : QRFieldUI::Ice);
		EntryList->AddChild(B);
	}
	ProgressText->SetText(FText::FromString(FString::Printf(TEXT("%d discoveries    /    %d researched or mastered    /    %d guides"),Entries.Num()-GuideCount,Complete,GuideCount)));
	ShowDetail();
}

void UQRCodexWidget::OpenStudy(FName Id)
{
	if (Search) Search->SetText(FText::GetEmpty());
	Query.Reset();
	SetCategory(TEXT("Fauna"));
	SelectEntry(Id);
	if (!EntryList) return;
	for (int32 I=0; I<EntryList->GetChildrenCount(); ++I)
	{
		auto* B = Cast<UQRCodexCategoryButton>(EntryList->GetChildAt(I));
		if (B && B->EntryId==Id) EntryList->ScrollWidgetIntoView(B,false);
	}
}

void UQRCodexWidget::SelectEntry(FName Id)
{
	SelectedId = Id;
	if (!EntryList) return;
	for (int32 I=0; I<EntryList->GetChildrenCount(); ++I)
		if (auto* B = Cast<UQRCodexCategoryButton>(EntryList->GetChildAt(I)))
			QRFieldUI::Style(B,B->EntryId==Id ? QRFieldUI::Action : QRFieldUI::Well);
	ShowDetail();
}

void UQRCodexWidget::ShowDetail()
{
	if (!Detail || !Codex) return;
	auto* Body = QRFieldBrowser::Page(WidgetTree,Detail);
	if (SelectedId.IsNone())
	{
		if (Query.IsEmpty() && CurrentCategory!=TEXT("Fauna"))
		{
			QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Label(CurrentCategory),21,QRFieldUI::Paper,10);
			QRFieldMenu::Wrap(WidgetTree,Body,TEXT("No discoveries recorded here yet. Open Survival for field techniques."),14,QRFieldUI::Soft);
			return;
		}
		QRFieldMenu::Wrap(WidgetTree,Body,Query.IsEmpty()
			? TEXT("Explore to fill your journal. Aim at an animal or its remains within 35 m and hold V to study it.")
			: TEXT("No matching records. Try All entries or press Esc to clear the search."),14,QRFieldUI::Soft);
		return;
	}
	if (const auto* Page = QRJournal::Guide(SelectedId))
	{
		QRFieldMenu::Wrap(WidgetTree,Body,TEXT("SURVIVAL    /    FIELD GUIDE"),12,QRFieldUI::Dawn,6,90);
		QRFieldMenu::Wrap(WidgetTree,Body,Page->Heading,21,QRFieldUI::Paper,12);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		if (Page->Art)
			if (auto* Def = UQRItemDefinition::FindById(FName(Page->Art)))
				QRFieldBrowser::Item(WidgetTree,Body,Def);
		QRFieldMenu::Wrap(WidgetTree,Body,Page->Note,16,QRFieldUI::Paper,10);
		return;
	}
	const auto E = Codex->GetEntry(SelectedId);
	if (E.Id.IsNone() || E.State==EQRCodexDiscoveryState::Undiscovered) return;
	QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Label(QRJournal::Section(E.Category)).ToUpper()+TEXT("    /    ")+QRJournal::Stage(E.State),12,QRFieldUI::Dawn,6,90);
	QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Title(E),21,QRFieldUI::Paper,12);
	Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
	QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("Records    /    %d"),E.SeenCount),13,QRFieldUI::Soft,6);
	if (E.FirstSeen.GetTicks()>0)
		QRFieldMenu::Wrap(WidgetTree,Body,FString(TEXT("First logged    /    "))+E.FirstSeen.ToString(TEXT("%Y-%m-%d %H:%M UTC")),12,QRFieldUI::Soft,12);
	using Discovery = EQRCodexDiscoveryState;
	auto SectionHeading = [&](const TCHAR* Heading)
	{
		QRFieldMenu::Wrap(WidgetTree,Body,Heading,12,QRFieldUI::Ice,6,90);
	};
	if (E.State<Discovery::Known)
	{
		SectionHeading(TEXT("FIELD NOTES"));
		const TCHAR* Prompt = nullptr;
		if (E.State==Discovery::Pending) Prompt=TEXT("Research pending.");
		else if (E.Category==TEXT("Fauna")) Prompt=TEXT("Study a living specimen or its remains with V. Look for young nearby before approaching.");
		else if (E.Category==TEXT("Flora")) Prompt=TEXT("Where does it grow? Check the soil, canopy cover and distance from water.");
		else if (E.Category==TEXT("Biome")) Prompt=TEXT("Watch the transition at the edge. Which plants and animals cross it?");
		else if (E.Category==TEXT("POI")) Prompt=TEXT("Look for tracks, shelter and a safe route back.");
		else if (E.Category==TEXT("Item")) Prompt=TEXT("Check available recipes before using the last of this supply.");
		else if (QRJournal::Section(E.Category)==TEXT("Remnant")) Prompt=TEXT("Watch for changes in light or sound as you approach.");
		if (Prompt) QRFieldMenu::Wrap(WidgetTree,Body,Prompt,15,QRFieldUI::Paper,12);
		else QRFieldMenu::Wrap(WidgetTree,Body,TEXT("Contact logged. No further details confirmed."),15,QRFieldUI::Soft,12);
	}
	FText Copy = E.Description;
	if (E.Category==TEXT("Item") && E.State>=EQRCodexDiscoveryState::Sampled)
	{
		if (auto* Def = UQRItemDefinition::FindById(E.Id))
		{
			SectionHeading(TEXT("HANDLING"));
			QRFieldBrowser::Item(WidgetTree,Body,Def);
			if (Copy.IsEmpty()) Copy = Def->Description;
		}
	}
	if (E.State>=EQRCodexDiscoveryState::Known && !Copy.IsEmpty())
	{
		SectionHeading(E.Category==TEXT("Fauna") ? TEXT("FIELD STUDY") : TEXT("FINDINGS"));
		QRFieldMenu::Wrap(WidgetTree,Body,Copy.ToString(),15,QRFieldUI::Paper);
	}
}

void UQRCodexWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}

FReply UQRCodexWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat())
	{
		if (Search && !Search->GetText().IsEmpty())
		{
			Search->SetText(FText::GetEmpty());
			if (!Query.IsEmpty()) HandleSearch(FText::GetEmpty());
			SetKeyboardFocus();
		}
		else HandleClose();
	}
	return FReply::Handled();
}

FReply UQRCodexWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Do not forward clicks on empty panel space to gameplay.
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}
