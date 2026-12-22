#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/SceneComponent.h"
#include "Rendering/ExponentialHeightFogData.h"
class UTextureCube;
class UExponentialHeightFogComponent : public USceneComponent
{
	UE_STUB_CLASS(UExponentialHeightFogComponent, USceneComponent)
	UExponentialHeightFogComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bEnableVolumetricFog; UPROPERTY() uint8 bHoldout:1; UPROPERTY() bool bOverrideLightColorsWithFogInscatteringColors; UPROPERTY() uint8 bRenderInMainPass:1; UPROPERTY() uint8 bVisibleInRealTimeSkyCaptures:1;
	UPROPERTY() uint8 bVisibleInReflectionCaptures:1; UPROPERTY() float DirectionalInscatteringExponent; UPROPERTY() FLinearColor DirectionalInscatteringLuminance; UPROPERTY() float DirectionalInscatteringStartDistance;
	UPROPERTY() float EndDistance; UPROPERTY() float FogCutoffDistance; UPROPERTY() float FogDensity; UPROPERTY() float FogHeightFalloff; UPROPERTY() FLinearColor FogInscatteringLuminance; UPROPERTY() float FogMaxOpacity;
	UPROPERTY() float FullyDirectionalInscatteringColorDistance; UPROPERTY() TObjectPtr<class UTextureCube> InscatteringColorCubemap; UPROPERTY() float InscatteringColorCubemapAngle; UPROPERTY() FLinearColor InscatteringTextureTint;
	UPROPERTY() float NonDirectionalInscatteringColorDistance; UPROPERTY() FExponentialHeightFogData SecondFogData; UPROPERTY() FLinearColor SkyAtmosphereAmbientContributionColorScale; UPROPERTY() float StartDistance;
	UPROPERTY() FColor VolumetricFogAlbedo; UPROPERTY() float VolumetricFogDistance; UPROPERTY() FLinearColor VolumetricFogEmissive; UPROPERTY() float VolumetricFogExtinctionScale; UPROPERTY() float VolumetricFogNearFadeInDistance;
	UPROPERTY() float VolumetricFogScatteringDistribution; UPROPERTY() float VolumetricFogStartDistance; UPROPERTY() float VolumetricFogStaticLightingScatteringIntensity;
	UFUNCTION() void SetDirectionalInscatteringColor(FLinearColor Value); UFUNCTION() void SetDirectionalInscatteringExponent(float Value); UFUNCTION() void SetDirectionalInscatteringStartDistance(float Value);
	UFUNCTION() void SetEndDistance(float Value); UFUNCTION() void SetFogCutoffDistance(float Value); UFUNCTION() void SetFogDensity(float Value); UFUNCTION() void SetFogHeightFalloff(float Value);
	UFUNCTION() void SetFogInscatteringColor(FLinearColor Value); UFUNCTION() void SetFogMaxOpacity(float Value); UFUNCTION() void SetFullyDirectionalInscatteringColorDistance(float Value);
	UFUNCTION() void SetHoldout(bool bNewHoldout); UFUNCTION() void SetInscatteringColorCubemap(UTextureCube* Value); UFUNCTION() void SetInscatteringColorCubemapAngle(float Value);
	UFUNCTION() void SetInscatteringTextureTint(FLinearColor Value); UFUNCTION() void SetNonDirectionalInscatteringColorDistance(float Value); UFUNCTION() void SetRenderInMainPass(bool bValue);
	UFUNCTION() void SetSecondFogData(FExponentialHeightFogData NewValue); UFUNCTION() void SetSecondFogDensity(float Value); UFUNCTION() void SetSecondFogHeightFalloff(float Value);
	UFUNCTION() void SetSecondFogHeightOffset(float Value); UFUNCTION() void SetSkyAtmosphereAmbientContributionColorScale(FLinearColor NewValue); UFUNCTION() void SetStartDistance(float Value);
	UFUNCTION() void SetVolumetricFog(bool bNewValue); UFUNCTION() void SetVolumetricFogAlbedo(FColor NewValue); UFUNCTION() void SetVolumetricFogDistance(float NewValue);
	UFUNCTION() void SetVolumetricFogEmissive(FLinearColor NewValue); UFUNCTION() void SetVolumetricFogExtinctionScale(float NewValue); UFUNCTION() void SetVolumetricFogNearFadeInDistance(float NewValue);
	UFUNCTION() void SetVolumetricFogScatteringDistribution(float NewValue); UFUNCTION() void SetVolumetricFogStartDistance(float NewValue);
protected:
	void AddFogIfNeeded(); virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context); virtual void DestroyRenderState_Concurrent(); virtual void SendRenderTransform_Concurrent();
};
