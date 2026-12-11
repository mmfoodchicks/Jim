#include "QRResearchWidget.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRResearchComponent.h"
#include "QRTechNode.h"
#include "QRItemDefinition.h"
#include "QRInventoryComponent.h"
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
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

namespace
{
	FString QRItemName(FName Id)
	{
		const UQRItemDefinition* Def = UQRItemDefinition::FindById(Id);
		return (Def && !Def->DisplayName.IsEmpty()) ? Def->DisplayName.ToString() : Id.ToString();
	}

	FString QRNodeName(const UQRTechNode* Node, FName Id)
	{
		return (Node && !Node->DisplayName.IsEmpty()) ? Node->DisplayName.ToString() : Id.ToString();
	}

	void QRSetFontSize(UTextBlock* T, int32 Size)
	{
		if (!T) return;
		FSlateFontInfo Font = T->GetFont();
		Font.Size = Size;
		T->SetFont(Font);
	}
}

// ─── Row button ──────────────────────────────────────────────────────

UQRResearchProjectButton::UQRResearchProjectButton()
{
	OnClicked.AddDynamic(this, &UQRResearchProjectButton::HandleClicked);
}

void UQRResearchProjectButton::HandleClicked()
{
	if (UQRResearchWidget* W = OwnerWidget.Get())
	{
		W->HandleProjectClicked(NodeId);
	}
}

// ─── Widget ──────────────────────────────────────────────────────────

UQRResearchWidget::UQRResearchWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRResearchWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.07f, 0.94f));
		Panel->SetPadding(FMargin(20.0f));
		if (UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Panel))
		{
			PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PanelSlot->SetSize(FVector2D(760.0f, 600.0f));
		}

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);

		UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Title->SetText(NSLOCTEXT("QR", "ResearchBenchTitle", "Research Bench"));
		Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		QRSetFontSize(Title, 26);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Title)) S->SetPadding(FMargin(0, 0, 0, 10));

		ProjectText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ProjectText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f)));
		ProjectText->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(ProjectText);

		ProjectBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		ProjectBar->SetFillColorAndOpacity(FLinearColor(0.35f, 0.65f, 1.0f));
		ProjectBar->SetPercent(0.0f);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(ProjectBar)) S->SetPadding(FMargin(0, 4, 0, 6));

		StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		StatusText->SetAutoWrapText(true);
		QRSetFontSize(StatusText, 11);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(StatusText)) S->SetPadding(FMargin(0, 0, 0, 10));

		ListTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ListTitle->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		QRSetFontSize(ListTitle, 16);
		Column->AddChildToVerticalBox(ListTitle);

		NodeList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(NodeList))
		{
			S->SetPadding(FMargin(0, 6, 0, 10));
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UHorizontalBox* ButtonRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto MakeBtn = [&](const FText& Label) -> UButton*
		{
			UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			TB->SetText(Label);
			TB->SetJustification(ETextJustify::Center);
			TB->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			Btn->AddChild(TB);
			if (UHorizontalBoxSlot* SS = ButtonRow->AddChildToHorizontalBox(Btn))
			{
				SS->SetPadding(FMargin(4));
				SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
			return Btn;
		};
		StudyButton = MakeBtn(NSLOCTEXT("QR", "ResearchStudy", "Study Parts"));
		StopButton  = MakeBtn(NSLOCTEXT("QR", "ResearchStop", "Stop Project"));
		CloseButton = MakeBtn(NSLOCTEXT("QR", "ResearchClose", "Close"));
		StudyButton->OnClicked.AddDynamic(this, &UQRResearchWidget::HandleStudy);
		StopButton->OnClicked.AddDynamic(this, &UQRResearchWidget::HandleStop);
		CloseButton->OnClicked.AddDynamic(this, &UQRResearchWidget::HandleClose);
		Column->AddChildToVerticalBox(ButtonRow);
	}
	return Super::RebuildWidget();
}

void UQRResearchWidget::Bind(AQRCraftingBench* InBench)
{
	Bench = InBench;

	// The bench pool counts the interacting player's pocket while they
	// stand at it (same wiring as the crafting widget).
	if (Bench && Bench->Crafting)
	{
		if (APawn* P = GetOwningPlayerPawn())
		{
			if (UQRInventoryComponent* PlayerInv = P->FindComponentByClass<UQRInventoryComponent>())
			{
				Bench->Crafting->InputInventory  = PlayerInv;
				Bench->Crafting->OutputInventory = PlayerInv;
			}
		}
	}

	bListDirty = true;
	SetStatus(FText::GetEmpty(), false);
	RefreshDynamic();
}

UQRResearchComponent* UQRResearchWidget::GetResearch() const
{
	return Bench ? Bench->GetResearch() : nullptr;
}

void UQRResearchWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry, DeltaTime);
	RefreshAccum += DeltaTime;
	if (RefreshAccum >= 0.5f)
	{
		RefreshAccum = 0.0f;
		RefreshDynamic();
	}
}

void UQRResearchWidget::SetStatus(const FText& Msg, bool bError)
{
	if (!StatusText) return;
	StatusText->SetText(Msg);
	StatusText->SetColorAndOpacity(FSlateColor(bError
		? FLinearColor(1.0f, 0.55f, 0.35f) : FLinearColor(0.55f, 0.9f, 0.6f)));
}

FString UQRResearchWidget::BuildNodeDetail(FName NodeId) const
{
	const UQRResearchComponent* Research = GetResearch();
	const UQRTechNode* Node = Research ? Research->GetNodeDefinition(NodeId) : nullptr;
	const FQRTechNodeRuntime* RT = Research ? Research->FindNodeRuntime(NodeId) : nullptr;
	if (!Node || !RT) return FString();

	TArray<FString> Parts;
	if (Node->ResearchPointsRequired > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("Effort %d/%d"),
			FMath::FloorToInt(FMath::Min(RT->AccumulatedResearchPoints, Node->ResearchPointsRequired)),
			FMath::CeilToInt(Node->ResearchPointsRequired)));
	}
	if (Node->SupplyCost.Num() > 0)
	{
		if (RT->bSupplyPaid)
		{
			Parts.Add(TEXT("Supply paid"));
		}
		else
		{
			TArray<FString> Lines;
			for (const FQRResearchSupply& S : Node->SupplyCost)
			{
				const int32 Have = (Bench && Bench->Crafting) ? Bench->Crafting->GetAvailableCount(S.ItemId) : 0;
				Lines.Add(FString::Printf(TEXT("%s %d/%d"), *QRItemName(S.ItemId), FMath::Min(Have, 999), S.Quantity));
			}
			Parts.Add(TEXT("Supply: ") + FString::Join(Lines, TEXT(", ")));
		}
	}
	const TArray<FName> Missing = Research->GetMissingReferences(NodeId);
	if (Missing.Num() > 0)
	{
		TArray<FString> Names;
		for (const FName& M : Missing)
		{
			const bool bHeld = Bench && Bench->Crafting && Bench->Crafting->GetAvailableCount(M) > 0;
			Names.Add(QRItemName(M) + (bHeld ? TEXT(" (held - Study Parts)") : TEXT(" (missing)")));
		}
		Parts.Add(TEXT("Parts: ") + FString::Join(Names, TEXT(", ")));
	}
	// Field Notes nodes complete themselves once every item was handled.
	const TArray<FName> NotFound = Research->GetMissingDiscoveries(NodeId);
	if (NotFound.Num() > 0)
	{
		TArray<FString> Names;
		for (const FName& M : NotFound) Names.Add(QRItemName(M));
		Parts.Add(TEXT("Field notes - pick up: ") + FString::Join(Names, TEXT(", ")));
	}
	return FString::Join(Parts, TEXT("  |  "));
}

void UQRResearchWidget::RebuildList()
{
	if (!NodeList || !WidgetTree) return;
	NodeList->ClearChildren();
	RowRefs.Reset();

	UQRResearchComponent* Research = GetResearch();
	if (!Research) return;

	// Open nodes: prerequisites met, not yet unlocked. Lowest tier first.
	TArray<const FQRTechNodeRuntime*> Open;
	for (const FQRTechNodeRuntime& RT : Research->TechNodeStates)
	{
		if (RT.State == EQRTechNodeState::ResearchPending || RT.State == EQRTechNodeState::AwaitingRefComp)
		{
			if (Research->GetNodeDefinition(RT.TechNodeId)) Open.Add(&RT);
		}
	}
	Open.Sort([Research](const FQRTechNodeRuntime& A, const FQRTechNodeRuntime& B)
	{
		const UQRTechNode* NA = Research->GetNodeDefinition(A.TechNodeId);
		const UQRTechNode* NB = Research->GetNodeDefinition(B.TechNodeId);
		if (NA->Tier != NB->Tier) return NA->Tier < NB->Tier;
		return QRNodeName(NA, A.TechNodeId) < QRNodeName(NB, B.TechNodeId);
	});

	const UEnum* TierEnum   = StaticEnum<EQRTechTier>();
	const UEnum* FamilyEnum = StaticEnum<EQRResearchFamily>();
	for (const FQRTechNodeRuntime* RT : Open)
	{
		const UQRTechNode* Node = Research->GetNodeDefinition(RT->TechNodeId);

		UVerticalBox* Block = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		const FString TierStr   = TierEnum ? TierEnum->GetDisplayNameTextByValue(static_cast<int64>(Node->Tier)).ToString() : FString();
		const FString FamilyStr = FamilyEnum ? FamilyEnum->GetDisplayNameTextByValue(static_cast<int64>(Node->Family)).ToString() : FString();
		Name->SetText(FText::FromString(FString::Printf(TEXT("%s   (%s, %s)"),
			*QRNodeName(Node, RT->TechNodeId), *TierStr, *FamilyStr)));
		Name->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.92f, 0.92f)));
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Name))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetVerticalAlignment(VAlign_Center);
		}

		UQRResearchProjectButton* Btn = WidgetTree->ConstructWidget<UQRResearchProjectButton>(UQRResearchProjectButton::StaticClass());
		Btn->NodeId = RT->TechNodeId;
		Btn->OwnerWidget = this;
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetJustification(ETextJustify::Center);
		Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		Btn->AddChild(Label);
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Btn)) S->SetPadding(FMargin(8, 2, 0, 2));
		Block->AddChildToVerticalBox(Row);

		UTextBlock* Detail = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRSetFontSize(Detail, 10);
		Detail->SetAutoWrapText(true);
		if (UVerticalBoxSlot* DS = Block->AddChildToVerticalBox(Detail)) DS->SetPadding(FMargin(12, 0, 4, 8));

		NodeList->AddChild(Block);
		FQRResearchRowRefs& Refs = RowRefs.AddDefaulted_GetRef();
		Refs.NodeId      = RT->TechNodeId;
		Refs.Detail      = Detail;
		Refs.ButtonLabel = Label;
		Refs.Button      = Btn;
	}

	if (Open.Num() == 0)
	{
		UTextBlock* Msg = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Msg->SetText(NSLOCTEXT("QR", "ResearchNothingOpen",
			"Nothing to research right now. Unlock prerequisites, or run qr_import_datatables if the tree is empty."));
		Msg->SetAutoWrapText(true);
		Msg->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)));
		NodeList->AddChild(Msg);
	}
}

void UQRResearchWidget::RefreshDynamic()
{
	UQRResearchComponent* Research = GetResearch();

	// Rebuild rows only when the set of open nodes changes.
	FString Sig;
	int32 Done = 0, Total = 0;
	if (Research)
	{
		for (const FQRTechNodeRuntime& RT : Research->TechNodeStates)
		{
			if (!Research->GetNodeDefinition(RT.TechNodeId)) continue;
			++Total;
			if (RT.State == EQRTechNodeState::Unlocked) ++Done;
			if (RT.State == EQRTechNodeState::ResearchPending || RT.State == EQRTechNodeState::AwaitingRefComp)
			{
				Sig += RT.TechNodeId.ToString();
				Sig += TEXT(";");
			}
		}
	}
	if (bListDirty || Sig != ListSignature)
	{
		bListDirty = false;
		ListSignature = Sig;
		RebuildList();
	}
	if (ListTitle)
	{
		ListTitle->SetText(FText::FromString(FString::Printf(TEXT("Open research  (%d of %d done)"), Done, Total)));
	}

	// Active project header.
	const FName Active = Bench ? Bench->ResearchProjectId : NAME_None;
	const UQRTechNode* ActiveNode = (Research && !Active.IsNone()) ? Research->GetNodeDefinition(Active) : nullptr;
	const FQRTechNodeRuntime* ActiveRT = (Research && !Active.IsNone()) ? Research->FindNodeRuntime(Active) : nullptr;
	if (ProjectText)
	{
		FString Body = TEXT("No project. Pick one below; crafting, harvesting and remnant study add points on their own.");
		if (ActiveNode && ActiveRT)
		{
			const TArray<FName> Missing = Research->GetMissingReferences(Active);
			const bool bPointsDone = ActiveNode->ResearchPointsRequired <= 0.0f
				|| ActiveRT->AccumulatedResearchPoints >= ActiveNode->ResearchPointsRequired;
			Body = FString::Printf(TEXT("Researching: %s  -  %d / %d"), *QRNodeName(ActiveNode, Active),
				FMath::FloorToInt(FMath::Min(ActiveRT->AccumulatedResearchPoints, ActiveNode->ResearchPointsRequired)),
				FMath::CeilToInt(ActiveNode->ResearchPointsRequired));
			if (bPointsDone && Missing.Num() > 0)
			{
				Body += TEXT("\nEffort complete - waiting for reference parts (Study Parts).");
			}
		}
		ProjectText->SetText(FText::FromString(Body));
	}
	if (ProjectBar)
	{
		float Pct = 0.0f;
		if (ActiveNode && ActiveRT && ActiveNode->ResearchPointsRequired > 0.0f)
		{
			Pct = FMath::Clamp(ActiveRT->AccumulatedResearchPoints / ActiveNode->ResearchPointsRequired, 0.0f, 1.0f);
		}
		ProjectBar->SetPercent(Pct);
	}
	if (StopButton) StopButton->SetIsEnabled(!Active.IsNone());

	// Rows: detail text + Start / Resume / Active.
	for (const FQRResearchRowRefs& R : RowRefs)
	{
		const FQRTechNodeRuntime* RT = Research ? Research->FindNodeRuntime(R.NodeId) : nullptr;
		const UQRTechNode* Node = Research ? Research->GetNodeDefinition(R.NodeId) : nullptr;
		if (!RT || !Node) continue;
		if (UTextBlock* D = R.Detail.Get())
		{
			D->SetText(FText::FromString(BuildNodeDetail(R.NodeId)));
			D->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.75f, 0.75f)));
		}
		FString Label = TEXT("Start");
		bool bEnabled = true;
		if (R.NodeId == Active)
		{
			Label = TEXT("Active");
			bEnabled = false;
		}
		else if (RT->bSupplyPaid || (Node->SupplyCost.Num() == 0 && RT->AccumulatedResearchPoints > 0.0f))
		{
			Label = TEXT("Resume");
		}
		else if (Node->SupplyCost.Num() > 0)
		{
			Label = TEXT("Pay + Start");
		}
		if (UTextBlock* L = R.ButtonLabel.Get()) L->SetText(FText::FromString(Label));
		if (UButton* B = R.Button.Get()) B->SetIsEnabled(bEnabled);
	}
}

void UQRResearchWidget::HandleProjectClicked(FName NodeId)
{
	if (!Bench) return;
	FText Reason;
	if (Bench->StartResearchProject(NodeId, Reason))
	{
		QRUISound::PlayConfirm(this);
		const UQRResearchComponent* Research = GetResearch();
		const UQRTechNode* Node = Research ? Research->GetNodeDefinition(NodeId) : nullptr;
		SetStatus(FText::Format(NSLOCTEXT("QR", "ResearchStarted", "Bench is now researching {0}."),
			FText::FromString(QRNodeName(Node, NodeId))), false);
	}
	else
	{
		QRUISound::PlayDeny(this);
		SetStatus(Reason, true);
	}
	RefreshDynamic();
}

void UQRResearchWidget::HandleStudy()
{
	if (!Bench) return;
	const int32 N = Bench->StudyReferenceParts();
	if (N > 0)
	{
		QRUISound::PlayConfirm(this);
		SetStatus(FText::Format(NSLOCTEXT("QR", "ResearchStudied",
			"Studied {0} reference part(s). The colony knows them now; the parts are kept."), FText::AsNumber(N)), false);
	}
	else
	{
		QRUISound::PlayDeny(this);
		SetStatus(NSLOCTEXT("QR", "ResearchNoParts",
			"No needed reference parts on you or in the bench. Wrecks and remnant sites hold them."), true);
	}
	RefreshDynamic();
}

void UQRResearchWidget::HandleStop()
{
	QRUISound::PlayClick(this);
	if (Bench) Bench->StopResearchProject();
	SetStatus(NSLOCTEXT("QR", "ResearchStopped", "Project stopped. Paid supplies stay paid; Resume any time."), false);
	RefreshDynamic();
}

void UQRResearchWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
