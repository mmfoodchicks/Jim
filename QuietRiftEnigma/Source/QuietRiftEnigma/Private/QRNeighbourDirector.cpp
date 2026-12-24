#include "QRNeighbourDirector.h"
#include "QRCampLife.h"
#include "QRCreedRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRColonyBoardComponent.h"
#include "QRColonyStateComponent.h"
#include "QRDaysPass.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRLegacyDirector.h"
#include "QRLegacyRules.h"
#include "QRMapRules.h"
#include "QRMissionDirector.h"
#include "QRNPCBrainComponent.h"
#include "QRNPCColonist.h"
#include "QRNPCMovement.h"
#include "QRRefugee.h"
#include "QRSaveSnapshotLibrary.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

static_assert(int32(EQRNPCRole::Gatherer)==QRCamp::Gatherer && int32(EQRNPCRole::Hauler)==QRCamp::Hauler &&
	int32(EQRNPCRole::Cook)==QRCamp::Cook && int32(EQRNPCRole::Builder)==QRCamp::Builder && int32(EQRNPCRole::Miner)==QRCamp::Miner &&
	int32(EQRNPCRole::Guard)==QRCamp::Guard && int32(EQRNPCRole::Researcher)==QRCamp::Researcher &&
	int32(EQRNPCRole::Medic)==QRCamp::Medic && int32(EQRNPCRole::Scout)==QRCamp::Scout &&
	int32(EQRNPCRole::Farmer)==QRCamp::Farmer && int32(EQRNPCRole::Engineer)==QRCamp::Engineer,
	"QRCampRules.h names the jobs by number");

namespace QRNewcomers
{
	constexpr double AppearCm = 9000.0;   // they come into sight this far from the depot
	constexpr double StandCm  = 2400.0;   // and wait here
	constexpr double GoneCm   = 16000.0;  // sent away, they walk this far out
	constexpr double ApartCm  = 170.0;
	constexpr float  GoneSeconds = 90.0f; // and are gone from the world after this

	static bool Alive(const AQRRefugee* Who)
	{
		return Who && !Who->IsActorBeingDestroyed() && Who->Survival && !Who->Survival->bIsDead;
	}

	// A first name nobody here has or had: the record of the dead stays clear.
	static FString Name(const UWorld* World, const UQRColonyStateComponent* Colony, uint32 Seed)
	{
		TSet<FString> Taken;
		for (const AQRNPCColonist* It : UQRColonyActorIndex::Colonists(World)) Taken.Add(It->DisplayName.ToString());
		if (Colony)
		{
			for (const FQRSurvivorRecord& Person : Colony->SurvivorRecords) Taken.Add(Person.DisplayName.ToString());
		}
		const uint32 First = Seed % static_cast<uint32>(QRCamp::NameCount);
		for (int32 I = 0; I < QRCamp::NameCount; ++I)
		{
			const FString Try = ANSI_TO_TCHAR(QRCamp::FirstNames[(static_cast<int32>(First) + I) % QRCamp::NameCount]);
			if (!Taken.Contains(Try)) return Try;
		}
		return ANSI_TO_TCHAR(QRCamp::FirstNames[First]);
	}

	static void TellAll(const AQRGameMode* Mode, const FText& Line)
	{
		if (Mode && Mode->MissionDirector) Mode->MissionDirector->TellAll(Line);
	}
}


bool UQRNeighbourDirector::Ground(const UWorld* World, const FVector& XY, FVector& Out)
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRNewcomerGround), false);
	if (!World || !World->LineTraceSingleByObjectType(Hit, FVector(XY.X, XY.Y, XY.Z + 200000.0), FVector(XY.X, XY.Y, XY.Z - 200000.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Query) || Hit.ImpactNormal.Z < 0.7f) return false;
	Out = Hit.ImpactPoint;
	return true;
}


UQRNeighbourDirector::UQRNeighbourDirector()
{
	PrimaryComponentTick.bCanEverTick = false;
}


UQRNeighbourDirector* UQRNeighbourDirector::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRNeighbourDirector* Found = Mode->FindComponentByClass<UQRNeighbourDirector>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRNeighbourDirector>(Mode, TEXT("NeighbourDirector"));
		Found->RegisterComponent();
	}
	return Found;
}


AQRGameMode* UQRNeighbourDirector::Game() const
{
	return Cast<AQRGameMode>(GetOwner());
}


AQRFactionCamp* UQRNeighbourDirector::CampOf(FName Id) const
{
	if (Id.IsNone()) return nullptr;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->Sim && It->Sim->CampId == Id) return *It;
	}
	return nullptr;
}


FString UQRNeighbourDirector::Origin() const
{
	const AQRFactionCamp* Camp = CampOf(Record.FromCamp);
	return Camp ? Camp->DisplayName.ToString() : FString();
}


bool UQRNeighbourDirector::RaidersAbout() const
{
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->Sim && It->Sim->State.DeployedMilitary > 0) return true;
	}
	return false;
}


void UQRNeighbourDirector::Loaded()
{
	for (const TWeakObjectPtr<AQRRefugee>& Who : People)
	{
		if (AQRRefugee* Person = Who.Get()) Person->Destroy();
	}
	People.Reset();
	LastHours     = -1.0;
	bStoryWaits   = false;
	bCapitalWaits = true;
	for (TActorIterator<AQRCapitalOutpost> It(GetWorld()); It; ++It) RestorePost(**It);
}


void UQRNeighbourDirector::RestorePost(AQRCapitalOutpost& Post) const
{
	Post.Restore(Record.Posts.FindByPredicate([&Post](const FQRPostSaveData& Row) { return Row.Id == Post.PostId; }));
}


void UQRNeighbourDirector::Capture(FQRNeighbourSaveData& Out) const
{
	Out = Record;
	if (!bCapitalWaits && Game()) QRDaysPass::Capture(*Game(), Out);
	for (TActorIterator<AQRCapitalOutpost> It(GetWorld()); It; ++It)
	{
		FQRPostSaveData* Row = Out.Posts.FindByPredicate([&It](const FQRPostSaveData& Old) { return Old.Id == It->PostId; });
		It->Capture(Row ? *Row : Out.Posts.AddDefaulted_GetRef());
	}
}


bool UQRNeighbourDirector::FindWaiting(FVector& Out) const
{
	for (const TWeakObjectPtr<AQRRefugee>& Who : People)
	{
		const AQRRefugee* Person = Who.Get();
		if (!QRNewcomers::Alive(Person)) continue;
		Out = Person->GetActorLocation();
		return true;
	}
	return false;
}


void UQRNeighbourDirector::Look()
{
	AQRGameMode* Mode = Game();
	if (!Mode || !GetWorld()) return;
	const bool bAsked = bStoryWaits;
	bStoryWaits = false;
	// Nobody walks anywhere while the world is still being built or loaded.
	const AQRCharacter* Host = Mode->GetHostCharacter();
	if (!Host || Host->IsHeldForWorldBuild() || Mode->IsWorldBuildActive())
	{
		LastHours = -1.0;
		return;
	}
	const double Now = Mode->GetTotalGameHours();
	const float Hours = LastHours < 0.0 ? 0.0f : static_cast<float>(FMath::Clamp(Now - LastHours, 0.0, 72.0));
	LastHours = Now;
	UQRLegacyDirector* Legacy = UQRLegacyDirector::Get(this);
	if (Legacy) Legacy->Look(Now, Hours, *this);
	if (bCapitalWaits && QRDaysPass::Restore(*Mode, Record)) bCapitalWaits = false;
	if (!bCapitalWaits) QRDaysPass::Imrie(*Mode, Hours, Record);
	QRDaysPass::Wrecks(*Mode, Now, Hours, Record);

	// Nobody lives here any more, and nobody answers them: the place is theirs.
	if (Record.Count > 0 && Record.HoursToArrive <= 0.0f &&
		Record.HoursWaiting + Hours >= QRLegacy::MoveInHours && Legacy && Legacy->IsOver())
	{
		if (People.IsEmpty()) Arrive(true);
		MoveIn(false);
		return;
	}
	QRCamp::Group Clock{ Record.Count, Record.HoursToArrive, Record.HoursWaiting, Record.HoursSince };
	const bool bOnTheWay = Record.Count > 0 && Record.HoursToArrive > 0.0f;
	const QRCamp::Beat Beat = QRCamp::Tick(Clock, Hours, bAsked, bOnTheWay && RaidersAbout());
	Record.HoursToArrive = Clock.ToArrive;
	Record.HoursWaiting  = Clock.Waiting;
	Record.HoursSince    = Clock.Since;
	switch (Beat)
	{
	case QRCamp::Beat::MayGo:
	case QRCamp::Beat::StoryGo: SetOut(bAsked); return;
	case QRCamp::Beat::Arrive:  Arrive(false); return;
	case QRCamp::Beat::GiveUp:
		QRNewcomers::TellAll(Mode, NSLOCTEXT("QR", "NewcomersGaveUp", "The people at the edge of the camp have gone. Nobody gave them an answer."));
		if (IsVisit() && Legacy) Legacy->NoteRefused(Record.FromCamp, false);
		WalkOff();
		return;
	default: break;
	}
	if (Record.Count <= 0 || bOnTheWay) return;
	People.RemoveAll([](const TWeakObjectPtr<AQRRefugee>& Who) { return !QRNewcomers::Alive(Who.Get()); });
	if (People.IsEmpty()) Arrive(true);   // a loaded game: they stand where they stood
}


void UQRNeighbourDirector::SetOut(bool bForStory)
{
	AQRFactionCamp* From = nullptr;
	QRCamp::Why Reason = QRCamp::Why::Count;
	if (Record.HoursSince >= QRCamp::GroupEveryHours)
	{
		for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		{
			const QRCamp::Why Theirs = It->WantsOut();
			if (Theirs < Reason)
			{
				Reason = Theirs;
				From   = *It;
			}
		}
	}
	if (!From && !bForStory) return;
	int32 Count = 0;
	if (!From)
	{
		// The hungriest camp that raids and can spare them, else one that talks.
		Reason = QRCamp::Why::Hunger;
		float Best = -1000.0f;
		for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		{
			if (!It->Sim || It->HasFallen() || It->Kind() == QRCamp::Kind::Concordat) continue;
			if (It->Sim->State.Population - It->Sim->State.DeployedMilitary <= QRCamp::FallenAt + QRCamp::HungryLeavers) continue;
			const float Score = (It->MayRaidColony() ? 100.0f : 0.0f) - It->Sim->StoredDays(QRCamp::Food);
			if (Score > Best)
			{
				Best = Score;
				From = *It;
			}
		}
	}
	Record.FromCamp = From && From->Sim ? From->Sim->CampId : NAME_None;
	const uint32 Dice = QRCamp::GroupSeed(GetTypeHash(Record.FromCamp.ToString()), Record.Groups + 1);
	if (From) Count = From->LetGo(Reason, Dice);
	else
	{
		// Nobody can spare anyone: these are what is left of a camp nobody found.
		Reason = QRCamp::Why::Fallen;
		Count  = QRCamp::GroupSize(Dice, 3);
	}
	if (Count <= 0) return;
	Record.Count         = Count;
	Record.Known.Reset();
	// Out of a camp our own people made: some of them we know.
	if (UQRLegacyDirector* Legacy = From && From->IsOurOwn() ? UQRLegacyDirector::Get(this) : nullptr)
		Record.Known = Legacy->TakeFrom(Record.FromCamp, Count);
	Record.Reason        = static_cast<uint8>(Reason);
	Record.HoursToArrive = QRCamp::WalkHours;
	Record.HoursWaiting  = 0.0f;
	Record.HoursSince    = 0.0f;
	UE_LOG(LogTemp, Log, TEXT("[QRNeighbours] %d walk out of '%s' (reason %d)"), Count, *Record.FromCamp.ToString(), static_cast<int32>(Reason));
}


bool UQRNeighbourDirector::Send(const AQRFactionCamp* From, QRCamp::Why Reason, const TArray<FQRNPCSaveData>& Known, int32 Many)
{
	const int32 Count = Known.IsEmpty() ? Many : Known.Num();
	if (Record.Count > 0 || Count <= 0) return false;
	Record.Count         = Count;
	Record.Known         = Known;
	Record.FromCamp      = From && From->Sim ? From->Sim->CampId : NAME_None;
	Record.Reason        = static_cast<uint8>(Reason);
	Record.HoursToArrive = QRCamp::WalkHours;
	Record.HoursWaiting  = 0.0f;
	UE_LOG(LogTemp, Log, TEXT("[QRNeighbours] %d set out from '%s' for the colony (reason %d)"), Count, *Record.FromCamp.ToString(), static_cast<int32>(Reason));
	return true;
}


bool UQRNeighbourDirector::DrawnHere(int32 Many)
{
	if (Record.HoursSince < QRCamp::GroupEveryHours || !Send(nullptr, QRCamp::Why::Word, TArray<FQRNPCSaveData>(), Many)) return false;
	Record.HoursSince = 0.0f;
	return true;
}


FString UQRNeighbourDirector::FreshName(const UObject* WorldContext, uint32 Seed)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	return QRNewcomers::Name(World, Mode ? Mode->ColonyState.Get() : nullptr, Seed);
}


bool UQRNeighbourDirector::IsVisit() const
{
	const QRCamp::Why Reason = static_cast<QRCamp::Why>(Record.Reason);
	return Record.Count > 0 && !Record.FromCamp.IsNone() && (Reason == QRCamp::Why::Home || Reason == QRCamp::Why::Empty);
}


const FQRNPCSaveData* UQRNeighbourDirector::KnownAs(const FString& Name) const
{
	return Record.Known.FindByPredicate([&Name](const FQRNPCSaveData& Person) { return Person.DisplayName.ToString() == Name; });
}


bool UQRNeighbourDirector::Edge(const FVector& From, double Far, float Yaw, FVector& Out) const
{
	for (const float Turn : { 0.0f, 20.0f, -20.0f, 45.0f, -45.0f, 80.0f, -80.0f, 130.0f, -130.0f, 180.0f })
	{
		const FVector Dir = FRotator(0.0f, Yaw + Turn, 0.0f).Vector();
		if (Ground(GetWorld(), From + Dir * Far, Out) && FMath::Abs(Out.Z - From.Z) < 2500.0) return true;
	}
	return false;
}


void UQRNeighbourDirector::Arrive(bool bAgain)
{
	const AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	FVector Colony;
	if (!Mode || !World) return;
	if (!Mode->GetColonyAnchor(Colony))
	{
		// Not even a store is left. Whoever wants the empty camp still finds the place.
		if (Record.Reason != static_cast<uint8>(QRCamp::Why::Empty)) return;
		Colony = Mode->GetStartAnchor();
	}

	if (!bAgain) ++Record.Groups;
	const uint32 Dice = QRCamp::GroupSeed(GetTypeHash(Record.FromCamp.ToString()), Record.Groups);
	const AQRFactionCamp* From = CampOf(Record.FromCamp);
	const float Yaw = From ? static_cast<float>((From->GetActorLocation() - Colony).Rotation().Yaw) : static_cast<float>(Dice % 360u);
	FVector Stand;
	if (!Edge(Colony, QRNewcomers::StandCm, Yaw, Stand)) Stand = Colony;
	const float Side = static_cast<float>((Stand - Colony).Rotation().Yaw);
	FVector Start = Stand;
	if (!bAgain && !Edge(Colony, QRNewcomers::AppearCm, Side, Start)) Start = Stand;

	People.Reset();
	const FVector Across = FRotator(0.0f, Side + 90.0f, 0.0f).Vector();
	for (int32 I = 0; I < Record.Count; ++I)
	{
		const FVector Beside = Across * QRNewcomers::ApartCm * (I - 0.5 * (Record.Count - 1));
		FVector At;
		if (!Ground(World, Start + Beside, At)) At = Start;
		const FTransform Pose(FRotator(0.0f, Side + 180.0f, 0.0f), At + FVector(0.0, 0.0, 95.0));
		AQRRefugee* Person = World->SpawnActorDeferred<AQRRefugee>(AQRRefugee::StaticClass(), Pose, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Person) continue;
		Person->FromCamp   = Origin();
		Person->Reason     = Record.Reason;
		Person->GroupCount = static_cast<uint8>(Record.Count);
		const FString Who = FString::Printf(TEXT("newcomer-%u-%d"), Dice, I);
		FQRNPCAppearance Look;
		Look.Preset   = QRAppearance::SurvivorPreset();
		Look.BodyType = QRAppearance::BodyTypeForName(Who);
		Look.Seed     = QRAppearance::SeedForName(Who);
		if (Record.Known.IsValidIndex(I))
		{
			UQRLegacyDirector::Dress(Record.Known[I], Look);
			Person->DisplayName = Record.Known[I].DisplayName;
			Person->Called      = Person->DisplayName.ToString();
		}
		Person->SetAppearance(Look);
		Person->FinishSpawning(Pose);
		FQRNPCMovement::SnapToGround(Person);
		if (Person->Brain) Person->Brain->OrderHold(Stand + Beside);
		People.Add(Person);
	}
	if (bAgain) return;

	const FText Way = FText::FromString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(
		QRMap::EastOf(Stand.X) - QRMap::EastOf(Colony.X), QRMap::NorthOf(Stand.Y) - QRMap::NorthOf(Colony.Y)))));
	const FString Theirs = Origin();
	if (Record.Known.Num() > 0)
	{
		const FText First = Record.Known[0].DisplayName;
		QRNewcomers::TellAll(Mode, Record.Count > Record.Known.Num()
			? FText::Format(NSLOCTEXT("QR", "SomeOwnCome", "{0} and {1} more are walking up to your camp from the {2}. Some of them used to live here."), First, FText::AsNumber(Record.Count - 1), Way)
			: Record.Count > 1
			? FText::Format(NSLOCTEXT("QR", "OwnCome", "{0} and {1} more are walking up to your camp from the {2}. They used to live here."), First, FText::AsNumber(Record.Count - 1), Way)
			: FText::Format(NSLOCTEXT("QR", "OwnOneComes", "{0} is walking up to your camp from the {1}. They used to live here."), First, Way));
		return;
	}
	if (Record.Reason == static_cast<uint8>(QRCamp::Why::Empty))
	{
		QRNewcomers::TellAll(Mode, FText::Format(NSLOCTEXT("QR", "SettlersCome", "Strangers are walking up to the empty camp from the {0}. They are looking for a roof."), Way));
		return;
	}
	QRNewcomers::TellAll(Mode, Theirs.IsEmpty() && Record.Count == 1
		? FText::Format(NSLOCTEXT("QR", "NewcomerComes", "Somebody is walking up to your camp from the {0}. They want to talk."), Way)
		: Theirs.IsEmpty()
		? FText::Format(NSLOCTEXT("QR", "NewcomersCome", "Strangers are walking up to your camp from the {0}. They want to talk."), Way)
		: FText::Format(NSLOCTEXT("QR", "NewcomersComeFrom", "People from {1} are walking up to your camp from the {0}. They want to talk."),
			Way, FText::FromString(Theirs)));
}


void UQRNeighbourDirector::WalkOff()
{
	const AQRGameMode* Mode = Game();
	FVector Colony = FVector::ZeroVector;
	if (Mode) Mode->GetColonyAnchor(Colony);
	int32 Gone = 0;
	for (const TWeakObjectPtr<AQRRefugee>& Who : People)
	{
		AQRRefugee* Person = Who.Get();
		if (!QRNewcomers::Alive(Person)) continue;
		++Gone;
		Person->bLeaving = true;
		const FVector Here = Person->GetActorLocation();
		if (Person->Brain) Person->Brain->OrderHold(Here + (Here - Colony).GetSafeNormal2D() * QRNewcomers::GoneCm);
		Person->SetLifeSpan(QRNewcomers::GoneSeconds);
	}
	People.Reset();
	const bool bVisit = IsVisit();
	const bool bNoCamp = Record.FromCamp.IsNone() || Record.Reason == static_cast<uint8>(QRCamp::Why::Empty);
	Record.Count = 0;
	Record.Known.Reset();
	if (bVisit) return;   // they go back to where they live

	// Raiders take anybody, but a group that left no camp behind gives them
	// nobody for nothing: the story sends those again and again.
	if (bNoCamp) return;
	AQRFactionCamp* Raiders = nullptr;
	double Best = TNumericLimits<double>::Max();
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (It->Kind() != QRCamp::Kind::Splinter || It->HasFallen()) continue;
		const double Far = FVector::DistSquared2D(It->GetActorLocation(), Colony);
		if (Far < Best)
		{
			Best    = Far;
			Raiders = *It;
		}
	}
	if (Raiders) Raiders->TakeInto(Gone);
}


FString UQRNeighbourDirector::Answer(AQRCharacter* Player, int32 Action, bool& bDone)
{
	bDone = false;
	AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	FVector Here;
	if (!Mode || !World || !Player || Record.Count <= 0 || !FindWaiting(Here)) return TEXT("They are gone.");
	UQRColonyStateComponent* Colony = Mode->ColonyState;

	if (Action == QRParley::SendOn)
	{
		Record.SentAway += Record.Count;
		++Record.Answered;
		const bool bVisit = IsVisit(), bAlone = Record.Count == 1;
		if (UQRLegacyDirector* Legacy = bVisit ? UQRLegacyDirector::Get(this) : nullptr) Legacy->NoteRefused(Record.FromCamp, true);
		WalkOff();
		if (Colony) Colony->ApplyColonyMoraleEvent(QRCamp::SentAwayMorale);
		if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->Deed(QRCreed::EDeed::SentAway);
		if (bVisit)
		{
			QRNewcomers::TellAll(Mode, NSLOCTEXT("QR", "OwnSentOn", "The people who used to live here were sent away again. They go back to their own camp."));
			bDone = true;
			return TEXT("\"Right. I'll tell the others you said no.\"");
		}
		QRNewcomers::TellAll(Mode, bAlone
			? NSLOCTEXT("QR", "NewcomerSentOn", "The person at the edge of the camp was sent away. Some of the camp did not like to see it.")
			: NSLOCTEXT("QR", "NewcomersSentOn", "The people at the edge of the camp were sent away. Some of the camp did not like to see it."));
		bDone = true;
		return bAlone ? TEXT("\"There's other people out here, you know. They'll have me.\"")
			: TEXT("\"There's other people out here, you know. They'll have us.\"");
	}
	if (Action != QRParley::TakeIn) return TEXT("They did not understand that.");
	MoveIn(true);
	bDone = true;
	return TEXT("\"Thank you. Is there anything left from breakfast?\"");
}


void UQRNeighbourDirector::MoveIn(bool bAsked)
{
	AQRGameMode* Mode = Game();
	UWorld* World = GetWorld();
	if (!Mode || !World) return;
	UQRColonyStateComponent* Colony = Mode->ColonyState;
	UQRLegacyDirector* Legacy = UQRLegacyDirector::Get(this);
	const bool bVisit = IsVisit();
	AQRFactionCamp* From = CampOf(Record.FromCamp);
	const QRCamp::Kind Kind = From ? From->Kind() : QRCamp::Kind::Scavengers;
	const uint32 Dice = QRCamp::GroupSeed(GetTypeHash(Record.FromCamp.ToString()), Record.Groups);
	TArray<FString> Joined;
	const TArray<TWeakObjectPtr<AQRRefugee>> Group = MoveTemp(People);
	People.Reset();
	for (int32 I = 0; I < Group.Num(); ++I)
	{
		AQRRefugee* Was = Group[I].Get();
		if (!QRNewcomers::Alive(Was)) continue;
		const FTransform Pose(FRotator(0.0f, Was->GetActorRotation().Yaw, 0.0f), Was->GetActorLocation());
		FQRNPCAppearance Look;
		Look.Preset   = Was->Appearance.Preset;
		Look.BodyType = Was->Appearance.BodyType;
		Look.Seed     = Was->Appearance.Seed;
		const float Missing = Was->Survival->MaxHealth - Was->Survival->Health;
		const uint32 Theirs = QRCamp::GroupSeed(Dice, I);
		const FQRNPCSaveData* Known = Was->Called.IsEmpty() ? nullptr : KnownAs(Was->Called);
		// Of three who could stand there, the one this camp suits best.
		TArray<FString> Could;
		for (int32 Each = 0; !Known && Each < QRCreed::Candidates; ++Each) Could.AddUnique(QRNewcomers::Name(World, Colony, Theirs + Each * 7u));
		const UQRCampLife* Life = UQRCampLife::Get(this);
		const FString Name = Known ? Was->Called : Could[Life ? Life->WhoFits(Could) : 0];
		Was->bLeaving = true;
		Was->Destroy();

		// As the starter village makes its people: everything BeginPlay reads
		// is set before it runs.
		AQRNPCColonist* Person = World->SpawnActorDeferred<AQRNPCColonist>(AQRNPCColonist::StaticClass(), Pose, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Person) continue;
		Person->DisplayName  = FText::FromString(Name);
		Person->ColonistRole = static_cast<EQRNPCRole>(QRCamp::JobOf(Kind, Theirs));
		Person->bRecruited   = true;
		Person->SavedMorale  = QRCamp::NewcomerMorale;
		if (Known)
		{
			// The same person: what they can do, and what they thought of us.
			FQRSaveSnapshot::ApplyCareer(Person->ColonistRole, Person->Career, *Known);
			Person->Rapport     = Known->Rapport;
			Person->Need        = static_cast<EQRSurvivorNeed>(Known->SurvivorNeed);
			Person->bNeedMet    = Known->bNeedMet;
			Person->SavedMorale = QRLegacy::BackMorale;
			Person->Career.StayUntilHour = Mode->GetTotalGameHours() + QRMorale::PromiseHours;
			if (Legacy) Legacy->NoteHome(Record.FromCamp, Name);
		}
		Person->SetAppearance(Look);
		Person->FinishSpawning(Pose);
		if (Person->Survival) Person->Survival->DrainHealth(FMath::Clamp(Missing, 0.0f, Person->Survival->MaxHealth * 0.9f));
		Joined.Add(Name);
	}
	Record.TakenIn += Joined.Num();
	++Record.Answered;
	const bool bKnown = Record.Known.Num() > 0;
	if (bVisit && From && Joined.Num() > 0) From->LetGo(static_cast<QRCamp::Why>(Record.Reason), 0, Joined.Num());
	Record.Count = 0;
	Record.Known.Reset();
	if (Colony) Colony->ApplyColonyMoraleEvent(bKnown ? QRLegacy::BackCampMorale : QRCamp::TakenInMorale);
	if (From && !bVisit)
	{
		if (From->MayRaidColony()) { if (From->Sim) From->Sim->ModifyHostility(QRCamp::TakenInHeat); }
		else if (QRCamp::Talks(From->Kind())) From->ChangeTrust(QRCamp::TakenInTrust);
	}
	if (UQRCampLife* Life = bAsked && Joined.Num() > 0 ? UQRCampLife::Get(this) : nullptr) Life->Deed(QRCreed::EDeed::TookIn);
	if (Joined.Num() > 0)
	{
		const FString Last = Joined.Pop();
		const FString Names = Joined.IsEmpty() ? Last : FString::Join(Joined, TEXT(", ")) + TEXT(" and ") + Last;
		QRNewcomers::TellAll(Mode, FText::Format(!bAsked
			? NSLOCTEXT("QR", "NewcomersSettled", "Nobody answered, so they moved in    /    {0}. The camp is theirs as much as yours now.") : bKnown
			? NSLOCTEXT("QR", "OwnBack", "Back home    /    {0}. They need somewhere to sleep.")
			: NSLOCTEXT("QR", "NewcomersJoined", "Joined the camp    /    {0}. They are hungry and tired, and they need somewhere to sleep."),
			FText::FromString(Names)));
	}
}


void UQRNeighbourDirector::LostOne(AQRRefugee* Who, AQRCharacter* By)
{
	People.Remove(Who);
	const bool bVisit = IsVisit();
	Record.Count = FMath::Max(0, Record.Count - 1);
	if (Who && KnownAs(Who->Called))
	{
		if (UQRLegacyDirector* Legacy = UQRLegacyDirector::Get(this)) Legacy->NoteDead(bVisit ? Record.FromCamp : FName(), Who->Called);
		Record.Known.RemoveAll([Who](const FQRNPCSaveData& Person) { return Person.DisplayName.ToString() == Who->Called; });
	}
	const AQRGameMode* Mode = Game();
	if (!By || !Mode) return;
	if (UQRColonyStateComponent* Colony = Mode->ColonyState) Colony->ApplyColonyMoraleEvent(QRCamp::KilledMorale);
	if (UQRCampLife* Life = UQRCampLife::Get(this)) Life->Deed(QRCreed::EDeed::KilledGuest);
	QRNewcomers::TellAll(Mode, NSLOCTEXT("QR", "NewcomerKilled", "Somebody who came to ask for help was killed by one of yours. The whole camp heard it."));
}
