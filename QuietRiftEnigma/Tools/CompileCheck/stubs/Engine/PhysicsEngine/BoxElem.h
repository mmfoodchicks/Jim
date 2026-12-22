#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PhysicsEngine/ShapeElem.h"
struct FKBoxElem : public FKShapeElem
{
	UE_STUB_STRUCT(FKBoxElem)
	FKBoxElem(); FKBoxElem(float s); FKBoxElem(float InX, float InY, float InZ); FKBoxElem(const FKBoxElem&); virtual ~FKBoxElem(); FKBoxElem& operator=(const FKBoxElem&);
	static constexpr EAggCollisionShape::Type StaticShapeType = EAggCollisionShape::Box;
	UPROPERTY() FVector Center; UPROPERTY() FRotator Rotation; UPROPERTY() float X; UPROPERTY() float Y; UPROPERTY() float Z;
	FBox CalcAABB(const FTransform& BoneTM, float Scale) const; void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FMaterialRenderProxy* MaterialRenderProxy) const;
	void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const FVector& Scale3D, const FColor Color) const;
	float GetClosestPointAndNormal(const FVector& WorldPosition, const FTransform& BodyToWorldTM, FVector& ClosestWorldPosition, FVector& Normal) const;
	void GetElemSolid(const FTransform& ElemTM, const FVector& Scale3D, const FMaterialRenderProxy* MaterialRenderProxy, int32 ViewIndex, FMeshElementCollector& Collector) const;
	FKBoxElem GetFinalScaled(const FVector& Scale3D, const FTransform& RelativeTM) const; FVector::FReal GetScaledVolume(const FVector& Scale3D) const;
	float GetShortestDistanceToPoint(const FVector& WorldPosition, const FTransform& BodyToWorldTM) const; FVector::FReal GetVolume(const FVector& Scale3D) const; void ScaleElem(FVector DeltaSize, float MinSize);
	void SetTransform(const FTransform& InTransform); virtual void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, float Scale, const FColor Color) const; virtual FTransform GetTransform() const;
};
