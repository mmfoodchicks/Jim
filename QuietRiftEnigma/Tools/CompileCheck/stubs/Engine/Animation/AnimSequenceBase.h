#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimLinkableElement.h"
#include "Animation/AnimEnums.h"
#include "Animation/AnimTypes.h"
#include "Animation/AnimCurveTypes.h"
#include "UObject/ScriptInterface.h"
// forward declarations: found by compiling alone
#include "Delegates/IDelegateInstance.h"
class UAnimMontage; class IAnimationDataController; class IAnimationDataModel; struct FAnimationPoseData; struct FAnimNotifyContext; struct FBlendedCurve; struct FBoneContainer; struct FRawCurveTracks; class UMirrorDataTable; struct FFrameRate; class FArrayProperty; class UAnimSequence;
class UAnimSequenceBase : public UAnimationAsset
{
	UE_STUB_CLASS(UAnimSequenceBase, UAnimationAsset)
	UAnimSequenceBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	DECLARE_MULTICAST_DELEGATE(FOnNotifyChangedMulticaster); typedef FOnNotifyChangedMulticaster::FDelegate FOnNotifyChanged;
	UPROPERTY() TArray<FAnimNotifyTrack> AnimNotifyTracks; UPROPERTY() bool bLoop; UPROPERTY() TArray<struct FAnimNotifyEvent> Notifies; UPROPERTY() float RateScale;
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass);
	virtual void AdvanceMarkerPhaseAsFollower(const FMarkerTickContext& Context, float DeltaRemaining, bool bLooping, float& CurrentTime, FMarkerPair& PreviousMarker, FMarkerPair& NextMarker, const UMirrorDataTable* MirrorTable) const;
	virtual void AdvanceMarkerPhaseAsLeader(bool bLooping, float MoveDelta, const TArray<FName>& ValidMarkerNames, float& CurrentTime, FMarkerPair& PrevMarker, FMarkerPair& NextMarker, TArray<FPassedMarker>& MarkersPassed, const UMirrorDataTable* MirrorTable) const;
	virtual EAnimEventTriggerOffsets::Type CalculateOffsetForNotify(float NotifyDisplayTime) const; virtual bool CanBeUsedInComposition() const; void ClampNotifiesAtEndOfSequence();
	virtual void EnableRootMotionSettingFromMontage(bool bInEnableRootMotion, const ERootMotionRootLock::Type InRootMotionRootLock);
	virtual float EvaluateCurveData(FName CurveName, float CurrentTime, bool bForceUseRawData = false) const;
	virtual float EvaluateCurveData(FName CurveName, const FAnimExtractContext& AnimExtractContext, bool bForceUseRawData = false) const;
	virtual void EvaluateCurveData(FBlendedCurve& OutCurve, const FAnimExtractContext& AnimExtractContext, bool bForceUseRawData = false) const;
	virtual void EvaluateCurveData(FBlendedCurve& OutCurve, float CurrentTime, bool bForceUseRawData = false) const; virtual FTransform ExtractRootMotion(float StartTime, float DeltaTime, bool bAllowLooping) const;
	virtual FTransform ExtractRootMotion(const FAnimExtractContext& ExtractionContext) const; virtual FTransform ExtractRootMotionFromRange(double StartTime, double EndTime, const FAnimExtractContext& ExtractionContext) const;
	virtual FTransform ExtractRootMotionFromRange(float StartTrackPosition, float EndTrackPosition) const;
	virtual FTransform ExtractRootTrackTransform(const FAnimExtractContext& ExtractionContext, const FBoneContainer* RequiredBones) const;
	virtual FTransform ExtractRootTrackTransform(float Time, const FBoneContainer* RequiredBones) const; uint8* FindArrayProperty(const TCHAR* PropName, FArrayProperty*& ArrayProperty, int32 ArrayIndex);
	uint8* FindNotifyPropertyData(int32 NotifyIndex, FArrayProperty*& ArrayProperty); virtual EAdditiveAnimationType GetAdditiveAnimType() const; virtual UAnimSequence* GetAdditiveBasePose() const;
	virtual void GetAnimationPose(FAnimationPoseData& OutPoseData, const FAnimExtractContext& ExtractionContext) const; void GetAnimNotifies(const float& StartTime, const float& DeltaTime, FAnimNotifyContext& NotifyContext) const;
	virtual void GetAnimNotifiesFromDeltaPositions(const float& PreviousPosition, const float& CurrentPosition, FAnimNotifyContext& NotifyContext) const; IAnimationDataController& GetController();
	virtual const FRawCurveTracks& GetCurveData() const; IAnimationDataModel* GetDataModel() const; TScriptInterface<IAnimationDataModel> GetDataModelInterface() const; virtual bool GetEnableRootMotionSettingFromMontage() const;
	virtual float GetFirstMatchingPosFromMarkerSyncPos(const FMarkerSyncAnimPosition& InMarkerSyncGroupPosition) const; virtual int32 GetFrameAtTime(const float Time) const;
	virtual void GetMarkerIndicesForPosition(const FMarkerSyncAnimPosition& SyncPosition, bool bLooping, FMarkerPair& OutPrevMarker, FMarkerPair& OutNextMarker, float& CurrentTime, const UMirrorDataTable* MirrorTable) const;
	virtual void GetMarkerIndicesForTime(float CurrentTime, bool bLooping, const TArray<FName>& ValidMarkerNames, FMarkerPair& OutPrevMarker, FMarkerPair& OutNextMarker) const;
	virtual FMarkerSyncAnimPosition GetMarkerSyncPositionFromMarkerIndicies(int32 PrevMarker, int32 NextMarker, float CurrentTime, const UMirrorDataTable* MirrorTable) const;
	virtual float GetNextMatchingPosFromMarkerSyncPos(const FMarkerSyncAnimPosition& InMarkerSyncGroupPosition, const float& StartingPosition) const; virtual int32 GetNumberOfSampledKeys() const;
	virtual float GetPrevMatchingPosFromMarkerSyncPos(const FMarkerSyncAnimPosition& InMarkerSyncGroupPosition, const float& StartingPosition) const; virtual FFrameRate GetSamplingFrameRate() const;
	virtual float GetTimeAtFrame(const int32 Frame) const;
	virtual void HandleAssetPlayerTickedInternal(FAnimAssetTickContext& Context, const float PreviousTime, const float MoveDelta, const FAnimTickRecord& Instance, FAnimNotifyQueue& NotifyQueue) const;
	virtual bool HasCurveData(FName CurveName, bool bForceUseRawData = false) const; virtual bool HasRootMotion() const; void InitializeNotifyTrack(); bool IsDataModelValid() const; virtual bool IsNotifyAvailable() const;
	virtual bool IsValidToPlay() const; virtual void OnAnimModelLoaded(); virtual void RefreshCacheData(); void RegisterOnNotifyChanged(const FOnNotifyChanged& Delegate); void RemoveNotifies();
	bool RemoveNotifies(const TArray<FName>& NotifiesToRemove); void RenameNotifies(FName InOldName, FName InNewName); bool ShouldDataModelBeValid() const; void SortNotifies();
	void TickByMarkerAsFollower(FMarkerTickRecord& Instance, FMarkerTickContext& MarkerContext, float& CurrentTime, float& OutPreviousTime, const float MoveDelta, const bool bLooping, const UMirrorDataTable* MirrorTable) const;
	void TickByMarkerAsLeader(FMarkerTickRecord& Instance, FMarkerTickContext& MarkerContext, float& CurrentTime, float& OutPreviousTime, const float MoveDelta, const bool bLooping, const UMirrorDataTable* MirrorTable) const;
	void UnregisterOnNotifyChanged(FDelegateUserObject Unregister); virtual float GetPlayLength() const; virtual void TickAssetPlayer(FAnimTickRecord& Instance, FAnimNotifyQueue& NotifyQueue, FAnimAssetTickContext& Context) const;
protected:
	FOnNotifyChangedMulticaster OnNotifyChanged;
	void BindToModelModificationEvent(); void CopyDataModel(const TScriptInterface<IAnimationDataModel>& ModelToDuplicate); virtual void PopulateModel();
	virtual void PopulateWithExistingModel(TScriptInterface<IAnimationDataModel> ExistingDataModel); void ValidateModel() const; virtual void RefreshParentAssetData();
};
