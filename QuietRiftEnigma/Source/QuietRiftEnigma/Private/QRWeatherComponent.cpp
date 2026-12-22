#include "QRWeatherComponent.h"
#include "QRGameplayTags.h"
#include "QRGameState.h"
#include "QRPowerPiece.h"
#include "QRSaveTypes.h"
#include "QRWeatherRules.h"
#include "Net/UnrealNetwork.h"

namespace QRWeatherLocal
{
	static QRWeather::ESky SkyOf(EQRWeatherEvent Event) { return QRWeather::ESky(uint8(Event)); }
	constexpr float SpireLookHours = 0.25f;

	// A spire that is up and joined to something; a gale or a calm is no matter.
	static bool SpireTurns(const UObject* Context)
	{
		const UQRPowerGridSubsystem* Grid = UQRPowerGridSubsystem::Get(Context);
		if (!Grid) return false;
		for (const TWeakObjectPtr<AQRPowerPiece>& Entry : Grid->GetPieces())
			if (const AQRPowerPiece* Piece = Entry.Get())
				if (Piece->bLive && Piece->GetKind() == QRPower::Kind::Wind) return true;
		return false;
	}
}

UQRWeatherComponent::UQRWeatherComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQRWeatherComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRWeatherComponent, ActiveWeatherEvent);
	DOREPLIFETIME(UQRWeatherComponent, EventIntensity);
	DOREPLIFETIME(UQRWeatherComponent, ActiveWeatherTag);
	DOREPLIFETIME(UQRWeatherComponent, NextEvent);
	DOREPLIFETIME(UQRWeatherComponent, NextIntensity);
	DOREPLIFETIME(UQRWeatherComponent, SignStage);
	DOREPLIFETIME(UQRWeatherComponent, bSpireTurns);
	DOREPLIFETIME(UQRWeatherComponent, EndsAtHour);
	DOREPLIFETIME(UQRWeatherComponent, NextAtHour);
}

void UQRWeatherComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && GetOwner()->HasAuthority() && NextEvent == EQRWeatherEvent::None && !HasActiveEvent()) PlanNext();
}

float UQRWeatherComponent::HourNow() const
{
	const AQRGameState* Clock = Cast<AQRGameState>(GetOwner());
	return Clock ? (float(Clock->GetDayNumber() - 1) + Clock->GetDayProgress()) * 24.0f : 0.0f;
}

float UQRWeatherComponent::HoursLeft() const   { return FMath::Max(0.0f, EndsAtHour - HourNow()); }
float UQRWeatherComponent::HoursToNext() const { return FMath::Max(0.0f, NextAtHour - HourNow()); }

void UQRWeatherComponent::Stamp()
{
	// Moves only when the clock was turned under it, or it was planned anew.
	const float Now = HourNow();
	const float Ends = HasActiveEvent() ? Now + EventRemainingHours : 0.0f;
	const float Next = HasActiveEvent() ? 0.0f : Now + HoursUntilNextEvent;
	if (FMath::Abs(Ends - EndsAtHour) > 0.2f) EndsAtHour = Ends;
	if (FMath::Abs(Next - NextAtHour) > 0.2f) NextAtHour = Next;
}

void UQRWeatherComponent::PlanNext()
{
	HoursUntilNextEvent = FMath::FRandRange(MinIntervalHours, FMath::Max(MinIntervalHours, MaxIntervalHours));
	const AQRGameState* Clock = Cast<AQRGameState>(GetOwner());
	const float Starts = FMath::Frac((Clock ? Clock->GetDayProgress() : 0.0f) + HoursUntilNextEvent / 24.0f);
	NextEvent = EQRWeatherEvent(uint8(QRWeather::Pick(FMath::FRand(), Starts >= 0.5f, QRWeatherLocal::SkyOf(LastEvent))));
	NextIntensity = QRWeather::StrengthOf(FMath::FRand());
	NextDurationHours = FMath::FRandRange(QRWeather::ShortestHours, QRWeather::LongestHours);
	SignStage = 0;
	Stamp();
}

void UQRWeatherComponent::Begin(EQRWeatherEvent EventType, float Intensity, float DurationHours)
{
	ActiveWeatherEvent  = EventType;
	EventIntensity      = FMath::Clamp(Intensity, 0.0f, 1.0f);
	EventRemainingHours = FMath::Max(DurationHours, 0.1f);
	ActiveWeatherTag    = EventTypeToTag(EventType);
	SignStage           = 0;
	Stamp();
	UE_LOG(LogTemp, Log, TEXT("[QRWeather] %s, strength %.2f, %.1f game hours"),
		ANSI_TO_TCHAR(QRWeather::Name(QRWeatherLocal::SkyOf(EventType))), EventIntensity, EventRemainingHours);
	OnWeatherEventStarted.Broadcast(ActiveWeatherEvent, EventIntensity);
}

void UQRWeatherComponent::TriggerWeatherEvent(EQRWeatherEvent EventType, float Intensity, float DurationHours)
{
	EndWeatherEvent();
	if (EventType != EQRWeatherEvent::None) Begin(EventType, Intensity, DurationHours);
}

void UQRWeatherComponent::EndWeatherEvent()
{
	if (ActiveWeatherEvent == EQRWeatherEvent::None) return;

	LastEvent           = ActiveWeatherEvent;
	ActiveWeatherEvent  = EQRWeatherEvent::None;
	EventIntensity      = 0.0f;
	EventRemainingHours = 0.0f;
	ActiveWeatherTag    = FGameplayTag();
	PlanNext();
	OnWeatherEventEnded.Broadcast(LastEvent);
}

void UQRWeatherComponent::AdvanceByHours(float GameHoursElapsed)
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) return;
	Passed = FPassed();

	// A night slept through can hold the end of one storm and more: walk
	// through it, do not jump.
	float Left = GameHoursElapsed;
	for (int32 Turn = 0; Left > 0.0f && Turn < 8; ++Turn)
	{
		const bool bStorm = HasActiveEvent();
		float& Clock = bStorm ? EventRemainingHours : HoursUntilNextEvent;
		const float Step = FMath::Min(Left, FMath::Max(0.0f, Clock));
		if (bStorm)
		{
			Passed.Kind = ActiveWeatherEvent;
			Passed.Strength = EventIntensity;
			Passed.Hours += Step;
		}
		Clock -= Step;
		Left  -= Step;
		if (Clock > 0.0f) break;
		if (bStorm) EndWeatherEvent();
		else if (NextEvent == EQRWeatherEvent::None) PlanNext();
		else Begin(NextEvent, NextIntensity, NextDurationHours);
	}
	ReadSigns(GameHoursElapsed);
	Stamp();
}

void UQRWeatherComponent::ReadSigns(float GameHoursElapsed)
{
	SpireLook -= GameHoursElapsed;
	if (SpireLook <= 0.0f)
	{
		SpireLook = QRWeatherLocal::SpireLookHours;
		bSpireTurns = QRWeatherLocal::SpireTurns(this);
	}
	if (HasActiveEvent()) return;
	// What was read once stays read, also when the spire stops.
	SignStage = FMath::Max(SignStage, uint8(QRWeather::SignAt(HoursUntilNextEvent, bSpireTurns)));
}

float UQRWeatherComponent::GetTemperatureModifier() const
{
	return QRWeather::On(QRWeatherLocal::SkyOf(ActiveWeatherEvent), EventIntensity, 0.0f, 0.0f).Shift;
}

void UQRWeatherComponent::Capture(FQRWeatherSaveData& Out) const
{
	Out.bSet           = true;
	Out.Now            = ActiveWeatherEvent;
	Out.Strength       = EventIntensity;
	Out.HoursLeft      = EventRemainingHours;
	Out.Last           = LastEvent;
	Out.Next           = NextEvent;
	Out.NextStrength   = NextIntensity;
	Out.NextLastsHours = NextDurationHours;
	Out.HoursUntilNext = HoursUntilNextEvent;
}

void UQRWeatherComponent::Restore(const FQRWeatherSaveData& Saved)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Saved.bSet) return;
	if (HasActiveEvent())
	{
		const EQRWeatherEvent Was = ActiveWeatherEvent;
		ActiveWeatherEvent = EQRWeatherEvent::None;
		EventIntensity = EventRemainingHours = 0.0f;
		ActiveWeatherTag = FGameplayTag();
		OnWeatherEventEnded.Broadcast(Was);
	}
	LastEvent           = Saved.Last;
	NextEvent           = Saved.Next;
	NextIntensity       = FMath::Clamp(Saved.NextStrength, 0.0f, 1.0f);
	NextDurationHours   = Saved.NextLastsHours;
	HoursUntilNextEvent = FMath::Max(0.0f, Saved.HoursUntilNext);
	SignStage           = 0;
	SpireLook           = 0.0f;
	if (Saved.Now != EQRWeatherEvent::None && Saved.HoursLeft > 0.0f) Begin(Saved.Now, Saved.Strength, Saved.HoursLeft);
	else if (NextEvent == EQRWeatherEvent::None) PlanNext();
}

FGameplayTag UQRWeatherComponent::EventTypeToTag(EQRWeatherEvent Event) const
{
	switch (Event)
	{
	case EQRWeatherEvent::DustStorm:     return QRGameplayTags::Weather_DustStorm;
	case EQRWeatherEvent::AcidRain:      return QRGameplayTags::Weather_AcidRain;
	case EQRWeatherEvent::VentEruption:  return QRGameplayTags::Weather_VentEruption;
	case EQRWeatherEvent::HeatWave:      return QRGameplayTags::Weather_HeatWave;
	case EQRWeatherEvent::IceFog:        return QRGameplayTags::Weather_IceFog;
	case EQRWeatherEvent::MagneticStorm: return QRGameplayTags::Weather_MagneticStorm;
	default: return FGameplayTag();
	}
}

void UQRWeatherComponent::OnRep_ActiveWeatherEvent()
{
	// A guest hears the same two announcements the server makes.
	if (HeardEvent != EQRWeatherEvent::None) OnWeatherEventEnded.Broadcast(HeardEvent);
	HeardEvent = ActiveWeatherEvent;
	if (HeardEvent != EQRWeatherEvent::None) OnWeatherEventStarted.Broadcast(HeardEvent, EventIntensity);
}
