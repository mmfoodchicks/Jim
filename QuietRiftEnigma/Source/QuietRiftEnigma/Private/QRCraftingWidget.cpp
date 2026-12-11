#include "QRCraftingWidget.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "QRRecipeDefinition.h"
#include "QRItemDefinition.h"
#include "QRCharacter.h"
#include "QRGameState.h"
#include "QRItemCatalog.h"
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
	if (TargetComp.IsValid() && !RecipeId.IsNone())
	{
		TargetComp->QueueRecipe(RecipeId);
	}
}

// ─── Main widget ─────────────────────────────────────────────────────

UQRCraftingWidget::UQRCraftingWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRCraftingWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.92f));
		Panel->SetPadding(FMargin(20.0f));
		UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel);
		if (PanelSlot)
		{
			PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PanelSlot->SetSize(FVector2D(760.0f, 620.0f));
		}

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);

		// Title.
		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TitleText->SetText(FText::FromString(TEXT("Crafting Bench")));
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo Font = TitleText->GetFont();
			Font.Size = 26;
			TitleText->SetFont(Font);
		}
		UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText);
		if (TitleSlot) TitleSlot->SetPadding(FMargin(0, 0, 0, 12));

		// Current-task header line.
		CurrentTaskText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CurrentTaskText->SetText(FText::FromString(TEXT("Idle")));
		CurrentTaskText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.0f)));
		Column->AddChildToVerticalBox(CurrentTaskText);

		CurrentTaskBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		CurrentTaskBar->SetFillColorAndOpacity(FLinearColor(0.30f, 0.85f, 0.45f, 1.0f));
		CurrentTaskBar->SetPercent(0.0f);
		UVerticalBoxSlot* BarSlot = Column->AddChildToVerticalBox(CurrentTaskBar);
		if (BarSlot) BarSlot->SetPadding(FMargin(0, 4, 0, 18));

		// Recipe-list section title.
		UTextBlock* ListTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ListTitle->SetText(FText::FromString(TEXT("Known Recipes")));
		ListTitle->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo Font = ListTitle->GetFont();
			Font.Size = 16;
			ListTitle->SetFont(Font);
		}
		Column->AddChildToVerticalBox(ListTitle);

		RecipeList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(RecipeList);
		if (ListSlot)
		{
			ListSlot->SetPadding(FMargin(0, 6, 0, 12));
			ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		// What to learn next (research hints); filled by RebuildRecipeList.
		FooterText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FooterText->SetAutoWrapText(true);
		FooterText->SetColorAndOpacity(FSlateColor(FLinearColor(0.62f, 0.78f, 0.95f, 1.0f)));
		{
			FSlateFontInfo Font = FooterText->GetFont();
			Font.Size = 11;
			FooterText->SetFont(Font);
		}
		if (UVerticalBoxSlot* FS = Column->AddChildToVerticalBox(FooterText))
		{
			FS->SetPadding(FMargin(0, 0, 0, 8));
		}

		// Queue status + action buttons.
		QueueCountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QueueCountText->SetText(FText::FromString(TEXT("Queued: 0")));
		QueueCountText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f, 1.0f)));
		Column->AddChildToVerticalBox(QueueCountText);

		UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto MakeBtn = [&](const FString& Label) -> UButton*
		{
			UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			TB->SetText(FText::FromString(Label));
			TB->SetJustification(ETextJustify::Center);
			TB->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			{
				// The old 4-button row clipped "Cancel Current" at 18 pt.
				FSlateFontInfo Font = TB->GetFont();
				Font.Size = 13;
				TB->SetFont(Font);
			}
			Btn->AddChild(TB);
			UHorizontalBoxSlot* SS = ButtonRow->AddChildToHorizontalBox(Btn);
			if (SS)
			{
				SS->SetPadding(FMargin(4));
				SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
			return Btn;
		};
		CancelButton = MakeBtn(TEXT("Cancel"));
		ClearButton  = MakeBtn(TEXT("Clear"));
		BuildButton  = MakeBtn(TEXT("Build..."));
		CloseButton  = MakeBtn(TEXT("Close"));

		if (CancelButton) CancelButton->OnClicked.AddDynamic(this, &UQRCraftingWidget::HandleCancel);
		if (ClearButton)  ClearButton->OnClicked.AddDynamic(this,  &UQRCraftingWidget::HandleClear);
		if (BuildButton)  BuildButton->OnClicked.AddDynamic(this,  &UQRCraftingWidget::HandleBuild);
		if (CloseButton)  CloseButton->OnClicked.AddDynamic(this,  &UQRCraftingWidget::HandleClose);

		UVerticalBoxSlot* BtnRowSlot = Column->AddChildToVerticalBox(ButtonRow);
		if (BtnRowSlot) BtnRowSlot->SetPadding(FMargin(0, 12, 0, 0));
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
	RebuildRecipeList();
	RefreshDynamic();
}

void UQRCraftingWidget::BindComponent(UQRCraftingComponent* InCrafting, const FText& InTitle)
{
	Bench    = nullptr;
	Crafting = InCrafting;
	if (TitleText) TitleText->SetText(InTitle);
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

int32 UQRCraftingWidget::CountKnownRecipes() const
{
	if (!Crafting) return 0;
	int32 N = 0;
	for (const FName& Id : Crafting->GetAllRecipeIds())
	{
		const FQRRecipeTableRow* Row = Crafting->GetRecipe(Id);
		if (!Row || Row->bNPCOnly || !Crafting->IsRecipeForThisStation(Id)) continue;
		FText Reason;
		if (Crafting->IsRecipeAvailable(Id, Reason)) ++N;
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
		AddInfoLine(TEXT("No recipes loaded. In the editor, run qr_import_datatables.py: run(overwrite=True)."),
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
	int32 LastCat = -1;
	bool bLastKnown = true;
	for (const FEntry& E : Entries)
	{
		if (!E.bKnown && bLastKnown)
		{
			AddSectionHeader(TEXT("Not yet researched (creative)"));
			LastCat = -1;
		}
		bLastKnown = E.bKnown;
		if (E.bKnown && E.Cat != LastCat)
		{
			FString CatName = (CatEnum && E.Cat != static_cast<int32>(EQRItemCategory::None))
				? CatEnum->GetDisplayNameTextByValue(E.Cat).ToString() : FString(TEXT("Other"));
			if (CatName == TEXT("Resource")) CatName = TEXT("Materials");
			else if (!CatName.EndsWith(TEXT("s")) && CatName != TEXT("Ammo") && CatName != TEXT("Clothing")
				&& CatName != TEXT("Medicine") && CatName != TEXT("Food") && CatName != TEXT("Fuel")
				&& CatName != TEXT("Other")) CatName += TEXT("s");
			AddSectionHeader(CatName);
			LastCat = E.Cat;
		}
		MakeQueueRow(E.Id, E.Name);
	}

	int32 Unknown = 0;
	const FString Hints = BuildLearnHints(Unknown);
	const int32 KnownCount = Entries.FilterByPredicate([](const FEntry& E) { return E.bKnown; }).Num();
	LastKnownCount = KnownCount;
	if (KnownCount == 0 && !bCreative)
	{
		AddInfoLine(Unknown > 0
			? TEXT("You don't know how to make anything here yet. Research unlocks recipes -- see below.")
			: TEXT("No recipes use this station."), FLinearColor(0.75f, 0.75f, 0.75f));
	}
	if (FooterText)
	{
		FString Footer;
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
		if (!Inputs.IsEmpty()) Inputs += TEXT("   ");
		Inputs += FString::Printf(TEXT("%s%s %d/%d%s"), Have >= Ing.Quantity ? TEXT("") : TEXT("[missing] "),
			*FQRItemCatalog::DisplayNameOf(Ing.ItemId).ToString(), Have, Ing.Quantity,
			Ing.bIsReusable ? TEXT(" (kept)") : TEXT(""));
	}
	if (Row->CraftTimeSeconds > 0.0f)
	{
		Inputs += FString::Printf(TEXT("   |  %.0fs"), Row->CraftTimeSeconds);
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
	for (const FQRCraftRowRefs& R : RowRefs)
	{
		bool bAvailable = false;
		const FString Detail = BuildRecipeDetail(R.RecipeId, bAvailable);
		FText Reason;
		const bool bKnown = Crafting && Crafting->IsRecipeAvailable(R.RecipeId, Reason);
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

	UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Name->SetText(FText::FromString(DisplayName));
	Name->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Name);
	if (NameSlot)
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetPadding(FMargin(4));
	}

	UQRRecipeQueueButton* Btn = WidgetTree->ConstructWidget<UQRRecipeQueueButton>(UQRRecipeQueueButton::StaticClass());
	Btn->RecipeId   = RecipeId;
	Btn->TargetComp = Crafting;
	UTextBlock* BtnLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	BtnLabel->SetText(FText::FromString(TEXT("Craft")));
	BtnLabel->SetJustification(ETextJustify::Center);
	BtnLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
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
		Font.Size = 10;
		Detail->SetFont(Font);
	}
	Detail->SetAutoWrapText(true);
	if (UVerticalBoxSlot* DS = Block->AddChildToVerticalBox(Detail))
	{
		DS->SetPadding(FMargin(12, 0, 4, 6));
	}

	RecipeList->AddChild(Block);
	FQRCraftRowRefs& Refs = RowRefs.AddDefaulted_GetRef();
	Refs.RecipeId = RecipeId;
	Refs.Name     = Name;
	Refs.Detail   = Detail;
	Refs.Queue    = Btn;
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
		if (Crafting && CountKnownRecipes() != LastKnownCount)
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
		FString Body = TEXT("Idle");
		if (Crafting->IsCrafting())
		{
			const FString Name = RecipeDisplayName(Crafting->CurrentRecipeId);
			Body = FString::Printf(TEXT("Crafting %s — %d%%"), *Name, FMath::RoundToInt(Progress * 100.0f));
		}
		else if (Crafting->bIsBlocked && !Crafting->BlockerReason.IsEmpty())
		{
			Body = FString::Printf(TEXT("Waiting: %s"), *Crafting->BlockerReason.ToString());
		}
		CurrentTaskText->SetText(FText::FromString(Body));
	}
	RefreshRows();
	if (QueueCountText)
	{
		const FString Body = FString::Printf(TEXT("Queued: %d"), Crafting->RecipeQueue.Num());
		QueueCountText->SetText(FText::FromString(Body));
	}
}

void UQRCraftingWidget::HandleCancel()
{
	QRUISound::PlayDeny(this);
	if (Crafting) Crafting->CancelCurrentTask();
}

void UQRCraftingWidget::HandleClear()
{
	QRUISound::PlayDeny(this);
	if (Crafting) Crafting->ClearQueue();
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
