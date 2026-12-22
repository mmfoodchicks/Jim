#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/ShapeComponent.h"
class FPrimitiveSceneProxy;
class USphereComponent : public UShapeComponent
{
	UE_STUB_CLASS(USphereComponent, UShapeComponent)
	USphereComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() float GetScaledSphereRadius() const; UFUNCTION() float GetShapeScale() const; UFUNCTION() float GetUnscaledSphereRadius() const; void InitSphereRadius(float InSphereRadius);
	UFUNCTION() void SetSphereRadius(float InSphereRadius, bool bUpdateOverlaps = true); virtual void UpdateBodySetup(); virtual bool AreSymmetricRotations(const FQuat& A, const FQuat& B, const FVector& Scale3D) const;
	virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual FCollisionShape GetCollisionShape(float Inflation = 0.f) const; virtual bool IsZeroExtent() const;
	virtual void CalcBoundingCylinder(float& CylinderRadius, float& CylinderHalfHeight) const; virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const;
};
