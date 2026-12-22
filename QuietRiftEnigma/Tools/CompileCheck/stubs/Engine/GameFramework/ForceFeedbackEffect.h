#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Misc/CoreMiscDefines.h"
#include "GameFramework/ForceFeedbackParameters.h"
struct FForceFeedbackValues; class UForceFeedbackEffect;
struct FActiveForceFeedbackEffect { UE_STUB_STRUCT(FActiveForceFeedbackEffect) UPROPERTY() TObjectPtr<class UForceFeedbackEffect> ForceFeedbackEffect; FForceFeedbackParameters Parameters; float PlayTime; FPlatformUserId PlatformUser; bool bActivatedDeviceProperties; FActiveForceFeedbackEffect(); FActiveForceFeedbackEffect(UForceFeedbackEffect* InEffect, FForceFeedbackParameters InParameters, FPlatformUserId InPlatformUser); ~FActiveForceFeedbackEffect(); bool Update(float DeltaTime, FForceFeedbackValues& Values); void GetValues(FForceFeedbackValues& Values) const; void ActivateDeviceProperties(); void ResetDeviceProperties(); };
class UForceFeedbackEffect : public UObject { UE_STUB_CLASS(UForceFeedbackEffect, UObject) UForceFeedbackEffect(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); UPROPERTY() float Duration; void GetValues(const float EvalTime, FForceFeedbackValues& Values, const FPlatformUserId PlatformUser = PLATFORMUSERID_NONE, float ValueMultiplier = 1.0f) const; float GetDuration() const; float GetTotalDevicePropertyDuration() const; };
