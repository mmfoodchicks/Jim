#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Optional.h"
#include "Engine/Scene.h"
#include "Engine/EngineTypes.h"
enum EAspectRatioAxisConstraint : int;
namespace ECameraProjectionMode { enum Type : int { Perspective, Orthographic }; }
enum class ECameraShakePlaySpace : uint8 { CameraLocal, World, UserDefined };
struct FMinimalViewInfo
{
	UE_STUB_STRUCT(FMinimalViewInfo)
	FMinimalViewInfo(); bool Equals(const FMinimalViewInfo& OtherInfo) const; void BlendViewInfo(FMinimalViewInfo& OtherInfo, float OtherWeight); void ApplyBlendWeight(const float& Weight); void AddWeightedViewInfo(const FMinimalViewInfo& OtherView, const float& Weight); void ApplyOverscan(float InOverscan, bool bScaleResolutionWithOverscan = false, bool bCropOverscan = false); FMatrix CalculateProjectionMatrix() const;
	UPROPERTY() FVector Location; UPROPERTY() FRotator Rotation; UPROPERTY() float FOV; UPROPERTY() float DesiredFOV; UPROPERTY() float FirstPersonFOV; UPROPERTY() float FirstPersonScale; UPROPERTY() float OrthoWidth; UPROPERTY() bool bAutoCalculateOrthoPlanes; UPROPERTY() float AutoPlaneShift; UPROPERTY() bool bUpdateOrthoPlanes; UPROPERTY() bool bUseCameraHeightAsViewTarget; UPROPERTY() float OrthoNearClipPlane; UPROPERTY() float OrthoFarClipPlane; UPROPERTY() float PerspectiveNearClipPlane; UPROPERTY() float AspectRatio;
	UPROPERTY() uint32 bConstrainAspectRatio:1; UPROPERTY() uint32 bUseFieldOfViewForLOD:1; UPROPERTY() uint32 bUseFirstPersonParameters:1; UPROPERTY() TEnumAsByte<ECameraProjectionMode::Type> ProjectionMode; UPROPERTY() float PostProcessBlendWeight; UPROPERTY() struct FPostProcessSettings PostProcessSettings; UPROPERTY() FVector2D OffCenterProjectionOffset;
	TOptional<EAspectRatioAxisConstraint> AspectRatioAxisConstraint; TOptional<FTransform> PreviousViewTransform;
};
