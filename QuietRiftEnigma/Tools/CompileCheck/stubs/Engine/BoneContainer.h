#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "BoneIndices.h"
#include "ReferenceSkeleton.h"
#include "Animation/BoneReference.h"
#include "Animation/AnimTypes.h"
class UObject; class USkeletalMesh; class USkeleton;
struct FBoneContainer { FBoneContainer(); bool IsValid() const; UObject* GetAsset() const; USkeletalMesh* GetSkeletalMeshAsset() const; USkeleton* GetSkeletonAsset() const; const FReferenceSkeleton& GetReferenceSkeleton() const; const int32 GetNumBones() const; const int32 GetCompactPoseNumBones() const; const TArray<FBoneIndexType>& GetBoneIndicesArray() const; };
