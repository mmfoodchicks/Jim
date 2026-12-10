#include "QRWeatherFXManager.h"
#include "QRWeatherComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "QRHUD.h"


AQRWeatherFXManager::AQRWeatherFXManager()
{
	PrimaryActorTick.bCanEverTick = false;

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
	RefreshSubscription();
}


void AQRWeatherFXManager::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UQRWeatherComponent* Comp = BoundComp.Get())
	{
		Comp->OnWeatherEventStarted.RemoveDynamic(this, &AQRWeatherFXManager::HandleWeatherStarted);
		Comp->OnWeatherEventEnded.RemoveDynamic(this, &AQRWeatherFXManager::HandleWeatherEnded);
	}
	if (ActiveFXComp)    { ActiveFXComp->DestroyComponent();    ActiveFXComp = nullptr; }
	if (ActiveAudioComp) { ActiveAudioComp->DestroyComponent(); ActiveAudioComp = nullptr; }
	Super::EndPlay(Reason);
}


void AQRWeatherFXManager::RefreshSubscription()
{
	if (UQRWeatherComponent* Old = BoundComp.Get())
	{
		Old->OnWeatherEventStarted.RemoveDynamic(this, &AQRWeatherFXManager::HandleWeatherStarted);
		Old->OnWeatherEventEnded.RemoveDynamic(this, &AQRWeatherFXManager::HandleWeatherEnded);
	}

	BoundComp = nullptr;
	UWorld* W = GetWorld();
	if (!W) return;
	AGameStateBase* GS = W->GetGameState();
	if (!GS) return;
	UQRWeatherComponent* Comp = GS->FindComponentByClass<UQRWeatherComponent>();
	if (!Comp) return;

	Comp->OnWeatherEventStarted.AddDynamic(this, &AQRWeatherFXManager::HandleWeatherStarted);
	Comp->OnWeatherEventEnded.AddDynamic(this, &AQRWeatherFXManager::HandleWeatherEnded);
	BoundComp = Comp;
}


const FQRWeatherFXBinding* AQRWeatherFXManager::FindBinding(EQRWeatherEvent Event) const
{
	for (const FQRWeatherFXBinding& B : Bindings)
	{
		if (B.Event == Event) return &B;
	}
	return nullptr;
}


AActor* AQRWeatherFXManager::LocalPlayerCamera() const
{
	if (UWorld* W = GetWorld())
	{
		if (APlayerController* PC = W->GetFirstPlayerController())
		{
			return PC->GetPawn();
		}
	}
	return nullptr;
}


void AQRWeatherFXManager::HandleWeatherStarted(EQRWeatherEvent EventType, float Intensity)
{
	// Tear down previous FX (in case events overlap somehow). Teardown
	// only -- calling HandleWeatherEnded here would toast a false "ended".
	StopActiveFX();
	NotifyWeather(EventType, /*bStarted*/ true);

	const FQRWeatherFXBinding* B = FindBinding(EventType);
	if (!B) return;
	AActor* PlayerActor = LocalPlayerCamera();
	if (!PlayerActor) return;

	if (UNiagaraSystem* Sys = B->FX.LoadSynchronous())
	{
		ActiveFXComp = UNiagaraFunctionLibrary::SpawnSystemAttached(
			Sys, PlayerActor->GetRootComponent(), NAME_None,
			B->FXOffset, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false);
		if (ActiveFXComp)
		{
			// Scale intensity into the spawn rate via a Niagara user
			// param if it exists ("UserIntensity") — designer can wire
			// it inside the system. Missing param = no-op.
			ActiveFXComp->SetVariableFloat(TEXT("User.Intensity"), Intensity);
		}
	}

	if (USoundBase* Snd = B->AmbientLoop.LoadSynchronous())
	{
		ActiveAudioComp = UGameplayStatics::SpawnSoundAttached(
			Snd, PlayerActor->GetRootComponent(),
			NAME_None, FVector::ZeroVector, EAttachLocation::SnapToTarget,
			/*bStopWhenAttachedToDestroyed*/ true);
	}
}


void AQRWeatherFXManager::HandleWeatherEnded(EQRWeatherEvent EventType)
{
	StopActiveFX();
	NotifyWeather(EventType, /*bStarted*/ false);
}


void AQRWeatherFXManager::StopActiveFX()
{
	if (ActiveFXComp)
	{
		ActiveFXComp->Deactivate();
		ActiveFXComp->DestroyComponent();
		ActiveFXComp = nullptr;
	}
	if (ActiveAudioComp)
	{
		ActiveAudioComp->Stop();
		ActiveAudioComp->DestroyComponent();
		ActiveAudioComp = nullptr;
	}
}


void AQRWeatherFXManager::NotifyWeather(EQRWeatherEvent EventType, bool bStarted) const
{
	FText Msg;
	switch (EventType)
	{
	case EQRWeatherEvent::DustStorm:
		Msg = bStarted ? NSLOCTEXT("QR", "WxDustOn", "A dust storm is rolling in.")
		               : NSLOCTEXT("QR", "WxDustOff", "The dust storm has passed.");
		break;
	case EQRWeatherEvent::AcidRain:
		Msg = bStarted ? NSLOCTEXT("QR", "WxAcidOn", "Acid rain is falling.")
		               : NSLOCTEXT("QR", "WxAcidOff", "The acid rain has stopped.");
		break;
	case EQRWeatherEvent::VentEruption:
		Msg = bStarted ? NSLOCTEXT("QR", "WxVentOn", "A vent eruption has begun.")
		               : NSLOCTEXT("QR", "WxVentOff", "The vent eruption has died down.");
		break;
	case EQRWeatherEvent::HeatWave:
		Msg = bStarted ? NSLOCTEXT("QR", "WxHeatOn", "A heat wave has set in.")
		               : NSLOCTEXT("QR", "WxHeatOff", "The heat wave has broken.");
		break;
	case EQRWeatherEvent::IceFog:
		Msg = bStarted ? NSLOCTEXT("QR", "WxFogOn", "An ice fog is settling in.")
		               : NSLOCTEXT("QR", "WxFogOff", "The ice fog has lifted.");
		break;
	case EQRWeatherEvent::MagneticStorm:
		Msg = bStarted ? NSLOCTEXT("QR", "WxMagOn", "A magnetic storm is building.")
		               : NSLOCTEXT("QR", "WxMagOff", "The magnetic storm has passed.");
		break;
	default:
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[QRWeatherFX] %s"), *Msg.ToString());
	if (UWorld* W = GetWorld())
	{
		if (APlayerController* PC = W->GetFirstPlayerController())
		{
			if (AQRHUD* HUD = Cast<AQRHUD>(PC->GetHUD()))
			{
				HUD->PushNotification(Msg, 5.0f, false);
			}
		}
	}
}
