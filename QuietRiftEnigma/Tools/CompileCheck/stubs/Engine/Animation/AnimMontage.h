#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtr.h"
#include "AlphaBlend.h"
#include "Animation/AnimLinkableElement.h"
#include "Animation/AnimEnums.h"
#include "Animation/AnimTypes.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimCompositeBase.h"
// forward declarations: found by compiling alone
#include "Delegates/IDelegateInstance.h"
struct FAnimNotifyEventReference;
class UAnimInstance; class UAnimMontage; class UAnimNotifyState; class UAnimSequence; class UBlendProfile; class USkeletalMeshComponent; enum class EBlendProfileMode : uint8;
DECLARE_DELEGATE_OneParam(FOnMontageBlendedInEnded, UAnimMontage*); DECLARE_DELEGATE_TwoParams(FOnMontageEnded, UAnimMontage*, bool); DECLARE_DELEGATE_TwoParams(FOnMontageBlendingOutStarted, UAnimMontage*, bool); DECLARE_DELEGATE_ThreeParams(FOnMontageSectionChanged, UAnimMontage*, FName, bool);
struct FCompositeSection : public FAnimLinkableElement
{
	UE_STUB_STRUCT(FCompositeSection)
	FCompositeSection();
	UPROPERTY() TArray<TObjectPtr<class UAnimMetaData>> MetaData; UPROPERTY() FName NextSectionName; UPROPERTY() FName SectionName; UPROPERTY() UE_DEPRECATED(5.0, "StartTime_DEPRECATED") float StartTime_DEPRECATED;
	const TArray<class UAnimMetaData*>& GetMetaData() const;
};
struct FSlotAnimationTrack { UE_STUB_STRUCT(FSlotAnimationTrack) UPROPERTY() FName SlotName; UPROPERTY() FAnimTrack AnimTrack; FSlotAnimationTrack(); };
enum class EMontageBlendMode : uint8 { Standard, Inertialization };
namespace EAnimNotifyEventType { enum Type : int { Begin, End }; }
struct FBranchingPointMarker { UE_STUB_STRUCT(FBranchingPointMarker) UPROPERTY() int32 NotifyIndex; UPROPERTY() float TriggerTime; UPROPERTY() TEnumAsByte<EAnimNotifyEventType::Type> NotifyEventType; FBranchingPointMarker(); FBranchingPointMarker(int32 InNotifyIndex, float InTriggerTime, EAnimNotifyEventType::Type InNotifyEventType); };
enum class EMontageSubStepResult : uint8 { Moved, NotMoved, InvalidSection, InvalidMontage };
struct FMontageBlendSettings
{
	UE_STUB_STRUCT(FMontageBlendSettings)
	FMontageBlendSettings(); FMontageBlendSettings(float BlendTime); FMontageBlendSettings(const FAlphaBlendArgs& BlendArgs);
	UPROPERTY() FAlphaBlendArgs Blend; UPROPERTY() EMontageBlendMode BlendMode; UPROPERTY() TObjectPtr<UBlendProfile> BlendProfile;
};
struct FAnimMontageInstance
{
	UE_STUB_STRUCT(FAnimMontageInstance)
	FAnimMontageInstance(); FAnimMontageInstance(UAnimInstance* InAnimInstance);
	bool bDidUseMarkerSyncThisTick; bool bEnableAutoBlendOut; UPROPERTY() bool bPlaying; UPROPERTY() float DefaultBlendTimeMultiplier; FDeltaTimeRecord DeltaTimeRecord; TArray<FPassedMarker> MarkersPassedThisTick;
	FMarkerTickRecord MarkerTickRecord; UPROPERTY() TObjectPtr<class UAnimMontage> Montage; FOnMontageBlendedInEnded OnMontageBlendedInEnded; FOnMontageBlendingOutStarted OnMontageBlendingOutStarted; FOnMontageEnded OnMontageEnded;
	FOnMontageSectionChanged OnMontageSectionChanged;
	static UAnimMontage* PreviewSequencerMontagePosition(FName SlotName, USkeletalMeshComponent* SkeletalMeshComponent, UAnimInstance* AnimInstance, int32& InOutInstanceId, UAnimSequenceBase* InAnimSequence, float InFromPosition, float InToPosition, float Weight, bool bLooping, bool bFireNotifies, bool bPlaying);
	static UAnimMontage* PreviewSequencerMontagePosition(FName SlotName, USkeletalMeshComponent* SkeletalMeshComponent, int32& InOutInstanceId, UAnimSequenceBase* InAnimSequence, float InFromPosition, float InToPosition, float Weight, bool bLooping, bool bFireNotifies, bool bPlaying);
	static UAnimMontage* SetSequencerMontagePosition(FName SlotName, UAnimInstance* AnimInstance, int32& InOutInstanceId, UAnimSequenceBase* InAnimSequence, float InFromPosition, float InToPosition, float Weight, bool bLooping, bool bPlaying);
	static UAnimMontage* SetSequencerMontagePosition(FName SlotName, USkeletalMeshComponent* SkeletalMeshComponent, int32& InOutInstanceId, UAnimSequenceBase* InAnimSequence, float InFromPosition, float InToPosition, float Weight, bool bLooping, bool bPlaying);
	static bool ValidateInstanceAfterNotifyState(const TWeakObjectPtr<UAnimInstance>& InAnimInstance, const UAnimNotifyState* InNotifyStateClass);
	void AddReferencedObjects(FReferenceCollector& Collector); void Advance(float DeltaTime, FRootMotionMovementParams* OutRootMotionParams, bool bBlendRootMotion); bool CanUseMarkerSync() const; void EditorOnly_PreAdvance();
	const UBlendProfile* GetActiveBlendProfile() const; const EBlendProfileMode GetActiveBlendProfileMode() const; const FAlphaBlend& GetBlend() const; float GetBlendStartAlpha() const; float GetBlendTime() const;
	FName GetCurrentSection() const; float GetDeltaMoved() const; float GetDesiredWeight() const; int32 GetInstanceID() const; const FAnimMontageInstance* GetMontageSyncLeader() const; FName GetNextSection() const;
	int32 GetNextSectionID(int32 const& CurrentSectionID) const; float GetPlayRate() const; float GetPosition() const; float GetPreviousPosition() const; FName GetSectionNameFromID(int32 const& SectionID) const;
	int32 GetSyncGroupIndex() const; FName GetSyncGroupName() const; float GetWeight() const; void HandleEvents(float PreviousTrackPos, float CurrentTrackPos, const FBranchingPointMarker* BranchingPointMarker);
	void Initialize(UAnimMontage* InMontage); bool IsActive() const; bool IsPlaying() const; bool IsRootMotionDisabled() const; bool IsStopped() const; bool IsValid() const;
	bool JumpToSectionName(FName const& SectionName, bool bEndOfSection = false); void MontageSync_Follow(FAnimMontageInstance* NewLeaderMontageInstance); void MontageSync_PostUpdate(); void MontageSync_PreUpdate();
	void MontageSync_StopFollowing(); void MontageSync_StopLeading(); void Pause(); void Play(float InPlayRate = 1.f); void Play(float InPlayRate, const FMontageBlendSettings& BlendInSettings); void PopDisableRootMotion();
	void PushDisableRootMotion(); void SetDesiredWeight(float InValue); void SetNextPositionWithEvents(float InFromPosition, float InToPosition); void SetNextPositionWithEvents(float InPosition);
	bool SetNextSectionID(int32 const& SectionID, int32 const& NewNextSectionID); bool SetNextSectionName(FName const& SectionName, FName const& NewNextSectionName); void SetPlaying(bool bInPlaying);
	void SetPlayRate(float const& InPlayRate); void SetPosition(float const& InPosition); void SetWeight(float InValue); bool SimulateAdvance(float DeltaTime, float& InOutPosition, FRootMotionMovementParams& OutRootMotionParams) const;
	void Stop(const FAlphaBlend& InBlendOut, bool bInterrupt = true); void Stop(const FMontageBlendSettings& InBlendOutSettings, bool bInterrupt = true); void Terminate(); void UpdateWeight(float DeltaTime);
protected:
	UBlendProfile* ActiveBlendProfile; EBlendProfileMode ActiveBlendProfileMode; UPROPERTY() TArray<FAnimNotifyEvent> ActiveStateBranchingPoints; TWeakObjectPtr<UAnimInstance> AnimInstance; bool bInterrupted;
	UPROPERTY() FAlphaBlend Blend; float BlendStartAlpha; UPROPERTY() int32 DisableRootMotionCount; TOptional<float> ForcedNextFromPosition; TOptional<float> ForcedNextToPosition; int32 InstanceID;
	TArray<struct FAnimMontageInstance*> MontageSyncFollowers; FAnimMontageInstance* MontageSyncLeader; uint32 MontageSyncUpdateFrameCounter; TArray<int32> NextSections; float NotifyWeight; float PlayRate; float Position;
	float PreviousWeight; TArray<int32> PrevSections; FName SyncGroupName;
};
class UAnimMontage : public UAnimCompositeBase
{
	UE_STUB_CLASS(UAnimMontage, UAnimCompositeBase)
	UAnimMontage(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bEnableAutoBlendOut; UPROPERTY() bool bEnableRootMotionRotation; UPROPERTY() bool bEnableRootMotionTranslation; UPROPERTY() FAlphaBlend BlendIn; UPROPERTY() EMontageBlendMode BlendModeIn;
	UPROPERTY() EMontageBlendMode BlendModeOut; UPROPERTY() FAlphaBlend BlendOut; UPROPERTY() float BlendOutTriggerTime; UPROPERTY() TObjectPtr<UBlendProfile> BlendProfileIn; UPROPERTY() TObjectPtr<UBlendProfile> BlendProfileOut;
	UPROPERTY() TArray<int32> BranchingPointStateNotifyIndices; UPROPERTY() TArray<FCompositeSection> CompositeSections; UPROPERTY() TObjectPtr<UAnimSequence> PreviewBasePose;
	UPROPERTY() TEnumAsByte<ERootMotionRootLock::Type> RootMotionRootLock; UPROPERTY() TArray<struct FSlotAnimationTrack> SlotAnimTracks; UPROPERTY() FName SyncGroup; UPROPERTY() int32 SyncSlotIndex;
	UPROPERTY() FName TimeStretchCurveName; UPROPERTY() UE_DEPRECATED(5.0, "BlendInTime_DEPRECATED") float BlendInTime_DEPRECATED; UPROPERTY() UE_DEPRECATED(5.0, "BlendOutTime_DEPRECATED") float BlendOutTime_DEPRECATED;
	static UAnimMontage* CreateSlotAnimationAsDynamicMontage(UAnimSequenceBase* Asset, FName SlotNodeName, float BlendInTime = 0.25f, float BlendOutTime = 0.25f, float InPlayRate = 1.f, int32 LoopCount = 1, float BlendOutTriggerTime = -1.f, float InTimeToStartMontageAt = 0.f);
	UFUNCTION() static UAnimMontage* CreateSlotAnimationAsDynamicMontage_WithBlendSettings(UAnimSequenceBase* Asset, FName SlotNodeName, const FMontageBlendSettings& BlendInSettings, const FMontageBlendSettings& BlendOutSettings, float InPlayRate = 1.f, int32 LoopCount = 1, float InBlendOutTriggerTime = -1.f);
	static UAnimMontage* CreateSlotAnimationAsDynamicMontage_WithFractionalLoops(UAnimSequenceBase* Asset, FName SlotNodeName, float BlendInTime, float BlendOutTime, float LoopCount, float BlendOutTriggerTime);
	int32 AddAnimCompositeSection(FName InSectionName, float StartPos); FSlotAnimationTrack& AddSlot(FName SlotName); float CalculatePos(FCompositeSection& Section, float PosWithinCompositeSection) const;
	float CalculateSequenceLength(); bool CanUseMarkerSync() const; void CollectMarkers(); bool DeleteAnimCompositeSection(int32 SectionIndex);
	FTransform ExtractRootMotionFromTrackRange(float StartTrackPosition, float EndTrackPosition, const FAnimExtractContext& Context) const;
	FTransform ExtractRootMotionFromTrackRange(float StartTrackPosition, float EndTrackPosition) const; void FilterOutNotifyBranchingPoints(TArray<const FAnimNotifyEvent*>& InAnimNotifies);
	void FilterOutNotifyBranchingPoints(TArray<FAnimNotifyEventReference>& InAnimNotifies); const FBranchingPointMarker* FindFirstBranchingPointMarker(float StartTrackPos, float EndTrackPos) const;
	const FAnimTrack* GetAnimationData(FName SlotName) const; FCompositeSection& GetAnimCompositeSection(int32 SectionIndex); const FCompositeSection& GetAnimCompositeSection(int32 SectionIndex) const;
	int32 GetAnimCompositeSectionIndexFromPos(float CurrentTime, float& PosWithinCompositeSection) const; UFUNCTION() FAlphaBlendArgs GetBlendInArgs() const; UFUNCTION() FAlphaBlendArgs GetBlendOutArgs() const;
	UFUNCTION() float GetDefaultBlendInTime() const; UFUNCTION() float GetDefaultBlendOutTime() const; UFUNCTION() UAnimSequenceBase* GetFirstAnimReference() const; UFUNCTION() FName GetGroupName() const;
	virtual FMarkerSyncAnimPosition GetMarkerSyncPositionfromMarkerIndicies(int32 PrevMarker, int32 NextMarker, float CurrentTime) const; UFUNCTION() int32 GetNumSections() const;
	UFUNCTION() int32 GetSectionIndex(FName InSectionName) const; int32 GetSectionIndexFromPosition(float Position) const; float GetSectionLength(int32 SectionIndex) const;
	const TArray<class UAnimMetaData*> GetSectionMetaData(FName SectionName, bool bIncludeSequence = true, FName SlotName = NAME_None); UFUNCTION() FName GetSectionName(int32 SectionIndex) const;
	void GetSectionStartAndEndTime(int32 SectionIndex, float& OutStartTime, float& OutEndTime) const; float GetSectionTimeLeftFromPos(float Position); bool HasValidSlotSetup() const; UFUNCTION() bool IsDynamicMontage() const;
	UFUNCTION() bool IsValidAdditiveSlot(const FName& SlotNodeName) const; bool IsValidSectionIndex(int32 SectionIndex) const; UFUNCTION() bool IsValidSectionName(FName InSectionName) const; bool IsValidSlot(FName InSlotName) const;
	void UnregisterOnMontageChanged(FDelegateUserObject Unregister); void UpdateLinkableElements(); void UpdateLinkableElements(int32 SlotIdx, int32 SegmentIdx);
	virtual bool ContainRecursive(TArray<UAnimCompositeBase*>& CurrentAccumulatedList); virtual void InvalidateRecursiveAsset(); virtual void SetCompositeLength(float InLength);
	virtual EAnimEventTriggerOffsets::Type CalculateOffsetForNotify(float NotifyDisplayTime) const; virtual bool CanBeUsedInComposition() const;
	virtual void GetAnimationPose(FAnimationPoseData& OutPoseData, const FAnimExtractContext& ExtractionContext) const;
	virtual void GetMarkerIndicesForTime(float CurrentTime, bool bLooping, const TArray<FName>& ValidMarkerNames, FMarkerPair& OutPrevMarker, FMarkerPair& OutNextMarker) const;
	virtual FMarkerSyncAnimPosition GetMarkerSyncPositionFromMarkerIndicies(int32 PrevMarker, int32 NextMarker, float CurrentTime, const UMirrorDataTable* MirrorTable) const; virtual FFrameRate GetSamplingFrameRate() const;
	virtual bool HasRootMotion() const; virtual void PopulateWithExistingModel(TScriptInterface<IAnimationDataModel> ExistingDataModel); virtual void RefreshCacheData();
	virtual bool GetAllAnimationSequencesReferred(TArray<UAnimationAsset*>& AnimationSequences, bool bRecursive = true); virtual TArray<FName>* GetUniqueMarkerNames(); virtual bool IsValidAdditive() const;
	virtual void ReplaceReferredAnimations(const TMap<UAnimationAsset*, UAnimationAsset*>& ReplacementMap); virtual void TickAssetPlayer(FAnimTickRecord& Instance, FAnimNotifyQueue& NotifyQueue, FAnimAssetTickContext& Context) const;
protected:
	TArray<FBranchingPointMarker> BranchingPointMarkers;
};
