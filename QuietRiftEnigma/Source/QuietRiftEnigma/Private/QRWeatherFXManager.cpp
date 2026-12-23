#include "QRWeatherFXManager.h"
#include "QRCharacter.h"
#include "QRSky.h"
#include "QRWeatherComponent.h"
#include "QRWeatherRules.h"
#include "QRWorldEdge.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "QRHUD.h"

namespace QRWeatherShow
{
	constexpr float LookSeconds = 0.5f;
	constexpr float InsideVolume = 0.35f;
	constexpr float AheadVolume  = 0.30f;   // the wind before the storm
	static QRWeather::ESky SkyOf(EQRWeatherEvent Event) { return QRWeather::ESky(uint8(Event)); }
}


AQRWeatherFXManager::AQRWeatherFXManager()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates     = true;    // nothing on it changes: a guest just gets one
	bAlwaysRelevant = true;

	// Default bindings from Fab content already in the project, so the
	// weather sim's events are visible and audible with no designer
	// setup. Soft paths: a missing asset loads null and is skipped.
	auto Bind = [this](EQRWeatherEvent E, const TCHAR* FXPath, const TCHAR* SoundPath, FVector Offset)
	{
		FQRWeatherFXBinding B;
		B.Event = E;
		if (FXPath)    B.FX          = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(FXPath));
		if (SoundPath) B.AmbientLoop = TSoftObjectPtr<USoundBase>(FSoftObjectPath(SoundPath));
		B.FXOffset = Offset;
		Bindings.Add(B);
	};
	const TCHAR* Rain = TEXT("/Game/Free_Sounds_Pack/cue/Ambient_Rain_Moderate_Loop_1_Cue.Ambient_Rain_Moderate_Loop_1_Cue");
	const TCHAR* Wind = TEXT("/Game/Free_Sounds_Pack/cue/Ambient_Wind_Loop_1_Cue.Ambient_Wind_Loop_1_Cue");
	Bind(EQRWeatherEvent::AcidRain,      TEXT("/Game/ScifiJungle/Effects/NS_Rain.NS_Rain"),                     Rain,    FVector(0, 0, 600));
	Bind(EQRWeatherEvent::DustStorm,     TEXT("/Game/ScifiJungle/Effects/NS_MovingDust.NS_MovingDust"),         Wind,    FVector::ZeroVector);
	Bind(EQRWeatherEvent::VentEruption,  TEXT("/Game/DeepWaterStation/Niagara/NS_Dust.NS_Dust"),                Wind,    FVector::ZeroVector);
	Bind(EQRWeatherEvent::IceFog,        TEXT("/Game/ScifiJungle/Effects/NS_DustyParticles.NS_DustyParticles"), Wind,    FVector::ZeroVector);
	Bind(EQRWeatherEvent::MagneticStorm, nullptr,                                                               Wind,    FVector::ZeroVector);
	Bind(EQRWeatherEvent::HeatWave,      nullptr,                                                               nullptr, FVector::ZeroVector);
}


void AQRWeatherFXManager::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) return;
	GetWorldTimerManager().SetTimer(LookTimer, this, &AQRWeatherFXManager::Look, QRWeatherShow::LookSeconds, true);
}


void AQRWeatherFXManager::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(LookTimer);
	Hide(0.0f);
	Super::EndPlay(Reason);
}


const FQRWeatherFXBinding* AQRWeatherFXManager::FindBinding(EQRWeatherEvent Event) const
{
	return Bindings.FindByPredicate([Event](const FQRWeatherFXBinding& B) { return B.Event == Event; });
}


void AQRWeatherFXManager::Look()
{
	const UQRWeatherComponent* Sky = QRSky::Over(this);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Me = PC && PC->IsLocalController() ? PC->GetPawn() : nullptr;
	if (!Sky || !Me)
	{
		Hide(0.0f);
		return;
	}
	const AQRCharacter* Mine = Cast<AQRCharacter>(Me);
	if (!Mine || !Mine->IsHeldForWorldBuild()) Say(*Sky);   // not behind the loading screen

	// Out at the rim it blows whatever the sky does, unless the sky is worse.
	const float Rim = QRWorldEdge::Dust(this, Me->GetActorLocation());
	const bool bRim = Rim > 0.0f && !(Sky->HasActiveEvent() && Sky->EventIntensity > Rim);
	const bool bAhead = !bRim && !Sky->HasActiveEvent() && Sky->SignStage == uint8(QRWeather::ESign::Sky);
	const EQRWeatherEvent Want = bRim ? EQRWeatherEvent::DustStorm : bAhead ? Sky->NextEvent : Sky->ActiveWeatherEvent;
	const float Strength = bRim ? Rim : bAhead ? Sky->NextIntensity : Sky->EventIntensity;
	if (Want != Shown || bAhead != bShownFaint || ShownOn.Get() != Me)
	{
		// The wind from before carries on into its storm.
		Hide(ShownOn.Get() == Me ? 3.0f : 0.0f);
		if (Want != EQRWeatherEvent::None) Show(Want, Strength, bAhead, Me);
	}
	if (Shown == EQRWeatherEvent::None) return;

	const bool bInside = QRSky::Cover(GetWorld(), Me->GetActorLocation(), Me) >= 1.0f;
	if (ActiveFXComp)
	{
		ActiveFXComp->SetVisibility(!bInside);
		if (FMath::Abs(Strength - Thick) > 0.05f)
		{
			Thick = Strength;
			ActiveFXComp->SetVariableFloat(TEXT("User.Intensity"), Thick);
		}
	}
	const float Volume = (bAhead ? QRWeatherShow::AheadVolume : bRim ? FMath::Lerp(QRWeatherShow::AheadVolume, 1.0f, Rim) : 1.0f)
		* (bInside ? QRWeatherShow::InsideVolume : 1.0f);
	if (ActiveAudioComp && !FMath::IsNearlyEqual(Volume, Loud, 0.02f))
	{
		ActiveAudioComp->AdjustVolume(0.8f, Volume);
		Loud = Volume;
	}
}


void AQRWeatherFXManager::Say(const UQRWeatherComponent& Sky)
{
	using namespace QRWeatherShow;
	if (Sky.ActiveWeatherEvent != SaidEvent)
	{
		if (Sky.ActiveWeatherEvent != EQRWeatherEvent::None)
			Tell(ANSI_TO_TCHAR(QRWeather::Start(SkyOf(Sky.ActiveWeatherEvent))), 9.0f);
		else
			Tell(ANSI_TO_TCHAR(QRWeather::End(SkyOf(SaidEvent))), 5.0f);
		SaidEvent = Sky.ActiveWeatherEvent;
	}
	if (Sky.SignStage > SaidSign)
	{
		const QRWeather::ESky Next = SkyOf(Sky.NextEvent);
		if (Sky.SignStage == uint8(QRWeather::ESign::Sky)) Tell(ANSI_TO_TCHAR(QRWeather::Sign(Next)), 9.0f);
		else Tell(FString::Printf(TEXT("The wind spire feels %s, about %d hours out."), *QRSky::Named(Next, Sky.NextIntensity),
			FMath::Max(1, FMath::RoundToInt32(Sky.HoursToNext()))), 7.0f);
	}
	SaidSign = Sky.SignStage;
}


void AQRWeatherFXManager::Tell(const FString& Copy, float Seconds) const
{
	UE_LOG(LogTemp, Log, TEXT("[QRWeatherFX] %s"), *Copy);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (AQRHUD* HUD = PC ? Cast<AQRHUD>(PC->GetHUD()) : nullptr) HUD->PushNotification(FText::FromString(Copy), Seconds, false);
}


void AQRWeatherFXManager::Show(EQRWeatherEvent Event, float Strength, bool bOnlySound, APawn* On)
{
	Shown       = Event;
	bShownFaint = bOnlySound;
	ShownOn     = On;
	Loud        = 1.0f;
	Thick       = Strength;
	const FQRWeatherFXBinding* B = FindBinding(Event);
	if (!B || !On) return;

	if (UNiagaraSystem* Sys = bOnlySound ? nullptr : B->FX.LoadSynchronous())
	{
		ActiveFXComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
			Sys, On->GetRootComponent(), NAME_None,
			B->FXOffset, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false);
		// Scale intensity into the spawn rate via a Niagara user param if it
		// exists; a missing param is a no-op.
		if (ActiveFXComp) ActiveFXComp->SetVariableFloat(TEXT("User.Intensity"), Strength);
	}
	if (USoundBase* Snd = B->AmbientLoop.LoadSynchronous())
	{
		ActiveAudioComp = UGameplayStatics::SpawnSoundAttached(
			Snd, On->GetRootComponent(),
			NAME_None, FVector::ZeroVector, EAttachLocation::SnapToTarget,
			/*bStopWhenAttachedToDestroyed*/ true);
		if (ActiveAudioComp)
		{
			Loud = bOnlySound ? QRWeatherShow::AheadVolume : 1.0f;
			ActiveAudioComp->FadeIn(4.0f, Loud);
		}
	}
}


void AQRWeatherFXManager::Hide(float FadeSeconds)
{
	Shown       = EQRWeatherEvent::None;
	bShownFaint = false;
	ShownOn     = nullptr;
	if (ActiveFXComp)
	{
		ActiveFXComp->Deactivate();
		ActiveFXComp->DestroyComponent();
		ActiveFXComp = nullptr;
	}
	if (ActiveAudioComp)
	{
		// Fading out ends in a stop, and a stopped one destroys itself.
		if (FadeSeconds > 0.0f) ActiveAudioComp->FadeOut(FadeSeconds, 0.0f);
		else
		{
			ActiveAudioComp->Stop();
			ActiveAudioComp->DestroyComponent();
		}
		ActiveAudioComp = nullptr;
	}
}
