#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class FAudioDevice; class USoundBase; struct FAudioParameter;
class UAudioParameterControllerInterface : public UInterface { UE_STUB_CLASS(UAudioParameterControllerInterface, UInterface) UAudioParameterControllerInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IAudioParameterControllerInterface
{
	UE_STUB_INTERFACE(AudioParameterControllerInterface)
	virtual void ResetParameters() = 0; UFUNCTION() virtual void SetTriggerParameter(FName InName); UFUNCTION() virtual void SetBoolParameter(FName InName, bool InBool); UFUNCTION() virtual void SetBoolArrayParameter(FName InName, const TArray<bool>& InValue); UFUNCTION() virtual void SetIntParameter(FName InName, int32 InInt); UFUNCTION() virtual void SetIntArrayParameter(FName InName, const TArray<int32>& InValue);
	UFUNCTION() virtual void SetFloatParameter(FName InName, float InFloat); UFUNCTION() virtual void SetFloatArrayParameter(FName InName, const TArray<float>& InValue); UFUNCTION() virtual void SetStringParameter(FName InName, const FString& InValue); UFUNCTION() virtual void SetObjectParameter(FName InName, UObject* InValue); virtual void SetParameter(FAudioParameter&& InValue) = 0; virtual void SetParameters(TArray<FAudioParameter>&& InParameters) = 0;
};
class USoundParameterControllerInterface : public UAudioParameterControllerInterface { UE_STUB_CLASS(USoundParameterControllerInterface, UAudioParameterControllerInterface) USoundParameterControllerInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class ISoundParameterControllerInterface : public IAudioParameterControllerInterface
{
	UE_STUB_INTERFACE(SoundParameterControllerInterface)
	virtual void ResetParameters() override; virtual void SetParameter(FAudioParameter&& InValue) override; virtual void SetParameters(TArray<FAudioParameter>&& InParameters) override;
	virtual bool IsPlaying() const = 0; virtual uint64 GetInstanceOwnerID() const = 0; virtual TArray<FAudioParameter>& GetInstanceParameters() = 0; virtual FAudioDevice* GetAudioDevice() const = 0; virtual USoundBase* GetSound() = 0; virtual bool GetDisableParameterUpdatesWhilePlaying() const = 0;
};
