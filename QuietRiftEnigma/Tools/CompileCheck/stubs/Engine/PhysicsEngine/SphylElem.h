#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PhysicsEngine/ShapeElem.h"
struct FKSphylElem : public FKShapeElem
{
	UE_STUB_STRUCT(FKSphylElem)
	FKSphylElem(); FKSphylElem(float InRadius, float InLength); FKSphylElem(const FKSphylElem&); virtual ~FKSphylElem(); FKSphylElem& operator=(const FKSphylElem&);
	static constexpr EAggCollisionShape::Type StaticShapeType = EAggCollisionShape::Sphyl;
	UPROPERTY() FVector Center; UPROPERTY() float Length; UPROPERTY() float Radius; UPROPERTY() FRotator Rotation;
	FBox CalcAABB(const FTransform& BoneTM, float Scale) const; void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FColor Color) const;
	float GetClosestPointAndNormal(const FVector& WorldPosition, const FTransform& BodyToWorldTM, FVector& ClosestWorldPosition, FVector& Normal) const;
	void GetElemSolid(const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy, int32 ViewIndex, FMeshElementCollector& Collector) const;
	FKSphylElem GetFinalScaled(const FVector& Scale3D, const FTransform& RelativeTM) const; float GetScaledCylinderLength(const FVector& Scale3D) const; float GetScaledHalfLength(const FVector& Scale3D) const;
	float GetScaledRadius(const FVector& Scale3D) const; FVector::FReal GetScaledVolume(const FVector& Scale3D) const; float GetShortestDistanceToPoint(const FVector& WorldPosition, const FTransform& BodyToWorldTM) const;
	FVector::FReal GetVolume(const FVector& Scale) const; void ScaleElem(FVector DeltaSize, float MinSize); void SetTransform(const FTransform& InTransform);
	virtual void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FColor Color) const; virtual FTransform GetTransform() const;
};
