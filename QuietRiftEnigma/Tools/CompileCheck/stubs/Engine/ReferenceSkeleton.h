#pragma once
#include "CoreMinimal.h"
#include "BoneIndices.h"
#include "Containers/Map.h"
class USkeleton; class UObject; struct FReferenceSkeletonModifier; struct FReferenceSkeleton;
struct FVirtualBoneRefData { int32 VBRefSkelIndex; int32 SourceRefSkelIndex; int32 TargetRefSkelIndex; FVirtualBoneRefData(int32 InVBRefSkelIndex, int32 InSourceRefSkelIndex, int32 InTargetRefSkelIndex); };
struct FMeshBoneInfo
{
	FMeshBoneInfo(); FMeshBoneInfo(const FName& InName, const FString& InExportName, int32 InParentIndex); bool operator==(const FMeshBoneInfo& B) const; friend FArchive& operator<<(FArchive& Ar, FMeshBoneInfo& F);
	FName Name; int32 ParentIndex;
#if WITH_EDITORONLY_DATA
	FString ExportName;
#endif
};
struct FReferenceSkeleton
{
	FReferenceSkeleton(bool bInOnlyOneRootAllowed = true);
	friend FReferenceSkeletonModifier;
	static int32 BRANCH_CACHE_INVALID_INDEX;
	bool BoneIsChildOf(const int32 ChildBoneIndex, const int32 ParentBoneIndex) const; void Empty(int32 Size); void EnsureParentsExist(TArray<FBoneIndexType>& InOutBoneSortedArray) const;
	void EnsureParentsExistAndSort(TArray<FBoneIndexType>& InOutBoneUnsortedArray) const; int32 FindBoneIndex(const FName& BoneName) const; int32 FindRawBoneIndex(const FName& BoneName) const;
	FTransform GetBoneAbsoluteTransform(const int32 InBoneIndex) const; void GetBoneAbsoluteTransforms(TArray<FTransform>& OutAbsoluteTransforms) const; FName GetBoneName(const int32 BoneIndex) const; SIZE_T GetDataSize() const;
	int32 GetDepthBetweenBones(const int32 BoneIndex, const int32 ParentBoneIndex) const; int32 GetDirectChildBones(int32 ParentBoneIndex, TArray<int32>& Children) const; int32 GetNum() const;
	int32 GetParentIndex(const int32 BoneIndex) const; FTransform GetRawBoneAbsoluteTransform(const int32 InRawBoneIndex) const; void GetRawBoneAbsoluteTransforms(TArray<FTransform>& OutAbsoluteTransforms) const;
	int32 GetRawBoneNum() const; void GetRawChildrenIndicesCached(const int32 BoneIndex, TArray<int32>& OutChildren) const; void GetRawChildrenIndicesRecursiveCached(const int32 BoneIndex, TArray<int32>& OutChildren) const;
	int32 GetRawDirectChildBones(int32 ParentBoneIndex, TArray<int32>& Children) const; const TMap<FName, int32>& GetRawNameToIndexMap() const; int32 GetRawParentIndex(const int32 BoneIndex) const;
	const TArray<FMeshBoneInfo>& GetRawRefBoneInfo() const; TArray<FName> GetRawRefBoneNames() const; const TArray<FTransform>& GetRawRefBonePose() const; const TArray<FMeshBoneInfo>& GetRefBoneInfo() const;
	const TArray<FTransform>& GetRefBonePose() const; const TArray<FBoneIndexType>& GetRequiredVirtualBones() const; const TArray<FVirtualBoneRefData>& GetVirtualBoneRefData() const; bool IsValidIndex(int32 Index) const;
	bool IsValidRawIndex(int32 Index) const; void RebuildNameToIndexMap(); void RebuildRefSkeleton(const USkeleton* Skeleton, bool bRebuildNameMap);
	TArray<int32> RemoveBonesByName(USkeleton* Skeleton, const TArray<FName>& BonesToRemove); void RemoveDuplicateBones(const UObject* Requester, TArray<FBoneIndexType>& DuplicateBones);
protected:
	bool bOnlyOneRootAllowed; TArray<int32> CachedEndOfBranchIndicesRaw; TMap<FName, int32> FinalNameToIndexMap; TArray<FMeshBoneInfo> FinalRefBoneInfo; TArray<FTransform> FinalRefBonePose; TMap<FName, int32> RawNameToIndexMap;
	TArray<FMeshBoneInfo> RawRefBoneInfo; TArray<FTransform> RawRefBonePose; TArray<FBoneIndexType> RequiredVirtualBones; TArray<FVirtualBoneRefData> UsedVirtualBoneData;
};
