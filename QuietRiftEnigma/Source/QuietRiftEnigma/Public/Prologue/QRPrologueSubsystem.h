#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueSubsystem.generated.h"

class UQRPrologueCuePlayer;
class UQRSubtitleWidget;
class UQRObjectivePromptWidget;
class UQRSkipPromptWidget;
class UQRPrologueCardWidget;
class APlayerController;
class UDataTable;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRPrologueStateChanged, EQRPrologueState, OldState, EQRPrologueState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRStationEventSig, FName, StationId, EQRStationEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRPrologueBeatSig, FName, BeatId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRSequenceFinishedSig, EQRPrologueSequence, Sequence);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRSkipRequestedSig, EQRPrologueSkip, What);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRInputLockSig, bool, bLocked, bool, bAllowLook);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRShipLightsSig, EQRShipLightState, State);

// Exists in every game world (cheap). The ship map's director drives it; the surface wake pod uses its services.
UCLASS()
class QUIETRIFTENIGMA_API UQRPrologueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	static UQRPrologueSubsystem* Get(const UObject* WorldContext);

	virtual void Deinitialize() override;

	// State: only AQRPrologueDirector calls SetState.
	EQRPrologueState GetState() const { return State; }
	void SetState(EQRPrologueState NewState);
	bool IsPrologueWorld() const;            // the auth GameMode is AQRPrologueGameMode

	// Reports, from any track to the director (broadcast on the matching delegate).
	void ReportStation(FName StationId, EQRStationEvent Event);
	void ReportBeat(FName BeatId);
	void ReportSequenceFinished(EQRPrologueSequence Sequence);
	void RequestSkip(EQRPrologueSkip What);

	// Services.
	float PlayCue(FName CueId, AActor* Source = nullptr);   // returns the duration in seconds; 0 = unknown cue
	void  StopBus(EQRCueBus Bus, float FadeSeconds = 0.25f);
	void  SetBusLowPass(EQRCueBus Bus, float CutoffHz);     // 0 = off
	void  SetShipLights(EQRShipLightState NewLights);       // by PRO_Light_* tags
	void  SetInputLock(bool bLocked, bool bAllowLook);      // broadcast; the character obeys
	// Puts a standing lock back on the controller if something reset it. Whoever holds a lock calls this as it ticks.
	void  RefreshInputLock() { ApplyInputLockToController(); }
	void  SetObjective(const FText& Text);                  // empty hides
	void  ShowPrompt(const FText& Text, float Seconds = 0.f);
	void  ClearPrompt();
	void  ShowCard(const FText& Text, float Seconds, EQRCardStyle Style);
	FText ResolveKeyTokens(const FText& In) const;          // {key:Sprint}, {key:Hotbar2}, ...

	// ── Added to §11.2 (all additive) ────────────────────────────
	// One subtitle line, for callers with their own text (dialogue). Honours
	// the Subtitles / SpeakerNames / SubtitleScale settings. Speaker is a
	// passenger id, ORA, POD, PLAYER, or None for a caption.
	void  ShowSubtitle(FName Speaker, const FText& Line, float Seconds);
	void  HideCard();
	void  StopCue(FName CueId, float FadeSeconds = 0.25f);   // one looping cue, leaving the rest of its bus
	bool  IsVoicePlaying() const;                            // any VO, PA, Intercom or PlayerVO cue still sounding
	// The station whose skip is on offer (None when there is none): set by
	// ReportStation(SkipOffered), cleared when that station passes, is
	// skipped or is left. The pause menu reads it.
	FName GetSkipOfferStation() const { return SkipOfferStation; }
	bool  IsInputLocked() const { return bInputLocked; }
	bool  IsLookAllowedWhileLocked() const { return bLockAllowsLook; }
	EQRShipLightState GetShipLights() const { return Lights; }
	// Keys bound to the character's "<Name>Action" (Hotbar<N> = HotbarSlotActions[N-1]).
	TArray<FKey> GetKeysForAction(FName ActionName) const;
	// Display name for a cue or dialogue speaker id.
	FText GetSpeakerDisplayName(FName Speaker) const;
	// "Hold [key] to skip" with its bar; whoever runs a sequence feeds it each frame.
	void  ShowSkipPrompt(const FText& Text, float Fraction01);
	void  HideSkipPrompt();
	bool  IsCardShowing() const;
	void  StopAllCues(float FadeSeconds = 0.25f);
	bool  HasCue(FName CueId) const;
	// Text on every PRO_Clock sign ("MISSION DAY 2,637 · <Time>") and on a tagged lid display.
	void  SetClockText(const FString& Time);
	void  SetTaggedText(FName ActorTag, const FString& Copy);

	UPROPERTY(BlueprintAssignable) FQRPrologueStateChanged OnStateChanged;
	UPROPERTY(BlueprintAssignable) FQRStationEventSig      OnStationEvent;
	UPROPERTY(BlueprintAssignable) FQRPrologueBeatSig      OnBeat;
	UPROPERTY(BlueprintAssignable) FQRSequenceFinishedSig  OnSequenceFinished;
	UPROPERTY(BlueprintAssignable) FQRSkipRequestedSig     OnSkipRequested;
	UPROPERTY(BlueprintAssignable) FQRInputLockSig         OnInputLockChanged;
	UPROPERTY(BlueprintAssignable) FQRShipLightsSig        OnShipLightsChanged;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	EQRPrologueState State = EQRPrologueState::None;
	EQRShipLightState Lights = EQRShipLightState::Normal;
	FName SkipOfferStation;
	bool bInputLocked = false;
	bool bLockAllowsLook = true;
	bool bAlarmPhase = true;
	FTimerHandle AlarmBlinkTimer;

	UPROPERTY() TObjectPtr<UQRPrologueCuePlayer> CuePlayer;   // lazily created by PlayCue
	UPROPERTY() TObjectPtr<UQRSubtitleWidget> SubtitleWidget;
	UPROPERTY() TObjectPtr<UQRObjectivePromptWidget> ObjectiveWidget;
	UPROPERTY() TObjectPtr<UQRSkipPromptWidget> SkipWidget;
	UPROPERTY() TObjectPtr<UQRPrologueCardWidget> CardWidget;

	APlayerController* LocalController() const;
	UQRPrologueCuePlayer* EnsureCuePlayer();
	UQRObjectivePromptWidget* EnsureObjectiveWidget();
	template <class TWidget> TWidget* EnsureWidget(TObjectPtr<TWidget>& Held, int32 ZOrder);
	UDataTable* PassengerTable();
	bool bMoveIgnoreApplied = false;
	bool bLookIgnoreApplied = false;
	UPROPERTY() TObjectPtr<UDataTable> Passengers;
	bool bPassengersTried = false;
	void ApplyShipLights();
	void ApplyInputLockToController();
	void BlinkAlarm();
};
