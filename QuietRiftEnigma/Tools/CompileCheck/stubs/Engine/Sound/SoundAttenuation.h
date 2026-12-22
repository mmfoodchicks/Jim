#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Engine/EngineTypes.h"
#include "Engine/Attenuation.h"
class USoundSubmix; class USoundSubmixBase; class USoundModulatorBase; class USpatializationPluginSourceSettingsBase; class UOcclusionPluginSourceSettingsBase; class UReverbPluginSourceSettingsBase; class USourceDataOverridePluginSourceSettingsBase; class UAudioLinkSettingsAbstract;
enum ESoundSpatializationAlgorithm : int { SPATIALIZATION_Default, SPATIALIZATION_HRTF };
enum class EAirAbsorptionMethod : uint8 { Linear, CustomCurve }; enum class EReverbSendMethod : uint8 { Linear, CustomCurve, Manual }; enum class EPriorityAttenuationMethod : uint8 { Linear, CustomCurve, Manual }; enum class ENonSpatializedRadiusSpeakerMapMode : uint8 { OmniDirectional, Direct2D, Surround2D };
struct FSoundAttenuationSettings : public FBaseAttenuationSettings
{
	UE_STUB_STRUCT(FSoundAttenuationSettings)
	FSoundAttenuationSettings(); FSoundAttenuationSettings(const FSoundAttenuationSettings&); virtual ~FSoundAttenuationSettings(); FSoundAttenuationSettings& operator=(const FSoundAttenuationSettings&); bool operator==(const FSoundAttenuationSettings& Other) const;
	UPROPERTY() EAirAbsorptionMethod AbsorptionMethod; UPROPERTY() TObjectPtr<UAudioLinkSettingsAbstract> AudioLinkSettingsOverride; UPROPERTY() uint8 bApplyNormalizationToStereoSounds:1; UPROPERTY() uint8 bAttenuate:1;
	UPROPERTY() uint8 bAttenuateWithLPF:1; UPROPERTY() uint8 bEnableFocusInterpolation:1; UPROPERTY() uint8 bEnableListenerFocus:1; UPROPERTY() uint8 bEnableLogFrequencyScaling:1; UPROPERTY() uint8 bEnableOcclusion:1;
	UPROPERTY() uint8 bEnablePriorityAttenuation:1; UPROPERTY() uint8 bEnableReverbSend:1; UPROPERTY() uint8 bEnableSendToAudioLink:1; UPROPERTY() uint8 bEnableSourceDataOverride:1; UPROPERTY() uint8 bEnableSubmixSends:1;
	UPROPERTY() float BinauralRadius; UPROPERTY() uint8 bSpatialize:1; UPROPERTY() uint8 bUseComplexCollisionForOcclusion:1; UPROPERTY() float FocusAttackInterpSpeed; UPROPERTY() float FocusAzimuth;
	UPROPERTY() float FocusDistanceScale; UPROPERTY() float FocusPriorityScale; UPROPERTY() float FocusReleaseInterpSpeed; UPROPERTY() float FocusVolumeAttenuation; UPROPERTY() float HPFFrequencyAtMax;
	UPROPERTY() float HPFFrequencyAtMin; UPROPERTY() float LPFFrequencyAtMax; UPROPERTY() float LPFFrequencyAtMin; UPROPERTY() float LPFRadiusMax; UPROPERTY() float LPFRadiusMin; UPROPERTY() float ManualPriorityAttenuation;
	UPROPERTY() float ManualReverbSendLevel; UPROPERTY() float NonFocusAzimuth; UPROPERTY() float NonFocusDistanceScale; UPROPERTY() float NonFocusPriorityScale; UPROPERTY() float NonFocusVolumeAttenuation;
	UPROPERTY() float NonSpatializedRadiusEnd; UPROPERTY() ENonSpatializedRadiusSpeakerMapMode NonSpatializedRadiusMode; UPROPERTY() float NonSpatializedRadiusStart; UPROPERTY() float OcclusionInterpolationTime;
	UPROPERTY() float OcclusionLowPassFilterFrequency; UPROPERTY() TEnumAsByte<enum ECollisionChannel> OcclusionTraceChannel; UPROPERTY() float OcclusionVolumeAttenuation; UPROPERTY() float PriorityAttenuationDistanceMax;
	UPROPERTY() float PriorityAttenuationDistanceMin; UPROPERTY() float PriorityAttenuationMax; UPROPERTY() EPriorityAttenuationMethod PriorityAttenuationMethod; UPROPERTY() float PriorityAttenuationMin;
	UPROPERTY() float ReverbDistanceMax; UPROPERTY() float ReverbDistanceMin; UPROPERTY() EReverbSendMethod ReverbSendMethod; UPROPERTY() float ReverbWetLevelMax; UPROPERTY() float ReverbWetLevelMin;
	UPROPERTY() TEnumAsByte<enum ESoundSpatializationAlgorithm> SpatializationAlgorithm; UPROPERTY() float StereoSpread;
	void AddStructReferencedObjects(FReferenceCollector& Collector); void PostSerialize(const FArchive& Ar);
};
class USoundAttenuation : public UObject { UE_STUB_CLASS(USoundAttenuation, UObject) USoundAttenuation(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); UPROPERTY() FSoundAttenuationSettings Attenuation; };
