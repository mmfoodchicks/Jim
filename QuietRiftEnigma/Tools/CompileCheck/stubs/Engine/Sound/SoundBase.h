#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "Sound/SoundConcurrency.h"
#include "AudioForwards_Stub.h"
class USoundClass; class USoundSubmixBase; class USoundSubmix; class USoundWave; class USoundAttenuation; class USoundEffectSourcePresetChain; class UAudioPropertiesSheetAssetBase; class UCurveTable; struct FSoundAttenuationSettings; struct FSoundSubmixSendInfo; struct FSoundSourceBusSendInfo; struct FAudioParameter; struct FSoundTimecodeOffset; class FAudioDevice; enum class EBusSendType : uint8;
enum class EVirtualizationMode : uint8 { Disabled, PlayWhenSilent, Restart, SeekRestart };
class USoundBase : public UObject, public IInterface_AssetUserData
{
	UE_STUB_CLASS(USoundBase, UObject)
	USoundBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~USoundBase();
	UPROPERTY() TArray<TObjectPtr<UAssetUserData>> AssetUserData; UPROPERTY() TObjectPtr<USoundAttenuation> AttenuationSettings; UPROPERTY() TObjectPtr<UAudioPropertiesSheetAssetBase> AudioPropertiesSheet;
	UPROPERTY() uint8 bBypassVolumeScaleForPriority:1; UPROPERTY() uint8 bDebug:1; UPROPERTY() uint8 bEnableBaseSubmix:1; UPROPERTY() uint8 bEnableBusSends:1; UPROPERTY() uint8 bEnableSubmixSends:1;
	UPROPERTY() uint8 bHasConcatenatorNode:1; UPROPERTY() uint8 bHasDelayNode:1; UPROPERTY() uint8 bOverrideConcurrency:1; UPROPERTY() TArray<FSoundSourceBusSendInfo> BusSends;
	UPROPERTY() FSoundConcurrencySettings ConcurrencyOverrides; UPROPERTY() TSet<TObjectPtr<USoundConcurrency>> ConcurrencySet; TMap<Audio::FDeviceId, int32> CurrentPlayCount; UPROPERTY() float Duration; UPROPERTY() float MaxDistance;
	UPROPERTY() TArray<FSoundSourceBusSendInfo> PreEffectBusSends; UPROPERTY() float Priority; UPROPERTY() TObjectPtr<USoundClass> SoundClassObject; UPROPERTY() TObjectPtr<USoundSubmixBase> SoundSubmixObject;
	UPROPERTY() TArray<FSoundSubmixSendInfo> SoundSubmixSends; UPROPERTY() TObjectPtr<USoundEffectSourcePresetChain> SourceEffectChain; UPROPERTY() float TotalSamples; UPROPERTY() EVirtualizationMode VirtualizationMode;
	virtual bool GetAllDefaultParameters(TArray<FAudioParameter>& OutParameters) const; virtual const FSoundAttenuationSettings* GetAttenuationSettingsToApply() const; virtual UCurveTable* GetCurveData() const;
	virtual float GetDuration() const; virtual float GetMaxDistance() const; virtual float GetPitchMultiplier(); float GetPriority() const; virtual USoundClass* GetSoundClass() const;
	void GetSoundSourceBusSends(EBusSendType BusSendType, TArray<FSoundSourceBusSendInfo>& OutSends) const; virtual USoundSubmixBase* GetSoundSubmix() const; void GetSoundSubmixSends(TArray<FSoundSubmixSendInfo>& OutSends) const;
	virtual bool GetSoundWavesWithCookedAnalysisData(TArray<USoundWave*>& OutSoundWaves); virtual float GetSubtitlePriority() const; virtual float GetVolumeMultiplier(); virtual bool HasAttenuationNode() const;
	bool HasConcatenatorNode() const; virtual bool HasCookedAmplitudeEnvelopeData() const; virtual bool HasCookedFFTData() const; bool HasDelayNode() const;
	virtual bool ImplementsParameterInterface(Audio::FParameterInterfacePtr InParameterInterface) const; virtual void InitParameters(TArray<FAudioParameter>& ParametersToInit, FName InFeatureName); virtual void InitResources();
	virtual bool IsAttenuationSettingsEditable() const; virtual bool IsLooping() const; virtual bool IsOneShot() const; virtual bool IsParameterValid(const FAudioParameter& InParameter) const; virtual bool IsPlayable() const;
	virtual bool IsPlayWhenSilent() const; virtual bool IsProcedurallyGenerated() const; virtual bool ShouldApplyInteriorVolumes(); virtual bool SupportsSubtitles() const;
	virtual void AllowPropertyParsing(const FProperty& TargetProperty); virtual void IgnorePropertyParsing(const FProperty& PropertyToIgnore); virtual bool ShouldParseProperty(const FProperty& TargetProperty) const;
	virtual void AddAssetUserData(UAssetUserData* InUserData); virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const; virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
	virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
protected:
	TArray<FName> LocalAudioProperties;
	virtual float ComputeMaxDistance() const;
};
