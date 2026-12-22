#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "Sound/AudioOutputTarget.h"
#include "Sound/SoundWaveLoadingBehavior.h"
#include "PerPlatformProperties.h"
class USoundClass; class USoundMix; class USoundSubmix; class USoundSubmixBase; class ISoundClassAudioEditor;
struct FSoundClassProperties
{
	UE_STUB_STRUCT(FSoundClassProperties)
	FSoundClassProperties();
	UPROPERTY() float AttenuationDistanceScale; UPROPERTY() uint8 bAlwaysPlay:1; UPROPERTY() uint8 bApplyAmbientVolumes:1; UPROPERTY() uint8 bApplyEffects:1; UPROPERTY() uint8 bCenterChannelOnly:1; UPROPERTY() uint8 bIsMusic:1;
	UPROPERTY() uint8 bIsUISound:1; UPROPERTY() uint8 bReverb:1; UPROPERTY() float Default2DReverbSendAmount; UPROPERTY() TObjectPtr<USoundSubmix> DefaultSubmix; UPROPERTY() float LFEBleed;
	UPROPERTY() ESoundWaveLoadingBehavior LoadingBehavior; UPROPERTY() float LowPassFilterFrequency; UPROPERTY() TEnumAsByte<EAudioOutputTarget::Type> OutputTarget; UPROPERTY() float Pitch; UPROPERTY() float RadioFilterVolume;
	UPROPERTY() float RadioFilterVolumeThreshold; UPROPERTY() FPerPlatformFloat SizeOfFirstAudioChunkInSeconds; UPROPERTY() float VoiceCenterChannelVolume; UPROPERTY() float Volume;
};
struct FPassiveSoundMixModifier { UE_STUB_STRUCT(FPassiveSoundMixModifier) UPROPERTY() TObjectPtr<USoundMix> SoundMix; UPROPERTY() float MinVolumeThreshold; UPROPERTY() float MaxVolumeThreshold; FPassiveSoundMixModifier(); };
class USoundClass : public UObject, public IInterface_AssetUserData
{
	UE_STUB_CLASS(USoundClass, UObject)
	USoundClass(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() TArray<TObjectPtr<UAssetUserData>> AssetUserData; UPROPERTY() TArray<TObjectPtr<USoundClass>> ChildClasses; UPROPERTY() TObjectPtr<USoundClass> ParentClass;
	UPROPERTY() TArray<FPassiveSoundMixModifier> PassiveSoundMixModifiers; UPROPERTY() FSoundClassProperties Properties; TObjectPtr<class UEdGraph> SoundClassGraph;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
	void Interpolate(float InterpValue, FSoundClassProperties& Current, const FSoundClassProperties& Start, const FSoundClassProperties& End); bool RecurseCheckChild(USoundClass* ChildSoundClass);
	void RefreshAllGraphs(bool bIgnoreThis); void SetParentClass(USoundClass* InParentClass); virtual void AddAssetUserData(UAssetUserData* InUserData); virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const;
	virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
};
