#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/SceneComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundParameterControllerInterface.h"
#include "AudioForwards_Stub.h"
// forward declarations: found by compiling alone
struct FSoundSubmixSendInfo;
class FAudioDevice; class UAudioComponent; class USoundBase; class USoundClass; class USoundConcurrency; class USoundEffectSourcePresetChain; class USoundSubmixBase; class USoundSourceBus; class USoundWave; class UAudioBus; class USoundModulatorBase; class UQuartzClockHandle; struct FAudioParameter; struct FSoundWaveSpectralData; struct FSoundWaveEnvelopeDataPerSound; struct FSoundWaveSpectralDataPerSound; struct FSubtitleCue; struct FQuartzQuantizationBoundary; struct FActiveSound;
enum class EAudioFaderCurve : uint8 { Linear, Logarithmic, SCurve, Sin, Count };
enum class EAudioComponentPlayState : uint8 { Playing, Stopped, Paused, FadingIn, FadingOut, Count };
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAudioFinished); DECLARE_MULTICAST_DELEGATE_OneParam(FOnAudioFinishedNative, UAudioComponent*);
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnQueueSubtitles, const TArray<struct FSubtitleCue>&, Subtitles, float, CueDuration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAudioPlayStateChanged, EAudioComponentPlayState, PlayState); DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAudioPlayStateChangedNative, const UAudioComponent*, EAudioComponentPlayState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAudioVirtualizationChanged, bool, bIsVirtualized); DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAudioVirtualizationChangedNative, const UAudioComponent*, bool);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAudioPlaybackPercent, const class USoundWave*, PlayingSoundWave, const float, PlaybackPercent); DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnAudioPlaybackPercentNative, const UAudioComponent*, const USoundWave*, const float);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAudioSingleEnvelopeValue, const class USoundWave*, PlayingSoundWave, const float, EnvelopeValue); DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnAudioSingleEnvelopeValueNative, const UAudioComponent*, const USoundWave*, const float);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnAudioMultiEnvelopeValue, const float, AverageEnvelopeValue, const float, MaxEnvelope, const int32, NumWaveInstances); DECLARE_MULTICAST_DELEGATE_FourParams(FOnAudioMultiEnvelopeValueNative, const UAudioComponent*, const float, const float, const int32);
class UAudioComponent : public USceneComponent, public ISoundParameterControllerInterface
{
	UE_STUB_CLASS(UAudioComponent, USceneComponent)
	UAudioComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UAudioComponent();
	int32 ActiveCount; UPROPERTY() FSoundAttenuationSettings AttenuationOverrides; UPROPERTY() TObjectPtr<USoundAttenuation> AttenuationSettings; UPROPERTY() FName AudioComponentUserID; uint32 AudioDeviceID;
	UPROPERTY() EAttachmentRule AutoAttachLocationRule; UPROPERTY() TWeakObjectPtr<USceneComponent> AutoAttachParent; UPROPERTY() EAttachmentRule AutoAttachRotationRule; UPROPERTY() EAttachmentRule AutoAttachScaleRule;
	UPROPERTY() FName AutoAttachSocketName; UPROPERTY() uint8 bAllowSpatialization:1; uint8 bAlwaysPlay:1; UPROPERTY() uint8 bAutoDestroy:1; UPROPERTY() uint8 bAutoManageAttachment:1; UPROPERTY() uint8 bCanPlayMultipleInstances:1;
	uint8 bCenterChannelOnly:1; UPROPERTY() uint8 bDisableParameterUpdatesWhilePlaying:1; UPROPERTY() uint8 bEnableHighPassFilter:1; UPROPERTY() uint8 bEnableLowPassFilter:1; uint8 bIgnoreForFlushing:1; uint8 bIsDryPreviewPlayback:1;
	uint8 bIsFadingOut:1; uint8 bIsMusic:1; uint8 bIsPaused:1; uint8 bIsPreviewSound:1; UPROPERTY() uint8 bIsUISound:1; uint8 bIsVirtualized:1; UPROPERTY() uint8 bOverrideAttenuation:1; UPROPERTY() uint8 bOverridePriority:1;
	UPROPERTY() uint8 bOverrideSubtitlePriority:1; uint8 bPreviewComponent:1; uint8 bReverb:1; UPROPERTY() uint8 bShouldRemainActiveIfDropped:1; UPROPERTY() uint8 bStopWhenOwnerDestroyed:1; UPROPERTY() uint8 bSuppressSubtitles:1;
	UPROPERTY() TSet<TObjectPtr<USoundConcurrency>> ConcurrencySet; UPROPERTY() TArray<FAudioParameter> DefaultParameters; UPROPERTY() int32 EnvelopeFollowerAttackTime; UPROPERTY() int32 EnvelopeFollowerReleaseTime;
	float FadeInTimeDuration; UPROPERTY() float HighPassFilterFrequency; UPROPERTY() TArray<FAudioParameter> InstanceParameters; UPROPERTY() float LowPassFilterFrequency; UPROPERTY() float OcclusionCheckInterval;
	UPROPERTY() FOnAudioFinished OnAudioFinished; FOnAudioFinishedNative OnAudioFinishedNative; UPROPERTY() FOnAudioMultiEnvelopeValue OnAudioMultiEnvelopeValue; FOnAudioMultiEnvelopeValueNative OnAudioMultiEnvelopeValueNative;
	UPROPERTY() FOnAudioPlaybackPercent OnAudioPlaybackPercent; FOnAudioPlaybackPercentNative OnAudioPlaybackPercentNative; UPROPERTY() FOnAudioPlayStateChanged OnAudioPlayStateChanged;
	FOnAudioPlayStateChangedNative OnAudioPlayStateChangedNative; UPROPERTY() FOnAudioSingleEnvelopeValue OnAudioSingleEnvelopeValue; FOnAudioSingleEnvelopeValueNative OnAudioSingleEnvelopeValueNative;
	UPROPERTY() FOnAudioVirtualizationChanged OnAudioVirtualizationChanged; FOnAudioVirtualizationChangedNative OnAudioVirtualizationChangedNative; UPROPERTY() FOnQueueSubtitles OnQueueSubtitles; UPROPERTY() float PitchModulationMax;
	UPROPERTY() float PitchModulationMin; UPROPERTY() float PitchMultiplier; UPROPERTY() float Priority; UPROPERTY() TObjectPtr<USoundBase> Sound; UPROPERTY() TObjectPtr<USoundClass> SoundClassOverride;
	UPROPERTY() TObjectPtr<USoundEffectSourcePresetChain> SourceEffectChain; UPROPERTY() float SubtitlePriority; float TimeAudioComponentPlayed; UPROPERTY() float VolumeModulationMax; UPROPERTY() float VolumeModulationMin;
	UPROPERTY() float VolumeMultiplier;
	static UAudioComponent* GetAudioComponentFromID(uint64 AudioComponentID); static void PlaybackCompleted(uint64 AudioComponentID, bool bFailedToStart);
	UFUNCTION() void AdjustAttenuation(const FSoundAttenuationSettings& InAttenuationSettings);
	UFUNCTION() void AdjustVolume(float AdjustVolumeDuration, float AdjustVolumeLevel, const EAudioFaderCurve FadeCurve = EAudioFaderCurve::Linear);
	void AdjustVolumeInternal(float AdjustVolumeDuration, float AdjustVolumeLevel, bool bIsFadeOut, EAudioFaderCurve FadeCurve); UFUNCTION() bool BP_GetAttenuationSettingsToApply(FSoundAttenuationSettings& OutAttenuationSettings);
	UFUNCTION() virtual void FadeIn(float FadeInDuration, float FadeVolumeLevel = 1.0f, float StartTime = 0.0f, const EAudioFaderCurve FadeCurve = EAudioFaderCurve::Linear);
	UFUNCTION() virtual void FadeOut(float FadeOutDuration, float FadeVolumeLevel, const EAudioFaderCurve FadeCurve = EAudioFaderCurve::Linear); const TObjectPtr<USoundAttenuation> GetAttenuationSettingsAsset() const;
	const FSoundAttenuationSettings* GetAttenuationSettingsToApply() const; uint64 GetAudioComponentID() const; FName GetAudioComponentUserID() const; UFUNCTION() bool GetCookedEnvelopeData(float& OutEnvelopeData);
	UFUNCTION() bool GetCookedEnvelopeDataForAllPlayingSounds(TArray<FSoundWaveEnvelopeDataPerSound>& OutEnvelopeData);
	UFUNCTION() bool GetCookedFFTData(const TArray<float>& FrequenciesToGet, TArray<FSoundWaveSpectralData>& OutSoundWaveSpectralData);
	UFUNCTION() bool GetCookedFFTDataForAllPlayingSounds(TArray<FSoundWaveSpectralDataPerSound>& OutSoundWaveSpectralData); uint32 GetLastPlayOrder() const; UFUNCTION() EAudioComponentPlayState GetPlayState() const;
	UFUNCTION() bool HasCookedAmplitudeEnvelopeData() const; UFUNCTION() bool HasCookedFFTData() const; UFUNCTION() bool IsVirtualized() const; UFUNCTION() virtual void Play(float StartTime = 0.0f);
	UFUNCTION() void SetAttenuationOverrides(const FSoundAttenuationSettings& InAttenuationOverrides); UFUNCTION() void SetAttenuationSettings(USoundAttenuation* InAttenuationSettings);
	UFUNCTION() void SetAudioBusSendPostEffect(UAudioBus* AudioBus, float AudioBusSendLevel); UFUNCTION() void SetAudioBusSendPreEffect(UAudioBus* AudioBus, float AudioBusSendLevel); void SetFadeInComplete();
	UFUNCTION() void SetHighPassFilterEnabled(bool InHighPassFilterEnabled); UFUNCTION() void SetHighPassFilterFrequency(float InHighPassFilterFrequency); void SetIsVirtualized(bool bInIsVirtualized);
	UFUNCTION() void SetLowPassFilterEnabled(bool InLowPassFilterEnabled); UFUNCTION() void SetLowPassFilterFrequency(float InLowPassFilterFrequency); UFUNCTION() void SetOutputToBusOnly(bool bInOutputToBusOnly);
	UFUNCTION() void SetOverrideAttenuation(bool bInOverrideAttenuation); UFUNCTION() void SetPaused(bool bPause); UFUNCTION() void SetPitchMultiplier(float NewPitchMultiplier);
	void SetPlaybackTimes(const TMap<uint32, float>& InSoundWavePlaybackTimes); UFUNCTION() void SetSound(USoundBase* NewSound); UFUNCTION() void SetSourceBusSendPostEffect(USoundSourceBus* SoundSourceBus, float SourceBusSendLevel);
	UFUNCTION() void SetSourceBusSendPreEffect(USoundSourceBus* SoundSourceBus, float SourceBusSendLevel); void SetSourceEffectChain(USoundEffectSourcePresetChain* InSourceEffectChain);
	UFUNCTION() void SetSubmixSend(USoundSubmixBase* Submix, float SendLevel); UFUNCTION() void SetUISound(bool bInUISound); UFUNCTION() void SetVolumeMultiplier(float NewVolumeMultiplier);
	UFUNCTION() void SetWaveParameter(FName InName, USoundWave* InWave); UFUNCTION() virtual void Stop(); UFUNCTION() void StopDelayed(float DelayTime); virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const;
	virtual void OnUpdateTransform(EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport); virtual void Activate(bool bReset); virtual const UObject* AdditionalStatObject() const; virtual void Deactivate();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason); virtual bool IsReadyForOwnerToAutoDestroy() const; virtual void OnRegister(); virtual void OnUnregister(); virtual FAudioDevice* GetAudioDevice() const;
	virtual bool GetDisableParameterUpdatesWhilePlaying() const; virtual uint64 GetInstanceOwnerID() const; virtual TArray<FAudioParameter>& GetInstanceParameters(); virtual USoundBase* GetSound();
	UFUNCTION() virtual bool IsPlaying() const; virtual void ResetParameters(); UFUNCTION() virtual void SetBoolParameter(FName InName, bool InBool); UFUNCTION() virtual void SetFloatParameter(FName InName, float InFloat);
	UFUNCTION() virtual void SetIntParameter(FName InName, int32 InInt);
protected:
	uint64 AudioComponentID; uint8 bDidAutoAttach:1; bool bShouldSourceBufferListenerZeroBuffer; uint32 LastSoundPlayOrder; TArray<FSoundSubmixSendInfo> PendingSubmixSends; float RetriggerTimeSinceLastUpdate;
	float RetriggerUpdateInterval; FVector SavedAutoAttachRelativeLocation; FRotator SavedAutoAttachRelativeRotation; FVector SavedAutoAttachRelativeScale3D;
	void UpdateSpriteTexture(); virtual void ProcessCommand(const Audio::FQuartzQueueCommandData& InQueueCommandData);
};
