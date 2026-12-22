#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/ShapeComponent.h"
class FPrimitiveSceneProxy;
class UCapsuleComponent : public UShapeComponent
{
	UE_STUB_CLASS(UCapsuleComponent, UShapeComponent)
	UCapsuleComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() float GetScaledCapsuleHalfHeight() const; UFUNCTION() float GetScaledCapsuleHalfHeight_WithoutHemisphere() const; UFUNCTION() float GetScaledCapsuleRadius() const;
	UFUNCTION() void GetScaledCapsuleSize(float& OutRadius, float& OutHalfHeight) const; UFUNCTION() void GetScaledCapsuleSize_WithoutHemisphere(float& OutRadius, float& OutHalfHeightWithoutHemisphere) const;
	UFUNCTION() float GetShapeScale() const; UFUNCTION() float GetUnscaledCapsuleHalfHeight() const; UFUNCTION() float GetUnscaledCapsuleHalfHeight_WithoutHemisphere() const; UFUNCTION() float GetUnscaledCapsuleRadius() const;
	UFUNCTION() void GetUnscaledCapsuleSize(float& OutRadius, float& OutHalfHeight) const; UFUNCTION() void GetUnscaledCapsuleSize_WithoutHemisphere(float& OutRadius, float& OutHalfHeightWithoutHemisphere) const;
	void InitCapsuleSize(float InRadius, float InHalfHeight); UFUNCTION() void SetCapsuleHalfHeight(float HalfHeight, bool bUpdateOverlaps = true); UFUNCTION() void SetCapsuleRadius(float Radius, bool bUpdateOverlaps = true);
	UFUNCTION() void SetCapsuleSize(float InRadius, float InHalfHeight, bool bUpdateOverlaps = true); virtual void UpdateBodySetup(); virtual bool AreSymmetricRotations(const FQuat& A, const FQuat& B, const FVector& Scale3D) const;
	virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual FCollisionShape GetCollisionShape(float Inflation = 0.f) const; virtual bool IsZeroExtent() const;
	virtual void CalcBoundingCylinder(float& CylinderRadius, float& CylinderHalfHeight) const; virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const;
};
