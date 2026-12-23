#include "QRDaysPass.h"
#include "QRCampRules.h"
#include "QRCampSimComponent.h"
#include "QRCharacter.h"
#include "QRColonyActorIndex.h"
#include "QRCrashSiteActor.h"
#include "QRDepotActor.h"
#include "QRDifficultyRules.h"
#include "QRFactionCamp.h"
#include "QRGameMode.h"
#include "QRGameState.h"
#include "QRMissionDirector.h"
#include "QRResearchComponent.h"
#include "QRSaveTypes.h"
#include "QRScavengedRules.h"
#include "QRVanguardColony.h"
#include "QRImrieRules.h"
#include "QRWorldItem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace QRDaysPassLocal
{
	// The nearest player on foot or horseback, as far as the crow flies.
	static double NearestPlayer(const UWorld& World, const FVector& At, AQRCharacter** Who = nullptr)
	{
		double Best = 1.0e12;
		for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* Controller = It->Get();
			AQRCharacter* Player = Controller ? Cast<AQRCharacter>(Controller->GetPawn()) : nullptr;
			if (!Player) continue;
			const double Away = FVector::Dist2D(Player->GetActorLocation(), At);
			if (Away >= Best) continue;
			Best = Away;
			if (Who) *Who = Player;
		}
		return Best;
	}
}


void QRDaysPass::Imrie(AQRGameMode& Mode, float Hours, FQRNeighbourSaveData& Record)
{
	AQRVanguardColony* Capital = Mode.VanguardConcordat;
	UWorld* World = Mode.GetWorld();
	if (!Capital || !World) return;
	// Dead, held or on terms (QRCampHome::Fate): he says nothing any more.
	if (const AQRFactionCamp* Home = AQRFactionCamp::Garrison(&Mode); Home && (Home->ImrieFate != 0 || Home->bStoodDown)) return;

	// What the colony has learned of the Remnant since the last look.
	int32 Known = 0;
	for (const char* Id : QRImrie::Studies)
	{
		if (Mode.Research && Mode.Research->IsTechUnlocked(FName(ANSI_TO_TCHAR(Id)))) ++Known;
	}
	if (Record.CapitalStudies >= 0 && Known > Record.CapitalStudies)
	{
		Capital->RaiseHostility(QRImrie::PerStudy * (Known - Record.CapitalStudies));
	}
	Record.CapitalStudies = Known;

	UQRCampSimComponent* Garrison = nullptr;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
	{
		if (It->Kind() == QRCamp::Kind::Concordat && It->MayRaidColony()) { Garrison = It->Sim; break; }
	}

	QRImrie::Mood Mood;
	Mood.Anger  = Capital->HostilityScore;
	Mood.Since  = Capital->HoursSinceLastDirectRaid;
	Mood.Quiet  = Record.CapitalQuiet;
	Mood.Before = Record.CapitalBefore;
	Mood.Notice = Record.CapitalNotice;
	Mood.Told   = Record.CapitalTold;
	const float Before = Mood.Anger;
	const QRImrie::Beat Beat = QRImrie::Tick(Mood, Hours, Garrison && Garrison->State.MilitaryStrength >= QRImrie::GuardLeast);

	FText Line;
	bool bAlarm = false;
	switch (Beat)
	{
	case QRImrie::Beat::Warn:
		Line = NSLOCTEXT("QR", "ImrieWarns", "Radio, the Concordat    /    \"This is Director Imrie, of the Concordat. Your settlement has been on my desk three times this month. Whatever it is you are doing at our posts and at the stones, I would ask you to stop. Thank you.\"");
		break;
	case QRImrie::Beat::Last:
		Line = NSLOCTEXT("QR", "ImrieLast", "Radio, the Concordat    /    \"Imrie again. I have a note here that I asked you. My guard has been told to get ready. If I hear nothing more from you I shall stand them down, and I would much prefer to.\"");
		bAlarm = true;
		break;
	case QRImrie::Beat::Forgotten:
		Line = NSLOCTEXT("QR", "ImrieForgets", "The Concordat's radio no longer mentions the colony. Director Imrie has let the matter rest.");
		break;
	case QRImrie::Beat::Come:
	{
		const int32 Many = QRImrie::Guard(Before, QRDifficulty::Threat(AQRGameState::DifficultyOf(World)));
		if (Garrison->LaunchGuard(Many, QRImrie::MarchShare))
		{
			Line = NSLOCTEXT("QR", "ImrieComes", "Director Imrie has sent his own guard. They come straight here and they do not turn back.");
			bAlarm = true;
		}
		else
		{
			// No way to reach the colony: he keeps his anger and tries again.
			Mood.Anger = Before;
			Mood.Told  = 2;
		}
		break;
	}
	default: break;
	}
	Capital->HostilityScore           = FMath::Clamp(Mood.Anger, 0.0f, 100.0f);
	Capital->HoursSinceLastDirectRaid = Mood.Since;
	Record.CapitalQuiet  = Mood.Quiet;
	Record.CapitalBefore = Capital->HostilityScore;
	Record.CapitalNotice = Mood.Notice;
	Record.CapitalTold   = static_cast<uint8>(Mood.Told);
	if (Line.IsEmpty()) return;
	UE_LOG(LogTemp, Log, TEXT("[QRImrie] beat %d, anger %.0f"), int32(Beat), Capital->HostilityScore);
	if (bAlarm) Mode.BroadcastColonyAlert(Line);
	else if (Mode.MissionDirector) Mode.MissionDirector->TellAll(Line);
}


void QRDaysPass::Wrecks(AQRGameMode& Mode, double Now, float Hours, FQRNeighbourSaveData& Record)
{
	UWorld* World = Mode.GetWorld();
	if (!World) return;

	// Whoever comes to a wreck others have been at sees it.
	for (FQRPickedSaveData& Row : Record.Picked)
	{
		if (Row.bTold || Row.Taken <= 0) continue;
		AQRCharacter* Who = nullptr;
		if (QRDaysPassLocal::NearestPlayer(*World, Row.Place, &Who) > QRScavenged::TellCm || !Who) continue;
		Row.bTold = true;
		Who->NotifyHUD(NSLOCTEXT("QR", "WreckPicked", "Tracks everywhere, and a cold fire. Somebody has been here before you, and has taken what was easy to carry."));
	}

	Record.PickHours += float(QRScavenged::Counted(Now - Hours, Now));
	if (Record.PickHours < 1.0f) return;
	const double Step = Record.PickHours;
	Record.PickHours = 0.0f;

	TArray<FVector, TInlineAllocator<8>> Camps;
	for (TActorIterator<AQRFactionCamp> It(World); It; ++It)
	{
		if (!It->HasFallen() && (It->Kind() == QRCamp::Kind::Scavengers || It->Kind() == QRCamp::Kind::Splinter))
			Camps.Add(It->GetActorLocation());
	}
	// Theirs: round the camp, every depot, and the wreck they woke in.
	TArray<FVector, TInlineAllocator<8>> Ours = { Mode.GetStartAnchor() };
	if (FVector Colony; Mode.GetColonyAnchor(Colony)) Ours.Add(Colony);
	for (const AQRDepotActor* Depot : UQRColonyActorIndex::Depots(World)) Ours.Add(Depot->GetActorLocation());

	TArray<AQRCrashSiteActor*, TInlineAllocator<32>> Sites;
	for (TActorIterator<AQRCrashSiteActor> It(World); It; ++It) Sites.Add(*It);

	TArray<AQRWorldItem*> Gone;
	for (TActorIterator<AQRWorldItem> It(World); It; ++It)
	{
		AQRWorldItem* Thing = *It;
		if (!Thing->bWreckLoot || !IsValid(Thing) || QRScavenged::Left(TCHAR_TO_ANSI(*Thing->ItemId.ToString()))) continue;
		const FVector At = Thing->GetActorLocation();
		if (Ours.ContainsByPredicate([&At](const FVector& Home) { return FVector::DistSquared2D(At, Home) < FMath::Square(QRScavenged::OursCm); })) continue;
		const bool bByCamp = Camps.ContainsByPredicate([&At](const FVector& Camp) { return FVector::DistSquared2D(At, Camp) < FMath::Square(QRScavenged::CampCm); });
		if (FMath::FRand() >= QRScavenged::Gone(Step, bByCamp)) continue;
		if (QRDaysPassLocal::NearestPlayer(*World, At) < QRScavenged::SeenCm) continue;
		Gone.Add(Thing);
	}
	for (AQRWorldItem* Thing : Gone)
	{
		const FVector At = Thing->GetActorLocation();
		const AQRCrashSiteActor* Nearest = nullptr;
		double Least = FMath::Square(15000.0);
		for (const AQRCrashSiteActor* Site : Sites)
		{
			const double Away = FVector::DistSquared2D(Site->GetActorLocation(), At);
			if (Away < Least) { Least = Away; Nearest = Site; }
		}
		Thing->Destroy();
		if (!Nearest) continue;
		const FGuid Id = Nearest->GetWreckGuid();
		FQRPickedSaveData* Row = Record.Picked.FindByPredicate([&Id](const FQRPickedSaveData& Old) { return Old.Wreck == Id; });
		if (!Row)
		{
			Row = &Record.Picked.AddDefaulted_GetRef();
			Row->Wreck = Id;
			Row->Place = Nearest->GetActorLocation();
		}
		++Row->Taken;
	}
	if (Gone.Num() > 0) UE_LOG(LogTemp, Log, TEXT("[QRWreck] %d thing(s) carried off by others"), Gone.Num());
}


void QRDaysPass::Capture(const AQRGameMode& Mode, FQRNeighbourSaveData& Out)
{
	const AQRVanguardColony* Capital = Mode.VanguardConcordat;
	if (!Capital) return;
	Out.CapitalAnger = Capital->HostilityScore;
	Out.CapitalSince = Capital->HoursSinceLastDirectRaid;
}


bool QRDaysPass::Restore(AQRGameMode& Mode, const FQRNeighbourSaveData& Record)
{
	AQRVanguardColony* Capital = Mode.VanguardConcordat;
	if (!Capital) return false;
	Capital->HostilityScore           = FMath::Clamp(Record.CapitalAnger, 0.0f, 100.0f);
	Capital->HoursSinceLastDirectRaid = FMath::Max(0.0f, Record.CapitalSince);
	return true;
}
