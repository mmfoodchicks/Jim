#pragma once
#include "CoreMinimal.h"
#include "AudioDeviceHandle.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundConcurrency.h"
class FAudioDevice; class FAudioEffectsManager; class FReferenceCollector; class UAudioComponent; class UReverbEffect; class USoundBase; class USoundClass; class USoundConcurrency; class USoundMix; class USoundSubmix; class USoundSubmixBase; class USoundWave; class UWorld; class AActor; struct FActiveSound; struct FAudioParameter; struct FWaveInstance; class FSoundSource; class FOutputDevice; class FExec;
class FAudioDevice
{
public:
	FAudioDevice(); virtual ~FAudioDevice();
	struct FCreateComponentParams { FCreateComponentParams(); FCreateComponentParams(UWorld* World, AActor* Actor = nullptr); FCreateComponentParams(AActor* Actor); FCreateComponentParams(FAudioDevice* AudioDevice); USoundAttenuation* AttenuationSettings; TSet<USoundConcurrency*> ConcurrencySet; bool bAutoDestroy; bool bPlay; bool bStopWhenOwnerDestroyed; void SetLocation(FVector Location); };
	Audio::FDeviceId DeviceID; int32 SampleRate;
	static UAudioComponent* CreateComponent(USoundBase* Sound, const FCreateComponentParams& Params);
	void ActivateReverbEffect(UReverbEffect* ReverbEffect, FName TagName, float Priority, float Volume, float FadeTime); void ClearSoundMixClassOverride(USoundMix* InSoundMix, USoundClass* InSoundClass, float FadeOutTime);
	void ClearSoundMixModifier(USoundMix* SoundMix); void ClearSoundMixModifiers(); void DeactivateReverbEffect(FName TagName); virtual void FadeIn(); virtual void FadeOut();
	void Flush(UWorld* WorldToFlush, bool bClearActivatedReverb); double GetAudioClock() const; virtual double GetAudioTime() const; bool GetListenerPosition(int32 ListenerIndex, FVector& OutPosition, bool bAllowOverride) const;
	int32 GetMaxChannels() const; int32 GetMaxSources() const; virtual int32 GetNumActiveSources() const; float GetPrimaryVolume() const; float GetSampleRate() const;
	FSoundClassProperties* GetSoundClassCurrentProperties(USoundClass* InSoundClass); float GetTransientPrimaryVolume() const; void InvalidateCachedInteriorVolumes() const; bool IsAudioDeviceMuted() const;
	bool IsHRTFEnabledForAll() const;
	void PlaySoundAtLocation(USoundBase* Sound, UWorld* World, float VolumeMultiplier, float PitchMultiplier, float StartTime, const FVector& Location, const FRotator& Rotation, USoundAttenuation* AttenuationSettings, USoundConcurrency* Concurrency, TArray<FAudioParameter>&& Params, const AActor* OwningActor);
	void PlaySoundAtLocation(USoundBase* Sound, UWorld* World, float VolumeMultiplier, float PitchMultiplier, float StartTime, const FVector& Location, const FRotator& Rotation, USoundAttenuation* AttenuationSettings, USoundConcurrency* ConcurrencySettings, const TArray<FAudioParameter>* Params, const AActor* OwningActor);
	void PopSoundMixModifier(USoundMix* SoundMix, bool bIsPassive); void PushSoundMixModifier(USoundMix* SoundMix, bool bIsPassive, bool bIsRetrigger); void SetBaseSoundMix(USoundMix* SoundMix); void SetDeviceMuted(bool bMuted);
	void SetGlobalPitchModulation(float PitchScale, float TimeSec); void SetHRTFEnabledForAll(bool InbHRTFEnabledForAll);
	void SetListener(UWorld* World, int32 InListenerIndex, const FTransform& ListenerTransform, float InDeltaSeconds);
	void SetSoundMixClassOverride(USoundMix* InSoundMix, USoundClass* InSoundClass, float Volume, float Pitch, float FadeInTime, bool bApplyToChildren); void SetTransientPrimaryVolume(float TransientPrimaryVolume);
	void StopActiveSound(uint64 AudioComponentID, const FString* EventLogID); void StopActiveSound(FActiveSound* ActiveSound, const FString* EventLogID); virtual void StopAllSounds(bool bShouldStopUISounds);
	void Suspend(bool bGameTicking); void Update(bool bGameTicking);
protected:
	float PlatformAudioHeadroom; float PrimaryVolume; float TransientPrimaryVolume;
};
