#include "QRSettlementWidget.h"
#include "QRCharacter.h"
#include "QRCampFood.h"
#include "QRColonyStateComponent.h"
#include "QRDepotActor.h"
#include "QRCropRules.h"
#include "QRFarmPlotActor.h"
#include "QRFieldMenu.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMissionDirector.h"
#include "QRMissionRules.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRTeamRules.h"
#include "QRUIInput.h"
#include "QRItemCatalog.h"
#include "QRUISound.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/ScrollBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace QRSettlement
{
	enum ActionId { Select=1, Roster, Assign, Release, Promote, Dismiss, Work, Escort, Recall,
		Store, Take, CycleFocus, Abandon, BurnBed, LimeBed, Scrub, SowPotato, ValueRoll=20, FullRoll=23 };
	// Beds this depot serves: the same 80 m the work orders count stores in.
	static TArray<AQRFarmPlotActor*> Beds(UWorld* World,const AActor* Depot)
	{
		TArray<AQRFarmPlotActor*> List;
		for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
			if (FVector::DistSquared(It->GetActorLocation(),Depot->GetActorLocation())<=8000.*8000.) List.Add(*It);
		return List;
	}
	static TArray<AQRNPCColonist*> DirtyFarmers(UWorld* World)
	{
		TArray<AQRNPCColonist*> List;
		for (TActorIterator<AQRNPCColonist> It(World); It; ++It)
			if (It->bRecruited && !It->IsColonistDead() && QRCrop::Dirty(It->CropContam)) List.Add(*It);
		return List;
	}
	static const TCHAR* PrimaryFocus[]={TEXT("Doctrine  /  Work pace"),TEXT("Technique  /  Task skill"),
		TEXT("Logistics  /  Travel")};
	static const TCHAR* AlternateFocus[]={TEXT("Doctrine  /  Team morale"),TEXT("Technique  /  Faster setup"),
		TEXT("Logistics  /  Supply efficiency")};

	static TArray<AQRNPCColonist*> Members(UWorld* World)
	{
		TArray<AQRNPCColonist*> List;
		for (TActorIterator<AQRNPCColonist> It(World); It; ++It)
			if (It->bRecruited && !It->IsColonistDead()) List.Add(*It);
		List.Sort([](const AQRNPCColonist& A,const AQRNPCColonist& B)
		{
			if (A.Leads()!=B.Leads()) return A.Leads();
			return A.DisplayName.ToString()<B.DisplayName.ToString();
		});
		return List;
	}

	static AQRNPCColonist* Resident(const TArray<AQRNPCColonist*>& Crew, AQRFramePiece* Site)
	{
		for (auto* C : Crew)
			if (C->Career.Bunk==Site->Guid() || C->Career.Office==Site->Guid() ||
				C->Career.School==Site->Guid()) return C;
		return nullptr;
	}

	static FString Bill(const AQRNPCColonist* C,int32 AuraIndex,int32 Count)
	{
		const auto Cost=QRTeam::Trial(C->Career.Auras[AuraIndex].Tier,Count,C->Career.Trials);
		return FString::Printf(TEXT("%d days   /   %d Proof Tokens\n%d food    %d medicine    %d scrap metal"),
			Cost.Days,Cost.Tokens,Cost.Food,Cost.Meds,Cost.Parts);
	}

	// Reserve only loose stacks. Nothing is removed until every requirement is covered.
	static FString Train(AQRCharacter* Player,AQRFramePiece* Site,AQRNPCColonist* C,
		const TArray<AQRNPCColonist*>& Crew,int32 AuraIndex,bool bTier)
	{
		auto& Job=C->Career;
		if (!C->AtDesk() || !Job.Auras.IsValidIndex(AuraIndex) || Resident(Crew,Site))
			return TEXT("The school and the trainee must both be available.");
		if (Job.CooldownHours>0) return TEXT("This leader is still recovering.");
		TSet<FGuid> Instructors;
		for (auto* Other : Crew)
			if (Other->IsTraining()) Instructors.Add(Other->Career.InstructorOffice);
		if (Instructors.Contains(Job.Office)) return TEXT("This leader is teaching another class.");
		AQRNPCColonist* Mentor=nullptr;
		for (auto* Other : Crew)
			if (Other!=C && Other->AtDesk() && !Instructors.Contains(Other->Career.Office)) { Mentor=Other; break; }
		if (!Mentor) return TEXT("Appoint another available leader to instruct the trial.");
		const auto Cost=QRTeam::Trial(Job.Auras[AuraIndex].Tier,Crew.Num(),Job.Trials);
		auto* GM=Site->GetWorld()->GetAuthGameMode<AQRGameMode>();
		if (!GM || !Player->Inventory) return TEXT("Inventory unavailable.");
		if (!GM->bCreativeMode)
		{
			int32 Needs[]={Cost.Tokens,Cost.Food,Cost.Meds,Cost.Parts};
			struct FDraw { UQRInventoryComponent* Inv; UQRItemInstance* Item; int32 Amount; };
			TArray<FDraw> Draws;
			auto Reserve=[&](UQRInventoryComponent* Inv)
			{
				if (!Inv) return;
				for (const auto& Item : Inv->Items)
				{
					if (!Item || !Item->IsValid()) continue;
					const auto* Def=Item->Definition.Get();
					const int32 Index=Def->ItemId==TEXT("LDR_PROOF_TOKEN") ? 0 :
						Def->ItemId==TEXT("MAT_SCRAP_METAL") ? 3 :
						Def->Category==EQRItemCategory::Food && QRCampFood::Usable(Item->SpoilProgress) ? 1 :
						Def->Category==EQRItemCategory::Medicine ? 2 : -1;
					if (Index<0 || Needs[Index]==0) continue;
					const int32 Qty=FMath::Min(Item->Quantity,Needs[Index]);
					Needs[Index]-=Qty;
					Draws.Add(FDraw{Inv,Item.Get(),Qty});
				}
			};
			Reserve(Player->Inventory);
			for (TActorIterator<AQRDepotActor> It(Site->GetWorld()); It; ++It)
				if (Site->GetDistanceTo(*It)<=It->PullRadiusCm) Reserve(It->Storage);
			if (Needs[0]+Needs[1]+Needs[2]+Needs[3]>0)
				return FString::Printf(TEXT("Short by %d tokens, %d food, %d medicine and %d scrap."),
					Needs[0],Needs[1],Needs[2],Needs[3]);
			for (const auto& D : Draws)
				if (!D.Inv->ConsumeInstance(D.Item,D.Amount)) return TEXT("Inventory changed during payment.");
		}
		Job.TrainingHours=24.f*Cost.Days;
		Job.TrainingSlot=AuraIndex;
		Job.bRollTier=bTier;
		Job.School=Site->Guid();
		Job.InstructorOffice=Mentor->Career.Office;
		++Job.Trials;
		C->SetDuty(EQRLeaderDuty::Training);
		return TEXT("Trial started. Instructor   /   ")+Mentor->DisplayName.ToString();
	}
}

void UQRSettlementAction::Press()
{
	if (auto* Menu=Panel.Get())
	{
		Menu->PressedRecord=RecordId;
		Menu->Execute(Action,Subject.Get(),Offer);
	}
}

UQRSettlementWidget::UQRSettlementWidget(const FObjectInitializer& Init) : Super(Init)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRSettlementWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget=Canvas;
		Canvas->SetVisibility(ESlateVisibility::Visible);
		auto* Sheet=QRFieldUI::Sheet(WidgetTree,Canvas,540,680,HAlign_Right,22);
		auto* Body=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Sheet->SetContent(Body);
		QRFieldUI::Line(WidgetTree,Body,TEXT("QUIET RIFT     /     SETTLEMENT"),11,QRFieldUI::Ice,120,6);
		Heading=QRFieldUI::Line(WidgetTree,Body,TEXT(""),22,QRFieldUI::Paper,35,10);
		Feedback=QRFieldMenu::Wrap(WidgetTree,Body,TEXT(""),13,QRFieldUI::Dawn,12);
		Scroll=WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Rows=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Rows);
		auto* Done=QRFieldUI::MenuAction(WidgetTree,Body,TEXT("Close    /    F"));
		Done->OnClicked.AddDynamic(this,&UQRSettlementWidget::Close);
	}
	return Super::RebuildWidget();
}

void UQRSettlementWidget::OpenAt(AActor* InSite)
{
	Site=InSite;
	Feedback->SetText(FText::FromString(TEXT("Select a record to inspect it.")));
	Refresh();
}

bool UQRSettlementWidget::Accessible() const
{
	const auto* Player=Cast<AQRCharacter>(GetOwningPlayerPawn());
	return Player && Player->HasAuthority() && Site.IsValid() && !Site->IsActorBeingDestroyed() &&
		Player->GetDistanceTo(Site.Get())<450.f;
}

void UQRSettlementWidget::NativeTick(const FGeometry& Geometry,float DeltaTime)
{
	Super::NativeTick(Geometry,DeltaTime);
	if (!Accessible()) { Close(); return; }
	StatusTimer+=DeltaTime;
	if (CrewStatus && StatusTimer>=1.f) { StatusTimer=0.f; UpdateCrewStatus(); }
}

FReply UQRSettlementWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Key)
{
	if (Key.GetKey()==EKeys::Escape || Key.GetKey()==EKeys::F)
	{
		if (!Key.IsRepeat()) Close();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry,Key);
}

void UQRSettlementWidget::Close()
{
	auto* PC=GetOwningPlayer();
	RemoveFromParent();
	if (PC) QRUIInput::ReturnToGame(PC);
}

void UQRSettlementWidget::Option(const FString& Label,int32 Action,UObject* Subject,FName RecordId)
{
	auto* B=WidgetTree->ConstructWidget<UQRSettlementAction>(UQRSettlementAction::StaticClass());
	B->Panel=this;
	B->Action=Action;
	B->Subject=Subject;
	B->Offer=Label;
	B->RecordId=RecordId;
	B->OnClicked.AddDynamic(B,&UQRSettlementAction::Press);
	QRFieldUI::Style(B,QRFieldUI::Well,13,9);
	auto* T=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	QRFieldUI::Type(T,13,QRFieldUI::Paper);
	T->SetAutoWrapText(true);
	T->SetText(FText::FromString(Label));
	CastChecked<UButtonSlot>(B->AddChild(T))->SetHorizontalAlignment(HAlign_Fill);
	Rows->AddChildToVerticalBox(B)->SetPadding(FMargin(0,3,5,3));
}

void UQRSettlementWidget::Refresh()
{
	using namespace QRSettlement;
	if (!Accessible()) { Close(); return; }
	auto* Player=CastChecked<AQRCharacter>(GetOwningPlayerPawn());
	Rows->ClearChildren();
	CrewStatus=nullptr;
	auto Label=[&](const FString& Text,bool bAccent=false)
	{
		QRFieldMenu::Wrap(WidgetTree,Rows,Text,13,bAccent ? QRFieldUI::Ice : QRFieldUI::Soft,7);
	};
	if (auto* Depot=Cast<AQRDepotActor>(Site.Get()))
	{
		Heading->SetText(Depot->DisplayName);
		Label(TEXT("Crew borrow working axes and picks here. Leave space for tools and deliveries."));
		for (int32 Side=0; Side<2; ++Side)
		{
			auto* Inv=Side ? Depot->Storage.Get() : Player->Inventory.Get();
			Label(Side ? TEXT("STOCKPILE    /    Take a stack") : TEXT("PACK    /    Store a stack"),true);
			if (!Inv || Inv->Items.IsEmpty()) { Label(TEXT("Empty")); continue; }
			for (const auto& Item : Inv->Items)
				if (Item && Item->IsValid()) Option(FString::Printf(TEXT("%s    × %d"),
					*Item->Definition->DisplayName.ToString(),Item->Quantity),Side ? Take : Store,Item.Get());
		}
		// The depot doubles as the mission board: the one place a mission
		// that can't be finished can be dropped to free its slot.
		const AQRGameMode* Mode=GetWorld()->GetAuthGameMode<AQRGameMode>();
		const UQRMissionDirector* Board=Mode ? Mode->MissionDirector.Get() : nullptr;
		if (Board && !Board->ActiveMissions.IsEmpty())
		{
			Label(TEXT("MISSION BOARD    /    Abandon a mission to free its slot"),true);
			for (const FQRActiveMission& M : Board->ActiveMissions)
			{
				const FString Line=FString::Printf(TEXT("%s    %d / %d"),
					*Board->GetMissionTitle(M).ToString(),M.CurrentProgress,M.TargetQuantity);
				if (!QRMissionRules::CanAbandon(M.bDirective))
				{
					Label(Line+TEXT("\nThe leader's request. It ends when the colony has what it needs."));
					continue;
				}
				const bool bConfirm=Pending==M.MissionId.ToString();
				Option(FString::Printf(TEXT("%s%s\nLapses in %d h"),bConfirm ? TEXT("Confirm abandon    /    ") : TEXT("Abandon    /    "),
					*Line,FMath::CeilToInt(Board->GetMissionHoursLeft(M))),Abandon,nullptr,M.MissionId);
			}
		}
		// The farm: why each bed is at risk and the orders that clear it.
		// Ash and seed come out of this depot's stockpile.
		const auto Farm=Beds(GetWorld(),Depot);
		if (!Farm.IsEmpty() && Depot->Storage)
		{
			Label(TEXT("FARM BEDS    /    Contamination"),true);
			const int32 Ash=Depot->Storage->CountItem(AQRFarmPlotActor::WoodAshId());
			const int32 Seed=Depot->Storage->CountItem(AQRFarmPlotActor::PotatoId());
			int32 Clean=0;
			for (auto* Bed : Farm)
			{
				const bool bToxic=Bed->SoilIsToxic() && !Bed->IsLimed() && Bed->IsVulnerable();
				if (!Bed->AtRisk() && !bToxic && Bed->PressureNow()<1.f) { ++Clean; continue; }
				Label(Bed->RiskReport());
				if (Bed->AtRisk())
				{
					const bool bConfirm=Pending==Bed->GetName();
					Option(bConfirm ? TEXT("Confirm burn    /    The standing crop is lost") :
						TEXT("Burn order    /    Destroy this crop and re-sow clean seed"),BurnBed,Bed);
				}
				if (bToxic) Option(FString::Printf(TEXT("Lime this bed    /    1 Wood Ash Bag  (%d in stock)"),Ash),LimeBed,Bed);
			}
			if (Clean) Label(FString::Printf(TEXT("%d bed(s) with nothing pressing on them."),Clean));
			const auto Hands=DirtyFarmers(GetWorld());
			if (!Hands.IsEmpty())
			{
				FString Names;
				for (auto* Farmer : Hands)
					Names+=FString::Printf(TEXT("%s%s %.1f"),Names.IsEmpty() ? TEXT("") : TEXT(",  "),
						*Farmer->DisplayName.ToString(),Farmer->CropContam);
				Label(TEXT("Dirty hands carry native biology onto Earth crops:   ")+Names+
					TEXT("\nIt halves each day on its own."));
				Option(FString::Printf(TEXT("Farmers scrub up    /    1 Wood Ash Bag  (%d in stock)    /    Clean for 2 days"),Ash),Scrub);
			}
			// Earth crops only exist in a bed the player sows them in.
			if (Seed>0)
				for (auto* Bed : Farm)
					if (Bed->PlantedSeedId!=AQRFarmPlotActor::PotatoId())
					{
						Option(FString::Printf(TEXT("Sow Potato in a %s bed    /    1 Potato  (%d in stock)    /    The standing crop is lost"),
							*Bed->GetPromptName().ToString(),Seed),SowPotato,Bed);
						break;
					}
		}
		return;
	}
	auto* Frame=CastChecked<AQRFramePiece>(Site.Get());
	const bool bSchool=Frame->PlanId()==AQRFramePiece::SchoolId();
	const bool bBed=Frame->PlanId()==AQRFramePiece::BunkId();
	Heading->SetText(FText::FromString(bSchool ? TEXT("FIELD SCHOOL") : bBed ? TEXT("CREW BUNK") : TEXT("LEADER OFFICE")));
	auto Crew=Members(GetWorld());
	auto* Current=Resident(Crew,Frame);
	Label(Current ? FString(TEXT("ASSIGNED    /    "))+Current->DisplayName.ToString() : TEXT("AVAILABLE"),true);
	if (bBed)
	{
		if (Current) Option(TEXT("Release bunk"),Release,Current);
		else for (auto* Person : Crew)
			Option(Person->DisplayName.ToString()+TEXT("    /    ")+Person->GetRoleLabel().ToString()+
				(Person->Career.Bunk.IsValid() ? TEXT("    /    Move here") : TEXT("    /    Assign")),Assign,Person);
		return;
	}
	if (!Selected.IsValid() || !Crew.Contains(Selected.Get()))
	{
		Label(bSchool ? TEXT("One slot per trial. A second leader teaches the course.") :
			TEXT("A leader supervises their current job. Builders and engineers share Engineering. Change jobs in conversation before promotion."));
		for (auto* Person : Crew)
		{
			if (bSchool && !Person->Leads()) continue;
			Option(Person->DisplayName.ToString()+TEXT("    /    ")+Person->GetRoleLabel().ToString()+
				TEXT("\n")+Person->Profile(),Select,Person);
		}
		if (Crew.IsEmpty()) Label(TEXT("Recruit villagers first."));
		return;
	}
	auto* C=Selected.Get();
	const auto& Job=C->Career;
	Option(TEXT("‹    All residents"),Roster);
	Label(C->DisplayName.ToString()+TEXT("    /    ")+C->GetRoleLabel().ToString(),true);
	Label(C->Profile());
	if (!bSchool && C==Current)
	{
		CrewStatus=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(CrewStatus,13,QRFieldUI::Ice);
		CrewStatus->SetAutoWrapText(true);
		Rows->AddChild(CrewStatus);
		UpdateCrewStatus();
	}
	if (Job.Auras.Num()!=3) return;
	if (C->Leads() && !C->AtDesk())
		Label(C->IsTraining() ? TEXT("Team effects paused during training.") : TEXT("Field duty   /   +12 team morale   /   Office effects paused."));
	for (auto* Trainee : Crew)
		if (C->Leads() && Trainee->Career.InstructorOffice==Job.Office)
			Label(TEXT("Teaching   /   Office effects paused."));
	Label(FString::Printf(TEXT("Level %d    /    %s    /    Office pace %+.0f%%"),C->LeaderLevel(),
		C->FitsDepartment() ? TEXT("Specialty match") : TEXT("Mismatch • all buffs suspended"),100.f*(C->CommandRate()-1.f)),true);
	if (C->IsTraining()) Label(FString::Printf(TEXT("Training    %.1f hours left%s"),Job.TrainingHours,
		Job.InstructorOffice.IsValid() ? TEXT("") : TEXT("    /    Waiting for instructor")));
	else if (Job.CooldownHours>0.f) Label(FString::Printf(TEXT("Next trial in %.1f days"),Job.CooldownHours/24.f));
	if (!bSchool && C==Current && !C->IsTraining())
	{
		if (C->AtDesk())
		{
			const auto Team=AQRNPCColonist::Department(C->ColonistRole);
			if (Team==EQRNPCRole::Gatherer || Team==EQRNPCRole::Miner || Team==EQRNPCRole::Engineer)
			{
				const TCHAR* First=Team==EQRNPCRole::Engineer ? TEXT("Build") :
					Team==EQRNPCRole::Miner ? TEXT("Stone") : TEXT("Glassbark");
				const TCHAR* Second=Team==EQRNPCRole::Engineer ? TEXT("Repair") :
					Team==EQRNPCRole::Miner ? TEXT("Scrap") : TEXT("Other materials");
				if (C->FitsDepartment())
					Option(FString(TEXT("Cycle priority    /    "))+(Job.Focus==1 ? First : Job.Focus==2 ? Second : TEXT("Balanced")),CycleFocus,C);
				else Label(TEXT("Priority orders require a matching specialty."));
			}
			Label(TEXT("Field duty suspends command and all three buffs. The team gains 12 morale until recall."));
			Option(TEXT("Help with field work"),Work,C);
			Option(TEXT("Escort me    /    Respond to threats"),Escort,C);
		}
		else Option(TEXT("Recall to office"),Recall,C);
		Option(TEXT("Relieve leader    /    Colony morale −4"),Dismiss,C);
	}
	else if (!bSchool && !C->Leads())
		Option(Job.bVeteran ? TEXT("Appoint veteran    /    No instability") :
			Current ? TEXT("Replace leader    /    Colony morale −4") : TEXT("Appoint to this office"),Promote,C);
	if (bSchool)
	{
		Label(TEXT("Both leaders lose their team effects during training. Costs come from loose pack items and nearby depots. Cooldown is 14 days."));
		if (auto* Mode=GetWorld()->GetAuthGameMode<AQRGameMode>(); Mode && Mode->bCreativeMode) Label(TEXT("Creative    /    Material costs waived"));
	}
	for (int32 I=0; I<3; ++I)
	{
		const auto& Aura=Job.Auras[I];
		const bool bMorale=I==0 && Aura.bAlternative;
		Label(FString::Printf(TEXT("%s    •    T%d    +%.1f%s"),Aura.bAlternative ? AlternateFocus[I] : PrimaryFocus[I],
			Aura.Tier,Aura.Value*(bMorale ? 50.f : 100.f),bMorale ? TEXT(" morale") : TEXT("%")),true);
		if (bSchool && !Current && C->AtDesk() && Job.CooldownHours<=0.f)
		{
			Label(Bill(C,I,Crew.Num()));
			Option(TEXT("Reroll value within tier"),ValueRoll+I,C);
			Option(TEXT("Reroll focus, tier and value"),FullRoll+I,C);
		}
	}
}

void UQRSettlementWidget::Execute(int32 Action,UObject* Subject,const FString& Offer)
{
	using namespace QRSettlement;
	if (!Accessible()) { Close(); return; }
	auto* Player=CastChecked<AQRCharacter>(GetOwningPlayerPawn());
	auto Finish=[&](const FString& Message)
	{
		Pending.Reset();
		Feedback->SetText(FText::FromString(Message));
		Refresh();
	};
	if (Action==Abandon)
	{
		// Two presses: the first arms, the second drops. No reward, no penalty.
		const FString RecordKey=PressedRecord.ToString();
		if (Pending!=RecordKey)
		{
			Pending=RecordKey;
			Feedback->SetText(FText::FromString(TEXT("Press again to abandon. Nothing is refunded or lost.")));
			Refresh();
			return;
		}
		AQRGameMode* Mode=GetWorld()->GetAuthGameMode<AQRGameMode>();
		UQRMissionDirector* Board=Mode ? Mode->MissionDirector.Get() : nullptr;
		const bool bDropped=Board && Board->AbandonMission(PressedRecord);
		if (bDropped) QRUISound::PlayConfirm(this);
		return Finish(bDropped ? TEXT("Mission abandoned. The board has room for another.")
			: TEXT("That mission is no longer on the board."));
	}
	if (Action==BurnBed || Action==LimeBed || Action==Scrub || Action==SowPotato)
	{
		auto* Depot=Cast<AQRDepotActor>(Site.Get());
		auto* Bed=Cast<AQRFarmPlotActor>(Subject);
		if (!Depot || !Depot->Storage || (Action!=Scrub && !Bed)) return Finish(TEXT("That bed is gone."));
		if (Action==BurnBed)
		{
			// Two presses, like every order here that destroys something.
			if (Pending!=Bed->GetName())
			{
				Pending=Bed->GetName();
				Feedback->SetText(FText::FromString(TEXT("Press again to burn the crop. The bed is re-sown with the same clean seed.")));
				Refresh();
				return;
			}
			Bed->BurnAndReplant();
			QRUISound::PlayConfirm(this);
			return Finish(TEXT("Burned and re-sown. Fix what was pressing on the bed or it will turn again."));
		}
		if (Action==SowPotato)
		{
			if (!Depot->Storage->TryRemoveItem(AQRFarmPlotActor::PotatoId(),1)) return Finish(TEXT("No Potato in this depot."));
			Bed->Resow(AQRFarmPlotActor::PotatoId());
			return Finish(TEXT("Sown with Potato. Keep it clear of raw water and of hands that worked the native rows."));
		}
		if (Action==LimeBed && (!Bed->SoilIsToxic() || Bed->IsLimed())) return Finish(TEXT("That bed does not need ash now."));
		if (Action==Scrub && DirtyFarmers(GetWorld()).IsEmpty()) return Finish(TEXT("Every farmer's hands are clean."));
		if (!Depot->Storage->TryRemoveItem(AQRFarmPlotActor::WoodAshId(),1))
			return Finish(TEXT("No Wood Ash Bag in this depot. The Kiln Furnace makes it from charcoal."));
		if (Action==LimeBed)
		{
			Bed->Lime();
			return Finish(TEXT("Limed. The ash holds for a week."));
		}
		for (TActorIterator<AQRNPCColonist> It(GetWorld()); It; ++It)
		{
			It->CropContam=0.f;
			It->WashHoursLeft=QRCrop::WashHours;
		}
		return Finish(TEXT("Lye and hot water. Their hands stay clean for two days."));
	}
	if (auto* Depot=Cast<AQRDepotActor>(Site.Get()))
	{
		auto* Item=Cast<UQRItemInstance>(Subject);
		auto* Src=Action==Store ? Player->Inventory.Get() : Depot->Storage.Get();
		auto* Dst=Action==Store ? Depot->Storage.Get() : Player->Inventory.Get();
		if (!Src || !Dst || !Item || !Item->IsValid() || !Src->Items.Contains(Item))
			return Finish(TEXT("That stack has changed."));
		const int32 Count=Item->Quantity;
		const int32 Left=Count-Src->TransferStackTo(Dst,Item);
		return Finish(FString::Printf(TEXT("Moved %d    /    %d left in place"),Count-Left,Left));
	}
	auto* Frame=CastChecked<AQRFramePiece>(Site.Get());
	auto Crew=Members(GetWorld());
	auto* Current=Resident(Crew,Frame);
	auto* C=Cast<AQRNPCColonist>(Subject);
	if (Action==Roster || Action==Select)
	{
		Selected=C;
		Scroll->ScrollToStart();
		return Finish(TEXT("Review the assignment before committing."));
	}
	if (!C || !Crew.Contains(C)) return Finish(TEXT("This villager is no longer available."));
	auto& Job=C->Career;
	const auto Guid=Frame->Guid();
	auto* GM=GetWorld()->GetAuthGameMode<AQRGameMode>();
	if (!GM || !GM->ColonyState) return;
	const bool bTrial=Action>=ValueRoll && Action<FullRoll+3;
	const int32 AuraIndex=(Action-ValueRoll)%3;
	if (bTrial && !Job.Auras.IsValidIndex(AuraIndex)) return;
	if (Action==Promote || Action==Dismiss || bTrial)
	{
		const FString Quote=bTrial ? Bill(C,AuraIndex,Crew.Num()) : Offer;
		const FString Key=FString::Printf(TEXT("%d|%s|%s|%s|%d"),Action,*C->GetName(),
			*GetNameSafe(Current),*Quote,int32(C->ColonistRole));
		if (Pending!=Key)
		{
			Pending=Key;
			Feedback->SetText(FText::FromString(TEXT("Select again to confirm    /    ")+C->DisplayName.ToString()+TEXT("\n")+Quote));
			return;
		}
	}
	FString Message=TEXT("Assignment updated.");
	if (Frame->PlanId()==AQRFramePiece::BunkId())
	{
		if (!C->Brain || (Current && Current!=C)) return Finish(TEXT("Bunk already assigned."));
		if (Action==Release && Current==C)
		{
			Job.Bunk.Invalidate();
			C->Brain->AssignedBed=C->Brain->HomePosition;
		}
		else if (Action==Assign && !Current) Job.Bunk=Guid;
	}
	else if (Frame->PlanId()==AQRFramePiece::SchoolId() && bTrial)
		Message=Train(Player,Frame,C,Crew,AuraIndex,Action>=FullRoll);
	else if (Frame->PlanId()==AQRFramePiece::OfficeId())
	{
		for (auto* Person : Crew)
			if (Person->Career.InstructorOffice==Guid)
				return Finish(TEXT("The instructor must finish the current trial first."));
		if (Current && Current->IsTraining()) return Finish(TEXT("The assigned leader is in training."));
		if (Action==Promote && !C->Leads())
		{
			if (const auto* Pack=C->FindComponentByClass<UQRInventoryComponent>(); Pack && !Pack->Items.IsEmpty())
				return Finish(TEXT("Let this worker unload before promotion. Check depot space and release follow orders."));
			if (C->ColonistRole==EQRNPCRole::Unassigned || C->ColonistRole==EQRNPCRole::Leader)
				return Finish(TEXT("Choose a working role in conversation first."));
			for (auto* Other : Crew)
				if (Other!=Current && Other->Leads() &&
					AQRNPCColonist::Department(Other->ColonistRole)==AQRNPCColonist::Department(C->ColonistRole))
					return Finish(TEXT("That team has a leader. Use their office to replace them."));
			if (Current)
			{
				if (!Job.bVeteran) GM->ColonyState->ApplyLeadershipChurn(20.f);
				Current->Career.Office.Invalidate();
				Current->SetDuty(EQRLeaderDuty::Office);
			}
			Job.Office=Guid;
			C->SetDuty(EQRLeaderDuty::Office);
			TSet<EQRNPCRole> Roles;
			for (auto* Person : Crew)
				if (Person->ColonistRole!=EQRNPCRole::Unassigned) Roles.Add(Person->ColonistRole);
			if (Roles.Num()>=3) GM->CompleteMission(TEXT("MQ_007"));
		}
		else if (C==Current)
		{
			if (Action==Dismiss)
			{
				GM->ColonyState->ApplyLeadershipChurn(20.f);
				Job.Office.Invalidate();
				C->SetDuty(EQRLeaderDuty::Office);
			}
			else if (Action==Recall) C->SetDuty(EQRLeaderDuty::Office);
			else if (Action==CycleFocus && C->AtDesk() && C->FitsDepartment()) Job.Focus=(Job.Focus+1)%3;
			else if (Action==Work) C->SetDuty(EQRLeaderDuty::FieldWork);
			else if (Action==Escort) C->SetDuty(EQRLeaderDuty::Escort,Player);
		}
		else return Finish(TEXT("This assignment has changed."));
	}
	AQRNPCColonist::AdvanceTeams(GetWorld(),0.f,0.f);
	QRUISound::PlayConfirm(this);
	Finish(Message);
}

void UQRSettlementWidget::UpdateCrewStatus()
{
	auto* Head=Selected.Get();
	if (!Head || !CrewStatus) return;
	const auto Team=AQRNPCColonist::Department(Head->ColonistRole);
	TArray<FString> Lines;
	if (const auto* Mode=GetWorld()->GetAuthGameMode<AQRGameMode>())
	{
		if (Team==EQRNPCRole::Gatherer || Team==EQRNPCRole::Miner)
		{
			const bool Timber=Team==EQRNPCRole::Gatherer;
			const auto Note=Mode->WorkOrderSummary(Timber);
			if (!Note.IsEmpty()) Lines.Add(Note);
			if (Mode->ActiveMissionIds.Contains(Timber ? AQRGameMode::TimberOrder() : AQRGameMode::QuarryOrder()))
				Lines.Add(TEXT("Stores within 80 m of the office count. Reach the target once, then use the supplies."));
		}
		else if (Mode->MissionDirector)
		{
			const FString Note=Mode->MissionDirector->DeskSummary(Team,true);
			if (!Note.IsEmpty()) Lines.Add(Note);
		}
	}
	Lines.Add(TEXT("ON THE ROSTER"));
	for (auto* Member : QRSettlement::Members(GetWorld()))
	{
		if (Member->Leads() || AQRNPCColonist::Department(Member->ColonistRole)!=Team) continue;
		FString Line=Member->DisplayName.ToString()+TEXT("   /   ")+
			(Member->WorkReport.IsEmpty() ? FString(TEXT("At post or off shift")) : Member->WorkReport);
		if (auto* Pack=Member->FindComponentByClass<UQRInventoryComponent>())
			for (const auto& I : Pack->Items)
				if (I && I->IsValid()) Line+=FString::Printf(TEXT("   •   %d × %s"),I->Quantity,
					*FQRItemCatalog::DisplayNameOf(I->Definition->ItemId).ToString());
		Lines.Add(Line);
	}
	CrewStatus->SetText(FText::FromString(FString::Join(Lines,TEXT("\n"))));
}
