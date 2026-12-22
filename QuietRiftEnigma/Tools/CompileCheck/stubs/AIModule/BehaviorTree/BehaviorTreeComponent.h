#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameplayTagContainer.h"
#include "BrainComponent.h"
class UBehaviorTree; class UBTAuxiliaryNode; class UBTCompositeNode; class UBTDecorator; class UBTNode; class UBTTaskNode; struct FBehaviorTreeInstance; struct FBTNodeIndex;
namespace EBTExecutionMode { enum Type : int { SingleRun, Looped }; }
namespace EBTNodeResult { enum Type : int { Succeeded, Failed, Aborted, InProgress }; }
namespace EBTStopMode { enum Type : int { Safe, Forced }; }
namespace EBTTaskStatus { enum Type : int { Active, Aborting, Inactive }; }
enum class EBTRestartMode : uint8 { ForceReevaluateRootNode, CompleteRestart };
// The engine defines these enums in BehaviorTree/BehaviorTreeTypes.h, which is not modelled.
class UBehaviorTreeComponent : public UBrainComponent
{
	UE_STUB_CLASS(UBehaviorTreeComponent, UBrainComponent)
	UBehaviorTreeComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION() void AddCooldownTagDuration(FGameplayTag CooldownTag, float CooldownDuration, bool bAddToExistingDuration); virtual FString DescribeActiveTasks(); virtual FString DescribeActiveTrees(); int32 FindInstanceContainingNode(const UBTNode* Node) const; UBTNode* FindTemplateNode(const UBTNode* Node) const;
	void ForEachChildTask(TFunctionRef<void(UBTTaskNode&, const FBehaviorTreeInstance&, int32 InstanceIndex)> Functor); void ForEachChildTask(UBTCompositeNode& StartNode, int32 InstanceIndex, TFunctionRef<void(UBTTaskNode&, const FBehaviorTreeInstance&, int32 InstanceIndex)> Functor); float GetAccumulatedTickDeltaTime() const; uint16 GetActiveInstanceIdx() const; const UBTNode* GetActiveNode() const;
	UBehaviorTree* GetCurrentTree() const; uint8* GetNodeMemory(const UBTNode* Node, int32 InstanceIdx) const; UBehaviorTree* GetRootTree() const; UFUNCTION() double GetTagCooldownEndTime(FGameplayTag CooldownTag) const; EBTTaskStatus::Type GetTaskStatus(const UBTTaskNode* TaskNode) const; bool IsAbortPending() const; bool IsAuxNodeActive(const UBTAuxiliaryNode* AuxNode) const;
	bool IsAuxNodeActive(const UBTAuxiliaryNode* AuxNodeTemplate, int32 InstanceIdx) const; bool IsExecutingBranch(const UBTNode* Node, int32 ChildIndex) const; bool IsInstanceStackEmpty() const; bool IsRestartPending() const; void OnTaskFinished(const UBTTaskNode* TaskNode, EBTNodeResult::Type TaskResult); void ProcessExecutionRequest();
	void RegisterMessageObserver(const UBTTaskNode* TaskNode, FName MessageType, FAIRequestID MessageID); void RegisterMessageObserver(const UBTTaskNode* TaskNode, FName MessageType); void RegisterParallelTask(const UBTTaskNode* TaskNode); void RequestBranchActivation(const UBTDecorator& RequestedBy, const bool bRequestEvenIfExecuting); void RequestBranchDeactivation(const UBTDecorator& RequestedBy);
	void RequestBranchEvaluation(const UBTDecorator& RequestedBy); void RequestBranchEvaluation(EBTNodeResult::Type ContinueWithResult); void RequestExecution(const UBTCompositeNode* RequestedOn, const int32 InstanceIdx, const UBTNode* RequestedBy, const int32 RequestedByChildIndex, const EBTNodeResult::Type ContinueWithResult, bool bStoreForDebugger); void RequestExecution(EBTNodeResult::Type ContinueWithResult);
	void RequestExecution(const UBTDecorator* RequestedBy); void RequestUnregisterAuxNodesInBranch(const UBTCompositeNode* Node); void RestartTree(EBTRestartMode RestartMode = EBTRestartMode::ForceReevaluateRootNode); void ScheduleExecutionUpdate(); void ScheduleNextTick(float NextDeltaTime); virtual void SetDynamicSubtree(FGameplayTag InjectTag, UBehaviorTree* BehaviorAsset, UBTCompositeNode* OptionalStartingNode);
	UFUNCTION() virtual void SetDynamicSubtree(FGameplayTag InjectTag, UBehaviorTree* BehaviorAsset); void StartTree(UBehaviorTree& Asset, EBTExecutionMode::Type ExecuteMode = EBTExecutionMode::Looped); void StopTree(EBTStopMode::Type StopMode = EBTStopMode::Safe); bool TreeHasBeenStarted(); void UnregisterAuxNodesInBranch(const UBTCompositeNode* Node, bool bApplyImmediately);
	void UnregisterAuxNodesInRange(const FBTNodeIndex& FromIndex, const FBTNodeIndex& ToIndex); void UnregisterAuxNodesUpTo(const FBTNodeIndex& Index); void UnregisterMessageObserversFrom(const FBTNodeIndex& TaskIdx); void UnregisterMessageObserversFrom(const UBTTaskNode* TaskNode); void UnregisterParallelTask(const UBTTaskNode* TaskNode, uint16 InstanceIdx); virtual void Cleanup() override;
	virtual void DescribeSelfToVisLog(FVisualLogEntry* Snapshot) const override; virtual FString GetDebugInfoString() const override; virtual void HandleMessage(const FAIMessage& Message) override; virtual bool IsPaused() const override; virtual bool IsRunning() const override; virtual void PauseLogic(const FString& Reason) override; virtual void RestartLogic() override;
	virtual EAILogicResuming::Type ResumeLogic(const FString& Reason) override; virtual void StartLogic() override; virtual void StopLogic(const FString& Reason) override; virtual void RegisterComponentTickFunctions(bool bRegister) override; virtual void SetComponentTickEnabled(bool bEnabled) override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; virtual void UninitializeComponent() override; static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector); static void EndFrame(); static bool IsDebuggerActive();
};
