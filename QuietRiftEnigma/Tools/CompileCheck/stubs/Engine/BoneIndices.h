#pragma once
#include "CoreMinimal.h"
typedef uint16 FBoneIndexType;
struct FMeshPoseBoneIndex { int32 BoneIndex; explicit FMeshPoseBoneIndex(int32 InBoneIndex); int32 GetInt() const; bool IsRootBone() const; bool IsValid() const; bool operator==(const FMeshPoseBoneIndex& Rhs) const; bool operator!=(const FMeshPoseBoneIndex& Rhs) const; };
struct FCompactPoseBoneIndex { int32 BoneIndex; explicit FCompactPoseBoneIndex(int32 InBoneIndex); int32 GetInt() const; bool IsRootBone() const; bool IsValid() const; bool operator==(const FCompactPoseBoneIndex& Rhs) const; bool operator!=(const FCompactPoseBoneIndex& Rhs) const; FCompactPoseBoneIndex& operator++(); };
struct FSkeletonPoseBoneIndex { int32 BoneIndex; explicit FSkeletonPoseBoneIndex(int32 InBoneIndex); int32 GetInt() const; bool IsRootBone() const; bool IsValid() const; bool operator==(const FSkeletonPoseBoneIndex& Rhs) const; bool operator!=(const FSkeletonPoseBoneIndex& Rhs) const; };
