#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PhysicsEngine/ShapeElem.h"
struct FKBoxElem;
struct FKConvexElem : public FKShapeElem
{
	UE_STUB_STRUCT(FKConvexElem)
	enum class EConvexDataUpdateMethod : uint8 { AlwaysUpdate, UpdateConvexDataOnlyIfMissing };
	FKConvexElem(); FKConvexElem(const FKConvexElem& Other); ~FKConvexElem(); const FKConvexElem& operator=(const FKConvexElem& Other);
	static constexpr EAggCollisionShape::Type StaticShapeType = EAggCollisionShape::Convex;
	UPROPERTY() FBox ElemBox; UPROPERTY() TArray<int32> IndexData; UPROPERTY() TArray<FVector> VertexData;
	void BakeTransformToVerts(); FBox CalcAABB(const FTransform& BoneTM, const FVector& Scale3D) const; void ComputeChaosConvexIndices(bool bForceCompute); void ConvexFromBoxElem(const FKBoxElem& InBox);
	void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const float Scale, const FMaterialRenderProxy* MaterialRenderProxy) const; TArray<int32> GetChaosConvexIndices() const;
	float GetClosestPointAndNormal(const FVector& WorldPosition, const FTransform& BodyToWorldTM, FVector& ClosestWorldPosition, FVector& Normal) const; void GetPlanes(TArray<FPlane>& Planes) const;
	FVector::FReal GetScaledVolume(const FVector& Scale3D) const; float GetShortestDistanceToPoint(const FVector& WorldPosition, const FTransform& BodyToWorldTM) const; FVector::FReal GetVolume(const FVector& Scale) const;
	bool HullFromPlanes(const TArray<FPlane>& InPlanes, const TArray<FVector>& SnapVerts, float InSnapDistance); void Reset(); void ResetChaosConvexMesh(); void ScaleElem(FVector DeltaSize, float MinSize);
	void SetTransform(const FTransform& InTransform); void UpdateElemBox(); virtual void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const float Scale, const FColor Color) const;
	virtual FTransform GetTransform() const;
protected:
	FTransform Transform;
};
