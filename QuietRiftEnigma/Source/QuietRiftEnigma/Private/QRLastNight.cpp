// The story's last night (QRLastNightRules.h): what the choice of the council
// brings down on the camp before the dawn that counts.

#include "QRStoryDirector.h"
#include "QRFactionCamp.h"
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRCampSimComponent.h"
#include "QRLastNightRules.h"
#include "QRMissionDirector.h"
#include "QRWeatherComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace QRLastNightWorld
{
	// The nearest camp that has a reason to come and the hands for it.
	static AQRFactionCamp* Comes(const AQRGameMode& Mode)
	{
		const APawn* Host = Mode.GetHostCharacter();
		const FVector Here = Host ? Host->GetActorLocation() : FVector::ZeroVector;
		AQRFactionCamp* Best = nullptr;
		double Nearest = TNumericLimits<double>::Max();
		for (TActorIterator<AQRFactionCamp> It(Mode.GetWorld()); It; ++It)
		{
			if (!It->Sim || It->Sim->State.MilitaryStrength < QRLastNight::Raiders || !It->MayRaidColony()) continue;
			const double Away = FVector::DistSquared2D(It->GetActorLocation(), Here);
			if (Away < Nearest) { Nearest = Away; Best = *It; }
		}
		return Best;
	}
}

bool UQRStoryDirector::IsLastNight(const AQRGameMode& Mode) const
{
	return QRLastNight::Happens(QRStory::Ending(Record.Ending)) && !Record.bDawnHeld
		&& Record.CommitDay > 0 && Record.DawnJudged <= Record.CommitDay && Mode.DayNumber <= Record.CommitDay;
}

bool UQRStoryDirector::NobodySleeps(const UObject* Near)
{
	const UWorld* World = Near ? Near->GetWorld() : nullptr;
	const AQRGameMode* Mode = World ? World->GetAuthGameMode<AQRGameMode>() : nullptr;
	const UQRStoryDirector* Main = Mode && Mode->MissionDirector ? Mode->MissionDirector->GetStory() : nullptr;
	return Main && !Mode->bCreativeMode && Main->IsLastNight(*Mode) && QRLastNight::Awake(Main->Record.NightParts, Mode->GetDayProgress());
}

void UQRStoryDirector::HoldTheNight(AQRGameMode& Mode)
{
	if (!IsLastNight(Mode)) return;
	const double Progress = Mode.GetDayProgress();
	const uint8 Part = QRLastNight::Next(Record.NightParts, Progress);
	if (!Part) return;
	Record.NightParts |= Part;

	AQRFactionCamp* Camp = QRLastNightWorld::Comes(Mode);
	switch (Part)
	{
	case QRLastNight::Told:
		if (Mode.MissionDirector)
			Mode.MissionDirector->TellAll(FText::FromString(Camp
				? FString::Printf(TEXT("%s has sent people this way, and a storm is coming in behind them. Get everybody inside the walls and hold until dawn."), *Camp->Title())
				: FString(UTF8_TO_TCHAR(QRLastNight::Peace))));
		break;

	case QRLastNight::Storm:
		// A storm that is here already is storm enough.
		if (Mode.Weather && !Mode.Weather->HasActiveEvent() && QRLastNight::StormHours(Progress) > 1.0)
			Mode.Weather->TriggerWeatherEvent(QRLastNight::Magnetic(QRStory::Ending(Record.Ending)) ? EQRWeatherEvent::MagneticStorm : EQRWeatherEvent::DustStorm,
				QRLastNight::StormStrength, float(QRLastNight::StormHours(Progress)));
		break;

	case QRLastNight::Raid:
		if (Camp) Camp->Sim->ForceLaunchRaid(true);   // they set out at dusk: they are here
		break;

	default:
		break;
	}
	UE_LOG(LogTemp, Log, TEXT("[QRStory] the last night, part %d at %.2f (%s)"), int32(Part), Progress, Camp ? *Camp->Title() : TEXT("nobody comes"));
}
