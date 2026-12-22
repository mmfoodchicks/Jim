#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Templates/SubclassOf.h"
#include "Misc/Guid.h"
#include "Animation/AnimTypes.h"
#include "Animation/AnimEnums.h"
#include "Interfaces/Interface_AssetUserData.h"
#include "Interfaces/Interface_PreviewMeshProvider.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/ScriptInterface.h"
class UAnimMetaData; class UAnimationAsset; class UAssetMappingTable; class UPoseAsset; class UThumbnailInfo; class USkeletalMesh; class USkeleton; struct FAnimAssetTickContext; struct FAnimTickRecord; struct FAnimNotifyQueue; struct FAnimExtractContext; struct FMarkerPair; struct FMarkerTickContext; struct FMarkerTickRecord; struct FAnimGroupInstance;
struct FMarkerSyncAnimPosition { UE_STUB_STRUCT(FMarkerSyncAnimPosition) UPROPERTY() FName PreviousMarkerName; UPROPERTY() FName NextMarkerName; UPROPERTY() float PositionBetweenMarkers; FMarkerSyncAnimPosition(); FMarkerSyncAnimPosition(const FName& InPrevMarkerName, const FName& InNextMarkerName, const float& InAlpha); bool IsValid() const; };
struct FDeltaTimeRecord { void Set(float InPrevious, float InDelta); void SetPrevious(float InPrevious); float GetPrevious() const; bool IsPreviousValid() const; float Delta = 0.f; private: float Previous = 0.f; bool bPreviousIsValid = false; };
class UAnimMetaData : public UObject { UE_STUB_CLASS(UAnimMetaData, UObject) UAnimMetaData(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
struct FRootMotionMovementParams
{
	UE_STUB_STRUCT(FRootMotionMovementParams)
	FRootMotionMovementParams(); FRootMotionMovementParams(const FRootMotionMovementParams& Other); FRootMotionMovementParams(const FRootMotionMovementParams&& Other); FRootMotionMovementParams& operator=(const FRootMotionMovementParams& Other);
	static FVector RootMotionScale; UPROPERTY() bool bHasRootMotion; UPROPERTY() float BlendWeight;
	void Accumulate(const FTransform& InTransform); void Accumulate(const FRootMotionMovementParams& MovementParams); void AccumulateWithBlend(const FTransform& InTransform, float InBlendWeight);
	void AccumulateWithBlend(const FRootMotionMovementParams& MovementParams, float InBlendWeight); void Clear(); FRootMotionMovementParams ConsumeRootMotion(float Alpha); const FTransform& GetRootMotionTransform() const;
	void MakeUpToFullWeight(); void ScaleRootMotionTranslation(float TranslationScale); void Set(const FTransform& InTransform);
protected:
	FTransform RootMotionTransform;
};
class UAnimationAsset : public UObject, public IInterface_AssetUserData, public IInterface_PreviewMeshProvider
{
	UE_STUB_CLASS(UAnimationAsset, UObject)
	UAnimationAsset(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	template<typename T> T* FindMetaDataByClass() const;
	UPROPERTY() TArray<TObjectPtr<class UAnimationAsset>> ChildrenAssets; UPROPERTY() TObjectPtr<class UAnimationAsset> ParentAsset; UPROPERTY() TObjectPtr<class UPoseAsset> PreviewPoseAsset;
	UPROPERTY() TObjectPtr<class UThumbnailInfo> ThumbnailInfo;
	void AddMetaData(UAnimMetaData* MetaDataInstance); void EmptyMetaData(); UFUNCTION() UAnimMetaData* FindMetaDataByClass(const TSubclassOf<UAnimMetaData> MetaDataClass) const;
	virtual bool GetAllAnimationSequencesReferred(TArray<class UAnimationAsset*>& AnimationSequences, bool bRecursive = true); const UAssetMappingTable* GetAssetMappingTable() const; virtual int32 GetMarkerUpdateCounter() const;
	virtual float GetMaxCurrentTime(); const TArray<UAnimMetaData*>& GetMetaData() const; UFUNCTION() virtual float GetPlayLength() const; USkeleton* GetSkeleton() const; FGuid GetSkeletonGuid() const;
	FGuid GetSkeletonVirtualBoneGuid() const; virtual TArray<FName>* GetUniqueMarkerNames(); void HandleAnimReferenceCollection(TArray<UAnimationAsset*>& AnimationAssets, bool bRecursive); bool HasParentAsset() const;
	virtual bool IsValidAdditive() const; virtual void OnSetSkeleton(USkeleton* NewSkeleton); bool RemapAsset(UAnimationAsset* SourceAsset, UAnimationAsset* TargetAsset);
	void RemoveMetaData(TArrayView<UAnimMetaData*> MetaDataInstances); void RemoveMetaData(UAnimMetaData* MetaDataInstance); virtual void ReplaceReferredAnimations(const TMap<UAnimationAsset*, UAnimationAsset*>& ReplacementMap);
	bool ReplaceSkeleton(USkeleton* NewSkeleton, bool bConvertSpaces = false); void ResetSkeleton(USkeleton* NewSkeleton); void SetParentAsset(UAnimationAsset* InParentAsset);
	UFUNCTION() void SetPreviewSkeletalMesh(USkeletalMesh* PreviewMesh); void SetSkeleton(USkeleton* NewSkeleton); void SetSkeletonVirtualBoneGuid(FGuid Guid);
	virtual void TickAssetPlayer(FAnimTickRecord& Instance, FAnimNotifyQueue& NotifyQueue, FAnimAssetTickContext& Context) const; void UpdateParentAsset(); void ValidateParentAsset(); void ValidateSkeleton();
	virtual void AddAssetUserData(UAssetUserData* InUserData); virtual const TArray<UAssetUserData*>* GetAssetUserDataArray() const; virtual UAssetUserData* GetAssetUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass);
	virtual void RemoveUserDataOfClass(TSubclassOf<UAssetUserData> InUserDataClass); virtual USkeletalMesh* GetPreviewMesh() const; virtual USkeletalMesh* GetPreviewMesh(bool bFindIfNotSet = false);
	virtual void SetPreviewMesh(USkeletalMesh* PreviewMesh, bool bMarkAsDirty = true);
protected:
	TArray<TObjectPtr<UAnimMetaData>> MetaData; TSoftObjectPtr<class USkeletalMesh> PreviewSkeletalMesh; TObjectPtr<class USkeleton> Skeleton; FGuid SkeletonGuid; FGuid SkeletonVirtualBoneGuid;
	virtual void RefreshParentAssetData(); virtual void RemapTracksToNewSkeleton(USkeleton* NewSkeleton, bool bConvertSpaces);
};
