#include "QRMissionHUDWidget.h"
#include "QRNPCColonist.h"
#include "EngineUtils.h"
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

	static Goal CampGoal(AQRCharacter* Player, AQRGameMode* GM)
	{
		using QRFirstNight::Task;
		const auto StepNow=QRFirstNight::Next(QRFirstNight::Read(*GM));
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
			bool bCooked=false, bRaw=false;
			auto Check=[&](const UQRItemInstance* Item)
			{
				if (!Usable(Item)) return;
				const FName Id=Item->Definition->ItemId;
				if (Id==TEXT("FOD_CAMP_ROAST") || Id==TEXT("FOD_COOKED_MEAT")) bCooked=true;
				else if (Item->Definition->Category==EQRItemCategory::Food)
					for (const auto& Food : QRCampFood::Ingredients)
						if (Id==FName(Food.Id)) { bRaw=true; break; }
			};
			for (const auto& Item : Pack->Items) Check(Item);
			Check(Pack->HandSlot);
			Check(Pack->OffhandSlot);
			if (bCooked) return {TEXT("Eat a cooked meal"),TEXT("RMB"),TEXT("Press I, equip Camp Roast or Cooked Meat, then right-click to eat.")};
			if (bRaw) return {TEXT("Cook a meal"),TEXT("F"),TEXT("Use the cookfire. Choose a roast or baked tuber and stay nearby for the meal.")};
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
				TEXT("Rest with F twice at the shelter or stay warm by a fire until sunrise.")};
		}
		return {TEXT("Camp ready"),TEXT(""),TEXT("You survived your first night.")};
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
		if (S.PickMade && S.WoodCollected) return CampGoal(Player,GM);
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
	AQRNPCColonist* Recovery=nullptr;
	if (GM && !bOpening)
	{
		for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
			if (It->Leads() && !It->IsColonistDead() && It->Career.bRecoveryGoal &&
				(!Recovery || It->Career.BlockedHours>Recovery->Career.BlockedHours)) Recovery=*It;
	}
	// Keep one colony row. Rotate simultaneous requests without moving the starter tracker.
	TArray<FString,TInlineAllocator<3>> Requests;
	if (Recovery)
		Requests.Add(AQRNPCColonist::Guidance(Recovery->Career.Bottleneck)+
			TEXT("\nResume work • ")+AQRNPCColonist::RoleName(AQRNPCColonist::Department(Recovery->ColonistRole)));
	// Department directives, timber and stone included, have their own rows below.
	const int32 Extra=Requests.IsEmpty() ? 0 : 1;
	const int32 Count = (bOpening ? 1 : (Director ? Director->ActiveMissions.Num() : 0)) + (bSurvey ? 1 : 0) + Extra;
	// A collapsed UserWidget stops ticking and cannot notice a restored mode.
	if (MissionPanel) MissionPanel->SetVisibility(Count ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	const bool bCamp=bOpening && GM->IsMissionComplete(TEXT("FIELD_STONE_PICK")) && GM->IsMissionComplete(TEXT("FIELD_FIRST_LOG"));
	if (Heading) Heading->SetText(FText::FromString(bCamp ? TEXT("FIRST NIGHT") : bOpening ? TEXT("FIRST STEPS") : TEXT("MISSIONS")));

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
		if (bOpening && I==0)
		{
			const auto Goal = QRFirstSteps::Objective(Player,GM);
			// Only the numeric starter counts have a bar. Timers and key hints stay textual.
			FString HaveText, NeedText;
			const bool bCounted = Goal.Amount.Split(TEXT(" / "),&HaveText,&NeedText) &&
				HaveText.IsNumeric() && NeedText.IsNumeric();
			ShowProgress(bCounted ? FCString::Atoi(*HaveText) : 0,bCounted ? FCString::Atoi(*NeedText) : 0);
			Names[I]->SetText(FText::FromString(Goal.Title));
			Readouts[I]->SetText(FText::FromString(Goal.Amount));
			if (Hint) Hint->SetText(FText::FromString(Goal.Help));
			continue;
		}
		if (Extra && I==Count-1)
		{
			ShowProgress(0,0);
			const int32 Page=FMath::FloorToInt(GetWorld()->GetTimeSeconds()/9.f)%Requests.Num();
			Names[I]->SetText(FText::FromString(Requests[Page]));
			Readouts[I]->SetText(FText::FromString(Requests.Num()>1 ?
				FString::Printf(TEXT("%d/%d"),Page+1,Requests.Num()) : FString(TEXT("Crew"))));
			continue;
		}
		if (bSurvey && I==Count-1-Extra)
		{
			ShowProgress(0,0);
			Names[I]->SetText(FText::FromString(TEXT("Study wildlife or remains")));
			Readouts[I]->SetText(FText::FromString(TEXT("Hold V")));
			continue;
		}
		const FQRActiveMission& M = Director->ActiveMissions[I];
		ShowProgress(M.CurrentProgress,M.TargetQuantity);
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
		if (M.bDirective && !M.Title.IsEmpty()) Name = M.Title;
		if (!Names[I]->GetText().EqualTo(Name)) Names[I]->SetText(Name);
		FString Info = FString::Printf(TEXT("%d / %d"),M.CurrentProgress,M.TargetQuantity);
		// A directive counts what the colony holds; say where it is counted.
		if (M.bDirective && !M.Detail.IsEmpty()) Info += TEXT("\n")+M.Detail.ToString();
		if (M.bHasTargetLocation && M.Family==EQRMissionFamily::ScoutPOI)
		{
			if (auto* Pawn = GetOwningPlayerPawn())
				Info += FString::Printf(TEXT("\n%.0f m"),FVector::Dist2D(M.TargetLocation,Pawn->GetActorLocation())/100.);
		}
		if (Readouts[I]->GetText().ToString()!=Info) Readouts[I]->SetText(FText::FromString(Info));
	}
}
