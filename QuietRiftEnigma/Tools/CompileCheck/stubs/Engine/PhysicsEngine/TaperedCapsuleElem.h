#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PhysicsEngine/ShapeElem.h"
struct FKTaperedCapsuleElem : public FKShapeElem
{
	UE_STUB_STRUCT(FKTaperedCapsuleElem)
	FKTaperedCapsuleElem(); FKTaperedCapsuleElem(float InRadius0, float InRadius1, float InLength); FKTaperedCapsuleElem(const FKTaperedCapsuleElem&); virtual ~FKTaperedCapsuleElem(); FKTaperedCapsuleElem& operator=(const FKTaperedCapsuleElem&);
	static constexpr EAggCollisionShape::Type StaticShapeType = EAggCollisionShape::TaperedCapsule;
	UPROPERTY() bool bOneSidedCollision; UPROPERTY() FVector Center; UPROPERTY() float Length; UPROPERTY() float Radius0; UPROPERTY() float Radius1; UPROPERTY() FRotator Rotation;
	static void DrawTaperedCapsuleSides(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& InCenter0, const FVector& InCenter1, float InRadius0, float InRadius1, const FColor& Color, bool bInSplitTaperedCylinder);
	FBox CalcAABB(const FTransform& BoneTM, float Scale) const; void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FColor Color) const;
	void GetElemSolid(const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy, int32 ViewIndex, FMeshElementCollector& Collector) const;
	FKTaperedCapsuleElem GetFinalScaled(const FVector& Scale3D, const FTransform& RelativeTM) const; float GetScaledCylinderLength(const FVector& Scale3D) const; float GetScaledHalfLength(const FVector& Scale3D) const;
	void GetScaledRadii(const FVector& Scale3D, float& OutRadius0, float& OutRadius1) const; void ScaleElem(FVector DeltaSize, float MinSize); void SetTransform(const FTransform& InTransform);
	virtual void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FColor Color) const; virtual FTransform GetTransform() const;
};
