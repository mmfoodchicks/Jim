#include "QRCodexWidget.h"
#include "QRFieldBrowser.h"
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
		auto* Body = QRFieldBrowser::Panel(WidgetTree,Canvas,TEXT("CODEX    /    FIELD JOURNAL"));
		Search = QRFieldMenu::SearchBox(WidgetTree,Body,TEXT("Search by name, category or discovery stage"));
		Search->OnTextChanged.AddDynamic(this,&UQRCodexWidget::HandleSearch);
		ProgressText = QRFieldUI::Line(WidgetTree,Body,TEXT(""),12,QRFieldUI::Dawn);
		auto* Row = QRFieldBrowser::Split(WidgetTree,Body);
		CategoryColumn = QRFieldBrowser::Page(WidgetTree,QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,2)));
		EntryList = QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,4));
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
	CurrentCategory = Category;
	RefreshJournal();
}

void UQRCodexWidget::RefreshJournal()
{
	RefreshCategories();
	RefreshEntryList();
}

void UQRCodexWidget::RefreshCategories()
{
	if (!CategoryColumn || !Codex) return;
	CategoryColumn->ClearChildren();
	TArray<FName> Categories = {NAME_None,TEXT("Fauna"),TEXT("Flora"),TEXT("Item"),
		TEXT("POI"),TEXT("Biome"),TEXT("Remnant")};
	for (FName Cat : Codex->GetKnownCategories()) Categories.AddUnique(Cat);
	for (FName Cat : Categories)
	{
		auto* B = WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
		B->Category = Cat;
		B->Owner = this;
		QRFieldUI::Style(B,Cat==CurrentCategory ? QRFieldUI::Action : QRFieldUI::Well,10,10);
		const FString Label = Cat.IsNone() ? FString(TEXT("All entries")) : Cat.ToString();
		QRFieldMenu::Wrap(WidgetTree,QRFieldMenu::Card(WidgetTree,B),Label,14,QRFieldUI::Paper);
		CategoryColumn->AddChildToVerticalBox(B)->SetPadding(FMargin(0,0,0,5));
	}
}

void UQRCodexWidget::RefreshEntryList()
{
	if (!EntryList || !Codex || !ProgressText) return;
	TArray<FQRCodexEntry> Entries;
	if (CurrentCategory.IsNone())
	{
		for (FName Cat : Codex->GetKnownCategories()) Entries.Append(Codex->GetEntriesByCategory(Cat));
	}
	else Entries = Codex->GetEntriesByCategory(CurrentCategory);

	using QRJournal::Title;
	using QRJournal::Stage;
	Entries.RemoveAll([this](const FQRCodexEntry& E)
	{
		return E.Id.IsNone() || (!Query.IsEmpty() && !Title(E).Contains(Query) &&
			!E.Category.ToString().Contains(Query) && !FString(Stage(E.State)).Contains(Query));
	});
	Entries.Sort([](const FQRCodexEntry& A,const FQRCodexEntry& B)
	{
		return QRJournal::Title(A)<QRJournal::Title(B);
	});
	if (!Entries.ContainsByPredicate([this](const FQRCodexEntry& E){return E.Id==SelectedId;}))
		SelectedId = Entries.IsEmpty() ? NAME_None : Entries[0].Id;

	EntryList->ClearChildren();
	EntryList->ScrollToStart();
	int32 Complete = 0;
	for (const auto& E : Entries)
	{
		if (E.State>=EQRCodexDiscoveryState::Known) ++Complete;
		auto* B = WidgetTree->ConstructWidget<UQRCodexCategoryButton>(UQRCodexCategoryButton::StaticClass());
		B->EntryId = E.Id;
		B->Owner = this;
		QRFieldUI::Style(B,E.Id==SelectedId ? QRFieldUI::Action : QRFieldUI::Well);
		auto* Card = QRFieldMenu::Card(WidgetTree,B);
		QRFieldMenu::Wrap(WidgetTree,Card,Title(E),15,QRFieldUI::Paper,3);
		QRFieldMenu::Wrap(WidgetTree,Card,E.Category.ToString()+TEXT("    /    ")+Stage(E.State),
			11,E.State>=EQRCodexDiscoveryState::Known ? QRFieldUI::Dawn : QRFieldUI::Ice);
		EntryList->AddChild(B);
	}
	ProgressText->SetText(FText::FromString(FString::Printf(TEXT("%d shown    /    %d researched or mastered"),Entries.Num(),Complete)));
	ShowDetail();
}

void UQRCodexWidget::OpenStudy(FName Id)
{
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
		QRFieldMenu::Wrap(WidgetTree,Body,Query.IsEmpty()
			? TEXT("Explore to fill your journal. Aim at an animal or its remains within 35 m and hold V to study it.")
			: TEXT("No matching records. Try All entries or press Esc to clear the search."),14,QRFieldUI::Soft);
		return;
	}
	const auto E = Codex->GetEntry(SelectedId);
	QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Stage(E.State),12,QRFieldUI::Dawn,6,90);
	QRFieldMenu::Wrap(WidgetTree,Body,QRJournal::Title(E),21,QRFieldUI::Paper,12);
	if (E.State==EQRCodexDiscoveryState::Undiscovered) return;
	Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
	QRFieldMenu::Wrap(WidgetTree,Body,FString::Printf(TEXT("Records    /    %d"),E.SeenCount),13,QRFieldUI::Soft,6);
	if (E.FirstSeen.GetTicks()>0)
		QRFieldMenu::Wrap(WidgetTree,Body,FString(TEXT("First logged    /    "))+E.FirstSeen.ToString(TEXT("%Y-%m-%d %H:%M UTC")),12,QRFieldUI::Soft,12);
	FText Copy = E.Description;
	if (E.Category==TEXT("Item") && E.State>=EQRCodexDiscoveryState::Sampled)
	{
		if (auto* Def = UQRItemDefinition::FindById(E.Id))
		{
			QRFieldBrowser::Item(WidgetTree,Body,Def);
			if (Copy.IsEmpty()) Copy = Def->Description;
		}
	}
	if (E.State>=EQRCodexDiscoveryState::Known && !Copy.IsEmpty())
		QRFieldMenu::Wrap(WidgetTree,Body,Copy.ToString(),14,QRFieldUI::Paper);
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
