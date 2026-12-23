// Readings the leaders' requests take of the camp and of what lies around it
// (QRDirective::Measures), and the acts that are written down for them.
#include "QRMissionMeasure.h"
#include "QRMissionErrand.h"
#include "QRMissionDirector.h"
#include "QRMissionQuests.h"
#include "QRGameMode.h"
#include "QRCampCount.h"
#include "QRStockRules.h"
#include "QRCapitalOutpost.h"
#include "QRCaptiveDirector.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRColonyActorIndex.h"
#include "QRDefencePiece.h"
#include "QRDepotActor.h"
#include "QRFactionCamp.h"
#include "QRFaunaStreamer.h"
#include "QRFramePiece.h"
#include "QRHarvestableBase.h"
#include "QRInventoryComponent.h"
#include "QRMapDirector.h"
#include "QRMapRules.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRObscuraRules.h"
#include "QRPenDirector.h"
#include "QRCampLife.h"
#include "QRPenPiece.h"
#include "QRPowerPiece.h"
#include "QRPredatorDirector.h"
#include "QRRemnantSite.h"
#include "QRRouteDirector.h"
#include "QRRouteRules.h"
#include "QRStoryDirector.h"
#include "QRWeatherComponent.h"
#include "QRWildlifeBase.h"
#include "QRWreckHatch.h"
#include "QRCave.h"
#include "QRWreckRules.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace QRMissionCamp
{
	// All of these are ours.
	constexpr double SightCm = 2000.0;      // trees this close to a watch post are in its way
	constexpr double GroveCm = 12000.0;     // the wood of the camp
	constexpr double CaveReachCm = 300000.0; // a cave this near is ours to work and to shore
	constexpr double HomeCm = 8000.0;       // a player this near is in the camp
	constexpr double ClaimCm = 6000.0;      // what belongs to a site we hold
	constexpr double PenLightCm = 1500.0;
	constexpr double FarWorkCm = 6000.0, EscortCm = 4000.0;
	constexpr double HerdCm = 6000.0;
	constexpr float  HerdSeconds = 20.0f;   // so long beside a herd that keeps calm
	constexpr int32  StormDays = 5;         // "lately"

	static bool GivesLogs(const AQRHarvestableBase& Plant)
	{
		for (const FQRHarvestYield& Each : Plant.HarvestYields)
			if (Each.ItemId.ToString().EndsWith(TEXT("_LOG"))) return true;
		return false;
	}

	// Only the plants near a player are actors, so the woods are counted while
	// somebody is in the camp, at most every five seconds, and the count is
	// kept while everybody is away. Before the first count there are neither
	// so few trees that the view is clear nor so many that anybody asks.
	struct FWoods { TWeakObjectPtr<const UWorld> World; double At = -1000.0; int32 Cover = 2, Stumps = 0; };
	static const FWoods& Woods(const QRMissionMeasure::FColony& Colony)
	{
		static FWoods Seen;
		const double Now = Colony.World->GetTimeSeconds();
		if (Seen.World.Get() == Colony.World && Now >= Seen.At && Now - Seen.At < 5.0) return Seen;
		FVector Middle = Colony.Office;
		Colony.Game->GetColonyAnchor(Middle);
		if (Seen.World.Get() != Colony.World || Now < Seen.At) Seen = FWoods();
		Seen.World = Colony.World;
		Seen.At = Now;
		double Away = 0.0;
		if (!QRMissionErrand::NearestPlayer(Colony.World, Middle, Away) || Away > HomeCm) return Seen;
		Seen.Cover = Seen.Stumps = 0;
		TArray<FVector> Posts;
		for (TActorIterator<AQRDefencePiece> It(Colony.World); It; ++It)
			if (It->GetPlace() == QRDefence::Place::WatchPost) Posts.Add(It->GetActorLocation());
		for (TActorIterator<AQRHarvestableBase> It(Colony.World); It; ++It)
		{
			const FVector At = It->GetActorLocation();
			if (FVector::DistSquared2D(At, Middle) > FMath::Square(GroveCm + SightCm) || !GivesLogs(**It)) continue;
			if (!It->CanBeHarvested()) { Seen.Stumps += FVector::DistSquared2D(At, Middle) <= FMath::Square(GroveCm); continue; }
			for (const FVector& Post : Posts)
				if (FVector::DistSquared2D(At, Post) <= SightCm * SightCm) { ++Seen.Cover; break; }
		}
		return Seen;
	}

	// Different animals or plants somebody of the camp has studied. The host's
	// journal, and what the guests studied (UQRMissionQuests::NoteStudy).
	static int32 Archive(const QRMissionMeasure::FColony& Colony, std::string_view What)
	{
		const bool bHunters = What == "Hunters", bFlora = What == "Flora";
		if (!bHunters && !bFlora && What != "Fauna") return -1;
		TSet<FName> Known;
		for (const FName& Each : Colony.Game->WorkOrders.Studied)
		{
			FString Sort, Kind;
			if (!Each.ToString().Split(TEXT("."), &Sort, &Kind)) continue;
			const bool bHunter = Sort == TEXT("Hunter");
			if (bHunters ? bHunter : bFlora ? Sort == TEXT("Flora") : bHunter || Sort == TEXT("Fauna")) Known.Add(FName(*Kind));
		}
		const UQRCodexSubsystem* Journal = Colony.World->GetSubsystem<UQRCodexSubsystem>();
		if (Journal && !bHunters)
			for (const FQRCodexEntry& Page : Journal->GetEntriesByCategory(bFlora ? TEXT("Flora") : TEXT("Fauna")))
				if (Page.State >= EQRCodexDiscoveryState::Known) Known.Add(Page.Id);
		return Known.Num();
	}

	static int32 Sites(const QRMissionMeasure::FColony& Colony, std::string_view What)
	{
		using namespace QRRemnant;
		if (What == "Understood") return AQRRemnantSite::TallyOf(Colony.World, ETally::Understood);
		const bool bAwake = What == "Awake", bWild = What == "Runaway";
		if (!bAwake && !bWild) return -1;
		const UQRCodexSubsystem* Journal = Colony.World->GetSubsystem<UQRCodexSubsystem>();
		int32 Found = 0;
		for (TActorIterator<AQRRemnantSite> It(Colony.World); It; ++It)
		{
			const EWake Wake = It->GetWake();
			if (bWild ? Wake != EWake::Overclock : Wake != EWake::Warm && Wake != EWake::Active) continue;
			Found += Journal && Journal->HasEntry(It->GetCodexId());   // somebody has been there
		}
		return Found;
	}

	static int32 Claims(const QRMissionMeasure::FColony& Colony, std::string_view What)
	{
		const bool bStore = What == "Depot", bPower = What == "Power";
		if (!bStore && !bPower && What != "Any") return -1;
		int32 Found = 0;
		for (TActorIterator<AQRRemnantSite> It(Colony.World); It; ++It)
		{
			if (It->GetHold() != QRRemnant::EHold::Claimed) continue;
			const FVector At = It->GetActorLocation();
			bool bThere = !bStore && !bPower;
			if (bStore)
			{
				for (const AQRDepotActor* Store : UQRColonyActorIndex::Depots(Colony.World))
					bThere |= Store && Store->Storage && !Store->Storage->Items.IsEmpty() && FVector::Dist2D(Store->GetActorLocation(), At) <= ClaimCm;
			}
			else if (bPower)
				for (TActorIterator<AQRPowerPiece> Piece(Colony.World); Piece && !bThere; ++Piece)
					bThere = FVector::Dist2D(Piece->GetActorLocation(), At) <= ClaimCm;
			Found += bThere;
		}
		return Found;
	}

	static int32 Camps(const QRMissionMeasure::FColony& Colony, std::string_view What)
	{
		const bool bFriends = What == "Friends", bRaiders = What == "Raiders", bLost = What == "Leaderless", bDeals = What == "Deals";
		if (!bFriends && !bRaiders && !bLost && !bDeals) return -1;
		int32 Found = 0;
		for (TActorIterator<AQRFactionCamp> It(Colony.World); It; ++It)
		{
			const bool bLed = !It->HasFallen() && It->IsLeaderAlive();
			Found += bDeals ? It->DealingsSoFar() : bFriends ? It->HasMet() && !It->HasFallen() && It->OnGoodTerms() :
				bRaiders ? bLed && It->MayRaidColony() : !bLed;
		}
		return Found;
	}

	static int32 Pens(const QRMissionMeasure::FColony& Colony, std::string_view What)
	{
		const UQRPenDirector* Yard = UQRPenDirector::Get(Colony.World);
		if (!Yard) return -1;
		if (What == "Any") return Yard->Pens().Num();
		const bool bPit = What == "Pit", bSickbay = What == "Quarantine", bLit = What == "Lit";
		if (!bPit && !bSickbay && !bLit) return -1;
		int32 Found = 0;
		for (const AQRPenPiece* Piece : Yard->Pieces())
		{
			if (!Piece) continue;
			if (!bLit) { Found += Piece->GetKind() == (bPit ? QRPen::EPiece::Pit : QRPen::EPiece::Quarantine); continue; }
			if (!QRPen::IsPen(Piece->GetKind())) continue;
			for (TActorIterator<AQRFramePiece> It(Colony.World); It; ++It)
				if (It->PlanId() == AQRFramePiece::LampId() && !It->LampOff() && FVector::Dist2D(It->GetActorLocation(), Piece->GetActorLocation()) <= PenLightCm)
				{
					++Found;
					break;
				}
		}
		return Found;
	}

	static bool IsStorm(const AQRGameMode& Game)
	{
		if (!Game.Weather) return false;
		const EQRWeatherEvent Now = Game.Weather->ActiveWeatherEvent;
		return Now == EQRWeatherEvent::AcidRain || Now == EQRWeatherEvent::DustStorm || Now == EQRWeatherEvent::VentEruption;
	}
}

int32 QRMissionMeasure::ReadCamp(const FColony& Colony, const QRDirective::Clause& Clause)
{
	using namespace QRMissionCamp;
	const std::string_view What(Clause.Measure), Arg(Clause.Param);
	UWorld* World = Colony.World;
	if (What == "Pressure" || What == "Visits")
	{
		const UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(World);
		return !Hunters ? 0 : What == "Visits" ? int32(Hunters->IsVisitOn()) : FMath::RoundToInt(Hunters->GetPressure());
	}
	if (What == "Readiness") return QRMissionErrand::Readiness(World);
	if (What == "Storms")
	{
		int32 Lately = 0;
		for (const int32 Day : Colony.Game->WorkOrders.Storms) Lately += Colony.Game->DayNumber - Day < StormDays;
		return Lately;
	}
	if (What == "Herds")
	{
		int32 Known = 0;
		for (TActorIterator<AQRFaunaStreamer> It(World); It; ++It) Known = FMath::Max(Known, It->GetHerdsTracked());
		return Known;
	}
	if (What == "Pins")
	{
		const UQRMapDirector* Map = UQRMapDirector::Get(World);
		using QRMap::EMark;
		const EMark Kind = Arg == "Shelter" ? EMark::PinShelter : Arg == "Water" ? EMark::PinWater : Arg == "Danger" ? EMark::PinDanger : EMark::Count;
		return Map && (Arg.empty() || Kind != EMark::Count) ? Map->CountPins(int32(Kind)) : -1;
	}
	if (What == "Pens") return Pens(Colony, Arg);
	if (What == "Living")
	{
		const UQRCampLife* Life = UQRCampLife::Get(World);
		if (!Life) return -1;
		if (Arg == "Unmourned") return Life->Unmourned();
		return Arg == "Cask" ? Life->Things(EQRCampThing::Cask).Num() + Life->Things(EQRCampThing::Catcher).Num() :
			Arg == "Latrine" ? Life->Things(EQRCampThing::Latrine).Num() : Arg == "Sickbed" ? Life->Things(EQRCampThing::Sickbed).Num() :
			Arg == "Table" ? Life->Things(EQRCampThing::Table).Num() : Arg == "Memorial" ? Life->Things(EQRCampThing::Memorial).Num() : -1;
	}
	if (What == "SickAnimals")
	{
		int32 Ill = 0;
		for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
			if (const UQRMountHusbandryComponent* Care = It->IsDead() ? nullptr : It->FindComponentByClass<UQRMountHusbandryComponent>())
				Ill += Care->bSick && Care->bIsTamed;
		return Ill;
	}
	if (What == "Remnants") return Sites(Colony, Arg);
	if (What == "Claims") return Claims(Colony, Arg);
	if (What == "Camps") return Camps(Colony, Arg);
	if (What == "Archive") return Archive(Colony, Arg);
	if (What == "Outposts")
	{
		if (Arg != "Down" && Arg != "Standing") return -1;
		int32 Found = 0;
		for (TActorIterator<AQRCapitalOutpost> It(World); It; ++It) Found += Arg == "Down" ? It->bIsDestroyed : !It->bIsDestroyed && !It->bEmpty;
		return Found;
	}
	if (What == "Rooms")
	{
		if (Arg != "Airless" && Arg != "Aired") return -1;
		int32 Found = 0;
		for (TActorIterator<AQRWreckHatch> It(World); It; ++It)
		{
			const int32 Room = It->GetRoom();
			if (Room < 0 || Room >= QRWreck::RoomCount || !(QRWreck::Rooms[Room].Tags & QRWreck::TagAir)) continue;
			Found += It->IsCleared() == (Arg == "Aired");
		}
		return Found;
	}
	if (What == "Caves")
	{
		FVector Middle = Colony.Office;
		Colony.Game->GetColonyAnchor(Middle);
		TArray<AQRCave*> Caves;
		AQRCave::All(World, Caves);
		int32 Near = 0, Shut = 0;
		double Loosest = 0.0;
		for (const AQRCave* Cave : Caves)
		{
			if (FVector::Dist2D(Cave->GetActorLocation(), Middle) > CaveReachCm) continue;
			++Near;
			for (int32 Room = 0; Room < Cave->RoomCount(); ++Room)
			{
				Shut += Cave->IsBlocked(Room);
				Loosest = FMath::Max(Loosest, Cave->StrainOf(Room));
			}
		}
		return Arg == "Near" ? Near : Arg == "Shut" ? Shut : Arg == "Loose" ? FMath::RoundToInt32(Loosest) : -1;
	}
	if (What == "Leads")
	{
		const UQRStoryDirector* Main = Colony.Game->MissionDirector ? Colony.Game->MissionDirector->GetStory() : nullptr;
		return !Main ? -1 : Main->Record.Trail.Num() == QRObscura::Kinds ? QRObscura::Leads(Main->Record.Trail) : 0;
	}
	if (What == "Prisoners") return UQRCaptiveDirector::HeldBy(World);
	if (What == "Runs")
	{
		const UQRRouteDirector* Roads = UQRRouteDirector::Get(World);
		if (!Arg.empty() && Arg != "Long") return -1;
		return Roads ? Roads->Standing(Arg == "Long" ? QRRoute::EscortM : 0.0) : 0;
	}
	if (What == "Cover") return Woods(Colony).Cover;
	if (What == "Stumps") return Woods(Colony).Stumps;
	if (What == "Wish")
	{
		for (int32 I = 0; I < QRStock::GoodCount; ++I)
			if (QRStock::Goods[I].Id == Arg)
			{
				const int32 Wished = QRCampCount::Wish(World, QRStock::Good(I));
				return Wished < 0 ? 1000 : Wished;   // nothing asked for: they fetch as they see fit
			}
	}
	return -1;
}

// ── Acts that are written down ─────────────────────────────────

void UQRMissionDirector::Note(const UObject* WorldContext, const ANSICHAR* Measure)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AQRGameMode* Game = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (Game && Game->MissionDirector) Game->MissionDirector->NoteEvent(Measure, FGuid::NewGuid());
}

void UQRMissionDirector::NoteHurt(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Game = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (Game && QRMissionCamp::IsStorm(*Game)) Game->WorkOrders.StormHurt = true;
}

void UQRMissionDirector::NoteFarWork(const AActor& Worker)
{
	using namespace QRMissionCamp;
	const UWorld* World = Worker.GetWorld();
	const AQRGameMode* Game = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	FVector Middle;
	double Away = 0.0;
	if (Game && Game->GetColonyAnchor(Middle) && FVector::Dist2D(Middle, Worker.GetActorLocation()) >= FarWorkCm
		&& QRMissionErrand::NearestPlayer(World, Worker.GetActorLocation(), Away) && Away <= EscortCm) Note(&Worker, "Escorted");
}

// Once a second: a storm that begins or ends, and a herd somebody watches.
void UQRMissionDirector::LookAtCamp(float Seconds)
{
	using namespace QRMissionCamp;
	UWorld* World = GetWorld();
	AQRGameMode* Game = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Game) return;
	FQRWorkOrders& Book = Game->WorkOrders;
	const bool bStorm = IsStorm(*Game);
	if (bStorm != bStormOn)
	{
		bStormOn = bStorm;
		if (bStorm)
		{
			// The same storm after a load is no second one.
			if (!Book.Storms.Contains(Game->DayNumber)) { Book.Storms.Add(Game->DayNumber); Book.StormHurt = false; }
			if (Book.Storms.Num() > StormDays) Book.Storms.RemoveAt(0);
		}
		else if (!Book.StormHurt) Note(this, "SafeStorms");
	}

	if (!LeaderAsksFor("HerdsWatched")) { WatchedFor = 0.0f; return; }
	bool bCalm = false, bRuns = false;
	for (FConstPlayerControllerIterator Hand = World->GetPlayerControllerIterator(); Hand; ++Hand)
	{
		const APawn* Person = Hand->IsValid() ? (*Hand)->GetPawn() : nullptr;
		if (!Person) continue;
		TMap<FName, int32> Heads;
		for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
		{
			if (It->IsDead() || It->BehaviorRole == EQRWildlifeBehaviorRole::Predator || FVector::DistSquared2D(It->GetActorLocation(), Person->GetActorLocation()) > HerdCm * HerdCm) continue;
			const UQRMountHusbandryComponent* Care = It->FindComponentByClass<UQRMountHusbandryComponent>();
			if (Care && Care->IsKept()) continue;
			bRuns |= It->AIState == EQRWildlifeAIState::Fleeing;
			bCalm |= ++Heads.FindOrAdd(It->SpeciesId) >= 3;
		}
	}
	WatchedFor = bRuns ? 0.0f : bCalm ? WatchedFor + Seconds : WatchedFor;
	if (WatchedFor < HerdSeconds) return;
	WatchedFor = 0.0f;
	Note(this, "HerdsWatched");
}
