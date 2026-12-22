// Department directives: the rows of DT_LeaderDirectives, issued by the
// head of the matching department and measured from the colony itself.
// The rules (clause grammar, progress, board order, pressure) are in
// QRDirectiveRules.h; this file only reads the world and applies them.
#include "QRMissionDirector.h"
#include "QRCampCount.h"
#include "QRColonyActorIndex.h"
#include "QRDirectiveRules.h"
#include "QRCropRules.h"
#include "QRWorkRules.h"
#include "QRArmoryRackActor.h"
#include "QRCharacter.h"
#include "QRColonyStateComponent.h"
#include "QRCraftingBench.h"
#include "QRDefenceDirector.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRFarmPlotActor.h"
#include "QRFoodLore.h"
#include "QRFoodStore.h"
#include "QRSurvivalComponent.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLeaderComponent.h"
#include "QRMapDirector.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRResearchComponent.h"
#include "QRWildlifeBase.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include <string_view>

namespace QRDirectiveBoard
{
	struct FEntry
	{
		FName Id;
		FQRLeaderDirectiveRow Row;
	};

	// The two requests the game had before the table, word for word as
	// their rows import, so a project where qr_import_leader_directives
	// has not been run yet plays as it did.
	static void Fallback(TArray<FEntry>& Out)
	{
		FEntry Timber;
		Timber.Id=AQRGameMode::TimberOrder();
		Timber.Row.LeaderRole=EQRNPCRole::Gatherer;
		Timber.Row.Title=NSLOCTEXT("QR","DirTimberTitle","Empty Yard, Empty Walls");
		Timber.Row.Trigger=TEXT("Stock:MAT_*_LOG < 8");
		Timber.Row.Objective=TEXT("Peak Stock:MAT_*_LOG >= 8 and Count WallsDone >= 2");
		Timber.Row.Requires=TEXT("Pieces:Depot >= 1");
		Timber.Row.PartLabels=TEXT("Stock logs; Build or repair walls");
		Timber.Row.Concern=NSLOCTEXT("QR","DirTimberConcern","We're short of logs. We need enough timber for the next walls.");
		Timber.Row.EscalateHours=72.f;
		Timber.Row.RewardXP=1.f;
		Timber.Row.RewardDeptMorale=4.f;
		Timber.Row.RewardFocus=TEXT("TimberPriority");
		Timber.Row.RewardFocusHours=24.f;
		Out.Add(Timber);

		FEntry Stone;
		Stone.Id=AQRGameMode::QuarryOrder();
		Stone.Row.LeaderRole=EQRNPCRole::Miner;
		Stone.Row.Title=NSLOCTEXT("QR","DirStoneTitle","Stone Before Ambition");
		Stone.Row.Trigger=TEXT("Stock:MAT_STONE_CHUNK,MAT_SCRAP_METAL < 12");
		Stone.Row.Objective=TEXT("Peak Stock:MAT_STONE_CHUNK,MAT_SCRAP_METAL >= 12");
		Stone.Row.Requires=TEXT("Pieces:Depot >= 1");
		Stone.Row.PartLabels=TEXT("Stock stone or scrap");
		Stone.Row.Concern=NSLOCTEXT("QR","DirStoneConcern","The stone pile is running low. We need stone or scrap before the next job.");
		Stone.Row.EscalateHours=72.f;
		Stone.Row.RewardDeptMorale=4.f;
		Out.Add(Stone);
	}

	static void Rows(const UDataTable* Table,TArray<FEntry>& Out)
	{
		if (Table && Table->GetRowStruct()==FQRLeaderDirectiveRow::StaticStruct())
		{
			for (const auto& Pair : Table->GetRowMap())
			{
				if (const FQRLeaderDirectiveRow* Row=reinterpret_cast<const FQRLeaderDirectiveRow*>(Pair.Value))
					Out.Add({Pair.Key,*Row});
			}
		}
		if (Out.IsEmpty()) Fallback(Out);
	}

	static QRDirective::List Parsed(const FString& Text,std::string_view Joiner,bool bWithMode)
	{
		const FTCHARToUTF8 Narrow(*Text);
		return QRDirective::ParseList(std::string_view(Narrow.Get(),Narrow.Length()),Joiner,bWithMode);
	}

	static float Patience(const FQRLeaderDirectiveRow& Row)
	{
		return Row.EscalateHours>0.f ? Row.EscalateHours : QRDirective::DefaultEscalateHours(Row.Tier);
	}

	struct FColony
	{
		UWorld* World=nullptr;
		AQRGameMode* Game=nullptr;
		FVector Office=FVector::ZeroVector;
		const AQRNPCColonist* Head=nullptr;
	};

	// "" = every kind, an unknown word = false.
	static bool StoreKind(std::string_view Word,int32& Out)
	{
		Out=Word.empty() ? INDEX_NONE : QRDepot::Find(Word);
		return Word.empty() || Out>0;
	}

	// One reading of the colony for a clause. -1 = this build cannot
	// measure it, and the row is then neither offered nor kept up.
	// Every name in QRDirective::Measures has its branch here.
	static int32 Read(const FColony& Colony,const QRDirective::Clause& Clause)
	{
		const std::string_view What(Clause.Measure), Arg(Clause.Param);
		UWorld* World=Colony.World;
		int32 Total=0;
		if (What=="Stock" || What=="Kinds")
		{
			TSet<FName> Seen;
			for (AQRDepotActor* It : UQRColonyActorIndex::Depots(World))
			{
				if (!It->Storage || FVector::DistSquared(It->GetActorLocation(),Colony.Office)>8000.*8000.) continue;
				for (const auto& Item : It->Storage->Items)
				{
					if (!Item || !Item->IsValid()) continue;
					const FTCHARToUTF8 Key(*Item->Definition->ItemId.ToString());
					if (!QRDirective::Match(Arg,std::string_view(Key.Get(),Key.Length()))) continue;
					Total+=Item->Quantity;
					Seen.Add(Item->Definition->ItemId);
				}
			}
			return What=="Kinds" ? Seen.Num() : Total;
		}
		// Counted from events (NoteEvent) or from the clock, never from a reading.
		if (QRDirective::IsEvent(What) || What=="Days") return 0;
		if (What=="WallsWorn" || What=="WallsOpen")
		{
			const bool bWorn=What=="WallsWorn";
			for (TActorIterator<AQRFramePiece> It(World); It; ++It)
				if (!It->IsTerminal() && (bWorn ? It->NeedsRepair() : It->Unfinished())) ++Total;
			return Total;
		}
		if (What=="Pieces")
		{
			if (Arg=="Depot") Total=QRCampCount::Depots(World);
			else if (Arg=="Bench") { for (TActorIterator<AQRCraftingBench> It(World); It; ++It) ++Total; }
			else if (Arg=="Rack") { for (TActorIterator<AQRArmoryRackActor> It(World); It; ++It) ++Total; }
			else if (Arg=="Plot") { for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It) ++Total; }
			else if (Arg=="Lab")
			{
				for (TActorIterator<AQRCraftingBench> It(World); It; ++It) Total+=It->IsResearchBench();
			}
			else if (Arg=="Larder") { for (TActorIterator<AQRFoodStore> It(World); It; ++It) ++Total; }
			else if (Arg=="Lamp") { for (TActorIterator<AQRFramePiece> It(World); It; ++It) Total+=It->PlanId()==AQRFramePiece::LampId() && !It->LampOff(); }
			else return -1;
			return Total;
		}
		if (What=="Beds")
		{
			const bool bRisk=Arg=="AtRisk", bMutated=Arg=="Mutated", bEarth=Arg=="Earth", bPlanted=Arg=="Planted", bRaw=Arg=="RawWater";
			if (!bRisk && !bMutated && !bEarth && !bPlanted && !bRaw && Arg!="All") return -1;
			for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
			{
				if (bRisk ? It->AtRisk() : bMutated ? It->BaseState==EQREarthCropBaseState::Mutated :
					bEarth ? It->IsVulnerable() : bPlanted ? !It->PlantedSeedId.IsNone() :
					bRaw ? It->DrawsRawWater() && !It->PlantedSeedId.IsNone() : true) ++Total;
			}
			return Total;
		}
		const bool bDirty=What=="DirtyFarmers", bBunk=What=="Unhoused";
		const bool bHurt=What=="Wounded", bSick=What=="Sick", bTired=What=="Tired", bLow=What=="Downcast", bPacks=What=="Packing", bGreen=What=="GreenHeads";
		if (bDirty || bBunk || bHurt || bSick || bTired || bLow || bPacks || bGreen || What=="Roster")
		{
			int64 Job=INDEX_NONE;
			if ((bTired || What=="Roster") && !Arg.empty())
			{
				Job=StaticEnum<EQRNPCRole>()->GetValueByNameString(FString(ANSI_TO_TCHAR(Clause.Param)));
				if (Job==INDEX_NONE) return -1;
			}
			for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
			{
				if (!It->bRecruited || It->IsColonistDead()) continue;
				if (bDirty ? (It->ColonistRole==EQRNPCRole::Farmer && It->WashHoursLeft<=0.f && QRCrop::Dirty(It->CropContam)) :
					bBunk ? !It->Career.Bunk.IsValid() : bHurt ? QRCampCount::IsWounded(*It) :
					bSick ? It->Survival && It->Survival->IsIll() :
					bLow ? It->CurrentMood()<35.f : bPacks ? It->GaveNotice() : bGreen ? It->Leads() && It->Aptitude()<3.f :
					(Job==INDEX_NONE || int64(It->ColonistRole)==Job) && (!bTired || QRCampCount::IsTired(*It))) ++Total;
			}
			return Total;
		}
		if (What=="Blocked")
		{
			if (!Colony.Head || Arg.empty()) return -1;
			const FName Issue(ANSI_TO_TCHAR(Clause.Param));
			const EQRNPCRole Desk=AQRNPCColonist::Department(Colony.Head->ColonistRole);
			for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World))
				if (It->bRecruited && !It->IsColonistDead() && AQRNPCColonist::Department(It->ColonistRole)==Desk && It->WorkBlocker==Issue) ++Total;
			return Total;
		}
		if (What=="Tech" || What=="PartsMissing" || What=="Study")
		{
			const AGameStateBase* Shared=World->GetGameState();
			const UQRResearchComponent* Research=Shared ? Shared->FindComponentByClass<UQRResearchComponent>() : nullptr;
			if (!Research || Arg.empty()) return -1;
			const FName Id(ANSI_TO_TCHAR(Clause.Param));
			if (What=="Study") return UQRResearchComponent::IsMicroResearch(Id) ? Research->GetMicroResearchStacks(Id) : -1;
			if (What=="Tech") return Research->IsTechUnlocked(Id) ? 1 : 0;
			return Research->GetNodeDefinition(Id) ? Research->GetMissingReferences(Id).Num() : -1;
		}
		if (What=="Depots" || What=="Kept" || What=="Loose")
		{
			int32 Kind=INDEX_NONE;
			if (!StoreKind(Arg,Kind) || (What=="Depots" && Kind<0)) return -1;
			if (What=="Depots") return QRCampCount::Stores(World,QRDepot::Kind(Kind));
			const QRCampCount::FGoods Have=QRCampCount::Goods(World);
			for (int32 I=1; I<QRDepot::KindCount; ++I)
				if (Kind<0 || I==Kind) Total+=What=="Kept" ? Have.Kept[I] : Have.Loose(I);
			return Total;
		}
		if (What=="Filled") return QRCampCount::Filled(QRCampCount::Goods(World),AQRNPCColonist::CampHeads(World));
		if (What=="Relays")
		{
			FVector Camp=Colony.Office;
			Colony.Game->GetColonyAnchor(Camp);
			return QRCampCount::Relays(World,Camp);
		}
		if (What=="SpoiledFood") return QRCampCount::SpoiledFood(World);
		if (What=="WornTools") return QRCampCount::WornTools(World);
		if (What=="Sleds") return QRCampCount::Sleds(World);
		if (What=="Kits")
		{
			for (TActorIterator<AQRArmoryRackActor> It(World); It; ++It) Total+=It->GetKitsAvailable()+It->GetKitsCheckedOut();
			return Total;
		}
		if (What=="Posts")
		{
			using QRDefence::Place;
			if (Arg=="Supplied")
			{
				for (TActorIterator<AQRDefencePiece> It(World); It; ++It) Total+=It->Supplied();
				return Total;
			}
			const Place Want=Arg=="WatchPost" ? Place::WatchPost : Arg=="SafeRoom" ? Place::SafeRoom :
				Arg=="RallyPoint" ? Place::RallyPoint : Arg=="Locker" ? Place::Locker : Place::None;
			if (Want==Place::None) return -1;
			for (TActorIterator<AQRDefencePiece> It(World); It; ++It) Total+=It->GetPlace()==Want;
			return Total;
		}
		if (What=="Raids")
		{
			const UQRDefenceDirector* Defence=UQRDefenceDirector::Get(World);
			if (!Defence || (Arg!="Any" && Arg!="Loss")) return -1;
			for (const FQRRaidReport& Each : Defence->GetReports())
				Total+=Colony.Game->DayNumber-Each.Day<3 && (Each.bLoss || Arg=="Any");
			return Total;
		}
		if (What=="Waiting") return QRCampCount::Waiting(World,Arg);
		if (What=="Served" || What=="Unserved")
		{
			int32 Without=0;
			QRCampCount::Served(World,Total,Without);
			return What=="Served" ? Total : Without;
		}
		if (What=="PowerShort") return QRCampCount::ShortOfPower(World);
		if (What=="StuckProjects") return QRCampCount::StuckProjects(World);
		if (What=="Foods")
		{
			if (Arg!="Meat" && Arg!="Plant" && Arg!="Any") return -1;
			return QRCampCount::Untested(World,Arg!="Plant",Arg!="Meat");
		}
		if (What=="Protocol")
		{
			const UQRFoodLore* Lore=UQRFoodLore::Get(World);
			return Lore && (Arg=="Animal" || Arg=="Plant") ? Lore->ProtocolLevel(Arg=="Animal") : -1;
		}
		if (What=="Reports")
		{
			const UQRMapDirector* Map=UQRMapDirector::Get(World);
			return Map ? Map->GetReportsPinned() : -1;
		}
		if (What=="HeadLevel") return Colony.Head ? Colony.Head->LeaderLevel() : -1;
		if (What=="Mounts")
		{
			if (Arg=="Hungry") return QRCampCount::HungryMounts(World);
			if (Arg!="Tame") return -1;
			for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
				if (const auto* Care=It->FindComponentByClass<UQRMountHusbandryComponent>()) Total+=Care->bIsTamed;
			return Total;
		}
		if (What=="Morale") return FMath::RoundToInt(Colony.Game->ColonyState->ColonyMorale);
		if (What=="FoodDays") return FMath::FloorToInt(Colony.Game->GetColonyFoodDays());
		return -1;
	}

	static void MoveDeskMorale(UQRColonyStateComponent* Colony,EQRNPCRole Desk,float Delta)
	{
		for (auto& Record : Colony->SurvivorRecords)
		{
			if (Record.bIsAlive && AQRNPCColonist::Department(Record.CurrentRole)==Desk)
				Record.Morale=FMath::Clamp(Record.Morale+Delta,0.f,100.f);
		}
	}

	// The timber and stone requests predate the table and kept their
	// progress in FQRWorkOrders. A new state takes that over once; after
	// that the old record is kept in step, because haulers, the settlement
	// panel and WorkOrderSummary still read it.
	static void SeedLegacy(const FQRWorkOrders& Old,FQRDirectiveSaveData& State)
	{
		if (State.Id==AQRGameMode::TimberOrder())
		{
			State.WaitHours=Old.TimberDelay;
			State.Best={Old.Logs,Old.Walls.Num()};
			State.Counted=Old.Walls;
		}
		else if (State.Id==AQRGameMode::QuarryOrder())
		{
			State.WaitHours=Old.QuarryDelay;
			State.Best={Old.Minerals};
		}
	}

	static void MirrorLegacy(const FQRDirectiveSaveData& State,FQRWorkOrders& Old)
	{
		const int32 Peak=State.Best.IsValidIndex(0) ? State.Best[0] : 0;
		if (State.Id==AQRGameMode::TimberOrder())
		{
			Old.TimberDelay=State.WaitHours;
			Old.Logs=FMath::Clamp(Peak,0,8);
			Old.Walls.Reset();
			for (const FGuid& Wall : State.Counted)
				if (Old.Walls.Num()<2) Old.Walls.Add(Wall);
		}
		else if (State.Id==AQRGameMode::QuarryOrder())
		{
			Old.QuarryDelay=State.WaitHours;
			Old.Minerals=FMath::Clamp(Peak,0,12);
		}
	}

	// Find or add. The returned index stays good; a reference would not
	// survive the next add.
	static int32 StateOf(TArray<FQRDirectiveSaveData>& States,FName Id,const FQRWorkOrders& Old)
	{
		const int32 Found=States.IndexOfByPredicate([&](const FQRDirectiveSaveData& Kept) { return Kept.Id==Id; });
		if (Found!=INDEX_NONE) return Found;
		FQRDirectiveSaveData Fresh;
		Fresh.Id=Id;
		SeedLegacy(Old,Fresh);
		return States.Add(Fresh);
	}

	static void Close(FQRDirectiveSaveData& State,float CooldownHours)
	{
		State.bActive=false;
		State.WaitHours=0.f;
		State.CooldownHours=CooldownHours;
		State.EscalateLeft=0.f;
		State.Escalations=0;
		State.Start.Reset();
		State.Best.Reset();
		State.Counted.Reset();
	}
}

void UQRMissionDirector::EvaluateDepartment(AQRNPCColonist* Head,const FVector& Office,float Hours,bool bOnDuty)
{
	UWorld* World=GetWorld();
	AQRGameMode* Game=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Head || !Game || Game->bCreativeMode || !Game->ColonyState || Hours<=0.f) return;
	const EQRNPCRole Desk=AQRNPCColonist::Department(Head->ColonistRole);
	const QRDirectiveBoard::FColony Colony{World,Game,Office,Head};
	TArray<QRDirectiveBoard::FEntry> All;
	QRDirectiveBoard::Rows(LeaderDirectiveTable,All);
	// Every player in the session hears a desk, not only the host.
	const auto Tell=[this](const FText& Line) { TellAll(Line); };

	// Counting the whole camp for every row costs time, so the desks take
	// turns: each looks every LookHours, one tick after the other.
	if (Head->DeskHours<0.f) Head->DeskHours=.02f*float(uint8(Desk)%10);
	Head->DeskHours+=Hours;
	const float Passed=Head->DeskHours>=QRDirective::LookHours ? Head->DeskHours : 0.f;
	if (Passed>0.f) Head->DeskHours=0.f;

	int32 Out=0;                                        // requests out across every desk
	const QRDirectiveBoard::FEntry* Mine=nullptr;       // this desk's live request
	const QRDirectiveBoard::FEntry* Next=nullptr;       // the most pressing one ready to be asked
	for (const QRDirectiveBoard::FEntry& Entry : All)
	{
		FQRDirectiveSaveData& State=DirectiveStates[QRDirectiveBoard::StateOf(DirectiveStates,Entry.Id,Game->WorkOrders)];
		// Issued by the old work-order code, or by a save from before
		// directive states existed: carry on with it.
		if (!State.bActive && Game->ActiveMissionIds.Contains(Entry.Id))
		{
			State.bActive=true;
			State.EscalateLeft=QRDirectiveBoard::Patience(Entry.Row);
			State.Start.Reset();
		}
		if (State.bActive) ++Out;
		if (Entry.Row.LeaderRole!=Desk) continue;
		if (State.bActive)
		{
			if (!Mine) Mine=&Entry;
			continue;
		}
		if (Passed<=0.f || Game->IsMissionComplete(Entry.Id)) continue;
		State.CooldownHours=FMath::Max(0.f,State.CooldownHours-Passed);

		// Wanted only while the systems it needs exist, a trigger clause
		// holds, and every objective clause can be read.
		const QRDirective::List Needs=QRDirectiveBoard::Parsed(Entry.Row.Requires," and ",false);
		const QRDirective::List Asks=QRDirectiveBoard::Parsed(Entry.Row.Trigger," or ",false);
		const QRDirective::List Goal=QRDirectiveBoard::Parsed(Entry.Row.Objective," and ",true);
		bool bWanted=State.CooldownHours<=0.f && Needs.bValid && Asks.Usable() && Goal.Usable();
		for (int32 I=0; bWanted && I<Needs.Num; ++I)
		{
			const int32 Now=QRDirectiveBoard::Read(Colony,Needs.Items[I]);
			bWanted=Now>=0 && QRDirective::Holds(Needs.Items[I].Compare,Now,Needs.Items[I].Value);
		}
		bool bAsked=false;
		for (int32 I=0; bWanted && I<Asks.Num; ++I)
		{
			const int32 Now=QRDirectiveBoard::Read(Colony,Asks.Items[I]);
			bWanted=Now>=0;
			bAsked|=bWanted && QRDirective::Holds(Asks.Items[I].Compare,Now,Asks.Items[I].Value);
		}
		for (int32 I=0; bWanted && I<Goal.Num; ++I)
			bWanted=QRDirectiveBoard::Read(Colony,Goal.Items[I])>=0;
		if (!bWanted || !bAsked)
		{
			State.WaitHours=0.f;
			QRDirectiveBoard::MirrorLegacy(State,Game->WorkOrders);
			continue;
		}
		// The head has to be at the desk to notice, and notices sooner
		// with experience.
		if (!bOnDuty) continue;
		State.WaitHours+=Passed;
		QRDirectiveBoard::MirrorLegacy(State,Game->WorkOrders);
		if (QRWork::Escalation(QRDirective::BlockerSeverity(Entry.Row.Priority),State.WaitHours,.8f+.04f*Head->Aptitude())<100.f) continue;
		if (!Next || QRDirective::Rank(Entry.Row.Priority,Entry.Row.Tier)>QRDirective::Rank(Next->Row.Priority,Next->Row.Tier))
			Next=&Entry;
	}

	if (!Mine && Next && QRDirective::RoomFor(Out,Next->Row.Priority))
	{
		FQRDirectiveSaveData& Issued=DirectiveStates[QRDirectiveBoard::StateOf(DirectiveStates,Next->Id,Game->WorkOrders)];
		QRDirectiveBoard::Close(Issued,0.f);
		Issued.bActive=true;
		Issued.EscalateLeft=QRDirectiveBoard::Patience(Next->Row);
		Game->ActivateMission(Next->Id);
		Mine=Next;
		Tell(FText::Format(NSLOCTEXT("QR","DirAsked","{0} lead: {1}"),
			FText::FromString(AQRNPCColonist::RoleName(Desk)),Next->Row.Concern));
	}
	if (!Mine) return;

	const FName Id=Mine->Id;
	const FQRLeaderDirectiveRow& Row=Mine->Row;
	FQRDirectiveSaveData& Live=DirectiveStates[QRDirectiveBoard::StateOf(DirectiveStates,Id,Game->WorkOrders)];
	UQRLeaderComponent* Boss=Game->ColonyLeader;
	const auto Drop=[&](bool bCompleted,float CooldownHours)
	{
		if (Boss) Boss->RemoveDirective(Id);
		EndDirective(Id,bCompleted);
		// Once-only rows stay in CompletedMissionIds (the mine route reads
		// the stone order there); repeatable ones just leave the list.
		if (bCompleted && Row.RepeatHours<=0.f) Game->CompleteMission(Id);
		else Game->ActiveMissionIds.Remove(Id);
		QRDirectiveBoard::Close(Live,CooldownHours);
		QRDirectiveBoard::MirrorLegacy(Live,Game->WorkOrders);
	};

	const QRDirective::List Goal=QRDirectiveBoard::Parsed(Row.Objective," and ",true);
	int32 Now[4]={};
	bool bReadable=Goal.Usable();
	for (int32 I=0; bReadable && I<Goal.Num; ++I)
	{
		Now[I]=QRDirectiveBoard::Read(Colony,Goal.Items[I]);
		bReadable=Now[I]>=0;
	}
	if (!bReadable)
	{
		// The data changed under a live request. Never leave one up that
		// nothing can complete.
		UE_LOG(LogTemp,Warning,TEXT("[QRMissionDirector] directive '%s' can no longer be measured; withdrawn"),*Id.ToString());
		Drop(false,0.f);
		return;
	}
	if (Live.Start.Num()!=Goal.Num)
	{
		Live.Start.SetNumZeroed(Goal.Num);
		for (int32 I=0; I<Goal.Num; ++I) Live.Start[I]=Now[I];
	}
	Live.Best.SetNumZeroed(Goal.Num);

	// "Held Days": the hours for which everything else on the request held.
	// WaitHours has no other use while a request is out, and it is saved.
	int32 Clock=INDEX_NONE;
	bool bHolds=true;
	for (int32 I=0; I<Goal.Num; ++I)
	{
		const QRDirective::Clause& Clause=Goal.Items[I];
		if (Clause.How==QRDirective::Mode::Held) Clock=I;
		else bHolds=bHolds && QRDirective::Met(Clause,Now[I],
			Clause.How==QRDirective::Mode::Count ? Live.Counted.Num() : Live.Best[I],Live.Start[I]);
	}
	if (Clock!=INDEX_NONE)
	{
		Live.WaitHours=QRDirective::HeldHours(Live.WaitHours,Hours,bHolds);
		Live.Best[Clock]=FMath::FloorToInt(Live.WaitHours);
	}

	TArray<FString> Labels;
	Row.PartLabels.ParseIntoArray(Labels,TEXT(";"));
	int32 Done=0, Target=0;
	bool bMet=true;
	FString Detail;
	for (int32 I=0; I<Goal.Num; ++I)
	{
		const QRDirective::Clause& Clause=Goal.Items[I];
		if (Clause.How==QRDirective::Mode::Count) Live.Best[I]=Live.Counted.Num();
		else if (Clause.How==QRDirective::Mode::Peak || Clause.How==QRDirective::Mode::Gain) Live.Best[I]=FMath::Max(Live.Best[I],Now[I]);
		const int32 PartGoal=QRDirective::Target(Clause,Live.Start[I]);
		const int32 PartDone=QRDirective::Done(Clause,Now[I],Live.Best[I],Live.Start[I]);
		Done+=PartDone;
		Target+=PartGoal;
		bMet=bMet && QRDirective::Met(Clause,Now[I],Live.Best[I],Live.Start[I]);
		const FString Label=Labels.IsValidIndex(I) ? Labels[I].TrimStartAndEnd() : FString(TEXT("Progress"));
		Detail+=FString::Printf(TEXT("%s%s   %d/%d"),I>0 ? TEXT("    •    ") : TEXT(""),*Label,PartDone,PartGoal);
	}

	// The colony leader carries the request: its patience clock, the
	// morale it costs each time that runs out, and the lift when answered.
	if (Boss)
	{
		const FQRLeaderDirective* Asked=Boss->FindDirective(Id);
		if (!Asked || Asked->bIsResolved)
		{
			FQRLeaderDirective Ask;
			Ask.DirectiveId=Id;
			Ask.Title=Row.Title;
			Ask.Description=Row.Concern;
			Ask.LeaderType=Boss->LeaderType;
			Ask.AffectedStat=FName(*AQRNPCColonist::RoleName(Desk));
			Ask.Severity=FMath::Clamp(Row.Severity,0.f,1.f);
			Ask.EscalationTimeHours=Live.EscalateLeft>0.f ? Live.EscalateLeft : QRDirectiveBoard::Patience(Row);
			Ask.Escalations=Live.Escalations;
			Ask.ReescalateHours=QRDirectiveBoard::Patience(Row);
			Boss->AddDirective(Ask);
		}
		else
		{
			Live.EscalateLeft=Asked->EscalationTimeHours;
			// Failure pressure, once per time the patience ran out: the
			// department's morale and its head's nerve.
			for (; !bMet && Live.Escalations<Asked->Escalations; ++Live.Escalations)
			{
				QRDirectiveBoard::MoveDeskMorale(Game->ColonyState.Get(),Desk,-QRDirective::PressureMorale(Row.Severity));
				Head->Career.ShakenHours=FMath::Max(Head->Career.ShakenHours,QRDirective::ShakenHours);
				Tell(FText::Format(NSLOCTEXT("QR","DirPressed","{0} is still unanswered. {1}"),Row.Title,Row.FailureText));
			}
		}
	}

	Detail+=FString::Printf(TEXT("\n%s lead   /   %.0f h of patience left"),*AQRNPCColonist::RoleName(Desk),Live.EscalateLeft);
	const FText DetailText=FText::FromString(Detail);
	IssueColonyDirective(Id,NAME_None,Target,Row.Title,DetailText);
	SetDirectiveProgress(Id,Done,Target);
	for (FQRActiveMission& M : ActiveMissions)
		if (M.bDirective && M.MissionId==Id) M.Detail=DetailText;

	if (bMet)
	{
		// Rewards the game really has: the head's leadership XP, morale,
		// and a work focus. Nothing is handed over from nowhere.
		Head->Career.XP+=FMath::Max(0.f,Row.RewardXP);
		if (Row.RewardDeptMorale>0.f) QRDirectiveBoard::MoveDeskMorale(Game->ColonyState.Get(),Desk,Row.RewardDeptMorale);
		if (Row.RewardColonyMorale>0.f) Game->ColonyState->ApplyColonyMoraleEvent(Row.RewardColonyMorale);
		if (Row.RewardFocus==TEXT("TimberPriority"))
			Game->WorkOrders.TimberFocusHours=FMath::Clamp(Row.RewardFocusHours,0.f,24.f);
		// The reviews of the sheet's last tier retire one of the leader's conditions.
		if (Row.RewardFocus==TEXT("RetireCondition") && Boss && !Boss->ActiveConditions.IsEmpty())
		{
			const FName Oldest=Boss->ActiveConditions[0].ConditionId;
			Boss->HealCondition(Oldest);
		}
		if (Boss) Boss->ResolveDirective(Id);
		Tell(FText::Format(NSLOCTEXT("QR","DirDone","{0}: answered. The {1} crew noticed."),
			Row.Title,FText::FromString(AQRNPCColonist::RoleName(Desk))));
		Drop(true,Row.RepeatHours);
		return;
	}
	if (QRDirective::Withdrawn(Live.Escalations))
	{
		if (Boss)
		{
			FQRLeaderCondition Lost;
			Lost.ConditionId=FName(*(FString(TEXT("COND_"))+Id.ToString()));
			Lost.DisplayName=FText::Format(NSLOCTEXT("QR","DirLostName","Unanswered: {0}"),Row.Title);
			Lost.AffectedStat=FName(*AQRNPCColonist::RoleName(Desk));
			Lost.DebuffAmount=.05f;
			Lost.RemainingHours=QRDirective::QuietHours;
			Boss->AddCondition(Lost);
		}
		Tell(FText::Format(NSLOCTEXT("QR","DirLost","{0}: the {1} lead has stopped asking."),
			Row.Title,FText::FromString(AQRNPCColonist::RoleName(Desk))));
		Drop(false,FMath::Max(QRDirective::QuietHours,Row.RepeatHours));
		return;
	}
	QRDirectiveBoard::MirrorLegacy(Live,Game->WorkOrders);
}

void UQRMissionDirector::ReleaseHeadlessDesks(const TArray<EQRNPCRole>& Staffed,float Hours)
{
	UWorld* World=GetWorld();
	AQRGameMode* Game=World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Game || Game->bCreativeMode || Hours<=0.f) return;
	TArray<QRDirectiveBoard::FEntry> All;
	for (FQRDirectiveSaveData& State : DirectiveStates)
	{
		if (!State.bActive) { HeadlessHours.Remove(State.Id); continue; }
		if (All.IsEmpty()) QRDirectiveBoard::Rows(LeaderDirectiveTable,All);
		const FName Id=State.Id;
		const QRDirectiveBoard::FEntry* Entry=All.FindByPredicate(
			[&](const QRDirectiveBoard::FEntry& Each) { return Each.Id==Id; });
		// A row the table no longer has is headless too.
		if (Entry && Staffed.Contains(Entry->Row.LeaderRole)) { HeadlessHours.Remove(Id); continue; }
		float& Waited=HeadlessHours.FindOrAdd(Id);
		Waited+=Hours;
		if (Waited<6.f) continue;
		HeadlessHours.Remove(Id);
		if (Game->ColonyLeader) Game->ColonyLeader->RemoveDirective(Id);
		EndDirective(Id,false);
		Game->ActiveMissionIds.Remove(Id);
		QRDirectiveBoard::Close(State,0.f);
		QRDirectiveBoard::MirrorLegacy(State,Game->WorkOrders);
		TellAll(FText::Format(NSLOCTEXT("QR","DirHeadless","{0}: withdrawn. That desk has no lead."),
			Entry ? Entry->Row.Title : NSLOCTEXT("QR","DirUnnamed","A leader's request")));
	}
}

void UQRMissionDirector::NoteWallDone(const FGuid& WallId) { NoteEvent("WallsDone",WallId); }

void UQRMissionDirector::NoteTalk(const FString& Name)
{
	if (!Name.IsEmpty()) NoteEvent("Talked",FGuid(GetTypeHash(Name),0,0,1));
}

void UQRMissionDirector::NoteEvent(const ANSICHAR* Measure,const FGuid& What)
{
	if (!What.IsValid()) return;
	TArray<QRDirectiveBoard::FEntry> All;
	QRDirectiveBoard::Rows(LeaderDirectiveTable,All);
	for (FQRDirectiveSaveData& State : DirectiveStates)
	{
		if (!State.bActive || State.Counted.Num()>=16) continue;
		const QRDirectiveBoard::FEntry* Entry=All.FindByPredicate(
			[&](const QRDirectiveBoard::FEntry& Each) { return Each.Id==State.Id; });
		if (!Entry) continue;
		const QRDirective::List Goal=QRDirectiveBoard::Parsed(Entry->Row.Objective," and ",true);
		for (int32 I=0; I<Goal.Num; ++I)
		{
			if (Goal.Items[I].How==QRDirective::Mode::Count && std::string_view(Goal.Items[I].Measure)==Measure)
			{
				State.Counted.AddUnique(What);
				break;
			}
		}
	}
}

bool UQRMissionDirector::HasRequestOut(EQRNPCRole Desk) const
{
	TArray<QRDirectiveBoard::FEntry> All;
	for (const FQRDirectiveSaveData& State : DirectiveStates)
	{
		if (!State.bActive) continue;
		if (All.IsEmpty()) QRDirectiveBoard::Rows(LeaderDirectiveTable,All);
		const FName Id=State.Id;
		const QRDirectiveBoard::FEntry* Entry=All.FindByPredicate(
			[Id](const QRDirectiveBoard::FEntry& Each) { return Each.Id==Id; });
		if (Entry && Entry->Row.LeaderRole==Desk) return true;
	}
	return false;
}

FString UQRMissionDirector::DeskSummary(EQRNPCRole Desk,bool bActiveToo) const
{
	TArray<QRDirectiveBoard::FEntry> All;
	QRDirectiveBoard::Rows(LeaderDirectiveTable,All);
	FString Waiting;
	float Longest=0.f;
	for (const QRDirectiveBoard::FEntry& Entry : All)
	{
		if (Entry.Row.LeaderRole!=Desk) continue;
		const FQRDirectiveSaveData* State=DirectiveStates.FindByPredicate(
			[&](const FQRDirectiveSaveData& Kept) { return Kept.Id==Entry.Id; });
		if (!State) continue;
		if (State->bActive)
		{
			if (!bActiveToo) return FString();
			for (const FQRActiveMission& M : ActiveMissions)
				if (M.bDirective && M.MissionId==Entry.Id) return M.Title.ToString()+TEXT("\n")+M.Detail.ToString();
			return Entry.Row.Title.ToString();
		}
		if (State->WaitHours>Longest)
		{
			Longest=State->WaitHours;
			Waiting=Entry.Row.Concern.ToString();
		}
	}
	return Waiting;
}
