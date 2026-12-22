#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "Templates/SubclassOf.h"
#include "EngineDefines.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "NavigationSystemTypes.h"
#include "AITypes.h"
#include "GameplayTaskOwnerInterface.h"
#include "GameplayTask.h"
#include "GameFramework/Controller.h"
#include "Perception/AIPerceptionListenerInterface.h"
#include "GenericTeamAgentInterface.h"
#include "VisualLogger/VisualLoggerDebugSnapshotInterface.h"
class FDebugDisplayInfo; class UAIPerceptionComponent; class UBehaviorTree; class UBlackboardComponent; class UBlackboardData; class UBrainComponent; class UCanvas; class UGameplayTaskResource; class UGameplayTasksComponent; class UPathFollowingComponent; struct FPathFindingQuery; struct FPathFollowingRequestResult; struct FPathFollowingResult; struct FVisualLogEntry;
namespace EPathFollowingRequestResult { enum Type : int; }
namespace EPathFollowingResult { enum Type : int; }
namespace EPathFollowingStatus { enum Type : int; }
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAIMoveCompletedSignature, FAIRequestID, RequestID, EPathFollowingResult::Type, Result);
namespace EAIFocusPriority { typedef uint8 Type; inline const Type Default = 0; inline const Type Move = 1; inline const Type Gameplay = 2; inline const Type LastFocusPriority = Gameplay; }
struct FFocusKnowledge { struct FFocusItem { TWeakObjectPtr<AActor> Actor; FVector Position; FFocusItem(); }; TArray<FFocusItem> Priorities; };
class AAIController : public AController, public IAIPerceptionListenerInterface, public IGameplayTaskOwnerInterface, public IGenericTeamAgentInterface, public IVisualLoggerDebugSnapshotInterface
{
	UE_STUB_CLASS(AAIController, AController)
	AAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() uint32 bAllowStrafe:1; uint32 bLOSflag:1; UPROPERTY() TObjectPtr<UBrainComponent> BrainComponent; UPROPERTY() uint32 bSetControlRotationFromPawnOrientation:1; UPROPERTY() uint32 bSkipExtraLOSChecks:1; UPROPERTY() uint32 bWantsPlayerState:1; UPROPERTY() TObjectPtr<UAIPerceptionComponent> PerceptionComponent; UPROPERTY() FAIMoveCompletedSignature ReceiveMoveCompleted;
	virtual void ActorsPerceptionUpdated(const TArray<AActor*>& UpdatedActors); bool BuildPathfindingQuery(const FAIMoveRequest& MoveRequest, const FVector& StartLocation, FPathFindingQuery& OutQuery) const; bool BuildPathfindingQuery(const FAIMoveRequest& MoveRequest, FPathFindingQuery& OutQuery) const; UFUNCTION() void ClaimTaskResource(TSubclassOf<UGameplayTaskResource> ResourceClass);
	virtual void ClearFocus(EAIFocusPriority::Type InPriority); virtual void FindPathForMoveRequest(const FAIMoveRequest& MoveRequest, FPathFindingQuery& Query, FNavPathSharedPtr& OutPath) const; UBrainComponent* GetBrainComponent() const; FAIRequestID GetCurrentMoveRequestID() const; virtual FString GetDebugIcon() const; TSubclassOf<UNavigationQueryFilter> GetDefaultNavigationFilterClass() const;
	UFUNCTION() FVector GetFocalPoint() const; FVector GetFocalPointForPriority(EAIFocusPriority::Type InPriority) const; UFUNCTION() virtual FVector GetFocalPointOnActor(const AActor* Actor) const; UFUNCTION() AActor* GetFocusActor() const; AActor* GetFocusActorForPriority(EAIFocusPriority::Type InPriority) const; UFUNCTION() FVector GetImmediateMoveDestination() const;
	UFUNCTION() EPathFollowingStatus::Type GetMoveStatus() const; UFUNCTION() UPathFollowingComponent* GetPathFollowingComponent() const; UFUNCTION() bool HasPartialPath() const; UFUNCTION() void K2_ClearFocus(); UFUNCTION() void K2_SetFocalPoint(FVector FP); UFUNCTION() void K2_SetFocus(AActor* NewFocus);
	virtual bool LineOfSightTo(const AActor* Other, FVector ViewPoint = FVector(ForceInit), bool bAlternateChecks = false) const override; virtual FPathFollowingRequestResult MoveTo(const FAIMoveRequest& MoveRequest, FNavPathSharedPtr* OutPath = nullptr);
	UFUNCTION() EPathFollowingRequestResult::Type MoveToActor(AActor* Goal, float AcceptanceRadius = -1, bool bStopOnOverlap = true, bool bUsePathfinding = true, bool bCanStrafe = true, TSubclassOf<UNavigationQueryFilter> FilterClass = {}, bool bAllowPartialPath = true);
	UFUNCTION() EPathFollowingRequestResult::Type MoveToLocation(const FVector& Dest, float AcceptanceRadius = -1, bool bStopOnOverlap = true, bool bUsePathfinding = true, bool bProjectDestinationToNavigation = false, bool bCanStrafe = true, TSubclassOf<UNavigationQueryFilter> FilterClass = {}, bool bAllowPartialPath = true);
	virtual void OnGameplayTaskResourcesClaimed(FGameplayResourceSet NewlyClaimed, FGameplayResourceSet FreshlyReleased); virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result); UE_DEPRECATED(4.13, "Use the version with FPathFollowingResult.") virtual void OnMoveCompleted(FAIRequestID RequestID, EPathFollowingResult::Type Result); bool PauseMove(FAIRequestID RequestToPause);
	virtual bool PreparePathfinding(const FAIMoveRequest& MoveRequest, FPathFindingQuery& Query); virtual FAIRequestID RequestMove(const FAIMoveRequest& MoveRequest, FNavPathSharedPtr Path); virtual FAIRequestID RequestPathAndMove(const FAIMoveRequest& MoveRequest, FPathFindingQuery& Query); bool ResumeMove(FAIRequestID RequestToResume); UFUNCTION() virtual bool RunBehaviorTree(UBehaviorTree* BTAsset);
	virtual void SetFocalPoint(FVector NewFocus, EAIFocusPriority::Type InPriority = EAIFocusPriority::Gameplay); virtual void SetFocus(AActor* NewFocus, EAIFocusPriority::Type InPriority = EAIFocusPriority::Gameplay); UFUNCTION() void SetMoveBlockDetection(bool bEnable); UFUNCTION() void SetPathFollowingComponent(UPathFollowingComponent* NewPFComponent);
	void SetPerceptionComponent(UAIPerceptionComponent& InPerceptionComponent); virtual bool ShouldSyncBlackboardWith(const UBlackboardComponent& OtherBlackboardComponent) const; bool SuggestTossVelocity(FVector& OutTossVelocity, FVector Start, FVector End, float TossSpeed, bool bPreferHighArc, float CollisionRadius = 0, bool bOnlyTraceUp = false);
	UFUNCTION() void UnclaimTaskResource(TSubclassOf<UGameplayTaskResource> ResourceClass); virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true); UFUNCTION() bool UseBlackboard(UBlackboardData* BlackboardAsset, UBlackboardComponent*& BlackboardComponent); virtual void DisplayDebug(UCanvas* Canvas, const FDebugDisplayInfo& DebugDisplay, float& YL, float& YPos) override;
	virtual void SetPawn(APawn* InPawn) override; virtual void StopMovement() override; virtual void PostInitializeComponents() override; virtual void PostRegisterAllComponents() override; virtual void Reset() override; virtual void Tick(float DeltaTime) override; virtual IPathFollowingAgentInterface* GetPathFollowingAgent() const override; virtual bool IsFollowingAPath() const override;
	virtual bool ShouldPostponePathUpdates() const override; virtual UAIPerceptionComponent* GetPerceptionComponent() override; virtual AActor* GetGameplayTaskAvatar(const UGameplayTask* Task) const override; virtual uint8 GetGameplayTaskDefaultPriority() const override; virtual AActor* GetGameplayTaskOwner(const UGameplayTask* Task) const override; virtual void OnGameplayTaskActivated(UGameplayTask& Task) override;
	virtual void OnGameplayTaskDeactivated(UGameplayTask& Task) override; virtual void OnGameplayTaskInitialized(UGameplayTask& Task) override; virtual FGenericTeamId GetGenericTeamId() const override; virtual void SetGenericTeamId(const FGenericTeamId& TeamID) override; virtual void GrabDebugSnapshot(FVisualLogEntry* Snapshot) const override; static bool AreAIIgnoringPlayers(); static void ToggleAIIgnorePlayers();
	UAIPerceptionComponent* GetAIPerceptionComponent(); const UAIPerceptionComponent* GetAIPerceptionComponent() const; UBlackboardComponent* GetBlackboardComponent(); const UBlackboardComponent* GetBlackboardComponent() const; UGameplayTasksComponent* GetGameplayTasksComponent() const; virtual UGameplayTasksComponent* GetGameplayTasksComponent(const UGameplayTask& Task) const override;
protected:
	virtual void CleanupBrainComponent(); virtual bool InitializeBlackboard(UBlackboardComponent& BlackboardComp, UBlackboardData& BlackboardAsset); virtual void MergePaths(const FNavPathSharedPtr& InitialPath, FNavPathSharedPtr& InOutMergedPath) const; UFUNCTION(BlueprintImplementableEvent) void OnUsingBlackBoard(UBlackboardComponent* BlackboardComp, UBlackboardData* BlackboardAsset);
	virtual void OnPossess(APawn* InPawn) override; virtual void OnUnPossess() override; FFocusKnowledge FocusInformation; UPROPERTY() uint32 bStartAILogicOnPossess:1; UPROPERTY() uint32 bStopAILogicOnUnposses:1; UPROPERTY() TObjectPtr<UBlackboardComponent> Blackboard; UPROPERTY() TObjectPtr<UGameplayTasksComponent> CachedGameplayTasksComponent; UPROPERTY() TSubclassOf<UNavigationQueryFilter> DefaultNavigationFilterClass;
private:
	UPROPERTY() TObjectPtr<UPathFollowingComponent> PathFollowingComponent; FGameplayResourceSet ScriptClaimedResources; FGenericTeamId TeamID;
};
