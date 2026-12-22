#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "PhysicsEngine/BoxElem.h"
#include "PhysicsEngine/ConvexElem.h"
#include "PhysicsEngine/SphereElem.h"
#include "PhysicsEngine/SphylElem.h"
#include "PhysicsEngine/TaperedCapsuleElem.h"
struct FKAggregateGeom
{
	UE_STUB_STRUCT(FKAggregateGeom)
	FKAggregateGeom(); FKAggregateGeom(const FKAggregateGeom& Other); ~FKAggregateGeom(); const FKAggregateGeom& operator=(const FKAggregateGeom& Other);
	template<typename T> void AddElement(const T& Elem);
	UPROPERTY() TArray<FKBoxElem> BoxElems; UPROPERTY() TArray<FKConvexElem> ConvexElems; UPROPERTY() TArray<FKSphereElem> SphereElems; UPROPERTY() TArray<FKSphylElem> SphylElems;
	UPROPERTY() TArray<FKTaperedCapsuleElem> TaperedCapsuleElems;
	FBox CalcAABB(const FTransform& Transform) const; void CalcBoxSphereBounds(FBoxSphereBounds& Output, const FTransform& LocalToWorld) const; void EmptyElements(); void EmptyImportedElements(); void FreeRenderInfo();
	SIZE_T GetAllocatedSize() const; FKShapeElem* GetElement(const EAggCollisionShape::Type Type, const int32 Index); FKShapeElem* GetElement(const int32 InIndex); const FKShapeElem* GetElement(const int32 InIndex) const;
	const FKShapeElem* GetElement(const EAggCollisionShape::Type Type, const int32 Index) const; const FKShapeElem* GetElementByName(const FName InName) const; int32 GetElementCount(EAggCollisionShape::Type Type) const;
	int32 GetElementCount() const; int32 GetElementIndexByName(const FName InName) const; FVector::FReal GetScaledVolume(const FVector& Scale3D) const; FVector::FReal GetVolume(const FVector& Scale3D) const; FGuid MakeDDCKey() const;
};
