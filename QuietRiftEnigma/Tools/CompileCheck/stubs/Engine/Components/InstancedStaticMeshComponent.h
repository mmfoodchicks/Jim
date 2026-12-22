#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Misc/Guid.h"
#include "Engine/EngineTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "InstanceDataTypes.h"
struct FNavigableGeometryExport; struct FNavigationRelevantData; class UPhysicsMaterial_Stub; struct FInstancedStaticMeshSceneProxyDesc; class UInstancedStaticMeshComponent;
struct FInstancedStaticMeshInstanceData { UE_STUB_STRUCT(FInstancedStaticMeshInstanceData) UPROPERTY() FMatrix Transform; FInstancedStaticMeshInstanceData(); FInstancedStaticMeshInstanceData(const FMatrix& InTransform); bool operator==(const FInstancedStaticMeshInstanceData& Other) const; };
struct FInstancedStaticMeshLightMapInstanceData { UE_STUB_STRUCT(FInstancedStaticMeshLightMapInstanceData) UPROPERTY() FVector2D LightmapUVBias; UPROPERTY() FVector2D ShadowmapUVBias; FInstancedStaticMeshLightMapInstanceData(); };
struct FInstancedStaticMeshRandomSeed { UE_STUB_STRUCT(FInstancedStaticMeshRandomSeed) UPROPERTY() int32 StartInstanceIndex = 0; UPROPERTY() int32 RandomSeed = 0; };
class UInstancedStaticMeshComponent : public UStaticMeshComponent
{
	UE_STUB_CLASS(UInstancedStaticMeshComponent, UStaticMeshComponent)
	UInstancedStaticMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UInstancedStaticMeshComponent();
	UPROPERTY() TArray<FInstancedStaticMeshRandomSeed> AdditionalRandomSeeds; UPROPERTY() uint8 bDisableCollision:1; bool bForceShowAllInstancesDetails; UPROPERTY() uint8 bInheritPerInstanceData:1; uint8 bSupportRemoveAtSwap:1;
	UPROPERTY() uint8 bUseGpuLodSelection:1; TArray<FBodyInstance*> InstanceBodies; UPROPERTY() int32 InstanceEndCullDistance; UPROPERTY() float InstanceLODDistanceScale; UPROPERTY() int32 InstanceMinDrawDistance;
	UPROPERTY() TArray<int32> InstanceReorderTable; UPROPERTY() int32 InstanceStartCullDistance; UPROPERTY() int32 InstancingRandomSeed; UPROPERTY() int32 NumCustomDataFloats; UPROPERTY() TArray<FMatrix> PerInstancePrevTransform;
	UPROPERTY() TArray<float> PerInstanceSMCustomData; UPROPERTY() TArray<FInstancedStaticMeshInstanceData> PerInstanceSMData; UPROPERTY() FTransform PreviousComponentTransform; SIZE_T ProxySize; TBitArray<> SelectedInstances;
	UFUNCTION() virtual int32 AddInstance(const FTransform& InstanceTransform, bool bWorldSpace = false); FPrimitiveInstanceId AddInstanceById(const FTransform& InstanceTransforms, bool bWorldSpace = false);
	UFUNCTION() virtual TArray<int32> AddInstances(const TArray<FTransform>& InstanceTransforms, bool bShouldReturnIndices, bool bWorldSpace = false, bool bUpdateNavigation = true);
	TArray<FPrimitiveInstanceId> AddInstancesById(const TArrayView<const FTransform>& InstanceTransforms, bool bWorldSpace = false, bool bUpdateNavigation = true);
	UFUNCTION() int32 AddInstanceWorldSpace(const FTransform& WorldTransform);
	virtual bool BatchUpdateInstancesData(int32 StartInstanceIndex, int32 NumInstances, FInstancedStaticMeshInstanceData* StartInstanceData, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	UFUNCTION() virtual bool BatchUpdateInstancesTransform(int32 StartInstanceIndex, int32 NumInstances, const FTransform& NewInstancesTransform, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	virtual bool BatchUpdateInstancesTransforms(int32 StartInstanceIndex, const TArray<FTransform>& NewInstancesTransforms, const TArray<FTransform>& NewInstancesPrevTransforms, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	virtual bool BatchUpdateInstancesTransforms(int32 StartInstanceIndex, TArrayView<const FTransform> NewInstancesTransforms, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	UFUNCTION() virtual bool BatchUpdateInstancesTransforms(int32 StartInstanceIndex, const TArray<FTransform>& NewInstancesTransforms, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	UFUNCTION() virtual void ClearInstances(); void ClearInstanceSelection(); UFUNCTION() void GetCullDistances(int32& OutStartCullDistance, int32& OutEndCullDistance) const; UFUNCTION() int32 GetInstanceCount() const;
	int32 GetInstanceIndexForId(FPrimitiveInstanceId InstanceId) const; bool GetInstancePrevTransform(int32 InstanceIndex, FTransform& OutInstanceTransform, bool bWorldSpace = false) const;
	void GetInstancesMinMaxScale(FVector& MinScale, FVector& MaxScale) const; UFUNCTION() virtual TArray<int32> GetInstancesOverlappingBox(const FBox& Box, bool bBoxInWorldSpace = true) const;
	UFUNCTION() virtual TArray<int32> GetInstancesOverlappingSphere(const FVector& Center, float Radius, bool bSphereInWorldSpace = true) const;
	UFUNCTION() bool GetInstanceTransform(int32 InstanceIndex, FTransform& OutInstanceTransform, bool bWorldSpace = false) const; UFUNCTION() float GetLODDistanceScale() const; int32 GetNumInstances() const;
	virtual int32 GetNumRenderInstances() const; int32 GetRenderIndex(int32 InInstanceIndex) const; virtual FVector GetTranslatedInstanceSpaceOrigin() const; void InvalidateInstanceDataTracking();
	bool IsInstanceSelected(int32 InInstanceIndex) const; virtual bool IsInstanceTouchingSelectionBox(int32 InstanceIndex, const FBox& InBox, const bool bMustEncompassEntireInstance) const;
	bool IsValidId(FPrimitiveInstanceId InstanceId); UFUNCTION() bool IsValidInstance(int32 InstanceIndex) const; void OnPostPopulatePerInstanceData(); virtual void PartialNavigationUpdate(int32 InstanceIdx);
	virtual void PartialNavigationUpdates(TConstArrayView<FTransform> InstanceTransforms); virtual void PreAllocateInstancesMemory(int32 AddedInstanceCount); UFUNCTION() virtual bool RemoveInstance(int32 InstanceIndex);
	void RemoveInstanceById(FPrimitiveInstanceId InstanceId); virtual bool RemoveInstances(const TArray<int32>& InstancesToRemove, bool bInstanceArrayAlreadySortedInReverseOrder);
	UFUNCTION() virtual bool RemoveInstances(const TArray<int32>& InstancesToRemove); virtual void RemoveInstancesById(const TArrayView<const FPrimitiveInstanceId>& InstanceIds, bool bUpdateNavigation = true);
	void SelectInstance(bool bInSelected, int32 InInstanceIndex, int32 InInstanceCount = 1); void SetBakedLightingDataChanged(int32 InInstanceIndex); void SetBakedLightingDataChangedAll();
	UFUNCTION() void SetCullDistances(int32 StartCullDistance, int32 EndCullDistance); virtual bool SetCustomData(int32 InstanceIndex, TArrayView<const float> CustomDataFloats, bool bMarkRenderStateDirty = false);
	virtual bool SetCustomData(int32 InstanceIndexStart, int32 InstanceIndexEnd, TConstArrayView<float> CustomDataFloats, bool bMarkRenderStateDirty = false);
	void SetCustomDataById(const TArrayView<const FPrimitiveInstanceId>& InstanceIds, TArrayView<const float> CustomDataFloats); void SetCustomDataById(FPrimitiveInstanceId InstanceId, TArrayView<const float> CustomDataFloats);
	UFUNCTION() virtual bool SetCustomDataValue(int32 InstanceIndex, int32 CustomDataIndex, float CustomDataValue, bool bMarkRenderStateDirty = false);
	void SetCustomDataValueById(FPrimitiveInstanceId InstanceId, int32 CustomDataIndex, float CustomDataValue); void SetHasPerInstancePrevTransforms(bool bInHasPreviousTransforms);
	UFUNCTION() void SetLODDistanceScale(float InLODDistanceScale); UFUNCTION() virtual void SetNumCustomDataFloats(int32 InNumCustomDataFloats);
	void SetPreviousTransformById(FPrimitiveInstanceId InstanceId, const FTransform& NewPrevInstanceTransform, bool bWorldSpace = false); void SetRemoveSwap(); void SetUseConservativeBounds(bool bValue);
	virtual bool SupportsRemoveSwap() const; void UpdateComponentTransform(EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport);
	UFUNCTION() virtual bool UpdateInstanceTransform(int32 InstanceIndex, const FTransform& NewInstanceTransform, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	void UpdateInstanceTransformById(FPrimitiveInstanceId InstanceId, const FTransform& NewInstanceTransform, bool bWorldSpace = false, bool bTeleport = false); virtual float GetTextureStreamingTransformScale() const;
	virtual void PostStaticMeshCompilation(); virtual bool CanEditSimulatePhysics(); virtual bool ComponentIsTouchingSelectionBox(const FBox& InSelBBox, const bool bConsiderOnlyBSP, const bool bMustEncompassEntireComponent) const;
	virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual FBodyInstance* GetBodyInstance(FName BoneName = NAME_None, bool bGetWelded = true, int32 Index = INDEX_NONE) const;
	virtual void GetLightAndShadowMapMemoryUsage(int32& LightMapMemoryUsage, int32& ShadowMapMemoryUsage) const; virtual FMatrix GetRenderMatrix() const;
	virtual bool LineTraceComponent(FHitResult& OutHit, const FVector Start, const FVector End, const FCollisionQueryParams& Params);
	virtual bool OverlapComponent(const FVector& Pos, const FQuat& Rot, const FCollisionShape& CollisionShape) const; virtual void RecreateInstanceBody(int32 InstanceBodyIndex); virtual bool SupportsStaticLighting() const;
	virtual bool SweepComponent(FHitResult& OutHit, const FVector Start, const FVector End, const FQuat& ShapeWorldRotation, const FCollisionShape& CollisionShape, bool bTraceComplex);
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual void OnUpdateTransform(EUpdateTransformFlags UpdateTransformFlags, ETeleportType Teleport); virtual void PropagateLightingScenarioChange();
	virtual void UpdateBounds(); virtual FBox GetStreamingBounds() const; virtual bool IsHLODRelevant() const; virtual bool IsNavigationRelevant() const; virtual void OnRegister(); virtual void OnUnregister();
	virtual void SendRenderInstanceData_Concurrent(); virtual bool ShouldCreatePhysicsState() const; virtual bool DoCustomNavigableGeometryExport(FNavigableGeometryExport& GeomExport) const; virtual FBox GetNavigationBounds() const;
	virtual void GetNavigationData(FNavigationRelevantData& Data) const; virtual bool ShouldSkipDirtyAreaOnAddOrRemove() const;
protected:
	TArray<FBodyInstance*> AsyncDestroyPhysicsStatePayload; uint8 bHasPreviousTransforms:1; uint8 bIsUpdatingBounds:1; bool bNavigationCachedBoundsUpdated; uint8 bUseConservativeBounds:1; FBox CachedConservativeInstanceBounds;
	int32 AddInstanceInternal(int32 InstanceIndex, FInstancedStaticMeshInstanceData* InNewInstanceData, const FTransform& InstanceTransform, bool bWorldSpace);
	TArray<int32> AddInstancesInternal(TConstArrayView<FTransform> InstanceTransforms, bool bShouldReturnIndices, bool bWorldSpace, bool bUpdateNavigation); void CalcAndCacheNavigationBounds();
	FBoxSphereBounds CalcBoundsImpl(const FTransform& BoundTransform, bool bForNavigation) const; FBoxSphereBounds CalcBoundsImpl(const FTransform& BoundTransform, const FBox& InstanceBounds) const; void ClearAllInstanceBodies();
	void CreateAllInstanceBodies(); virtual void FullNavigationUpdate(); FBox GetInstanceNavigationBounds() const; virtual void GetNavigationPerInstanceTransforms(const FBox& AreaBox, TArray<FTransform>& InstanceData) const;
	void InitializeInstancingRandomSeed(const bool bAllowRandomSeedValue);
	void InitInstanceBody(int32 InstanceIdx, FBodyInstance* InstanceBodyInstance, FBodyInstance* ReferenceBodyInstance, bool bRuntimeBodyInstance, UBodySetup* BodySetup);
	void InitInstanceBody(int32 InstanceIdx, FBodyInstance* InBodyInstance); void InvalidateCachedBounds(); virtual void OnPostLoadPerInstanceData();
	bool RemoveInstanceInternal(int32 InstanceIndex, bool InstanceAlreadyRemoved, bool bForceRemoveAtSwap, bool bUpdateNavigation); void SerializeRenderData(FArchive& Ar); virtual bool SupportsPartialNavigationUpdate() const;
	virtual bool ComponentOverlapComponentImpl(UPrimitiveComponent* PrimComp, const FVector Pos, const FQuat& Rot, const FCollisionQueryParams& Params);
	virtual bool ComponentOverlapMultiImpl(TArray<struct FOverlapResult>& OutOverlaps, const UWorld* InWorld, const FVector& Pos, const FQuat& Rot, ECollisionChannel TestChannel, const FComponentQueryParams& Params, const FCollisionObjectQueryParams& ObjectQueryParams) const;
	virtual void OnCreatePhysicsState(); virtual void OnDestroyPhysicsState(); virtual void OnAsyncDestroyPhysicsStateBegin_GameThread();
};
