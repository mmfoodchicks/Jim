#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
class FPrimitiveDrawInterface; class FMaterialRenderProxy; class FMeshElementCollector; struct FUserData;
namespace EAggCollisionShape { enum Type { Sphere, Box, Sphyl, Convex, TaperedCapsule, LevelSet, SkinnedLevelSet, MLLevelSet, SkinnedTriangleMesh, Unknown }; }
struct FKShapeElem
{
	UE_STUB_STRUCT(FKShapeElem)
	FKShapeElem(); FKShapeElem(EAggCollisionShape::Type InShapeType); FKShapeElem(const FKShapeElem& Copy); virtual ~FKShapeElem(); const FKShapeElem& operator=(const FKShapeElem& Other);
	static constexpr EAggCollisionShape::Type StaticShapeType = EAggCollisionShape::Unknown; template<typename T> T* GetShapeCheck();
	UPROPERTY() uint8 bIsGenerated:1; UPROPERTY() float RestOffset;
	virtual void DrawElemSolid(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const float Scale, const FMaterialRenderProxy* MaterialRenderProxy) const;
	virtual void DrawElemWire(FPrimitiveDrawInterface* PDI, const FTransform& ElemTM, const float Scale, const FColor Color) const; ECollisionEnabled::Type GetCollisionEnabled() const; bool GetContributeToMass() const;
	const FName& GetName() const; EAggCollisionShape::Type GetShapeType() const; virtual FTransform GetTransform() const; const FUserData* GetUserData() const; void SetCollisionEnabled(ECollisionEnabled::Type InCollisionEnabled);
	void SetContributeToMass(bool bInContributeToMass); void SetName(const FName& InName);
protected:
	UPROPERTY() uint8 bContributeToMass:1; UPROPERTY() TEnumAsByte<ECollisionEnabled::Type> CollisionEnabled; UPROPERTY() FName Name; EAggCollisionShape::Type ShapeType;
	void CloneElem(const FKShapeElem& Other);
};
