#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/PointLightComponent.h"
class FLightSceneProxy;
class USpotLightComponent : public UPointLightComponent
{
	UE_STUB_CLASS(USpotLightComponent, UPointLightComponent)
	USpotLightComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float InnerConeAngle; UPROPERTY() float OuterConeAngle;
	float GetCosHalfConeAngle() const; float GetHalfConeAngle() const; UFUNCTION() void SetInnerConeAngle(float NewInnerConeAngle); UFUNCTION() void SetOuterConeAngle(float NewOuterConeAngle);
	virtual bool AffectsBounds(const FBoxSphereBounds& InBounds) const; virtual float ComputeLightBrightness() const; virtual FLightSceneProxy* CreateSceneProxy() const; virtual FSphere GetBoundingSphere() const;
	virtual void SetLightBrightness(float InBrightness); virtual FBox GetStreamingBounds() const;
};
