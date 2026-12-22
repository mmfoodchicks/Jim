#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "Engine/Scene.h"
#include "Components/LightComponent.h"
class ULocalLightComponent : public ULightComponent
{
	UE_STUB_CLASS(ULocalLightComponent, ULightComponent)
	ULocalLightComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float AttenuationRadius; UPROPERTY() ELightUnits IntensityUnits; UPROPERTY() float InverseExposureBlend;
	UFUNCTION() static float GetUnitsConversionFactor(ELightUnits SrcUnits, ELightUnits TargetUnits, float CosHalfConeAngle = -1);
	UFUNCTION() void SetAttenuationRadius(float NewRadius); UFUNCTION() void SetIntensityUnits(ELightUnits NewIntensityUnits); virtual bool AffectsBounds(const FBoxSphereBounds& InBounds) const; virtual FBox GetBoundingBox() const;
	virtual FSphere GetBoundingSphere() const; virtual FVector4 GetLightPosition() const; virtual ELightUnits GetLightUnits() const;
protected:
	virtual void SendRenderTransform_Concurrent();
};
