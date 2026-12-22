#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FExponentialHeightFogData { UE_STUB_STRUCT(FExponentialHeightFogData) UPROPERTY() float FogDensity = 0.02f; UPROPERTY() float FogHeightFalloff = 0.2f; UPROPERTY() float FogHeightOffset = 0.0f; };
