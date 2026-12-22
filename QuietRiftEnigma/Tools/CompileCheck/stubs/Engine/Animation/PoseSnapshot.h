#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
struct FPoseSnapshot
{
	UE_STUB_STRUCT(FPoseSnapshot)
	FPoseSnapshot();
	UPROPERTY() bool bIsValid; UPROPERTY() TArray<FName> BoneNames; UPROPERTY() TArray<FTransform> LocalTransforms; UPROPERTY() FName SkeletalMeshName; UPROPERTY() FName SnapshotName;
	void Reset();
};
