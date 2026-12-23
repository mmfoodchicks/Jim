#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "Engine/Scene.h"
#include "Components/SceneCaptureComponent.h"
class UTextureRenderTarget2D;
class USceneCaptureComponent2D : public USceneCaptureComponent
{
	UE_STUB_CLASS(USceneCaptureComponent2D, USceneCaptureComponent)
	USceneCaptureComponent2D(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float FOVAngle; UPROPERTY() float OrthoWidth; UPROPERTY() TObjectPtr<UTextureRenderTarget2D> TextureTarget;
	UPROPERTY() TEnumAsByte<enum ESceneCaptureCompositeMode> CompositeMode; UPROPERTY() FPostProcessSettings PostProcessSettings; UPROPERTY() float PostProcessBlendWeight;
	UPROPERTY() uint32 bOverride_CustomNearClippingPlane:1; UPROPERTY() float CustomNearClippingPlane;
	void CaptureSceneDeferred(); UFUNCTION() void CaptureScene();
};
