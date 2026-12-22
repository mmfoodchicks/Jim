#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimEnums.h"
#include "Animation/AnimTypes.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimCurveTypes.h"
class UAnimBoneCompressionSettings; class UAnimCurveCompressionSettings; class UVariableFrameStrippingSettings; class UAssetImportData; class USkeletalMeshComponent; class ITargetPlatform; struct FAnimCompressedCurveIndexedName; struct FCompactPoseBoneIndex; struct FTrackToSkeletonMap; class FAnimSequenceDecompressionContext;
enum class EStripAnimDataOnDedicatedServerSettings : uint8 { UseProjectSetting, StripAnimDataOnDedicatedServer, DoNotStripAnimDataOnDedicatedServer };
class UAnimSequence : public UAnimSequenceBase
{
	UE_STUB_CLASS(UAnimSequence, UAnimSequenceBase)
	UAnimSequence(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); ~UAnimSequence();
	UPROPERTY() TEnumAsByte<enum EAdditiveAnimationType> AdditiveAnimType; UPROPERTY() TObjectPtr<class UAssetImportData> AssetImportData; UPROPERTY() TArray<FAnimSyncMarker> AuthoredSyncMarkers; UPROPERTY() bool bAllowFrameStripping;
	UPROPERTY() uint32 bDoNotOverrideCompression:1; UPROPERTY() bool bEnableRootMotion; UPROPERTY() bool bForceRootLock; UPROPERTY() TObjectPtr<class UAnimBoneCompressionSettings> BoneCompressionSettings;
	UPROPERTY() bool bRootMotionSettingsCopiedFromMontage; UPROPERTY() bool bUseNormalizedRootMotionScale; UPROPERTY() int32 CompressCommandletVersion; UPROPERTY() float CompressionErrorThresholdScale;
	UPROPERTY() TObjectPtr<class UAnimCurveCompressionSettings> CurveCompressionSettings; UPROPERTY() float ImportFileFramerate; UPROPERTY() int32 ImportResampleFramerate; UPROPERTY() EAnimInterpolationType Interpolation;
	int32 MarkerDataUpdateCounter; UPROPERTY() int32 RefFrameIndex; UPROPERTY() TObjectPtr<class UAnimSequence> RefPoseSeq; UPROPERTY() TEnumAsByte<enum EAdditiveBasePoseType> RefPoseType; UPROPERTY() FName RetargetSource;
	UPROPERTY() TSoftObjectPtr<USkeletalMesh> RetargetSourceAsset; UPROPERTY() TArray<FTransform> RetargetSourceAssetReferencePose; UPROPERTY() TEnumAsByte<ERootMotionRootLock::Type> RootMotionRootLock;
	UPROPERTY() EStripAnimDataOnDedicatedServerSettings StripAnimDataOnDedicatedServer; TArray<FName> UniqueMarkerNames; UPROPERTY() TObjectPtr<class UVariableFrameStrippingSettings> VariableFrameStrippingSettings;
	UPROPERTY() UE_DEPRECATED(5.0, "SourceFilePath_DEPRECATED") FString SourceFilePath_DEPRECATED; UPROPERTY() UE_DEPRECATED(5.0, "SourceFileTimestamp_DEPRECATED") FString SourceFileTimestamp_DEPRECATED;
	static void AddReferencedObjects(UObject* This, FReferenceCollector& Collector);
	void AddKeyToSequence(float Time, const FName& BoneName, const FTransform& AdditiveTransform); void BeginCacheDerivedDataForCurrentPlatform(); void CacheDerivedDataForCurrentPlatform();
	void CacheDerivedDataForPlatform(const ITargetPlatform* TargetPlatform); bool CanBakeAdditive() const; bool CanBeCompressed() const; UFUNCTION() void ClearRetargetSourceAsset(); bool CreateAnimation(UAnimSequence* Sequence);
	bool CreateAnimation(USkeletalMeshComponent* MeshComponent); bool CreateAnimation(USkeletalMesh* Mesh); void DeleteNotifyTrackData(); bool DoesNeedRecompress() const; bool DoesSequenceContainZeroScale() const;
	void EvaluateAttributes(FAnimationPoseData& OutAnimationPoseData, const FAnimExtractContext& ExtractionContext, bool bUseRawData) const; uint8* FindSyncMarkerPropertyData(int32 SyncMarkerIndex, FArrayProperty*& ArrayProperty);
	void FlagDependentAnimationsAsRawDataOnly() const; void GetAdditiveBasePose(FAnimationPoseData& OutAnimationPoseData, const FAnimExtractContext& ExtractionContext) const; int32 GetApproxBoneCompressedSize() const;
	int64 GetApproxBoneRawSize() const; int32 GetApproxCompressedSize() const; int64 GetApproxCurveRawSize() const; int64 GetApproxRawSize() const;
	void GetBonePose(FAnimationPoseData& OutAnimationPoseData, const FAnimExtractContext& ExtractionContext, bool bForceUseRawData = false) const;
	void GetBonePose_Additive(FAnimationPoseData& OutAnimationPoseData, const FAnimExtractContext& ExtractionContext) const;
	void GetBoneTransform(FTransform& OutAtom, FSkeletonPoseBoneIndex BoneIndex, const FAnimExtractContext& ExtractionContext, bool bUseRawData) const;
	void GetBoneTransform(FTransform& OutAtom, FSkeletonPoseBoneIndex BoneIndex, double Time, bool bUseRawData, TOptional<EAnimInterpolationType> InterpolationOverride) const;
	void GetBoneTransform(FTransform& OutAtom, FSkeletonPoseBoneIndex BoneIndex, FAnimSequenceDecompressionContext& DecompContext, bool bUseRawData) const;
	const TArray<FAnimCompressedCurveIndexedName>& GetCompressedCurveIndexedNames() const; const TArray<FTrackToSkeletonMap>& GetCompressedTrackToSkeletonMapTable() const;
	float GetCurrentTimeFromMarkers(FMarkerPair& PrevMarker, FMarkerPair& NextMarker, float PositionBetweenMarkers) const; UFUNCTION() const TSoftObjectPtr<USkeletalMesh>& GetRetargetSourceAsset() const;
	const TArray<FTransform>& GetRetargetTransforms() const; FName GetRetargetTransformsSourceName() const; FFrameRate GetTargetSamplingFrameRate(const ITargetPlatform* InPlatform) const; int64 GetUncompressedRawSize() const;
	bool HasCompressedDataForPlatform(const ITargetPlatform* InPlatform) const; bool HasResidency(const ITargetPlatform* InPlatform) const; bool HasResidency(uint32 InReferencerHash) const; bool IsBoneCompressedDataValid() const;
	bool IsCompressedDataOutOfDate() const; bool IsCompressedDataValid() const; bool IsCurveCompressedDataValid() const; void RefreshSyncMarkerDataFromAuthored();
	void ReleaseResidency(const ITargetPlatform* InPlatform, uint32 InReferencerHash); bool RemoveSyncMarkers(const TArray<FName>& MarkersToRemove); bool RenameSyncMarkers(FName InOldName, FName InNewName);
	void RequestResidency(const ITargetPlatform* InPlatform, uint32 InReferencerHash); void ResetAnimation(); void ResetCompressionSettings();
	void RetargetBoneTransform(FTransform& BoneTransform, const int32 SkeletonBoneIndex, const FCompactPoseBoneIndex& BoneIndex, const FBoneContainer& RequiredBones, const bool bIsBakedAdditive) const;
	UFUNCTION() void SetRetargetSourceAsset(USkeletalMesh* InRetargetSourceAsset); void SortSyncMarkers(); void UpdateDependentStreamingAnimations() const; UFUNCTION() void UpdateRetargetSourceAssetData();
	bool UseRawDataForPoseExtraction(const FBoneContainer& RequiredBones) const;
	void ValidateCurrentPosition(const FMarkerSyncAnimPosition& Position, bool bPlayingForwards, bool bLooping, float& CurrentTime, FMarkerPair& PreviousMarker, FMarkerPair& NextMarker, const UMirrorDataTable* MirrorTable) const;
	void WaitOnExistingCompression(const bool bWantResults);
	virtual void AdvanceMarkerPhaseAsFollower(const FMarkerTickContext& Context, float DeltaRemaining, bool bLooping, float& CurrentTime, FMarkerPair& PreviousMarker, FMarkerPair& NextMarker, const UMirrorDataTable* MirrorTable) const;
	virtual void AdvanceMarkerPhaseAsLeader(bool bLooping, float MoveDelta, const TArray<FName>& ValidMarkerNames, float& CurrentTime, FMarkerPair& PrevMarker, FMarkerPair& NextMarker, TArray<FPassedMarker>& MarkersPassed, const UMirrorDataTable* MirrorTable) const;
	virtual void EnableRootMotionSettingFromMontage(bool bInEnableRootMotion, const ERootMotionRootLock::Type InRootMotionRootLock);
	virtual float EvaluateCurveData(FName CurveName, const FAnimExtractContext& AnimExtractContext, bool bForceUseRawData = false) const;
	virtual void EvaluateCurveData(FBlendedCurve& OutCurve, const FAnimExtractContext& AnimExtractContext, bool bForceUseRawData = false) const;
	virtual FTransform ExtractRootMotion(float StartTime, float DeltaTime, bool bAllowLooping) const; virtual FTransform ExtractRootMotion(const FAnimExtractContext& ExtractionContext) const;
	virtual FTransform ExtractRootMotionFromRange(float StartTrackPosition, float EndTrackPosition) const;
	virtual FTransform ExtractRootMotionFromRange(double StartTime, double EndTime, const FAnimExtractContext& ExtractionContext) const;
	virtual FTransform ExtractRootTrackTransform(const FAnimExtractContext& ExtractionContext, const FBoneContainer* RequiredBones) const;
	virtual FTransform ExtractRootTrackTransform(float Time, const FBoneContainer* RequiredBones) const; virtual EAdditiveAnimationType GetAdditiveAnimType() const; virtual UAnimSequence* GetAdditiveBasePose() const;
	virtual void GetAnimationPose(FAnimationPoseData& OutAnimationPoseData, const FAnimExtractContext& ExtractionContext) const; virtual bool GetEnableRootMotionSettingFromMontage() const;
	virtual float GetFirstMatchingPosFromMarkerSyncPos(const FMarkerSyncAnimPosition& InMarkerSyncGroupPosition) const;
	virtual void GetMarkerIndicesForPosition(const FMarkerSyncAnimPosition& SyncPosition, bool bLooping, FMarkerPair& OutPrevMarker, FMarkerPair& OutNextMarker, float& CurrentTime, const UMirrorDataTable* MirrorTable) const;
	virtual void GetMarkerIndicesForTime(float CurrentTime, bool bLooping, const TArray<FName>& ValidMarkerNames, FMarkerPair& OutPrevMarker, FMarkerPair& OutNextMarker) const;
	virtual FMarkerSyncAnimPosition GetMarkerSyncPositionFromMarkerIndicies(int32 PrevMarker, int32 NextMarker, float CurrentTime, const UMirrorDataTable* MirrorTable) const;
	virtual float GetNextMatchingPosFromMarkerSyncPos(const FMarkerSyncAnimPosition& InMarkerSyncGroupPosition, const float& StartingPosition) const; virtual int32 GetNumberOfSampledKeys() const;
	virtual float GetPrevMatchingPosFromMarkerSyncPos(const FMarkerSyncAnimPosition& InMarkerSyncGroupPosition, const float& StartingPosition) const; virtual FFrameRate GetSamplingFrameRate() const;
	virtual void HandleAssetPlayerTickedInternal(FAnimAssetTickContext& Context, const float PreviousTime, const float MoveDelta, const FAnimTickRecord& Instance, FAnimNotifyQueue& NotifyQueue) const;
	virtual bool HasCurveData(FName CurveName, bool bForceUseRawData = false) const; virtual bool HasRootMotion() const; virtual bool IsValidToPlay() const; virtual void RefreshCacheData();
	virtual bool GetAllAnimationSequencesReferred(TArray<UAnimationAsset*>& AnimationSequences, bool bRecursive = true); virtual int32 GetMarkerUpdateCounter() const; virtual TArray<FName>* GetUniqueMarkerNames();
	virtual bool IsValidAdditive() const; virtual void OnSetSkeleton(USkeleton* NewSkeleton); virtual void ReplaceReferredAnimations(const TMap<UAnimationAsset*, UAnimationAsset*>& ReplacementMap);
protected:
	void CalculateNumberOfSampledKeys(); virtual bool CanEvaluateRawAnimationData() const; void ClearAllCompressionData(); void ClearCompressedBoneData(); void ClearCompressedCurveData();
	FString CreateDerivedDataKeyString(const ITargetPlatform* TargetPlatform) const; void DeleteBoneAnimationData(); void DeleteDeprecatedRawAnimationData(); void EnsureValidRawDataGuid();
	float EvaluateCurveData_Lockless(FName CurveName, const FAnimExtractContext& AnimExtractContext, bool bForceUseRawData) const;
	void EvaluateCurveData_Lockless(FBlendedCurve& OutCurve, const FAnimExtractContext& AnimExtractContext, bool bForceUseRawData) const;
	FTransform ExtractRootTrackTransform_Lockless(const FAnimExtractContext& ExtractionContext, const FBoneContainer* RequiredBones) const; void FinishAsyncTasks(); int32 GetApproxBoneCompressedSize_Lockless() const;
	int32 GetApproxCompressedSize_Lockless() const; void GetBoneTransform_Lockless(FTransform& OutAtom, FSkeletonPoseBoneIndex BoneIndex, const FAnimExtractContext& ExtractionContext, bool bForceUseRawData) const;
	bool IsAsyncTaskComplete() const; bool IsCompiling() const; void MoveAttributesToModel(); void SerializeCompressedData(FArchive& Ar, bool bDDCData);
	bool ShouldPerformStripping(const bool bPerformFrameStripping, const bool bPerformStrippingOnOddFramedAnims) const;
	bool ShouldUseRawDataForPoseExtraction(const FBoneContainer& RequiredBones, const FAnimExtractContext& ExtractionContext) const;
	bool ShouldUseRawDataForPoseExtraction_Lockless(const FBoneContainer& RequiredBones, const FAnimExtractContext& ExtractionContext) const;
	bool ShouldUseRawDataForPoseExtraction_Lockless(const FAnimExtractContext& ExtractionContext) const; void SynchronousAnimatedBoneAttributesCompression(); bool TryCancelAsyncTasks();
	void UpdateCompressedCurveName(const FName& OldCurveName, const FName& NewCurveName); void ValidateCompressionSettings(); bool WaitForAsyncTasks(float TimeLimitSeconds); virtual void OnAnimModelLoaded();
	virtual void PopulateModel();
};
