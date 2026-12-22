#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "Components/SceneComponent.h"
class UTexture2D;
namespace ECastRayTracedShadow { enum Type : int { Disabled, UseProjectSetting, Enabled }; }
class ULightComponentBase : public USceneComponent
{
	UE_STUB_CLASS(ULightComponentBase, USceneComponent)
	ULightComponentBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bAffectGlobalIllumination:1; UPROPERTY() uint32 bAffectReflection:1; UPROPERTY() uint32 bAffectsWorld:1; UPROPERTY() uint32 bAffectTranslucentLighting:1; UPROPERTY() uint32 bCastDeepShadow:1;
	UPROPERTY() uint32 bCastVolumetricShadow:1; UPROPERTY() uint32 bTransmission:1; UPROPERTY() uint32 CastDynamicShadows:1; UPROPERTY() TEnumAsByte<ECastRayTracedShadow::Type> CastRaytracedShadow; UPROPERTY() uint32 CastShadows:1;
	UPROPERTY() uint32 CastStaticShadows:1; UPROPERTY() float DeepShadowLayerDistribution; UPROPERTY() TObjectPtr<UTexture2D> DynamicEditorTexture; UPROPERTY() float DynamicEditorTextureScale;
	UPROPERTY() float IndirectLightingIntensity; UPROPERTY() float Intensity; UPROPERTY() FColor LightColor; UPROPERTY() FGuid LightGuid; UPROPERTY() FGuid OriginalLightGuid; UPROPERTY() int SamplesPerPixel;
	UPROPERTY() TObjectPtr<UTexture2D> StaticEditorTexture; UPROPERTY() float StaticEditorTextureScale; UPROPERTY() float VolumetricScatteringIntensity;
	UTexture2D* GetEditorSprite() const; float GetEditorSpriteScale() const; UFUNCTION() FLinearColor GetLightColor() const; bool HasStaticLighting() const; bool HasStaticShadowing() const; bool IsMovable() const;
	UFUNCTION() void SetAffectGlobalIllumination(bool bNewValue); UFUNCTION() void SetAffectReflection(bool bNewValue); UFUNCTION() void SetCastDeepShadow(bool bNewValue); UFUNCTION() void SetCastRaytracedShadow(bool bNewValue);
	UFUNCTION() void SetCastRaytracedShadows(ECastRayTracedShadow::Type bNewValue); UFUNCTION() void SetCastShadows(bool bNewValue); UFUNCTION() void SetCastVolumetricShadow(bool bNewValue);
	UFUNCTION() void SetSamplesPerPixel(int NewValue); virtual void UpdateLightGUIDs(); virtual void UpdateLightSpriteTexture(); void ValidateLightGUIDs(); virtual FBoxSphereBounds GetPlacementExtent() const;
	virtual bool ShouldCollideWhenPlacing() const; virtual void OnRegister(); virtual void OnUnregister();
};
