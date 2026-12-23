#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/LightComponentBase.h"
class USkyLightComponent : public ULightComponentBase
{
	UE_STUB_CLASS(USkyLightComponent, ULightComponentBase)
	USkyLightComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bRealTimeCapture; UPROPERTY() float SkyDistanceThreshold; UPROPERTY() bool bLowerHemisphereIsBlack;
	UFUNCTION() void SetIntensity(float NewIntensity); UFUNCTION() void SetIndirectLightingIntensity(float NewIntensity);
	UFUNCTION() void SetLightColor(FLinearColor NewLightColor); UFUNCTION() void RecaptureSky(); void SetCaptureIsDirty();
};
