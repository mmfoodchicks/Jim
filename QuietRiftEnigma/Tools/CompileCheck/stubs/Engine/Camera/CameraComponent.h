#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
#include "Camera/CameraTypes.h"
#include "Engine/EngineTypes.h"
class UStaticMesh; class UStaticMeshComponent; class UDrawFrustumComponent; class UTextureRenderTarget2D;
class UCameraComponent : public USceneComponent
{
	UE_STUB_CLASS(UCameraComponent, USceneComponent)
	UCameraComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float AspectRatio; UPROPERTY() TEnumAsByte<EAspectRatioAxisConstraint> AspectRatioAxisConstraint; UPROPERTY() FVector4f AsymmetricOverscan; UPROPERTY() float AutoPlaneShift; UPROPERTY() bool bAutoCalculateOrthoPlanes;
	UPROPERTY() uint8 bCameraMeshHiddenInGame:1; UPROPERTY() uint8 bConstrainAspectRatio:1; UPROPERTY() bool bCropOverscan; UPROPERTY() bool bDrawFrustumAllowed; UPROPERTY() uint8 bEnableFirstPersonFieldOfView:1;
	UPROPERTY() uint8 bEnableFirstPersonScale:1; UPROPERTY() uint8 bLockToHmd:1; UPROPERTY() uint8 bOverrideAspectRatioAxisConstraint:1; UPROPERTY() bool bScaleResolutionWithOverscan; UPROPERTY() bool bUpdateOrthoPlanes;
	UPROPERTY() bool bUseCameraHeightAsViewTarget; UPROPERTY() uint8 bUseFieldOfViewForLOD:1; UPROPERTY() uint8 bUsePawnControlRotation:1; UPROPERTY() float FieldOfView; UPROPERTY() float FirstPersonFieldOfView;
	UPROPERTY() float FirstPersonScale; UPROPERTY() float OrthoFarClipPlane; UPROPERTY() float OrthoNearClipPlane; UPROPERTY() float OrthoWidth; UPROPERTY() float Overscan; UPROPERTY() float PostProcessBlendWeight;
	UPROPERTY() FPostProcessSettings PostProcessSettings; UPROPERTY() TEnumAsByte<ECameraProjectionMode::Type> ProjectionMode;
	UPROPERTY() UE_DEPRECATED(5.0, "bUseControllerViewRotation_DEPRECATED") uint32 bUseControllerViewRotation_DEPRECATED:1;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
	void AddAdditiveOffset(FTransform const& Transform, float FOV); void AddExtraPostProcessBlend(FPostProcessSettings const& PPSettings, float PPBlendWeight);
	UFUNCTION() void AddOrUpdateBlendable(TScriptInterface<IBlendableInterface> InBlendableObject, float InWeight = 1.0f); void ClearAdditiveOffset(); void ClearExtraPostProcessBlends();
	void GetAdditiveOffset(FTransform& OutAdditiveOffset, float& OutAdditiveFOVOffset) const; UFUNCTION() virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView);
	void GetExtraPostProcessBlends(TArray<FPostProcessSettings>& OutSettings, TArray<float>& OutWeights) const; virtual FText GetFilmbackText() const; virtual void NotifyCameraCut(); void OverrideFrustumColor(FColor OverrideColor);
	virtual void RefreshVisualRepresentation(); UFUNCTION() void RemoveBlendable(TScriptInterface<IBlendableInterface> InBlendableObject); void RestoreFrustumColor(); UFUNCTION() void SetAspectRatio(float InAspectRatio);
	UFUNCTION() void SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint InAspectRatioAxisConstraint); void SetAsymmetricOverscan(const FVector4f& InAsymmetricOverscan);
	UFUNCTION() void SetAutoCalculateOrthoPlanes(bool bAutoCalculate); UFUNCTION() void SetAutoPlaneShift(float InAutoPlaneShift); virtual void SetCameraMesh(UStaticMesh* Mesh);
	UFUNCTION() void SetConstraintAspectRatio(bool bInConstrainAspectRatio); UFUNCTION() void SetCropOverscan(bool bInCropOverscan); UFUNCTION() void SetEnableFirstPersonFieldOfView(bool bInEnableFirstPersonFieldOfView);
	UFUNCTION() void SetEnableFirstPersonScale(bool bInEnableFirstPersonScale); UFUNCTION() virtual void SetFieldOfView(float InFieldOfView); UFUNCTION() virtual void SetFirstPersonFieldOfView(float InFirstPersonFieldOfView);
	UFUNCTION() virtual void SetFirstPersonScale(float InFirstPersonScale); UFUNCTION() void SetOrthoFarClipPlane(float InOrthoFarClipPlane); UFUNCTION() void SetOrthoNearClipPlane(float InOrthoNearClipPlane);
	UFUNCTION() void SetOrthoWidth(float InOrthoWidth); UFUNCTION() void SetOverscan(float InOverscan); UFUNCTION() void SetPostProcessBlendWeight(float InPostProcessBlendWeight);
	UFUNCTION() void SetProjectionMode(ECameraProjectionMode::Type InProjectionMode); UFUNCTION() void SetScaleResolutionWithOverscan(bool bInScaleResolutionWithOverscan);
	UFUNCTION() void SetUpdateOrthoPlanes(bool bInUpdateOrthoPlanes); UFUNCTION() void SetUseCameraHeightAsViewTarget(bool bInUseCameraHeightAsViewTarget); UFUNCTION() void SetUseFieldOfViewForLOD(bool bInUseFieldOfViewForLOD);
	virtual void OnUpdateTransform(EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport); virtual void CheckForErrors(); virtual bool GetEditorPreviewInfo(float DeltaTime, FMinimalViewInfo& ViewOut);
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy); virtual void OnRegister(); virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction);
protected:
	virtual void HandleXRCamera(float DeltaTime); bool IsXRHeadTrackedCamera() const; UFUNCTION() void OnCameraMeshHiddenChanged(); virtual void ResetProxyMeshTransform(); void UpdateDrawFrustum(); void UpdateProxyMeshTransform();
};
