#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Engine/EngineTypes.h"
#include "BodySetupEnums.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BodyInstance.h"
#include "BodySetupCore.h"
class UModel; class UPhysicalMaterial; class UPrimitiveComponent; class UBodySetup;
DECLARE_DELEGATE_OneParam(FOnAsyncPhysicsCookFinished, bool);
class UBodySetup : public UBodySetupCore
{
	UE_STUB_CLASS(UBodySetup, UBodySetupCore)
	UBodySetup(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UBodySetup();
	UPROPERTY() FKAggregateGeom AggGeom; UPROPERTY() uint8 bConsiderForBounds:1; uint8 bCreatedPhysicsMeshes:1; UPROPERTY() uint8 bDoubleSidedGeometry:1; uint8 bFailedToCreatePhysicsMeshes:1;
	UPROPERTY() uint8 bGenerateMirroredCollision:1; UPROPERTY() uint8 bGenerateNonMirroredCollision:1; uint8 bHasCookedCollisionData:1; UPROPERTY() uint8 bMeshCollideAll:1; UPROPERTY() uint8 bNeverNeedsCookedCollisionData:1;
	FGuid BodySetupGuid; UPROPERTY() uint8 bSharedCookedData:1; UPROPERTY() uint8 bSupportUVsAndFaceRemap:1; UPROPERTY() FVector BuildScale3D; UPROPERTY() FBodyInstance DefaultInstance; TArray<int32> FaceRemap;
	UPROPERTY() TObjectPtr<class UPhysicalMaterial> PhysMaterial; UPROPERTY() FWalkableSlopeOverride WalkableSlopeOverride; UPROPERTY() UE_DEPRECATED(5.0, "bAlwaysFullAnimWeight_DEPRECATED") uint8 bAlwaysFullAnimWeight_DEPRECATED:1;
	UPROPERTY() UE_DEPRECATED(5.0, "BuildScale_DEPRECATED") float BuildScale_DEPRECATED;
	void AbortPhysicsMeshAsyncCreation(); bool AddCollisionElemFrom(const FKAggregateGeom& FromAggGeom, const EAggCollisionShape::Type ShapeType, const int32 ElemIndex); void AddCollisionFrom(const FKAggregateGeom& FromAggGeom);
	void AddCollisionFrom(UBodySetup* FromSetup); virtual float CalculateMass(const UPrimitiveComponent* Component) const; bool CalcUVAtLocation(const FVector& BodySpaceLocation, int32 FaceIndex, int32 UVChannel, FVector2D& UV) const;
	void ClearPhysicsMeshes(); void CopyBodyPropertiesFrom(const UBodySetup* FromSetup); virtual void CopyBodySetupProperty(const UBodySetup* Other); bool CreateFromModel(UModel* InModel, bool bRemoveExisting);
	virtual void CreatePhysicsMeshes(); void CreatePhysicsMeshesAsync(FOnAsyncPhysicsCookFinished OnAsyncPhysicsCookFinished);
	float GetClosestPointAndNormal(const FVector& WorldPosition, const FTransform& BodyToWorldTM, FVector& ClosestWorldPosition, FVector& FeatureNormal, bool bUseConvexShapes) const; void GetGeometryDDCKey(FString& OutString) const;
	UPhysicalMaterial* GetPhysMaterial() const; virtual FVector::FReal GetScaledVolume(const FVector& Scale) const;
	float GetShortestDistanceToPoint(const FVector& WorldPosition, const FTransform& BodyToWorldTM, bool bUseConvexShapes) const; virtual float GetVolume(const FVector& Scale) const; virtual void InvalidatePhysicsData();
	void RemoveSimpleCollision(); void RescaleSimpleCollision(FVector BuildScale); void UpdateTriMeshVertices(const TArray<FVector>& NewPositions);
};
