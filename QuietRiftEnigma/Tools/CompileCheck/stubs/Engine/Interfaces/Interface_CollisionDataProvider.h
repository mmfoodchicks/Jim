#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
struct FTriMeshCollisionData; struct FTriMeshCollisionDataEstimates;
class UInterface_CollisionDataProvider : public UInterface { UE_STUB_CLASS(UInterface_CollisionDataProvider, UInterface) UInterface_CollisionDataProvider(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IInterface_CollisionDataProvider
{
	UE_STUB_INTERFACE(Interface_CollisionDataProvider)
	virtual bool GetPhysicsTriMeshData(FTriMeshCollisionData* CollisionData, bool InUseAllTriData); virtual bool ContainsPhysicsTriMeshData(bool InUseAllTriData) const; virtual bool WantsNegXTriMesh(); virtual void GetMeshId(FString& OutMeshId); virtual bool PollAsyncPhysicsTriMeshData(bool InUseAllTriData) const; virtual bool GetTriMeshSizeEstimates(FTriMeshCollisionDataEstimates& OutTriMeshEstimates, bool bInUseAllTriData) const;
};
