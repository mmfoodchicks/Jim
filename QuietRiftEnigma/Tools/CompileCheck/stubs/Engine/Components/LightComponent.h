#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "Engine/EngineTypes.h"
#include "Components/LightComponentBase.h"
#include "RenderCommandFence.h"
#include "Engine/Scene.h"
class FLightSceneProxy; class ULightComponent; class UMaterialInterface; class UPrimitiveComponent; class UTextureLightProfile; class ULevel; class UMaterial; class FStaticShadowDepthMap;
namespace EMegaLightsShadowMethod { enum Type : int { Default, RayTracing, VirtualShadowMap }; }
class ULightComponent : public ULightComponentBase
{
	UE_STUB_CLASS(ULightComponent, ULightComponentBase)
	ULightComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~ULightComponent();
	uint32 bAddedToSceneVisible:1; UPROPERTY() uint32 bAllowMegaLights:1; UPROPERTY() uint32 bCastShadowsFromCinematicObjectsOnly:1; UPROPERTY() uint32 bEnableLightShaftBloom:1;
	UPROPERTY() uint32 bForceCachedShadowsForMovablePrimitives:1; UPROPERTY() float BloomMaxBrightness; UPROPERTY() float BloomScale; UPROPERTY() float BloomThreshold; UPROPERTY() FColor BloomTint;
	UPROPERTY() uint32 bOverrideRayEndBias:1; UPROPERTY() uint32 bUseIESBrightness:1; UPROPERTY() bool bUseRayTracedDistanceFieldShadows; UPROPERTY() uint32 bUseTemperature:1; UPROPERTY() uint32 CastTranslucentShadows:1;
	UPROPERTY() float ContactShadowCastingIntensity; UPROPERTY() float ContactShadowLength; UPROPERTY() uint32 ContactShadowLengthInWS:1; UPROPERTY() float ContactShadowNonCastingIntensity; FRenderCommandFence DestroyFence;
	UPROPERTY() float DiffuseScale; UPROPERTY() float DisabledBrightness; UPROPERTY() float IESBrightnessScale; UPROPERTY() TObjectPtr<class UTextureLightProfile> IESTexture; UPROPERTY() float LightFunctionFadeDistance;
	UPROPERTY() TObjectPtr<class UMaterialInterface> LightFunctionMaterial; UPROPERTY() FVector LightFunctionScale; UPROPERTY() FLightingChannels LightingChannels; UPROPERTY() float MaxDistanceFadeRange;
	UPROPERTY() float MaxDrawDistance; UPROPERTY() TEnumAsByte<EMegaLightsShadowMethod::Type> MegaLightsShadowMethod; UPROPERTY() int32 PreviewShadowMapChannel; UPROPERTY() float RayEndBias; UPROPERTY() float RayStartOffsetDepthScale;
	FLightSceneProxy* SceneProxy; UPROPERTY() float ShadowBias; UPROPERTY() float ShadowResolutionScale; UPROPERTY() float ShadowSharpen; UPROPERTY() float ShadowSlopeBias; UPROPERTY() float SpecularScale;
	UPROPERTY() TObjectPtr<class UMaterialInterface> StashedLightFunctionMaterial; UPROPERTY() float Temperature;
	virtual bool AffectsBounds(const FBoxSphereBounds& InBounds) const; bool AffectsPrimitive(const UPrimitiveComponent* Primitive) const; void ClearLightFunctionMaterial(); virtual float ComputeLightBrightness() const;
	virtual FLightSceneProxy* CreateSceneProxy() const; virtual FLinearColor GetAtmosphereSunDiskColorScale() const; virtual uint8 GetAtmosphereSunLightIndex() const; virtual FBox GetBoundingBox() const;
	virtual FSphere GetBoundingSphere() const; FLinearColor GetColoredLightBrightness() const; FLinearColor GetColorTemperature() const; FVector GetDirection() const; virtual FVector4 GetLightPosition() const;
	virtual ELightUnits GetLightUnits() const; virtual UMaterialInterface* GetMaterial(int32 ElementIndex) const; virtual int32 GetNumMaterials() const; virtual float GetUniformPenumbraSize() const;
	void InitializeStaticShadowDepthMap(); bool IsShadowCast(UPrimitiveComponent* Primitive) const; virtual bool IsUsedAsAtmosphereSunLight() const; void PushSelectionToProxy();
	UFUNCTION() void SetAffectTranslucentLighting(bool bNewValue); UFUNCTION() void SetBloomMaxBrightness(float NewValue); UFUNCTION() void SetBloomScale(float NewValue); UFUNCTION() void SetBloomThreshold(float NewValue);
	UFUNCTION() void SetBloomTint(FColor NewValue); UFUNCTION() void SetDiffuseScale(float NewValue); UFUNCTION() void SetEnableLightShaftBloom(bool bNewValue);
	UFUNCTION() void SetForceCachedShadowsForMovablePrimitives(bool bNewValue); UFUNCTION() void SetIESBrightnessScale(float NewValue); UFUNCTION() void SetIESTexture(UTextureLightProfile* NewValue);
	UFUNCTION() void SetIndirectLightingIntensity(float NewIntensity); UFUNCTION() void SetIntensity(float NewIntensity); virtual void SetLightBrightness(float InBrightness);
	UFUNCTION() void SetLightColor(FLinearColor NewLightColor, bool bSRGB = true); UFUNCTION() void SetLightFColor(FColor NewLightColor); UFUNCTION() void SetLightFunctionDisabledBrightness(float NewValue);
	UFUNCTION() void SetLightFunctionFadeDistance(float NewLightFunctionFadeDistance); UFUNCTION() void SetLightFunctionMaterial(UMaterialInterface* NewLightFunctionMaterial);
	UFUNCTION() void SetLightFunctionScale(FVector NewLightFunctionScale); UFUNCTION() void SetLightingChannels(bool bChannel0, bool bChannel1, bool bChannel2);
	virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* InMaterial); UFUNCTION() void SetMaxDistanceFadeRange(float NewValue); UFUNCTION() void SetMaxDrawDistance(float NewValue);
	UFUNCTION() void SetShadowBias(float NewValue); UFUNCTION() void SetShadowSlopeBias(float NewValue); UFUNCTION() void SetSpecularScale(float NewValue); UFUNCTION() void SetTemperature(float NewTemperature);
	UFUNCTION() void SetTransmission(bool bNewValue); UFUNCTION() void SetUseIESBrightness(bool bNewValue); UFUNCTION() void SetUseRayTracedDistanceFieldShadows(bool bNewValue); UFUNCTION() void SetUseTemperature(bool bNewValue);
	UFUNCTION() void SetVolumetricScatteringIntensity(float NewIntensity); void UpdateColorAndBrightness(); virtual void UpdateLightSpriteTexture(); virtual bool IsPrecomputedLightingValid() const;
	virtual void PropagateLightingScenarioChange(); virtual void CheckForErrors() const; virtual FBox GetStreamingBounds() const;
	virtual void InvalidateLightingCacheDetailed(bool bInvalidateBuildEnqueuedLighting, bool bTranslationOnly);
protected:
	virtual bool GetMaterialPropertyPath(int32 ElementIndex, UObject*& OutOwner, FString& OutPropertyPath, FProperty*& OutProperty); virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context);
	virtual void DestroyRenderState_Concurrent(); virtual void OnRegister(); virtual void SendRenderTransform_Concurrent();
};
