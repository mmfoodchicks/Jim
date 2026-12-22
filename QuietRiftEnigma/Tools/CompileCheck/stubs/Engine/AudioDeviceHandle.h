#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
class FAudioDevice; class UWorld; namespace Audio { using FDeviceId = uint32; }
class FAudioDeviceHandle
{
public:
	FAudioDeviceHandle(); FAudioDeviceHandle(const FAudioDeviceHandle& Other); FAudioDeviceHandle(FAudioDeviceHandle&& Other); FAudioDeviceHandle& operator=(const FAudioDeviceHandle& Other); FAudioDeviceHandle& operator=(FAudioDeviceHandle&& Other); ~FAudioDeviceHandle();
	const FAudioDevice& operator*() const; FAudioDevice& operator*(); const FAudioDevice* operator->() const; FAudioDevice* operator->(); explicit operator bool() const; bool operator==(const FAudioDeviceHandle& Other) const; bool operator==(const FAudioDevice*& Other) const; bool operator==(FAudioDevice*& Other) const; bool operator==(const Audio::FDeviceId& Other) const; explicit operator FAudioDevice*() const; explicit operator Audio::FDeviceId() const;
	FAudioDevice* GetAudioDevice() const; Audio::FDeviceId GetDeviceID() const; TWeakObjectPtr<UWorld> GetWorld() const; bool IsValid() const; void Reset();
protected:
	FAudioDevice* Device; Audio::FDeviceId DeviceId; TWeakObjectPtr<UWorld> World;
};
