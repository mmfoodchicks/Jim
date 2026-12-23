#include "QRMissionHUDWidget.h"
#include "QRColonyBoardComponent.h"
#include "QRStoryText.h"
#include "QRFieldUI.h"
#include "QRFirstSteps.h"
#include "QRCampProgress.h"
#include "QRCampFood.h"
#include "QRBuildModeComponent.h"
#include "QRFieldShelter.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRInventoryComponent.h"
#include "QRCraftingComponent.h"
#include "QRRecipeDefinition.h"
#include "QRResearchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "QRMissionDirector.h"
#include "QRStarterSteps.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/ProgressBar.h"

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

	static Goal CampGoal(AQRCharacter* Player, uint8 Steps)
	{
		using QRFirstNight::Task;
		const auto StepNow=QRFirstNight::Next(QRStarterSteps::Night(Steps));
		const auto* Pack=Player->Inventory.Get();
		const auto* Build=Player->Build.Get();
		if (Build && (StepNow==Task::Fire || StepNow==Task::Shelter))
		{
			const bool bFire=StepNow==Task::Fire;
			const FName Id=bFire ? Build->CookfireId() : AQRFieldShelter::PieceId();
			const FString Plan=bFire ? TEXT("Cookfire") : TEXT("Field Shelter");
			const FString Action=FString(TEXT("Build a "))+Plan;
			const auto* Row=Build->FindPieceRow(Id);
			if (Row)
			{
				for (const auto& Cost : Row->MaterialCost)
				{
					const int32 Have=Build->CountAvailable(Cost.ItemId);
					if (Have>=Cost.Quantity || Cost.bIsReusable) continue;
					const FString Amount=FString::Printf(TEXT("%d / %d"),Have,Cost.Quantity);
					const FString For=FString(TEXT("For your "))+Plan+TEXT(". ");
					if (Cost.ItemId==TEXT("MAT_BRANCH"))
						return {TEXT("Gather sticks"),Amount,For+TEXT("Press F on sticks or collect twigs from trees.")};
					if (Cost.ItemId==TEXT("MAT_STONE_CHUNK"))
						return {TEXT("Gather stone"),Amount,For+TEXT("Look for loose stones on the forest floor.")};
					if (Cost.ItemId==TEXT("MAT_BINDING_ROPE"))
					{
						const int32 Fiber=Ingredient(Player->HandCrafting->GetRecipe(TEXT("RC_HAND_BINDING_ROPE")),TEXT("MAT_FIBER_BUNDLE"),3);
						int32 Need=Fiber*(Cost.Quantity-Have);
						for (const auto& Part : Row->MaterialCost)
							if (Part.ItemId==TEXT("MAT_FIBER_BUNDLE")) Need+=Part.Quantity;
						const int32 Stock=Build->CountAvailable(TEXT("MAT_FIBER_BUNDLE"));
						if (Stock<Need) return {TEXT("Gather plant fiber"),FString::Printf(TEXT("%d / %d"),Stock,Need),
							TEXT("Leave enough fiber for the roof after twisting cordage.")};
						return {TEXT("Twist Cordage"),Amount,For+TEXT("Press B to turn fiber into binding rope.")};
					}
					return {TEXT("Gather plant fiber"),Amount,For+TEXT("Press F at ferns and fiber plants.")};
				}
			}
			FText Reason;
			if (!Build->IsPieceUnlocked(Id,Reason)) return {Action,TEXT(""),Reason.ToString()};
			if (Build->bBuildModeActive && Build->CurrentPieceId==Id)
				return {Action,TEXT("LMB"),Build->LastBlockerReason.IsEmpty() ?
					FString(TEXT("Click to place. R rotates. G cancels.")) : Build->LastBlockerReason.ToString()};
			return {Action,TEXT("B"),FString(TEXT("Choose Build... then "))+Plan+TEXT(". Aim at dry, level ground.")};
		}
		if (StepNow==Task::Meal)
		{
			auto Usable=[](const UQRItemInstance* Item)
			{
				return Item && Item->Definition && Item->Quantity>0 && QRCampFood::Usable(Item->SpoilProgress);
			};
			// A roast takes a handful: one berry is food found, not a meal yet.
			constexpr int32 Kinds=int32(UE_ARRAY_COUNT(QRCampFood::Ingredients));
			int32 Raw[Kinds]={};
			bool bCooked=false;
			auto Check=[&](const UQRItemInstance* Item)
			{
				if (!Usable(Item)) return;
				const FName Id=Item->Definition->ItemId;
				if (Id==TEXT("FOD_CAMP_ROAST") || Id==TEXT("FOD_COOKED_MEAT")) bCooked=true;
				else if (Item->Definition->Category==EQRItemCategory::Food)
					for (int32 K=0; K<Kinds; ++K)
						if (Id==FName(QRCampFood::Ingredients[K].Id)) { Raw[K]+=Item->Quantity; break; }
			};
			for (const auto& Item : Pack->Items) Check(Item);
			Check(Pack->HandSlot);
			Check(Pack->OffhandSlot);
			if (bCooked) return {TEXT("Eat a cooked meal"),TEXT("RMB"),TEXT("Press I, equip Camp Roast or Cooked Meat, then right-click to eat.")};
			int32 Best=INDEX_NONE;
			for (int32 K=0; K<Kinds; ++K)
			{
				if (Raw[K]>=QRCampFood::Ingredients[K].Count)
					return {TEXT("Cook a meal"),TEXT("F"),TEXT("Use the cookfire. Choose a roast or baked tuber and stay nearby for the meal.")};
				if (Raw[K]>0 && (Best==INDEX_NONE || Raw[K]>Raw[Best])) Best=K;
			}
			if (Best!=INDEX_NONE)
				return {TEXT("Gather enough to cook"),FString::Printf(TEXT("%d / %d"),Raw[Best],QRCampFood::Ingredients[Best].Count),
					TEXT("Five lantern berries or two lattice tubers make a meal. One cut of fresh meat is enough.")};
			return {TEXT("Find food"),TEXT("F"),TEXT("Look for lantern berries or lattice bulbs near the pod. Fresh meat works too.")};
		}
		if (StepNow==Task::Water)
			return {TEXT("Secure safe water"),TEXT("F"),TEXT("Sip safe water with RMB. Or fill a held canteen at water, then press F at a fire to boil it.")};
		if (StepNow==Task::Dawn)
		{
			// The replicated clock: a co-op guest has no game mode to ask.
			const AQRGameState* Clock=Player->GetWorld() ? Player->GetWorld()->GetGameState<AQRGameState>() : nullptr;
			const float Phase=Clock ? Clock->GetDayProgress() : 0.f;
			return {TEXT("Reach day two"),FString::Printf(TEXT("%.1f h"),(1.f-Phase)*24.f),
				Phase<.5f ? TEXT("At dusk, press F twice at your shelter to sleep until dawn.") :
				TEXT("Rest with F twice at the shelter, or keep a fire fed with sticks and logs until sunrise.")};
		}
		return {TEXT("Camp ready"),TEXT(""),TEXT("You survived your first night.")};
	}

	static Goal Objective(AQRCharacter* Player, uint8 Steps)
	{
		auto* Craft = Player->HandCrafting.Get();
		const auto* Pack = Player->Inventory.Get();
		const auto* GS = Player->GetWorld()->GetGameState();
		const auto* Research = GS ? GS->FindComponentByClass<UQRResearchComponent>() : nullptr;
		const FName RopeId(TEXT("RC_HAND_BINDING_ROPE"));
		const FName PickId(TEXT("RC_HAND_STONE_PICK"));
		const FName AxeId(TEXT("RC_HAND_STONE_AXE"));
		Supplies S;
		S.PickMade = (Steps & QRStarterSteps::Pick)!=0;
		S.WoodCollected = (Steps & QRStarterSteps::Log)!=0;
		if (S.PickMade && S.WoodCollected) return CampGoal(Player,Steps);
		// The starter pockets have four cells. Offer storage before asking
		// for bulky tools, without gating players who already made a pick.
		if (!S.PickMade && !Pack->EquippedBackpack && !Pack->EquippedChestRig && Pack->MaxSlots<=4)
		{
			const FName Sling(TEXT("RC_HAND_FIBER_SLING"));
			if (Pack->HasItem(TEXT("PACK_FIBER_SLING")))
				return {TEXT("Equip your sling"),TEXT("I"),TEXT("Right-click Fiber Sling and choose Equip.")};
			if (Craft->CurrentRecipeId==Sling)
				return {TEXT("Weaving a sling"),FString::Printf(TEXT("%d s"),FMath::CeilToInt(Craft->CurrentTaskTimeRemaining)),
					TEXT("The sling gives you nine extra cells for tools and supplies.")};
			const int32 NeedFiber=Ingredient(Craft->GetRecipe(Sling),TEXT("MAT_FIBER_BUNDLE"),4);
			const int32 Have=Pack->CountItem(TEXT("MAT_FIBER_BUNDLE"));
			if (Have<NeedFiber)
				return {TEXT("Gather plant fiber"),FString::Printf(TEXT("%d / %d"),Have,NeedFiber),
					Pack->Items.Num()>=Pack->MaxSlots && !Have ? TEXT("Free a pocket in I. Press F at a fern for fiber.") :
					TEXT("Press F at ferns or fiber grass near the pod to gather fiber for a sling.")};
			return {TEXT("Weave Fiber Sling"),TEXT("B"),TEXT("Choose Weave Fiber Sling. It equips automatically if your back is free.")};
		}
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
		Panel->SetBrushColor(FLinearColor(.005f,.013f,.024f,.92f));
		Panel->SetPadding(FMargin(16,12));
		QRFieldUI::Dock(WidgetTree,Canvas,Panel,QRFieldGeometry::Objectives,HAlign_Right,VAlign_Top);

		MissionList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Limit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetWidthOverride(310);
		auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Limit->SetContent(Stack);
		auto* Band = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Band->SetBrushColor(QRFieldUI::Dawn);
		Band->SetPadding(FMargin(3,0,0,0));
		auto* Header = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Header->SetBrushColor(QRFieldUI::Well);
		Header->SetPadding(FMargin(10,5));
		Band->SetContent(Header);
		Stack->AddChildToVerticalBox(Band);
		Heading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Heading,12,QRFieldUI::Dawn,150);
		Header->SetContent(Heading);
		Stack->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,FLinearColor(.14f,.30f,.35f),1));
		StoryBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Stack->AddChildToVerticalBox(StoryBox)->SetPadding(FMargin(0,8,0,2));
		QRFieldUI::Line(WidgetTree,StoryBox,TEXT("MAIN STORY"),10,QRFieldUI::Dawn,120,2);
		StoryTitle = QRFieldUI::Line(WidgetTree,StoryBox,TEXT(""),15,QRFieldUI::Paper,0,4);
		StoryTitle->SetAutoWrapText(true);
		for (int32 I=0; I<5; ++I)
		{
			UTextBlock* Entry = QRFieldUI::Line(WidgetTree,StoryBox,TEXT(""),12,QRFieldUI::Ice,0,2);
			Entry->SetAutoWrapText(true);
			StoryLines.Add(Entry);
		}
		StoryHint = QRFieldUI::Line(WidgetTree,StoryBox,TEXT(""),12,QRFieldUI::Soft,0,4);
		StoryHint->SetAutoWrapText(true);
		StoryBox->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,FLinearColor(.14f,.30f,.35f),1));
		Stack->AddChildToVerticalBox(MissionList);
		Panel->SetContent(Limit);

		// The colony's record, centre screen, once.
		RecordCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		RecordCard->SetBrushColor(QRFieldUI::Ink);
		RecordCard->SetPadding(FMargin(26,20));
		auto* RecordWidth = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RecordWidth->SetWidthOverride(620);
		auto* RecordColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		RecordWidth->SetContent(RecordColumn);
		RecordCard->SetContent(RecordWidth);
		QRFieldUI::Line(WidgetTree,RecordColumn,TEXT("WHAT WE BUILT"),13,QRFieldUI::Dawn,150,8);
		RecordColumn->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Dawn,2));
		RecordText = QRFieldUI::Line(WidgetTree,RecordColumn,TEXT(""),16,QRFieldUI::Paper,0,12);
		RecordText->SetAutoWrapText(true);
		CastChecked<UVerticalBoxSlot>(RecordText->Slot)->SetPadding(FMargin(0,12,0,12));
		QRFieldUI::Line(WidgetTree,RecordColumn,TEXT("The colony goes on. Press K to read this again under Story."),12,QRFieldUI::Soft);
		QRFieldUI::Dock(WidgetTree,Canvas,RecordCard,QRFieldGeometry::Region{.22f,.16f,.78f,.80f},HAlign_Center,VAlign_Center);
		RecordCard->SetVisibility(ESlateVisibility::Collapsed);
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
	if (RecordSeconds>0.f)
	{
		RecordSeconds -= InDeltaTime;
		if (RecordSeconds<=0.f && RecordCard) RecordCard->SetVisibility(ESlateVisibility::Collapsed);
	}
	DistanceRefreshAccum += InDeltaTime;
	if (DistanceRefreshAccum >= .5f)
	{
		DistanceRefreshAccum = 0.0f;
		Refresh();
	}
}

// Host only: the director's events bring the board up to date at once.
void UQRMissionHUDWidget::HandleIssued(FName)            { if (Director) Director->PublishBoard(); Refresh(); }
void UQRMissionHUDWidget::HandleCompleted(FName)         { if (Director) Director->PublishBoard(); Refresh(); }
void UQRMissionHUDWidget::HandleProgress(FName, int32)   { if (Director) Director->PublishBoard(); Refresh(); }

void UQRMissionHUDWidget::Refresh()
{
	if (!MissionList) return;
	auto* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	auto* Player = Cast<AQRCharacter>(GetOwningPlayerPawn());
	// Missions, the crew's request and the survey goal come from the
	// colony board, which the server fills for host and guest alike.
	const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this);
	// The first steps of a new camp: the host reads them itself, a guest off the board.
	const uint8 Steps = GM ? QRStarterSteps::Of(*GM) : Board ? Board->FirstSteps : uint8(0);
	const bool bOpening = Steps && Player && Player->Inventory && Player->HandCrafting;
	const bool bSurvey = GM ? !GM->bCreativeMode && !GM->IsMissionComplete(TEXT("FIELD_FIRST_SPECIES"))
		: Board && Board->bSurveyOpen;
	static const TArray<FQRBoardLine> NoLines;
	const TArray<FQRBoardLine>& Lines = Board && !bOpening ? Board->Lines : NoLines;
	// Keep one colony row. Department directives, timber and stone included, have their own rows.
	const FString Request = Board && !bOpening ? Board->CrewRequest : FString();
	const int32 Extra = Request.IsEmpty() ? 0 : 1;
	// The column has room for so many; the board at a depot shows them all.
	constexpr int32 MostLines = 6;
	const int32 Hidden = FMath::Max(0,Lines.Num()-MostLines);
	const int32 Count = (bOpening ? 1 : Lines.Num()-Hidden) + (bSurvey ? 1 : 0) + Extra;
	const bool bStory = RefreshStory(Board,bOpening);
	// A collapsed UserWidget stops ticking and cannot notice a restored mode.
	if (MissionPanel) MissionPanel->SetVisibility(Count || bStory ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	const bool bCamp=bOpening && (Steps & QRStarterSteps::Pick) && (Steps & QRStarterSteps::Log);
	if (Heading) Heading->SetText(FText::FromString(bCamp ? FString(TEXT("FIRST NIGHT")) : bOpening ? FString(TEXT("FIRST STEPS"))
		: Hidden ? FString::Printf(TEXT("MISSIONS    /    %d more at a depot"),Hidden) : FString(TEXT("MISSIONS"))));

	// Reuse the rows on the periodic distance refresh. Mission IDs
	// can change without the number of objectives changing.
	if (Names.Num()!=Count)
	{
		MissionList->ClearChildren();
		Names.Reset();
		Readouts.Reset();
		Meters.Reset();
		Tracks.Reset();
		Hint = nullptr;
		if (!Count) return;
		for (int32 I=0; I<Count; ++I)
		{
			auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			if (I) MissionList->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,FLinearColor(.045f,.095f,.125f),1))
				->SetPadding(FMargin(0,8,0,0));
			MissionList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,9,0,1));
			auto* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(NameLabel,I==0 ? 15 : 12,QRFieldUI::Paper);
			NameLabel->SetAutoWrapText(true);
			auto* TitleSlot = Row->AddChildToHorizontalBox(NameLabel);
			TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TitleSlot->SetPadding(FMargin(0,0,10,0));
			Names.Add(NameLabel);
			auto* Readout = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Readout,I==0 ? 14 : 12,QRFieldUI::Ice);
			Readout->SetJustification(ETextJustify::Right);
			Row->AddChildToHorizontalBox(Readout)->SetVerticalAlignment(VAlign_Top);
			Readouts.Add(Readout);
			auto* TrackBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			auto* Meter = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			Meter->SetFillColorAndOpacity(QRFieldUI::Ice);
			TrackBox->SetHeightOverride(I==0 ? 5.f : 3.f);
			TrackBox->SetContent(Meter);
			MissionList->AddChildToVerticalBox(TrackBox)->SetPadding(FMargin(0,6,0,2));
			Tracks.Add(TrackBox);
			Meters.Add(Meter);
			if (I==0)
			{
				Hint = QRFieldUI::Line(WidgetTree,MissionList,TEXT(""),12,QRFieldUI::Soft);
				Hint->SetAutoWrapText(true);
				CastChecked<UVerticalBoxSlot>(Hint->Slot)->SetPadding(FMargin(0,5,0,0));
			}
		}
	}

	for (int32 I=0; I<Count; ++I)
	{
		if (I==0 && Hint) Hint->SetVisibility(bOpening ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		auto ShowProgress = [this,I](int32 Done,int32 Total)
		{
			Tracks[I]->SetVisibility(Total>0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (Total>0) Meters[I]->SetPercent(FMath::Clamp(float(Done)/float(Total),0.f,1.f));
		};
		// Unchanged text is left alone: no re-layout on the 2 Hz refresh.
		auto Write = [](UTextBlock* Label,const FString& Copy)
		{
			const FString Shown=QRKeys::Say(Copy);
			if (Label->GetText().ToString()!=Shown) Label->SetText(FText::FromString(Shown));
		};
		if (bOpening && I==0)
		{
			const auto Goal = QRFirstSteps::Objective(Player,Steps);
			// Only the numeric starter counts have a bar. Timers and key hints stay textual.
			FString HaveText, NeedText;
			const bool bCounted = Goal.Amount.Split(TEXT(" / "),&HaveText,&NeedText) &&
				HaveText.IsNumeric() && NeedText.IsNumeric();
			ShowProgress(bCounted ? FCString::Atoi(*HaveText) : 0,bCounted ? FCString::Atoi(*NeedText) : 0);
			Write(Names[I],Goal.Title);
			Write(Readouts[I],Goal.Amount);
			if (Hint) Write(Hint,Goal.Help);
			continue;
		}
		if (Extra && I==Count-1)
		{
			ShowProgress(0,0);
			Write(Names[I],Request);
			Write(Readouts[I],TEXT("Crew"));
			continue;
		}
		if (bSurvey && I==Count-1-Extra)
		{
			ShowProgress(0,0);
			Write(Names[I],TEXT("Study wildlife or remains"));
			Write(Readouts[I],TEXT("Hold V"));
			continue;
		}
		if (!Lines.IsValidIndex(I)) continue;
		const FQRBoardLine& M = Lines[I];
		ShowProgress(M.Done,M.Target);
		// A request's own words wrap under its name; the narrow column keeps the count.
		Write(Names[I],M.Detail.IsEmpty() ? M.Title : M.Title+TEXT("\n")+M.Detail);
		// Nothing to count: a side quest waits for somebody's answer.
		FString Info = M.Target>0 ? FString::Printf(TEXT("%d / %d"),M.Done,M.Target) : FString(TEXT("Your answer"));
		if (M.bHasLocation)
		{
			if (const APawn* Walker = GetOwningPlayerPawn())
				Info += FString::Printf(TEXT("\n%.0f m"),FVector::Dist2D(M.Location,Walker->GetActorLocation())/100.);
		}
		Write(Readouts[I],Info);
	}
}

// The current main mission: title, each objective line with its count,
// and where or how. Returns whether there is one to show.
bool UQRMissionHUDWidget::RefreshStory(const UQRColonyBoardComponent* Board, bool bOpening)
{
	if (!StoryBox || !StoryTitle || !StoryHint) return false;
	auto Write = [](UTextBlock* Label,const FString& Copy)
	{
		const FString Shown=QRKeys::Say(Copy);
		if (Label->GetText().ToString()!=Shown) Label->SetText(FText::FromString(Shown));
		Label->SetVisibility(Copy.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	};

	// The ending's record, shown once when it is written.
	if (Board && Board->Story.bOn && RecordCard && RecordText)
	{
		const bool bWritten=!Board->Story.Report.IsEmpty();
		if (RecordState==0 && bWritten)
		{
			RecordText->SetText(FText::FromString(FString::Join(Board->Story.Report,TEXT("\n\n"))));
			RecordCard->SetVisibility(ESlateVisibility::HitTestInvisible);
			RecordSeconds=60.f;
		}
		RecordState=bWritten ? 1 : 0;
	}

	const QRStory::Row* Row=QRStoryText::Current(Board);
	StoryBox->SetVisibility(Row ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Row) return false;
	const FQRStoryBoard& Story=Board->Story;
	Write(StoryTitle,QRStoryText::Words(Row->Title));
	const int32 Used=QRStory::LineCount(*Row);
	for (int32 I=0; I<StoryLines.Num(); ++I)
	{
		FString Copy;
		if (I<Used)
		{
			const FString Amount=QRStoryText::Readout(Story,I);
			Copy=FString(QRStoryText::LineMet(Story,I) ? TEXT("[x] ") : TEXT("[  ] "))+QRStoryText::Words(Row->Lines[I].Text);
			if (!Amount.IsEmpty() && !QRStoryText::LineMet(Story,I)) Copy+=TEXT("    ")+Amount;
		}
		Write(StoryLines[I],Copy);
		StoryLines[I]->SetColorAndOpacity(FSlateColor(I<Used && QRStoryText::LineMet(Story,I) ? QRFieldUI::Soft : QRFieldUI::Ice));
	}
	// While the first-steps row is up it already says how; keep the block short.
	Write(StoryHint,bOpening && !Story.bHasPlace ? FString() : QRStoryText::Hint(*Row,Story,GetOwningPlayerPawn()));
	return true;
}
