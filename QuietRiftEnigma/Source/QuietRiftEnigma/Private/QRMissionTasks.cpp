#include "QRMissionQuests.h"
#include "QRBuildModeComponent.h"
#include "QRCampCount.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRCodexSubsystem.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRCraftingBench.h"
#include "QRCraftingComponent.h"
#include "QRCrashSiteActor.h"
#include "QRDepotActor.h"
#include "QRDepotRules.h"
#include "QRFactionCamp.h"
#include "QRFieldStudy.h"
#include "QRFoodRules.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRHarvestableBase.h"
#include "QRInventoryComponent.h"
#include "QRItemCatalog.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLeaderComponent.h"
#include "QRMapDirector.h"
#include "QRMapRules.h"
#include "QRMicroResearchRules.h"
#include "QRMissionDirector.h"
#include "QRMissionErrand.h"
#include "QRMissionMeasure.h"
#include "QRMissionPlaces.h"
#include "QRMissionTaskRules.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCColonist.h"
#include "QRRemnantRules.h"
#include "QRRemnantSite.h"
#include "QRResearchComponent.h"
#include "QRSky.h"
#include "QRTechNode.h"
#include "QRWaterSource.h"
#include "QRWeatherComponent.h"
#include "QRWildlifeBase.h"
#include "QRWorldItem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include <string_view>

// The repeatable missions (QRMissionTaskRules.h): what the camp lacks right
// now, and with which names. Everything a task speaks of is there: the bench
// that stands still, the wreck with the part in it, the animal that was seen,
// the people on the march. From there on it runs like a side quest
// (QRMissionQuests.cpp).
namespace QRTaskLacks
{
	using namespace QRMissionPlaces;

	static FString ItemName(FName Id) { return FQRItemCatalog::DisplayNameOf(Id).ToString(); }

	// "a Forge Die Set", for a sentence.
	static FString One(const FString& Name)
	{
		const bool bVowel = !Name.IsEmpty() && FString(TEXT("aeiou")).Contains(Name.Left(1));   // case does not matter to Contains
		return (bVowel ? TEXT("an ") : TEXT("a ")) + Name;
	}

	static EQRNPCRole RoleOf(const char* Name)
	{
		const int64 Value = StaticEnum<EQRNPCRole>()->GetValueByNameString(FString(ANSI_TO_TCHAR(Name)));
		return Value == INDEX_NONE ? EQRNPCRole::Unassigned : static_cast<EQRNPCRole>(Value);
	}

	// One reading of the camp, "Raids:Any". 0 where there is none.
	static int32 Count(const QRMissionMeasure::FColony& Colony, const FString& Reading)
	{
		const QRDirective::List List = QRMissionMeasure::Parsed(Reading + TEXT(" >= 0"), " and ", false);
		return List.Usable() ? FMath::Max(0, QRMissionMeasure::Read(Colony, List.Items[0])) : 0;
	}

	// May the camp build this yet? Asking for what nobody has learned helps nobody.
	static bool MayBuild(const AQRGameMode& Mode, const TCHAR* Piece)
	{
		const AQRCharacter* Host = Mode.GetHostCharacter();
		FText Why;
		return !Host || !Host->Build || Host->Build->IsPieceUnlocked(FName(Piece), Why);
	}

	static double FromWay(const FVector& Point, const FVector& A, const FVector& B)
	{
		return FMath::PointDistToSegment(FVector(Point.X, Point.Y, 0.0), FVector(A.X, A.Y, 0.0), FVector(B.X, B.Y, 0.0));
	}

	static bool IsKept(const AQRWildlifeBase& Beast)
	{
		const UQRMountHusbandryComponent* Care = Beast.FindComponentByClass<UQRMountHusbandryComponent>();
		return Care && Care->IsKept();
	}

	// Places people have on their maps, nearest first, and none twice.
	static TArray<FPlace> Charted(const UWorld* World, const FVector& From, double MinM, double MaxM)
	{
		TArray<FPlace> Out;
		UQRMapDirector* Maps = UQRMapDirector::Get(World);
		if (!Maps) return Out;
		for (const AQRCharacter* Person : QRMissionErrand::Players(World))
			for (const FQRMapMark& Mark : Maps->SheetOf(Person).Marks)
			{
				const QRMap::EMark Kind = static_cast<QRMap::EMark>(Mark.Kind);
				if ((Mark.Flags & QRMap::Rumour) || (Kind != QRMap::EMark::Wreck && Kind != QRMap::EMark::Cave && Kind != QRMap::EMark::Landmark && Kind != QRMap::EMark::Camp)) continue;
				const FVector At(Mark.X * 100.0, Mark.Y * 100.0, From.Z);
				const double Cm = FVector::Dist2D(At, From);
				if (Cm < MinM * 100.0 || Cm > MaxM * 100.0) continue;
				if (Out.ContainsByPredicate([&At](const FPlace& Each) { return FVector::DistSquared2D(Each.At, At) < FMath::Square(3000.0); })) continue;
				FPlace& New = Out.AddDefaulted_GetRef();
				New.At = At;
				New.Name = UQRMapDirector::TitleOf(Mark);
				New.Kind = Kind;
				New.Cm = Cm;
			}
		Out.Sort([](const FPlace& A, const FPlace& B) { return A.Cm < B.Cm; });
		return Out;
	}

	// Loot that still lies behind a locked door of this wreck.
	static FQRCrashLootEntry* Locked(AQRCrashSiteActor& Wreck, FName Item)
	{
		return !Wreck.bHasPendingLoot ? nullptr
			: Wreck.PendingLootTemplate.Entries.FindByPredicate([Item](const FQRCrashLootEntry& Each) { return Each.ItemId == Item; });
	}

	// Where the nearest one lies. By = the wreck it came down with, if one is near.
	static bool Lies(const UWorld* World, FName Item, const FVector& Home, double MaxM, FPlace& Out)
	{
		double Nearest = MaxM * 100.0;
		const AQRWorldItem* Found = nullptr;
		AQRCrashSiteActor* Behind = nullptr;
		for (TActorIterator<AQRWorldItem> It(World); It; ++It)
		{
			const double Cm = It->ItemId == Item ? FVector::Dist2D(It->GetActorLocation(), Home) : Nearest;
			if (Cm < Nearest) { Nearest = Cm; Found = *It; }
		}
		for (TActorIterator<AQRCrashSiteActor> It(World); It; ++It)
		{
			const FQRCrashLootEntry* Entry = Locked(**It, Item);
			const double Cm = Entry ? FVector::Dist2D(It->GetActorLocation(), Home) : Nearest;
			if (Cm < Nearest) { Nearest = Cm; Behind = *It; }
		}
		if (!Found && !Behind) return false;
		const TArray<FPlace> Round = Behind ? TArray<FPlace>() : Places(World, Found->GetActorLocation(), 0.0, 150.0, Wrecks | Caves | Vents | Landmarks | Posts);
		if (!Behind && Round.IsEmpty()) return false;
		if (!Behind) { Out = Round[0]; return true; }
		Out.Actor = Behind;
		Out.At = Behind->GetActorLocation();
		Out.Name = Behind->GetSiteName().ToString();
		Out.Kind = QRMap::EMark::Wreck;
		return true;
	}

	static bool InHand(const UWorld* World, const QRMissionMeasure::FColony& Colony, FName Item)
	{
		for (const AQRCharacter* Person : QRMissionErrand::Players(World))
			if (Person->Inventory && Person->Inventory->CountItem(Item) > 0) return true;
		return Count(Colony, TEXT("Stock:") + Item.ToString()) > 0;
	}

	// Does anything near a player give it, or does one lie about?
	static bool Around(const UWorld* World, FName Item, const FVector& Home)
	{
		for (TActorIterator<AQRHarvestableBase> It(World); It; ++It)
			if (!It->bIsDepleted && It->HarvestYields.ContainsByPredicate([Item](const FQRHarvestYield& Each) { return Each.ItemId == Item; })) return true;
		FPlace Any;
		return Lies(World, Item, Home, 6000.0, Any);
	}

	// Camps one can talk to that are neither at war with us nor sworn friends.
	static AQRFactionCamp* Neighbour(const UWorld* World, const FVector& Home, double MaxM, TFunctionRef<bool(AQRFactionCamp&)> Fits)
	{
		AQRFactionCamp* Best = nullptr;
		double Nearest = MaxM * 100.0;
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		{
			const double Cm = FVector::Dist2D(It->GetActorLocation(), Home);
			if (Cm > Nearest || !It->Sim || It->HasFallen() || !It->HasMet() || !QRCamp::Talks(It->Kind()) || It->MayRaidColony()
				|| It->Stance() == EQRFactionStance::Allied || It->Sim->GetMarchingRaidCount() > 0 || !Fits(**It)) continue;
			Nearest = Cm;
			Best = *It;
		}
		return Best;
	}
}

// ── Pace ─────────────────────────────────────────────────

bool UQRMissionQuests::Concerns(FName CampId) const
{
	const auto Is = [CampId](const TWeakObjectPtr<AQRFactionCamp>& Camp) { return Camp.IsValid() && Camp->Sim && Camp->Sim->CampId == CampId; };
	return Open.ContainsByPredicate([&](const TSharedPtr<FQRErrand>& Each)
	{
		return Each && !Each->bOver && (Each->Saved.CampId == CampId || Each->Saved.FoeId == CampId || Is(Each->Camp) || Is(Each->Foe));
	});
}


int32 UQRMissionQuests::CountOpen(bool bTasks) const
{
	int32 Num = 0;
	// The contracts of the other camps are counted by themselves.
	for (const TSharedPtr<FQRErrand>& Each : Open)
		if (Each && !Each->bOver && QRContract::Find(TCHAR_TO_UTF8(*Each->Saved.Id.ToString())) < 0)
			Num += (QRTask::KindOf(TCHAR_TO_UTF8(*Each->Saved.Id.ToString())) >= 0) == bTasks;
	return Num;
}

FName UQRMissionQuests::AboutOf(const FQRErrandSaveData& S)
{
	// Raids and storms come as they come, and who is found out there is
	// remembered with the wreck (PlacesUsed).
	const std::string_view Kind = QRTask::Kinds[FMath::Max(0, QRTask::KindOf(TCHAR_TO_UTF8(*S.Id.ToString())))];
	if (Kind == "PT_DEFEND" || Kind == "PT_RESCUE") return FName();
	const FString What = !S.Item.IsNone() ? S.Item.ToString() : !S.CampId.IsNone() ? S.CampId.ToString() : !S.Subject.IsEmpty() ? S.Subject
		: S.Place.IsZero() ? FString() : FString::FromInt(PlaceKey(S.Id, S.Place));
	return What.IsEmpty() ? FName() : FName(*(S.Id.ToString() + TEXT(":") + What));
}

int32 UQRMissionQuests::ScoreOf(const QRTask::Case& Case, FQRErrand& E, float& OutNeed) const
{
	const FQRErrandPastSaveData* Was = PastOf(FName(ANSI_TO_TCHAR(Case.Rule.Id)));
	OutNeed = Lacks(Case, E);
	// What the last few were about waits its turn.
	const FName About = AboutOf(E.Saved);
	if (!About.IsNone() && Kept.TaskAbout.Contains(About)) OutNeed = 0.0f;
	return QRTask::Score(Case, OutNeed, Was ? Was->Times : 0, unsigned(FMath::RandRange(0, 9)));
}

void UQRMissionQuests::SeekTask()
{
	const AQRGameMode* Mode = Game();
	QRMissionMeasure::FColony Colony;
	if (!Mode || !QRMissionMeasure::FromCamp(this, Colony)) return;
	const double Now = Mode->GetTotalGameHours();
	const float Since = float(FMath::Min(Now - Kept.LastTaskHour, 10000.0));
	// A hunt of the board, or a mission of an older save, takes up a slot too.
	const int32 Have = CountOpen(true) + (Mode->MissionDirector ? Mode->MissionDirector->GetProceduralMissionCount() : 0);
	if (Now < QRTask::FirstAfterHours || !QRTask::MayBegin(Have, Since, true)) return;

	const int32 LastKind = QRTask::KindOf(TCHAR_TO_UTF8(*Kept.LastTask.ToString()));
	TSharedPtr<FQRErrand> Best;
	int32 Most = QRTask::LeastScore - 1;
	for (const QRTask::Case& Case : QRTask::Table)
	{
		const int32 Kind = QRTask::KindOf(Case.Rule.Id);
		if (Kind == LastKind || !QRTask::MayBegin(Have, Since, QRTask::Urgent(Case))) continue;
		const FQRErrandPastSaveData* Was = PastOf(FName(ANSI_TO_TCHAR(Case.Rule.Id)));
		if (Was && Now - Was->EndedHour < Case.Rule.RestDays * 24.0) continue;
		if (Open.ContainsByPredicate([Kind](const TSharedPtr<FQRErrand>& Each)
			{ return Each && !Each->bOver && QRTask::KindOf(TCHAR_TO_UTF8(*Each->Saved.Id.ToString())) == Kind; })) continue;
		if (*Case.Rule.Needs && !QRMissionMeasure::Holds(Colony, Case.Rule.Needs)) continue;
		const TSharedRef<FQRErrand> Mine = MakeShared<FQRErrand>();
		float Need = 0.0f;
		const int32 Mark = ScoreOf(Case, *Mine, Need);
		if (Need <= 0.0f || Mark <= Most) continue;
		// The head of a desk asks for the same already.
		if (Mode->MissionDirector && Mode->MissionDirector->LeaderAsksFor(GoalOf(*Mine))) continue;
		Most = Mark;
		Best = Mine;
	}
	// Now and then a hunt instead, unless something is really wrong or the last
	// one was a hunt too.
	const bool bAfterHunt = !Kept.LastTask.IsNone() && LastKind < 0;
	const bool bHunt = !Best || (Most < QRTask::Pressing && !bAfterHunt && FMath::RandRange(0, 3) == 0);
	if (bHunt && Mode->MissionDirector && !Mode->MissionDirector->RollNewMission().IsNone()) return;
	if (Best) Begin(Best.ToSharedRef());
}

bool UQRMissionQuests::HasRoomForHunt() const
{
	const AQRGameMode* Mode = Game();
	if (!Mode || !Mode->MissionDirector) return false;
	const double Now = Mode->GetTotalGameHours();
	return Now >= QRTask::FirstAfterHours && QRTask::MayBegin(CountOpen(true) + Mode->MissionDirector->GetProceduralMissionCount(),
		float(FMath::Min(Now - Kept.LastTaskHour, 10000.0)), false);
}

void UQRMissionQuests::NoteHunt(FName Id)
{
	const AQRGameMode* Mode = Game();
	if (!Mode) return;
	Kept.LastTask = Id;
	Kept.LastTaskHour = Mode->GetTotalGameHours();
	Remember(Id);
}

void UQRMissionQuests::Remember(FName About)
{
	if (!About.IsNone()) Kept.TaskAbout.Add(About);
	while (Kept.TaskAbout.Num() > QRTask::Remembers) Kept.TaskAbout.RemoveAt(0);
}

bool UQRMissionQuests::Drop(FName Id)
{
	const AQRGameMode* Mode = Game();
	const bool bDeal = QRContract::Find(TCHAR_TO_UTF8(*Id.ToString())) >= 0;
	if (!Mode || (!bDeal && QRTask::KindOf(TCHAR_TO_UTF8(*Id.ToString())) < 0)) return false;
	for (const TSharedPtr<FQRErrand>& Each : Open)
	{
		if (!Each || Each->bOver || Each->Saved.Id != Id || (bDeal && Each->Saved.Step != QRMissionErrand::Chosen)) continue;
		// Whoever has promised another camp something is waited for.
		const QRQuest::Quest* Rule = bDeal ? RuleOf(*Each) : nullptr;
		End(*Each, Rule ? Rule->LapsedEffects : "", Rule ? Rule->Lapsed : "");
		Settle();
		return true;
	}
	return false;
}

FString UQRMissionQuests::DescribeTasks()
{
	const AQRGameMode* Mode = Game();
	QRMissionMeasure::FColony Colony;
	if (!Mode || !QRMissionMeasure::FromCamp(this, Colony)) return TEXT("There is no camp yet.");
	const double Now = Mode->GetTotalGameHours();
	FString Out = FString::Printf(TEXT("%d of %d open, the last one began %.1f hours ago (%s)"), CountOpen(true), QRTask::MaxOpen, Now - Kept.LastTaskHour, *Kept.LastTask.ToString());
	for (const QRTask::Case& Case : QRTask::Table)
	{
		const FName Id(ANSI_TO_TCHAR(Case.Rule.Id));
		const TSharedPtr<FQRErrand>* Mine = Open.FindByPredicate([Id](const TSharedPtr<FQRErrand>& Each) { return Each && Each->Saved.Id == Id; });
		const FQRErrandPastSaveData* Was = PastOf(Id);
		FString State;
		if (Mine) State = FString::Printf(TEXT("OPEN  %s"), *LineOf(**Mine));
		else if (*Case.Rule.Needs && !QRMissionMeasure::Holds(Colony, Case.Rule.Needs)) State = FString::Printf(TEXT("waits for: %s"), UTF8_TO_TCHAR(Case.Rule.Needs));
		else
		{
			FQRErrand Try;
			float Need = 0.0f;
			const int32 Mark = ScoreOf(Case, Try, Need);
			State = Need <= 0.0f ? FString(TEXT("nothing lacks"))
				: FString::Printf(TEXT("lack %.2f, score %d%s  %s"), Need, Mark, Was && Now - Was->EndedHour < Case.Rule.RestDays * 24.0 ? TEXT(", resting") : TEXT(""), *Fill(Case.Rule.Word, Try));
		}
		Out += FString::Printf(TEXT("\n%s x%d  %s"), *Id.ToString(), Was ? Was->Times : 0, *State);
	}
	return Out;
}

// ── What is studied out there ──────────────────────────────

void UQRMissionQuests::NoteStudy(const AQRCharacter* By, const AActor* Subject)
{
	if (!By || !IsValid(Subject) || FVector::Dist(Subject->GetActorLocation(), By->GetActorLocation()) > QRFieldStudy::Range + 500.0) return;
	const AQRWildlifeBase* Beast = Cast<AQRWildlifeBase>(Subject);
	const AQRHarvestableBase* Plant = Cast<AQRHarvestableBase>(Subject);
	const FName Kind = Beast ? Beast->SpeciesId : Plant ? Plant->SpeciesId : NAME_None;
	if (Kind.IsNone()) return;
	if (AQRGameMode* Mode = Game())
	{
		const TCHAR* Sort = Plant ? TEXT("Flora") : Beast->BehaviorRole == EQRWildlifeBehaviorRole::Predator ? TEXT("Hunter") : TEXT("Fauna");
		Mode->WorkOrders.Studied.AddUnique(FName(*FString::Printf(TEXT("%s.%s"), Sort, *Kind.ToString())));
	}
	for (const TSharedPtr<FQRErrand>& Each : Open)
		if (Each && !Each->bOver && Each->Saved.Item == Kind && QRMissionErrand::Asks(GoalOf(*Each), "Known")) Each->Saved.Used |= 1;
}

// ── Ways with a light half way ─────────────────────────────

void UQRMissionQuests::KeepRoads()
{
	const AQRGameMode* Mode = Game();
	LitRoads.Reset();
	if (Kept.Roads.IsEmpty() || !Mode || !Mode->GetColonyAnchor(RoadsFrom)) return;
	for (const FVector& Half : Kept.Roads)
	{
		bool bLight = false, bBunk = false;
		for (TActorIterator<AQRFramePiece> It(GetWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Half) > QRTask::HalfwayM * 100.0) continue;
			bLight |= It->PlanId() == AQRFramePiece::LampId() && !It->LampOff();
			bBunk |= AQRFramePiece::IsBed(It->PlanId());
		}
		if (bLight && bBunk) LitRoads.Add(Half);
	}
}

float UQRMissionQuests::WayPace(const AActor* Who)
{
	const UQRMissionQuests* Mine = Who ? Get(Who) : nullptr;
	if (!Mine) return 1.0f;
	// From the camp past the light and as far again.
	for (const FVector& Half : Mine->LitRoads)
		if (QRTaskLacks::FromWay(Who->GetActorLocation(), Mine->RoadsFrom, Half * 2.0 - Mine->RoadsFrom) < QRTask::RoadCm) return QRTask::RoadPace;
	return 1.0f;
}

AActor* UQRMissionQuests::KeepWord(const FQRErrand& E) const
{
	// Whether a part lies behind a locked door is thrown when the door opens.
	// What the camp was told is in there is in there.
	const AQRGameMode* Mode = Game();
	const TArray<FName> Parts = Mode && Mode->Research ? Mode->Research->GetMissingReferences(E.Saved.Item) : TArray<FName>();
	if (Parts.IsEmpty()) return nullptr;
	for (TActorIterator<AQRCrashSiteActor> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetActorLocation(), E.Saved.Place) > FMath::Square(500.0)) continue;
		if (FQRCrashLootEntry* Entry = QRTaskLacks::Locked(**It, Parts[0])) Entry->SpawnChance = 1.0f;
		return *It;
	}
	return nullptr;
}

// ── What the camp lacks ───────────────────────────────────

float UQRMissionQuests::Lacks(const QRTask::Case& Case, FQRErrand& E) const
{
	using namespace QRTaskLacks;
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	QRMissionMeasure::FColony Colony;
	FVector Home;
	if (!Mode || !World || !Mode->GetColonyAnchor(Home) || !QRMissionMeasure::FromCamp(this, Colony)) return 0.0f;
	const std::string_view Id(Case.Rule.Id);
	FQRErrandSaveData& S = E.Saved;
	S = FQRErrandSaveData();
	S.Id = FName(ANSI_TO_TCHAR(Case.Rule.Id));
	const int32 Heads = AQRNPCColonist::CampHeads(World);
	const auto Fresh = [&](FName Item) { S.Item = Item; return !Kept.TaskAbout.Contains(AboutOf(S)); };
	float Need = 0.0f;

	if (LacksPeople(Case, E, Need) || LacksAbroad(Case, E, Need)) {}
	else if (Id == "PT_COLLECT_RESEARCH_PART" || Id == "PT_COLLECT_RESEARCH_SAMPLE")
	{
		const bool bPart = Id == "PT_COLLECT_RESEARCH_PART";
		if (!Mode->Research) return 0.0f;
		FName Chosen;
		for (const TObjectPtr<UQRTechNode>& Node : Mode->Research->GetOwnedNodes())
		{
			if (!Node) continue;
			const FName Tech = Node->TechNodeId;
			const EQRTechNodeState State = Mode->Research->GetTechNodeState(Tech);
			// The ship that flies away has a story of its own.
			if ((State != EQRTechNodeState::ResearchPending && State != EQRTechNodeState::AwaitingRefComp) || Tech == TEXT("TN_FLIGHT_T3")) continue;
			const TArray<FName> Wanted = bPart ? Mode->Research->GetMissingReferences(Tech) : Mode->Research->GetMissingDiscoveries(Tech);
			// A part is asked for once it is the only thing that is missing.
			if (Wanted.IsEmpty() || (bPart && Wanted.Num() != 1)) continue;
			// Points are in, the part is not: that is the worst of it.
			const float Mine = !bPart ? 0.7f : State == EQRTechNodeState::AwaitingRefComp ? 1.0f : 0.6f;
			if (Mine <= Need || !Fresh(bPart ? Tech : Wanted[0]) || InHand(World, Colony, Wanted[0])) continue;
			FPlace Where;
			if (bPart ? !Lies(World, Wanted[0], Home, 8000.0, Where) : !Around(World, Wanted[0], Home)) continue;
			Need = Mine;
			Chosen = S.Item;
			S.What = One(ItemName(Wanted[0]));
			S.Purpose = Node->DisplayName.ToString();
			if (!bPart) continue;
			S.Place = Where.At;
			S.PlaceName = QRMissionErrand::The(Where.Name);
			E.Thing = Where.Actor;
		}
		S.Item = Chosen;
	}
	else if (Id == "PT_COLLECT_ENGINEER_BENCH")
	{
		FName Chosen;
		for (AActor* Each : UQRColonyActorIndex::Benches(World))
		{
			AQRCraftingBench* Bench = Cast<AQRCraftingBench>(Each);
			int32 Missing = 0;
			const FName Item = Bench && Bench->Crafting && !Bench->Crafting->RecipeQueue.IsEmpty() ? Bench->Crafting->GetCurrentDemandItem(Missing) : NAME_None;
			if (Item.IsNone() || Missing <= 0 || Count(Colony, TEXT("Stock:") + Item.ToString()) >= Missing) continue;
			// Everything else that waits in the same queue waits with it.
			const float Mine = FMath::Clamp(0.6f + 0.1f * float(Bench->Crafting->RecipeQueue.Num()), 0.0f, 1.0f);
			if (Mine <= Need || !Fresh(Item)) continue;
			Need = Mine;
			Chosen = Item;
			S.Number = Missing;
			S.What = ItemName(Item);
			S.Purpose = QRMissionErrand::The(Bench->DisplayName.ToString());
			S.Place = Bench->GetActorLocation();
			E.Thing = Bench;
		}
		S.Item = Chosen;
	}
	else if (Id == "PT_COLLECT_ENGINEER_REPAIR")
	{
		TMap<FName, int32> Parts;
		for (TActorIterator<AQRFramePiece> It(World); It; ++It)
			if (!It->IsTerminal() && It->NeedsRepair())
			{
				++S.Number;
				++Parts.FindOrAdd(It->RepairPart());
			}
		FName Most;
		for (const TPair<FName, int32>& Each : Parts)
			if (Most.IsNone() || Each.Value > Parts[Most]) Most = Each.Key;
		S.What = ItemName(Most);
		Need = FMath::Clamp(float(S.Number) / 10.0f, 0.3f, 1.0f);
	}
	else if (Id == "PT_BUILD_INFRA_LARDER")
	{
		if (MayBuild(*Mode, TEXT("PL_DRYING_RACK_T0")) || MayBuild(*Mode, TEXT("PL_SEALED_CRATE_T0")) || MayBuild(*Mode, TEXT("PL_COLD_STORE_T1")))
			Need = QRCampCount::SpoiledFood(World) > 0 ? 1.0f : 0.6f;
	}
	else if (Id == "PT_BUILD_INFRA_WATCH")
	{
		if (MayBuild(*Mode, TEXT("BLD_WATCH_POST"))) Need = Count(Colony, TEXT("Raids:Any")) > 0 ? 1.0f : 0.4f;
	}
	else if (Id == "PT_BUILD_INFRA_SHELTER")
	{
		if (MayBuild(*Mode, TEXT("BLD_SAFE_ROOM"))) Need = Count(Colony, TEXT("Raids:Any")) > 0 ? 1.0f : 0.3f;
	}
	else if (Id == "PT_BUILD_INFRA_RACK")
	{
		S.Number = QRTask::KitsFor(Heads);
		if (MayBuild(*Mode, TEXT("PLACE_EMERGENCY_WEAPON_RACK")))
			Need = QRTask::Lack(Count(Colony, TEXT("Kits")), S.Number) * (Count(Colony, TEXT("Raids:Any")) > 0 ? 1.0f : 0.6f);
	}
	else if (Id == "PT_BUILD_INFRA_BUNKS")
	{
		if (MayBuild(*Mode, TEXT("BLD_CREW_BUNK"))) Need = FMath::Clamp(2.0f * float(Count(Colony, TEXT("Unhoused"))) / float(FMath::Max(1, Heads)), 0.0f, 1.0f);
	}
	else if (Id == "PT_BUILD_INFRA_LAMPS")
	{
		S.Number = QRTask::LampsFor(Heads);
		if (MayBuild(*Mode, TEXT("BLD_CABIN_LAMP"))) Need = QRTask::Lack(Count(Colony, TEXT("Pieces:Lamp")), S.Number);
	}
	else if (Id == "PT_BUILD_INFRA_BEDS")
	{
		S.Number = QRTask::BedsFor(Heads);
		if (MayBuild(*Mode, TEXT("BLD_FARM_PLOT")))
			Need = QRTask::Lack(Count(Colony, TEXT("Beds:Planted")), S.Number) * (Count(Colony, TEXT("FoodDays")) < QRTask::FoodDays ? 1.0f : 0.6f);
	}
	else if (Id == "PT_BUILD_INFRA_STORE" || Id == "PT_STOCKPILE_STORE")
	{
		const bool bBuild = Id == "PT_BUILD_INFRA_STORE";
		const QRCampCount::FGoods Goods = QRCampCount::Goods(World);
		if (bBuild && !MayBuild(*Mode, TEXT("BLD_STORAGE_DEPOT"))) return 0.0f;
		FName Chosen;
		for (int32 I = 1; I < QRDepot::KindCount; ++I)
		{
			const QRDepot::Kind Kind = static_cast<QRDepot::Kind>(I);
			// What lies in the research store is wanted for what it is, not for how much.
			if (Kind == QRDepot::Kind::Research || (QRCampCount::Stores(World, Kind) > 0) == bBuild) continue;
			const int32 Target = QRCampCount::Want(World, Kind, Heads);
			const float Mine = bBuild ? (Goods.Loose(I) >= QRTask::StrayPieces ? FMath::Clamp(float(Goods.Loose(I)) / 40.0f, 0.3f, 1.0f) : 0.0f)
				: QRTask::Lack(Goods.Kept[I], Target);
			if (Mine <= Need || (!bBuild && Mine < 0.4f) || !Fresh(FName(QRDepot::About(Kind).Id.data()))) continue;
			Need = Mine;
			Chosen = S.Item;
			S.Number = bBuild ? FMath::Clamp(Goods.Loose(I) * 2 / 3, 5, 40) : FMath::Min(Target, Goods.Kept[I] + QRTask::StoreStep);
			S.Purpose = ANSI_TO_TCHAR(QRDepot::About(Kind).Name);
			// "food. It keeps twice as long here": the goods only.
			FString Holds = ANSI_TO_TCHAR(QRDepot::About(Kind).Holds);
			int32 Stop = INDEX_NONE;
			if (Holds.FindChar(TEXT('.'), Stop)) Holds = Holds.Left(Stop);
			S.What = Holds;
		}
		S.Item = Chosen;
	}
	else if (Id == "PT_BUILD_INFRA_POWER") Need = FMath::Clamp(0.5f + 0.15f * float(QRCampCount::ShortOfPower(World)), 0.0f, 1.0f);
	else if (Id == "PT_BUILD_INFRA_LAB") Need = MayBuild(*Mode, TEXT("BLD_STATION_RESEARCH_BENCH")) ? 1.0f : 0.0f;
	else if (Id == "PT_STOCKPILE_FOOD")
	{
		S.Number = QRTask::FoodDays;
		Need = QRTask::Lack(Count(Colony, TEXT("FoodDays")), S.Number);
	}
	else if (Id == "PT_CLASSIFY_FOOD")
	{
		// What there is most of, of all that nobody has tested yet.
		const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(World);
		TMap<FName, int32> Untested;
		for (const AQRDepotActor* Store : UQRColonyActorIndex::Depots(World))
		{
			if (!Store || !Store->Storage || !Board) continue;
			for (const auto& Item : Store->Storage->Items)
			{
				if (!Item || !Item->IsValid() || Item->Definition->Category != EQRItemCategory::Food) continue;
				const FName Food = Item->Definition->ItemId;
				const FTCHARToUTF8 Key(*Food.ToString());
				if (QRFood::OriginOf(std::string_view(Key.Get(), size_t(Key.Length()))) != QRFood::EOrigin::Alien || !Fresh(Food)) continue;
				const FQRFoodNote* Note = Board->Foods.FindByPredicate([Food](const FQRFoodNote& Each) { return Each.Food == Food; });
				if (!Note || Note->Known < uint8(QRFood::EKnown::Tested)) Untested.FindOrAdd(Food) += Item->Quantity;
			}
		}
		S.Item = NAME_None;
		for (const TPair<FName, int32>& Each : Untested)
			if (S.Item.IsNone() || Each.Value > Untested[S.Item]) S.Item = Each.Key;
		if (!S.Item.IsNone())
		{
			S.What = ItemName(S.Item);
			Need = Count(Colony, TEXT("FoodDays")) < QRTask::FoodDays ? 1.0f : 0.5f;
		}
	}
	else if (Id == "PT_MICRO_RESEARCH_STUDY")
	{
		if (!Mode->Research) return 0.0f;
		// What the camp suffers from makes one study more worth than another.
		const bool bRaided = Count(Colony, TEXT("Raids:Any")) > 0, bHurt = Count(Colony, TEXT("Wounded")) + Count(Colony, TEXT("Sick")) > 0;
		const bool bRots = QRCampCount::SpoiledFood(World) > 0, bBeds = Count(Colony, TEXT("Beds:Planted")) > 1, bShort = QRCampCount::ShortOfPower(World) > 0;
		FName Chosen;
		for (const QRMicro::Def& Def : QRMicro::Table)
		{
			const FName Study(ANSI_TO_TCHAR(Def.Id));
			if (!Def.Live || !Mode->Research->IsStudyOffered(Study) || !QRMicro::CanBuy(Def, Mode->Research->GetMicroResearchStacks(Study), Mode->Research->IsMicroPaid(Study))) continue;
			const std::string_view Stat(Def.Stat);
			const bool bNow = (Stat == "FoodSpoilRateReduction" && bRots) || (Stat == "MedicineEffectivenessBonus" && bHurt)
				|| ((Stat == "PatrolDetectionRadius" || Stat == "RaidDetectionLeadTime") && bRaided) || (Stat == "FuelConsumptionReduction" && bShort)
				|| ((Stat == "CropYieldBonus" || Stat == "CropStormReduction") && bBeds) || (Stat == "NPCWorkRateBonus" && Heads > 5);
			const float Mine = (bNow ? 0.8f : 0.4f) + FMath::FRandRange(0.0f, 0.2f);
			if (Mine <= Need || !Fresh(Study)) continue;
			Need = Mine;
			Chosen = Study;
			S.What = ANSI_TO_TCHAR(Def.Name);
			TArray<FString> Costs;
			for (const auto& Cost : Def.Costs)
				if (Cost.Item && *Cost.Item)
					Costs.Add(Cost.Count > 0 ? FString::Printf(TEXT("%d %s"), Cost.Count, *ItemName(FName(ANSI_TO_TCHAR(Cost.Item)))) : One(ItemName(FName(ANSI_TO_TCHAR(Cost.Item)))));
			S.Purpose = Costs.IsEmpty() ? FString(TEXT("nothing but paper")) : Joined(Costs);
		}
		S.Item = Chosen;
	}
	if (Need <= 0.0f) return 0.0f;

	// Somebody of the camp has to say it.
	if (AQRNPCColonist* Who = SomebodyElse(S.Subject, RoleOf(Case.Role)))
	{
		E.Teller = Who;
		S.Teller = Who->DisplayName.ToString();
		return Need;
	}
	return 0.0f;
}

// Somebody of ours who is not well.
bool UQRMissionQuests::LacksPeople(const QRTask::Case& Case, FQRErrand& E, float& OutNeed) const
{
	using namespace QRTaskLacks;
	const std::string_view Id(Case.Rule.Id);
	const bool bLeader = Id == "PT_DEBUFF_RECOVERY_LEADER", bShaken = Id == "PT_DEBUFF_RECOVERY_SHAKEN", bGreen = Id == "PT_DEBUFF_RECOVERY_GREEN", bGrief = Id == "PT_RESCUE_REMAINS";
	if (!bLeader && !bShaken && !bGreen && !bGrief) return false;
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	FQRErrandSaveData& S = E.Saved;
	FName Weighs;
	if (bLeader && Mode->ColonyLeader)
		for (const FQRLeaderCondition& Each : Mode->ColonyLeader->ActiveConditions)
			if (Each.ConditionId.ToString().StartsWith(TEXT("COND_")) && Weighs.IsNone())
				for (const AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
					if (Working(Person) && Person->Leads() && FName(*AQRNPCColonist::RoleName(AQRNPCColonist::Department(Person->ColonistRole))) == Each.AffectedStat)
					{
						Weighs = Each.ConditionId;
						S.Subject = Person->DisplayName.ToString();
					}
	const FString Desk = S.Subject;
	S.Subject.Reset();
	AQRNPCColonist* Who = Pick(World, [&](const AQRNPCColonist& Person) -> float
	{
		const FString Name = Person.DisplayName.ToString();
		if (IsBusy(Name) || (Person.ColonistRole == EQRNPCRole::Unassigned && !bGrief)) return 0.0f;
		if (bLeader) return !Weighs.IsNone() && Name == Desk ? 1.0f : 0.0f;
		if (bGreen) return Person.Leads() && Person.Aptitude() < 3.0f ? 1.0f : 0.0f;
		if (bShaken) return Person.Leads() ? 0.0f : Person.Career.ShakenHours;
		// Grief comes to those who are low already.
		return Person.CurrentMood() < 75.0f ? 80.0f - Person.CurrentMood() : 0.0f;
	});
	if (!Who) return true;
	E.Subject = Who;
	S.Subject = Who->DisplayName.ToString();
	S.Item = Weighs;
	if (bGrief)
	{
		FVector Home;
		if (!Mode->GetColonyAnchor(Home)) return true;
		for (const FPlace& Wreck : Places(World, Home, 100.0, 4000.0, Wrecks))
		{
			if (Taken(S.Id, Wreck.At) || FMath::RandRange(0, 2) == 0) continue;
			S.Place = Wreck.At;
			S.PlaceName = QRMissionErrand::The(Wreck.Name);
			E.Thing = Wreck.Actor;
			OutNeed = FMath::Clamp((80.0f - Who->CurrentMood()) / 50.0f, 0.2f, 1.0f);
			break;
		}
		return true;
	}
	OutNeed = bShaken ? FMath::Clamp(Who->Career.ShakenHours / 24.0f, 0.5f, 1.0f) : 0.9f;
	return true;
}

// Whatever comes from outside, or lies there.
bool UQRMissionQuests::LacksAbroad(const QRTask::Case& Case, FQRErrand& E, float& OutNeed) const
{
	using namespace QRTaskLacks;
	const std::string_view Id(Case.Rule.Id);
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	FQRErrandSaveData& S = E.Saved;
	FVector Home;
	if (!Mode->GetColonyAnchor(Home)) return true;
	const auto About = [&](const FPlace& Where)
	{
		S.Place = Where.At;
		S.PlaceName = QRMissionErrand::The(Where.Name);
		E.Thing = Where.Actor;
	};
	const auto Fresh = [&]() { return !Kept.TaskAbout.Contains(AboutOf(S)); };
	const auto With = [&](AQRFactionCamp* Camp)
	{
		E.Camp = Camp;
		S.CampId = Camp && Camp->Sim ? Camp->Sim->CampId : NAME_None;
		return Camp != nullptr;
	};

	if (Id == "PT_DEFEND_RAID")
	{
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
			if (It->Sim && !It->HasFallen() && It->Sim->GetMarchingRaidCount() > 0 && With(*It)) { OutNeed = 1.0f; break; }
		S.Number = QRTask::ReadyFor(QRMissionErrand::Readiness(World));
		return true;
	}
	if (Id == "PT_DEFEND_STORM")
	{
		const UQRWeatherComponent* Sky = QRSky::Over(World);
		QRMissionMeasure::FColony Colony;
		if (!Sky || Sky->HasActiveEvent() || Sky->NextEvent == EQRWeatherEvent::None || !QRMissionMeasure::FromCamp(this, Colony)) return true;
		const float Hours = Sky->HoursToNext();
		if (Hours <= 0.3f || Hours > (Sky->bSpireTurns ? QRWeather::SpireHours : QRWeather::SignHours)) return true;
		// Nothing to do, nothing to say.
		const int32 Worn = Count(Colony, TEXT("WallsWorn")), Outside = Count(Colony, TEXT("Unhoused"));
		const bool bHungry = Count(Colony, TEXT("FoodDays")) < 1;
		if (Worn == 0 && Outside == 0 && !bHungry) return true;
		S.What = QRSky::Named(static_cast<QRWeather::ESky>(uint8(Sky->NextEvent)), Sky->NextIntensity);
		S.Number = FMath::CeilToInt(Hours);
		S.Purpose = S.Number < 2 ? FString(TEXT("an hour")) : FString::Printf(TEXT("%d hours"), S.Number);
		OutNeed = FMath::Clamp(0.4f + 0.1f * float(Worn + Outside) + (bHungry ? 0.3f : 0.0f), 0.0f, 1.0f);
		return true;
	}
	if (Id == "PT_RESCUE_SURVIVOR")
	{
		// Not every day somebody lights a fire out there.
		if (!QRTask::Smoke(unsigned(Mode->DayNumber), unsigned(PlaceKey(NAME_None, Home)))) return true;
		TArray<FPlace> Good = Places(World, Home, 350.0, 2500.0, Wrecks);
		Good.RemoveAll([&](const FPlace& Each) { return Taken(S.Id, Each.At); });
		if (Good.IsEmpty()) return true;
		const FPlace& Wreck = Good[FMath::RandRange(0, FMath::Min(Good.Num(), 4) - 1)];
		FVector Fire;
		About(Wreck);
		if (!OpenGround(World, Wreck.At, 18.0, 45.0, Fire)) return true;
		S.Place = Fire;
		With(TalkingCamp(World, Home, 5000.0));
		OutNeed = 0.9f;
		return true;
	}
	if (Id == "PT_ROUTE_SAFE_HALFWAY")
	{
		if (!MayBuild(*Mode, TEXT("BLD_CABIN_LAMP")) || !MayBuild(*Mode, TEXT("BLD_CREW_BUNK"))) return true;
		TArray<FPlace> Ends = Charted(World, Home, 400.0, 1600.0);
		Ends.RemoveAll([&](const FPlace& Each) { return Kept.Roads.ContainsByPredicate([&](const FVector& Half) { return FromWay(Half, Home, Each.At) < 10000.0; }); });
		FVector Half;
		if (Ends.IsEmpty()) return true;
		const FPlace& Goal = Ends[FMath::RandRange(0, FMath::Min(Ends.Num(), 3) - 1)];
		if (!QRMissionErrand::Ground(World, (Home + Goal.At) * 0.5, Half)) return true;
		About(Goal);
		S.Place = Half;
		S.Number = FMath::RoundToInt32(Goal.Cm / 5000.0) * 50;
		// The further, the more somebody would like a light on the way.
		OutNeed = Fresh() ? FMath::Clamp(float(Goal.Cm / 160000.0) + 0.2f, 0.4f, 1.0f) : 0.0f;
		return true;
	}
	if (Id == "PT_ROUTE_SAFE_HUNTER")
	{
		const TArray<FPlace> Ends = Charted(World, Home, 200.0, 1500.0);
		double Nearest = 150000.0;
		for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
		{
			if (It->BehaviorRole != EQRWildlifeBehaviorRole::Predator || It->IsDead() || IsKept(**It)) continue;
			const FVector At = It->GetActorLocation();
			const double Cm = FVector::Dist2D(At, Home);
			// What comes up to the fence is the business of the watch.
			if (Cm < 12000.0 || Cm > Nearest) continue;
			for (const FPlace& Each : Ends)
			{
				if (FromWay(At, Home, Each.At) > 15000.0) continue;
				Nearest = Cm;
				About(Each);
				S.Place = At;
				S.Item = It->SpeciesId;
				S.What = One(It->SpeciesDisplayName.ToString());
				break;
			}
		}
		if (!S.Item.IsNone() && Fresh()) OutNeed = 0.8f;
		return true;
	}
	if (Id == "PT_CLASSIFY_ANIMAL" || Id == "PT_CLASSIFY_PLANT")
	{
		const UQRCodexSubsystem* Journal = World->GetSubsystem<UQRCodexSubsystem>();
		double Nearest = Id == "PT_CLASSIFY_ANIMAL" ? 120000.0 : 80000.0;
		const auto See = [&](const AActor& What, FName Kind, const FText& Name)
		{
			const double Cm = FVector::Dist2D(What.GetActorLocation(), Home);
			if (Cm >= Nearest || Name.IsEmpty() || !Journal || Journal->GetEntry(Kind).State >= EQRCodexDiscoveryState::Known) return;
			const FName Before = S.Item;
			S.Item = Kind;
			if (!Fresh()) { S.Item = Before; return; }
			Nearest = Cm;
			S.What = One(Name.ToString());
			S.Place = What.GetActorLocation();
			OutNeed = 0.7f;
		};
		if (Id == "PT_CLASSIFY_ANIMAL")
		{
			for (TActorIterator<AQRWildlifeBase> It(World); It; ++It)
				if (!It->IsDead() && !It->IsElite() && !IsKept(**It)) See(**It, It->SpeciesId, It->SpeciesDisplayName);
		}
		else for (TActorIterator<AQRHarvestableBase> It(World); It; ++It)
		{
			const FString Kind = It->SpeciesId.ToString();   // ore and sticks are gathered the same way
			if (!It->bIsDepleted && (Kind.StartsWith(TEXT("PLT_")) || Kind.StartsWith(TEXT("TRE_")))) See(**It, It->SpeciesId, It->DisplayName);
		}
		return true;
	}
	if (Id == "PT_SITE_EXTRACTION_SITE")
	{
		double Nearest = 1000000.0;
		const bool bHeart = Mode->Research && Mode->Research->IsTechUnlocked(FName(ANSI_TO_TCHAR(QRRemnant::HeartNode)));
		for (TActorIterator<AQRRemnantSite> It(World); It; ++It)
		{
			const double Cm = FVector::Dist2D(It->GetActorLocation(), Home);
			if (Cm >= Nearest || It->GetWake() == QRRemnant::EWake::Dead) continue;
			for (int32 I = 0; I < int32(QRRemnant::ESpot::Count); ++I)
			{
				const QRRemnant::ESpot Spot = static_cast<QRRemnant::ESpot>(I);
				if (It->IsTaken(Spot) || !QRRemnant::Has(It->GetDesign(), Spot) || (Spot == QRRemnant::ESpot::Heart && !bHeart)) continue;
				// The first thing of a spot is certain. What a bench of ours can make is no reason to go.
				const FName Thing(ANSI_TO_TCHAR(QRRemnant::LootOf(It->GetDesign(), Spot).Things[0].Item));
				const FName Before = S.Item;
				S.Item = Thing;
				if (!Thing.ToString().StartsWith(TEXT("TEC_")) || !Fresh()) { S.Item = Before; continue; }
				Nearest = Cm;
				S.What = One(ItemName(Thing));
				S.Place = It->GetActorLocation();
				S.PlaceName = QRMissionErrand::The(It->GetSiteName());
				E.Thing = *It;
				OutNeed = 0.7f;
				break;
			}
		}
		return true;
	}
	if (Id.substr(0, 13) != "PT_NEGOTIATE_") return false;

	// Another camp has something to settle with ours.
	const TArray<FPlace> Known = Charted(World, Home, 100.0, 5000.0);
	const auto Unsettled = [&](AQRFactionCamp& Camp) { return With(&Camp) && Fresh(); };
	AQRFactionCamp* Camp = nullptr;
	if (Id == "PT_NEGOTIATE_SITE")
		Camp = Neighbour(World, Home, 6000.0, [&](AQRFactionCamp& Each)
		{
			if (!Unsettled(Each)) return false;
			for (const FPlace& Where : Known)
				if (Where.Kind == QRMap::EMark::Wreck && FVector::Dist2D(Where.At, Each.GetActorLocation()) < 200000.0) { About(Where); return true; }
			return false;
		});
	else if (Id == "PT_NEGOTIATE_ROUTE")
		Camp = Neighbour(World, Home, 5000.0, [&](AQRFactionCamp& Each)
		{
			if (!Unsettled(Each)) return false;
			for (const FPlace& Where : Known)
				if (Where.Kind != QRMap::EMark::Camp && Where.Cm < 200000.0 && FromWay(Home, Each.GetActorLocation(), Where.At) < 25000.0) { About(Where); return true; }
			return false;
		});
	else if (Id == "PT_NEGOTIATE_WATER")
	{
		bool bWater = false;
		for (TActorIterator<AQRWaterSource> It(World); It && !bWater; ++It) bWater = FVector::Dist2D(It->GetActorLocation(), Home) < 25000.0;
		if (bWater) Camp = Neighbour(World, Home, 5000.0, Unsettled);
	}
	else if (Id == "PT_NEGOTIATE_DEAL") Camp = Neighbour(World, Home, 6000.0, [&](AQRFactionCamp& Each) { return Each.DealingsSoFar() > 0 && Unsettled(Each); });
	else Camp = Neighbour(World, Home, 5000.0, Unsettled);
	With(Camp);
	E.Thing.Reset();
	// Bad blood makes it worse.
	if (Camp) OutNeed = Camp->Trust() < 0.0f ? 0.9f : 0.6f;
	return true;
}
