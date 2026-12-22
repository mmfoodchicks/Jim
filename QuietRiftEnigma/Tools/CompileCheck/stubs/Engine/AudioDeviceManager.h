#pragma once
#include "CoreMinimal.h"
#include "AudioDeviceHandle.h"
class FAudioDevice; class FReferenceCollector; class USoundClass; class USoundMix; class USoundSubmixBase; class USoundWave; class UWorld;
class FAudioDeviceManager
{
public:
	FAudioDeviceManager(); ~FAudioDeviceManager(); static FAudioDeviceManager* Get(); static bool Initialize(); static void Shutdown(); static FAudioDevice* GetAudioDeviceFromWorldContext(const UObject* WorldContextObject); const FAudioDeviceHandle& GetMainAudioDeviceHandle() const; FAudioDevice* GetMainAudioDeviceRaw() const; Audio::FDeviceId GetMainAudioDeviceID() const; FAudioDeviceHandle GetActiveAudioDevice(); FAudioDeviceHandle GetAudioDevice(Audio::FDeviceId InDeviceID); FAudioDevice* GetAudioDeviceRaw(Audio::FDeviceId InDeviceID); const FAudioDevice* GetAudioDeviceRaw(Audio::FDeviceId InDeviceID) const; bool IsValidAudioDevice(Audio::FDeviceId DeviceID) const; void SetActiveDevice(uint32 InAudioDeviceHandle); void SetSoloDevice(Audio::FDeviceId InAudioDeviceHandle); uint8 GetNumActiveAudioDevices() const; TArray<FAudioDevice*> GetAudioDevices() const; TArray<UWorld*> GetWorldsUsingAudioDevice(const Audio::FDeviceId& InID) const; void RegisterSoundClass(USoundClass* SoundClass); void UnregisterSoundClass(USoundClass* SoundClass); void RemoveSoundMix(USoundMix* SoundMix); void FreeResource(USoundWave* SoundWave); void UpdateActiveAudioDevices(bool bGameTicking); void AddReferencedObjects(FReferenceCollector& Collector);
};
