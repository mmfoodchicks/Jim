#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimSequenceBase.h"
#include "UObject/ScriptInterface.h"
class UAnimCompositeBase; class UAnimSequenceBase; struct FAnimTrack; struct FAnimExtractContext; class UAnimNotifyState;
struct FAnimSegment
{
	UE_STUB_STRUCT(FAnimSegment)
	FAnimSegment(); FAnimSegment(const FAnimSegment&); FAnimSegment(FAnimSegment&&); FAnimSegment& operator=(const FAnimSegment&); FAnimSegment& operator=(FAnimSegment&&);
	UPROPERTY() float AnimEndTime; UPROPERTY() float AnimPlayRate; UPROPERTY() float AnimStartTime; UPROPERTY() float CachedPlayLength; UPROPERTY() int32 LoopingCount; UPROPERTY() float StartPos;
	float ConvertTrackPosToAnimPos(const float& TrackPosition) const; UAnimSequenceBase* GetAnimationData(float PositionInTrack, float& PositionInAnim) const;
	void GetAnimNotifiesFromTrackPositions(const float& PreviousTrackPosition, const float& CurrentTrackPosition, FAnimNotifyContext& NotifyContext) const; const TObjectPtr<UAnimSequenceBase>& GetAnimReference() const;
	float GetEndPos() const; float GetLength() const; float GetValidPlayRate() const; bool IsIncluded(float InStartPos, float InEndPos) const; bool IsInRange(float CurPos) const; bool IsNotifyAvailable() const;
	bool IsPlayLengthOutOfDate() const; bool IsValid() const; void SetAnimReference(UAnimSequenceBase* InAnimReference, bool bInitialize); void UpdateCachedPlayLength();
protected:
	bool bValid;
};
struct FAnimTrack
{
	UE_STUB_STRUCT(FAnimTrack)
	FAnimTrack();
	UPROPERTY() TArray<FAnimSegment> AnimSegments;
	void CollapseAnimSegments(); bool ContainRecursive(const TArray<UAnimCompositeBase*>& CurrentAccumulatedList); void EnableRootMotionSettingFromMontage(bool bInEnableRootMotion, const ERootMotionRootLock::Type InRootMotionRootLock);
	UAnimSequence* GetAdditiveBasePose() const; bool GetAllAnimationSequencesReferred(TArray<UAnimationAsset*>& AnimationAssets, bool bRecursive) const;
	void GetAnimationPose(FAnimationPoseData& OutAnimationPoseData, const FAnimExtractContext& ExtractionContext) const;
	void GetAnimNotifiesFromTrackPositions(const float& PreviousTrackPosition, const float& CurrentTrackPosition, FAnimNotifyContext& NotifyContext) const; float GetLength() const; FAnimSegment* GetSegmentAtTime(float InTime);
	const FAnimSegment* GetSegmentAtTime(float InTime) const; int32 GetSegmentIndexAtTime(float InTime) const; int32 GetTotalBytesUsed() const; int32 GetTrackAdditiveType() const; bool HasRootMotion() const;
	void InvalidateRecursiveAsset(UAnimCompositeBase* CheckAsset); bool IsAdditive() const; bool IsNotifyAvailable() const; bool IsRotationOffsetAdditive() const;
	bool IsValidToAdd(const UAnimSequenceBase* SequenceBase, FText* OutReason) const; void ReplaceReferredAnimations(const TMap<UAnimationAsset*, UAnimationAsset*>& ReplacementMap); void SortAnimSegments(); void ValidateSegmentTimes();
};
class UAnimCompositeBase : public UAnimSequenceBase
{
	UE_STUB_CLASS(UAnimCompositeBase, UAnimSequenceBase)
	UAnimCompositeBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual bool ContainRecursive(TArray<UAnimCompositeBase*>& CurrentAccumulatedList);
	void ExtractRootMotionFromTrack(const FAnimTrack& SlotAnimTrack, float StartTrackPosition, float EndTrackPosition, FRootMotionMovementParams& RootMotion) const;
	void ExtractRootMotionFromTrack(const FAnimTrack& SlotAnimTrack, float StartTrackPosition, float EndTrackPosition, const FAnimExtractContext& Context, FRootMotionMovementParams& RootMotion) const;
	FFrameRate GetCommonTargetFrameRate() const; virtual void InvalidateRecursiveAsset(); virtual void SetCompositeLength(float InLength); virtual void UpdateCommonTargetFrameRate(); virtual FFrameRate GetSamplingFrameRate() const;
	virtual void PopulateWithExistingModel(TScriptInterface<IAnimationDataModel> ExistingDataModel);
};
