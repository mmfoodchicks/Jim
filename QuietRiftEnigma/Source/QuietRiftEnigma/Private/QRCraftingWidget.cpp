#include "QRCraftingWidget.h"
#include "QRFieldUI.h"
#include "QRItemPresentation.h"
#include "Misc/ConfigCacheIni.h"
#include "InputCoreTypes.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/EditableTextBox.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "QRRecipeDefinition.h"
#include "QRItemDefinition.h"
#include "QRCharacter.h"
#include "QRGameState.h"
#include "QRItemCatalog.h"
#include "QRFuelRules.h"
#include "QRPowerRules.h"
#include "QRCoreSettings.h"
#include "QRResearchComponent.h"
#include "QRTechNode.h"
#include "GameFramework/GameStateBase.h"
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
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Engine/DataTable.h"
#include "GameFramework/PlayerController.h"

// ─── Inline recipe button helper ─────────────────────────────────────

UQRRecipeQueueButton::UQRRecipeQueueButton()
{
	OnClicked.AddDynamic(this, &UQRRecipeQueueButton::HandleClicked);
}

void UQRRecipeQueueButton::HandleClicked()
{
	QRUISound::PlayConfirm(this);
	if (FavoriteOwner.IsValid())
	{
		FavoriteOwner->ToggleFavorite(RecipeId);
		return;
	}
	if (TargetComp.IsValid() && !RecipeId.IsNone())
	{
		// The host queues at once; a guest asks the host through their own
		// hand-crafting component. Either way the recipe is theirs: paid
		// from and delivered to this player's pack.
		const APlayerController* PC = GetOwningPlayer();
		const AQRCharacter* Player = PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		TargetComp->RequestQueue(RecipeId, Player ? Player->HandCrafting.Get() : nullptr);
	}
}

// ─── Main widget ─────────────────────────────────────────────────────

UQRCraftingWidget::UQRCraftingWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRCraftingWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		QRFieldUI::Shade(WidgetTree,Canvas);
		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,980,620);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		QRFieldUI::Line(WidgetTree,Column,TEXT("MERIDIAN   /   SURVIVAL"),10,QRFieldUI::Ice,150,2);
		auto* Banner = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(Banner)->SetPadding(FMargin(0,0,0,10));
		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(TitleText,21,QRFieldUI::Paper,20);
		TitleText->SetText(FText::FromString(TEXT("Crafting")));
		Banner->AddChildToHorizontalBox(TitleText)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleText->SetAutoWrapText(true);
		auto* Split = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(Split)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Recipes = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Left = Split->AddChildToHorizontalBox(Recipes);
		Left->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Left->SetPadding(FMargin(0,0,18,0));
		Search = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
		Search->SetHintText(FText::FromString(TEXT("Find a recipe or ingredient")));
		Search->OnTextChanged.AddDynamic(this,&UQRCraftingWidget::HandleSearch);
		auto* Input = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Input->SetHeightOverride(42);
		Input->SetContent(Search);
		Recipes->AddChildToVerticalBox(Input)->SetPadding(FMargin(0,0,0,10));
		TArray<FString> Saved;
		GConfig->GetArray(TEXT("QuietRift.Crafting"),TEXT("Favorites"),Saved,GGameUserSettingsIni);
		for (const FString& Id : Saved) Favorites.Add(FName(*Id));
		auto* Filters = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Recipes->AddChildToVerticalBox(Filters)->SetPadding(FMargin(0,0,0,10));
		Categories = WidgetTree->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass());
		Categories->OnSelectionChanged.AddDynamic(this,&UQRCraftingWidget::ChooseCategory);
		Filters->AddChildToHorizontalBox(Categories)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto Filter = [&](const TCHAR* Title)
		{
			auto* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			QRFieldUI::Style(Button);
			auto* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Text,12,QRFieldUI::Paper);
			Text->SetText(FText::FromString(Title));
			Button->SetContent(Text);
			Filters->AddChildToHorizontalBox(Button)->SetPadding(FMargin(8,0,0,0));
			return Button;
		};
		ReadyButton = Filter(TEXT("Craftable"));
		FavoritesButton = Filter(TEXT("Favorites"));
		ReadyButton->OnClicked.AddDynamic(this,&UQRCraftingWidget::ToggleReady);
		FavoritesButton->OnClicked.AddDynamic(this,&UQRCraftingWidget::ToggleFavorites);
		RecipeList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Recipes->AddChildToVerticalBox(RecipeList)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		auto* Rail = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Rail->SetWidthOverride(302);
		Split->AddChildToHorizontalBox(Rail);
		auto* Inset = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Inset->SetBrushColor(QRFieldUI::Well);
		Inset->SetPadding(FMargin(16));
		Rail->SetContent(Inset);
		auto* Sidebar = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Inset->SetContent(Sidebar);
		auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Sidebar->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Tasks = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Tasks);
		QRFieldUI::Line(WidgetTree,Tasks,TEXT("WORK QUEUE"),11,QRFieldUI::Ice,130,12);
		CurrentTaskText = QRFieldUI::Line(WidgetTree,Tasks,TEXT("Idle"),15,QRFieldUI::Paper,0,10);
		CurrentTaskText->SetAutoWrapText(true);
		CurrentTaskBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		CurrentTaskBar->SetFillColorAndOpacity(QRFieldUI::Ice);
		CurrentTaskBar->SetPercent(0);
		auto* Track = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Track->SetHeightOverride(6);
		Track->SetContent(CurrentTaskBar);
		Tasks->AddChildToVerticalBox(Track)->SetPadding(FMargin(0,0,0,12));
		PowerText = QRFieldUI::Line(WidgetTree,Tasks,TEXT(""),12,QRFieldUI::Ice,0,6);
		PowerText->SetAutoWrapText(true);
		PowerText->SetVisibility(ESlateVisibility::Collapsed);
		FuelText = QRFieldUI::Line(WidgetTree,Tasks,TEXT(""),12,QRFieldUI::Dawn,0,6);
		FuelText->SetAutoWrapText(true);
		FuelButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		FuelButtonText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(FuelButtonText,12,QRFieldUI::Paper);
		FuelButtonText->SetText(FText::FromString(TEXT("Add fuel")));
		QRFieldUI::Style(FuelButton,QRFieldUI::Action,9,8);
		FuelButton->SetContent(QRFieldUI::FitLine(WidgetTree,FuelButtonText));
		FuelButton->OnClicked.AddDynamic(this, &UQRCraftingWidget::HandleAddFuel);
		Tasks->AddChildToVerticalBox(FuelButton)->SetPadding(FMargin(0,0,0,12));
		FuelText->SetVisibility(ESlateVisibility::Collapsed);
		FuelButton->SetVisibility(ESlateVisibility::Collapsed);
		QueueCountText = QRFieldUI::Line(WidgetTree,Tasks,TEXT("Empty"),12,QRFieldUI::Soft,0,10);
		QueueCountText->SetAutoWrapText(true);
		auto* QueueActions = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Tasks->AddChildToVerticalBox(QueueActions)->SetPadding(FMargin(0,0,0,15));
		Tasks->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,1))->SetPadding(FMargin(0,0,0,15));
		QRFieldUI::Line(WidgetTree,Tasks,TEXT("FIELD NOTES"),11,QRFieldUI::Dawn,130,10);
		FooterText = QRFieldUI::Line(WidgetTree,Tasks,TEXT(""),12,QRFieldUI::Paper);
		FooterText->SetAutoWrapText(true);

		auto MakeBtn = [&](const TCHAR* Caption) -> UButton*
		{
			auto* Control = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			auto* CaptionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(CaptionText,12,QRFieldUI::Paper);
			CaptionText->SetText(FText::FromString(Caption));
			QRFieldUI::Style(Control,QRFieldUI::Action,9,8);
			Control->SetContent(QRFieldUI::FitLine(WidgetTree,CaptionText));
			return Control;
		};
		CancelButton = MakeBtn(TEXT("Cancel current"));
		ClearButton = MakeBtn(TEXT("Clear queue"));
		BuildButton = MakeBtn(TEXT("Build..."));
		CloseButton = MakeBtn(TEXT("Close"));
		QueueActions->AddChildToHorizontalBox(CancelButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* ClearSlot = QueueActions->AddChildToHorizontalBox(ClearButton);
		ClearSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ClearSlot->SetPadding(FMargin(6,0,0,0));
		Sidebar->AddChildToVerticalBox(BuildButton)->SetPadding(FMargin(0,10,0,0));
		Banner->AddChildToHorizontalBox(CloseButton)->SetVerticalAlignment(VAlign_Center);
		if (CancelButton) CancelButton->OnClicked.AddDynamic(this, &UQRCraftingWidget::HandleCancel);
		if (ClearButton)  ClearButton->OnClicked.AddDynamic(this,  &UQRCraftingWidget::HandleClear);
		if (BuildButton)  BuildButton->OnClicked.AddDynamic(this,  &UQRCraftingWidget::HandleBuild);
		if (CloseButton)  CloseButton->OnClicked.AddDynamic(this,  &UQRCraftingWidget::HandleClose);

	}
	return Super::RebuildWidget();
}

void UQRCraftingWidget::Bind(AQRCraftingBench* InBench)
{
	Bench    = InBench;
	Crafting = Bench ? Bench->Crafting : nullptr;

	// Wire the interacting player's inventory as ingredient source and
	// output sink. The bench actor has no inventory of its own, so
	// without this every CanCraft counted zero ingredients and finished
	// crafts had nowhere to deliver — bench crafting could never work.
	if (Crafting)
	{
		if (APawn* P = GetOwningPlayerPawn())
		{
			if (UQRInventoryComponent* PlayerInv =
				P->FindComponentByClass<UQRInventoryComponent>())
			{
				Crafting->InputInventory  = PlayerInv;
				Crafting->OutputInventory = PlayerInv;
			}
		}
	}

	if (TitleText && Bench)
	{
		TitleText->SetText(Bench->DisplayName);
	}
	ListenForNotices();
	RebuildRecipeList();
	RefreshDynamic();
}

void UQRCraftingWidget::ListenForNotices()
{
	// A refusal from the host (out of reach, queue full, research missing)
	// is shown in the work queue panel for a few seconds.
	if (NoticeSource.IsValid()) NoticeSource->OnNotice.Remove(NoticeHandle);
	NoticeSource = Crafting;
	NoticeText.Reset();
	if (Crafting) NoticeHandle = Crafting->OnNotice.AddUObject(this, &UQRCraftingWidget::HandleNotice);
}

void UQRCraftingWidget::HandleNotice(FName RecipeId, const FText& Message, bool bFailed)
{
	if (!bFailed || Message.IsEmpty()) return;
	NoticeText = Message.ToString();
	NoticeUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + 6.0 : 0.0;
	QRUISound::PlayDeny(this);
	RefreshDynamic();
}

void UQRCraftingWidget::NativeDestruct()
{
	if (NoticeSource.IsValid()) NoticeSource->OnNotice.Remove(NoticeHandle);
	NoticeSource.Reset();
	Super::NativeDestruct();
}

void UQRCraftingWidget::BindComponent(UQRCraftingComponent* InCrafting, const FText& InTitle)
{
	Bench    = nullptr;
	Crafting = InCrafting;
	if (TitleText) TitleText->SetText(InTitle);
	ListenForNotices();
	RebuildRecipeList();
	RefreshDynamic();
}

FString UQRCraftingWidget::RecipeDisplayName(FName RecipeId) const
{
	const FQRRecipeTableRow* Row = Crafting ? Crafting->GetRecipe(RecipeId) : nullptr;
	if (!Row) return RecipeId.ToString();
	FString Name = !Row->DisplayName.IsEmpty() ? Row->DisplayName.ToString()
		: (!Row->OutputItemId.IsNone() ? FQRItemCatalog::DisplayNameOf(Row->OutputItemId).ToString() : RecipeId.ToString());
	if (Row->OutputQty > 1) Name += FString::Printf(TEXT("  x%d"), Row->OutputQty);
	return Name;
}

// Both the one-second refresh and the list builder need the same filter.
static bool QRShowCampRecipe(const UQRCraftingComponent* Craft, const FQRRecipeTableRow& Row, bool bCreative)
{
	return bCreative || Row.OutputItemId!=TEXT("FOD_CAMP_ROAST") ||
		Row.Ingredient1==TEXT("FOD_LANTERN_BERRY_RIPE") || Craft->GetAvailableCount(Row.Ingredient1)>0;
}

int32 UQRCraftingWidget::CountKnownRecipes() const
{
	if (!Crafting) return 0;
	const bool bCreative=AQRGameState::IsCreativeMode(this);
	int32 N = 0;
	for (const FName& Id : Crafting->GetAllRecipeIds())
	{
		const FQRRecipeTableRow* Row = Crafting->GetRecipe(Id);
		if (!Row || Row->bNPCOnly || !Crafting->IsRecipeForThisStation(Id)) continue;
		FText Reason;
		if (QRShowCampRecipe(Crafting,*Row,bCreative) && Crafting->IsRecipeAvailable(Id, Reason)) ++N;
	}
	return N;
}

void UQRCraftingWidget::AddSectionHeader(const FString& Text)
{
	if (!RecipeList || !WidgetTree) return;
	UTextBlock* H = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	H->SetText(FText::FromString(Text.ToUpper()));
	H->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.80f, 0.45f, 1.0f)));
	FSlateFontInfo Font = H->GetFont();
	Font.Size = 12;
	H->SetFont(Font);
	RecipeList->AddChild(H);
}

void UQRCraftingWidget::AddInfoLine(const FString& Text, const FLinearColor& Color)
{
	if (!RecipeList || !WidgetTree) return;
	UTextBlock* Msg = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Msg->SetText(FText::FromString(Text));
	Msg->SetColorAndOpacity(FSlateColor(Color));
	Msg->SetAutoWrapText(true);
	RecipeList->AddChild(Msg);
}

// Up to four research nodes in reach that would add recipes HERE, each
// with what it still needs. Counts every unknown recipe for this station.
FString UQRCraftingWidget::BuildLearnHints(int32& OutUnknownCount) const
{
	OutUnknownCount = 0;
	if (!Crafting) return FString();
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const UQRResearchComponent* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;

	TMap<FName, TArray<FName>> ByNode;   // node -> locked recipes it unlocks here
	for (const FName& Id : Crafting->GetAllRecipeIds())
	{
		const FQRRecipeTableRow* Row = Crafting->GetRecipe(Id);
		if (!Row || Row->bNPCOnly || !Crafting->IsRecipeForThisStation(Id)) continue;
		FText Reason;
		if (Crafting->IsRecipeAvailable(Id, Reason)) continue;
		++OutUnknownCount;
		const FName NodeId = !Row->RequiredTechNodeId.IsNone() ? Row->RequiredTechNodeId
			: (Research ? Research->FindRecipeNode(Id) : NAME_None);
		if (!NodeId.IsNone()) ByNode.FindOrAdd(NodeId).Add(Id);
	}
	if (!Research || ByNode.Num() == 0) return FString();

	auto ItemName = [](FName Id) { return FQRItemCatalog::DisplayNameOf(Id).ToString(); };
	FString Out;
	int32 Shown = 0;
	for (const TPair<FName, TArray<FName>>& Pair : ByNode)
	{
		if (Shown >= 4) break;
		const EQRTechNodeState State = Research->GetTechNodeState(Pair.Key);
		if (State == EQRTechNodeState::Locked) continue;   // prerequisites first
		const UQRTechNode* Node = Research->GetNodeDefinition(Pair.Key);
		if (!Node) continue;

		FString How;
		const TArray<FName> MissingFind = Research->GetMissingDiscoveries(Pair.Key);
		const TArray<FName> MissingRefs = Research->GetMissingReferences(Pair.Key);
		if (MissingFind.Num() > 0)
		{
			TArray<FString> Names;
			for (const FName& M : MissingFind) Names.Add(ItemName(M));
			How = FString::Printf(TEXT("pick up: %s"), *FString::Join(Names, TEXT(", ")));
		}
		else if (MissingRefs.Num() > 0)
		{
			TArray<FString> Names;
			for (const FName& M : MissingRefs) Names.Add(ItemName(M));
			How = FString::Printf(TEXT("bring to a Research Bench: %s"), *FString::Join(Names, TEXT(", ")));
		}
		else
		{
			How = TEXT("study it at a Research Bench");
		}
		TArray<FString> Makes;
		for (int32 i = 0; i < Pair.Value.Num() && i < 3; ++i) Makes.Add(RecipeDisplayName(Pair.Value[i]));
		if (Pair.Value.Num() > 3) Makes.Add(FString::Printf(TEXT("+%d more"), Pair.Value.Num() - 3));
		Out += FString::Printf(TEXT("\n  %s  (%s)  ->  %s"), *Node->DisplayName.ToString(), *How,
			*FString::Join(Makes, TEXT(", ")));
		++Shown;
	}
	return Out;
}

FReply UQRCraftingWidget::NativeOnMouseWheel(const FGeometry&, const FPointerEvent&)
{
	// Child scroll boxes get first refusal. Absorb any remaining wheel
	// event here, including when the list is empty or already at an end.
	return FReply::Handled();
}

FReply UQRCraftingWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat())
	{
		if (Search && !Search->GetText().IsEmpty())
		{
			Search->SetText(FText::GetEmpty());
			if (!SearchTerm.IsEmpty()) HandleSearch(FText::GetEmpty());
			SetKeyboardFocus();
		}
		else HandleClose();
	}
	return FReply::Handled();
}

void UQRCraftingWidget::ToggleFavorite(FName RecipeId)
{
	if (!Favorites.Remove(RecipeId)) Favorites.Add(RecipeId);
	TArray<FString> Saved;
	for (FName Id : Favorites) Saved.Add(Id.ToString());
	Saved.Sort();
	GConfig->SetArray(TEXT("QuietRift.Crafting"),TEXT("Favorites"),Saved,GGameUserSettingsIni);
	GConfig->Flush(false,GGameUserSettingsIni);
	RebuildRecipeList();
}

void UQRCraftingWidget::ChooseCategory(FString Value, ESelectInfo::Type Method)
{
	if (bUpdatingCategories) return;
	SelectedCategory = Value==TEXT("All categories") ? FString() : Value;
	ApplyFilters();
}

void UQRCraftingWidget::ToggleReady()
{
	bOnlyReady = !bOnlyReady;
	QRFieldUI::Style(ReadyButton,bOnlyReady ? QRFieldUI::Action : QRFieldUI::Well);
	ApplyFilters();
}

void UQRCraftingWidget::ToggleFavorites()
{
	bOnlyFavorites = !bOnlyFavorites;
	QRFieldUI::Style(FavoritesButton,bOnlyFavorites ? QRFieldUI::Action : QRFieldUI::Well);
	ApplyFilters();
}

void UQRCraftingWidget::HandleSearch(const FText& Value)
{
	SearchTerm = Value.ToString().TrimStartAndEnd();
	ApplyFilters();
}

void UQRCraftingWidget::ApplyFilters()
{
	RebuildRecipeList();
	if (RecipeList) RecipeList->ScrollToStart();
}

void UQRCraftingWidget::RebuildRecipeList()
{
	if (!RecipeList) return;
	RecipeList->ClearChildren();
	RowRefs.Reset();
	if (FooterText) FooterText->SetText(FText::GetEmpty());

	if (!Crafting) return;
	const TArray<FName> AllIds = Crafting->GetAllRecipeIds();
	if (AllIds.Num() == 0)
	{
		// Say why the list is empty instead of showing a blank panel.
		AddInfoLine(TEXT("Recipes are unavailable. Check the crafting data in the editor log."),
			FLinearColor(1.0f, 0.7f, 0.4f));
		return;
	}

	// Only this station's recipes (a Sawbench lists planks, not rifles),
	// and only the ones research has unlocked -- creative lists all.
	const bool bCreative = AQRGameState::IsCreativeMode(this);
	struct FEntry { FName Id; FString Name; int32 Cat; bool bKnown; };
	TArray<FEntry> Entries;
	for (const FName& Id : AllIds)
	{
		const FQRRecipeTableRow* Row = Crafting->GetRecipe(Id);
		if (!Row || Row->bNPCOnly) continue;
		if (!Crafting->IsRecipeForThisStation(Id)) continue;
		FText Reason;
		const bool bKnown = Crafting->IsRecipeAvailable(Id, Reason);
		if (!bKnown && !bCreative) continue;
		// Keep one discoverable plant recipe plus the cuts actually on hand.
		if (!QRShowCampRecipe(Crafting,*Row,bCreative)) continue;
		const UQRItemDefinition* Out = Row->OutputItemId.IsNone() ? nullptr : UQRItemDefinition::FindById(Row->OutputItemId);
		const int32 Cat = Out ? static_cast<int32>(Out->Category) : static_cast<int32>(EQRItemCategory::None);
		Entries.Add({ Id, RecipeDisplayName(Id), Cat, bKnown });
	}
	// Known first, then by category, then by name.
	Entries.Sort([](const FEntry& A, const FEntry& B)
	{
		if (A.bKnown != B.bKnown) return A.bKnown;
		if (A.Cat != B.Cat) return A.Cat < B.Cat;
		return A.Name < B.Name;
	});

	const UEnum* CatEnum = StaticEnum<EQRItemCategory>();
	auto CategoryTitle = [CatEnum](int32 Cat)
	{
		FString Label = CatEnum && Cat!=int32(EQRItemCategory::None)
			? CatEnum->GetDisplayNameTextByValue(Cat).ToString() : FString(TEXT("Other"));
		return Label==TEXT("Resource") ? FString(TEXT("Materials")) : Label;
	};
	TArray<FString> Options;
	Ready.Reset();
	for (const FEntry& E : Entries)
	{
		Options.AddUnique(CategoryTitle(E.Cat));
		FText Why;
		if (bOnlyReady && E.bKnown && Crafting->CanCraft(E.Id,Why)) Ready.Add(E.Id);
	}
	Options.Sort();
	Options.Insert(TEXT("All categories"),0);
	if (Categories && Options!=CategoryNames)
	{
		TGuardValue<bool> Guard(bUpdatingCategories,true);
		CategoryNames = Options;
		if (!Options.Contains(SelectedCategory)) SelectedCategory.Reset();
		Categories->ClearOptions();
		for (const auto& Option : Options) Categories->AddOption(Option);
		Categories->SetSelectedOption(SelectedCategory.IsEmpty() ? Options[0] : SelectedCategory);
	}
	int32 LastCat = -1;
	bool bLastKnown = true;
	for (const FEntry& E : Entries)
	{
		if ((!SelectedCategory.IsEmpty() && CategoryTitle(E.Cat)!=SelectedCategory) ||
			(bOnlyFavorites && !Favorites.Contains(E.Id)) || (bOnlyReady && !Ready.Contains(E.Id))) continue;
		if (!SearchTerm.IsEmpty() && !E.Name.Contains(SearchTerm))
		{
			const FQRRecipeTableRow* Recipe = Crafting->GetRecipe(E.Id);
			bool bMatch = false;
			if (Recipe)
			{
				for (const FQRRecipeIngredient& Input : Recipe->GetIngredients())
				{
					if (FQRItemCatalog::DisplayNameOf(Input.ItemId).ToString().Contains(SearchTerm))
					{
						bMatch = true;
						break;
					}
				}
			}
			if (!bMatch) continue;
		}
		if (!E.bKnown && bLastKnown)
		{
			AddSectionHeader(TEXT("Not yet researched (creative)"));
			LastCat = -1;
		}
		bLastKnown = E.bKnown;
		if (E.bKnown && E.Cat != LastCat)
		{
			AddSectionHeader(CategoryTitle(E.Cat));
			LastCat = E.Cat;
		}
		MakeQueueRow(E.Id, E.Name);
	}

	int32 Unknown = 0;
	const FString Hints = BuildLearnHints(Unknown);
	const int32 KnownCount = Entries.FilterByPredicate([](const FEntry& E) { return E.bKnown; }).Num();
	LastKnownCount = KnownCount;
	if (RowRefs.IsEmpty() && (!SearchTerm.IsEmpty() || !SelectedCategory.IsEmpty() || bOnlyReady || bOnlyFavorites))
	{
		AddInfoLine(bOnlyFavorites && Favorites.IsEmpty()
			? TEXT("Turn off Favorites and pin a recipe to keep it here.")
			: TEXT("No matches here. Try clearing a filter or the search."),QRFieldUI::Soft);
	}
	else if (KnownCount == 0 && !bCreative)
	{
		AddInfoLine(Unknown > 0
			? TEXT("You don't know how to make anything here yet. Check Field Notes for the next unlock.")
			: TEXT("No recipes use this station."), FLinearColor(0.75f, 0.75f, 0.75f));
	}
	if (FooterText)
	{
		FString Footer = TEXT("All recipes at this station are known.");
		if (Unknown > 0)
		{
			Footer = FString::Printf(TEXT("%d more recipe%s here still need research."), Unknown, Unknown == 1 ? TEXT("") : TEXT("s"));
			if (!Hints.IsEmpty()) Footer += TEXT("  Next to learn:") + Hints;
		}
		FooterText->SetText(FText::FromString(Footer));
	}
	RefreshRows();
}

FString UQRCraftingWidget::BuildRecipeDetail(FName RecipeId, bool& bOutAvailable) const
{
	bOutAvailable = false;
	if (!Crafting) return FString();
	const FQRRecipeTableRow* Row = Crafting->GetRecipe(RecipeId);
	if (!Row) return FString();

	FString Inputs;
	bool bHaveAll = true;
	for (const FQRRecipeIngredient& Ing : Row->GetIngredients())
	{
		const int32 Have = FMath::Min(Crafting->GetAvailableCount(Ing.ItemId), 999);
		if (Have < Ing.Quantity) bHaveAll = false;
		if (!Inputs.IsEmpty()) Inputs += TEXT("    •    ");
		Inputs += FString::Printf(TEXT("%s%s %d/%d%s"), Have >= Ing.Quantity ? TEXT("") : TEXT("Need "),
			*FQRItemCatalog::DisplayNameOf(Ing.ItemId).ToString(), Have, Ing.Quantity,
			Ing.bIsReusable ? TEXT(" (kept)") : TEXT(""));
	}
	FText Reason;
	bOutAvailable = Crafting->IsRecipeAvailable(RecipeId, Reason);
	if (!bOutAvailable && !Reason.IsEmpty())
	{
		return Reason.ToString() + TEXT("\n") + Inputs;
	}
	// Queueable while still gathering, but say so: the row colour and
	// the button label follow whether everything is in reach now.
	bOutAvailable = bOutAvailable && bHaveAll;
	return Inputs;
}

void UQRCraftingWidget::RefreshRows()
{
	for (FQRCraftRowRefs& R : RowRefs)
	{
		bool bAvailable = false;
		const FString Detail = BuildRecipeDetail(R.RecipeId, bAvailable);
		FText Reason;
		const bool bKnown = Crafting && Crafting->IsRecipeAvailable(R.RecipeId, Reason);
		const int32 NextVisual = bAvailable ? 2 : bKnown ? 1 : 0;
		if (R.VisualState!=NextVisual)
		{
			R.VisualState=NextVisual;
			if (auto* Stripe=R.Stripe.Get()) Stripe->SetBrushColor(bAvailable ? QRFieldUI::Ice : bKnown ? QRFieldUI::Dawn : QRFieldUI::Danger);
			if (auto* CraftButton=R.Queue.Get()) QRFieldUI::Style(CraftButton,bAvailable ? QRFieldUI::Ice : QRFieldUI::Action,15,9);
			if (auto* Caption=R.Label.Get()) Caption->SetColorAndOpacity(FSlateColor(bAvailable ? QRFieldUI::Ink : QRFieldUI::Paper));
		}
		if (UTextBlock* T = R.Detail.Get())
		{
			T->SetText(FText::FromString(Detail));
			T->SetColorAndOpacity(FSlateColor(bAvailable ? FLinearColor(0.70f, 0.92f, 0.70f)
				: bKnown ? FLinearColor(0.95f, 0.78f, 0.45f) : FLinearColor(1.0f, 0.50f, 0.40f)));
		}
		if (UTextBlock* N = R.Name.Get())
		{
			N->SetColorAndOpacity(FSlateColor(bKnown ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f)));
		}
		if (UTextBlock* Label = R.Label.Get())
		{
			Label->SetText(FText::FromString(bAvailable ? TEXT("Craft") : bKnown ? TEXT("Queue") : TEXT("Locked")));
		}
		if (UButton* B = R.Queue.Get())
		{
			// Known recipes can queue while still gathering inputs.
			B->SetIsEnabled(bKnown);
		}
	}
}

UButton* UQRCraftingWidget::MakeQueueRow(const FName& RecipeId, const FString& DisplayName)
{
	if (!RecipeList || !WidgetTree) return nullptr;

	UVerticalBox* Block = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Block->AddChildToVerticalBox(Row);
	const FQRRecipeTableRow* Recipe = Crafting ? Crafting->GetRecipe(RecipeId) : nullptr;
	const UQRItemDefinition* Out = Recipe && !Recipe->OutputItemId.IsNone()
		? UQRItemDefinition::FindById(Recipe->OutputItemId) : nullptr;
	if (Out)
	{
		if (auto* Tex = QRItemPresentation::Icon(Out))
		{
			auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Frame->SetWidthOverride(56);
			Frame->SetHeightOverride(56);
			auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Icon->SetBrushFromTexture(Tex,false);
			auto* Tile = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Tile->SetPadding(FMargin(3));
			Tile->SetBrushColor(QRFieldUI::Ink);
			Tile->SetContent(Icon);
			Frame->SetContent(Tile);
			Row->AddChildToHorizontalBox(Frame)->SetVerticalAlignment(VAlign_Center);
		}
	}

	UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(Name,14,QRFieldUI::Paper);
	Name->SetAutoWrapText(true);
	Name->SetText(FText::FromString(DisplayName));
	Name->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	auto* Description = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Description->AddChildToVerticalBox(Name);
	UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Description);
	if (NameSlot)
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetPadding(FMargin(10,3));
	}

	if (Recipe && Recipe->CraftTimeSeconds>0.f)
	{
		auto* Duration = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Duration,11,QRFieldUI::Soft);
		Duration->SetText(FText::FromString(FString::Printf(TEXT("%gs"),double(Recipe->CraftTimeSeconds))));
		auto* DurationSlot = Row->AddChildToHorizontalBox(Duration);
		DurationSlot->SetVerticalAlignment(VAlign_Center);
		DurationSlot->SetPadding(FMargin(0,0,8,0));
	}
	auto* Pin = WidgetTree->ConstructWidget<UQRRecipeQueueButton>(UQRRecipeQueueButton::StaticClass());
	Pin->RecipeId = RecipeId;
	Pin->FavoriteOwner = this;
	const bool bPinned = Favorites.Contains(RecipeId);
	auto* PinText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	PinText->SetText(FText::FromString(bPinned ? TEXT("Unpin") : TEXT("Pin")));
	QRFieldUI::Type(PinText,11,bPinned ? QRFieldUI::Dawn : QRFieldUI::Soft);
	QRFieldUI::Style(Pin,QRFieldUI::Ink,10,7);
	Pin->SetContent(PinText);
	Row->AddChildToHorizontalBox(Pin)->SetVerticalAlignment(VAlign_Center);

	UQRRecipeQueueButton* Btn = WidgetTree->ConstructWidget<UQRRecipeQueueButton>(UQRRecipeQueueButton::StaticClass());
	Btn->RecipeId   = RecipeId;
	Btn->TargetComp = Crafting;
	UTextBlock* BtnLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	BtnLabel->SetText(FText::FromString(TEXT("Craft")));
	BtnLabel->SetJustification(ETextJustify::Center);
	BtnLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	QRFieldUI::Style(Btn,QRFieldUI::Action,16,7);
	QRFieldUI::Type(BtnLabel,12,QRFieldUI::Paper);
	Btn->AddChild(BtnLabel);
	UHorizontalBoxSlot* BtnSlot = Row->AddChildToHorizontalBox(Btn);
	if (BtnSlot)
	{
		BtnSlot->SetVerticalAlignment(VAlign_Center);
		BtnSlot->SetPadding(FMargin(4));
	}

	// Inputs with have/need, and why it's locked (RefreshRows fills it).
	UTextBlock* Detail = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	{
		FSlateFontInfo Font = Detail->GetFont();
		Font.Size = 12;
		Detail->SetFont(Font);
	}
	Detail->SetAutoWrapText(true);
	if (UVerticalBoxSlot* DS = Description->AddChildToVerticalBox(Detail))
	{
		DS->SetPadding(FMargin(0,4,0,0));
	}

	auto* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Card->SetBrushColor(QRFieldUI::Well);
	Card->SetPadding(FMargin(10,9));
	Card->SetContent(Block);
	auto* Gap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Gap->SetBrushColor(FLinearColor::Transparent);
	Gap->SetPadding(FMargin(0,4));
	auto* Stripe = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Stripe->SetPadding(FMargin(3,0,0,0));
	Stripe->SetContent(Card);
	Gap->SetContent(Stripe);
	RecipeList->AddChild(Gap);
	FQRCraftRowRefs& Refs = RowRefs.AddDefaulted_GetRef();
	Refs.RecipeId = RecipeId;
	Refs.Stripe   = Stripe;
	Refs.Name     = Name;
	Refs.Detail   = Detail;
	Refs.Queue    = Btn;
	Refs.Label    = BtnLabel;
	return Btn;
}

void UQRCraftingWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry, DeltaTime);
	RefreshAccum += DeltaTime;
	RelistAccum  += DeltaTime;
	if (RelistAccum >= 1.0f)
	{
		// Research finished while the window was open: show the new recipes.
		RelistAccum = 0.0f;
		bool bChanged = Crafting && CountKnownRecipes()!=LastKnownCount;
		if (Crafting && bOnlyReady && !bChanged)
		{
			for (FName Id : Crafting->GetAllRecipeIds())
			{
				const auto* Recipe = Crafting->GetRecipe(Id);
				if (!Recipe || Recipe->bNPCOnly || !Crafting->IsRecipeForThisStation(Id)) continue;
				FText Why;
				if (Ready.Contains(Id)!=Crafting->CanCraft(Id,Why)) { bChanged = true; break; }
			}
		}
		if (bChanged)
		{
			RebuildRecipeList();
		}
	}
	if (RefreshAccum >= 0.25f)
	{
		RefreshAccum = 0.0f;
		RefreshDynamic();
	}
}

void UQRCraftingWidget::RefreshDynamic()
{
	if (!Crafting) return;

	const float Progress = Crafting->GetCurrentProgress01();
	if (CurrentTaskBar) CurrentTaskBar->SetPercent(Progress);
	if (CurrentTaskText)
	{
		FString Body = TEXT("Ready to craft");
		if (Crafting->IsCrafting())
		{
			const FString Name = RecipeDisplayName(Crafting->CurrentRecipeId);
			Body = FString::Printf(TEXT("%s   ·   %d%%"), *Name, FMath::RoundToInt(Progress * 100.0f));
		}
		else if (Crafting->bIsBlocked && !Crafting->BlockerReason.IsEmpty())
		{
			Body = FString::Printf(TEXT("Work paused\n%s"), *Crafting->BlockerReason.ToString());
		}
		if (!NoticeText.IsEmpty())
		{
			if (GetWorld() && GetWorld()->GetTimeSeconds() < NoticeUntil) Body += TEXT("\n") + NoticeText;
			else NoticeText.Reset();
		}
		CurrentTaskText->SetText(FText::FromString(Body));
	}
	RefreshFuel();
	RefreshRows();
	if (QueueCountText)
	{
		FString Body = FString::Printf(TEXT("%d queued"), Crafting->RecipeQueue.Num());
		for (int32 I=0; I<FMath::Min(Crafting->RecipeQueue.Num(),5); ++I)
			Body += FString::Printf(TEXT("\n%d   %s"),I+1,*RecipeDisplayName(Crafting->RecipeQueue[I]));
		if (Crafting->RecipeQueue.Num()>5) Body += TEXT("\n…");
		QueueCountText->SetText(FText::FromString(Body));
	}
}

void UQRCraftingWidget::RefreshFuel()
{
	if (PowerText && Crafting)
	{
		// Replicated by the host's power grid, so a guest reads the same line.
		const FText Power = Crafting->GetPowerLine();
		PowerText->SetVisibility(Power.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		if (!Power.IsEmpty())
		{
			const bool bGood = Crafting->PowerState == uint8(QRPower::State::Powered);
			PowerText->SetColorAndOpacity(FSlateColor(bGood ? QRFieldUI::Ice : QRFieldUI::Dawn));
			PowerText->SetText(FText::Format(NSLOCTEXT("QR", "BenchPowerLine", "Power: {0}"), Power));
		}
	}
	if (!FuelText || !FuelButton || !Crafting) return;
	const bool bFire = Crafting->NeedsFuel();
	FuelText->SetVisibility(bFire ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	FuelButton->SetVisibility(bFire ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (!bFire) return;

	const QRFuel::Fire Kind = QRFuel::Fire(Crafting->FireKind);
	// The project's day length (the game state keeps its copy private).
	const UQRCoreSettings* Settings = GetDefault<UQRCoreSettings>();
	const float Day = Settings ? Settings->DayLengthSeconds : 1200.0f;
	auto Span = [Day](float Seconds)
	{
		const int32 Minutes = FMath::RoundToInt(QRFuel::GameMinutes(Seconds, Day));
		return Minutes >= 90 ? FString::Printf(TEXT("%.1f h"), Minutes / 60.0f) : FString::Printf(TEXT("%d min"), Minutes);
	};
	const float Left = Crafting->GetFuelSeconds();
	FString Line = Left > 0.0f
		? FString::Printf(TEXT("FIRE   burning   ·   %s of work left"), *Span(Left))
		: FString(ANSI_TO_TCHAR(QRFuel::OutLine(Kind)));
	if (Left > 0.0f && Kind == QRFuel::Fire::Open) Line += TEXT("\nIt burns down slowly when nothing is cooking.");

	// What the button would burn: the best fuel in this player's pack.
	const AQRCharacter* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const UQRInventoryComponent* Pack = Player ? Player->Inventory.Get() : nullptr;
	const FName Best = Crafting->BestFuelIn(Pack);
	FString Caption = TEXT("No fuel in your pack");
	if (!Best.IsNone())
	{
		const FString Id = Best.ToString();
		Caption = FString::Printf(TEXT("Add %s   +%s   (you have %d)"),
			*FQRItemCatalog::DisplayNameOf(Best).ToString(),
			*Span(QRFuel::Seconds(std::string_view(TCHAR_TO_ANSI(*Id)), Kind)), Pack->CountItem(Best));
	}
	if (!QRFuel::CanAdd(Left)) Caption = TEXT("Firebox full");
	FuelText->SetText(FText::FromString(Line));
	if (FuelButtonText) FuelButtonText->SetText(FText::FromString(Caption));
	FuelButton->SetIsEnabled(!Best.IsNone() && QRFuel::CanAdd(Left));
}

void UQRCraftingWidget::HandleAddFuel()
{
	// Host: at once. Guest: through their own hand-crafting component, like
	// a queue request. The answer (or refusal) comes back in HandleNotice.
	const AQRCharacter* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (!Crafting || !Player) return;
	QRUISound::PlayClick(this);
	Crafting->RequestCommand(UQRCraftingComponent::CmdFuelAdd(), NAME_None, Player->HandCrafting.Get());
}

void UQRCraftingWidget::HandleCancel()
{
	QRUISound::PlayDeny(this);
	const AQRCharacter* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (Crafting) Crafting->RequestCancel(false, Player ? Player->HandCrafting.Get() : nullptr);
}

void UQRCraftingWidget::HandleClear()
{
	QRUISound::PlayDeny(this);
	const AQRCharacter* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (Crafting) Crafting->RequestCancel(true, Player ? Player->HandCrafting.Get() : nullptr);
}

void UQRCraftingWidget::HandleBuild()
{
	// Build mode from the bench: the only way into the station pieces in
	// survival, where nothing hands the player a BLD_ blueprint item.
	QRUISound::PlayClick(this);
	AQRCharacter* Char = Cast<AQRCharacter>(GetOwningPlayerPawn());
	RemoveFromParent();
	if (Char)
	{
		Char->OpenBuildMenu();
	}
}

void UQRCraftingWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
