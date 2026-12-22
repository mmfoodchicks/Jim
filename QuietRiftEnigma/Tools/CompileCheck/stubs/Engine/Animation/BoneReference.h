#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "BoneIndices.h"
struct FBoneContainer; class USkeleton;
struct FBoneReference
{
	UE_STUB_STRUCT(FBoneReference)
	FBoneReference(); FBoneReference(const FName& InBoneName); bool operator==(const FBoneReference& Other) const; bool operator!=(const FBoneReference& Other) const;
	int32 BoneIndex:31; UPROPERTY() FName BoneName; uint32 bUseSkeletonIndex:1; FCompactPoseBoneIndex CachedCompactPoseIndex;
	FCompactPoseBoneIndex GetCompactPoseIndex(const FBoneContainer& RequiredBones) const; FMeshPoseBoneIndex GetMeshPoseIndex(const FBoneContainer& RequiredBones) const;
	FSkeletonPoseBoneIndex GetSkeletonPoseIndex(const FBoneContainer& RequiredBones) const; bool HasValidSetup() const; bool Initialize(const FBoneContainer& RequiredBones); bool Initialize(const USkeleton* Skeleton);
	void InvalidateCachedBoneIndex(); bool IsValidToEvaluate() const; bool IsValidToEvaluate(const FBoneContainer& RequiredBones) const; void Reset(); bool Serialize(FArchive& Ar);
};
