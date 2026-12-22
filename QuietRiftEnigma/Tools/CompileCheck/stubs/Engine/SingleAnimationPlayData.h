#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/ObjectPtr.h"
class UAnimationAsset; class UAnimSingleNodeInstance;
struct FSingleAnimationPlayData
{
	UE_STUB_STRUCT(FSingleAnimationPlayData)
	FSingleAnimationPlayData();
	UPROPERTY() TObjectPtr<class UAnimationAsset> AnimToPlay; UPROPERTY() uint32 bSavedLooping:1; UPROPERTY() uint32 bSavedPlaying:1; UPROPERTY() float SavedPlayRate; UPROPERTY() float SavedPosition;
	void Initialize(UAnimSingleNodeInstance* Instance); void PopulateFrom(UAnimSingleNodeInstance* Instance); void ValidatePosition();
};
