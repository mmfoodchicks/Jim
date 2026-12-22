#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/InstancedStaticMeshComponent.h"
class FClusterBuilder; struct FClusterNode;
class UHierarchicalInstancedStaticMeshComponent : public UInstancedStaticMeshComponent
{
	UE_STUB_CLASS(UHierarchicalInstancedStaticMeshComponent, UInstancedStaticMeshComponent)
	UHierarchicalInstancedStaticMeshComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UHierarchicalInstancedStaticMeshComponent();
	bool bAutoRebuildTreeOnInstanceChanges; bool bCanEnableDensityScaling; bool bConcurrentChanges; uint32 bEnableDensityScaling:1; bool bIsAsyncBuilding; bool bIsOutOfDate; FBox BuiltInstanceBounds;
	uint32 bUseTranslatedInstanceSpace:1; FBoxSphereBounds CacheMeshExtendedBounds; TSharedPtr<TArray<FClusterNode>, ESPMode::ThreadSafe> ClusterTreePtr; float CurrentDensityScaling; int32 InstanceCountToRender;
	int32 NumBuiltInstances; int32 NumBuiltRenderInstances; int32 OcclusionLayerNumNodes; TArray<int32> SortedInstances; FVector TranslatedInstanceSpaceOrigin; FBox UnbuiltInstanceBounds; TArray<FBox> UnbuiltInstanceBoundsList;
	static FBox GetClusterTreeBounds(TArray<FClusterNode> const& InClusterTree, const FVector& InOffset);
	void ApplyBuildTreeAsync(ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent, TSharedRef<FClusterBuilder, ESPMode::ThreadSafe> Builder, double StartTime);
	bool BuildTreeIfOutdated(bool Async, bool ForceUpdate); int32 DesiredInstancesPerLeaf() const; FVector GetAverageScale() const; int32 GetOverlappingBoxCount(const FBox& Box) const;
	void GetOverlappingBoxTransforms(const FBox& Box, TArray<FTransform>& OutTransforms) const; int32 GetOverlappingSphereCount(const FSphere& Sphere) const; void GetTree(TArray<FClusterNode>& OutClusterTree) const;
	bool IsAsyncBuilding() const; bool IsTreeFullyBuilt() const; void UpdateDensityScaling(); virtual int32 AddInstance(const FTransform& InstanceTransform, bool bWorldSpace = false);
	virtual TArray<int32> AddInstances(const TArray<FTransform>& InstanceTransforms, bool bShouldReturnIndices, bool bWorldSpace = false, bool bUpdateNavigation = true);
	virtual bool BatchUpdateInstancesData(int32 StartInstanceIndex, int32 NumInstances, FInstancedStaticMeshInstanceData* StartInstanceData, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	virtual bool BatchUpdateInstancesTransform(int32 StartInstanceIndex, int32 NumInstances, const FTransform& NewInstancesTransform, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	virtual bool BatchUpdateInstancesTransforms(int32 StartInstanceIndex, TArrayView<const FTransform> NewInstancesTransforms, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	virtual bool BatchUpdateInstancesTransforms(int32 StartInstanceIndex, const TArray<FTransform>& NewInstancesTransforms, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false);
	virtual void ClearInstances(); virtual TArray<int32> GetInstancesOverlappingBox(const FBox& Box, bool bBoxInWorldSpace = true) const;
	virtual TArray<int32> GetInstancesOverlappingSphere(const FVector& Center, float Radius, bool bSphereInWorldSpace = true) const; virtual int32 GetNumRenderInstances() const;
	virtual void PreAllocateInstancesMemory(int32 AddedInstanceCount); virtual bool RemoveInstance(int32 InstanceIndex); virtual bool RemoveInstances(const TArray<int32>& InstancesToRemove);
	virtual bool RemoveInstances(const TArray<int32>& InstancesToRemove, bool bInstanceArrayAlreadySortedInReverseOrder);
	virtual bool SetCustomData(int32 InstanceIndex, TArrayView<const float> CustomDataFloats, bool bMarkRenderStateDirty = false);
	virtual bool SetCustomDataValue(int32 InstanceIndex, int32 CustomDataIndex, float CustomDataValue, bool bMarkRenderStateDirty = false); virtual bool SupportsRemoveSwap() const;
	virtual bool UpdateInstanceTransform(int32 InstanceIndex, const FTransform& NewInstanceTransform, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false); virtual void PostStaticMeshCompilation();
	virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual void PropagateLightingScenarioChange() const;
protected:
	float ActualInstancesPerLeaf() const; void ApplyBuildTree(FClusterBuilder& Builder, const bool bWasAsyncBuild); void ApplyEmpty(); virtual void BuildTree(); virtual void BuildTreeAsync();
	FVector CalcTranslatedInstanceSpaceOrigin() const; void FlushAccumulatedNavigationUpdates(); void GetInstanceTransforms(TArray<FMatrix>& InstanceTransforms, FVector const& Offset) const; int32 GetVertsForLOD(int32 LODIndex);
	void PostBuildStats(); void RemoveInstancesInternal(TConstArrayView<int32> InstanceIndices); virtual void GetNavigationPerInstanceTransforms(const FBox& AreaBox, TArray<FTransform>& InstanceData) const;
	virtual FVector GetTranslatedInstanceSpaceOrigin() const; virtual void OnPostLoadPerInstanceData(); virtual void PartialNavigationUpdate(int32 InstanceIdx); virtual bool SupportsPartialNavigationUpdate() const;
};
