#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PhysicsEngine/ShapeElem.h"
struct FKSphereElem : public FKShapeElem
{
	UE_STUB_STRUCT(FKSphereElem)
	FKSphereElem(); FKSphereElem(float r); FKSphereElem(const FKSphereElem&); virtual ~FKSphereElem(); FKSphereElem& operator=(const FKSphereElem&);
	static constexpr EAggCollisionShape::Type StaticShapeType = EAggCollisionShape::Sphere;
	UPROPERTY() FVector Center; UPROPERTY() float Radius;
	FBox CalcAABB(const FTransform& BoneTM, float Scale) const; void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FColor Color) const;
	float GetClosestPointAndNormal(const FVector& WorldPosition, const FTransform& BodyToWorldTM, FVector& ClosestWorldPosition, FVector& Normal) const;
	void GetElemSolid(const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy, int32 ViewIndex, FMeshElementCollector& Collector) const;
	FKSphereElem GetFinalScaled(const FVector& Scale3D, const FTransform& RelativeTM) const; FVector::FReal GetScaledVolume(const FVector& Scale) const;
	float GetShortestDistanceToPoint(const FVector& WorldPosition, const FTransform& BodyToWorldTM) const; FVector::FReal GetVolume(const FVector& Scale) const; void ScaleElem(FVector DeltaSize, float MinSize);
	void SetTransform(const FTransform& InTransform); virtual void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FColor Color) const; virtual FTransform GetTransform() const;
};
