#include "QRColonyBoardComponent.h"
#include "QRDefenceDirector.h"
#include "QRStarterSteps.h"
#include "QRColonyActorIndex.h"
#include "QRCampEnvoy.h"
#include "QRCampFood.h"
#include "QRCharacter.h"
#include "QRColonyStateComponent.h"
#include "QRCropRules.h"
#include "QRDepotActor.h"
#include "QRStockRules.h"
#include "QRDragSled.h"
#include "QRFactionCamp.h"
#include "QRFarmPlotActor.h"
#include "QRItemCatalog.h"
#include "QRFoodStore.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLegacyDirector.h"
#include "QRMissionDirector.h"
#include "QRMissionQuests.h"
#include "QRMissionRules.h"
#include "QRMissionSheetWidget.h"
#include "QRCaptive.h"
#include "QRCaptiveDirector.h"
#include "QRCampMoves.h"
#include "QRRouteDirector.h"
#include "QRNeighbourDirector.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRParleyWidget.h"
#include "QRPenDirector.h"
#include "QRPredatorDirector.h"
#include "QRRefugee.h"
#include "QRStoryDirector.h"
#include "QRSurvivalComponent.h"
#include "QRTeamRules.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

// Everything a settlement order does, on the server. The panel is only
// the paper: it sends ids, this checks them and answers in a sentence.
namespace QRColonyOrders
{
	// The panel closes itself at 4.5 m; allow for a guest's lag.
	constexpr float ReachCm=600.f;
	// The parley panel closes itself at 8 m.
	constexpr float TalkReachCm=950.f;
	// Beds a depot serves: the same 80 m the work orders count stores in.
	constexpr double FarmReachCm=8000.;

	static TArray<AQRNPCColonist*> Crew(UWorld* World)
	{
		TArray<AQRNPCColonist*> List;
		for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
			if (It->bRecruited && !It->IsColonistDead()) List.Add(It);
		return List;
	}

	static AQRNPCColonist* Resident(const TArray<AQRNPCColonist*>& Staff,const AQRFramePiece* Site)
	{
		for (AQRNPCColonist* C : Staff)
			if (C->Career.Bunk==Site->Guid() || C->Career.Office==Site->Guid() ||
				C->Career.School==Site->Guid()) return C;
		return nullptr;
	}

	static UQRItemInstance* Stack(const UQRInventoryComponent* Inv,const FGuid& Id)
	{
		if (!Inv || !Id.IsValid()) return nullptr;
		for (UQRItemInstance* Entry : Inv->GetLooseGoods())
			if (Entry->InstanceGuid==Id) return Entry;
		return nullptr;
	}

	// Reserve only loose stacks. Nothing is removed until every requirement is covered.
	static FString Train(AQRCharacter* Player,AQRFramePiece* Site,AQRNPCColonist* C,
		const TArray<AQRNPCColonist*>& Staff,int32 AuraIndex,bool bTier,bool& bDone)
	{
		FQRColonistCareer& Job=C->Career;
		if (!C->AtDesk() || !Job.Auras.IsValidIndex(AuraIndex) || Resident(Staff,Site))
			return TEXT("The school and the trainee must both be available.");
		if (Job.CooldownHours>0) return TEXT("This leader is still recovering.");
		TSet<FGuid> Instructors;
		for (AQRNPCColonist* Other : Staff)
			if (Other->IsTraining()) Instructors.Add(Other->Career.InstructorOffice);
		if (Instructors.Contains(Job.Office)) return TEXT("This leader is teaching another class.");
		AQRNPCColonist* Mentor=nullptr;
		for (AQRNPCColonist* Other : Staff)
			if (Other!=C && Other->AtDesk() && !Instructors.Contains(Other->Career.Office)) { Mentor=Other; break; }
		if (!Mentor) return TEXT("Appoint another available leader to instruct the trial.");
		const auto Cost=QRTeam::Trial(Job.Auras[AuraIndex].Tier,Staff.Num(),Job.Trials);
		const AQRGameMode* Game=Site->GetWorld()->GetAuthGameMode<AQRGameMode>();
		if (!Game || !Player->Inventory) return TEXT("Your pack is not ready. Try again.");
		if (!Game->bCreativeMode)
		{
			int32 Needs[]={Cost.Tokens,Cost.Food,Cost.Meds,Cost.Parts};
			struct FDraw { UQRInventoryComponent* Inv; UQRItemInstance* Item; int32 Amount; };
			TArray<FDraw> Draws;
			auto Reserve=[&](UQRInventoryComponent* Inv)
			{
				if (!Inv) return;
				for (const auto& Entry : Inv->Items)
				{
					if (!Entry || !Entry->IsValid()) continue;
					const UQRItemDefinition* Def=Entry->Definition.Get();
					const int32 Index=Def->ItemId==TEXT("LDR_PROOF_TOKEN") ? 0 :
						Def->ItemId==TEXT("MAT_SCRAP_METAL") ? 3 :
						Def->Category==EQRItemCategory::Food && QRCampFood::Usable(Entry->SpoilProgress) ? 1 :
						Def->Category==EQRItemCategory::Medicine ? 2 : -1;
					if (Index<0 || Needs[Index]==0) continue;
					const int32 Qty=FMath::Min(Entry->Quantity,Needs[Index]);
					Needs[Index]-=Qty;
					Draws.Add(FDraw{Inv,Entry.Get(),Qty});
				}
			};
			Reserve(Player->Inventory);
			for (AQRDepotActor* It : UQRColonyActorIndex::Depots(Site))
				if (Site->GetDistanceTo(It)<=It->PullRadiusCm) Reserve(It->Storage);
			if (Needs[0]+Needs[1]+Needs[2]+Needs[3]>0)
				return FString::Printf(TEXT("Short by %d tokens, %d food, %d medicine and %d scrap."),
					Needs[0],Needs[1],Needs[2],Needs[3]);
			for (const FDraw& D : Draws)
				if (!D.Inv->ConsumeInstance(D.Item,D.Amount)) return TEXT("The stores changed during payment. Try again.");
		}
		Job.TrainingHours=24.f*Cost.Days;
		Job.TrainingSlot=AuraIndex;
		Job.bRollTier=bTier;
		Job.School=Site->Guid();
		Job.InstructorOffice=Mentor->Career.Office;
		++Job.Trials;
		C->SetDuty(EQRLeaderDuty::Training);
		bDone=true;
		return TEXT("Trial started. Instructor   /   ")+Mentor->DisplayName.ToString();
	}

	static FString Farm(AQRDepotActor* Depot,int32 Action,AActor* Subject,FName Record,bool& bDone)
	{
		UWorld* World=Depot->GetWorld();
		AQRFarmPlotActor* Bed=Cast<AQRFarmPlotActor>(Subject);
		if (Bed && FVector::DistSquared(Bed->GetActorLocation(),Depot->GetActorLocation())>FarmReachCm*FarmReachCm) Bed=nullptr;
		if (!Depot->Storage || (Action!=QRSettlement::Scrub && !Bed)) return TEXT("That bed is gone.");
		if (Action==QRSettlement::BurnBed)
		{
			Bed->BurnAndReplant();
			bDone=true;
			return TEXT("Burned and re-sown. Fix what was pressing on the bed or it will turn again.");
		}
		// Seed may lie in the pantry and ash in the general store: any store
		// the beds are served from will do, this one first.
		auto TakeOne=[Depot](FName Id)
		{
			for (const AQRDepotActor* Near : AQRDepotActor::Within(Depot,Depot->GetActorLocation(),float(FarmReachCm)))
				if (Near->Storage->TryRemoveItem(Id,1)) return true;
			return false;
		};
		if (Action==QRSettlement::Sow)
		{
			if (!AQRFarmPlotActor::CanSow(Record)) return TEXT("That does not grow in a bed.");
			if (!TakeOne(Record)) return TEXT("No ")+FQRItemCatalog::DisplayNameOf(Record).ToString()+TEXT(" in the stores near the beds.");
			Bed->Resow(Record);
			bDone=true;
			return Bed->SownLine();
		}
		if (Action==QRSettlement::LimeBed && (!Bed->SoilIsToxic() || Bed->IsLimed())) return TEXT("That bed does not need ash now.");
		if (Action==QRSettlement::Scrub)
		{
			bool bDirty=false;
			for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
				bDirty|=It->bRecruited && !It->IsColonistDead() && QRCrop::Dirty(It->CropContam);
			if (!bDirty) return TEXT("Every farmer's hands are clean.");
		}
		if (!TakeOne(AQRFarmPlotActor::WoodAshId()))
			return TEXT("No Wood Ash Bag in the stores near the beds. The Kiln Furnace makes it from charcoal.");
		bDone=true;
		if (Action==QRSettlement::LimeBed)
		{
			Bed->Lime();
			return TEXT("Limed. The ash holds for a week.");
		}
		for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
		{
			It->CropContam=0.f;
			It->WashHoursLeft=QRCrop::WashHours;
		}
		return TEXT("Lye and hot water. Their hands stay clean for two days.");
	}

	// At another camp's gate. The camp decides; this only checks who may ask.
	static FString Parley(AQRCharacter* Player,AQRCampEnvoy* Who,int32 Action,const FGuid& Item,bool& bDone)
	{
		UQRColonyRelayComponent* Relay=UQRColonyRelayComponent::For(Player);
		AQRFactionCamp* Camp=Who->Camp.Get();
		if (!Relay || !Camp || !Who->CanTalk()) return TEXT("They will not talk to you.");
		if (Player->GetDistanceTo(Who)>TalkReachCm) return TEXT("Come closer to talk.");
		if (Relay->TableWith.Get()!=Camp)
		{
			Relay->Table.Reset();
			Relay->TableWith=Camp;
		}
		return Camp->RunParley(Player,Action,Item,Relay->Table,bDone);
	}

	// People from another camp at this one's edge.
	static FString Newcomers(AQRCharacter* Player,AQRRefugee* Who,int32 Action,bool& bDone)
	{
		UQRNeighbourDirector* Director=UQRNeighbourDirector::Get(Player);
		if (!Director || !Who->CanTalk()) return TEXT("They are gone.");
		if (Player->GetDistanceTo(Who)>TalkReachCm) return TEXT("Come closer to talk.");
		return Director->Answer(Player,Action,bDone);
	}

	static FString Run(AQRCharacter* Player,AActor* Site,int32 Action,AActor* Subject,const FGuid& Item,FName Record,bool& bDone)
	{
		using namespace QRSettlement;
		bDone=false;
		UWorld* World=Player->GetWorld();
		AQRGameMode* Game=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
		if (!Game || (Player->Survival && Player->Survival->bIsDead)) return TEXT("You cannot give orders right now.");
		if (Action>=UQRMissionQuests::AnswerFrom && Action<UQRMissionQuests::AnswerFrom+4)
		{
			UQRMissionQuests* Side=UQRMissionQuests::Get(Player);
			if (!Side || Player->GetDistanceTo(Site)>UQRMissionQuests::AnswerCm) return TEXT("Go nearer first.");
			return Side->Choose(Player,Site,Record,Action-UQRMissionQuests::AnswerFrom,bDone);
		}
		if (AQRDragSled* Sled=Cast<AQRDragSled>(Site)) return Sled->Order(Player,Action,Item,bDone);
		if (AQRCampEnvoy* Who=Cast<AQRCampEnvoy>(Site)) return Parley(Player,Who,Action,Item,bDone);
		if (AQRRefugee* Who=Cast<AQRRefugee>(Site)) return Newcomers(Player,Who,Action,bDone);
		if (AQRCaptive* Who=Cast<AQRCaptive>(Site))
		{
			UQRCaptiveDirector* Captives=UQRCaptiveDirector::Get(Player);
			if (!Captives || !Who->CanTalk()) return TEXT("They have nothing to say.");
			if (Player->GetDistanceTo(Who)>TalkReachCm) return TEXT("Come closer to talk.");
			return Captives->Answer(Player,Who,Action,bDone);
		}
		AQRDepotActor* Depot=Cast<AQRDepotActor>(Site);
		AQRFramePiece* Frame=Cast<AQRFramePiece>(Site);
		if ((!Depot && !(Frame && Frame->IsTerminal())) || Site->IsActorBeingDestroyed() || Player->GetDistanceTo(Site)>ReachCm)
			return TEXT("Step up to the station first.");
		if (Action==Abandon)
		{
			if (!Depot) return TEXT("Missions are dropped at a depot.");
			bDone=Game->MissionDirector && Game->MissionDirector->AbandonMission(Record);
			return bDone ? TEXT("Mission abandoned. The board has room for another.")
				: TEXT("That mission is no longer on the board.");
		}
		if (Action==BurnBed || Action==LimeBed || Action==Scrub || Action==Sow)
			return Depot ? Farm(Depot,Action,Subject,Record,bDone) : FString(TEXT("Farm orders are given at a depot."));
		if (Depot)
		{
			if (Action==SetUse)
			{
				const int32 Kind=AQRDepotActor::KindNamed(Record);
				if (Kind<0) return TEXT("There is no such store.");
				if (const auto* Food=Cast<AQRFoodStore>(Depot)) return Food->TakesWhat();
				if (Kind==Depot->DepotKind) return TEXT("It is that already.");
				Depot->SetKind(QRDepot::Kind(Kind));
				bDone=true;
				const QRDepot::FAbout& Use=QRDepot::About(QRDepot::Kind(Kind));
				return FString::Printf(TEXT("%s: the crew brings %s here now. What belongs elsewhere is carried off when the porters have time."),
					UTF8_TO_TCHAR(Use.Name),UTF8_TO_TCHAR(Use.Holds));
			}
			if (Action==SetWish)
			{
				int32 Good=0, Wish=0;
				const FTCHARToUTF8 Text(*Record.ToString());
				if (!QRStock::Parse(std::string_view(Text.Get(),Text.Length()),Good,Wish)) return TEXT("That amount is not on the list.");
				TArray<int32>& Wishes=Game->WorkOrders.Wishes;
				while (Wishes.Num()<QRStock::GoodCount) Wishes.Add(QRStock::NoWish);
				Wishes[Good]=Wish;
				if (auto* Board=UQRColonyBoardComponent::Get(Player)) Board->Wishes=Wishes;
				bDone=true;
				const FString Name=UTF8_TO_TCHAR(QRStock::Goods[Good].Name), Who=UTF8_TO_TCHAR(QRStock::Goods[Good].Crew);
				return Wish<0 ? FString::Printf(TEXT("%s: the crew sees to it as before."),*Name) :
					Wish==0 ? FString::Printf(TEXT("%s: %s bring no more of it."),*Name,*Who.ToLower()) :
					FString::Printf(TEXT("%s: %s work until the stores hold %d."),*Name,*Who.ToLower(),Wish);
			}
			if (Action==StartRoute || Action==EndRoute)
			{
				UQRRouteDirector* Rounds=UQRRouteDirector::Get(Player);
				if (!Rounds) return TEXT("Not now.");
				return Action==StartRoute ? Rounds->Start(*Depot,Record.ToString(),bDone)
					: Rounds->Stop(*Depot,FCString::Atoi(*Record.ToString()),bDone);
			}
			if (Action!=Store && Action!=Take) return TEXT("This depot cannot do that.");
			UQRInventoryComponent* Src=Action==Store ? Player->Inventory.Get() : Depot->Storage.Get();
			UQRInventoryComponent* Dst=Action==Store ? Depot->Storage.Get() : Player->Inventory.Get();
			UQRItemInstance* Moving=Stack(Src,Item);
			if (!Src || !Dst || !Moving) return TEXT("That stack has changed.");
			if (const auto* Food=Cast<AQRFoodStore>(Depot); Food && Action==Store && !Dst->Takes(Moving->Definition)) return Food->TakesWhat();
			const int32 Count=Moving->Quantity;
			const int32 Moved=Src->TransferStackTo(Dst,Moving);
			bDone=Moved>0;
			if (!Moved) return Action==Store ? TEXT("The stockpile has no room for that.") : TEXT("Your pack has no room for that.");
			return Moved==Count ? FString::Printf(TEXT("Moved %d."),Moved)
				: FString::Printf(TEXT("Moved %d. %d would not fit and stayed where they were."),Moved,Count-Moved);
		}

		if (Action==CallDrill && Frame->PlanId()==AQRFramePiece::OfficeId())
		{
			FString Said;
			UQRDefenceDirector* Defence=UQRDefenceDirector::Get(World);
			bDone=Defence && Defence->CallDrill(Said);
			return Said;
		}
		const TArray<AQRNPCColonist*> Staff=Crew(World);
		AQRNPCColonist* Current=Resident(Staff,Frame);
		AQRNPCColonist* C=Cast<AQRNPCColonist>(Subject);
		if (!C || !Staff.Contains(C)) return TEXT("This villager is no longer available.");
		FQRColonistCareer& Job=C->Career;
		const FGuid Place=Frame->Guid();
		if (!Game->ColonyState || !Place.IsValid()) return TEXT("This station is not ready yet.");
		const bool bTrial=Action>=ValueRoll && Action<FullRoll+3;
		const int32 AuraIndex=(Action-ValueRoll)%3;
		FString Message=TEXT("Assignment updated.");
		if (AQRFramePiece::IsBed(Frame->PlanId()))
		{
			if (!C->Brain || (Current && Current!=C)) return TEXT("Bunk already assigned.");
			if (Action==Release && Current==C)
			{
				Job.Bunk.Invalidate();
				C->Brain->AssignedBed=C->Brain->HomePosition;
			}
			else if (Action==Assign && !Current) Job.Bunk=Place;
			else return TEXT("This assignment has changed.");
		}
		else if (Frame->PlanId()==AQRFramePiece::SchoolId())
		{
			if (!bTrial) return TEXT("The school only runs trials.");
			Message=Train(Player,Frame,C,Staff,AuraIndex,Action>=FullRoll,bDone);
			if (!bDone) return Message;
		}
		else if (Frame->PlanId()==AQRFramePiece::OfficeId())
		{
			for (const AQRNPCColonist* Person : Staff)
				if (Person->Career.InstructorOffice==Place)
					return TEXT("The instructor must finish the current trial first.");
			if (Current && Current->IsTraining()) return TEXT("The assigned leader is in training.");
			if (Action==Promote && !C->Leads())
			{
				if (const auto* Pack=C->FindComponentByClass<UQRInventoryComponent>(); Pack && !Pack->Items.IsEmpty())
					return TEXT("Let this worker unload before promotion. Check depot space and release follow orders.");
				if (C->ColonistRole==EQRNPCRole::Unassigned || C->ColonistRole==EQRNPCRole::Leader)
					return TEXT("Choose a working role in conversation first.");
				for (const AQRNPCColonist* Other : Staff)
					if (Other!=Current && Other->Leads() &&
						AQRNPCColonist::Department(Other->ColonistRole)==AQRNPCColonist::Department(C->ColonistRole))
						return TEXT("That team has a leader. Use their office to replace them.");
				if (Current)
				{
					if (!Job.bVeteran) Game->ColonyState->ApplyLeadershipChurn(20.f);
					Current->Career.Office.Invalidate();
					Current->SetDuty(EQRLeaderDuty::Office);
				}
				Job.Office=Place;
				C->SetDuty(EQRLeaderDuty::Office);
				// MQ_007 is read from the crew by the story director, in its turn.
			}
			else if (C==Current)
			{
				if (Action==Dismiss)
				{
					Game->ColonyState->ApplyLeadershipChurn(20.f);
					Job.Office.Invalidate();
					C->SetDuty(EQRLeaderDuty::Office);
				}
				else if (Action==Recall) C->SetDuty(EQRLeaderDuty::Office);
				else if (Action==CycleFocus && C->AtDesk() && C->FitsDepartment()) Job.Focus=(Job.Focus+1)%3;
				else if (Action==Work) C->SetDuty(EQRLeaderDuty::FieldWork);
				else if (Action==Escort) C->SetDuty(EQRLeaderDuty::Escort,Player);
				else return TEXT("This assignment has changed.");
			}
			else return TEXT("This assignment has changed.");
		}
		else return TEXT("Step up to the station first.");
		AQRNPCColonist::AdvanceTeams(World,0.f,0.f);
		bDone=true;
		return Message;
	}
}

// ── The board ───────────────────────────────────────────────────────────

UQRColonyBoardComponent::UQRColonyBoardComponent()
{
	PrimaryComponentTick.bCanEverTick=false;
	SetIsReplicatedByDefault(true);
}

void UQRColonyBoardComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRColonyBoardComponent, Lines);
	DOREPLIFETIME(UQRColonyBoardComponent, Desks);
	DOREPLIFETIME(UQRColonyBoardComponent, CrewRequest);
	DOREPLIFETIME(UQRColonyBoardComponent, bSurveyOpen);
	DOREPLIFETIME(UQRColonyBoardComponent, FirstSteps);
	DOREPLIFETIME(UQRColonyBoardComponent, Story);
	DOREPLIFETIME(UQRColonyBoardComponent, Legacy);
	DOREPLIFETIME(UQRColonyBoardComponent, Foods);
	DOREPLIFETIME(UQRColonyBoardComponent, Pens);
	DOREPLIFETIME(UQRColonyBoardComponent, Animals);
	DOREPLIFETIME(UQRColonyBoardComponent, Hunters);
	DOREPLIFETIME(UQRColonyBoardComponent, Camp);
	DOREPLIFETIME(UQRColonyBoardComponent, Night);
	DOREPLIFETIME(UQRColonyBoardComponent, Raids);
	DOREPLIFETIME(UQRColonyBoardComponent, Quests);
	DOREPLIFETIME(UQRColonyBoardComponent, Wishes);
	DOREPLIFETIME(UQRColonyBoardComponent, Grids);
	DOREPLIFETIME(UQRColonyBoardComponent, Papers);
	DOREPLIFETIME(UQRColonyBoardComponent, Routes);
	DOREPLIFETIME(UQRColonyBoardComponent, Stores);
}

UQRColonyBoardComponent* UQRColonyBoardComponent::Get(const UObject* WorldContext)
{
	const UWorld* World=WorldContext ? WorldContext->GetWorld() : nullptr;
	const AGameStateBase* State=World ? World->GetGameState() : nullptr;
	return State ? State->FindComponentByClass<UQRColonyBoardComponent>() : nullptr;
}

FString UQRColonyBoardComponent::DeskNote(EQRNPCRole Desk) const
{
	for (const FQRDeskNote& Entry : Desks)
		if (Entry.Desk==Desk) return Entry.Note;
	return FString();
}

// ── The relay ───────────────────────────────────────────────────────────

UQRColonyRelayComponent::UQRColonyRelayComponent()
{
	PrimaryComponentTick.bCanEverTick=false;
	SetIsReplicatedByDefault(true);
}

void UQRColonyRelayComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UQRColonyRelayComponent, Table, COND_OwnerOnly);
}

UQRColonyRelayComponent* UQRColonyRelayComponent::For(const AQRCharacter* Player)
{
	return Player ? Player->FindComponentByClass<UQRColonyRelayComponent>() : nullptr;
}

void UQRColonyRelayComponent::Server_Order(AActor* Site,uint8 Action,AActor* Subject,FGuid Item,FName Record)
{
	// Two quick presses on "one more" are two orders, so none is held back.
	const AQRCharacter* Player=Cast<AQRCharacter>(GetOwner());
	const int32 Number=Player && Player->Inventory ? Player->Inventory->Ask(nullptr) : 0;
	if (Number) Server_NumberedOrder(Number,Site,Action,Subject,Item,Record);
}

void UQRColonyRelayComponent::Server_NumberedOrder_Implementation(int32 Number,AActor* Site,uint8 Action,AActor* Subject,FGuid Item,FName Record)
{
	AQRCharacter* Player=Cast<AQRCharacter>(GetOwner());
	if (!Player || !Player->Inventory) return;
	// Done before, or a flood of them. The panel hears about it either way.
	if (!Player->Inventory->Accept(Number)) { Client_Answer(TEXT("Not so fast. Try that again."),false); return; }
	if (Action==UQRFoodLore::Study) { if (UQRMissionQuests* Side=UQRMissionQuests::Get(this)) Side->NoteStudy(Player,Site); }
	if (UQRFoodLore::Handle(Player,Action,Site,Item)) return;   // needs no station, answers by itself
	bool bDone=false;
	const FString Message=Site ? QRColonyOrders::Run(Player,Site,Action,Subject,Item,Record,bDone)
		: FString(TEXT("That station is gone."));
	Client_Answer(Message,bDone);
}

void UQRColonyRelayComponent::Server_CommitCourse_Implementation(uint8 Course)
{
	const AQRCharacter* Player=Cast<AQRCharacter>(GetOwner());
	const AQRGameMode* Game=Player && Player->GetWorld() ? Player->GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	UQRStoryDirector* Story=Game && Game->MissionDirector ? Game->MissionDirector->GetStory() : nullptr;
	if (!Story || (Player->Survival && Player->Survival->bIsDead)) return;
	bool bDone=false;
	const FString Message=Story->Commit(Course,bDone);
	Client_Answer(Message,bDone);
}

void UQRColonyRelayComponent::Client_Answer_Implementation(const FString& Message,bool bDone)
{
	OnAnswer.Broadcast(Message,bDone);
}

void UQRColonyRelayComponent::Client_OpenParley_Implementation(AQRNPCActor* Who)
{
	if (AQRCharacter* Player=Cast<AQRCharacter>(GetOwner())) UQRParleyWidget::Toggle(Player,Who);
}

void UQRColonyRelayComponent::Client_OpenQuest_Implementation(FName Quest)
{
	if (AQRCharacter* Player=Cast<AQRCharacter>(GetOwner())) UQRMissionSheetWidget::Open(Player,Quest);
}

void UQRColonyRelayComponent::HandlePickup(FName ItemId,int32 Qty)
{
	const auto* Game=GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (Game && Game->MissionDirector) Game->MissionDirector->NotePickup(Cast<AQRCharacter>(GetOwner()),ItemId,Qty);
}

// ── The director's side ─────────────────────────────────────────────────

void UQRMissionDirector::TellAll(const FText& Line) const
{
	const UWorld* World=GetWorld();
	if (!World) return;
	for (FConstPlayerControllerIterator It=World->GetPlayerControllerIterator(); It; ++It)
		if (const APlayerController* PC=It->Get())
			if (AQRCharacter* Player=Cast<AQRCharacter>(PC->GetPawn())) Player->NotifyHUD(Line);
}

void UQRMissionDirector::EnsureRelays()
{
	for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC=It->Get();
		AQRCharacter* Player=PC ? Cast<AQRCharacter>(PC->GetPawn()) : nullptr;
		if (!Player) continue;
		UQRColonyRelayComponent* Relay=UQRColonyRelayComponent::For(Player);
		if (!Relay)
		{
			Relay=NewObject<UQRColonyRelayComponent>(Player,TEXT("ColonyRelay"));
			Relay->RegisterComponent();
		}
		if (Player->Inventory) Player->Inventory->OnItemQuantityAdded.AddUniqueDynamic(Relay,&UQRColonyRelayComponent::HandlePickup);
	}
}

void UQRMissionDirector::PublishBoard()
{
	UWorld* World=GetWorld();
	const AQRGameMode* Game=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Game) return;
	if (UQRNeighbourDirector* Neighbours=UQRNeighbourDirector::Get(this)) Neighbours->Look();
	if (UQRCaptiveDirector* Captives=UQRCaptiveDirector::Get(this)) Captives->Look();
	UQRRouteDirector* Rounds=UQRRouteDirector::Get(this);
	if (Rounds) Rounds->Look();
	if (UQRCampMoves* Moves=UQRCampMoves::Get(this)) Moves->Look();
	if (!Board)
	{
		AGameStateBase* State=World->GetGameState();
		if (!State) return;
		Board=NewObject<UQRColonyBoardComponent>(State,TEXT("ColonyBoard"));
		Board->RegisterComponent();
	}

	if (Board->Wishes!=Game->WorkOrders.Wishes) Board->Wishes=Game->WorkOrders.Wishes;
	TArray<FQRBoardLine> Fresh;
	Fresh.Reserve(ActiveMissions.Num());
	for (const FQRActiveMission& M : ActiveMissions)
	{
		FQRBoardLine& Entry=Fresh.AddDefaulted_GetRef();
		Entry.Id=M.MissionId;
		Entry.Title=GetMissionTitle(M).ToString();
		Entry.Detail=M.bDirective ? M.Detail.ToString() : FString();
		Entry.Done=M.CurrentProgress;
		Entry.Target=M.TargetQuantity;
		Entry.bCanAbandon=QRMissionRules::CanAbandon(M.bDirective);
		Entry.HoursLeft=Entry.bCanAbandon ? FMath::CeilToInt(FMath::Clamp(GetMissionHoursLeft(M),0.f,9999.f)) : 0;
		Entry.bHasLocation=M.bHasTargetLocation && M.Family==EQRMissionFamily::ScoutPOI;
		Entry.Location=M.TargetLocation;
	}
	if (const UQRMissionQuests* Side=UQRMissionQuests::Get(this)) Side->Publish(Fresh,Board->Quests);
	Board->Lines=MoveTemp(Fresh);
	Board->bSurveyOpen=!Game->bCreativeMode && !Game->IsMissionComplete(TEXT("FIELD_FIRST_SPECIES"));
	Board->FirstSteps=QRStarterSteps::Of(*Game);
	if (Story) Story->Publish(Board->Story);
	if (Rounds) Rounds->Publish(Board->Routes,Board->Stores);
	if (const UQRLegacyDirector* Legacy=UQRLegacyDirector::Get(this)) Legacy->Publish(Board->Legacy);
	if (UQRFoodLore* Lore=UQRFoodLore::Get(this)) Lore->Publish(Board->Foods);
	if (UQRPenDirector* Pens=UQRPenDirector::Get(this)) Pens->Publish(Board->Pens,Board->Animals);
	if (UQRCampLife* Life=UQRCampLife::Get(this)) Life->Publish(Board->Camp);
	if (const UQRPredatorDirector* Wild=UQRPredatorDirector::Get(this)) Board->Hunters=Wild->Describe();

	// One pass over the crew: the longest-stalled lead, and which desks are staffed.
	const AQRNPCColonist* Stalled=nullptr;
	TArray<EQRNPCRole,TInlineAllocator<8>> Staffed;
	for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
	{
		if (!It->Leads() || It->IsColonistDead()) continue;
		Staffed.AddUnique(AQRNPCColonist::Department(It->ColonistRole));
		if (It->Career.bRecoveryGoal && (!Stalled || It->Career.BlockedHours>Stalled->Career.BlockedHours)) Stalled=It;
	}
	Board->CrewRequest=Stalled ? AQRNPCColonist::Guidance(Stalled->Career.Bottleneck)+TEXT("\nResume work • ")+
		AQRNPCColonist::RoleName(AQRNPCColonist::Department(Stalled->ColonistRole)) : FString();
	// Somebody who is about to leave matters more.
	if (const FString Notice=AQRNPCColonist::LeaverNotice(World); !Notice.IsEmpty()) Board->CrewRequest=Notice;

	TArray<FQRDeskNote> Notes;
	for (const EQRNPCRole Team : Staffed)
	{
		FString Note;
		if (Team==EQRNPCRole::Gatherer || Team==EQRNPCRole::Miner)
		{
			const bool bTimber=Team==EQRNPCRole::Gatherer;
			Note=Game->WorkOrderSummary(bTimber);
			if (Game->ActiveMissionIds.Contains(bTimber ? AQRGameMode::TimberOrder() : AQRGameMode::QuarryOrder()))
				Note+=FString(Note.IsEmpty() ? TEXT("") : TEXT("\n"))+
					TEXT("Stores within 80 m of the office count. Reach the target once, then use the supplies.");
		}
		else Note=DeskSummary(Team,true);
		if (Note.IsEmpty()) continue;
		FQRDeskNote& Entry=Notes.AddDefaulted_GetRef();
		Entry.Desk=Team;
		Entry.Note=MoveTemp(Note);
	}
	Board->Desks=MoveTemp(Notes);
}
