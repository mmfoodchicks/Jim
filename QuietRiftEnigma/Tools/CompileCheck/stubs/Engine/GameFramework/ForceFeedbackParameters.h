#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FForceFeedbackParameters { UE_STUB_STRUCT(FForceFeedbackParameters) FForceFeedbackParameters(); UPROPERTY() FName Tag; UPROPERTY() bool bLooping; UPROPERTY() bool bIgnoreTimeDilation; UPROPERTY() bool bPlayWhilePaused; };
