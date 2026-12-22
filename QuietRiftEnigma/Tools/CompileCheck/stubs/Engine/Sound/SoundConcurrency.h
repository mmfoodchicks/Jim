#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "PerPlatformProperties.h"
class FSoundConcurrencyManager; struct FActiveSound; class FConcurrencyGroup;
namespace EMaxConcurrentResolutionRule { enum Type : int { PreventNew, StopOldest, StopFarthestThenPreventNew, StopFarthestThenOldest, StopLowestPriority, StopQuietest, StopLowestPriorityThenPreventNew, Count }; }
enum class EConcurrencyVolumeScaleMode { Default = 0, Distance, Priority };
struct FSoundConcurrencySettings
{
	UE_STUB_STRUCT(FSoundConcurrencySettings)
	FSoundConcurrencySettings();
	UPROPERTY() uint8 bLimitToOwner:1; UPROPERTY() uint8 bVolumeScaleCanRelease:1; UPROPERTY() TEnumAsByte<EMaxConcurrentResolutionRule::Type> ResolutionRule; UPROPERTY() float RetriggerTime; UPROPERTY() float VoiceStealReleaseTime;
	UPROPERTY() float VolumeScaleAttackTime; UPROPERTY() EConcurrencyVolumeScaleMode VolumeScaleMode;
	int32 GetMaxCount() const; float GetVolumeScale() const; bool IsEvictionSupported() const; bool IsMaxCountPlatformScalingEnabled() const; void SetEnableMaxCountPlatformScaling(bool bEnabled); bool SetMaxCount(int32 InMaxCount);
	bool SetPlatformMaxCount(FPerPlatformInt InMaxCount);
protected:
	UPROPERTY() float VolumeScale;
private:
	UPROPERTY() uint8 bEnableMaxCountPlatformScaling:1;
};
class USoundConcurrency : public UObject { UE_STUB_CLASS(USoundConcurrency, UObject) USoundConcurrency(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); UPROPERTY() FSoundConcurrencySettings Concurrency; UFUNCTION() bool SetMaxCount(int32 InMaxCount); };
