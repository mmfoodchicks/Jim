#include "QRLegacyDirector.h"
#include "QRBuildPieceActor.h"
#include "QRCampFood.h"
#include "QRCampLife.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRCivilianReactionComponent.h"
#include "QRCodexSubsystem.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRCraftingBench.h"
#include "QRDefenceDirector.h"
#include "QRDepotActor.h"
#include "QRFactionCamp.h"
#include "QRFactionComponent.h"
#include "QRFarmPlotActor.h"
#include "QRFoodStore.h"
#include "QRFieldShelter.h"
#include "QRFramePiece.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRLegacyRules.h"
#include "QRMapRules.h"
#include "QRMissionDirector.h"
#include "QRMissionErrand.h"
#include "QRNeighbourDirector.h"
#include "QRNPCColonist.h"
#include "QRRemnantSite.h"
#include "QRResearchComponent.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRStoryDirector.h"
#include "QRWorkdayRules.h"
#include "QRWorldEdge.h"
#include "QRWorldGenSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace QRLegacyWork
{
	constexpr double LookEvery = 5.0;      // real seconds between two looks at the crew
	constexpr float  CatchUpHours = 1.0f;  // so much of a jump of the clock is looked at at once
	constexpr int32  NamesKept = 40;
	constexpr double ApartFromPlacesCm = 30000.0;   // wrecks, Remnant sites and the like
	constexpr double ApartFromPlayersCm = 15000.0;  // no camp grows up before somebody's eyes
	constexpr double CloseM = 450.0;       // when there is no ground further out
	constexpr int32  GroundTries = 60;
	constexpr double LevelCm = 160.0;      // the camp's ground may rise or fall so much, eight metres out

	static FString Wide(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	static std::string Narrow(const FString& Text) { return std::string(TCHAR_TO_UTF8(*Text)); }

	static std::string List(const TArray<FString>& Names, int32 Most = 8)
	{
		std::vector<std::string> Out;
		for (const FString& Name : Names) Out.push_back(Narrow(Name));
		return QRLegacy::List(Out, static_cast<size_t>(Most));
	}

	static bool GoesAlong(const AQRNPCColonist& Person)
	{
		return Person.GaveNotice() && Person.Career.LeaveWith > 0;
	}

	// The ones who mean to go together, whoever speaks for them first.
	static TArray<AQRNPCColonist*> GroupOf(const TArray<AQRNPCColonist*>& People, const FString& Speaker)
	{
		TArray<AQRNPCColonist*> Out = People.FilterByPredicate([](const AQRNPCColonist* It) { return GoesAlong(*It); });
		Out.StableSort([&Speaker](const AQRNPCColonist& A, const AQRNPCColonist& B)
		{
			const bool bA = A.DisplayName.ToString() == Speaker, bB = B.DisplayName.ToString() == Speaker;
			return bA != bB ? bA : A.CurrentMood() < B.CurrentMood();
		});
		return Out;
	}
	static TArray<FString> NamesOf(const TArray<AQRNPCColonist*>& People)
	{
		TArray<FString> Out;
		for (const AQRNPCColonist* It : People) Out.Add(It->DisplayName.ToString());
		return Out;
	}

	static void Unpack(AQRNPCColonist& Person, double StayUntil)
	{
		FQRColonistCareer& Job = Person.Career;
		Job.LeaveAtHour = 0.0;
		Job.LeaveCause = 0;
		Job.LeaveWith = 0;
		Job.StayUntilHour = FMath::Max(Job.StayUntilHour, StayUntil);
	}

	// Somebody as they leave: who they are and what they can do, and nothing
	// of what they had in the camp.
	static FQRNPCSaveData Remember(const AQRNPCColonist& Person)
	{
		FQRNPCSaveData Out;
		Out.DisplayName = Person.DisplayName;
		FQRSaveSnapshot::CaptureCareer(Person.ColonistRole, Person.Career, Out);
		FQRSaveSnapshot::CaptureAppearance(Person.Appearance.Preset, Person.Appearance.Seed, Person.Appearance.BodyType, Out);
		Out.Rapport      = Person.Rapport;
		Out.SurvivorNeed = static_cast<uint8>(Person.Need);
		Out.bNeedMet     = Person.bNeedMet;
		FQRColonistCareer& Job = Out.Career;
		Job.Office.Invalidate();
		Job.Bunk.Invalidate();
		Job.School.Invalidate();
		Job.InstructorOffice.Invalidate();
		Job.Duty = EQRLeaderDuty::Office;
		Job.TrainingSlot = INDEX_NONE;
		Job.TrainingHours = 0.0f;
		Job.Tiredness = 0.0f;
		Job.bSpent = false;
		Job.BlockedHours = 0.0f;
		Job.Bottleneck = NAME_None;
		Job.LastMishap.Reset();
		Job.MishapHour = -1.0f;
		Job.HuntBackHour = 0.0;
		Job.HuntHours = 0.0f;
		Job.LeaveAtHour = 0.0;
		Job.StayUntilHour = 0.0;
		Job.LeaveCause = 0;
		Job.AskedDay = -1;
		Job.LeaveWith = 0;
		Job.Runs = 0;
		Job.RunHour = 0.0;
		Job.bJobFixed = false;
		return Out;
	}

	static QRMorale::FRuns ReadRuns(const FQRColonistCareer& Job) { return QRMorale::FRuns{ Job.Runs, Job.RunHour }; }
	static void WriteRuns(FQRColonistCareer& Job, const QRMorale::FRuns& Runs)
	{
		Job.Runs = static_cast<uint8>(FMath::Clamp(Runs.Count, 0, 255));
		Job.RunHour = Runs.At;
	}

	// Person-days of food in the colony's stores.
	static float Meals(const UWorld* World, float RationsADay)
	{
		int32 Rations = 0;
		for (TActorIterator<AQRDepotActor> It(World); It; ++It)
		{
			const AQRFoodStore* Kept = Cast<AQRFoodStore>(*It);
			if (!It->Storage || (Kept && Kept->IsVault())) continue;
			for (const auto& Item : It->Storage->Items)
			{
				if (!Item || !Item->IsValid() || Item->Definition->Category != EQRItemCategory::Food || !QRCampFood::Usable(Item->SpoilProgress)) continue;
				const FQRFoodStats& Food = Item->Definition->FoodStats;
				Rations += Item->Quantity * QRWorkday::Rations(Food.CaloriesRaw, Food.CaloriesCooked);
			}
		}
		return RationsADay > 0.0f ? Rations / RationsADay : 0.0f;
	}
}


UQRLegacyDirector::UQRLegacyDirector()
{
	PrimaryComponentTick.bCanEverTick = false;
}


UQRLegacyDirector* UQRLegacyDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRLegacyDirector* Found = Mode->FindComponentByClass<UQRLegacyDirector>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRLegacyDirector>(Mode, TEXT("LegacyDirector"));
		Found->RegisterComponent();
	}
	return Found;
}


AQRGameMode* UQRLegacyDirector::Game() const
{
	return Cast<AQRGameMode>(GetOwner());
}


void UQRLegacyDirector::TellAll(const FString& Line) const
{
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->MissionDirector) Mode->MissionDirector->TellAll(FText::FromString(Line));
}


TArray<AQRNPCColonist*> UQRLegacyDirector::Crew() const
{
	return UQRColonyActorIndex::Colonists(this).FilterByPredicate([](const AQRNPCColonist* It)
	{
		return It && It->bRecruited && !It->IsColonistDead() && !It->IsLeaving();
	});
}


bool UQRLegacyDirector::IsAtHome(const AQRNPCColonist& Person)
{
	return !Person.IsOnTrip() && !Person.IsHunting() && !Person.IsTraining() && (!Person.Reaction ||
		Person.Reaction->Mode == EQRCivilianMode::Normal || Person.Reaction->Mode == EQRCivilianMode::AlertCalm);
}


AQRFactionCamp* UQRLegacyDirector::CampOf(FName Id) const
{
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->IsOurOwn() && It->Sim && It->Sim->CampId == Id && !It->IsActorBeingDestroyed()) return *It;
	}
	return nullptr;
}


FQRBreakawaySaveData* UQRLegacyDirector::RowOf(FName Id)
{
	return Id.IsNone() ? nullptr : Record.Camps.FindByPredicate([Id](const FQRBreakawaySaveData& Row) { return Row.CampId == Id; });
}


FString UQRLegacyDirector::NameOf(const FQRBreakawaySaveData& Row) const
{
	const AQRFactionCamp* Camp = CampOf(Row.CampId);
	return Camp ? Camp->DisplayName.ToString() : Row.Founder + TEXT("'s camp");
}


void UQRLegacyDirector::Look(double Now, float Hours, UQRNeighbourDirector& Neighbours)
{
	const AQRGameMode* Mode = Game();
	const UWorld* World = GetWorld();
	if (!Mode || !World || Mode->bCreativeMode) return;
	Owed += Hours;
	const double Clock = World->GetTimeSeconds();
	if (Clock < NextLook && Owed < QRLegacyWork::CatchUpHours) return;
	NextLook = Clock + QRLegacyWork::LookEvery;
	const float Passed = Owed;
	Owed = 0.0f;

	NoteTheDead();
	const TArray<AQRNPCColonist*> People = Crew();
	WatchRaids(Now, People);
	TendGroup(Now, Passed, People);
	TendCamps(Now, Passed, Crew(), Neighbours);
	TendLife(Passed, Crew(), Neighbours);
}


void UQRLegacyDirector::NoteTheDead()
{
	const AQRGameMode* Mode = Game();
	const UQRColonyStateComponent* Colony = Mode ? Mode->ColonyState.Get() : nullptr;
	if (!Colony) return;
	for (const FQRSurvivorRecord& Person : Colony->SurvivorRecords)
	{
		if (!Person.bIsAlive && Record.Dead.Num() < QRLegacyWork::NamesKept) Record.Dead.AddUnique(Person.DisplayName.ToString());
	}
}


// ── Raids they ran from ─────────────────────────────────────────

void UQRLegacyDirector::WatchRaids(double Now, const TArray<AQRNPCColonist*>& People)
{
	const UQRDefenceDirector* Defence = UQRDefenceDirector::Get(this);
	if (!Defence) return;
	if (Defence->UnderAttack())
	{
		if (!bRaid)
		{
			bRaid = true;
			Fled.Reset();
			Faced.Reset();
		}
		for (AQRNPCColonist* It : People)
		{
			if (!It->Reaction) continue;
			if (It->Reaction->Mode == EQRCivilianMode::Fight || It->Reaction->Mode == EQRCivilianMode::Hide) Faced.Add(It->GetFName());
			if (It->Reaction->Mode != EQRCivilianMode::Flee || Fled.Contains(It->GetFName())) continue;
			Fled.Add(It->GetFName());
			QRMorale::FRuns Runs = QRLegacyWork::ReadRuns(It->Career);
			if (QRMorale::Ran(Runs, Now)) QRLegacyWork::WriteRuns(It->Career, Runs);
		}
		return;
	}

	// A raid that cost nothing gives everybody heart; one that did cost
	// something at least those who did not run.
	bool bBeaten = false;
	if (Defence->GetReports().Num() > 0)
	{
		const FQRRaidReport& Last = Defence->GetReports()[0];
		const double When = Last.Day * 24.0 + Last.Hour;
		bBeaten = When != Record.RaidSeenHour && !Last.bLoss;
		Record.RaidSeenHour = When;
	}
	for (AQRNPCColonist* It : People)
	{
		QRMorale::FRuns Runs = QRLegacyWork::ReadRuns(It->Career);
		if (Runs.Count <= 0) continue;
		if (bBeaten || (bRaid && Faced.Contains(It->GetFName()) && !Fled.Contains(It->GetFName()))) QRMorale::Stood(Runs);
		QRMorale::Forget(Runs, Now);
		QRLegacyWork::WriteRuns(It->Career, Runs);
	}
	bRaid = false;
}


// ── People who go together ──────────────────────────────────────

void UQRLegacyDirector::TendGroup(double Now, float Hours, const TArray<AQRNPCColonist*>& People)
{
	const AQRGameMode* Mode = Game();
	QRLegacy::FTrouble Trouble{ Record.Cause, Record.Brewing, Record.GoAtHour, Record.QuietUntilHour, Record.Told };
	const uint8 Over = Trouble.Cause;
	const float FoodDays = Mode->GetColonyFoodDays();
	std::vector<QRLegacy::FHead> Heads;
	TArray<FString> Eased;
	for (AQRNPCColonist* It : People)
	{
		QRLegacy::FHead Head;
		Head.Mood   = It->CurrentMood();
		Head.Causes = It->Grievances(FoodDays);
		Head.bFree  = IsAtHome(*It);
		Head.bGoing = QRLegacyWork::GoesAlong(*It);
		if (Head.bGoing && (Trouble.GoAt <= 0.0 || QRLegacy::Eases(Head, Trouble.Cause)))
		{
			QRLegacyWork::Unpack(*It, Now + QRMorale::CuredHours);
			Head.bGoing = false;
			Eased.Add(It->DisplayName.ToString());
		}
		Head.bBound = It->Career.StayUntilHour > Now;
		Heads.push_back(Head);
	}

	const QRLegacy::Step Step = QRLegacy::Look(Trouble, Heads, Now, Hours);
	Record.Cause          = Trouble.Cause;
	Record.Brewing        = Trouble.Brewing;
	Record.GoAtHour       = Trouble.GoAt;
	Record.QuietUntilHour = Trouble.QuietUntil;
	Record.Told           = static_cast<uint8>(FMath::Clamp(Trouble.Told, 0, 255));

	switch (Step)
	{
	case QRLegacy::Step::Stirs:
		TellAll(FString::Printf(TEXT("Some of your people talk about leaving together: %s. %s. That would end the talk."),
			UTF8_TO_TCHAR(QRLegacy::Matter(Trouble.Cause)), UTF8_TO_TCHAR(QRMorale::Remedy(Trouble.Cause))));
		UE_LOG(LogTemp, Log, TEXT("[QRLegacy] people begin to talk at hour %.1f, cause %d"), Now, Trouble.Cause);
		return;

	case QRLegacy::Step::Warns:
	{
		const std::vector<int> Who = QRLegacy::Pick(Heads, Trouble.Cause);
		TArray<FString> Names;
		for (const int I : Who)
		{
			FQRColonistCareer& Job = People[I]->Career;
			Job.LeaveAtHour   = Trouble.GoAt;
			Job.StayUntilHour = 0.0;
			Job.LeaveCause    = Trouble.Cause;
			Job.LeaveWith     = static_cast<uint8>(Who.size());
			Names.Add(People[I]->DisplayName.ToString());
		}
		Record.Asked = 0;
		Record.Speaker = Names.Num() > 0 ? Names[0] : FString();
		TellAll(FString::Printf(TEXT("%s mean to leave together %s: %s. %s, or ask them one by one to stay."), *QRLegacyWork::Wide(QRLegacyWork::List(Names)),
			*QRLegacyWork::Wide(QRLegacy::When(Trouble.GoAt - Now)), UTF8_TO_TCHAR(QRLegacy::Matter(Trouble.Cause)), UTF8_TO_TCHAR(QRMorale::Remedy(Trouble.Cause))));
		UE_LOG(LogTemp, Log, TEXT("[QRLegacy] %d gave notice together at hour %.1f, they go at %.1f, cause %d"), Names.Num(), Now, Trouble.GoAt, Trouble.Cause);
		return;
	}

	case QRLegacy::Step::Goes:
		Depart(Now, Over, People);
		return;

	case QRLegacy::Step::Fades:
		for (AQRNPCColonist* It : People)
		{
			if (QRLegacyWork::GoesAlong(*It)) QRLegacyWork::Unpack(*It, Now + QRMorale::CuredHours);
		}
		Record.Speaker.Reset();
		TellAll(TEXT("Nobody talks about leaving together any more. They have unpacked and stay."));
		UE_LOG(LogTemp, Log, TEXT("[QRLegacy] the group came to nothing at hour %.1f"), Now);
		return;

	default: break;
	}

	if (Record.GoAtHour <= 0.0) return;
	const TArray<AQRNPCColonist*> Group = QRLegacyWork::GroupOf(People, Record.Speaker);
	for (AQRNPCColonist* It : Group)
	{
		It->Career.LeaveWith   = static_cast<uint8>(Group.Num());
		It->Career.LeaveAtHour = Record.GoAtHour;   // it moves on by a day when somebody is out
	}
	if (Eased.Num() > 0)
	{
		TellAll(FString::Printf(TEXT("%s unpacked and will stay. %d still mean to go."), *QRLegacyWork::Wide(QRLegacyWork::List(Eased)), Group.Num()));
	}
	if (Step == QRLegacy::Step::LastCall)
	{
		TellAll(FString::Printf(TEXT("%s will be gone %s. %s, or talk to them."), *QRLegacyWork::Wide(QRLegacyWork::List(QRLegacyWork::NamesOf(Group))),
			*QRLegacyWork::Wide(QRLegacy::When(Record.GoAtHour - Now)), UTF8_TO_TCHAR(QRMorale::Remedy(Record.Cause))));
	}
}


void UQRLegacyDirector::Depart(double Now, uint8 Over, const TArray<AQRNPCColonist*>& People)
{
	AQRGameMode* Mode = Game();
	TArray<AQRNPCColonist*> Group = QRLegacyWork::GroupOf(People, Record.Speaker);
	const int32 Many = QRLegacy::MayStillGo(Group.Num(), People.Num());
	for (int32 I = Many; I < Group.Num(); ++I) QRLegacyWork::Unpack(*Group[I], Now + QRMorale::CuredHours);
	Group.SetNum(FMath::Min(Many, Group.Num()));
	if (Group.IsEmpty()) return;

	const TArray<FString> Names = QRLegacyWork::NamesOf(Group);
	FVector Colony = Group[0]->GetActorLocation();
	Mode->GetColonyAnchor(Colony);
	++Record.Groups;
	Setting = Record.Camps.AddDefaulted();
	{
		FQRBreakawaySaveData& Row = Record.Camps[Setting];
		Row.CampId       = FName(*FString::Printf(TEXT("Camp_Own_%d"), Record.Groups));
		Row.Founder      = Names[0];
		Row.Cause        = Over;
		Row.LeftAtHour   = Now;
		Row.PartingTrust = QRLegacy::PartingTrust(Record.Asked);
		// Below zero: they found no place, and nobody hears of them again.
		Row.StandsIn     = FindGround(Colony, Row.Location) ? QRLegacy::RaisingHours : -1.0f;
		Row.Yaw          = static_cast<float>((Colony - Row.Location).Rotation().Yaw);
		Row.bOver        = Row.StandsIn < 0.0f;
	}
	for (AQRNPCColonist* It : Group)
	{
		It->Career.LeaveCause = Over;
		It->WalkAway();              // comes back here through NoteLeft
	}
	const FQRBreakawaySaveData& Row = Record.Camps[Setting];
	Setting = INDEX_NONE;
	Record.Speaker.Reset();
	for (AQRNPCColonist* It : Crew()) It->Career.StayUntilHour = FMath::Max(It->Career.StayUntilHour, Now + QRLegacy::StayersHours);
	if (Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(QRLegacy::PartingMorale);
	const FString Way = Row.bOver ? FString() : FString::Printf(TEXT(" They went %s."), ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(
		QRMap::EastOf(Row.Location.X) - QRMap::EastOf(Colony.X), QRMap::NorthOf(Row.Location.Y) - QRMap::NorthOf(Colony.Y)))));
	TellAll(FString::Printf(TEXT("%s have left the camp together: %s.%s"), *QRLegacyWork::Wide(QRLegacyWork::List(Names)),
		UTF8_TO_TCHAR(QRLegacy::Matter(Over)), *Way));
	UE_LOG(LogTemp, Log, TEXT("[QRLegacy] %d left together at hour %.1f, camp %s at %s, trust %.0f"), Names.Num(), Now,
		*Row.CampId.ToString(), *Row.Location.ToCompactString(), Row.PartingTrust);
}


bool UQRLegacyDirector::NoteLeft(const AQRNPCColonist& Person, FVector& Way)
{
	if (Record.Gone.Num() < QRLegacyWork::NamesKept) Record.Gone.Add(Person.DisplayName.ToString());
	else ++Record.GoneMore;
	if (!Record.Camps.IsValidIndex(Setting)) return false;
	FQRBreakawaySaveData& Row = Record.Camps[Setting];
	Row.People.Add(QRLegacyWork::Remember(Person));
	if (!Row.bOver) Way = (Row.Location - Person.GetActorLocation()).GetSafeNormal2D();
	return true;
}


FString UQRLegacyDirector::Notice() const
{
	const AQRGameMode* Mode = Game();
	if (!Mode || Record.GoAtHour <= 0.0) return FString();
	const TArray<AQRNPCColonist*> Group = QRLegacyWork::GroupOf(Crew(), Record.Speaker);
	if (Group.IsEmpty()) return FString();
	return FString::Printf(TEXT("%s and %d more will leave together %s\n%s, or ask them one by one to stay (F)"), *Group[0]->DisplayName.ToString(), Group.Num() - 1,
		*QRLegacyWork::Wide(QRLegacy::When(Record.GoAtHour - Mode->GetTotalGameHours())), UTF8_TO_TCHAR(QRMorale::Remedy(Record.Cause)));
}


bool UQRLegacyDirector::SpeakerGoes() const
{
	return Crew().ContainsByPredicate([this](const AQRNPCColonist* It)
	{
		return QRLegacyWork::GoesAlong(*It) && It->DisplayName.ToString() == Record.Speaker;
	});
}


// ── The camps they made ─────────────────────────────────────────

bool UQRLegacyDirector::FindGround(const FVector& Colony, FVector& Out) const
{
	const UQRWorldGenSubsystem* Grid = GetWorld()->GetSubsystem<UQRWorldGenSubsystem>();
	const FVector2D Rings[] = { FVector2D(QRLegacy::CampNearM, QRLegacy::CampFarM), FVector2D(QRLegacyWork::CloseM, QRLegacy::CampNearM) };
	return FreeGround(GetWorld(), Colony, Rings, QRCamp::GroupSeed(Grid ? static_cast<uint32>(Grid->WorldSeed) : 0u, Record.Groups), Out);
}


bool UQRLegacyDirector::FreeGround(UWorld* World, const FVector& Middle, TConstArrayView<FVector2D> Rings, uint32 Seed, FVector& Out)
{
	const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
	const TArray<FQRPOIPlacement> Places = Grid ? Grid->GetPOIs() : TArray<FQRPOIPlacement>();
	FRandomStream Roll(static_cast<int32>(Seed & 0x7fffffffu));
	for (const FVector2D& Ring : Rings)
	{
		for (int32 Try = 0; Try < QRLegacyWork::GroundTries; ++Try)
		{
			const double Far = Roll.FRandRange(static_cast<float>(Ring.X), static_cast<float>(Ring.Y)) * 100.0;
			const FVector Spot = Middle + FRotator(0.0f, Roll.FRandRange(0.0f, 360.0f), 0.0f).Vector() * Far;
			if (QRWorldEdge::Depth(World, Spot) > 0.0) continue;
			bool bFree = true;
			for (TActorIterator<AQRFactionCamp> It(World); It && bFree; ++It)
			{
				bFree = FVector::Dist2D(It->GetActorLocation(), Spot) >= QRLegacy::CampApartM * 100.0;
			}
			for (const FQRPOIPlacement& Place : Places)
			{
				bFree = bFree && FVector::Dist2D(Place.WorldLocation, Spot) >= QRLegacyWork::ApartFromPlacesCm;
			}
			for (const AQRCharacter* Player : QRMissionErrand::Players(World))
			{
				bFree = bFree && FVector::Dist2D(Player->GetActorLocation(), Spot) >= QRLegacyWork::ApartFromPlayersCm;
			}
			FVector At;
			if (!bFree || !QRMissionErrand::Ground(World, Spot, At)) continue;
			for (const FVector2D& Side : { FVector2D(800.0, 0.0), FVector2D(-800.0, 0.0), FVector2D(0.0, 800.0), FVector2D(0.0, -800.0) })
			{
				FVector Edge;
				bFree = bFree && QRMissionErrand::Ground(World, At + FVector(Side.X, Side.Y, 0.0), Edge) && FMath::Abs(Edge.Z - At.Z) <= QRLegacyWork::LevelCm;
			}
			if (!bFree) continue;
			Out = At;
			return true;
		}
	}
	return false;
}


AQRFactionCamp* UQRLegacyDirector::Raise(FQRBreakawaySaveData& Row)
{
	UWorld* World = GetWorld();
	const FTransform Pose(FRotator(0.0f, Row.Yaw, 0.0f), Row.Location);
	AQRFactionCamp* Camp = World->SpawnActorDeferred<AQRFactionCamp>(AQRFactionCamp::StaticClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Camp) return nullptr;
	// They keep house, trade and hunger as the Free Scavengers do.
	Camp->PlacedKind   = static_cast<int32>(QRCamp::Kind::Scavengers);
	Camp->Founder      = Row.Founder;
	Camp->LeftOver     = Row.Cause;
	Camp->PartingTrust = Row.PartingTrust;
	Camp->LeftAtHour   = Row.LeftAtHour;
	if (UQRCampSimComponent* Sim = Camp->Sim)
	{
		const EQRFactionStance Mood = UQRFactionComponent::StanceFor(Row.PartingTrust);
		const bool bGrudge = Mood == EQRFactionStance::Hostile || Mood == EQRFactionStance::AtWar;
		Sim->CampId                 = Row.CampId;
		Sim->PopulationCap          = QRLegacy::CampCap;
		Sim->RaidMilitaryThreshold  = QRLegacy::RaidFrom;
		Sim->RaidCooldownHours      = QRLegacy::RaidEveryHours;
		Sim->State.Population       = Row.People.Num();
		Sim->State.MilitaryStrength = Row.People.Num() / 2;
		Sim->State.Hostility        = bGrudge ? QRLegacy::GrudgeHeat : QRLegacy::CalmHeat;
	}
	Camp->FinishSpawning(Pose);
	return Camp;
}


void UQRLegacyDirector::Restore(const FQRLegacySaveData& Saved)
{
	Record     = Saved;
	Setting    = INDEX_NONE;
	NextLook   = 0.0;
	Owed       = 0.0f;
	bRaid      = false;
	bSeenEmpty = false;
	Fled.Reset();
	Faced.Reset();
	const AQRGameMode* Mode = Game();
	if (!Mode || !GetWorld()) return;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->IsOurOwn()) It->Destroy();
	}
	// One that nobody lives in any more stands too: its own numbers say so.
	for (FQRBreakawaySaveData& Row : Record.Camps)
	{
		if (Row.StandsIn == 0.0f) Raise(Row);
	}
}


void UQRLegacyDirector::TendCamps(double Now, float Hours, const TArray<AQRNPCColonist*>& People, UQRNeighbourDirector& Neighbours)
{
	const AQRGameMode* Mode = Game();
	if (Record.Camps.IsEmpty()) return;
	FVector Colony = FVector::ZeroVector;
	Mode->GetColonyAnchor(Colony);

	// What they hear about us out there.
	QRLegacy::FHome Home;
	Home.FoodDays = Mode->GetColonyFoodDays();
	if (const UQRCampLife* Life = UQRCampLife::Get(this)) Home.WaterDays = float(Life->WaterDays());
	Home.Disorder = Mode->ColonyState ? Mode->ColonyState->LeadershipInstabilityScore : 0.0f;
	float Mood = 0.0f;
	for (const AQRNPCColonist* It : People)
	{
		const uint8 Causes = It->Grievances(Home.FoodDays);
		++Home.Crew;
		Mood         += It->CurrentMood();
		Home.Hurt    += (Causes & QRMorale::Hurt)  ? 1 : 0;
		Home.Worn    += (Causes & QRMorale::Worn)  ? 1 : 0;
		Home.NoBed   += (Causes & QRMorale::NoBed) ? 1 : 0;
		Home.Running += (Causes & QRMorale::Raids) ? 1 : 0;
		Home.Astray  += (Causes & QRMorale::Beliefs) ? 1 : 0;
	}
	Home.Mood = Home.Crew > 0 ? Mood / Home.Crew : 0.0f;

	for (FQRBreakawaySaveData& Row : Record.Camps)
	{
		if (Row.bOver) continue;
		if (Row.StandsIn > 0.0f)
		{
			Row.StandsIn = FMath::Max(0.0f, Row.StandsIn - Hours);
			if (Row.StandsIn > 0.0f) continue;
			const AQRFactionCamp* New = Raise(Row);
			if (!New)
			{
				Row.StandsIn = 1.0f;
				continue;
			}
			QRMissionErrand::Draw(GetWorld(), QRMap::EMark::Camp, Row.Location, New->Title());
			TellAll(FString::Printf(TEXT("Smoke %s. %s and the others have made a camp of their own there."),
				*QRMissionErrand::Direction(Colony, Row.Location), *Row.Founder));
			continue;
		}
		AQRFactionCamp* Camp = CampOf(Row.CampId);
		if (!Camp || !Camp->Sim) continue;
		const bool bAtOurGate = Neighbours.Record.Count > 0 && Neighbours.Record.FromCamp == Row.CampId;
		if (Camp->HasFallen())
		{
			// The last of them come to us, if they still have to (AQRFactionCamp::WantsOut).
			if (bAtOurGate || Camp->WantsOut() == QRCamp::Why::Fallen) continue;
			Row.People.Reset();
			Row.bOver = true;
			continue;
		}
		// Hunger, raids and bad luck take people there as everywhere.
		const int32 Alive = FMath::Max(0, Camp->Sim->State.Population + Camp->Sim->State.HungerLeft);
		if (Row.People.Num() > Alive)
		{
			TArray<FString> Names;
			while (Row.People.Num() > Alive) Names.Add(Row.People.Pop().DisplayName.ToString());
			TellAll(FString::Printf(TEXT("Word comes from %s: %s died."), *Camp->DisplayName.ToString(), *QRLegacyWork::Wide(QRLegacyWork::List(Names))));
		}
		if (Row.People.IsEmpty())
		{
			Row.bOver = true;            // others live there now
			continue;
		}
		if (bAtOurGate) continue;
		const bool bWants = QRLegacy::WantsHome(Row.RightHours, QRLegacy::PutRight(Row.Cause, Home), Hours,
			Now - Row.LeftAtHour, Row.AskAgainHour - Now, Camp->Trust());
		if (bWants && Camp->Sim->State.DeployedMilitary <= 0 && Neighbours.Send(Camp, QRCamp::Why::Home, Row.People, 0))
		{
			Row.RightHours = 0.0f;
		}
	}
}


void UQRLegacyDirector::Dress(const FQRNPCSaveData& Person, FQRNPCAppearance& Look)
{
	FName Preset;
	int32 Seed = 0;
	EQRBodyType Body = EQRBodyType::Masculine;
	if (!FQRSaveSnapshot::ApplyAppearance(Preset, Seed, Body, Person)) return;
	Look.Preset   = Preset;
	Look.Seed     = Seed;
	Look.BodyType = Body;
}


bool UQRLegacyDirector::Resemble(const AQRFactionCamp& Camp, FQRNPCAppearance& Look) const
{
	const FName Id = Camp.Sim ? Camp.Sim->CampId : NAME_None;
	const FQRBreakawaySaveData* Row = Record.Camps.FindByPredicate([Id](const FQRBreakawaySaveData& One) { return One.CampId == Id; });
	if (!Row || Row->People.IsEmpty()) return false;
	Dress(Row->People[0], Look);
	return true;
}


FString UQRLegacyDirector::LostAt(const AQRFactionCamp& Camp)
{
	FQRBreakawaySaveData* Row = RowOf(Camp.Sim ? Camp.Sim->CampId : NAME_None);
	if (!Row || Row->People.IsEmpty()) return FString();
	const FString Who = Row->People[0].DisplayName.ToString();
	Row->People.RemoveAt(0);
	return Who;
}


TArray<FQRNPCSaveData> UQRLegacyDirector::TakeFrom(FName CampId, int32 Many)
{
	TArray<FQRNPCSaveData> Out;
	if (FQRBreakawaySaveData* Row = RowOf(CampId))
	{
		const int32 Count = FMath::Clamp(Many, 0, Row->People.Num());
		// The founder is the last to give up on it.
		for (int32 I = 0; I < Count; ++I) Out.Add(Row->People.Pop());
	}
	return Out;
}


void UQRLegacyDirector::NoteRefused(FName CampId, bool bTold)
{
	const AQRGameMode* Mode = Game();
	FQRBreakawaySaveData* Row = RowOf(CampId);
	if (!Row || !Mode) return;
	++Row->Refused;
	Row->RightHours = 0.0f;
	Row->AskAgainHour = Mode->GetTotalGameHours() + QRLegacy::AskAgainHours;
	if (AQRFactionCamp* Camp = bTold ? CampOf(CampId) : nullptr) Camp->ChangeTrust(QRLegacy::RefusedTrust);
}


void UQRLegacyDirector::NoteHome(FName CampId, const FString& Name)
{
	Record.Gone.RemoveSingle(Name);
	if (FQRBreakawaySaveData* Row = RowOf(CampId))
	{
		Row->People.RemoveAll([&Name](const FQRNPCSaveData& Person) { return Person.DisplayName.ToString() == Name; });
	}
}


void UQRLegacyDirector::NoteDead(FName CampId, const FString& Name)
{
	NoteHome(CampId, Name);
	if (Record.Dead.Num() < QRLegacyWork::NamesKept) Record.Dead.AddUnique(Name);
	AQRFactionCamp* Camp = CampOf(CampId);
	if (Camp && Camp->Sim) Camp->Sim->State.Population = FMath::Max(0, Camp->Sim->State.Population - 1);
}


// ── The end of a colony, and a new beginning ────────────────────

void UQRLegacyDirector::TendLife(float Hours, const TArray<AQRNPCColonist*>& People, UQRNeighbourDirector& Neighbours)
{
	const AQRGameMode* Mode = Game();
	if (People.IsEmpty() && !bSeenEmpty)
	{
		bSeenEmpty = true;
		return;
	}
	bSeenEmpty = People.IsEmpty();
	QRLegacy::FLife Life{ Record.Most, Record.EmptyHours, Record.bOver, Record.EndDay, Record.Ends, Record.LonelyHours };
	const QRLegacy::Turn Turn = QRLegacy::Live(Life, People.Num(), Mode->DayNumber, Hours, Neighbours.Record.Count > 0);
	Record.Most        = Life.Most;
	Record.EmptyHours  = Life.Empty;
	Record.bOver       = Life.bOver;
	Record.EndDay      = Life.EndDay;
	Record.Ends        = Life.Ends;
	Record.LonelyHours = Life.Lonely;

	switch (Turn)
	{
	case QRLegacy::Turn::LastGone:
		TellAll(TEXT("None of your people are left. If nobody lives here for a day, the colony is over."));
		return;

	case QRLegacy::Turn::Ends:
		WritePage();
		if (Mode->ColonyState) Mode->ColonyState->SetEndingPath(EQREndingPath::Collapse);
		TellAll(TEXT("The colony is gone. What remains of it is written in your journal (K). You can go on: somebody may come by, or you may find somebody."));
		UE_LOG(LogTemp, Log, TEXT("[QRLegacy] the colony ended on day %d, %d at its best"), Record.EndDay, Record.Most);
		return;

	case QRLegacy::Turn::SomebodyComes:
	{
		// Those who once left have the first claim. They come unless they are at war with us.
		for (const FQRBreakawaySaveData& Row : Record.Camps)
		{
			const AQRFactionCamp* Camp = Row.bOver || Row.StandsIn != 0.0f || Row.People.IsEmpty() ? nullptr : CampOf(Row.CampId);
			if (!Camp || !Camp->Sim || Camp->HasFallen() || Camp->Stance() == EQRFactionStance::AtWar || Camp->Sim->State.DeployedMilitary > 0) continue;
			if (Neighbours.Send(Camp, QRCamp::Why::Empty, Row.People, 0)) return;
		}
		Neighbours.Send(nullptr, QRCamp::Why::Empty, TArray<FQRNPCSaveData>(), QRCamp::GroupSize(QRCamp::GroupSeed(static_cast<uint32>(Record.EndDay), Record.Ends), 3));
		return;
	}

	case QRLegacy::Turn::BeginsAgain:
	{
		std::vector<std::string> Names;
		for (const AQRNPCColonist* It : People) Names.push_back(QRLegacyWork::Narrow(It->DisplayName.ToString()));
		Record.Page.Add(QRLegacyWork::Wide(QRLegacy::FireAgain(Mode->DayNumber, Names)));
		const UQRStoryDirector* Story = Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr;
		if (Mode->ColonyState) Mode->ColonyState->SetEndingPath(Story ? EQREndingPath(Story->Record.Ending) : EQREndingPath::None);
		TellAll(TEXT("Somebody lives here again. The colony goes on."));
		UE_LOG(LogTemp, Log, TEXT("[QRLegacy] it begins again on day %d with %d"), Mode->DayNumber, People.Num());
		return;
	}

	default: return;
	}
}


void UQRLegacyDirector::WritePage()
{
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	QRLegacy::FRemains Was;
	Was.Day      = Record.EndDay;
	Was.Most     = Record.Most;
	Was.Ends     = Record.Ends;
	Was.GoneMore = Record.GoneMore;
	for (const FString& Name : Record.Dead) Was.Dead.push_back(QRLegacyWork::Narrow(Name));
	for (const FString& Name : Record.Gone) Was.Gone.push_back(QRLegacyWork::Narrow(Name));
	for (const FQRBreakawaySaveData& Row : Record.Camps)
	{
		if (Row.StandsIn != 0.0f) continue;      // no smoke yet, or never
		const AQRFactionCamp* Camp = CampOf(Row.CampId);
		QRLegacy::FRemains::FCamp Told;
		Told.Name     = QRLegacyWork::Narrow(NameOf(Row));
		Told.Cause    = Row.Cause;
		Told.bStands  = Camp && !Camp->HasFallen();
		Told.bEnemies = Camp && (Camp->Stance() == EQRFactionStance::Hostile || Camp->Stance() == EQRFactionStance::AtWar);
		Was.Camps.push_back(Told);
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const AActor* Thing = *It;
		const AQRFramePiece* Frame = Cast<AQRFramePiece>(Thing);
		if (Frame) { if (AQRFramePiece::IsBed(Frame->PlanId())) ++Was.Beds; else if (!Frame->IsTerminal()) ++Was.Walls; }
		else if (Thing->IsA<AQRBuildPieceActor>()) ++Was.Walls;
		else if (Thing->IsA<AQRBedroll>()) ++Was.Beds;
		else if (Thing->IsA<AQRCraftingBench>()) ++Was.Benches;
		else if (Thing->IsA<AQRFarmPlotActor>()) ++Was.Fields;
	}
	Was.Meals = QRLegacyWork::Meals(World, Mode->FoodRationPerColonistPerDay);
	for (TActorIterator<AQRRemnantSite> It(World); It; ++It)
	{
		if (It->GetHold() == QRRemnant::EHold::Claimed) ++Was.Relays;
	}
	if (const UQRCodexSubsystem* Journal = World->GetSubsystem<UQRCodexSubsystem>())
	{
		Was.Species = Journal->GetEntriesByCategory(TEXT("Fauna")).Num() + Journal->GetEntriesByCategory(TEXT("Flora")).Num();
		Was.Places  = Journal->GetEntriesByCategory(TEXT("POI")).Num();
	}
	if (const UQRResearchComponent* Research = Mode->Research.Get())
	{
		for (const FQRTechNodeRuntime& Node : Research->TechNodeStates)
		{
			if (Node.State == EQRTechNodeState::Unlocked) ++Was.Projects;
		}
	}
	float Best = -1000.0f;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
	{
		if (It->IsOurOwn() || It->HasFallen() || !It->OnGoodTerms() || It->Trust() <= Best) continue;
		Best = It->Trust();
		Was.Friends = QRLegacyWork::Narrow(It->Title());
	}
	Record.Page.Reset();
	for (const std::string& Line : QRLegacy::Remains(Was)) Record.Page.Add(QRLegacyWork::Wide(Line));
}


// ── What the players read ───────────────────────────────────────

void UQRLegacyDirector::Publish(FQRLegacyBoard& Out) const
{
	const AQRGameMode* Mode = Game();
	FQRLegacyBoard Fresh;
	if (Mode && !Mode->bCreativeMode)
	{
		const double Now = Mode->GetTotalGameHours();
		const FString Matter = UTF8_TO_TCHAR(QRLegacy::Matter(Record.Cause)), Remedy = UTF8_TO_TCHAR(QRMorale::Remedy(Record.Cause));
		if (Record.GoAtHour > 0.0)
		{
			const TArray<AQRNPCColonist*> Group = QRLegacyWork::GroupOf(Crew(), Record.Speaker);
			if (Group.Num() > 0)
			{
				Fresh.Trouble = FString::Printf(TEXT("%s mean to leave together %s: %s."), *QRLegacyWork::Wide(QRLegacyWork::List(QRLegacyWork::NamesOf(Group))),
					*QRLegacyWork::Wide(QRLegacy::When(Record.GoAtHour - Now)), *Matter);
				Fresh.Ways.Add(Remedy + TEXT(". That settles it for all of them."));
				Fresh.Ways.Add(FString::Printf(TEXT("Ask them to stay, each of them once a day (F). When fewer than %d want to go, nobody does."), QRLegacy::GroupLeast));
				Fresh.Ways.Add(TEXT("Lift the mood. Whoever feels better unpacks."));
			}
		}
		else if (Record.Told > 0)
		{
			Fresh.Trouble = FString::Printf(TEXT("Some of your people talk about leaving together: %s."), *Matter);
			Fresh.Ways.Add(Remedy + TEXT(". That would end the talk."));
		}
		FVector Colony = FVector::ZeroVector;
		Mode->GetColonyAnchor(Colony);
		for (const FQRBreakawaySaveData& Row : Record.Camps)
		{
			if (Row.StandsIn > 0.0f) Fresh.Camps.Add(FString::Printf(TEXT("%s and the others are out there somewhere, %d of them."), *Row.Founder, Row.People.Num()));
			const AQRFactionCamp* Camp = Row.bOver || Row.StandsIn != 0.0f ? nullptr : CampOf(Row.CampId);
			if (!Camp || !Camp->Sim || Camp->HasFallen()) continue;
			const EQRFactionStance How = Camp->Stance();
			const TCHAR* Stand = How == EQRFactionStance::AtWar ? TEXT("at war with you") : How == EQRFactionStance::Hostile ? TEXT("bitter, and they may raid you") :
				How == EQRFactionStance::Neutral ? TEXT("ready to listen") : TEXT("on good terms with you");
			const TCHAR* Ask = How == EQRFactionStance::AtWar || Camp->Trust() < QRLegacy::AskTrust ? TEXT("They would have to trust you again first, and then see") : TEXT("What would bring them home:");
			Fresh.Camps.Add(FString::Printf(TEXT("%s, %s. %d people, %s. %s %s."), *Camp->Title(), *QRMissionErrand::Direction(Colony, Row.Location),
				Camp->Sim->State.Population, Stand, Ask, UTF8_TO_TCHAR(QRLegacy::Wanted(Row.Cause))));
		}
		Fresh.Page   = Record.Page;
		Fresh.EndDay = Record.EndDay;
		Fresh.bOver  = Record.bOver;
	}
	// It replicates when it changes, not because somebody looked.
	if (!(Fresh == Out)) Out = MoveTemp(Fresh);
}


// ── Play tests ──────────────────────────────────────────────────

FString UQRLegacyDirector::Force(const FString& What)
{
	const AQRGameMode* Mode = Game();
	if (!Mode || Mode->bCreativeMode) return TEXT("Only in a survival world, on the host.");
	const double Now = Mode->GetTotalGameHours();
	const TArray<AQRNPCColonist*> People = Crew();
	NextLook = 0.0;
	if (What == TEXT("talk"))
	{
		if (Record.GoAtHour > 0.0) return TEXT("They have said so already.");
		if (QRLegacy::MostToGo(People.Num()) <= 0) return FString::Printf(TEXT("It takes six people in the camp. You have %d."), People.Num());
		// Everybody has lost heart, and they have talked for two days.
		if (UQRColonyStateComponent* Colony = Mode->ColonyState)
		{
			for (FQRSurvivorRecord& Person : Colony->SurvivorRecords) Person.Morale = FMath::Min(Person.Morale, 5.0f);
		}
		for (AQRNPCColonist* It : People) It->Career.StayUntilHour = 0.0;
		Record.QuietUntilHour = 0.0;
		Record.Told    = 1;
		Record.Cause   = 0;
		Record.Brewing = static_cast<float>(QRLegacy::BrewHours);
		return TEXT("They say so in a few seconds.");
	}
	if (What == TEXT("go"))
	{
		if (Record.GoAtHour <= 0.0) return TEXT("Nobody means to go. Try 'talk' first.");
		Record.GoAtHour = Now;
		return TEXT("They go in a few seconds.");
	}
	if (What == TEXT("camp"))
	{
		for (FQRBreakawaySaveData& Row : Record.Camps) if (Row.StandsIn > 0.0f) Row.StandsIn = 0.001f;
		return TEXT("Every camp that was being made stands in a few seconds.");
	}
	if (What == TEXT("home"))
	{
		for (FQRBreakawaySaveData& Row : Record.Camps)
		{
			Row.RightHours   = QRLegacy::RightLeastHours;
			Row.LeftAtHour   = FMath::Min(Row.LeftAtHour, Now - QRLegacy::AwayLeastHours);
			Row.AskAgainHour = 0.0;
			if (AQRFactionCamp* Camp = CampOf(Row.CampId)) Camp->ChangeTrust(FMath::Max(0.0f, QRLegacy::AskTrust + 5.0f - Camp->Trust()));
		}
		return TEXT("They set out if what drove them out is put right. The walk takes four game hours.");
	}
	if (What == TEXT("end"))
	{
		for (AQRNPCColonist* It : People) It->WalkAway();
		Record.Most = FMath::Max(Record.Most, QRLegacy::ColonyLeast);
		Record.EmptyHours = QRLegacy::EmptyLeastHours;
		return TEXT("Everybody walks out. The colony ends in a few seconds.");
	}
	if (What == TEXT("come"))
	{
		Record.LonelyHours = QRLegacy::ComeHours;
		return Record.bOver ? TEXT("Somebody sets out. The walk takes four game hours.") : TEXT("The colony has not ended.");
	}
	FQRLegacyBoard Told;
	Publish(Told);
	return FString::Printf(TEXT("%d people. Trouble: %s | brewing %.1f h, cause %d, quiet until %.1f, now %.1f | camps: %s | most %d, empty %.1f h, over %d, lonely %.1f h"),
		People.Num(), Told.Trouble.IsEmpty() ? TEXT("none") : *Told.Trouble, Record.Brewing, Record.Cause, Record.QuietUntilHour, Now,
		Told.Camps.IsEmpty() ? TEXT("none") : *FString::Join(Told.Camps, TEXT(" / ")), Record.Most, Record.EmptyHours, Record.bOver ? 1 : 0, Record.LonelyHours);
}

namespace QRLegacyWork
{
	static void Command(const TArray<FString>& Args, UWorld* World)
	{
		UQRLegacyDirector* Legacy = UQRLegacyDirector::Get(World);
		const FString Said = Legacy ? Legacy->Force(Args.IsEmpty() ? FString() : Args[0]) : FString(TEXT("Only on the host."));
		UE_LOG(LogTemp, Display, TEXT("[QRLegacy] %s"), *Said);
	}

	static FAutoConsoleCommandWithWorldAndArgs ConsoleCommand(
		TEXT("qr.Breakaway"),
		TEXT("People who leave together, and the end of a colony (host only). Without a word: what goes on. talk: they say that they will go. go: they go now. camp: their camp stands. home: they are ready to come back. end: everybody leaves and the colony ends. come: somebody sets out for the empty camp."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Command));
}
