#include "QRMissionQuests.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCaveEntrance.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRCrashSiteActor.h"
#include "QRFactionCamp.h"
#include "QRFarmPlotActor.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRMapRules.h"
#include "QRMinorPOIActor.h"
#include "QRMissionErrand.h"
#include "QRMissionPlaces.h"
#include "QRMissionTaskRules.h"
#include "QRMountHusbandryComponent.h"
#include "QROutpostRules.h"
#include "QRNPCColonist.h"
#include "QRPowerPiece.h"
#include "QRPowerRules.h"
#include "QRPredatorDirector.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSky.h"
#include "QRWeatherComponent.h"
#include "QRWildlifeAIController.h"
#include "QRWildlifeBase.h"
#include "QRWorldItem.h"
#include "QRWreckHatch.h"
#include "QRWreckRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

// What brings a side quest up. A quest only begins when the person, the place
// or the event it speaks of is really there: Stage looks for it and fills the
// names in, and says no otherwise.
namespace QRQuestStart
{
	using namespace QRMissionPlaces;

	static unsigned RoomTags(const AQRWreckHatch& Hatch)
	{
		const int32 Room = Hatch.GetRoom();
		return Room >= 0 && Room < QRWreck::RoomCount ? QRWreck::Rooms[Room].Tags : 0u;
	}

	static FString DangerWords(unsigned Dangers)
	{
		TArray<FString> Words;
		if (Dangers & QRWreck::TagAir) Words.Add(TEXT("bad air"));
		if (Dangers & QRWreck::TagHazmat) Words.Add(TEXT("spilled chemicals"));
		if (Dangers & QRWreck::TagCold) Words.Add(TEXT("deep cold"));
		if (Dangers & QRWreck::TagRad) Words.Add(TEXT("radiation"));
		return Joined(Words);
	}

	// What of a room's steps this player has nothing for. Empty = they can go in.
	static FString Lacks(const AQRWreckHatch& Hatch, const AQRCharacter& By)
	{
		QRWreck::EStep Steps[QRWreck::MaxSteps] = {};
		const int32 Num = QRWreck::StepsOf(RoomTags(Hatch), Steps);
		for (int32 I = 0; I < Num; ++I)
		{
			const QRWreck::FStep& Step = QRWreck::Of(Steps[I]);
			if (*Step.Tool && By.Inventory && By.Inventory->CountItem(FName(ANSI_TO_TCHAR(Step.Tool))) <= 0) return ANSI_TO_TCHAR(Step.Need);
		}
		return FString();
	}

	// Why the animals went quiet. True or nothing: the end of "Too Quiet" says
	// what is really coming, and Towards is where the last tracks lie.
	static FString Reason(const UWorld* World, const FVector& Home, FVector& Towards)
	{
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
		{
			if (!It->Sim || It->HasFallen() || !It->MayRaidColony()) continue;
			const bool bMarching = It->Sim->GetMarchingRaidCount() > 0;
			if (!bMarching && It->Sim->State.Hostility < 0.6f) continue;
			Towards = It->GetActorLocation();
			return bMarching
				? FString::Printf(TEXT("Boot prints lie over the last hoof prints, many of them, and they point at us. %s has people on the way."), *It->Title())
				: FString::Printf(TEXT("Boot prints lie over the last hoof prints. %s has people out here who count our fires. They will come."), *It->Title());
		}
		if (const UQRWeatherComponent* Sky = QRSky::Over(World); Sky && !Sky->HasActiveEvent() && Sky->NextEvent != EQRWeatherEvent::None && Sky->HoursUntilNextEvent <= 20.0f)
		{
			const TCHAR* What = TEXT("a storm");
			switch (Sky->NextEvent)
			{
			case EQRWeatherEvent::DustStorm:     What = TEXT("a dust storm"); break;
			case EQRWeatherEvent::AcidRain:      What = TEXT("acid rain"); break;
			case EQRWeatherEvent::VentEruption:  What = TEXT("an eruption of the vents"); break;
			case EQRWeatherEvent::HeatWave:      What = TEXT("a heat wave"); break;
			case EQRWeatherEvent::IceFog:        What = TEXT("ice fog"); break;
			case EQRWeatherEvent::MagneticStorm: What = TEXT("a magnetic storm"); break;
			default: break;
			}
			return FString::Printf(TEXT("All tracks lead off the open ground and down into the hollows. The herds feel %s coming, within a day."), What);
		}
		const UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(World);
		if (Hunters && Hunters->GetPressure() >= QRQuest::CarrionPressure)
			return TEXT("Beside every track of a grazer runs a second one, with claws. Hunters have moved in around the camp. Keep noise, lamps and meat inside the walls tonight.");
		return FString();
	}

	static bool TellsInCamp(const QRQuest::Quest& Quest)
	{
		bool bNamed = Quest.Holder == QRQuest::Voice::Camp && Quest.WayCount > 0;
		for (const char* Text : { Quest.Word, Quest.Ask, Quest.End, Quest.Lapsed }) bNamed = bNamed || QRQuest::Mentions(Text, "{Who}");
		for (int32 I = 0; I < Quest.WayCount; ++I)
			bNamed = bNamed || QRQuest::Mentions(Quest.Ways[I].End, "{Who}") || QRQuest::Mentions(Quest.Ways[I].AltEnd, "{Who}");
		return bNamed;
	}

	// Whose business this is. Somebody else tells it when there is none.
	static EQRNPCRole TellerOf(std::string_view Id)
	{
		if (Id == "SQ_WORLD_004") return EQRNPCRole::Engineer;
		if (Id == "SQ_MORAL_003") return EQRNPCRole::Guard;
		if (Id == "SQ_MORAL_004") return EQRNPCRole::Farmer;
		if (Id == "SQ_FAUNA_004") return EQRNPCRole::Cook;
		if (Id == "SQ_POI_005") return EQRNPCRole::Builder;
		if (Id.substr(0, 8) == "SQ_FAUNA") return EQRNPCRole::Hunter;
		return EQRNPCRole::Scout;
	}

	static void QuestCommand(const TArray<FString>& Args, UWorld* World)
	{
		UQRMissionQuests* Quests = UQRMissionQuests::Get(World);
		if (!Quests) return;
		const FString Said = Args.IsEmpty() ? Quests->Describe() : Args[0] == TEXT("tasks") ? Quests->DescribeTasks()
			: Args[0] == TEXT("contracts") ? Quests->DescribeContracts() : Quests->ForceBegin(FName(*Args[0]));
		TArray<FString> Lines;
		Said.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines) UE_LOG(LogTemp, Display, TEXT("[QRQuest] %s"), *Line);
	}

	FAutoConsoleCommandWithWorldAndArgs QuestConsoleCommand(
		TEXT("qr.Quest"),
		TEXT("qr.Quest: list the side quests and what each one waits for (host only). qr.Quest tasks: the repeatable missions and how much the camp lacks each. qr.Quest contracts: what the other camps want, and what is agreed with them. qr.Quest SQ_SURV_001, PT_BUILD_INFRA_RACK or FQ_001: begin that one now, if its person, place, event, lack or camp is there."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&QuestCommand));
}

AQRNPCColonist* UQRMissionQuests::SomebodyElse(const FString& Than, EQRNPCRole First) const
{
	return QRQuestStart::Pick(GetWorld(), [&](const AQRNPCColonist& Person) -> float
	{
		if (Person.DisplayName.ToString() == Than) return 0.0f;
		return Person.ColonistRole == First && First != EQRNPCRole::Unassigned ? 100.0f : Person.Leads() ? 20.0f : 10.0f;
	});
}

bool UQRMissionQuests::IsBusy(const FString& Name) const
{
	return Open.ContainsByPredicate([&Name](const TSharedPtr<FQRErrand>& Each) { return Each && !Each->bOver && Each->Saved.Subject == Name; });
}

bool UQRMissionQuests::Taken(FName Id, const FVector& Place) const
{
	return Kept.PlacesUsed.Contains(PlaceKey(Id, Place));
}

void UQRMissionQuests::WatchEvents()
{
	const AQRGameMode* Mode = Game();
	const UQRWeatherComponent* Sky = QRSky::Over(this);
	const bool bNow = Sky && Sky->ActiveWeatherEvent == EQRWeatherEvent::DustStorm;
	if (Mode && bStorm && !bNow) StormEndedAt = Mode->GetTotalGameHours();
	bStorm = bNow;
}

void UQRMissionQuests::NoteBreakout(AQRWildlifeBase* Animal)
{
	const AQRGameMode* Mode = Game();
	if (!Mode || !Animal || Animal->IsDead()) return;
	// Only when somebody comes to tell of it does it run far (Stage). A tame
	// one whose quest never begins calms down and comes back by itself.
	Runaway = Animal;
	LooseSince = Mode->GetTotalGameHours();
}

void UQRMissionQuests::SeekNew()
{
	const AQRGameMode* Mode = Game();
	QRMissionMeasure::FColony Colony;
	if (!Mode || !QRMissionMeasure::FromCamp(this, Colony)) return;
	const double Now = Mode->GetTotalGameHours();
	const float Since = float(FMath::Min(Now - Kept.LastBeganHour, 10000.0));
	if (Now < QRQuest::FirstAfterHours || !QRQuest::MayBegin(CountOpen(false), Since)) return;

	struct FCandidate { int32 Row; int32 Rank; };
	TArray<FCandidate> List;
	for (int32 I = 0; I < QRQuest::Count; ++I)
	{
		const QRQuest::Quest& Quest = QRQuest::Table[I];
		const FName Id(ANSI_TO_TCHAR(Quest.Id));
		if (!QRQuest::Allowed(Quest, Kept.LastSort) || !QRQuest::Presses(Quest.By, CountOpen(false), Since)) continue;
		if (Open.ContainsByPredicate([Id](const TSharedPtr<FQRErrand>& Each) { return Each && Each->Saved.Id == Id; })) continue;
		const FQRErrandPastSaveData* Was = PastOf(Id);
		const int32 Times = Was ? Was->Times : 0;
		if (!QRQuest::Rested(Quest, Times, Was ? float(Now - Was->EndedHour) : 0.0f)) continue;
		List.Add(FCandidate{ I, QRQuest::Rank(Quest, Times, unsigned(FMath::RandRange(0, 29))) });
	}
	List.Sort([](const FCandidate& A, const FCandidate& B) { return A.Rank > B.Rank; });
	for (const FCandidate& Each : List)
	{
		const QRQuest::Quest& Quest = QRQuest::Table[Each.Row];
		if (*Quest.Needs && !QRMissionMeasure::Holds(Colony, Quest.Needs)) continue;
		const TSharedRef<FQRErrand> Mine = MakeShared<FQRErrand>();
		if (!Stage(Quest, *Mine)) continue;
		Begin(Mine);
		return;
	}
}

bool UQRMissionQuests::Stage(const QRQuest::Quest& Quest, FQRErrand& E)
{
	using namespace QRQuestStart;
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	FVector Home;
	if (!Mode || !World || !Mode->GetColonyAnchor(Home)) return false;
	const std::string_view Id(Quest.Id);
	FQRErrandSaveData& S = E.Saved;
	S = FQRErrandSaveData();
	S.Id = FName(ANSI_TO_TCHAR(Quest.Id));
	const double Now = Mode->GetTotalGameHours();
	const auto Players = QRMissionErrand::Players(World);

	const auto Someone = [&](auto&& Weight) -> bool
	{
		AQRNPCColonist* Who = Pick(World, [&](const AQRNPCColonist& Person) -> float
			{ return IsBusy(Person.DisplayName.ToString()) ? 0.0f : float(Weight(Person)); });
		if (!Who) return false;
		E.Subject = Who;
		S.Subject = Who->DisplayName.ToString();
		return true;
	};
	// One of the first few that fit and have not had this quest.
	const auto Somewhere = [&](const TArray<FPlace>& From, int32 FirstFew, auto&& Fits) -> bool
	{
		TArray<const FPlace*> Good;
		for (const FPlace& Each : From)
			if (Good.Num() < FirstFew && !Taken(S.Id, Each.At) && Fits(Each)) Good.Add(&Each);
		if (Good.IsEmpty()) return false;
		const FPlace& Mine = *Good[FMath::RandRange(0, Good.Num() - 1)];
		S.Place = Mine.At;
		S.PlaceName = QRMissionErrand::The(Mine.Name);
		S.Number = int32(Mine.Kind);
		E.Thing = Mine.Actor;
		return true;
	};
	const auto With = [&](AQRFactionCamp* Camp)
	{
		E.Camp = Camp;
		S.CampId = Camp && Camp->Sim ? Camp->Sim->CampId : NAME_None;
		return Camp != nullptr;
	};
	const auto Any = [](const FPlace&) { return true; };
	const auto Unknown = [&](const FPlace& Each) { return !QRMissionErrand::OnAnyMap(World, Each.Kind, Each.At); };

	bool bReady = false;
	if (Id == "SQ_SURV_001" || Id == "SQ_SURV_002" || Id == "SQ_SURV_003")
	{
		S.What = ANSI_TO_TCHAR(QRQuest::Keepsakes[FMath::RandRange(0, int32(UE_ARRAY_COUNT(QRQuest::Keepsakes)) - 1)]);
		bReady = Someone([&](const AQRNPCColonist& Person) -> float
			{
				// People who build and repair miss their own tools most.
				if (Id == "SQ_SURV_002") return Person.Career.Specialty == EQRNPCRole::Unassigned ? 0.0f
					: Person.Career.Specialty == EQRNPCRole::Engineer ? 3.0f : Person.Career.Specialty == EQRNPCRole::Builder ? 2.0f : 1.0f;
				// Somebody who is low. Whoever has been helped before is not first in line.
				const float Low = (Id == "SQ_SURV_001" ? QRQuest::LowMood : 105.0f) - Person.CurrentMood();
				return Low - 4.0f * Kept.Lifts.FindRef(Person.DisplayName.ToString());
			}) && Somewhere(Places(World, Home, 100.0, 4000.0, Wrecks), 4, Any);
	}
	else if (Id == "SQ_SURV_004")
	{
		// A head keeps to the office and cannot be asked along.
		bReady = Someone([](const AQRNPCColonist& Person) { return Person.Leads() ? 0.0f : Person.Career.ShakenHours; });
	}
	else if (Id == "SQ_SURV_005")
	{
		bReady = Someone([](const AQRNPCColonist& Person)
			{
				const bool bMisplaced = !Person.Leads() && Person.Career.Specialty != EQRNPCRole::Unassigned && Person.Career.Specialty != EQRNPCRole::Leader
					&& Person.ColonistRole != EQRNPCRole::Unassigned && Person.ColonistRole != EQRNPCRole::Leader && Person.ColonistRole != Person.Career.Specialty;
				return bMisplaced ? 1.0f : 0.0f;
			});
		if (bReady)
		{
			S.What = Trade(E.Subject->Career.Specialty);
			S.Number = int32(E.Subject->ColonistRole);
		}
	}
	else if (Id == "SQ_WORLD_001")
	{
		bReady = Somewhere(Places(World, Home, 250.0, 3500.0, Wrecks), 4, Unknown);
		unsigned Dangers = 0;
		for (TActorIterator<AQRWreckHatch> It(World); bReady && It; ++It)
			if (It->GetOwner() == E.Thing.Get()) Dangers |= RoomTags(**It) & QRWreck::Dangers;
		S.Number = Dangers ? 1 : 0;
		S.What = DangerWords(Dangers);
	}
	else if (Id == "SQ_WORLD_002")
	{
		const float Day = Mode->GetDayProgress();
		const UQRWeatherComponent* Sky = QRSky::Over(this);
		bReady = Day > 0.54f && Day < 0.95f && !(Sky && Sky->HasActiveEvent()) && Somewhere(Places(World, Home, 300.0, 7500.0, Posts), 3,
			[&](const FPlace& Each) { const AQRCapitalOutpost* Post = CastChecked<AQRCapitalOutpost>(Each.Actor); return !Post->bIsDestroyed && !Post->bEmpty && Unknown(Each); });
		if (bReady) With(TalkingCamp(World, Home, 20000.0));
	}
	else if (Id == "SQ_WORLD_003")
	{
		bReady = Somewhere(Places(World, Home, 100.0, 4000.0, Caves), 3, Unknown);
	}
	else if (Id == "SQ_WORLD_004")
	{
		for (const AQRCharacter* Person : Players)
			bReady = bReady || Somewhere(Places(World, Person->GetActorLocation(), 0.0, 60.0, Vents), 1, Any);
	}
	else if (Id == "SQ_WORLD_005")
	{
		bReady = Now - StormEndedAt < 3.0 && OpenGround(World, Home, 250.0, 500.0, S.Place);
		S.PlaceName = TEXT("the drift");
	}
	else if (Id == "SQ_MORAL_001")
	{
		for (TActorIterator<AQRFactionCamp> It(World); It && !bReady; ++It)
			bReady = It->Sim && It->HasMet() && !It->HasFallen() && !It->MayRaidColony() && QRCamp::Talks(It->Kind())
				&& It->Sim->StoredDays(QRCamp::Medicine) < QRCamp::ShortDays && With(*It);
		if (bReady) S.Place = E.Camp->GetActorLocation();
	}
	else if (Id == "SQ_MORAL_002")
	{
		bReady = Mode->GetDayProgress() < 0.42f && Somewhere(Places(World, Home, 200.0, 6000.0, Wrecks | Caves | Vents | Landmarks), 4, Unknown);
		if (bReady) With(TalkingCamp(World, Home, 6000.0));
	}
	else if (Id == "SQ_MORAL_003")
	{
		// The one who is worst off, and something that can really be broken.
		bReady = Someone([](const AQRNPCColonist& Person) { return Person.Leads() ? 0.0f : FMath::Max(0.0f, 45.0f - Person.CurrentMood()); });
		TArray<AActor*> Things;
		for (TActorIterator<AQRFramePiece> It(World); bReady && It; ++It)
			if (It->Breakable() && !It->Unfinished() && It->Integrity() > 0.6f && FVector::Dist2D(It->GetActorLocation(), Home) < 7000.0) Things.Add(*It);
		if (const UQRPowerGridSubsystem* Grid = bReady ? UQRPowerGridSubsystem::Get(World) : nullptr)
			for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
				if (AQRPowerPiece* Piece = Entry.Get(); Piece && Piece->GetKind() == QRPower::Kind::Generator && Piece->GetFuel() > 0.0f
					&& FVector::Dist2D(Piece->GetActorLocation(), Home) < 7000.0) { Things.Add(Piece); Things.Add(Piece); }
		bReady = bReady && !Things.IsEmpty();
		if (bReady)
		{
			AActor* Mine = Things[FMath::RandRange(0, Things.Num() - 1)];
			E.Thing = Mine;
			S.Place = Mine->GetActorLocation();
			if (const AQRFramePiece* Wall = Cast<AQRFramePiece>(Mine)) S.What = Wall->IsGate() ? TEXT("gate") : Wall->IsDoor() ? TEXT("door") : TEXT("wall");
			else S.What = TEXT("generator");
			S.PlaceName = TEXT("the ") + S.What;
		}
	}
	else if (Id == "SQ_MORAL_004")
	{
		double Nearest = 20000.0;
		for (TActorIterator<AQRFarmPlotActor> It(World); It; ++It)
		{
			const double Cm = FVector::Dist2D(It->GetActorLocation(), Home);
			if (It->BaseState != EQREarthCropBaseState::Mutated || Cm >= Nearest) continue;
			Nearest = Cm;
			S.Place = It->GetActorLocation();
			bReady = true;
		}
		S.PlaceName = TEXT("the turned bed");
	}
	else if (Id == "SQ_MORAL_005")
	{
		bReady = true;
		S.Number = FMath::Max(1, FMath::RoundToInt32(Mode->GetColonyFoodDays()));
		With(TalkingCamp(World, Home, 6000.0));
	}
	else if (Id == "SQ_FAUNA_001")
	{
		AQRWildlifeBase* Beast = Runaway.Get();
		const UQRMountHusbandryComponent* Care = Beast ? Beast->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		FVector Far = FVector::ZeroVector;
		bReady = Care && Care->bIsTamed && !Care->bPenned && !Care->Leader && !Care->CurrentRider && !Beast->IsDead() && Now - LooseSince < QRQuest::LooseHours
			&& Cast<AQRWildlifeAIController>(Beast->GetController()) && OpenGround(World, Home, 200.0, 340.0, Far);
		if (bReady)
		{
			E.Animal = Beast;
			S.Place = S.Where = Far;
			S.What = Care->MountName.IsEmpty() ? TEXT("the ") + Beast->SpeciesDisplayName.ToString() : Care->MountName;
		}
	}
	else if (Id == "SQ_FAUNA_002")
	{
		bReady = Somewhere(Places(World, Home, 150.0, 3500.0, Caves | Vents), 3, Any);
	}
	else if (Id == "SQ_FAUNA_003")
	{
		FVector Towards = Home + FMath::VRand() * 100000.0;
		S.What = Reason(World, Home, Towards);
		const FVector Way = (Towards - Home).GetSafeNormal2D();
		bReady = !S.What.IsEmpty() && OpenGround(World, Home + Way * 27000.0, 0.0, 90.0, S.Place);
		S.PlaceName = TEXT("the last tracks");
	}
	else if (Id == "SQ_FAUNA_004")
	{
		const UQRPredatorDirector* Hunters = UQRPredatorDirector::Get(World);
		QRMissionMeasure::FColony Colony;
		const QRDirective::List Spoiled = QRDirective::ParseList("SpoiledFood >= 1", " and ", false);
		bReady = Hunters && Hunters->GetPressure() >= QRQuest::CarrionPressure && QRMissionMeasure::FromCamp(this, Colony) && Spoiled.bValid;
		if (bReady) S.Number = FMath::Max(0, QRMissionMeasure::Read(Colony, Spoiled.Items[0]));
	}
	else if (Id == "SQ_FAUNA_005")
	{
		bReady = OpenGround(World, Home, 180.0, 380.0, S.Place);
		S.Where = S.Place;
		S.PlaceName = TEXT("the Dray");
		S.What = TEXT("the Dray");
	}
	else if (Id == "SQ_POI_001" || Id == "SQ_POI_002")
	{
		const bool bAir = Id == "SQ_POI_002";
		for (const AQRCharacter* Person : Players)
			for (TActorIterator<AQRWreckHatch> It(World); It && !bReady; ++It)
			{
				if (It->IsCleared() || FVector::Dist(It->GetActorLocation(), Person->GetActorLocation()) > (bAir ? 1500.0 : 1200.0) || Taken(S.Id, It->GetActorLocation())) continue;
				const unsigned Mine = RoomTags(**It);
				const FString Tool = QRQuestStart::Lacks(**It, *Person);
				if (!Mine || (bAir ? !(Mine & QRWreck::TagAir) || Person->WearsRespirator() : Tool.IsEmpty())) continue;
				S.What = Tool;
				S.Place = It->GetActorLocation();
				S.PlaceName = QRMissionErrand::The(ANSI_TO_TCHAR(QRWreck::Rooms[It->GetRoom()].Name));
				E.Thing = *It;
				bReady = true;
			}
	}
	else if (Id == "SQ_POI_003")
	{
		for (const AQRCharacter* Person : Players)
			bReady = bReady || Somewhere(Places(World, Person->GetActorLocation(), 0.0, 60.0, Wrecks), 1,
				[&](const FPlace& Each) { return QRQuest::HasPods(unsigned(PlaceKey(S.Id, Each.At))); });
	}
	else if (Id == "SQ_POI_004")
	{
		for (const AQRCharacter* Person : Players)
		{
			if (bReady || !Somewhere(Places(World, Person->GetActorLocation(), 80.0, 220.0, Wrecks), 1, Unknown)) continue;
			AQRFactionCamp* Thieves = nullptr;
			double Nearest = 900000.0;
			for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
			{
				const double Cm = FVector::Dist2D(It->GetActorLocation(), S.Place);
				const bool bTakes = It->Kind() == QRCamp::Kind::Scavengers || It->Kind() == QRCamp::Kind::Splinter;
				if (Cm < Nearest && bTakes && It->Sim && !It->HasFallen()) { Nearest = Cm; Thieves = *It; }
			}
			// What lies loose at that wreck really goes to them, and can be
			// bought back at their shelf.
			TArray<AQRWorldItem*> Loose;
			for (TActorIterator<AQRWorldItem> It(World); Thieves && It; ++It)
				if (It->GetOwner() == E.Thing.Get()) Loose.Add(*It);
			// Nobody in camp to talk it over with: leave it all where it lies.
			if (Loose.Num() < 2 || !SomebodyElse(FString())) continue;
			UQRInventoryComponent* Sack = NewObject<UQRInventoryComponent>(Thieves);
			Sack->MaxSlots = Sack->BaseSlots = 40;
			Sack->InventoryGridW = Sack->InventoryGridH = 24;
			Sack->MaxCarryWeightKg = Sack->BaseCarryWeightKg = 1000.0f;
			Sack->MaxVolumeLiters = Sack->BaseVolumeLiters = 10000.0f;
			Sack->PrimaryComponentTick.bCanEverTick = false;
			Sack->RegisterComponent();
			for (AQRWorldItem* Each : Loose)
			{
				const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(Each->ItemId);
				int32 Left = Each->Quantity;
				if (Def) Sack->TryAddByDefinition(Def, Each->Quantity, Left);
				if (Left > 0) Each->Quantity = Left;
				else Each->Destroy();
			}
			Thieves->TakeIn(*Sack);
			Sack->DestroyComponent();
			bReady = With(Thieves);
		}
	}
	else if (Id == "SQ_POI_005")
	{
		TArray<FPlace> Empty = Places(World, Home, 0.0, 9000.0, Posts);
		Empty.RemoveAll([](const FPlace& Each) { return !CastChecked<AQRCapitalOutpost>(Each.Actor)->bIsDestroyed; });
		for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
			if (It->HasFallen() && FVector::Dist2D(It->GetActorLocation(), Home) < 900000.0)
			{
				FPlace& New = Empty.AddDefaulted_GetRef();
				New.Actor = *It;
				New.At = It->GetActorLocation();
				New.Name = It->Title();
			}
		bReady = Somewhere(Empty, 4, Any);
	}
	if (!bReady) return false;

	if (TellsInCamp(Quest))
	{
		AQRNPCColonist* Who = SomebodyElse(S.Subject, TellerOf(Id));
		if (!Who) return false;
		E.Teller = Who;
		S.Teller = Who->DisplayName.ToString();
	}
	// Only now, when nothing can stop it any more, is anything really broken,
	// and only now does the runaway leave the ground round its pen.
	if (Id == "SQ_FAUNA_001")
	{
		AQRWildlifeAIController* Will = CastChecked<AQRWildlifeAIController>(E.Animal->GetController());
		Will->MoveHome(S.Place);
		Will->WalkTo(S.Place);
	}
	else if (Id == "SQ_MORAL_003")
	{
		if (AQRFramePiece* Wall = Cast<AQRFramePiece>(E.Thing.Get())) Wall->RestoreWall(1.0f, 0.2f, 0.0f);
		else if (AQRPowerPiece* Piece = Cast<AQRPowerPiece>(E.Thing.Get()))
		{
			S.Number = FMath::RoundToInt32(Piece->GetFuel());
			Piece->SetFuel(0.0f);
		}
	}
	return true;
}

// ── For play tests ───────────────────────────────────────────

FString UQRMissionQuests::ForceBegin(FName Id)
{
	const int32 Row = QRTask::RowOf(TCHAR_TO_UTF8(*Id.ToString()));
	if (Row < 0) return TEXT("There is no side quest, task or contract of that name.");
	const QRQuest::Quest& Quest = *QRTask::RowAt(Row);
	if (!QRQuest::Ready(Quest)) return UTF8_TO_TCHAR(Quest.Missing);
	if (Open.ContainsByPredicate([Id](const TSharedPtr<FQRErrand>& Each) { return Each && Each->Saved.Id == Id; })) return TEXT("It is running already.");
	QRMissionMeasure::FColony Colony;
	if (!QRMissionMeasure::FromCamp(this, Colony)) return TEXT("There is no camp yet.");
	if (*Quest.Needs && !QRMissionMeasure::Holds(Colony, Quest.Needs)) return FString::Printf(TEXT("The camp does not meet: %s"), UTF8_TO_TCHAR(Quest.Needs));
	const TSharedRef<FQRErrand> Mine = MakeShared<FQRErrand>();
	bForced = true;
	const bool bThere = QRTask::IsTask(Row) ? Lacks(QRTask::Table[Row - QRQuest::Count], *Mine) > 0.0f
		: Row >= QRTask::FirstContract ? StageContract(QRContract::Table[Row - QRTask::FirstContract], *Mine) : Stage(Quest, *Mine);
	bForced = false;
	if (!bThere)
		return Row >= QRTask::FirstContract ? TEXT("There is no such camp here, or what it speaks of is missing (a wreck, a site, a post, a food).")
			: TEXT("Its person, place or event is not there right now.");
	Begin(Mine);
	return TEXT("It has begun.");
}

FString UQRMissionQuests::Describe() const
{
	const AQRGameMode* Mode = Game();
	QRMissionMeasure::FColony Colony;
	if (!Mode || !QRMissionMeasure::FromCamp(this, Colony)) return TEXT("There is no camp yet.");
	const double Now = Mode->GetTotalGameHours();
	FString Out = FString::Printf(TEXT("%d of %d open, the last one began %.1f hours ago"), CountOpen(false), QRQuest::MaxOpen, Now - Kept.LastBeganHour);
	for (int32 I = 0; I < QRQuest::Count; ++I)
	{
		const QRQuest::Quest& Quest = QRQuest::Table[I];
		const FName Id(ANSI_TO_TCHAR(Quest.Id));
		const TSharedPtr<FQRErrand>* Mine = Open.FindByPredicate([Id](const TSharedPtr<FQRErrand>& Each) { return Each && Each->Saved.Id == Id; });
		const FQRErrandPastSaveData* Was = PastOf(Id);
		FString State;
		if (Mine) State = FString::Printf(TEXT("OPEN  %s"), *LineOf(**Mine));
		else if (!QRQuest::Ready(Quest)) State = TEXT("left out");
		else if (!QRQuest::Rested(Quest, Was ? Was->Times : 0, Was ? float(Now - Was->EndedHour) : 0.0f)) State = TEXT("resting");
		else if (*Quest.Needs && !QRMissionMeasure::Holds(Colony, Quest.Needs)) State = FString::Printf(TEXT("waits for: %s"), UTF8_TO_TCHAR(Quest.Needs));
		else if (int32(Quest.Of) == Kept.LastSort) State = TEXT("not twice of one sort in a row");
		else State = TEXT("waits for its person, place or event");
		Out += FString::Printf(TEXT("\n%s \"%s\" x%d  %s"), *Id.ToString(), UTF8_TO_TCHAR(Quest.Name), Was ? Was->Times : 0, *State);
	}
	return Out;
}
