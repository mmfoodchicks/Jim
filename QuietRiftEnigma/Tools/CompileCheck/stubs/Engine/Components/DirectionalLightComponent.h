#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/LightComponent.h"
class FLightSceneProxy;
class UDirectionalLightComponent : public ULightComponent
{
	UE_STUB_CLASS(UDirectionalLightComponent, ULightComponent)
	UDirectionalLightComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FLinearColor AtmosphereSunDiskColorScale; UPROPERTY() int32 AtmosphereSunLightIndex; UPROPERTY() uint32 bAtmosphereSunLight:1; UPROPERTY() uint32 bCastCloudShadows:1; UPROPERTY() uint32 bCastModulatedShadows:1;
	UPROPERTY() uint32 bCastShadowsOnAtmosphere:1; UPROPERTY() uint32 bCastShadowsOnClouds:1; UPROPERTY() uint32 bEnableLightShaftOcclusion:1; UPROPERTY() uint32 bPerPixelAtmosphereTransmittance:1;
	UPROPERTY() uint32 bUseInsetShadowsForMovableObjects:1; UPROPERTY() float CascadeDistributionExponent; UPROPERTY() float CascadeTransitionFraction; UPROPERTY() FLinearColor CloudScatteredLuminanceScale;
	UPROPERTY() float CloudShadowDepthBias; UPROPERTY() float CloudShadowExtent; UPROPERTY() float CloudShadowMapResolutionScale; UPROPERTY() float CloudShadowOnAtmosphereStrength; UPROPERTY() float CloudShadowOnSurfaceStrength;
	UPROPERTY() float CloudShadowRaySampleCountScale; UPROPERTY() float CloudShadowStrength; UPROPERTY() float DistanceFieldShadowDistance; UPROPERTY() int32 DynamicShadowCascades; UPROPERTY() float DynamicShadowDistanceMovableLight;
	UPROPERTY() float DynamicShadowDistanceStationaryLight; UPROPERTY() int32 FarShadowCascadeCount; UPROPERTY() float FarShadowDistance; UPROPERTY() int32 ForwardShadingPriority; UPROPERTY() FVector LightShaftOverrideDirection;
	UPROPERTY() float LightSourceAngle; UPROPERTY() float LightSourceSoftAngle; UPROPERTY() FColor ModulatedShadowColor; UPROPERTY() float OcclusionDepthRange; UPROPERTY() float OcclusionMaskDarkness; UPROPERTY() float ShadowAmount;
	UPROPERTY() float ShadowCascadeBiasDistribution; UPROPERTY() float ShadowDistanceFadeoutFraction; UPROPERTY() float ShadowSourceAngleFactor; UPROPERTY() float TraceDistance;
	UFUNCTION() void SetAtmosphereSunDiskColorScale(FLinearColor NewValue); UFUNCTION() void SetAtmosphereSunLight(bool bNewValue); UFUNCTION() void SetAtmosphereSunLightIndex(int32 NewValue);
	UFUNCTION() void SetCascadeDistributionExponent(float NewValue); UFUNCTION() void SetCascadeTransitionFraction(float NewValue); UFUNCTION() void SetDynamicShadowCascades(int32 NewValue);
	UFUNCTION() void SetDynamicShadowDistanceMovableLight(float NewValue); UFUNCTION() void SetDynamicShadowDistanceStationaryLight(float NewValue); UFUNCTION() void SetEnableLightShaftOcclusion(bool bNewValue);
	UFUNCTION() void SetForwardShadingPriority(int32 NewValue); UFUNCTION() void SetLightShaftOverrideDirection(FVector NewValue); UFUNCTION() void SetLightSourceAngle(float NewValue);
	UFUNCTION() void SetLightSourceSoftAngle(float NewValue); UFUNCTION() void SetOcclusionDepthRange(float NewValue); UFUNCTION() void SetOcclusionMaskDarkness(float NewValue); UFUNCTION() void SetShadowAmount(float NewValue);
	UFUNCTION() void SetShadowCascadeBiasDistribution(float NewValue); UFUNCTION() void SetShadowDistanceFadeoutFraction(float NewValue); UFUNCTION() void SetShadowSourceAngleFactor(float NewValue);
	virtual FLightSceneProxy* CreateSceneProxy() const; virtual FLinearColor GetAtmosphereSunDiskColorScale() const; virtual uint8 GetAtmosphereSunLightIndex() const; virtual FVector4 GetLightPosition() const;
	virtual ELightUnits GetLightUnits() const; virtual float GetUniformPenumbraSize() const; virtual bool IsUsedAsAtmosphereSunLight() const; virtual bool ForceActorNonSpatiallyLoaded() const;
	virtual void InvalidateLightingCacheDetailed(bool bInvalidateBuildEnqueuedLighting, bool bTranslationOnly);
};
