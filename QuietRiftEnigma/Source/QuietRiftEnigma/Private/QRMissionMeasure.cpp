// What the colony measures for its leaders, its side quests and its board.
// The clause grammar is in QRDirectiveRules.h.
#include "QRMissionMeasure.h"
#include "QRCampCount.h"
#include "QRColonyActorIndex.h"
#include "QRCropRules.h"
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
#include "QRUpkeep.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMapDirector.h"
#include "QRMending.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRPowerPiece.h"
#include "QRResearchComponent.h"
#include "QRWildlifeBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include <string_view>

namespace QRMissionMeasure
{
	// "" = every kind, an unknown word = false.
	static bool StoreKind(std::string_view Word,int32& Out)
	{
		Out=Word.empty() ? INDEX_NONE : QRDepot::Find(Word);
		return Word.empty() || Out>0;
	}

	int32 Read(const FColony& Colony,const QRDirective::Clause& Clause)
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
		if (What=="Filled") return QRCampCount::Filled(World,QRCampCount::Goods(World),AQRNPCColonist::CampHeads(World));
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
		if (What=="Crops")
		{
			TMap<FName,int32> Seen;
			if (Arg=="Sown")
			{
				for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
					if (!It->PlantedSeedId.IsNone()) Seen.Add(It->PlantedSeedId,1);
				return Seen.Num();
			}
			if (Arg=="Known")
			{
				for (const QRCrop::FCrop& Crop : QRCrop::Crops) Total+=!AQRFarmPlotActor::IsUnproven(World,FName(UTF8_TO_TCHAR(Crop.Id.data())));
				return Total;
			}
			if (Arg!="Vaulted" && Arg!="VaultedEarth") return -1;
			for (TActorIterator<AQRFoodStore> It(World); It; ++It) It->CountSeed(Seen);
			for (const TPair<FName,int32>& Crop : Seen)
				Total+=Crop.Value>=QRStore::VaultStart && (Arg=="Vaulted" || Crop.Key==AQRFarmPlotActor::PotatoId());
			return Total;
		}
		if (What=="Machines")
		{
			const bool bBench=Arg=="WornBench", bWorn=bBench || Arg=="Worn", bBroken=Arg=="Broken";
			if (!bWorn && !bBroken && Arg!="Any") return -1;
			const auto Count=[&](AActor* Machine)
			{
				const FQRUpkeep* State=QRMending::StateOf(Machine);
				Total+=State && (bWorn ? State->WantsService() : !bBroken || State->bBroken);
			};
			for (TActorIterator<AQRCraftingBench> It(World); It; ++It) Count(*It);
			if (!bBench) for (TActorIterator<AQRPowerPiece> It(World); It; ++It) Count(*It);
			return Total;
		}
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
		return ReadCamp(Colony,Clause);
	}

	bool FromCamp(const UObject* WorldContext,FColony& Out)
	{
		Out=FColony();
		Out.World=WorldContext ? WorldContext->GetWorld() : nullptr;
		Out.Game=Out.World ? Out.World->GetAuthGameMode<AQRGameMode>() : nullptr;
		return Out.Game && Out.Game->ColonyState && Out.Game->GetColonyAnchor(Out.Office);
	}

	QRDirective::List Parsed(const FString& Text,std::string_view Joiner,bool bWithMode)
	{
		const FTCHARToUTF8 Narrow(*Text);
		return QRDirective::ParseList(std::string_view(Narrow.Get(),Narrow.Length()),Joiner,bWithMode);
	}

	bool Holds(const FColony& Colony,const char* Clauses,bool bAny)
	{
		const QRDirective::List All=QRDirective::ParseList(Clauses,bAny ? " or " : " and ",false);
		if (!All.bValid) return false;
		if (All.Num==0) return true;
		bool bAll=true, bOne=false;
		for (int32 I=0; I<All.Num; ++I)
		{
			const int32 Now=Read(Colony,All.Items[I]);
			if (Now<0) return false;
			const bool bNow=QRDirective::Holds(All.Items[I].Compare,Now,All.Items[I].Value);
			bAll&=bNow;
			bOne|=bNow;
		}
		return bAny ? bOne : bAll;
	}
}
