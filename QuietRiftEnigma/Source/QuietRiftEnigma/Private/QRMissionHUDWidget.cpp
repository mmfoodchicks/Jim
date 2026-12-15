#include "QRMissionHUDWidget.h"
#include "QRFieldUI.h"
#include "QRFirstSteps.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRCraftingComponent.h"
#include "QRRecipeDefinition.h"
#include "QRResearchComponent.h"
#include "QRItemCatalog.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "QRMissionDirector.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

namespace QRFirstSteps
{
	struct Goal { FString Title, Amount, Help; };

	static int32 Ingredient(const FQRRecipeTableRow* Row, FName Id, int32 Fallback)
	{
		if (!Row) return Fallback;
		int32 Total = 0;
		for (const auto& Input : Row->GetIngredients())
			if (Input.ItemId==Id) Total += Input.Quantity;
		return Total;
	}

	static Goal Objective(AQRCharacter* Player, AQRGameMode* GM)
	{
		auto* Craft = Player->HandCrafting.Get();
		const auto* Pack = Player->Inventory.Get();
		const auto* GS = GM->GetWorld()->GetGameState();
		const auto* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
		const FName RopeId(TEXT("RC_HAND_BINDING_ROPE"));
		const FName PickId(TEXT("RC_HAND_STONE_PICK"));
		const FName AxeId(TEXT("RC_HAND_STONE_AXE"));
		Supplies S;
		S.PickMade = GM->IsMissionComplete(TEXT("FIELD_STONE_PICK"));
		S.WoodCollected = GM->IsMissionComplete(TEXT("FIELD_FIRST_LOG"));
		S.HasAxe = Pack->HasItem(TEXT("WPN_STONE_AXE"));
		const FName ToolId = S.PickMade ? AxeId : PickId;
		const FString Tool = S.PickMade ? TEXT("stone axe") : TEXT("stone pick");
		const FName Current = Craft->CurrentRecipeId;
		if (Current==ToolId || Current==RopeId || Current==AxeId)
		{
			const TCHAR* Making = Current==PickId ? TEXT("stone pick") : Current==AxeId ? TEXT("stone axe") : TEXT("cordage");
			return {FString::Printf(TEXT("Making %s"),Making),
				FString::Printf(TEXT("%d s"),FMath::CeilToInt(Craft->CurrentTaskTimeRemaining)),
				TEXT("Hand crafting continues while you explore.")};
		}

		const auto* Recipe = Craft->GetRecipe(ToolId);
		const Cost Need = {Ingredient(Recipe,TEXT("MAT_BRANCH"),2),
			Ingredient(Recipe,TEXT("MAT_STONE_CHUNK"),S.PickMade ? 2 : 3),
			Ingredient(Craft->GetRecipe(RopeId),TEXT("MAT_FIBER_BUNDLE"),3),
			Ingredient(Recipe,TEXT("MAT_BINDING_ROPE"),1)};
		S.Sticks = Pack->CountItem(TEXT("MAT_BRANCH"));
		S.Stones = Pack->CountItem(TEXT("MAT_STONE_CHUNK"));
		S.Fiber = Pack->CountItem(TEXT("MAT_FIBER_BUNDLE"));
		S.Rope = Pack->CountItem(TEXT("MAT_BINDING_ROPE"));
		S.Knapping = !Research || Research->IsTechUnlocked(TEXT("TN_PRIM_KNAPPING")) ||
			Research->GetCodexState(TEXT("MAT_SPARKSTONE_SHARD"))>=EQRCodexDiscoveryState::Observed;
		S.Cordage = !Research || Research->IsTechUnlocked(TEXT("TN_PRIM_CORDAGE"));
		const Step Action = Next(S,Need);
		auto Count = [](int32 Have,int32 Want){ return FString::Printf(TEXT("%d / %d"),Have,Want); };
		const FString Target = FString(TEXT("For your "))+Tool+TEXT(". ");
		switch (Action)
		{
		case Step::Sticks: return {TEXT("Collect sticks"),Count(S.Sticks,Need.Sticks),Target+TEXT("Press F on fallen sticks or take twigs from a tree.")};
		case Step::Stones: return {TEXT("Gather stone chunks"),Count(S.Stones,Need.Stones),Target+TEXT("Look down near the pod. Press F on loose stones.")};
		case Step::Sparkstone: return {TEXT("Discover sparkstone"),TEXT("0 / 1"),TEXT("Check loose stones within six metres of the pod for a shard.")};
		case Step::Fiber: return {TEXT("Gather plant fiber"),Count(S.Fiber,Need.Fiber),TEXT("Press F on a fern or a fiber plant to gather material for cordage.")};
		case Step::Wood: return {TEXT("Collect a log"),TEXT("0 / 1"),TEXT("Equip your stone axe in I. Press F at a harvestable tree to cut timber.")};
		default: break;
		}
		const bool bRope = Action==Step::Cordage;
		const FName NextRecipe = bRope ? RopeId : ToolId;
		const FString Task = bRope ? FString(TEXT("Twist Cordage")) : FString(TEXT("Craft a "))+Tool;
		FText Why;
		if (!Craft->CanCraft(NextRecipe,Why))
			return {Task,TEXT("B"),Why.ToString()};
		if (!Craft->RecipeQueue.IsEmpty() && Craft->bIsBlocked)
			return {Task,TEXT("B"),TEXT("Check the blocked recipe at the front of your hand crafting queue.")};
		if (Craft->RecipeQueue.Contains(NextRecipe))
			return {Task,TEXT("Queued"),TEXT("Open hand crafting with B to check the queue.")};
		return {Task,TEXT("B"),bRope ? TEXT("Open hand crafting and twist fiber into binding rope.") :
			TEXT("All supplies ready. Open hand crafting and make the tool.")};
	}
}

TSharedRef<SWidget> UQRMissionHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		MissionPanel = Panel;
		Panel->SetBrushColor(QRFieldUI::Glass);
		Panel->SetPadding(FMargin(16,12));
		QRFieldUI::Dock(WidgetTree,Canvas,Panel,QRFieldGeometry::Objectives,HAlign_Right,VAlign_Top);

		MissionList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Limit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetWidthOverride(310);
		auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Limit->SetContent(Stack);
		Heading = QRFieldUI::Line(WidgetTree,Stack,TEXT("MISSIONS"),11,QRFieldUI::Dawn,150,7);
		Stack->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,FLinearColor(.14f,.30f,.35f),1));
		Hint = QRFieldUI::Line(WidgetTree,Stack,TEXT(""),12,QRFieldUI::Soft);
		Hint->SetAutoWrapText(true);
		CastChecked<UVerticalBoxSlot>(Hint->Slot)->SetPadding(FMargin(0,7,0,1));
		Stack->AddChildToVerticalBox(MissionList);
		Panel->SetContent(Limit);
		Refresh();
	}
	return Super::RebuildWidget();
}

void UQRMissionHUDWidget::Bind(UQRMissionDirector* InDirector)
{
	if (Director)
	{
		Director->OnMissionIssued.RemoveDynamic(this,    &UQRMissionHUDWidget::HandleIssued);
		Director->OnMissionCompleted.RemoveDynamic(this, &UQRMissionHUDWidget::HandleCompleted);
		Director->OnMissionProgress.RemoveDynamic(this,  &UQRMissionHUDWidget::HandleProgress);
	}
	Director = InDirector;
	if (Director)
	{
		Director->OnMissionIssued.AddDynamic(this,    &UQRMissionHUDWidget::HandleIssued);
		Director->OnMissionCompleted.AddDynamic(this, &UQRMissionHUDWidget::HandleCompleted);
		Director->OnMissionProgress.AddDynamic(this,  &UQRMissionHUDWidget::HandleProgress);
	}
	Refresh();
}

void UQRMissionHUDWidget::NativeDestruct()
{
	if (Director)
	{
		Director->OnMissionIssued.RemoveDynamic(this,    &UQRMissionHUDWidget::HandleIssued);
		Director->OnMissionCompleted.RemoveDynamic(this, &UQRMissionHUDWidget::HandleCompleted);
		Director->OnMissionProgress.RemoveDynamic(this,  &UQRMissionHUDWidget::HandleProgress);
		Director = nullptr;
	}
	Super::NativeDestruct();
}

void UQRMissionHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	DistanceRefreshAccum += InDeltaTime;
	if (DistanceRefreshAccum >= .5f)
	{
		DistanceRefreshAccum = 0.0f;
		Refresh();
	}
}

void UQRMissionHUDWidget::HandleIssued(FName)            { Refresh(); }
void UQRMissionHUDWidget::HandleCompleted(FName)         { Refresh(); }
void UQRMissionHUDWidget::HandleProgress(FName, int32)   { Refresh(); }

void UQRMissionHUDWidget::Refresh()
{
	if (!MissionList) return;
	auto* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	auto* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const bool bOpening = GM && GM->HasStarterObjectives() && Player && Player->Inventory && Player->HandCrafting;
	const bool bSurvey = GM && !GM->bCreativeMode && !GM->IsMissionComplete(TEXT("FIELD_FIRST_SPECIES"));
	const int32 Count = (bOpening ? 1 : (Director ? Director->ActiveMissions.Num() : 0)) + (bSurvey ? 1 : 0);
	// A collapsed UserWidget stops ticking and cannot notice a restored mode.
	if (MissionPanel) MissionPanel->SetVisibility(Count ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Heading) Heading->SetText(FText::FromString(bOpening ? TEXT("FIRST STEPS") : TEXT("MISSIONS")));
	if (Hint) Hint->SetVisibility(bOpening ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	// Reuse the rows on the periodic distance refresh. Mission IDs
	// can change without the number of objectives changing.
	if (Names.Num()!=Count)
	{
		MissionList->ClearChildren();
		Names.Reset();
		Readouts.Reset();
		if (!Count) return;
		for (int32 I=0; I<Count; ++I)
		{
			auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			MissionList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,8,0,1));
			auto* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(NameLabel,13,QRFieldUI::Paper);
			NameLabel->SetAutoWrapText(true);
			auto* TitleSlot = Row->AddChildToHorizontalBox(NameLabel);
			TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TitleSlot->SetPadding(FMargin(0,0,10,0));
			Names.Add(NameLabel);
			auto* Readout = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Readout,12,QRFieldUI::Ice);
			Readout->SetJustification(ETextJustify::Right);
			Row->AddChildToHorizontalBox(Readout)->SetVerticalAlignment(VAlign_Top);
			Readouts.Add(Readout);
		}
	}

	for (int32 I=0; I<Count; ++I)
	{
		if (bOpening && I==0)
		{
			const auto Goal = QRFirstSteps::Objective(Player,GM);
			Names[I]->SetText(FText::FromString(Goal.Title));
			Readouts[I]->SetText(FText::FromString(Goal.Amount));
			Hint->SetText(FText::FromString(Goal.Help));
			continue;
		}
		if (bSurvey && I==Count-1)
		{
			Names[I]->SetText(FText::FromString(TEXT("Study wildlife or remains")));
			Readouts[I]->SetText(FText::FromString(TEXT("Hold V")));
			continue;
		}
		const FQRActiveMission& M = Director->ActiveMissions[I];
		FText Name = FText::FromName(M.MissionId);
		if (Director->MissionTemplateTable)
		{
			const auto* Row = Director->MissionTemplateTable->FindRow<FQRMissionTemplateRow>(
				M.MissionId,TEXT("QRMissionHUD"),false);
			if (Row && !Row->DisplayName.IsEmpty()) Name = Row->DisplayName;
		}
		if (M.Family==EQRMissionFamily::FetchItem && !M.TargetId.IsNone())
			Name = FText::FromString(FString(TEXT("Collect "))+FQRItemCatalog::DisplayNameOf(M.TargetId).ToString());
		if (M.Family==EQRMissionFamily::ResearchItem && !M.TargetId.IsNone())
		{
			const FString Target = M.TargetId.ToString();
			if (Target.StartsWith(TEXT("ANM_")) || Target.StartsWith(TEXT("ANI_")) || Target.StartsWith(TEXT("PRD_")))
				Name = FText::FromString(FString(TEXT("Hold V to study "))+FQRItemCatalog::DisplayNameOf(M.TargetId).ToString());
		}
		if (!Names[I]->GetText().EqualTo(Name)) Names[I]->SetText(Name);
		FString Info = FString::Printf(TEXT("%d / %d"),M.CurrentProgress,M.TargetQuantity);
		if (M.bHasTargetLocation && M.Family==EQRMissionFamily::ScoutPOI)
		{
			if (auto* Pawn = GetOwningPlayerPawn())
				Info += FString::Printf(TEXT("\n%.0f m"),FVector::Dist2D(M.TargetLocation,Pawn->GetActorLocation())/100.);
		}
		if (Readouts[I]->GetText().ToString()!=Info) Readouts[I]->SetText(FText::FromString(Info));
	}
}
