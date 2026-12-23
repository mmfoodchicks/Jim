#include "QRCampMoves.h"
#include "QRCampHomeRules.h"
#include "QRCampMoveRules.h"
#include "QRCampPeople.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCapitalOutpost.h"
#include "QRCharacter.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRLegacyDirector.h"
#include "QRMapRules.h"
#include "QRMissionDirector.h"
#include "QRMissionErrand.h"
#include "QRMissionQuests.h"
#include "QROutpostRules.h"
#include "QRVanguardColony.h"
#include "QRWorldGenSubsystem.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace QRCampMoving
{
	static bool PlayerWithin(const UWorld* World, const FVector& At, double Cm)
	{
		double Near = 1.0e12;
		return QRMissionErrand::NearestPlayer(World, At, Near) && Near < Cm;
	}

	// "The raider hideout in the west", to start a sentence with.
	static FText Caps(const AQRFactionCamp& Camp)
	{
		FString Name = Camp.DisplayName.ToString();
		if (!Name.IsEmpty()) Name[0] = FChar::ToUpper(Name[0]);
		return FText::FromString(Name);
	}

	static FText Compass(const FVector& From, const FVector& To)
	{
		return FText::FromString(ANSI_TO_TCHAR(QRMap::Compass(QRMap::BearingDeg(
			QRMap::EastOf(To.X) - QRMap::EastOf(From.X), QRMap::NorthOf(To.Y) - QRMap::NorthOf(From.Y)))));
	}

	static uint32 WorldSeed(const UWorld* World)
	{
		const UQRWorldGenSubsystem* Grid = World ? World->GetSubsystem<UQRWorldGenSubsystem>() : nullptr;
		return Grid ? static_cast<uint32>(Grid->WorldSeed) : 0u;
	}
}


UQRCampMoves* UQRCampMoves::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return nullptr;
	UQRCampMoves* Found = Mode->FindComponentByClass<UQRCampMoves>();
	if (!Found && !Mode->IsActorBeingDestroyed())
	{
		Found = NewObject<UQRCampMoves>(Mode, TEXT("CampMoves"));
		Found->RegisterComponent();
	}
	return Found;
}


AQRGameMode* UQRCampMoves::Game() const { return Cast<AQRGameMode>(GetOwner()); }


void UQRCampMoves::Tell(const FText& Line) const
{
	const AQRGameMode* Mode = Game();
	if (Mode && Mode->MissionDirector) Mode->MissionDirector->TellAll(Line);
}


void UQRCampMoves::Look()
{
	const AQRGameMode* Mode = Game();
	if (!Mode || !GetWorld() || Mode->IsWorldBuildActive()) return;
	const double Now = Mode->GetTotalGameHours();
	if (LastLook < 0.0 || Now < LastLook) LastLook = Now;
	if (Now - LastLook < QRCampMove::LookHours) return;
	const float Hours = static_cast<float>(FMath::Min(Now - LastLook, 48.0));
	LastLook = Now;
	TendPosts(Hours);
	TendCamps(Hours, Now);
}


// ── The capital's posts ─────────────────────────────────────────

void UQRCampMoves::TendPosts(float Hours)
{
	const AQRGameMode* Mode = Game();
	const AQRVanguardColony* Capital = Mode->VanguardConcordat.Get();
	const AQRFactionCamp* Home = AQRFactionCamp::Garrison(this);
	// Without the Director, or on his word, nobody sends people out there.
	if (!Capital || (Home && (Home->OnTerms() || Home->ImrieFate != static_cast<uint8>(QRCampHome::Fate::InOffice)))) return;
	Record.Budget = FMath::Min(Record.Budget + QROutpost::Budget(Hours / 24.0f, Capital->HostilityScore), QROutpost::WakeDays[QROutpost::RingCount - 1]);
	FVector Colony = Capital->GetActorLocation();
	Mode->GetColonyAnchor(Colony);

	AQRCapitalOutpost* Next = nullptr;
	double Nearest = 0.0;
	for (TActorIterator<AQRCapitalOutpost> It(GetWorld()); It; ++It)
	{
		// The clock of a lost one runs in any case; one a look comes back.
		const float Lost = It->LostFor(Hours);
		const uint32 Dice = GetTypeHash(It->PostId.ToString()) ^ QRCampMoving::WorldSeed(GetWorld());
		if (Lost > 0.0f && Lost >= QROutpost::BackAfterHours(Dice))
		{
			It->Man();
			Tell(FText::Format(NSLOCTEXT("QR", "PostBack", "The capital has moved back into its {0}, {1}."),
				FText::FromString(It->OutpostName.ToString().ToLower()), FText::FromString(QRMissionErrand::Roughly(Colony, It->GetActorLocation()))));
			return;
		}
		if (!It->bEmpty || QRCampMoving::PlayerWithin(GetWorld(), It->GetActorLocation(), QROutpost::LeaveCm)) continue;
		const double Far = FVector::DistSquared2D(It->GetActorLocation(), Colony);
		if (!Next || Far < Nearest) { Next = *It; Nearest = Far; }
	}
	if (!Next) return;
	const float Price = QROutpost::WakeDays[FMath::Clamp(Next->Tier(), 0, QROutpost::RingCount - 1)];
	if (Record.Budget < Price) return;
	Record.Budget -= Price;
	Next->Man();
	Tell(FText::Format(NSLOCTEXT("QR", "PostManned", "The capital has put people into an empty {0}, {1}."),
		FText::FromString(Next->OutpostName.ToString().ToLower()), FText::FromString(QRMissionErrand::Roughly(Colony, Next->GetActorLocation()))));
}


// ── The other camps ─────────────────────────────────────────────

void UQRCampMoves::TendCamps(float Hours, double Now)
{
	using namespace QRCampMove;
	const UQRMissionQuests* Quests = UQRMissionQuests::Get(this);
	const bool bMayMove = Now - Record.LastHour >= GapHours;
	AQRFactionCamp* Mover = nullptr;
	EWhat What = EWhat::Nothing;
	int32 Talkers = 0;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		Talkers += QRCamp::Talks(It->Kind()) && !It->IsOurOwn() && !It->HasFallen();

	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		const UQRCampSimComponent* Sim = It->Sim;
		if (!Sim || It->HasFallen() || It->IsOurOwn() || It->Kind() == QRCamp::Kind::Concordat) continue;
		const FQRCampState& S = Sim->State;
		const float Food = Sim->StoredDays(QRCamp::Food);
		float& Hungry  = Record.Hungry.FindOrAdd(Sim->CampId);
		float& Crowded = Record.Crowded.FindOrAdd(Sim->CampId);
		Hungry  = Food < HungryBelowDays ? Hungry + Hours : 0.0f;
		Crowded = S.Population >= CrowdedAt ? Crowded + Hours : 0.0f;
		if (!bMayMove || S.DeployedMilitary > 0 || (It->Folk && It->Folk->OnAlarm()) ||
			(Quests && Quests->Concerns(Sim->CampId)) || QRCampMoving::PlayerWithin(GetWorld(), It->GetActorLocation(), UnseenM * 100.0)) continue;
		const double* Last = Record.Moved.Find(Sim->CampId);
		if (Last && Now - *Last < RestHours) continue;
		const bool bRaiders = !QRCamp::Talks(It->Kind());
		// The story and the trade need somebody to deal with.
		const EWhat Wants = Choose(!bRaiders && Talkers > 2 && Hungry >= HungryHours,
			Flees(bRaiders, Sim->TrainPauseHours > 0.0f, !It->IsLeaderAlive(), S.Population, QRCamp::FallenAt),
			Crowded >= CrowdedHours && Food >= TakesInAboveDays && Record.Splits < MostFounded && !(bRaiders && Record.bRaidersSplit));
		if (Wants != EWhat::Nothing && (What == EWhat::Nothing || Wants < What)) { Mover = *It; What = Wants; }
	}
	if (!Mover) return;
	if (What == EWhat::Join) Join(*Mover, false, Now);
	else Settle(*Mover, What == EWhat::Flee, Now);
}


bool UQRCampMoves::Join(AQRFactionCamp& From, bool bForced, double Now)
{
	AQRFactionCamp* Host = nullptr;
	double Best = QRCampMove::JoinM * 100.0;
	const int32 Many = From.Sim->State.Population;
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
	{
		if (*It == &From || !It->Sim || It->HasFallen() || It->IsOurOwn() || !QRCamp::Talks(It->Kind())) continue;
		const double Cm = FVector::Dist2D(It->GetActorLocation(), From.GetActorLocation());
		if (Cm >= Best || !QRCampMove::TakesIn(It->Sim->State.Population, It->Sim->PopulationCap,
			bForced ? QRCampMove::TakesInAboveDays : It->Sim->StoredDays(QRCamp::Food), Many)) continue;
		Best = Cm;
		Host = *It;
	}
	if (!Host) return false;
	From.Empty();
	Host->TakeInto(Many);
	Record.LastHour = Now;
	Record.Moved.Add(Host->Sim->CampId, Now);
	Tell(FText::Format(NSLOCTEXT("QR", "CampJoined", "{0} had nothing left to eat. They have moved in with {1}."),
		QRCampMoving::Caps(From), Host->DisplayName));
	UE_LOG(LogTemp, Log, TEXT("[QRCampMoves] %s joined %s with %d"), *From.Sim->CampId.ToString(), *Host->Sim->CampId.ToString(), Many);
	return true;
}


// All of them pack up, or a third founds a second place.
bool UQRCampMoves::Settle(AQRFactionCamp& From, bool bAll, double Now)
{
	using namespace QRCampMove;
	UWorld* World = GetWorld();
	const FVector Old = From.GetActorLocation();
	FVector Colony = Old, At = FVector::ZeroVector;
	Game()->GetColonyAnchor(Colony);
	const uint32 Seed = QRCampMoving::WorldSeed(World) ^ 0x3C0F0D5Eu;
	const int32 Number = Record.Founded.Num() + 1;
	const FVector2D Rings[] = { FVector2D(NearM, FarM) };
	bool bFound = false;
	for (int32 Try = 0; Try < 5 && !bFound; ++Try)
		bFound = UQRLegacyDirector::FreeGround(World, Old, Rings, QRCamp::GroupSeed(Seed, Number * 8 + Try), At) &&
			FVector::Dist2D(At, Colony) >= FromColonyM * 100.0;
	if (!bFound) return false;

	UQRCampSimComponent* Sim = From.Sim;
	Sim->EnsureStores();
	const int32 People = Sim->State.Population;
	const int32 Going  = bAll ? People : Leavers(People);
	const uint32 Dice  = QRCamp::GroupSeed(Seed, Number);
	FQRFoundedCampSaveData Row;
	Row.CampId     = FName(*FString::Printf(TEXT("Camp_Far_%d"), Number));
	Row.Location   = At;
	Row.Yaw        = static_cast<float>(Dice % 360u);
	Row.Kind       = From.KindId;
	Row.Leadership = 2.0f + static_cast<float>(Dice % 61u) / 10.0f;
	AQRFactionCamp* Camp = Raise(Row);
	if (!Camp || !Camp->Sim) return false;
	Record.Founded.Add(Row);

	// They think of us as they did before, and take their share of the stores.
	FQRCampSaveData Mind;
	From.CaptureNeighbour(Mind);
	const float Share = People > 0 ? static_cast<float>(Going) / static_cast<float>(People) : 1.0f;
	Mind.Food      *= Share;
	Mind.Water     *= Share;
	Mind.Medicine  *= Share;
	Mind.Goods.Reset();
	Mind.Spoils.Reset();
	Mind.ShelfDay   = 0;
	Mind.HungerLeft = Mind.Leaving = Mind.GateKeeper = 0;
	Mind.TrainPause = Mind.Provoked = Mind.GateShutHours = 0.0f;
	Mind.bMet       = bAll && Mind.bMet;
	Mind.Dealings   = bAll ? Mind.Dealings : 0;
	Camp->RestoreNeighbour(Mind);
	FQRCampState& New = Camp->Sim->State;
	New.Population       = Going;
	New.MilitaryStrength = FMath::Min(Going, bAll ? Sim->State.MilitaryStrength : Sim->State.MilitaryStrength / 3);
	New.Resources        = Sim->State.Resources * Share;
	New.Hostility        = Sim->State.Hostility;
	New.HoursSinceLastDefeat = Sim->State.HoursSinceLastDefeat;

	const bool bRaiders = !QRCamp::Talks(From.Kind());
	const bool bKnown = From.HasMet() || QRMissionErrand::Known(World, Old);
	if (bAll)
	{
		From.Empty();
		if (bKnown) Tell(FText::Format(NSLOCTEXT("QR", "CampFled", "{0} is empty. The tracks go {1}."), QRCampMoving::Caps(From), QRCampMoving::Compass(Old, At)));
	}
	else
	{
		Sim->State.Population       -= Going;
		Sim->State.MilitaryStrength -= New.MilitaryStrength;
		Sim->State.Resources        -= New.Resources;
		for (float& Store : Sim->State.Stock) Store *= 1.0f - Share;
		++Record.Splits;
		Record.bRaidersSplit |= bRaiders;
		if (bKnown && !bRaiders)
		{
			QRMissionErrand::Draw(World, QRMap::EMark::Camp, At, Camp->Title());
			Tell(FText::Format(NSLOCTEXT("QR", "CampSplit", "{0} got too crowded. Some of them have started a second one, {1}. It's on your map."),
				QRCampMoving::Caps(From), FText::FromString(QRMissionErrand::Roughly(Colony, At))));
		}
		else if (bKnown) Tell(FText::Format(NSLOCTEXT("QR", "RaidersSplit", "There are fewer people at {0}. The rest have gone {1} with their tents."),
			From.DisplayName, QRCampMoving::Compass(Old, At)));
	}
	Record.LastHour = Now;
	Record.Moved.Add(Row.CampId, Now);
	Record.Moved.Add(Sim->CampId, Now);
	Record.Crowded.Remove(Sim->CampId);
	UE_LOG(LogTemp, Log, TEXT("[QRCampMoves] %d of %d went from %s to %s at %s"), Going, People, *Sim->CampId.ToString(), *Row.CampId.ToString(), *At.ToCompactString());
	return true;
}


AQRFactionCamp* UQRCampMoves::Raise(const FQRFoundedCampSaveData& Row) const
{
	const FTransform Pose(FRotator(0.0f, Row.Yaw, 0.0f), Row.Location);
	AQRFactionCamp* Camp = GetWorld()->SpawnActorDeferred<AQRFactionCamp>(AQRFactionCamp::StaticClass(), Pose, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Camp) return nullptr;
	Camp->PlacedKind = Row.Kind;
	if (Camp->Sim)
	{
		Camp->Sim->CampId = Row.CampId;
		Camp->Sim->FallbackLeadership = Row.Leadership;
	}
	Camp->FinishSpawning(Pose);
	return Camp;
}


void UQRCampMoves::Restore(const FQRCampMovesSaveData& In)
{
	UWorld* World = GetWorld();
	if (!World) return;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
	{
		if (It->Sim && Record.Founded.ContainsByPredicate([&It](const FQRFoundedCampSaveData& Row) { return Row.CampId == It->Sim->CampId; })) It->Destroy();
	}
	Record   = In;
	LastLook = -1.0;
	for (const FQRFoundedCampSaveData& Row : Record.Founded) Raise(Row);
}


FString UQRCampMoves::Force(const FString& What)
{
	const AQRGameMode* Mode = Game();
	if (!Mode) return TEXT("Only on the host.");
	const double Now = Mode->GetTotalGameHours();
	if (What == TEXT("posts"))
	{
		Record.Budget = QROutpost::WakeDays[QROutpost::RingCount - 1];
		TendPosts(400.0f);
		return TEXT("The capital looked at its posts.");
	}
	const bool bJoin = What == TEXT("join"), bFlee = What == TEXT("flee"), bSplit = What == TEXT("split");
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It && (bJoin || bFlee || bSplit); ++It)
	{
		if (!It->Sim || It->HasFallen() || It->IsOurOwn() || It->Kind() == QRCamp::Kind::Concordat || QRCamp::Talks(It->Kind()) == bFlee) continue;
		if (bJoin ? Join(**It, true, Now) : Settle(**It, bFlee, Now)) return FString::Printf(TEXT("Done: %s."), *It->Sim->CampId.ToString());
	}
	FString Out = FString::Printf(TEXT("budget %.1f days, %d founded, %d splits"), Record.Budget, Record.Founded.Num(), Record.Splits);
	for (TActorIterator<AQRCapitalOutpost> It(GetWorld()); It; ++It)
		Out += FString::Printf(TEXT("\n%s: %s"), *It->PostId.ToString(), It->bEmpty ? TEXT("empty") : It->IsBurned() ? TEXT("burned") : It->bIsDestroyed ? TEXT("lost") : TEXT("held"));
	for (TActorIterator<AQRFactionCamp> It(GetWorld()); It; ++It)
		if (It->Sim) Out += FString::Printf(TEXT("\n%s: %d people%s"), *It->Sim->CampId.ToString(), It->Sim->State.Population, It->HasFallen() ? TEXT(", gone") : TEXT(""));
	return Out;
}


namespace QRCampMoving
{
	static void Command(const TArray<FString>& Args, UWorld* World)
	{
		UQRCampMoves* Moves = UQRCampMoves::Get(World);
		const FString Said = Moves ? Moves->Force(Args.IsEmpty() ? FString() : Args[0]) : FString(TEXT("Only on the host."));
		UE_LOG(LogTemp, Display, TEXT("[QRCampMoves] %s"), *Said);
	}

	static FAutoConsoleCommandWithWorldAndArgs ConsoleCommand(
		TEXT("qr.CampMoves"),
		TEXT("The capital's posts and the other camps (host only). Without a word: how they stand. posts: the capital mans the next one. join, flee, split: a camp does it now."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Command));
}
