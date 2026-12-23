// AQRCharacter for whoever plays it on this machine: keys, saved settings and
// screens, the hold behind the loading screen, and who may act at all.
#include "QRCharacter.h"
#include "QRGameMode.h"
#include "QRInputDefaults.h"
#include "QRKeys.h"
#include "QRSurvivalComponent.h"
#include "QRInventoryComponent.h"
#include "QRHotbarComponent.h"
#include "QRWeaponComponent.h"
#include "QRFPViewComponent.h"
#include "QRHotbarHUDWidget.h"
#include "QRCreativeBrowserWidget.h"
#include "QRVitalsHUDWidget.h"
#include "QRAmmoHUDWidget.h"
#include "QRScopeOverlayWidget.h"
#include "QRMissionHUDWidget.h"
#include "QRMissionDirector.h"
#include "QRUISound.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"

bool AQRCharacter::CanAct() const
{
	return Survival && !Survival->bIsDead && !bHeldForWorldBuild;
}

bool AQRCharacter::MayAct(const AActor* Who)
{
	const AQRCharacter* Me = Cast<AQRCharacter>(Who);
	return !Me || Me->CanAct();   // a colonist's pack or a depot asks nobody
}

void AQRCharacter::OnRep_HeldForWorldBuild()
{
	if (bHeldForWorldBuild) ApplyWorldBuildHoldState();
	else EndWorldBuildHold();
}

// Called by BeginPlay and by every possession. On a guest's machine the pawn
// can arrive before its controller does; it then had no bars, no saved
// settings and no keys of its own.
void AQRCharacter::SetUpForLocalPlayer()
{
	APlayerController* LocalPC = Cast<APlayerController>(GetController());
	if (bLocalPlayerSetUp || !LocalPC || !LocalPC->IsLocalController()) return;
	bLocalPlayerSetUp = true;

	// Fill any unset input action slots + build a runtime mapping context
	// with sensible defaults (WASD / mouse / F / G / Tab / 1-9 / etc).
	// If DefaultMappingContext is authored in BP it keeps higher priority.
	UQRInputDefaults::Apply(this);

	// Add the authored mapping context if there is one. Apply() already
	// pushed its runtime context at lower priority.
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPC->GetLocalPlayer()))
	{
		// Priority 100 so the authored (or promoted-runtime) default
		// context outranks the raw runtime context Apply() adds at 0.
		// The old 0-vs-50 arrangement was inverted: runtime defaults
		// silently overrode any BP-authored rebinds.
		// The player's own keys (UQRInputDefaults) win over a Blueprint's.
		const bool bRuntime = DefaultMappingContext && DefaultMappingContext->GetOuter() == this;
		if (DefaultMappingContext && (bRuntime || !QRKeys::AnyChanged()))
			Subsystem->AddMappingContext(DefaultMappingContext, 100);
	}

	// Force input back to GameOnly. AQRMainMenuGameMode leaves the PC
	// in InputModeUIOnly with the cursor visible; non-seamless OpenLevel
	// is *supposed* to give us a fresh PC but in PIE the state often
	// leaks through, leaving WASD/Tab/etc. routed to nothing.
	LocalPC->SetInputMode(FInputModeGameOnly());
	LocalPC->bShowMouseCursor       = false;
	LocalPC->SetIgnoreLookInput(false);
	LocalPC->SetIgnoreMoveInput(false);

	// Apply the persisted user settings.
	const TCHAR* Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
	float SensCfg = 1.0f;
	if (GConfig->GetFloat(Section, TEXT("MouseSensitivity"), SensCfg, GGameUserSettingsIni))
	{
		MouseSensitivityMult = FMath::Clamp(SensCfg, 0.1f, 4.0f);
	}
	float FOVCfg = 0.0f;
	if (GConfig->GetFloat(Section, TEXT("FieldOfView"), FOVCfg, GGameUserSettingsIni) && CachedView)
	{
		CachedView->BaseFOV = FMath::Clamp(FOVCfg, 60.0f, 120.0f);
	}
	float VolCfg = 1.0f;
	if (GConfig->GetFloat(Section, TEXT("MasterVolume"), VolCfg, GGameUserSettingsIni) && GEngine)
	{
		if (FAudioDevice* AD = GEngine->GetMainAudioDeviceRaw())
		{
			AD->SetTransientPrimaryVolume(FMath::Clamp(VolCfg, 0.0f, 1.0f));
		}
	}
	if (HotbarHUDClass)
	{
		HotbarHUD = CreateWidget<UQRHotbarHUDWidget>(LocalPC, HotbarHUDClass);
		if (HotbarHUD)
		{
			HotbarHUD->AddToViewport(/*ZOrder*/ 10);
			HotbarHUD->Bind(Hotbar);
		}
	}
	if (CreativeBrowserClass)
	{
		CreativeBrowser = CreateWidget<UQRCreativeBrowserWidget>(LocalPC, CreativeBrowserClass);
		if (CreativeBrowser)
		{
			CreativeBrowser->AddToViewport(/*ZOrder*/ 50);
			CreativeBrowser->SetVisibility(ESlateVisibility::Collapsed);
			CreativeBrowser->Bind(Hotbar);
		}
	}
	if (VitalsHUDClass && Survival)
	{
		VitalsHUD = CreateWidget<UQRVitalsHUDWidget>(LocalPC, VitalsHUDClass);
		if (VitalsHUD)
		{
			VitalsHUD->AddToViewport(/*ZOrder*/ 10);
			VitalsHUD->Bind(Survival);
		}
	}
	if (AmmoHUDClass && Weapon)
	{
		AmmoHUD = CreateWidget<UQRAmmoHUDWidget>(LocalPC, AmmoHUDClass);
		if (AmmoHUD)
		{
			AmmoHUD->AddToViewport(/*ZOrder*/ 10);
			AmmoHUD->Bind(Weapon, Hotbar, Inventory);
		}
	}
	if (ScopeOverlayClass && CachedView)
	{
		ScopeOverlay = CreateWidget<UQRScopeOverlayWidget>(LocalPC, ScopeOverlayClass);
		if (ScopeOverlay)
		{
			ScopeOverlay->AddToViewport(/*ZOrder*/ 400);
			ScopeOverlay->Bind(CachedView);
		}
	}
	// Mission tracker. It reads the replicated colony board; the director
	// itself only exists on the host.
	if (MissionHUDClass)
	{
		MissionHUD = CreateWidget<UQRMissionHUDWidget>(LocalPC, MissionHUDClass);
		if (MissionHUD)
		{
			MissionHUD->AddToViewport(/*ZOrder*/ 10);
			const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
			MissionHUD->Bind(GM ? GM->MissionDirector.Get() : nullptr);
		}
	}
}
