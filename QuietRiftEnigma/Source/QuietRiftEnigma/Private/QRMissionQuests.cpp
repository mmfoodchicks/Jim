#include "QRMissionQuests.h"
#include "QRCampFood.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRDepotActor.h"
#include "QRFactionCamp.h"
#include "QRFaunaStreamer.h"
#include "QRGameMode.h"
#include "QRInventoryComponent.h"
#include "QRItemDefinition.h"
#include "QRItemInstance.h"
#include "QRMissionDirector.h"
#include "QRMissionErrand.h"
#include "QRMissionTaskRules.h"
#include "QRMissionSpot.h"
#include "QRMissionStranger.h"
#include "QRMountHusbandryComponent.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "QRWildlifeBase.h"
#include "QRWorldClock.h"
#include "QRWorldItem.h"
#include "QRWreckHatch.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include <string>

// The life of a side quest: it begins, its goals are read, somebody answers,
// it ends. What brings one up: QRMissionQuestStarts.cpp. What follows from it:
// QRMissionQuestEffects.cpp.
namespace QRQuestLife
{
	// Seconds somebody may be missing before they count as gone: after a load
	// the colony comes back a little later than the record.
	constexpr int32 Patience = 45;
	// Stores this near to whoever pays open for them.
	constexpr double StoresCm = 8000.0;
	constexpr double HandsCm = 400.0;    // near enough to hand something over
	constexpr double OutThereCm = 22000.0;   // somebody out there is there once a player is this near
	constexpr double DeedCm = 20000.0;   // an animal that dies with a player this near died of them
	static const FName OtherCampsSick(TEXT("SQ_MORAL_001")), PenBreak(TEXT("SQ_FAUNA_001")), Nest(TEXT("SQ_FAUNA_002")), HurtDray(TEXT("SQ_FAUNA_005"));

	static bool IsTame(const AQRWildlifeBase* Beast)
	{
		const UQRMountHusbandryComponent* Care = Beast ? Beast->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		return Care && Care->bIsTamed;
	}

	static bool Gone(const AQRNPCColonist* Person)
	{
		return !Person || Person->IsColonistDead() || !Person->bRecruited || Person->IsLeaving();
	}

	static AQRNPCColonist* Named(const UObject* World, const FString& Name)
	{
		if (Name.IsEmpty()) return nullptr;
		for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
			if (Person->DisplayName.ToString() == Name && !Gone(Person)) return Person;
		return nullptr;
	}

	static bool IsMedicOut(const QRQuest::Way& Way)
	{
		return std::string_view(Way.Effects).find("Return") != std::string_view::npos;
	}

	static bool Matches(const UQRItemInstance* Item, std::string_view Ids)
	{
		if (!Item || !Item->IsValid() || !Item->Definition) return false;
		const FTCHARToUTF8 Id(*Item->Definition->ItemId.ToString());
		if (!QRDirective::Match(Ids, std::string_view(Id.Get(), size_t(Id.Length())))) return false;
		return Item->Definition->Category != EQRItemCategory::Food || QRCampFood::Usable(Item->SpoilProgress);
	}

	// Where the tracker sends people.
	static bool Target(const FQRErrand& E, const char* Goal, const AActor* Holder, FVector& Out)
	{
		const FQRErrandSaveData& S = E.Saved;
		if (S.Step == QRMissionErrand::Choice)
		{
			if (Holder) Out = Holder->GetActorLocation();
			return Holder != nullptr;
		}
		if (QRMissionErrand::Asks(Goal, "Used"))
			for (int32 I = 0; I < S.Spots.Num(); ++I)
				if (!(S.Used & (1 << I))) { Out = S.Spots[I]; return true; }
		const AQRNPCColonist* Person = E.Subject.Get();
		if (QRMissionErrand::Asks(Goal, "Back") && Person) { Out = Person->GetActorLocation(); return true; }
		if (QRMissionErrand::Asks(Goal, "Arrived") && E.Camp.IsValid()) { Out = E.Camp->GetActorLocation(); return true; }
		if (QRMissionErrand::Asks(Goal, "Gate") && E.Camp.IsValid()) { Out = E.Camp->GetActorLocation(); return true; }
		if (QRMissionErrand::Asks(Goal, "Home") && E.Stranger.IsValid()) { Out = E.Stranger->GetActorLocation(); return true; }
		if (E.Animal.IsValid() && (QRMissionErrand::Asks(Goal, "Near") || QRMissionErrand::Asks(Goal, "Dead") || QRMissionErrand::Asks(Goal, "Home"))) { Out = E.Animal->GetActorLocation(); return true; }
		for (const char* Word : { "Near", "Quiet", "Opened", "Mask", "Walls", "StoresNear", "Beds", "LampsNear", "Supplied", "Known", "PartsMissing" })
			if (QRMissionErrand::Asks(Goal, Word)) { Out = S.Place; return true; }
		for (const char* Word : { "Out", "Evenings", "QuietBunk", "CampWork", "Fits", "Learned", "Beside" })
			if (Person && QRMissionErrand::Asks(Goal, Word)) { Out = Person->GetActorLocation(); return true; }
		return false;
	}
}

UQRMissionQuests::UQRMissionQuests()
{
	PrimaryComponentTick.bCanEverTick = false;
}

AQRGameMode* UQRMissionQuests::Game() const
{
	return Cast<AQRGameMode>(GetOwner());
}

UQRMissionQuests* UQRMissionQuests::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	if (UQRMissionQuests* Have = Mode->FindComponentByClass<UQRMissionQuests>()) return Have;
	UQRMissionQuests* Made = NewObject<UQRMissionQuests>(Mode, TEXT("SideQuests"));
	Made->RegisterComponent();
	return Made;
}

const QRQuest::Quest* UQRMissionQuests::RuleOf(const FQRErrand& E) const
{
	return QRTask::RowAt(QRTask::RowOf(TCHAR_TO_UTF8(*E.Saved.Id.ToString())));
}

const QRQuest::Way* UQRMissionQuests::WayOf(const FQRErrand& E) const
{
	const QRQuest::Quest* Rule = RuleOf(E);
	return Rule && E.Saved.Step == QRMissionErrand::Chosen && E.Saved.Way >= 0 && E.Saved.Way < Rule->WayCount ? &Rule->Ways[E.Saved.Way] : nullptr;
}

const char* UQRMissionQuests::GoalOf(const FQRErrand& E) const
{
	if (E.Saved.Step == QRMissionErrand::Choice) return "";
	const QRQuest::Way* Way = WayOf(E);
	const QRQuest::Quest* Rule = RuleOf(E);
	const char* Goal = Way ? Way->Goal : Rule ? Rule->Goal : "";
	if (!QRQuest::Mentions(Goal, "{")) return Goal;
	return QRTask::Put(E.GoalText, Goal, TCHAR_TO_UTF8(*E.Saved.Item.ToString()), E.Saved.Number) ? E.GoalText : "";
}

int32 UQRMissionQuests::PlaceKey(FName Id, const FVector& Place)
{
	return int32(QRQuest::PlaceKey(TCHAR_TO_UTF8(*Id.ToString()), FMath::RoundToInt32(Place.X / 2000.0), FMath::RoundToInt32(Place.Y / 2000.0)));
}

void UQRMissionQuests::Tell(const FString& Line) const
{
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->MissionDirector && !Line.IsEmpty()) Mode->MissionDirector->TellAll(FText::FromString(Line));
}

FString UQRMissionQuests::Fill(const char* Text, const FQRErrand& E) const
{
	if (!Text || !*Text) return FString();
	const FQRErrandSaveData& S = E.Saved;
	FVector Home = FVector::ZeroVector;
	if (const AQRGameMode* Mode = Game()) Mode->GetColonyAnchor(Home);
	const auto Word = [&](const FString& Name) -> FString
	{
		if (Name == TEXT("Name"))  return S.Subject.IsEmpty() ? FString(TEXT("somebody")) : S.Subject;
		if (Name == TEXT("Who"))   return S.Teller.IsEmpty() ? FString(TEXT("somebody")) : S.Teller;
		if (Name == TEXT("Place")) return S.PlaceName;
		if (Name == TEXT("Dir"))
		{
			// Nobody can say to the metre where a place lies they have only heard of.
			const QRQuest::Quest* Rule = RuleOf(E);
			const bool bVague = Rule && QRTask::Rumoured(*Rule) && !QRMissionErrand::Known(GetWorld(), S.Place);
			return bVague ? QRMissionErrand::Roughly(Home, S.Place) : QRMissionErrand::Direction(Home, S.Place);
		}
		if (Name == TEXT("Camp"))  return E.Camp.IsValid() ? E.Camp->Title() : FString(TEXT("the other camp"));
		if (Name == TEXT("What"))  return S.What;
		if (Name == TEXT("For"))   return S.Purpose;
		return FString::FromInt(S.Number);
	};
	const FString In = UTF8_TO_TCHAR(Text);
	FString Out;
	int32 At = 0;
	while (At < In.Len())
	{
		const int32 From = In.Find(TEXT("{"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
		const int32 To = From == INDEX_NONE ? INDEX_NONE : In.Find(TEXT("}"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
		if (To == INDEX_NONE) { Out += In.Mid(At); break; }
		Out += In.Mid(At, From - At);
		FString Piece = Word(In.Mid(From + 1, To - From - 1));
		// A name that begins a sentence begins with a capital.
		const FString Before = Out.TrimEnd();
		const TCHAR Last = Before.IsEmpty() ? TEXT('.') : Before[Before.Len() - 1];
		const bool bQuoted = Last == TEXT('"') && Out.Len() == Before.Len();
		if (!Piece.IsEmpty() && (Last == TEXT('.') || Last == TEXT('?') || Last == TEXT('!') || bQuoted)) Piece[0] = FChar::ToUpper(Piece[0]);
		Out += Piece;
		At = To + 1;
	}
	return Out;
}

// ── A look at everything, once a second ──────────────────────────

void UQRMissionQuests::Look()
{
	const AQRGameMode* Mode = Game();
	const AQRCharacter* Host = Mode ? Mode->GetHostCharacter() : nullptr;
	if (!Mode || Mode->bCreativeMode || !Host || Host->IsHeldForWorldBuild() || Mode->IsWorldBuildActive())
	{
		LastHours = -1.0;
		return;
	}
	const double Now = Mode->GetTotalGameHours();
	const float Hours = LastHours < 0.0 ? 0.0f : float(FMath::Clamp(Now - LastHours, 0.0, 24.0));
	LastHours = Now;
	++Beats;
	KeepMoods(Hours);
	WatchEvents();
	for (int32 I = 0; I < Open.Num(); ++I)
		if (const TSharedPtr<FQRErrand> Mine = Open[I]) Advance(*Mine, Hours, 1.0f);
	Settle();
	if (Beats % 30 == 0) KeepRoads();
	if (Mode->HasStarterObjectives()) return;
	if (Beats % 5 == 0) SeekNew();
	else if (Beats % 15 == 2) SeekTask();
}

void UQRMissionQuests::Settle()
{
	Open.RemoveAll([](const TSharedPtr<FQRErrand>& Each) { return !Each || Each->bOver; });
}

bool UQRMissionQuests::FindAgain(FQRErrand& E, FString& OutWhy)
{
	const QRQuest::Quest* Rule = RuleOf(E);
	UWorld* World = GetWorld();
	FQRErrandSaveData& S = E.Saved;
	if (!Rule || !World) return false;
	const QRQuest::Way* Way = WayOf(E);
	const bool bMedicOut = Way && QRQuestLife::IsMedicOut(*Way);
	const auto Speaks = [&](std::string_view Name)
	{
		return QRQuest::Mentions(Rule->Word, Name) || QRQuest::Mentions(Rule->Ask, Name)
			|| (Way && (QRQuest::Mentions(Way->Line, Name) || QRQuest::Mentions(Way->End, Name)));
	};
	bool bMissing = false;

	// The medic one could send is whoever is a medic when it is decided.
	if (S.Id == QRQuestLife::OtherCampsSick && !bMedicOut)
	{
		AQRNPCColonist* Medic = E.Subject.Get();
		if (QRQuestLife::Gone(Medic) || Medic->ColonistRole != EQRNPCRole::Medic || Medic->IsOnTrip())
		{
			Medic = nullptr;
			for (AQRNPCColonist* Person : UQRColonyActorIndex::Colonists(World))
				if (!Medic && !QRQuestLife::Gone(Person) && Person->ColonistRole == EQRNPCRole::Medic && !Person->IsOnTrip()) Medic = Person;
			E.Subject = Medic;
			S.Subject = Medic ? Medic->DisplayName.ToString() : FString();
			S.What = Medic ? S.Subject : FString(TEXT("our medic"));
		}
	}
	else if (!S.Subject.IsEmpty() && !QRQuest::HasStranger(*Rule))
	{
		if (QRQuestLife::Gone(E.Subject.Get())) E.Subject = QRQuestLife::Named(World, S.Subject);
		if (!E.Subject.IsValid() && (bMedicOut || Speaks("{Name}")))
		{
			bMissing = true;
			OutWhy = Fill("{Name} is not with us any more. That settles it.", E);
		}
	}
	// Whoever stood at the fence is gone without having died.
	if (QRQuest::HasStranger(*Rule) && E.bOut && !E.Stranger.IsValid()) E.bOut = false;
	if (!S.Teller.IsEmpty())
	{
		if (QRQuestLife::Gone(E.Teller.Get())) E.Teller = QRQuestLife::Named(World, S.Teller);
		// Somebody else tells it from now on.
		if (!E.Teller.IsValid() && E.Missed >= QRQuestLife::Patience / 2)
			if (AQRNPCColonist* Other = SomebodyElse(S.Subject))
			{
				E.Teller = Other;
				S.Teller = Other->DisplayName.ToString();
			}
		if (!E.Teller.IsValid())
		{
			bMissing = true;
			OutWhy.Reset();
		}
	}
	if (!S.CampId.IsNone())
	{
		if (!E.Camp.IsValid())
			for (TActorIterator<AQRFactionCamp> It(World); It && !E.Camp.IsValid(); ++It)
				if (It->Sim && It->Sim->CampId == S.CampId) E.Camp = *It;
		if (E.Camp.IsValid() && E.Camp->HasFallen())
		{
			if (Speaks("{Camp}"))
			{
				OutWhy = Fill("{Camp} is no more. What was between us is over.", E);
				return false;
			}
			E.Camp.Reset();          // only one of the answers is closed by that
			S.CampId = NAME_None;
		}
		else if (!E.Camp.IsValid() && Speaks("{Camp}")) { bMissing = true; OutWhy.Reset(); }
	}
	// Tame animals are kept by the save of the mounts and stand where they stood.
	if (S.Id == QRQuestLife::PenBreak && !E.Animal.IsValid() && !E.bAnimalDead)
	{
		for (TActorIterator<AQRWildlifeBase> It(World); It && !E.Animal.IsValid(); ++It)
			if (!It->IsDead() && QRQuestLife::IsTame(*It) && FVector::Dist2D(It->GetActorLocation(), S.Where) < 3000.0) E.Animal = *It;
		if (!E.Animal.IsValid()) { bMissing = true; OutWhy = Fill(Rule->Lapsed, E); }
	}
	if (Rule->Of == QRQuest::Sort::Site && !E.Thing.IsValid() && QRMissionErrand::Asks(GoalOf(E), "Opened"))
	{
		for (TActorIterator<AQRWreckHatch> It(World); It && !E.Thing.IsValid(); ++It)
			if (FVector::DistSquared(It->GetActorLocation(), S.Place) < 2500.0) E.Thing = *It;
		if (!E.Thing.IsValid()) { bMissing = true; OutWhy.Reset(); }
	}
	// Loot is thrown anew after a load.
	if (!E.Thing.IsValid() && QRMissionErrand::Asks(GoalOf(E), "PartsMissing")) E.Thing = KeepWord(E);
	if (QRMissionErrand::Asks(GoalOf(E), "Supplied"))
	{
		if (!E.Thing.IsValid())
			for (AActor* Bench : UQRColonyActorIndex::Benches(World))
				if (Bench && FVector::DistSquared(Bench->GetActorLocation(), S.Place) < 2500.0) E.Thing = Bench;
		if (!E.Thing.IsValid() || QRMissionErrand::Idle(E)) { bMissing = true; OutWhy = Fill("{For} does not wait for {What} any more.", E); }
	}
	E.Missed = bMissing ? E.Missed + 1 : 0;
	return E.Missed < QRQuestLife::Patience;
}

void UQRMissionQuests::Advance(FQRErrand& E, float Hours, float Seconds)
{
	if (E.bOver) return;
	const QRQuest::Quest* Rule = RuleOf(E);
	FString Why;
	if (!Rule || !FindAgain(E, Why))
	{
		Tell(Why);
		E.bOver = true;   // first: only then does Forget send home whoever came with it
		Forget(E);
		return;
	}
	FQRErrandSaveData& S = E.Saved;
	S.Hours += Hours;
	S.StepHours += Hours;
	if (E.Missed > 0) return;
	if (!E.bOut) PutOut(E);
	if (const AQRWildlifeBase* Beast = E.Animal.Get(); Beast && Beast->IsDead()) E.bAnimalDead = true;

	if ((S.Id == QRQuestLife::HurtDray && !E.Animal.IsValid() && !E.bAnimalDead) || (S.Id == QRQuestLife::Nest && !E.bGuard && !E.bAnimalDead)) SpawnAnimal(E);
	if (E.Animal.IsValid()) S.Where = E.Animal->GetActorLocation();

	const char* Goal = GoalOf(E);
	if (E.bAnimalDead && !QRMissionErrand::Asks(Goal, "Dead"))
	{
		// Somebody did not wait for an answer, or a hunter was faster.
		for (int32 I = 0; I < Rule->WayCount; ++I)
		{
			const QRQuest::Way& Killed = Rule->Ways[I];
			if (!QRMissionErrand::Asks(Killed.Goal, "Dead")) continue;
			double Away = 0.0;
			QRMissionErrand::NearestPlayer(GetWorld(), S.Where, Away);
			const bool bOurs = Away < QRQuestLife::DeedCm;
			End(E, bOurs ? Killed.Effects : Rule->LapsedEffects, bOurs ? Killed.End : Rule->Lapsed);
			return;
		}
	}
	bool bMet = false;
	if (S.Step != QRMissionErrand::Choice)
	{
		QRMissionMeasure::FColony Colony;
		if (QRMissionMeasure::FromCamp(this, Colony))
		{
			// Handed over once whoever carries it stands in front of them.
			if (!S.bBack && S.Used && QRMissionErrand::Asks(Goal, "Back") && E.Subject.IsValid())
			{
				double Away = 0.0;
				if (QRMissionErrand::NearestPlayer(GetWorld(), E.Subject->GetActorLocation(), Away) && Away <= QRQuestLife::HandsCm) S.bBack = true;
			}
			bMet = QRMissionErrand::Advance(Colony, E, Goal, Hours, Seconds).bMet;
		}
	}
	if (bMet && S.Step == QRMissionErrand::First)
	{
		if (Rule->WayCount > 0) Enter(E, QRMissionErrand::Choice);
		else End(E, Rule->Effects, Rule->End);
		return;
	}
	if (bMet)
	{
		const QRQuest::Way& Way = Rule->Ways[S.Way];
		const bool bOther = QRQuest::Turns(Way, unsigned(S.Roll));
		End(E, bOther ? Way.AltEffects : Way.Effects, bOther ? Way.AltEnd : Way.End);
		return;
	}
	// It came and went, and we were not up to it.
	if (QRMissionErrand::Asks(Goal, "Passed") && QRMissionErrand::ThreatOver(GetWorld(), E))
	{
		End(E, Rule->LapsedEffects, Rule->Lapsed);
		return;
	}
	// The clock starts again with the answer: what was promised gets its time.
	const float Clock = S.Step == QRMissionErrand::Chosen ? S.StepHours : S.Hours;
	const bool bBuried = bStorm && S.StepHours >= 1.0f && Rule->Of == QRQuest::Sort::World && Rule->LapsedEffects && Rule->Things.Items[0];
	if (bBuried || Clock >= QRQuest::LimitOf(*Rule)) End(E, Rule->LapsedEffects, *Rule->Lapsed ? Rule->Lapsed : "Nobody has asked about it for days. It will keep.");
}

// ── Begin, step, end ──────────────────────────────────────────

void UQRMissionQuests::Begin(const TSharedRef<FQRErrand>& E)
{
	const QRQuest::Quest* Rule = RuleOf(*E);
	const AQRGameMode* Mode = Game();
	if (!Rule || !Mode) return;
	FQRErrandSaveData& S = E->Saved;
	S.Roll = FMath::RandRange(0, 99);
	S.Step = *Rule->Goal ? QRMissionErrand::First : QRMissionErrand::Choice;
	const bool bTask = QRTask::IsTask(*Rule);
	if (bTask)
	{
		Kept.LastTask = S.Id;
		Kept.LastTaskHour = Mode->GetTotalGameHours();
		Remember(AboutOf(S));
		if (QRMissionErrand::Asks(GoalOf(*E), "PartsMissing")) KeepWord(*E);
	}
	else
	{
		Kept.LastSort = int32(Rule->Of);
		Kept.LastBeganHour = Mode->GetTotalGameHours();
	}
	// Nobody is found twice at one wreck, and no name tag either.
	if (E->Thing.IsValid() && (!bTask || Rule->Things.Count > 0 || QRQuest::HasStranger(*Rule)))
		Kept.PlacesUsed.AddUnique(PlaceKey(S.Id, bTask ? E->Thing->GetActorLocation() : S.Place));
	Open.Add(E);
	PutOut(*E);
	// Whoever has something on their mind says it to your face. News is told to
	// everybody.
	const bool bAsks = S.Step == QRMissionErrand::Choice && Rule->Holder != QRQuest::Voice::Thing;
	if (bAsks && QRQuest::HasStranger(*Rule)) Tell(TEXT("Somebody is coming up to the camp, alone and on foot. They want to talk."));
	else if (bAsks && Rule->By == QRQuest::From::Person) Tell(Fill(Rule->Holder == QRQuest::Voice::Subject ? "{Name} would like a word with you." : "{Who} would like a word with you.", *E));
	else Tell(Fill(Rule->Word, *E));
	UE_LOG(LogTemp, Log, TEXT("[QRQuest] %s begins (%s, %s)"), *S.Id.ToString(), *S.Subject, *S.PlaceName);
}

void UQRMissionQuests::Enter(FQRErrand& E, uint8 Step)
{
	const QRQuest::Quest* Rule = RuleOf(E);
	Forget(E);
	E.Saved.Step = Step;
	const TArray<FVector> Where = E.Saved.Spots;
	QRMissionErrand::ResetStep(E);
	// The thing that is asked stays where it lies.
	if (Rule && Rule->Holder == QRQuest::Voice::Thing && Step == QRMissionErrand::Choice) E.Saved.Spots = Where;
	PutOut(E);
	if (Rule && Step == QRMissionErrand::Choice) Tell(Fill(*Rule->Ask ? Rule->Ask : Rule->Word, E));
}

void UQRMissionQuests::End(FQRErrand& E, const char* Effects, const char* Words)
{
	const AQRGameMode* Mode = Game();
	if (E.bOver || !Mode) return;
	E.bOver = true;
	// Effects first: some of them give the last sentence its name.
	Carry(E, Effects);
	Tell(Fill(Words, E));
	Forget(E);
	FQRErrandPastSaveData* Was = Kept.Past.FindByPredicate([&E](const FQRErrandPastSaveData& Each) { return Each.Id == E.Saved.Id; });
	if (!Was)
	{
		Was = &Kept.Past.AddDefaulted_GetRef();
		Was->Id = E.Saved.Id;
	}
	++Was->Times;
	Was->EndedHour = Mode->GetTotalGameHours();
	UE_LOG(LogTemp, Log, TEXT("[QRQuest] %s ends, way %d: %s"), *E.Saved.Id.ToString(), E.Saved.Way, UTF8_TO_TCHAR(Effects));
}

void UQRMissionQuests::PutOut(FQRErrand& E)
{
	const QRQuest::Quest* Rule = RuleOf(E);
	UWorld* World = GetWorld();
	if (!Rule || !World || E.bOut) return;
	FQRErrandSaveData& S = E.Saved;
	const QRQuest::Way* Way = WayOf(E);
	const bool bHeld = S.Step == QRMissionErrand::Choice && Rule->Holder == QRQuest::Voice::Thing;
	const QRQuest::Prop* Things = Way ? &Way->Things : S.Step == QRMissionErrand::First || bHeld ? &Rule->Things : nullptr;

	if (Things && Things->Count > 0)
	{
		if (S.Spots.Num() != Things->Count)
		{
			// Round the place, or, for a trail, away from it towards the camp.
			const bool bTrail = E.Camp.IsValid() && std::string_view(Things->Mesh) == QRQuest::Look::Track;
			const double Turn = bTrail ? FMath::DegreesToRadians((E.Camp->GetActorLocation() - S.Place).Rotation().Yaw) : FMath::FRandRange(0.0, 2.0 * UE_DOUBLE_PI);
			TArray<FVector> Found;
			for (int32 I = 0; I < Things->Count; ++I)
			{
				for (int32 Try = 0; Try < 24; ++Try)
				{
					const double Ring = 100.0 * (bTrail ? Things->RingM * (I + 1) / Things->Count : Things->RingM) + (Try / 6) * FMath::Max(40.0, 12.0 * Things->RingM);
					const double Angle = Turn + (bTrail ? 0.0 : 2.0 * UE_DOUBLE_PI * I / Things->Count) + (Try % 6 - 2) * 0.22;
					FVector Spot;
					if (!QRMissionErrand::Ground(World, S.Place + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Ring, Spot, E.Thing.Get())) continue;
					if (FMath::Abs(Spot.Z - S.Place.Z) > 600.0 + 0.4 * Ring) continue;   // the top of a hull, a cliff
					Found.Add(Spot);
					break;
				}
			}
			if (Found.Num() != Things->Count) return;   // the ground is not there yet: next look
			S.Spots = MoveTemp(Found);
		}
		const int32 Index = QRTask::RowOf(Rule->Id);
		E.Spots.Reset();
		for (int32 I = 0; I < S.Spots.Num(); ++I)
		{
			if (S.Used & (1 << I)) continue;
			const FTransform Pose(FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), S.Spots[I]);
			AQRMissionSpot* Spot = World->SpawnActorDeferred<AQRMissionSpot>(AQRMissionSpot::StaticClass(), Pose, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Spot) continue;
			Spot->Setup(Index, Way ? S.Way : -1, I);
			Spot->FinishSpawning(Pose);
			E.Spots.Add(Spot);
		}
	}
	if (QRQuest::HasStranger(*Rule) && !E.Stranger.IsValid())
	{
		// Somebody out there stands where they are; they need not be there
		// before a player comes near.
		double Away = 0.0;
		if (QRTask::IsTask(*Rule) && S.Step != QRMissionErrand::Chosen && (!QRMissionErrand::NearestPlayer(World, S.Place, Away) || Away > QRQuestLife::OutThereCm)) return;
		SpawnStranger(E, S.StepHours > 0.05f || S.Step != QRMissionErrand::Choice);
	}
	if (Way && QRQuestLife::IsMedicOut(*Way) && E.Subject.IsValid() && !E.Subject->IsOnTrip())
		E.Subject->SetAway(true, Fill("With {Camp}, looking after their sick", E));
	E.bOut = true;
}

void UQRMissionQuests::Forget(FQRErrand& E)
{
	for (const TWeakObjectPtr<AQRMissionSpot>& Each : E.Spots)
	{
		if (AQRMissionSpot* Spot = Each.Get()) Spot->Retire();
	}
	E.Spots.Reset();
	E.bOut = false;
	if (!E.bOver) return;
	FVector Home = FVector::ZeroVector;
	if (const AQRGameMode* Mode = Game()) Mode->GetColonyAnchor(Home);
	if (AQRMissionStranger* Person = E.Stranger.Get()) Person->WalkOff(Home);
	// An animal that came with it belongs to nobody now and lives as it likes.
	if (AQRWildlifeBase* Beast = E.Animal.Get(); Beast && !Beast->IsDead())
	{
		if (!Beast->GetController()) Beast->SpawnDefaultController();
		AQRFaunaStreamer* Herds = QRQuestLife::IsTame(Beast) ? nullptr : AQRFaunaStreamer::Find(GetWorld());
		if (Herds) Herds->Mind(Beast);
	}
	if (AQRNPCColonist* Ours = E.Subject.Get(); Ours && Ours->bAway)
		if (const QRQuest::Way* Way = WayOf(E); Way && QRQuestLife::IsMedicOut(*Way)) Ours->SetAway(false);
}

// ── The answer ───────────────────────────────────────────────

AActor* UQRMissionQuests::HolderOf(const FQRErrand& E) const
{
	const QRQuest::Quest* Rule = RuleOf(E);
	if (!Rule || E.Saved.Step != QRMissionErrand::Choice) return nullptr;
	if (Rule->Holder == QRQuest::Voice::Thing) return E.Spots.IsEmpty() ? nullptr : E.Spots[0].Get();
	if (QRQuest::HasStranger(*Rule)) return E.Stranger.Get();
	return Rule->Holder == QRQuest::Voice::Subject ? E.Subject.Get() : E.Teller.Get();
}

bool UQRMissionQuests::AsksFor(FName Id) const
{
	return Open.ContainsByPredicate([Id](const TSharedPtr<FQRErrand>& Each)
		{ return Each && !Each->bOver && Each->Saved.Id == Id && Each->Saved.Step == QRMissionErrand::Choice; });
}

bool UQRMissionQuests::IsOpen(const FQRErrand& E, const QRQuest::Way& Way, FString* OutWhy) const
{
	if (!*Way.Only) return true;
	QRMissionMeasure::FColony Colony;
	const bool bOpen = QRMissionMeasure::FromCamp(this, Colony) && QRMissionErrand::Holds(Colony, E, Way.Only);
	if (!bOpen && OutWhy) *OutWhy = Fill(Way.OnlyWhy, E);
	return bOpen;
}

bool UQRMissionQuests::Pay(AQRCharacter& By, const char* Cost, FString& OutShort) const
{
	const QRQuest::Price Price = QRQuest::ReadCost(Cost);
	struct FDraw { UQRInventoryComponent* From; UQRItemInstance* Item; int32 Amount; };
	TArray<FDraw> Draws;
	int32 Needs = Price.Count;
	const auto Reserve = [&](UQRInventoryComponent* From)
	{
		if (!From) return;
		for (const TObjectPtr<UQRItemInstance>& Entry : From->Items)
		{
			UQRItemInstance* Item = Entry.Get();
			if (Needs <= 0 || !QRQuestLife::Matches(Item, Price.Ids)) continue;
			const int32 Take = FMath::Min(Item->Quantity, Needs);
			Needs -= Take;
			Draws.Add(FDraw{ From, Item, Take });
		}
	};
	// The stores first where there are any near: nobody empties a pack for it.
	for (const AQRDepotActor* Store : UQRColonyActorIndex::Depots(this))
		if (Store && FVector::Dist2D(Store->GetActorLocation(), By.GetActorLocation()) <= QRQuestLife::StoresCm) Reserve(Store->Storage);
	Reserve(By.Inventory);
	if (Needs > 0)
	{
		OutShort = Price.bKept ? FString(TEXT("You do not have what that takes with you."))
			: FString::Printf(TEXT("%d more needed, from your pack or a store near you."), Needs);
		return false;
	}
	if (Price.bKept) return true;
	for (const FDraw& Draw : Draws)
		if (!Draw.From->ConsumeInstance(Draw.Item, Draw.Amount)) { OutShort = TEXT("The stores changed while you were talking. Try again."); return false; }
	return true;
}

FString UQRMissionQuests::Choose(AQRCharacter* By, const AActor* Holder, FName Id, int32 Way, bool& bDone)
{
	bDone = false;
	TSharedPtr<FQRErrand> Mine;
	for (const TSharedPtr<FQRErrand>& Each : Open)
		if (Each && !Each->bOver && Each->Saved.Id == Id && Each->Saved.Step == QRMissionErrand::Choice) Mine = Each;
	if (!By || !Mine) return TEXT("That has been settled already.");
	const QRQuest::Quest* Rule = RuleOf(*Mine);
	if (!Rule || Way < 0 || Way >= Rule->WayCount || HolderOf(*Mine) != Holder) return TEXT("They are not the one to tell.");
	const QRQuest::Way& Pick = Rule->Ways[Way];
	FString Why;
	if (!IsOpen(*Mine, Pick, &Why)) return Why;
	if (QRQuestLife::IsMedicOut(Pick) && !Mine->Subject.IsValid()) return Fill(Pick.OnlyWhy, *Mine);
	if (*Pick.Cost && !Pay(*By, Pick.Cost, Why)) return Why;

	Actor = By;
	bDone = true;
	FQRErrandSaveData& S = Mine->Saved;
	S.Way = Way;
	FString Said;
	if (!*Pick.Goal)
	{
		// Which way it goes. Whether a wreck is dangerous is no matter of luck.
		const bool bOther = Rule->Of == QRQuest::Sort::World && *Pick.AltEnd ? (S.Number != 0) == (Way == 0) : QRQuest::Turns(Pick, unsigned(S.Roll));
		const char* Words = bOther ? Pick.AltEnd : Pick.End;
		End(*Mine, bOther ? Pick.AltEffects : Pick.Effects, Words);
		Said = Fill(Words, *Mine);
	}
	else
	{
		Enter(*Mine, QRMissionErrand::Chosen);
		Said = Fill(Pick.Line, *Mine) + TEXT(".");
		if (AQRMissionStranger* Person = Mine->Stranger.Get(); Person && Person->Brain && (QRMissionErrand::Asks(Pick.Goal, "Arrived") || QRMissionErrand::Asks(Pick.Goal, "Home")))
		{
			Person->Brain->OrderFollow(By);
			Person->SetMood(AQRMissionStranger::Follows);
		}
		Tell(Said);
	}
	Actor.Reset();
	Settle();
	return Said;
}

// ── Told by others ───────────────────────────────────────────

void UQRMissionQuests::NoteTalk(const FString& Name)
{
	const AQRGameMode* Mode = Game();
	if (!Mode || Name.IsEmpty()) return;
	for (const TSharedPtr<FQRErrand>& Each : Open)
	{
		if (!Each || Each->bOver || Each->Saved.Step == QRMissionErrand::Choice) continue;
		FQRErrandSaveData& S = Each->Saved;
		const char* Goal = GoalOf(*Each);
		if (S.Subject == Name)
		{
			if (S.Used && QRMissionErrand::Asks(Goal, "Back")) S.bBack = true;
			if (QRMissionErrand::Asks(Goal, "Evenings") && QRQuest::IsEvening(Mode->GetDayProgress()) && S.LastEvening != Mode->DayNumber)
			{
				S.LastEvening = Mode->DayNumber;
				++S.Evenings;
				Tell(Fill(S.Evenings == 1 ? "{Name} talked until it was dark, about nothing at all." : S.Evenings == 2 ? "{Name} was waiting for you by the fire tonight." : "", *Each));
			}
		}
		if (QRMissionErrand::Asks(Goal, "Asked") && !S.Asked.Contains(Name))
		{
			S.Asked.Add(Name);
			if (S.Asked.Num() == 1) Tell(FString::Printf(TEXT("%s: \"I heard metal on metal, some time after midnight. I thought it was the wind.\""), *Name));
			else if (S.Asked.Num() == 2) Tell(FString::Printf(TEXT("%s: \"I know who it was. I wish I didn't.\""), *Name));
		}
	}
}

bool UQRMissionQuests::UseSpot(AQRMissionSpot& Spot, AQRCharacter& By, FString& OutLine)
{
	TSharedPtr<FQRErrand> Mine;
	for (const TSharedPtr<FQRErrand>& Each : Open)
		if (Each && !Each->bOver && Each->Spots.Contains(&Spot)) Mine = Each;
	const QRQuest::Prop* Thing = Spot.About();
	const int32 Bit = 1 << Spot.GetNumber();
	if (!Mine || !Thing || (Mine->Saved.Used & Bit)) return false;

	// What it physically is goes into the pack, or lies there if that is full.
	FString Got;
	if (const QRQuest::Load Holds = QRQuest::LoadOf(*Thing, Spot.GetNumber()); !Holds.Id.empty())
	{
		const UQRItemDefinition* Def = FQRSaveSnapshot::ResolveItemDefinition(FName(ANSI_TO_TCHAR(std::string(Holds.Id).c_str())));
		int32 Left = Holds.Count;
		if (Def && By.Inventory) By.Inventory->TryAddByDefinition(Def, Holds.Count, Left);
		if (Def && Left > 0)
		{
			FActorSpawnParameters Args;
			Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AQRWorldItem* Drop = GetWorld()->SpawnActor<AQRWorldItem>(AQRWorldItem::StaticClass(), Spot.GetActorLocation() + FVector(0.0, 0.0, 40.0), FRotator::ZeroRotator, Args))
				Drop->InitializeFrom(Def, Left);
		}
		if (Def) Got = FString::Printf(TEXT("%s x %d%s"), *Def->DisplayName.ToString(), Holds.Count, Left > 0 ? TEXT(", what your pack will not hold lies here") : TEXT(""));
	}
	Mine->Saved.Used |= Bit;
	Spot.MarkUsed();
	const int32 Have = FMath::CountBits(uint64(uint32(Mine->Saved.Used)));
	const FString Name = UTF8_TO_TCHAR(Thing->Name);
	if (!Got.IsEmpty()) OutLine = FString::Printf(TEXT("%s: %s"), *Name, *Got);
	else if (Thing->Count > 1) OutLine = FString::Printf(TEXT("%s   %d / %d"), *Name, Have, Thing->Count);
	else if (QRMissionErrand::Asks(GoalOf(*Mine), "Back")) OutLine = Fill("You have it. Take it to {Name}.", *Mine);
	return true;
}

void UQRMissionQuests::StrangerDied(const AQRMissionStranger& Who, const AQRCharacter* By)
{
	const AQRGameMode* Mode = Game();
	for (const TSharedPtr<FQRErrand>& Each : Open)
	{
		if (!Each || Each->bOver || Each->Stranger.Get() != &Who) continue;
		const FString Line = Fill(By ? "{Name} came to us for help, and one of us killed them. The whole camp knows."
			: QRTask::KindOf(TCHAR_TO_UTF8(*Each->Saved.Id.ToString())) >= 0 ? (Each->Saved.Step == QRMissionErrand::Chosen
				? "{Name} did not live to see the camp. We had promised to bring them home." : "{Name} is dead. We had seen the smoke, and we were too late.")
			: Each->Saved.Step == QRMissionErrand::Chosen ? "{Name} did not reach {Camp}. We had promised to bring them there."
			: "{Name} died at our fence, waiting for an answer.", *Each);
		Each->bOver = true;
		if (Mode && Mode->ColonyState) Mode->ColonyState->ApplyColonyMoraleEvent(By ? -10.0f : -5.0f);
		Tell(Line);
		Forget(*Each);
	}
}

// ── For the screens ──────────────────────────────────────────

FString UQRMissionQuests::LineOf(const FQRErrand& E) const
{
	const QRQuest::Quest* Rule = RuleOf(E);
	if (!Rule) return FString();
	if (E.Saved.Step == QRMissionErrand::Choice)
		return Rule->Holder == QRQuest::Voice::Thing ? Fill("Look at it and decide", E)
			: Fill(Rule->Holder == QRQuest::Voice::Subject ? "Talk to {Name} and decide" : "Talk to {Who} and decide", E);
	const QRQuest::Way* Way = WayOf(E);
	return Fill(Way ? Way->Line : Rule->Line, E);
}

void UQRMissionQuests::Publish(TArray<FQRBoardLine>& Lines, TArray<FQRQuestNote>& Notes) const
{
	Notes.Reset();
	QRMissionMeasure::FColony Colony;
	const bool bCamp = QRMissionMeasure::FromCamp(this, Colony);
	for (const TSharedPtr<FQRErrand>& Each : Open)
	{
		const QRQuest::Quest* Rule = Each && !Each->bOver ? RuleOf(*Each) : nullptr;
		if (!Rule) continue;
		const FQRErrandSaveData& S = Each->Saved;
		const float Clock = S.Step == QRMissionErrand::Chosen ? S.StepHours : S.Hours;
		AActor* Holder = HolderOf(*Each);
		// A raid, a storm or somebody alone out there stands above the rest.
		const int32 At = QRTask::Urgent(*Rule) ? Lines.Insert(FQRBoardLine(), 0) : Lines.AddDefaulted();
		FQRBoardLine& Line = Lines[At];
		Line.Id = S.Id;
		Line.Title = UTF8_TO_TCHAR(Rule->Name);
		Line.bSideQuest = true;
		Line.Detail = LineOf(*Each);
		if (bCamp)
		{
			const QRMissionErrand::FProgress Now = QRMissionErrand::Look(Colony, *Each, GoalOf(*Each));
			Line.Done = Now.Done;
			Line.Target = Now.Target;
		}
		Line.HoursLeft = Rule->Hours > 0.0f ? FMath::Max(1, FMath::CeilToInt(Rule->Hours - Clock)) : 0;
		Line.bCanAbandon = QRTask::IsTask(*Rule);
		Line.bHasLocation = QRQuestLife::Target(*Each, GoalOf(*Each), Holder, Line.Location)
			&& !(QRTask::Rumoured(*Rule) && !QRMissionErrand::Known(GetWorld(), S.Place));
		if (S.Step != QRMissionErrand::Choice || !Holder) continue;

		FQRQuestNote& Note = Notes.AddDefaulted_GetRef();
		Note.Id = S.Id;
		Note.Holder = Holder;
		Note.Title = Line.Title;
		Note.Words = Fill(*Rule->Ask ? Rule->Ask : Rule->Word, *Each);
		Note.HoursLeft = Line.HoursLeft;
		for (int32 I = 0; I < Rule->WayCount; ++I)
		{
			FString Price = Fill(Rule->Ways[I].Price, *Each);
			if (!IsOpen(*Each, Rule->Ways[I], &Price)) Note.Shut |= uint8(1 << I);
			Note.Ways.Add(Fill(Rule->Ways[I].Label, *Each));
			Note.Prices.Add(MoveTemp(Price));
		}
	}
}

// ── Moods that last ──────────────────────────────────────────

// Somebody who was helped rests above the common mood from then on: the
// colony's own drift pulls everybody to the same middle, this holds against it.
void UQRMissionQuests::KeepMoods(float Hours)
{
	const AQRGameMode* Mode = Game();
	UQRColonyStateComponent* State = Mode ? Mode->ColonyState.Get() : nullptr;
	if (!State || Hours <= 0.0f || Kept.Lifts.IsEmpty()) return;
	const float Step = 2.0f * State->MoraleRecoveryPerDay * Hours / 24.0f;
	for (FQRSurvivorRecord& Record : State->SurvivorRecords)
	{
		const float* Lift = Record.bIsAlive ? Kept.Lifts.Find(Record.DisplayName.ToString()) : nullptr;
		if (!Lift || Record.Morale < State->RestingMorale) continue;
		const float Top = State->RestingMorale + *Lift;
		if (Record.Morale < Top) Record.Morale = FMath::Min(Top, Record.Morale + Step);
	}
}

// ── Saves ────────────────────────────────────────────────────

void UQRMissionQuests::Capture(FQRQuestSaveData& Out) const
{
	Out = Kept;
	Out.Open.Reset();
	for (const TSharedPtr<FQRErrand>& Each : Open)
	{
		if (!Each || Each->bOver) continue;
		FQRErrandSaveData& Entry = Out.Open.Add_GetRef(Each->Saved);
		Entry.bAnimalDead = Each->bAnimalDead;
		// People and animals moved since.
		if (const AQRMissionStranger* Person = Each->Stranger.Get()) Entry.Where = Person->GetActorLocation();
		else if (const AQRWildlifeBase* Beast = Each->Animal.Get()) Entry.Where = Beast->GetActorLocation();
	}
}

void UQRMissionQuests::Apply(const FQRQuestSaveData& In)
{
	for (const TSharedPtr<FQRErrand>& Each : Open)
	{
		if (!Each) continue;
		for (const TWeakObjectPtr<AQRMissionSpot>& Spot : Each->Spots) if (Spot.IsValid()) Spot->Destroy();
		if (Each->Stranger.IsValid()) Each->Stranger->Destroy();
		if (Each->Animal.IsValid() && Each->Saved.Id != QRQuestLife::PenBreak) Each->Animal->Destroy();
	}
	Open.Reset();
	Kept = In;
	Kept.Open.Reset();
	LastHours = -1.0;
	bStorm = false;
	StormEndedAt = LooseSince = -1000.0;
	Runaway.Reset();
	LitRoads.Reset();
	for (const FQRErrandSaveData& Entry : In.Open)
	{
		// A row that has left the table, or cannot run any more, is dropped.
		const QRQuest::Quest* Rule = QRTask::RowAt(QRTask::RowOf(TCHAR_TO_UTF8(*Entry.Id.ToString())));
		if (!Rule || !QRQuest::Ready(*Rule) || (Entry.Step == QRMissionErrand::Chosen && (Entry.Way < 0 || Entry.Way >= Rule->WayCount))) continue;
		const TSharedRef<FQRErrand> Mine = MakeShared<FQRErrand>();
		Mine->Saved = Entry;
		Mine->bAnimalDead = Entry.bAnimalDead;
		Open.Add(Mine);
	}
}

const FQRErrandPastSaveData* UQRMissionQuests::PastOf(FName Id) const
{
	return Kept.Past.FindByPredicate([Id](const FQRErrandPastSaveData& Each) { return Each.Id == Id; });
}
