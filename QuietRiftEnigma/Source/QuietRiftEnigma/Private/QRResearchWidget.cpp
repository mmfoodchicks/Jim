#include "QRResearchWidget.h"
#include "QRFieldMenu.h"
#include "QRMenuState.h"
#include "QRItemCatalog.h"
#include "QRRecipeDefinition.h"
#include "InputCoreTypes.h"
#include "GameFramework/Pawn.h"
#include "Engine/DataTable.h"
#include "QRCraftingBench.h"
#include "QRCharacter.h"
#include "QRCraftingComponent.h"
#include "QRResearchComponent.h"
#include "QRTechNode.h"
#include "QRMicroResearchRules.h"
#include "QRPowerPiece.h"
#include "QRCartographyBoard.h"
#include "QRWashStand.h"
#include "QREscapeCraft.h"
#include "QRBuildTypes.h"
#include "QRBuildModeComponent.h"
#include "QRInventoryComponent.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "QRStudyRules.h"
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

namespace QRResearchView
{
	// The fifth tab: colony studies (micro-research).
	inline constexpr int32 StudyTab = 4;
	static const QRMicro::Def* Study(FName Id)
	{
		return Id.IsNone() ? nullptr : QRMicro::Find(std::string_view(TCHAR_TO_UTF8(*Id.ToString())));
	}
	// Why the bench has this study on its list.
	static const TCHAR* WhyListed(const UQRResearchComponent& Research,FName Id)
	{
		static const FString Words[]={ANSI_TO_TCHAR(QRStudy::Words[0]),ANSI_TO_TCHAR(QRStudy::Words[1]),ANSI_TO_TCHAR(QRStudy::Words[2]),ANSI_TO_TCHAR(QRStudy::Words[3])};
		if (Research.StudiesAsked.Contains(Id)) return *Words[3];
		const int32 Place=Research.StudyOffers.IndexOfByKey(Id);
		if (Place==INDEX_NONE) return TEXT("NOT ON THE LIST");
		return *Words[Research.StudyWhy.IsValidIndex(Place) ? FMath::Min<int32>(Research.StudyWhy[Place],2) : 0];
	}
	static FString StudyWords(const QRMicro::Def& Def, int32 Levels)
	{
		return FString(UTF8_TO_TCHAR(QRMicro::Words(Def,Levels).c_str()));
	}
	static QRMenuState::Stage StageOf(EQRTechNodeState State)
	{
		if (State==EQRTechNodeState::Unlocked) return QRMenuState::Stage::Learned;
		if (State==EQRTechNodeState::Locked) return QRMenuState::Stage::Locked;
		return QRMenuState::Stage::Open;
	}
	static FString NameOf(const UQRTechNode* Node, FName Id)
	{
		return Node && !Node->DisplayName.IsEmpty() ? Node->DisplayName.ToString() : FQRItemCatalog::PrettyName(Id);
	}
	static FString Group(const UQRTechNode* Node)
	{
		const FString Tier = StaticEnum<EQRTechTier>()->GetDisplayNameTextByValue(int64(Node->Tier)).ToString();
		const FString Family = StaticEnum<EQRResearchFamily>()->GetDisplayNameTextByValue(int64(Node->Family)).ToString();
		return Tier + TEXT("    /    ") + Family;
	}
	static FString Recipe(const UQRCraftingComponent* Craft, FName Id)
	{
		const auto* Row = Craft ? Craft->GetRecipe(Id) : nullptr;
		return Row && !Row->DisplayName.IsEmpty() ? Row->DisplayName.ToString() : FQRItemCatalog::PrettyName(Id);
	}
	// An installed build table can override the native station gate.
	// Resolve that once per list update, including stations the imported
	// research graph assigns to a different project.
	using FStations = TMap<FName,TArray<FString>>;
	static FStations Stations(const APawn* Pawn, const UQRResearchComponent* Research)
	{
		FStations Out;
		if (!Research) return Out;
		const auto* Build = Pawn ? Pawn->FindComponentByClass<UQRBuildModeComponent>() : nullptr;
		TSet<FName> Known;
		for (const auto& Spec : AQRCraftingBench::GetStationSpecs())
		{
			Known.Add(Spec.StationTag);
			Known.Add(Spec.PieceId);
			if (Build && Build->PieceCatalog && !Build->PieceCatalog->GetRowMap().Contains(Spec.PieceId)) continue;
			const FName Id = Build && Build->PieceCatalog ? Build->RequiredResearchFor(Spec.PieceId) : Spec.RequiredTechNodeId;
			if (!Id.IsNone()) Out.FindOrAdd(Id).AddUnique(Spec.DisplayName);
		}
		// Power pieces are gated like stations: list them under their project.
		for (const auto& Pair : AQRPowerPiece::Plans())
		{
			const FName Id = Build ? Build->RequiredResearchFor(Pair.Key) : Pair.Value.RequiredTechNodeId;
			if (!Id.IsNone()) Out.FindOrAdd(Id).AddUnique(Pair.Value.DisplayName.ToString());
		}
		const FName Board = Build ? Build->RequiredResearchFor(AQRCartographyBoard::PieceId()) : AQRCartographyBoard::TechId();
		if (!Board.IsNone()) Out.FindOrAdd(Board).AddUnique(AQRCartographyBoard::Plan().DisplayName.ToString());
		const FName Wash = Build ? Build->RequiredResearchFor(AQRWashStand::PieceId()) : AQRWashStand::TechId();
		if (!Wash.IsNone()) Out.FindOrAdd(Wash).AddUnique(AQRWashStand::Plan().DisplayName.ToString());
		const FName Craft = Build ? Build->RequiredResearchFor(AQREscapeCraft::PieceId()) : AQREscapeCraft::TechId();
		if (!Craft.IsNone()) Out.FindOrAdd(Craft).AddUnique(AQREscapeCraft::Plan().DisplayName.ToString());
		Known.Add(TEXT("Station.CartographyBoard"));
		for (const auto& RT : Research->TechNodeStates)
		{
			const auto* Node = Research->GetNodeDefinition(RT.TechNodeId);
			if (!Node) continue;
			for (FName Tag : Node->UnlockedStationIds)
				if (!Known.Contains(Tag)) Out.FindOrAdd(RT.TechNodeId).AddUnique(Tag.ToString().Replace(TEXT("Station."),TEXT("")));
		}
		return Out;
	}
	static const TCHAR* Label(QRMenuState::Action A)
	{
		using Choice = QRMenuState::Action;
		switch (A)
		{
		case Choice::Pay: return TEXT("Pay & start");
		case Choice::Resume: return TEXT("Resume project");
		case Choice::Start: return TEXT("Start project");
		case Choice::Active: return TEXT("In progress");
		case Choice::Learned: return TEXT("Learned");
		case Choice::Locked: return TEXT("Locked");
		case Choice::Find: return TEXT("Find materials");
		case Choice::Study: return TEXT("Needs study");
		default: return TEXT("Needs supplies");
		}
	}
}

// ─── Row button ──────────────────────────────────────────────────────

UQRResearchProjectButton::UQRResearchProjectButton()
{
	OnClicked.AddDynamic(this, &UQRResearchProjectButton::HandleClicked);
}

void UQRResearchProjectButton::HandleClicked()
{
	if (UQRResearchWidget* W = OwningWidget.Get())
	{
		if (bOthers) W->AskOtherStudies();
		else if (FilterIndex!=INDEX_NONE) W->ChooseFilter(FilterIndex);
		else W->HandleProjectClicked(NodeId,bJump);
	}
}

// ─── Widget ──────────────────────────────────────────────────────────

UQRResearchWidget::UQRResearchWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRResearchWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		QRFieldUI::Shade(WidgetTree,Canvas);
		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,1024,650,HAlign_Center,24);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		QRFieldUI::Line(WidgetTree,Column,TEXT("RESEARCH"),22,QRFieldUI::Paper,130,6);
		ProjectText = QRFieldMenu::Wrap(WidgetTree,Column,TEXT(""),14,QRFieldUI::Dawn,6);
		ProjectBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		ProjectBar->SetFillColorAndOpacity(QRFieldUI::Dawn);
		auto* Meter = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Meter->SetHeightOverride(5);
		Meter->SetContent(ProjectBar);
		Column->AddChildToVerticalBox(Meter)->SetPadding(FMargin(0,0,0,16));

		auto* Panes = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(Panes)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(412);
		Width->SetContent(Left);
		Panes->AddChildToHorizontalBox(Width)->SetPadding(FMargin(0,0,18,0));
		Search = QRFieldMenu::SearchBox(WidgetTree,Left,TEXT("Find research, recipes or stations"));
		Search->OnTextChanged.AddDynamic(this,&UQRResearchWidget::HandleSearch);
		Filters = QRFieldMenu::Tabs<UQRResearchProjectButton>(WidgetTree,Left,this,
			{TEXT("Open"),TEXT("Locked"),TEXT("Learned"),TEXT("All"),TEXT("Studies")});
		ListTitle = QRFieldUI::Line(WidgetTree,Left,TEXT(""),12,QRFieldUI::Soft,15,8);
		NodeList = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Left->AddChildToVerticalBox(NodeList)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		auto* Page = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Page->SetBrushColor(QRFieldUI::Well);
		Page->SetPadding(FMargin(18,14));
		Panes->AddChildToHorizontalBox(Page)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		DetailScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Details = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Page->SetContent(DetailScroll);
		DetailScroll->AddChild(Details);

		StatusText = QRFieldMenu::Wrap(WidgetTree,Column,TEXT(""),12,QRFieldUI::Soft,8);
		CastChecked<UVerticalBoxSlot>(StatusText->Slot)->SetPadding(FMargin(0,10,0,8));
		auto* Actions = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(Actions);
		StartButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		QRFieldUI::Style(StartButton,QRFieldUI::Action,10,9);
		StartLabel = QRFieldMenu::Caption(WidgetTree,StartButton,TEXT("Select a project"));
		StartButton->SetIsEnabled(false);
		Actions->AddChildToHorizontalBox(StartButton)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		StudyButton = QRFieldMenu::Control(WidgetTree,Actions,TEXT("Study parts"),QRFieldUI::Well);
		StudyButton->SetToolTipText(FText::FromString(TEXT("Study all available reference parts. You keep the parts.")));
		StopButton = QRFieldMenu::Control(WidgetTree,Actions,TEXT("Stop active project"),QRFieldUI::Well);
		CloseButton = QRFieldMenu::Control(WidgetTree,Actions,TEXT("Close"),QRFieldUI::Well);
		StartButton->OnClicked.AddDynamic(this,&UQRResearchWidget::HandleStart);
		StudyButton->OnClicked.AddDynamic(this,&UQRResearchWidget::HandleStudy);
		StopButton->OnClicked.AddDynamic(this,&UQRResearchWidget::HandleStop);
		CloseButton->OnClicked.AddDynamic(this,&UQRResearchWidget::HandleClose);
	}
	return Super::RebuildWidget();
}

void UQRResearchWidget::Bind(AQRCraftingBench* InBench)
{
	Bench = InBench;
	Selected = Bench ? Bench->ResearchProjectId : NAME_None;
	if (QRResearchView::Study(Selected) && Filters)
	{
		FilterIndex = QRResearchView::StudyTab;
		QRFieldMenu::Highlight(Filters,FilterIndex);
	}
	DetailSignature.Reset();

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

	if (NoticeSource.IsValid()) NoticeSource->OnNotice.Remove(NoticeHandle);
	NoticeSource = Bench ? Bench->Crafting.Get() : nullptr;
	if (NoticeSource.IsValid())
		NoticeHandle = NoticeSource->OnNotice.AddUObject(this, &UQRResearchWidget::HandleNotice);

	bListDirty = true;
	SetStatus(FText::GetEmpty(), false);
	RefreshDynamic();
}

UQRResearchComponent* UQRResearchWidget::GetResearch() const
{
	return IsValid(Bench.Get()) ? Bench->GetResearch() : nullptr;
}

void UQRResearchWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry, DeltaTime);
	RefreshAccum += DeltaTime;
	if (RefreshAccum >= 0.5f)
	{
		RefreshAccum = 0.0f;
		// The bench was left behind or taken apart.
		const APawn* Me = GetOwningPlayerPawn();
		if (!Me || !IsValid(Bench) || !Bench->Crafting || !Bench->Crafting->IsWithinReachOf(*Me))
		{
			HandleClose();
			return;
		}
		RefreshDynamic();
	}
}

void UQRResearchWidget::SetStatus(const FText& Msg, bool bError)
{
	if (!StatusText) return;
	StatusText->SetText(Msg.IsEmpty() ? FText::FromString(TEXT("Select a project to inspect it. You keep any parts you study.")) : Msg);
	StatusText->SetColorAndOpacity(FSlateColor(bError ? QRFieldUI::Alert : Msg.IsEmpty() ? QRFieldUI::Soft : QRFieldUI::Ice));
}

void UQRResearchWidget::HandleSearch(const FText& Text)
{
	Query = Text.ToString().TrimStartAndEnd();
	bListDirty = true;
	RefreshDynamic();
}

void UQRResearchWidget::ChooseFilter(int32 Index)
{
	FilterIndex = Index;
	QRFieldMenu::Highlight(Filters,Index);
	QRUISound::PlayClick(this);
	bListDirty = true;
	RefreshDynamic();
}

FReply UQRResearchWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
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

void UQRResearchWidget::RebuildList()
{
	if (!NodeList || !ListTitle) return;
	const float Offset = bListDirty ? 0.f : NodeList->GetScrollOffset();
	NodeList->ClearChildren();
	const auto* Research = GetResearch();
	const auto Stations = QRResearchView::Stations(GetOwningPlayerPawn(),Research);
	TArray<FName> Nodes;
	int32 Total = 0, Done = 0;
	if (Research && FilterIndex==QRResearchView::StudyTab)
	{
		RebuildStudies();
		NodeList->SetScrollOffset(Offset);
		return;
	}
	if (Research)
	{
		for (const auto& RT : Research->TechNodeStates)
		{
			const FName Id = RT.TechNodeId;
			const auto* Node = Research->GetNodeDefinition(Id);
			if (!Node) continue;
			++Total;
			if (RT.State==EQRTechNodeState::Unlocked) ++Done;
			if (!QRMenuState::ResearchTab(FilterIndex,QRResearchView::StageOf(RT.State))) continue;
			if (!Query.IsEmpty())
			{
				bool bMatch = QRResearchView::NameOf(Node,Id).Contains(Query) || QRResearchView::Group(Node).Contains(Query);
				if (const auto* Names = Stations.Find(Id))
					for (const FString& Name : *Names)
						if (Name.Contains(Query)) { bMatch = true; break; }
				if (!bMatch)
					for (FName Recipe : Node->UnlockedRecipeIds)
						if (QRResearchView::Recipe(Bench->Crafting,Recipe).Contains(Query)) { bMatch = true; break; }
				if (!bMatch) continue;
			}
			Nodes.Add(Id);
		}
	}
	Nodes.Sort([Research](FName A,FName B)
	{
		const auto* First = Research->GetNodeDefinition(A);
		const auto* Second = Research->GetNodeDefinition(B);
		if (First->Tier!=Second->Tier) return First->Tier<Second->Tier;
		const FString L = QRResearchView::NameOf(First,A), R = QRResearchView::NameOf(Second,B);
		return L==R ? A.LexicalLess(B) : L<R;
	});
	ListTitle->SetText(FText::FromString(FString::Printf(TEXT("%d shown     •     %d / %d learned"),Nodes.Num(),Done,Total)));
	if (!Nodes.Contains(Selected))
	{
		// Never replace a just-completed project with a payable one
		// beneath the player's pointer on an automatic refresh.
		Selected = bListDirty && Nodes.Num() ? Nodes[0] : NAME_None;
		if (DetailScroll) DetailScroll->ScrollToStart();
	}
	if (Nodes.IsEmpty())
	{
		auto* Empty = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Empty,14,QRFieldUI::Soft);
		Empty->SetAutoWrapText(true);
		Empty->SetText(FText::FromString(Total ? TEXT("No matches here. Try All or clear the search.") :
			TEXT("No research records available.")));
		NodeList->AddChild(Empty);
	}
	for (FName Id : Nodes)
	{
		const auto* Node = Research->GetNodeDefinition(Id);
		auto* B = WidgetTree->ConstructWidget<UQRResearchProjectButton>(UQRResearchProjectButton::StaticClass());
		B->OwningWidget = this;
		B->NodeId = Id;
		QRFieldUI::Style(B,Id==Selected ? QRFieldUI::Action : QRFieldUI::Well,13,9);
		auto* Block = QRFieldMenu::Card(WidgetTree,B);
		const auto State = Research->GetTechNodeState(Id);
		const TCHAR* Tag = State==EQRTechNodeState::Unlocked ? TEXT("LEARNED") :
			State==EQRTechNodeState::Locked ? TEXT("LOCKED") : Bench->ResearchProjectId==Id ? TEXT("ACTIVE") : TEXT("OPEN");
		QRFieldMenu::Wrap(WidgetTree,Block,FString(Tag)+TEXT("    /    ")+QRResearchView::Group(Node),10,
			State==EQRTechNodeState::Locked ? QRFieldUI::Dawn : QRFieldUI::Ice,4,45);
		QRFieldMenu::Wrap(WidgetTree,Block,QRResearchView::NameOf(Node,Id),14,QRFieldUI::Paper);
		auto* Space = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Space->SetBrushColor(FLinearColor::Transparent);
		Space->SetPadding(FMargin(0,0,4,5));
		Space->SetContent(B);
		NodeList->AddChild(Space);
	}
	NodeList->SetScrollOffset(Offset);
}

void UQRResearchWidget::RebuildStudies()
{
	// Colony studies: small bonuses for everyone, bought one level at a time.
	const auto* Research = GetResearch();
	TArray<FName> Shown;
	int32 Levels = 0, Most = 0;
	for (const QRMicro::Def& Def : QRMicro::Table)
	{
		if (!Def.Live) continue;   // nothing reads it yet: not sold
		const FName Id(Def.Id);
		const int32 Have = Research->GetMicroResearchStacks(Id);
		Levels += Have;
		Most += Def.MaxLevels;
		const FString Name(UTF8_TO_TCHAR(Def.Name));
		if (!Query.IsEmpty() && !Name.Contains(Query) && !FString(UTF8_TO_TCHAR(Def.What)).Contains(Query)) continue;
		// What can be started or is under way; a search shows the finished ones too.
		if (Have<=0 && !Research->IsStudyOffered(Id) && !Research->IsMicroPaid(Id)) continue;
		Shown.Add(Id);
	}
	const auto Rank = [Research](FName Id)
	{
		const int32 Place = Research->StudyOffers.IndexOfByKey(Id);
		return !Research->bStudyChoice ? 0 : Research->IsMicroPaid(Id) ? 0 : Research->StudiesAsked.Contains(Id) ? 1 : Place!=INDEX_NONE ? 2+Place : 9;
	};
	Shown.StableSort([&Rank](const FName& A,const FName& B) { return Rank(A)<Rank(B); });
	if (Research->bStudyChoice && Query.IsEmpty())
	{
		auto* Others = WidgetTree->ConstructWidget<UQRResearchProjectButton>(UQRResearchProjectButton::StaticClass());
		Others->OwningWidget = this;
		Others->bOthers = true;
		Others->SetIsEnabled(Research->StudyOthersLeft>0);
		QRFieldUI::Style(Others,QRFieldUI::Ink,13,9);
		QRFieldMenu::Wrap(WidgetTree,QRFieldMenu::Card(WidgetTree,Others),Research->StudyOthersLeft>0
			? FString::Printf(TEXT("Show three other studies    /    %d left today"),Research->StudyOthersLeft)
			: FString(TEXT("Show three other studies    /    Again tomorrow")),12,QRFieldUI::Paper);
		auto* Room = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Room->SetBrushColor(FLinearColor::Transparent);
		Room->SetPadding(FMargin(0,0,4,10));
		Room->SetContent(Others);
		NodeList->AddChild(Room);
	}
	ListTitle->SetText(FText::FromString(FString::Printf(TEXT("%d shown     •     %d / %d levels studied"),Shown.Num(),Levels,Most)));
	if (!Shown.Contains(Selected)) Selected = bListDirty && Shown.Num() ? Shown[0] : NAME_None;
	if (Shown.IsEmpty())
	{
		auto* Empty = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Empty,14,QRFieldUI::Soft);
		Empty->SetAutoWrapText(true);
		Empty->SetText(FText::FromString(TEXT("No matches here. Clear the search.")));
		NodeList->AddChild(Empty);
	}
	for (FName Id : Shown)
	{
		const QRMicro::Def& Def = *QRResearchView::Study(Id);
		const int32 Have = Research->GetMicroResearchStacks(Id);
		auto* B = WidgetTree->ConstructWidget<UQRResearchProjectButton>(UQRResearchProjectButton::StaticClass());
		B->OwningWidget = this;
		B->NodeId = Id;
		QRFieldUI::Style(B,Id==Selected ? QRFieldUI::Action : QRFieldUI::Well,13,9);
		auto* Block = QRFieldMenu::Card(WidgetTree,B);
		const TCHAR* Tag = Have>=Def.MaxLevels ? TEXT("COMPLETE") : Bench->ResearchProjectId==Id ? TEXT("ACTIVE") :
			Research->IsMicroPaid(Id) ? TEXT("PAID") : !Research->bStudyChoice ? TEXT("OPEN") : QRResearchView::WhyListed(*Research,Id);
		QRFieldMenu::Wrap(WidgetTree,Block,FString::Printf(TEXT("%s    /    LEVEL %d OF %d"),Tag,Have,Def.MaxLevels),10,QRFieldUI::Ice,4,45);
		QRFieldMenu::Wrap(WidgetTree,Block,FString(UTF8_TO_TCHAR(Def.Name)),14,QRFieldUI::Paper);
		auto* Space = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Space->SetBrushColor(FLinearColor::Transparent);
		Space->SetPadding(FMargin(0,0,4,5));
		Space->SetContent(B);
		NodeList->AddChild(Space);
	}
}

void UQRResearchWidget::RefreshStudyDetail(const UQRResearchComponent* Research)
{
	const QRMicro::Def& Def = *QRResearchView::Study(Selected);
	const auto* Craft = Bench->Crafting.Get();
	const int32 Have = Research->GetMicroResearchStacks(Selected);
	const bool bPaid = Research->IsMicroPaid(Selected);
	const bool bActive = Bench->ResearchProjectId==Selected;
	const bool bDone = Have>=Def.MaxLevels;
	const bool bListed = Research->IsStudyOffered(Selected);
	bool bStocked = true;
	TArray<FString> Costs;
	for (const QRMicro::Cost& Part : Def.Costs)
	{
		if (!Part.Item) continue;
		const FName ItemId(Part.Item);
		const int32 Held = Craft ? Craft->GetAvailableCount(ItemId) : 0;
		if (Held<FMath::Max(1,Part.Count)) bStocked = false;
		Costs.Add(Part.Count>0
			? FString::Printf(TEXT("%s    %d / %d"),*FQRItemCatalog::DisplayNameOf(ItemId).ToString(),Held,Part.Count)
			: FQRItemCatalog::DisplayNameOf(ItemId).ToString()+(Held>0 ? TEXT("    •    Here, kept") : TEXT("    •    Bring one, it is kept")));
	}
	const TCHAR* Label = bDone ? TEXT("Complete") : bActive ? TEXT("In progress") : bPaid ? TEXT("Resume study") :
		!bListed ? TEXT("Not on the list") : bStocked ? TEXT("Pay & study next level") : TEXT("Needs supplies");
	StartLabel->SetText(FText::FromString(Label));
	StartButton->SetIsEnabled(!bDone && !bActive && (bPaid || (bStocked && bListed)));
	const FString Points = bPaid ? FString::Printf(TEXT("Effort    %d / %d points"),
		FMath::FloorToInt(FMath::Min(Research->GetMicroPoints(Selected),Def.Points)),FMath::CeilToInt(Def.Points)) :
		FString::Printf(TEXT("Each level takes %d points at a Research Bench."),FMath::CeilToInt(Def.Points));
	FString Sig = FString::Printf(TEXT("S|%s|%d|%d|%d|%d|%d|"),*Selected.ToString(),Have,int32(bPaid),int32(bActive),int32(bStocked),int32(bListed))
		+FString::Join(Costs,TEXT("|"));
	if (Sig==DetailSignature)
	{
		if (Effort && Effort->GetText().ToString()!=Points) Effort->SetText(FText::FromString(Points));
		return;
	}
	DetailSignature = MoveTemp(Sig);
	Details->ClearChildren();
	auto Heading = [&](const TCHAR* Text)
	{
		Details->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,1))->SetPadding(FMargin(0,7));
		QRFieldMenu::Wrap(WidgetTree,Details,Text,11,QRFieldUI::Ice,6,90);
	};
	QRFieldMenu::Wrap(WidgetTree,Details,FString(UTF8_TO_TCHAR(Def.Name)),19,QRFieldUI::Paper,5);
	QRFieldMenu::Wrap(WidgetTree,Details,TEXT("A colony study. Every player and colonist gets the bonus, and it is kept in the save."),13,QRFieldUI::Soft,5);
	Heading(TEXT("EFFECT"));
	QRFieldMenu::Wrap(WidgetTree,Details,QRResearchView::StudyWords(Def,Have),14,Have>0 ? QRFieldUI::Dawn : QRFieldUI::Paper,5);
	Effort = bDone ? nullptr : QRFieldMenu::Wrap(WidgetTree,Details,Points,13,QRFieldUI::Dawn,5);
	if (!bDone)
	{
		Heading(TEXT("SUPPLIES FOR THE NEXT LEVEL"));
		if (bPaid) QRFieldMenu::Wrap(WidgetTree,Details,TEXT("Paid. Stopping keeps the payment."),13,QRFieldUI::Ice,5);
		else
		{
			QRFieldMenu::Wrap(WidgetTree,Details,TEXT("Taken when you start    /    Have vs. need"),12,QRFieldUI::Soft,5);
			for (const FString& Cost : Costs) QRFieldMenu::Wrap(WidgetTree,Details,Cost,13,QRFieldUI::Paper,5);
		}
	}
}

void UQRResearchWidget::HandleProjectClicked(FName NodeId, bool bJump)
{
	const auto* Research = GetResearch();
	if (!Research || (!Research->GetNodeDefinition(NodeId) && !QRResearchView::Study(NodeId)) || !DetailScroll || !NodeList) return;
	QRUISound::PlayClick(this);
	Selected = NodeId;
	if (bJump)
	{
		FilterIndex = 3;
		QRFieldMenu::Highlight(Filters,FilterIndex);
		Query.Reset();
		if (Search && !Search->GetText().IsEmpty()) Search->SetText(FText::GetEmpty());
		RebuildList();
	}
	SetStatus(FText::GetEmpty(),false);
	DetailScroll->ScrollToStart();
	for (int32 I=0; I<NodeList->GetChildrenCount(); ++I)
	{
		auto* Frame = Cast<UBorder>(NodeList->GetChildAt(I));
		auto* B = Frame ? Cast<UQRResearchProjectButton>(Frame->GetContent()) : nullptr;
		if (!B) continue;
		QRFieldUI::Style(B,B->NodeId==NodeId ? QRFieldUI::Action : QRFieldUI::Well,13,9);
		if (bJump && B->NodeId==NodeId)
		{
			NodeList->ScrollWidgetIntoView(Frame,false);
			B->SetKeyboardFocus();
		}
	}
	RefreshDetail();
}

void UQRResearchWidget::RefreshDynamic()
{
	if (!ProjectText || !ProjectBar || !StopButton || !StudyButton) return;
	const auto* Research = GetResearch();
	const FName Active = Research ? Bench->ResearchProjectId : NAME_None;
	const auto* Node = Research ? Research->GetNodeDefinition(Active) : nullptr;
	const auto* RT = Research ? Research->FindNodeRuntime(Active) : nullptr;
	FString Sig = Active.ToString();
	if (Research)
		for (const auto& Entry : Research->TechNodeStates)
			Sig += FString::Printf(TEXT("|%s/%d"),*Entry.TechNodeId.ToString(),int32(Entry.State));
	if (Research)
		for (const auto& Entry : Research->MicroResearchStates)
			Sig += FString::Printf(TEXT("|%s/%d/%d"),*Entry.MicroResearchId.ToString(),Entry.CompletedStacks,int32(Entry.bIsQueued));
	if (Research)
	{
		Sig += FString::Printf(TEXT("|%d|%d"),int32(Research->bStudyChoice),Research->StudyOthersLeft);
		for (FName Id : Research->StudyOffers) Sig += TEXT("|")+Id.ToString();
		for (FName Id : Research->StudiesAsked) Sig += TEXT("?")+Id.ToString();
	}
	if (bListDirty || Sig!=ListSignature)
	{
		ListSignature = MoveTemp(Sig);
		RebuildList();
		bListDirty = false;
	}
	FString Header = TEXT("Bench idle    /    Crafting, harvesting and remnant study also earn research points.");
	float Fraction = 0.f;
	if (Node && RT)
	{
		Header = TEXT("Active    /    ")+QRResearchView::NameOf(Node,Active);
		const float Goal = Node->ResearchPointsRequired;
		if (Goal>0)
		{
			Fraction = QRFieldGeometry::Fraction(RT->AccumulatedResearchPoints,Goal);
			Header += FString::Printf(TEXT("    •    %d / %d points"),FMath::FloorToInt(FMath::Min(RT->AccumulatedResearchPoints,Goal)),FMath::CeilToInt(Goal));
		}
		if (RT->AccumulatedResearchPoints>=Goal)
		{
			if (!Research->GetMissingDiscoveries(Active).IsEmpty()) Header += TEXT("    •    Find materials");
			else if (!Research->GetMissingReferences(Active).IsEmpty()) Header += TEXT("    •    Study parts");
		}
	}
	if (const QRMicro::Def* Def = Research ? QRResearchView::Study(Active) : nullptr)
	{
		const float Points = Research->GetMicroPoints(Active);
		Fraction = QRFieldGeometry::Fraction(Points,Def->Points);
		Header = FString::Printf(TEXT("Active study    /    %s, level %d    •    %d / %d points"),UTF8_TO_TCHAR(Def->Name),
			Research->GetMicroResearchStacks(Active)+1,FMath::FloorToInt(FMath::Min(Points,Def->Points)),FMath::CeilToInt(Def->Points));
	}
	ProjectText->SetText(FText::FromString(Header));
	ProjectBar->SetPercent(Fraction);
	StopButton->SetIsEnabled(!Active.IsNone());
	StudyButton->SetIsEnabled(Research && Bench->Crafting);
	RefreshDetail();
}

void UQRResearchWidget::RefreshDetail()
{
	if (!Details || !StartLabel || !StartButton) return;
	const auto* Research = GetResearch();
	const auto* Node = Research ? Research->GetNodeDefinition(Selected) : nullptr;
	const auto* RT = Research ? Research->FindNodeRuntime(Selected) : nullptr;
	if (Research && QRResearchView::Study(Selected))
	{
		RefreshStudyDetail(Research);
		return;
	}
	if (!Node || !RT)
	{
		StartButton->SetIsEnabled(false);
		StartLabel->SetText(FText::FromString(TEXT("Select a project")));
		if (DetailSignature!=TEXT("-"))
		{
			DetailSignature = TEXT("-");
			Effort = nullptr;
			Details->ClearChildren();
			QRFieldMenu::Wrap(WidgetTree,Details,TEXT("Choose a project to see requirements and unlocks."),15,QRFieldUI::Soft);
		}
		return;
	}
	const auto Missing = Research->GetMissingReferences(Selected);
	const auto Discoveries = Research->GetMissingDiscoveries(Selected);
	const auto* Craft = Bench->Crafting.Get();
	bool bStocked = true;
	FString Sig = Selected.ToString()+TEXT("|")+ListSignature;
	TArray<FString> Costs, Parts;
	for (const auto& Cost : Node->SupplyCost)
	{
		const int32 Have = Craft ? Craft->GetAvailableCount(Cost.ItemId) : 0;
		if (Have<Cost.Quantity) bStocked = false;
		Costs.Add(FString::Printf(TEXT("%s    %d / %d"),*FQRItemCatalog::DisplayNameOf(Cost.ItemId).ToString(),Have,Cost.Quantity));
	}
	for (FName Id : Node->GetAllReferenceIds())
	{
		const bool bHeld = Craft && Craft->GetAvailableCount(Id)>0;
		Parts.Add(FQRItemCatalog::DisplayNameOf(Id).ToString()+
			(!Missing.Contains(Id) ? TEXT("    •    Studied") : bHeld ? TEXT("    •    Ready to study") : TEXT("    •    Missing")));
	}
	const bool Unpaid = !Costs.IsEmpty() && !RT->bSupplyPaid;
	const auto Choice = QRMenuState::Project(QRResearchView::StageOf(RT->State),Bench->ResearchProjectId==Selected,
		Unpaid,bStocked,RT->AccumulatedResearchPoints,Node->ResearchPointsRequired,RT->bSupplyPaid,!Discoveries.IsEmpty(),!Missing.IsEmpty());
	StartLabel->SetText(FText::FromString(QRResearchView::Label(Choice)));
	StartButton->SetIsEnabled(QRMenuState::CanStart(Choice));
	Sig += FString::Printf(TEXT("|%d/%d"),int32(Choice),int32(RT->bSupplyPaid));
	if (Unpaid) Sig += FString::Join(Costs,TEXT("|"));
	Sig += FString::Join(Parts,TEXT("|"));
	for (FName Id : Discoveries) Sig += TEXT("|")+Id.ToString();
	const float Goal = Node->ResearchPointsRequired;
	const FString Points = Goal>0 ? FString::Printf(TEXT("Effort    %d / %d points"),
		FMath::FloorToInt(FMath::Min(RT->AccumulatedResearchPoints,Goal)),FMath::CeilToInt(Goal)) : FString();
	if (Sig==DetailSignature)
	{
		if (Effort && Effort->GetText().ToString()!=Points) Effort->SetText(FText::FromString(Points));
		return;
	}
	DetailSignature = MoveTemp(Sig);
	Details->ClearChildren();
	auto Line = [&](const FString& Text,FLinearColor Color,int32 Size=13)
	{
		return QRFieldMenu::Wrap(WidgetTree,Details,Text,Size,Color,5);
	};
	auto Heading = [&](const TCHAR* Text)
	{
		Details->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,1))->SetPadding(FMargin(0,7));
		QRFieldMenu::Wrap(WidgetTree,Details,Text,11,QRFieldUI::Ice,6,90);
	};
	Line(QRResearchView::NameOf(Node,Selected),QRFieldUI::Paper,19);
	// Older authored Field Notes sometimes claim a station that the
	// installed build table assigns elsewhere. Use the live unlocks below.
	if (!Node->RequiredDiscoveries.IsEmpty() && Goal<=0 && Costs.IsEmpty() && Parts.IsEmpty())
		Line(TEXT("Pick up each listed material to complete your field notes."),QRFieldUI::Soft);
	else if (!Node->Description.IsEmpty()) Line(Node->Description.ToString(),QRFieldUI::Soft);
	Effort = Goal>0 ? Line(Points,QRFieldUI::Dawn) : nullptr;
	auto Link = [&](FName Id)
	{
		auto* Target = Research->GetNodeDefinition(Id);
		auto* Button = WidgetTree->ConstructWidget<UQRResearchProjectButton>(UQRResearchProjectButton::StaticClass());
		Button->NodeId = Id;
		Button->OwningWidget = this;
		Button->bJump = true;
		Button->SetIsEnabled(Target!=nullptr);
		QRFieldUI::Style(Button,QRFieldUI::Ink,10,6);
		const FString State = Research->IsTechUnlocked(Id) ? TEXT("Learned") :
			Research->GetTechNodeState(Id)==EQRTechNodeState::Locked ? TEXT("Locked") : TEXT("Open");
		QRFieldMenu::Wrap(WidgetTree,QRFieldMenu::Card(WidgetTree,Button),QRResearchView::NameOf(Target,Id)+TEXT("    /    ")+State,
			12,QRFieldUI::Paper);
		Details->AddChildToVerticalBox(Button)->SetPadding(FMargin(0,0,0,4));
	};
	if (!Node->Prerequisites.IsEmpty())
	{
		Heading(TEXT("PREREQUISITES"));
		for (FName Id : Node->Prerequisites) Link(Id);
	}
	if (!Node->RequiredDiscoveries.IsEmpty())
	{
		Heading(TEXT("FIELD NOTES"));
		for (FName Id : Node->RequiredDiscoveries)
			Line(FQRItemCatalog::DisplayNameOf(Id).ToString()+(Discoveries.Contains(Id) ? TEXT("    •    Pick up") : TEXT("    •    Found")),
				Discoveries.Contains(Id) ? QRFieldUI::Dawn : QRFieldUI::Paper);
	}
	if (!Costs.IsEmpty())
	{
		Heading(TEXT("SUPPLIES"));
		if (RT->bSupplyPaid) Line(TEXT("Paid in full"),QRFieldUI::Ice);
		else if (RT->State==EQRTechNodeState::Unlocked) Line(TEXT("No payment needed"),QRFieldUI::Ice);
		else
		{
			Line(TEXT("Consumed once when you start    /    Have vs. need"),QRFieldUI::Soft,12);
			for (const auto& Cost : Costs) Line(Cost,QRFieldUI::Paper);
		}
	}
	if (!Parts.IsEmpty())
	{
		Heading(TEXT("REFERENCE PARTS    /    KEPT"));
		for (const auto& Part : Parts) Line(Part,QRFieldUI::Paper);
	}
	const auto Stations = QRResearchView::Stations(GetOwningPlayerPawn(),Research).FindRef(Selected);
	if (!Stations.IsEmpty() || !Node->UnlockedRecipeIds.IsEmpty())
	{
		Heading(TEXT("UNLOCKS"));
		for (const auto& Station : Stations) Line(Station,QRFieldUI::Dawn);
		for (FName Id : Node->UnlockedRecipeIds) Line(QRResearchView::Recipe(Craft,Id),QRFieldUI::Paper);
	}
	bool bFirst = true;
	for (const auto& Next : Research->TechNodeStates)
	{
		const auto* Child = Research->GetNodeDefinition(Next.TechNodeId);
		if (!Child || !Child->Prerequisites.Contains(Selected)) continue;
		if (bFirst) { Heading(TEXT("LEADS TO")); bFirst = false; }
		Link(Next.TechNodeId);
	}
}

void UQRResearchWidget::HandleStart()
{
	if (!IsValid(Bench.Get()) || Selected.IsNone() || !StartButton || !StartButton->GetIsEnabled()) return;
	SendCommand(AQRCraftingBench::CmdResearchStart(),Selected);
}

void UQRResearchWidget::AskOtherStudies()
{
	SendCommand(AQRCraftingBench::CmdResearchOthers(),NAME_None);
}

void UQRResearchWidget::SendCommand(FName Command, FName Arg)
{
	// Host: runs now. Guest: goes to the host through the guest's own
	// hand-crafting component. The answer arrives in HandleNotice both ways,
	// and the bench acts for THIS player's pack.
	if (!IsValid(Bench.Get()) || !Bench->Crafting) return;
	const AQRCharacter* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	Bench->Crafting->RequestCommand(Command,Arg,Player ? Player->HandCrafting.Get() : nullptr);
}

void UQRResearchWidget::HandleNotice(FName Command, const FText& Message, bool bFailed)
{
	if (bFailed) QRUISound::PlayDeny(this);
	else QRUISound::PlayConfirm(this);
	if (!Message.IsEmpty()) SetStatus(Message,bFailed);
	bListDirty = true;
	RefreshDynamic();
}

void UQRResearchWidget::NativeDestruct()
{
	if (NoticeSource.IsValid()) NoticeSource->OnNotice.Remove(NoticeHandle);
	NoticeSource.Reset();
	Super::NativeDestruct();
}

void UQRResearchWidget::HandleStudy()
{
	SendCommand(AQRCraftingBench::CmdResearchStudy(),NAME_None);
}

void UQRResearchWidget::HandleStop()
{
	SendCommand(AQRCraftingBench::CmdResearchStop(),NAME_None);
}

void UQRResearchWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
