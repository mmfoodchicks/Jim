#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/ScriptMacros.h"
#include "Templates/SubclassOf.h"
#include "Animation/AnimTypes.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimCurveTypes.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "Animation/PoseSnapshot.h"
#include "AlphaBlend.h"
enum class ETeleportType : uint8;
class AActor; class APawn; class UAnimInstance; class UAnimMontage; class UAnimNotify; class UAnimNotifyState; class UAnimSequenceBase; class UBlendProfile; class UCanvas; class USkeletalMesh; class USkeletalMeshComponent; class USkeleton; class FDebugDisplayInfo; class FDisplayDebugManager; class FCompilerResultsLog; class IAnimClassInterface;
struct FAnimInstanceProxy; struct FAnimMontageInstance; struct FAnimNode_AssetPlayerBase; struct FAnimNode_AssetPlayerRelevancyBase; struct FAnimNode_StateMachine; struct FAnimNode_LinkedInputPose; struct FBakedAnimationStateMachine; struct FBlendedCurve; struct FBlendedHeapCurve; struct FBoneContainer; struct FCompactPose; struct FInertializationRequest; struct FParallelEvaluationData; struct FAnimationEvaluationContext; struct FCurveEvaluationOption; struct FAnimSubsystemInstance; struct FNodeDebugData; struct FAnimTickRecord; struct FAnimGroupInstance; struct FMarkerSyncAnimPosition; struct FPassedMarker; struct FMarkerTickRecord; struct FBranchingPointNotifyPayload; namespace UE::Anim { struct FCurveFilterSettings; }
DECLARE_DELEGATE_ThreeParams(FOnGraphStateChanged, const struct FAnimNode_StateMachine&, int32, int32); DECLARE_DELEGATE_RetVal(bool, FCanTakeTransition);
enum class EMontagePlayReturnType : uint8 { MontageLength, Duration };
enum class EUpdateAnimationFlag : uint8 { ForceParallelUpdate, Default };
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMontageStartedMCDelegate, UAnimMontage*, Montage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMontageEndedMCDelegate, UAnimMontage*, Montage, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMontageBlendedInEndedMCDelegate, UAnimMontage*, Montage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAllMontageInstancesEndedMCDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMontageBlendingOutStartedMCDelegate, UAnimMontage*, Montage, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnMontageSectionChangedMCDelegate, UAnimMontage*, Montage, FName, SectionName, bool, bLooped);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPlayMontageAnimNotifyDelegate, FName, NotifyName, const FBranchingPointNotifyPayload&, BranchingPointPayload);
struct FMontageActiveSlotTracker { float MontageLocalWeight; float NodeGlobalWeight; bool bIsRelevantThisTick; bool bWasRelevantOnPreviousTick; FMontageActiveSlotTracker(); };
struct FQueuedRootMotionBlend { FTransform Transform; FName SlotName; float Weight; FQueuedRootMotionBlend(const FTransform& InTransform, const FName& InSlotName, const float& InWeight); };
struct FQueuedMontageBlendingOutEvent { UAnimMontage* Montage; bool bInterrupted; FOnMontageBlendingOutStarted Delegate; FQueuedMontageBlendingOutEvent(); FQueuedMontageBlendingOutEvent(UAnimMontage* InMontage, bool InbInterrupted, FOnMontageBlendingOutStarted InDelegate); };
struct FQueuedMontageBlendedInEvent { UAnimMontage* Montage; FOnMontageBlendedInEnded Delegate; FQueuedMontageBlendedInEvent(); FQueuedMontageBlendedInEvent(UAnimMontage* InMontage, FOnMontageBlendedInEnded InDelegate); };
struct FQueuedMontageEndedEvent { UAnimMontage* Montage; int32 MontageInstanceID; bool bInterrupted; FOnMontageEnded Delegate; FQueuedMontageEndedEvent(); FQueuedMontageEndedEvent(UAnimMontage* InMontage, int32 InMontageInstanceID, bool InbInterrupted, FOnMontageEnded InDelegate); };
struct FQueuedMontageSectionChangedEvent { UAnimMontage* Montage; int32 MontageInstanceID; FName SectionName; bool bLooped; FOnMontageSectionChanged Delegate; FQueuedMontageSectionChangedEvent(); };
struct FGraphTraversalCounter { FGraphTraversalCounter(); int16 Get() const; void Increment(); void Reset(); };
class UAnimInstance : public UObject
{
	UE_STUB_CLASS(UAnimInstance, UObject)
	UAnimInstance(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual ~UAnimInstance();
	UPROPERTY() TArray<FAnimNotifyEventReference> ActiveAnimNotifyEventReference; UPROPERTY() TArray<FAnimNotifyEvent> ActiveAnimNotifyState; uint8 bCreatedByLinkedAnimGraph:1; uint8 bNeedsUpdate:1;
	UPROPERTY() uint8 bPropagateNotifiesToLinkedInstances:1; UPROPERTY() uint8 bReceiveNotifiesFromLinkedInstances:1; UPROPERTY() uint8 bUseMainInstanceMontageEvaluationData:1; UPROPERTY() uint8 bUseMultiThreadedAnimationUpdate:1;
	UPROPERTY() uint8 bUsingCopyPoseFromMesh:1; double CurrentLifeTimerScrubPosition; UPROPERTY() TObjectPtr<USkeleton> CurrentSkeleton; FGraphTraversalCounter DebugDataCounter; double LifeTimer;
	TArray<struct FAnimMontageInstance*> MontageInstances; UPROPERTY() FAnimNotifyQueue NotifyQueue; UPROPERTY() FOnAllMontageInstancesEndedMCDelegate OnAllMontageInstancesEnded;
	UPROPERTY() FOnMontageBlendedInEndedMCDelegate OnMontageBlendedIn; UPROPERTY() FOnMontageBlendingOutStartedMCDelegate OnMontageBlendingOut; UPROPERTY() FOnMontageEndedMCDelegate OnMontageEnded;
	UPROPERTY() FOnMontageSectionChangedMCDelegate OnMontageSectionChanged; UPROPERTY() FOnMontageStartedMCDelegate OnMontageStarted; FPlayMontageAnimNotifyDelegate OnPlayMontageNotifyBegin;
	FPlayMontageAnimNotifyDelegate OnPlayMontageNotifyEnd; ETeleportType PendingDynamicResetTeleportType; UPROPERTY() FSoftClassPath PostCompileValidationClassName; UPROPERTY() TEnumAsByte<ERootMotionMode::Type> RootMotionMode;
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static void HandleExistingParallelEvaluationTask(USkeletalMeshComponent* Component); static bool IsSkeletalMeshComponent(const UObject* Object);
	void AddCurveValue(const FName& CurveName, float Value, bool bMorphtarget, bool bMaterial); void AddExternalNotifyHandler(UObject* ExternalHandlerObject, FName NotifyEventName);
	void AddNativeStateEntryBinding(const FName& MachineName, const FName& StateName, const FOnGraphStateChanged& NativeEnteredDelegate);
	void AddNativeStateExitBinding(const FName& MachineName, const FName& StateName, const FOnGraphStateChanged& NativeExitedDelegate);
	void AddNativeTransitionBinding(const FName& MachineName, const FName& PrevStateName, const FName& NextStateName, const FCanTakeTransition& NativeTransitionDelegate, const FName& TransitionName);
	FPoseSnapshot& AddPoseSnapshot(FName SnapshotName); void AppendAnimationCurveList(EAnimCurveType Type, TMap<FName, float>& InOutCurveList) const; virtual void ApplyAnimOverridesToCDO(FCompilerResultsLog& MessageLog);
	UFUNCTION() UAnimInstance* Blueprint_GetMainAnimInstance() const; UFUNCTION() float Blueprint_GetSlotMontageLocalWeight(FName SlotNodeName) const; UFUNCTION(BlueprintImplementableEvent) void BlueprintBeginPlay();
	UFUNCTION(BlueprintImplementableEvent) void BlueprintInitializeAnimation(); UFUNCTION(BlueprintImplementableEvent) void BlueprintLinkedAnimationLayersInitialized();
	UFUNCTION(BlueprintImplementableEvent) void BlueprintPostEvaluateAnimation(); UFUNCTION(BlueprintImplementableEvent) void BlueprintThreadSafeUpdateAnimation(float DeltaTime);
	UFUNCTION(BlueprintImplementableEvent) void BlueprintUpdateAnimation(float DeltaTimeX); float CalcSlotMontageLocalWeight(const FName& SlotNodeName) const;
	UFUNCTION() float CalculateDirection(const FVector& Velocity, const FRotator& BaseRotation) const; virtual bool CanRunParallelWork() const; bool CanTransitionSignature() const; UFUNCTION() void ClearAllTransitionEvents();
	UE_DEPRECATED(4.24, "ClearLayerOverlay") void ClearLayerOverlay(TSubclassOf<UAnimInstance> InClass); void ClearMontageInstanceReferences(FAnimMontageInstance& InMontageInstance); UFUNCTION() void ClearMorphTargets();
	void ClearQueuedAnimEvents(bool bShouldUpdateActiveAnimNotifiesSinceLastTick); UFUNCTION() void ClearTransitionEvents(const FName EventName); void ConditionalFlushCompletedMontages();
	FRootMotionMovementParams ConsumeExtractedRootMotion(float Alpha); void CopyCurveValues(const UAnimInstance& InSourceInstance); void DispatchQueuedAnimEvents();
	void DisplayDebug(UCanvas* Canvas, const FDebugDisplayInfo& DebugDisplay, float& YL, float& YPos); virtual void DisplayDebugInstance(FDisplayDebugManager& DisplayDebugManager, float& Indent);
	UFUNCTION() bool DynamicMontage_IsPlayingFrom(const UAnimSequenceBase* Animation) const; void EnableUpdateAnimation(bool bEnable); void EndNotifyStates(); void GatherDebugData(FNodeDebugData& DebugData);
	UFUNCTION() void GetActiveCurveNames(EAnimCurveType CurveType, TArray<FName>& OutNames) const; FAnimMontageInstance* GetActiveInstanceForMontage(const UAnimMontage* Montage) const;
	FAnimMontageInstance* GetActiveMontageInstance() const; UFUNCTION() void GetAllCurveNames(TArray<FName>& OutNames) const; const TMap<FName, float>& GetAnimationCurveList(EAnimCurveType Type) const;
	void GetAnimationCurveList(EAnimCurveType Type, TMap<FName, float>& InOutCurveList) const; const TMap<FName, float>& GetAnimationCurves(EAnimCurveType InCurveType) const;
	UFUNCTION() const UBlendProfile* GetBlendProfileByName(FName InBlendProfileName) const; UFUNCTION() UAnimMontage* GetCurrentActiveMontage() const; UFUNCTION() FName GetCurrentStateName(int32 MachineIndex);
	bool GetCurveValue(FName CurveName, float& OutValue) const; UFUNCTION() float GetCurveValue(FName CurveName) const; UFUNCTION() bool GetCurveValueWithDefault(FName CurveName, float DefaultValue, float& OutValue);
	UFUNCTION() float GetDeltaSeconds() const; int32 GetInstanceAssetPlayerIndex(FName MachineName, FName StateName, FName InstanceName) const; UFUNCTION() float GetInstanceAssetPlayerLength(int32 AssetPlayerIndex);
	TArray<const FAnimNode_AssetPlayerBase*> GetInstanceAssetPlayers(const FName& GraphName) const; UFUNCTION() float GetInstanceAssetPlayerTime(int32 AssetPlayerIndex);
	UFUNCTION() float GetInstanceAssetPlayerTimeFraction(int32 AssetPlayerIndex); UFUNCTION() float GetInstanceAssetPlayerTimeFromEnd(int32 AssetPlayerIndex);
	UFUNCTION() float GetInstanceAssetPlayerTimeFromEndFraction(int32 AssetPlayerIndex); UFUNCTION() float GetInstanceCurrentStateElapsedTime(int32 MachineIndex);
	FAnimMontageInstance* GetInstanceForMontage(const UAnimMontage* Montage) const; UFUNCTION() float GetInstanceMachineWeight(int32 MachineIndex);
	TArray<const FAnimNode_AssetPlayerRelevancyBase*> GetInstanceRelevantAssetPlayers(const FName& GraphName) const; UFUNCTION() float GetInstanceStateWeight(int32 MachineIndex, int32 StateIndex);
	UFUNCTION() float GetInstanceTransitionCrossfadeDuration(int32 MachineIndex, int32 TransitionIndex); UFUNCTION() float GetInstanceTransitionTimeElapsed(int32 MachineIndex, int32 TransitionIndex);
	UFUNCTION() float GetInstanceTransitionTimeElapsedFraction(int32 MachineIndex, int32 TransitionIndex); uint32 GetLastMontageFlushFrame() const;
	UE_DEPRECATED(4.24, "GetLayerSubInstanceByClass") UAnimInstance* GetLayerSubInstanceByClass(TSubclassOf<UAnimInstance> InClass) const;
	UE_DEPRECATED(4.24, "GetLayerSubInstanceByGroup") UAnimInstance* GetLayerSubInstanceByGroup(FName InGroup) const; UFUNCTION() UAnimInstance* GetLinkedAnimGraphInstanceByTag(FName InTag) const;
	UFUNCTION() UE_DEPRECATED(4.24, "GetLinkedAnimGraphInstancesByTag") void GetLinkedAnimGraphInstancesByTag(FName InTag, TArray<UAnimInstance*>& OutLinkedInstances) const;
	UFUNCTION() UAnimInstance* GetLinkedAnimLayerInstanceByClass(TSubclassOf<UAnimInstance> InClass, bool bCheckForChildClass = false) const; UFUNCTION() UAnimInstance* GetLinkedAnimLayerInstanceByGroup(FName InGroup) const;
	UFUNCTION() UAnimInstance* GetLinkedAnimLayerInstanceByGroupAndClass(FName InGroup, TSubclassOf<UAnimInstance> InClass) const;
	UFUNCTION() void GetLinkedAnimLayerInstancesByGroup(FName InGroup, TArray<UAnimInstance*>& OutLinkedInstances) const; FAnimNode_LinkedInputPose* GetLinkedInputPoseNode(FName InSubInput, FName InGraph);
	UFUNCTION() virtual int32 GetLODLevel() const; const FBakedAnimationStateMachine* GetMachineDescription(IAnimClassInterface* AnimBlueprintClass, FAnimNode_StateMachine* MachineInstance);
	FAnimMontageInstance* GetMontageInstanceForID(int32 MontageInstanceID); TArray<FAnimNode_AssetPlayerBase*> GetMutableInstanceAssetPlayers(const FName& GraphName);
	TArray<FAnimNode_AssetPlayerRelevancyBase*> GetMutableInstanceRelevantAssetPlayers(const FName& GraphName); UFUNCTION() AActor* GetOwningActor() const; UFUNCTION() USkeletalMeshComponent* GetOwningComponent() const;
	const FPoseSnapshot* GetPoseSnapshot(FName SnapshotName) const; UFUNCTION() bool GetPropagateNotifiesToLinkedInstances() const; UFUNCTION() bool GetReceiveNotifiesFromLinkedInstances() const;
	UFUNCTION() float GetRelevantAnimLength(int32 MachineIndex, int32 StateIndex); UFUNCTION() float GetRelevantAnimTime(int32 MachineIndex, int32 StateIndex);
	UFUNCTION() float GetRelevantAnimTimeFraction(int32 MachineIndex, int32 StateIndex); UFUNCTION() float GetRelevantAnimTimeRemaining(int32 MachineIndex, int32 StateIndex);
	UFUNCTION() float GetRelevantAnimTimeRemainingFraction(int32 MachineIndex, int32 StateIndex); const FAnimNode_AssetPlayerBase* GetRelevantAssetPlayerFromState(int32 MachineIndex, int32 StateIndex) const;
	const FAnimNode_AssetPlayerRelevancyBase* GetRelevantAssetPlayerInterfaceFromState(int32 MachineIndex, int32 StateIndex) const; const FBoneContainer& GetRequiredBones() const; FBoneContainer& GetRequiredBones();
	const FBoneContainer& GetRequiredBonesOnAnyThread() const; FAnimMontageInstance* GetRootMotionMontageInstance() const; USkeletalMeshComponent* GetSkelMeshComponent() const;
	float GetSlotMontageGlobalWeight(const FName& SlotNodeName) const; float GetSlotMontageLocalWeight(const FName& SlotNodeName) const; float GetSlotNodeGlobalWeight(const FName& SlotNodeName) const;
	int32 GetStateMachineIndex(FName MachineName) const; void GetStateMachineIndexAndDescription(FName InMachineName, int32& OutMachineIndex, const FBakedAnimationStateMachine** OutMachineDescription);
	const FAnimNode_StateMachine* GetStateMachineInstance(int32 MachineIndex) const; const FBakedAnimationStateMachine* GetStateMachineInstanceDesc(FName MachineName) const;
	const FAnimNode_StateMachine* GetStateMachineInstanceFromName(FName MachineName) const; UE_DEPRECATED(4.24, "GetSubInputNode") FAnimNode_LinkedInputPose* GetSubInputNode(FName InSubInput, FName InGraph);
	UE_DEPRECATED(4.24, "GetSubInstanceByTag") UAnimInstance* GetSubInstanceByTag(FName InTag) const; UE_DEPRECATED(4.24, "GetSubInstancesByTag") void GetSubInstancesByTag(FName InTag, TArray<UAnimInstance*>& OutSubInstances) const;
	int32 GetSyncGroupIndexFromName(FName SyncGroupName) const; const TMap<FName, FAnimGroupInstance>& GetSyncGroupMapRead() const; UFUNCTION() FMarkerSyncAnimPosition GetSyncGroupPosition(FName InSyncGroupName) const;
	UFUNCTION() bool GetTimeToClosestMarker(FName SyncGroup, FName MarkerName, float& OutMarkerTime) const; const TArray<FAnimTickRecord>& GetUngroupedActivePlayersRead(); const FGraphTraversalCounter& GetUpdateCounter() const;
	virtual UWorld* GetWorld() const; virtual void HandleObjectsReinstanced(const TMap<UObject*, UObject*>& OldToNewInstanceMap); bool HasActiveCurves() const;
	UFUNCTION() bool HasMarkerBeenHitThisFrame(FName SyncGroup, FName MarkerName) const; bool HasMorphTargetCurves() const; bool HasNativeStateEntryBinding(const FName& MachineName, const FName& StateName, FName& OutBindingName);
	bool HasNativeStateExitBinding(const FName& MachineName, const FName& StateName, FName& OutBindingName);
	bool HasNativeTransitionBinding(const FName& MachineName, const FName& PrevStateName, const FName& NextStateName, FName& OutBindingName); void InitializeAnimation(bool bInDeferRootNodeInitialization = false);
	void InitializeGroupedLayers(bool bInDeferSubGraphInitialization); UFUNCTION() bool IsAnyMontagePlaying() const; bool IsBeingDebugged() const; bool IsInitialized() const;
	bool IsPlayingSlotAnimation(const UAnimSequenceBase* Asset, FName SlotNodeName, UAnimMontage*& OutMontage) const; UFUNCTION() bool IsPlayingSlotAnimation(const UAnimSequenceBase* Asset, FName SlotNodeName) const;
	bool IsPostUpdatingAnimation() const; bool IsRunningParallelEvaluation() const; UFUNCTION() bool IsSlotActive(FName SlotNodeName) const;
	UFUNCTION() bool IsSyncGroupBetweenMarkers(FName InSyncGroupName, FName PreviousMarker, FName NextMarker, bool bRespectMarkerOrder) const; bool IsUpdateAnimationEnabled() const; bool IsUpdatingAnimation() const;
	UFUNCTION() bool IsUsingMainInstanceMontageEvaluationData() const; UFUNCTION() virtual void LinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass);
	UFUNCTION() void LinkAnimGraphByTag(FName InTag, TSubclassOf<UAnimInstance> InClass); UFUNCTION() UE_DEPRECATED(4.24, "LockAIResources") void LockAIResources(bool bLockMovement, bool LockAILogic);
	void MakeMontageTickRecord(FAnimTickRecord& TickRecord, UAnimMontage* Montage, float MoveDelta, float Weight, TArray<FPassedMarker>& MarkersPassedThisTick, FMarkerTickRecord& MarkerTickRecord);
	FOnMontageBlendingOutStarted* Montage_GetBlendingOutDelegate(UAnimMontage* Montage = nullptr); UFUNCTION() float Montage_GetBlendTime(const UAnimMontage* Montage) const;
	UFUNCTION() FName Montage_GetCurrentSection(const UAnimMontage* Montage = nullptr) const; UFUNCTION() float Montage_GetEffectivePlayRate(const UAnimMontage* Montage) const;
	FOnMontageEnded* Montage_GetEndedDelegate(UAnimMontage* Montage = nullptr); UFUNCTION() bool Montage_GetIsStopped(const UAnimMontage* Montage) const;
	int32 Montage_GetNextSectionID(const UAnimMontage* Montage, int32 const& CurrentSectionID) const; UFUNCTION() float Montage_GetPlayRate(const UAnimMontage* Montage) const;
	UFUNCTION() float Montage_GetPosition(const UAnimMontage* Montage) const; FOnMontageSectionChanged* Montage_GetSectionChangedDelegate(UAnimMontage* Montage = nullptr);
	UFUNCTION() bool Montage_IsActive(const UAnimMontage* Montage) const; UFUNCTION() bool Montage_IsPlaying(const UAnimMontage* Montage) const;
	UFUNCTION() void Montage_JumpToSection(FName SectionName, const UAnimMontage* Montage = nullptr); UFUNCTION() void Montage_JumpToSectionsEnd(FName SectionName, const UAnimMontage* Montage = nullptr);
	UFUNCTION() void Montage_Pause(const UAnimMontage* Montage = nullptr);
	UFUNCTION() float Montage_Play(UAnimMontage* MontageToPlay, float InPlayRate = 1.f, EMontagePlayReturnType ReturnValueType = EMontagePlayReturnType::MontageLength, float InTimeToStartMontageAt = 0.f, bool bStopAllMontages = true);
	UFUNCTION() float Montage_PlayWithBlendIn(UAnimMontage* MontageToPlay, const FAlphaBlendArgs& BlendIn, float InPlayRate = 1.f, EMontagePlayReturnType ReturnValueType = EMontagePlayReturnType::MontageLength, float InTimeToStartMontageAt = 0.f, bool bStopAllMontages = true);
	UFUNCTION() float Montage_PlayWithBlendSettings(UAnimMontage* MontageToPlay, const FMontageBlendSettings& BlendInSettings, float InPlayRate = 1.f, EMontagePlayReturnType ReturnValueType = EMontagePlayReturnType::MontageLength, float InTimeToStartMontageAt = 0.f, bool bStopAllMontages = true);
	UFUNCTION() void Montage_Resume(const UAnimMontage* Montage); void Montage_SetBlendedInDelegate(FOnMontageBlendedInEnded& InOnMontageBlendingIn, UAnimMontage* Montage = nullptr);
	void Montage_SetBlendingOutDelegate(FOnMontageBlendingOutStarted& InOnMontageBlendingOut, UAnimMontage* Montage = nullptr); void Montage_SetEndDelegate(FOnMontageEnded& InOnMontageEnded, UAnimMontage* Montage = nullptr);
	UFUNCTION() void Montage_SetNextSection(FName SectionNameToChange, FName NextSection, const UAnimMontage* Montage = nullptr); UFUNCTION() void Montage_SetPlayRate(const UAnimMontage* Montage, float NewPlayRate = 1.f);
	UFUNCTION() void Montage_SetPosition(const UAnimMontage* Montage, float NewPosition); void Montage_SetSectionChangedDelegate(FOnMontageSectionChanged& InOnMontageSectionChanged, UAnimMontage* Montage = nullptr);
	UFUNCTION() void Montage_Stop(float InBlendOutTime, const UAnimMontage* Montage = nullptr); UFUNCTION() void Montage_StopGroupByName(float InBlendOutTime, FName GroupName);
	UFUNCTION() void Montage_StopWithBlendOut(const FAlphaBlendArgs& BlendOut, const UAnimMontage* Montage = nullptr);
	UFUNCTION() void Montage_StopWithBlendSettings(const FMontageBlendSettings& BlendOutSettings, const UAnimMontage* Montage = nullptr);
	UFUNCTION() void MontageSync_Follow(const UAnimMontage* MontageFollower, const UAnimInstance* OtherAnimInstance, const UAnimMontage* MontageLeader); UFUNCTION() void MontageSync_StopFollowing(const UAnimMontage* MontageFollower);
	virtual void NativeBeginPlay(); virtual void NativeInitializeAnimation(); virtual void NativeLinkedAnimationLayersInitialized(); virtual void NativePostEvaluateAnimation();
	virtual void NativeThreadSafeUpdateAnimation(float DeltaSeconds); virtual void NativeUninitializeAnimation(); virtual void NativeUpdateAnimation(float DeltaSeconds); bool NeedsUpdate() const;
	virtual void OnMontageInstanceStopped(FAnimMontageInstance& StoppedMontageInstance); virtual void OnUROPreInterpolation(); virtual void OnUROPreInterpolation_AnyThread(FAnimationEvaluationContext& InOutContext);
	virtual void OnUROSkipTickAnimation(); void OverrideCurveValue(FName CurveName, float Value); bool ParallelCanEvaluate(const USkeletalMesh* InSkeletalMesh) const;
	void ParallelEvaluateAnimation(bool bForceRefPose, const USkeletalMesh* InSkeletalMesh, FParallelEvaluationData& OutAnimationPoseData);
	void ParallelEvaluateAnimation(bool bForceRefPose, const USkeletalMesh* InSkeletalMesh, FBlendedHeapCurve& OutCurve, FCompactPose& OutPose); void ParallelUpdateAnimation();
	virtual bool PCV_ShouldNotifyAboutNodesNotUsingFastPath() const; virtual bool PCV_ShouldWarnAboutNodesNotUsingFastPath() const;
	UFUNCTION() UAnimMontage* PlaySlotAnimationAsDynamicMontage(UAnimSequenceBase* Asset, FName SlotNodeName, float BlendInTime = 0.25f, float BlendOutTime = 0.25f, float InPlayRate = 1.f, int32 LoopCount = 1, float BlendOutTriggerTime = -1.f, float InTimeToStartMontageAt = 0.f);
	UFUNCTION() UAnimMontage* PlaySlotAnimationAsDynamicMontage_WithBlendArgs(UAnimSequenceBase* Asset, FName SlotNodeName, const FAlphaBlendArgs& BlendIn, const FAlphaBlendArgs& BlendOut, float InPlayRate = 1.f, int32 LoopCount = 1, float BlendOutTriggerTime = -1.f, float InTimeToStartMontageAt = 0.f);
	UFUNCTION() UAnimMontage* PlaySlotAnimationAsDynamicMontage_WithBlendSettings(UAnimSequenceBase* Asset, FName SlotNodeName, const FMontageBlendSettings& BlendInSettings, const FMontageBlendSettings& BlendOutSettings, float InPlayRate = 1.f, int32 LoopCount = 1, float BlendOutTriggerTime = -1.f, float InTimeToStartMontageAt = 0.f);
	void PostEvaluateAnimation(); void PostUpdateAnimation(); void PreEvaluateAnimation(); virtual void PreUpdateLinkedInstances(float DeltaSeconds);
	UFUNCTION() bool QueryAndMarkTransitionEvent(int32 MachineIndex, int32 TransitionIndex, FName EventName); UFUNCTION() bool QueryTransitionEvent(int32 MachineIndex, int32 TransitionIndex, FName EventName);
	void QueueMontageBlendedInEvent(const FQueuedMontageBlendedInEvent& MontageBlendedInEvent); void QueueMontageBlendingOutEvent(const FQueuedMontageBlendingOutEvent& MontageBlendingOutEvent);
	void QueueMontageEndedEvent(const FQueuedMontageEndedEvent& MontageEndedEvent); void QueueMontageSectionChangedEvent(const FQueuedMontageSectionChangedEvent& MontageSectionChangedEvent);
	void QueueRootMotionBlend(const FTransform& RootTransform, const FName& SlotName, float Weight); void RecalcRequiredBones(); void RecalcRequiredCurves(const FCurveEvaluationOption& CurveEvalOption);
	void RecordMachineWeight(const int32 InMachineClassIndex, const float InMachineWeight); void RecordStateWeight(const int32 InMachineClassIndex, const int32 InStateIndex, const float InStateWeight, const float InElapsedTime);
	void RefreshCurves(USkeletalMeshComponent* Component); void RemoveExternalNotifyHandler(UObject* ExternalHandlerObject, FName NotifyEventName); UFUNCTION() void RemovePoseSnapshot(FName SnapshotName);
	void RequestMontageInertialization(const UAnimMontage* Montage, float Duration, const UBlendProfile* BlendProfile); void RequestMontageInertialization(const UAnimMontage* Montage, const FInertializationRequest& Request);
	UFUNCTION() void RequestSlotGroupInertialization(FName InSlotGroupName, float Duration, const UBlendProfile* BlendProfile = nullptr);
	UFUNCTION() bool RequestTransitionEvent(const FName EventName, const double RequestTimeout, const ETransitionRequestQueueMode QueueMode, const ETransitionRequestOverwriteMode OverwriteMode); void ResetDynamics();
	UFUNCTION() void ResetDynamics(ETeleportType InTeleportType); UFUNCTION() virtual void SavePoseSnapshot(FName SnapshotName); UE_DEPRECATED(4.24, "SetLayerOverlay") void SetLayerOverlay(TSubclassOf<UAnimInstance> InClass);
	UFUNCTION() void SetMorphTarget(FName MorphTargetName, float Value); UFUNCTION() void SetPropagateNotifiesToLinkedInstances(bool bSet); UFUNCTION() void SetReceiveNotifiesFromLinkedInstances(bool bSet);
	UFUNCTION() void SetRootMotionMode(TEnumAsByte<ERootMotionMode::Type> Value); UE_DEPRECATED(4.24, "SetSubInstanceClassByTag") void SetSubInstanceClassByTag(FName InTag, TSubclassOf<UAnimInstance> InClass);
	UFUNCTION() void SetUseMainInstanceMontageEvaluationData(bool bSet); bool ShouldExtractRootMotion() const; virtual bool ShouldTriggerAnimNotifyState(const UAnimNotifyState* AnimNotifyState) const;
	UFUNCTION() virtual void SnapshotPose(FPoseSnapshot& Snapshot); void StopAllMontages(float BlendOut); UFUNCTION() void StopSlotAnimation(float InBlendOutTime = 0.25f, FName SlotNodeName = NAME_None);
	void SwapCurveWithEvaluationContext(FAnimationEvaluationContext& InOutContext); void TriggerAnimNotifies(float DeltaSeconds); void TriggerSingleAnimNotify(FAnimNotifyEventReference& EventReference);
	void TriggerSingleAnimNotify(const FAnimNotifyEvent* AnimNotifyEvent); UFUNCTION() virtual APawn* TryGetPawnOwner() const; void UninitializeAnimation();
	UFUNCTION() virtual void UnlinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass); UFUNCTION() UE_DEPRECATED(4.24, "UnlockAIResources") void UnlockAIResources(bool bUnlockMovement, bool UnlockAILogic);
	void UpdateAnimation(float DeltaSeconds, bool bNeedsValidRootMotion, EUpdateAnimationFlag UpdateFlag = EUpdateAnimationFlag::Default); void UpdateCurves(const FBlendedHeapCurve& InCurves); void UpdateCurvesPostEvaluation();
	void UpdateCurvesToEvaluationContext(const FAnimationEvaluationContext& InOutContext); UFUNCTION() bool WasAnimNotifyNameTriggeredInAnyState(FName NotifyName);
	UFUNCTION() bool WasAnimNotifyNameTriggeredInSourceState(int32 MachineIndex, int32 StateIndex, FName NotifyName); UFUNCTION() bool WasAnimNotifyNameTriggeredInStateMachine(int32 MachineIndex, FName NotifyName);
	UFUNCTION() bool WasAnimNotifyStateActiveInAnyState(TSubclassOf<UAnimNotifyState> AnimNotifyStateType);
	UFUNCTION() bool WasAnimNotifyStateActiveInSourceState(int32 MachineIndex, int32 StateIndex, TSubclassOf<UAnimNotifyState> AnimNotifyStateType);
	UFUNCTION() bool WasAnimNotifyStateActiveInStateMachine(int32 MachineIndex, TSubclassOf<UAnimNotifyState> AnimNotifyStateType); UFUNCTION() bool WasAnimNotifyTriggeredInAnyState(TSubclassOf<UAnimNotify> AnimNotifyType);
	UFUNCTION() bool WasAnimNotifyTriggeredInSourceState(int32 MachineIndex, int32 StateIndex, TSubclassOf<UAnimNotify> AnimNotifyType);
	UFUNCTION() bool WasAnimNotifyTriggeredInStateMachine(int32 MachineIndex, TSubclassOf<UAnimNotify> AnimNotifyType);
protected:
	uint8 bInitializing:1; bool bPostUpdatingAnimation; UPROPERTY() uint8 bQueueMontageEvents:1; uint8 bUninitialized:1; uint8 bUpdateAnimationEnabled:1; bool bUpdatingAnimation;
	TMap<FName, FSimpleMulticastDelegate> ExternalNotifyHandlers; FRootMotionMovementParams ExtractedRootMotion; uint32 LastMontageFlushFrame; TArray<FQueuedMontageBlendedInEvent> QueuedMontageBlendedInEvents;
	TArray<FQueuedMontageBlendingOutEvent> QueuedMontageBlendingOutEvents; TArray<FQueuedMontageEndedEvent> QueuedMontageEndedEvents; TArray<FQueuedMontageSectionChangedEvent> QueuedMontageSectionChangedEvents;
	TArray<FQueuedRootMotionBlend> RootMotionBlendQueue; FAnimMontageInstance* RootMotionMontageInstance; TMap<FName, FMontageActiveSlotTracker> SlotWeightTracker;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy(); virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy); USkeletalMeshComponent* GetSkelMeshComponentChecked() const;
	USkeletalMeshComponent* GetSkelMeshComponentUnchecked() const; virtual bool HandleNotify(const FAnimNotifyEvent& AnimNotifyEvent); virtual void Montage_Advance(float DeltaSeconds);
	virtual float Montage_PlayInternal(UAnimMontage* MontageToPlay, const FMontageBlendSettings& BlendInSettings, float InPlayRate, EMontagePlayReturnType ReturnValueType, float InTimeToStartMontageAt, bool bStopAllMontages);
	void Montage_StopInternal(TFunctionRef<FMontageBlendSettings(const FAnimMontageInstance*)> AlphaBlendSelectorFunction, const UAnimMontage* Montage = nullptr); virtual void Montage_UpdateWeight(float DeltaSeconds);
	virtual void PreUpdateAnimation(float DeltaSeconds); void StopAllMontagesByGroupName(FName InGroupName, const FMontageBlendSettings& BlendOutSettings);
	void StopAllMontagesByGroupName(FName InGroupName, const FAlphaBlend& BlendOut); void UpdateCurvesToComponents(USkeletalMeshComponent* Component); void UpdateMontageEvaluationData(); bool UpdateSnapshotAndSkipRemainingUpdate();
};
