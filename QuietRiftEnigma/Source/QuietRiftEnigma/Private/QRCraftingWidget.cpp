#include "QRCraftingWidget.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRInventoryComponent.h"
#include "QRRecipeDefinition.h"
#include "QRItemDefinition.h"
#include "QRCharacter.h"
#include "QRUISound.h"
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
			PanelSlot->SetSize(FVector2D(680.0f, 540.0f));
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
		ListTitle->SetText(FText::FromString(TEXT("Available Recipes")));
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
			Btn->AddChild(TB);
			UHorizontalBoxSlot* SS = ButtonRow->AddChildToHorizontalBox(Btn);
			if (SS)
			{
				SS->SetPadding(FMargin(4));
				SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
			return Btn;
		};
		CancelButton = MakeBtn(TEXT("Cancel Current"));
		ClearButton  = MakeBtn(TEXT("Clear Queue"));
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

void UQRCraftingWidget::RebuildRecipeList()
{
	if (!RecipeList) return;
	RecipeList->ClearChildren();
	RowRefs.Reset();

	if (!Crafting) return;
	if (!Crafting->RecipeTable)
	{
		// Say why the list is empty instead of showing a blank panel.
		if (WidgetTree)
		{
			UTextBlock* Msg = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Msg->SetText(NSLOCTEXT("QR", "CraftNoRecipeTable",
				"No recipes loaded. In the editor, run qr_import_datatables.py: run(overwrite=True)."));
			Msg->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.7f, 0.4f)));
			Msg->SetAutoWrapText(true);
			RecipeList->AddChild(Msg);
		}
		return;
	}

	// Only this station's recipes (slice 6): a Sawbench lists planks, not
	// rifles. Unlocked first, then locked, each group in table order.
	TArray<TPair<FName, FString>> Unlocked, Locked;
	for (const TPair<FName, uint8*>& Pair : Crafting->RecipeTable->GetRowMap())
	{
		const FQRRecipeTableRow* Row = reinterpret_cast<const FQRRecipeTableRow*>(Pair.Value);
		if (!Row || Row->bNPCOnly) continue;
		if (!Crafting->IsRecipeForThisStation(Pair.Key)) continue;
		const FString Display = Row->DisplayName.IsEmpty()
			? Pair.Key.ToString()
			: Row->DisplayName.ToString();
		FText Reason;
		(Crafting->IsRecipeAvailable(Pair.Key, Reason) ? Unlocked : Locked).Emplace(Pair.Key, Display);
	}
	for (const TPair<FName, FString>& R : Unlocked) MakeQueueRow(R.Key, R.Value);
	for (const TPair<FName, FString>& R : Locked)   MakeQueueRow(R.Key, R.Value);

	if (Unlocked.Num() + Locked.Num() == 0 && WidgetTree)
	{
		UTextBlock* Msg = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Msg->SetText(NSLOCTEXT("QR", "CraftNoStationRecipes", "No recipes use this station."));
		Msg->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)));
		RecipeList->AddChild(Msg);
	}
	RefreshRows();
}

FString UQRCraftingWidget::BuildRecipeDetail(FName RecipeId, bool& bOutAvailable) const
{
	bOutAvailable = false;
	if (!Crafting || !Crafting->RecipeTable) return FString();
	const FQRRecipeTableRow* Row = Crafting->RecipeTable->FindRow<FQRRecipeTableRow>(RecipeId, TEXT("QRCraftUI"), false);
	if (!Row) return FString();

	FString Inputs;
	for (const FQRRecipeIngredient& Ing : Row->GetIngredients())
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Ing.ItemId);
		const FString Name = (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName.ToString() : Ing.ItemId.ToString();
		if (!Inputs.IsEmpty()) Inputs += TEXT("  ·  ");
		Inputs += FString::Printf(TEXT("%s %d/%d%s"), *Name,
			FMath::Min(Crafting->GetAvailableCount(Ing.ItemId), 999), Ing.Quantity,
			Ing.bIsReusable ? TEXT(" (kept)") : TEXT(""));
	}

	FText Reason;
	bOutAvailable = Crafting->IsRecipeAvailable(RecipeId, Reason);
	if (!bOutAvailable && !Reason.IsEmpty())
	{
		return Reason.ToString() + TEXT("\n") + Inputs;
	}
	return Inputs;
}

void UQRCraftingWidget::RefreshRows()
{
	for (const FQRCraftRowRefs& R : RowRefs)
	{
		bool bAvailable = false;
		const FString Detail = BuildRecipeDetail(R.RecipeId, bAvailable);
		if (UTextBlock* T = R.Detail.Get())
		{
			T->SetText(FText::FromString(Detail));
			T->SetColorAndOpacity(FSlateColor(bAvailable
				? FLinearColor(0.75f, 0.75f, 0.75f) : FLinearColor(1.0f, 0.65f, 0.35f)));
		}
		if (UButton* B = R.Queue.Get())
		{
			B->SetIsEnabled(bAvailable);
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
	BtnLabel->SetText(FText::FromString(TEXT("Queue")));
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
	Refs.Detail   = Detail;
	Refs.Queue    = Btn;
	return Btn;
}

void UQRCraftingWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry, DeltaTime);
	RefreshAccum += DeltaTime;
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
			const FQRRecipeTableRow* Row = Crafting->RecipeTable
				? Crafting->RecipeTable->FindRow<FQRRecipeTableRow>(Crafting->CurrentRecipeId, TEXT("QRCraftUI"), false)
				: nullptr;
			const FString Name = (Row && !Row->DisplayName.IsEmpty())
				? Row->DisplayName.ToString() : Crafting->CurrentRecipeId.ToString();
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
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
	RemoveFromParent();
}
