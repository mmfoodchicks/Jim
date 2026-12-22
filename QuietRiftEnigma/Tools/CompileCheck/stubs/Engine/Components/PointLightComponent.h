#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/LocalLightComponent.h"
class FLightSceneProxy;
class UPointLightComponent : public ULocalLightComponent
{
	UE_STUB_CLASS(UPointLightComponent, ULocalLightComponent)
	UPointLightComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bUseInverseSquaredFalloff:1; UPROPERTY() float LightFalloffExponent; UPROPERTY() float SoftSourceRadius; UPROPERTY() float SourceLength; UPROPERTY() float SourceRadius;
	UFUNCTION() void SetInverseExposureBlend(float NewInverseExposureBlend); UFUNCTION() void SetLightFalloffExponent(float NewLightFalloffExponent); UFUNCTION() void SetSoftSourceRadius(float bNewValue);
	UFUNCTION() void SetSourceLength(float NewValue); UFUNCTION() void SetSourceRadius(float bNewValue); UFUNCTION() void SetUseInverseSquaredFalloff(bool bNewValue); virtual float ComputeLightBrightness() const;
	virtual FLightSceneProxy* CreateSceneProxy() const; virtual float GetUniformPenumbraSize() const; virtual void SetLightBrightness(float InBrightness);
};
