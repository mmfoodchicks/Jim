#include "QRCreativeBrowserWidget.h"
#include "QRFieldBrowser.h"
#include "QRFieldPanels.h"
#include "QRItemInstance.h"
#include "QRGameState.h"
#include "InputCoreTypes.h"
#include "QRHotbarComponent.h"
#include "QRItemBrowserHelper.h"
#include "QRItemDefinition.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

// ── Payload buttons ─────────────────────────────────

UQRResultButton::UQRResultButton()
{
	OnClicked.AddDynamic(this, &UQRResultButton::HandleClicked);
}

void UQRResultButton::HandleClicked()
{
	QRUISound::PlayClick(this);
	OnResultRowClicked.Broadcast(CarriedDefinition);
}

UQRSlotAssignButton::UQRSlotAssignButton()
{
	OnClicked.AddDynamic(this, &UQRSlotAssignButton::HandleClicked);
}

void UQRSlotAssignButton::HandleClicked()
{
	OnSlotButtonClicked.Broadcast(SlotIndex);
}

// ── Browser widget ──────────────────────────────────

UQRCreativeBrowserWidget::UQRCreativeBrowserWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRCreativeBrowserWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		auto* Body = QRFieldBrowser::Panel(WidgetTree,Canvas,TEXT("CREATIVE    /    ITEM CATALOG"));
		SearchBox = QRFieldMenu::SearchBox(WidgetTree,Body,TEXT("Search by item name or ID"));
		SearchBox->OnTextChanged.AddDynamic(this,&UQRCreativeBrowserWidget::OnSearchChanged);
		auto* Row = QRFieldBrowser::Split(WidgetTree,Body);
		auto* Results = QRFieldBrowser::Pane(WidgetTree,Row,5);
		PageLabel = QRFieldUI::Line(WidgetTree,Results,TEXT(""),12,QRFieldUI::Dawn,15,7);
		ResultsScroll = QRFieldBrowser::Scroll(WidgetTree,Results);
		auto* Pages = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Results->AddChildToVerticalBox(Pages)->SetPadding(FMargin(0,6,0,0));
		PrevButton = QRFieldMenu::Control(WidgetTree,Pages,TEXT("Previous"),QRFieldUI::Well);
		PrevButton->OnClicked.AddDynamic(this,&UQRCreativeBrowserWidget::Earlier);
		NextButton = QRFieldMenu::Control(WidgetTree,Pages,TEXT("Next"),QRFieldUI::Well);
		NextButton->OnClicked.AddDynamic(this,&UQRCreativeBrowserWidget::Later);
		Detail = QRFieldBrowser::Scroll(WidgetTree,QRFieldBrowser::Pane(WidgetTree,Row,5));

		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
		StatusLabel = QRFieldUI::Line(WidgetTree,Body,TEXT(""),13,QRFieldUI::Ice,0,8);
		auto* Belt = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Body->AddChildToVerticalBox(Belt)->SetPadding(FMargin(0,0,0,9));
		Shortcuts.Reset();
		ShortcutNames.Reset();
		for (int32 I=0; I<UQRHotbarComponent::NumSlots; ++I)
		{
			auto* B = WidgetTree->ConstructWidget<UQRSlotAssignButton>(UQRSlotAssignButton::StaticClass());
			B->SlotIndex = I;
			B->OnSlotButtonClicked.AddDynamic(this,&UQRCreativeBrowserWidget::HandleSlotButtonClicked);
			QRFieldUI::Style(B,QRFieldUI::Well,6,6);
			auto* Card = QRFieldMenu::Card(WidgetTree,B);
			QRFieldUI::Line(WidgetTree,Card,FString::FromInt(I+1),12,QRFieldUI::Dawn);
			auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Label,12,QRFieldUI::Paper);
			Card->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree,Label));
			Shortcuts.Add(B);
			ShortcutNames.Add(Label);
			auto* Tile = Belt->AddChildToHorizontalBox(B);
			Tile->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Tile->SetPadding(FMargin(2,0));
		}
		QRFieldUI::MenuAction(WidgetTree,Body,TEXT("Close catalog    /    Tab"))->OnClicked.AddDynamic(this,&UQRCreativeBrowserWidget::Close);
	}
	return Super::RebuildWidget();
}

void UQRCreativeBrowserWidget::Bind(UQRHotbarComponent* InHotbar)
{
	if (Hotbar) Hotbar->OnSlotChanged.RemoveDynamic(this,&UQRCreativeBrowserWidget::HandleSlotUpdate);
	Hotbar = InHotbar;
	if (bOpen)
	{
		if (Hotbar) Hotbar->OnSlotChanged.AddUniqueDynamic(this,&UQRCreativeBrowserWidget::HandleSlotUpdate);
		RefreshStatus();
	}
}

void UQRCreativeBrowserWidget::Toggle()
{
	if (bOpen) Close(); else Open();
}

void UQRCreativeBrowserWidget::Open()
{
	if (!AQRGameState::IsCreativeMode(this)) return;
	bOpen = true;
	SetVisibility(ESlateVisibility::Visible);
	if (Hotbar) Hotbar->OnSlotChanged.AddUniqueDynamic(this,&UQRCreativeBrowserWidget::HandleSlotUpdate);
	if (AllDefs.IsEmpty())
	{
		auto Loaded = UQRItemBrowserHelper::GetAllItemDefinitions();
		Loaded.RemoveAll([](const UQRItemDefinition* Def){ return Def==nullptr; });
		Loaded.Sort([](const UQRItemDefinition& A,const UQRItemDefinition& B)
		{
			const FString Left = QRFieldBrowser::NameOf(&A), Right = QRFieldBrowser::NameOf(&B);
			return Left==Right ? A.ItemId.LexicalLess(B.ItemId) : Left<Right;
		});
		for (auto* Def : Loaded) AllDefs.Add(Def);
	}
	RebuildResultList();
	ApplyInputMode();
}

void UQRCreativeBrowserWidget::NativeDestruct()
{
	if (Hotbar) Hotbar->OnSlotChanged.RemoveDynamic(this,&UQRCreativeBrowserWidget::HandleSlotUpdate);
	bOpen = false;
	Super::NativeDestruct();
}

void UQRCreativeBrowserWidget::Close()
{
	if (Hotbar) Hotbar->OnSlotChanged.RemoveDynamic(this,&UQRCreativeBrowserWidget::HandleSlotUpdate);
	bOpen = false;
	SetVisibility(ESlateVisibility::Collapsed);
	ApplyInputMode();
}

void UQRCreativeBrowserWidget::ApplyInputMode()
{
	if (bOpen) QRUIInput::EnterUI(GetOwningPlayer(),this);
	else QRUIInput::ReturnToGame(GetOwningPlayer());
}

FReply UQRCreativeBrowserWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Tab && Key.GetKey()!=EKeys::Escape)
		return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat())
	{
		if (Key.GetKey()==EKeys::Escape && SearchBox && !SearchBox->GetText().IsEmpty())
		{
			SearchBox->SetText(FText::GetEmpty());
			if (!Query.IsEmpty()) OnSearchChanged(FText::GetEmpty());
			SetKeyboardFocus();
		}
		else Close();
	}
	return FReply::Handled();
}

void UQRCreativeBrowserWidget::OnSearchChanged(const FText& Text)
{
	Query = Text.ToString().TrimStartAndEnd();
	PageIndex = 0;
	RebuildResultList();
}

void UQRCreativeBrowserWidget::Earlier()
{
	--PageIndex;
	RebuildResultList();
}

void UQRCreativeBrowserWidget::Later()
{
	++PageIndex;
	RebuildResultList();
}

void UQRCreativeBrowserWidget::RebuildResultList()
{
	if (!ResultsScroll || !PageLabel) return;
	ResultsScroll->ClearChildren();
	ResultsScroll->ScrollToStart();
	Selected = nullptr;
	TArray<UQRItemDefinition*> Source;
	Source.Reserve(AllDefs.Num());
	for (UQRItemDefinition* Def : AllDefs) Source.Add(Def);
	const auto Filtered = UQRItemBrowserHelper::SearchItems(Source,Query);
	const auto Slice = QRFieldPanels::Results(Filtered.Num(),PageIndex);
	PageIndex = Slice.Index;
	PrevButton->SetIsEnabled(PageIndex>0);
	NextButton->SetIsEnabled(PageIndex+1<Slice.Pages);
	PageLabel->SetText(FText::FromString(Filtered.IsEmpty() ? FString(TEXT("No results")) :
		FString::Printf(TEXT("%d items    /    Page %d of %d"),Filtered.Num(),PageIndex+1,Slice.Pages)));
	for (int32 I=Slice.First; I<Slice.End; ++I)
	{
		auto* Def = Filtered[I];
		auto* B = WidgetTree->ConstructWidget<UQRResultButton>(UQRResultButton::StaticClass(),NAME_None);
		B->CarriedDefinition = Def;
		B->OnResultRowClicked.AddDynamic(this,&UQRCreativeBrowserWidget::HandleResultRowClicked);
		QRFieldUI::Style(B);
		auto* Card = QRFieldMenu::Card(WidgetTree,B);
		QRFieldMenu::Wrap(WidgetTree,Card,QRFieldBrowser::NameOf(Def),15,QRFieldUI::Paper,2);
		QRFieldMenu::Wrap(WidgetTree,Card,Def->ItemId.ToString(),11,QRFieldUI::Soft);
		ResultsScroll->AddChild(B);
	}
	RefreshStatus();
}

void UQRCreativeBrowserWidget::HandleResultRowClicked(UQRItemDefinition* Definition)
{
	Selected = Definition;
	for (int32 I=0; I<ResultsScroll->GetChildrenCount(); ++I)
		if (auto* B = Cast<UQRResultButton>(ResultsScroll->GetChildAt(I)))
			QRFieldUI::Style(B,B->CarriedDefinition.Get()==Definition ? QRFieldUI::Action : QRFieldUI::Well);
	RefreshStatus();
}

void UQRCreativeBrowserWidget::HandleSlotButtonClicked(int32 SlotIndex)
{
	if (!bOpen || !StatusLabel) return;
	const bool bAssigned = Selected && CanAssignShortcut()
		&& Hotbar->AssignDefinitionToSlot(SlotIndex,Selected,1);
	if (bAssigned) QRUISound::PlayConfirm(this);
	else QRUISound::PlayDeny(this);
	StatusLabel->SetColorAndOpacity(FSlateColor(bAssigned ? QRFieldUI::Ice : QRFieldUI::Alert));
	StatusLabel->SetText(FText::FromString(bAssigned
		? FString::Printf(TEXT("Added one item to slot %d."),SlotIndex+1)
		: FString(TEXT("That slot did not take the item. Pick an item first; only the host of a Creative game can assign."))));
	RefreshSlots();
}

void UQRCreativeBrowserWidget::HandleSlotUpdate(int32, UQRItemInstance*)
{
	if (bOpen) RefreshSlots();
}

bool UQRCreativeBrowserWidget::CanAssignShortcut() const
{
	return Hotbar && Hotbar->GetOwner() && Hotbar->GetOwner()->HasAuthority()
		&& AQRGameState::IsCreativeMode(this);
}

void UQRCreativeBrowserWidget::RefreshSlots()
{
	const bool bEnable = Selected && CanAssignShortcut();
	for (int32 I=0; I<Shortcuts.Num(); ++I)
	{
		const auto* Item = Hotbar ? Hotbar->GetSlot(I) : nullptr;
		const FString Caption = Item && Item->Definition
			? FString::Printf(TEXT("%s ×%d"),*QRFieldBrowser::NameOf(Item->Definition.Get()),Item->Quantity)
			: FString(TEXT("Empty"));
		ShortcutNames[I]->SetText(FText::FromString(Caption));
		Shortcuts[I]->SetToolTipText(FText::FromString(Caption));
		Shortcuts[I]->SetIsEnabled(bEnable);
	}
}

void UQRCreativeBrowserWidget::RefreshStatus()
{
	if (!StatusLabel || !Detail) return;
	RefreshSlots();
	StatusLabel->SetColorAndOpacity(FSlateColor(QRFieldUI::Ice));
	StatusLabel->SetText(FText::FromString(!CanAssignShortcut()
		? TEXT("Browse only. The host of a Creative game assigns items to the hotbar.") : Selected
		? TEXT("Choose a slot to add one item. Replacing a shortcut keeps the previous item in inventory.")
		: TEXT("Select an item to assign a shortcut.")));
	auto* Body = QRFieldBrowser::Page(WidgetTree,Detail);
	if (!Selected)
	{
		const TCHAR* Hint = AllDefs.IsEmpty() ? TEXT("The item list is empty. Restart the game; if it stays empty the install is missing its item data.") :
			ResultsScroll->GetChildrenCount()==0 ? TEXT("No matching items. Press Esc to clear the search.") :
			TEXT("Select an item to inspect it. Then choose a numbered slot below.");
		QRFieldMenu::Wrap(WidgetTree,Body,Hint,15,QRFieldUI::Soft);
		return;
	}
	QRFieldMenu::Wrap(WidgetTree,Body,StaticEnum<EQRItemCategory>()->GetDisplayNameTextByValue(int64(Selected->Category)).ToString(),
		12,QRFieldUI::Dawn,5,100);
	QRFieldMenu::Wrap(WidgetTree,Body,QRFieldBrowser::NameOf(Selected),21,QRFieldUI::Paper,6);
	QRFieldBrowser::Item(WidgetTree,Body,Selected);
	QRFieldMenu::Wrap(WidgetTree,Body,Selected->Description.ToString(),14,QRFieldUI::Soft);
}

FReply UQRCreativeBrowserWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// Do not forward clicks on empty panel space to gameplay.
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(Geometry,Event);
}
