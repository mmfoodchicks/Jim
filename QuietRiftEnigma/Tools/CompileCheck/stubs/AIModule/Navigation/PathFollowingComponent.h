#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Templates/SubclassOf.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/PathFollowingAgentInterface.h"
#include "NavigationSystemTypes.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "AITypes.h"
#include "AIResourceInterface.h"
class AActor; class ANavigationData; class APawn; class FDebugDisplayInfo; class INavLinkCustomInterface; class INavMovementInterface; class UCanvas; class UNavMovementComponent; class UPathFollowingComponent; struct FNavigationPath; struct FPathFindingQuery; struct FVisualLogEntry; namespace ENavPathEvent { enum Type : int; }
namespace EPathFollowingStatus { enum Type : int { Idle, Waiting, Paused, Moving }; }
namespace EPathFollowingResult { enum Type : int { Success, Blocked, OffPath, Aborted, Skipped_DEPRECATED, Invalid }; }
namespace FPathFollowingResultFlags
{
	typedef uint16 Type;
	inline const Type None = 0; inline const Type Success = (1 << 0); inline const Type Blocked = (1 << 1); inline const Type OffPath = (1 << 2); inline const Type UserAbort = (1 << 3); inline const Type OwnerFinished = (1 << 4); inline const Type InvalidPath = (1 << 5); inline const Type MovementStop = (1 << 6); inline const Type NewRequest = (1 << 7); inline const Type ForcedScript = (1 << 8); inline const Type AlreadyAtGoal = (1 << 9); inline const Type FirstGameplayFlagShift = 10;
	FString ToString(uint16 Value);
}
struct FPathFollowingResult { FPathFollowingResultFlags::Type Flags; TEnumAsByte<EPathFollowingResult::Type> Code; FPathFollowingResult(); FPathFollowingResult(FPathFollowingResultFlags::Type InFlags); FPathFollowingResult(EPathFollowingResult::Type ResultCode, FPathFollowingResultFlags::Type ExtraFlags); bool HasFlag(FPathFollowingResultFlags::Type Flag) const; bool IsSuccess() const; bool IsFailure() const; bool IsInterrupted() const; FString ToString() const; };
namespace EPathFollowingAction { enum Type : int { Error, NoMove, DirectMove, PartialPath, PathToGoal }; }
namespace EPathFollowingRequestResult { enum Type : int { Failed, AlreadyAtGoal, RequestSuccessful }; }
struct FPathFollowingRequestResult { FAIRequestID MoveId; TEnumAsByte<EPathFollowingRequestResult::Type> Code; FPathFollowingRequestResult(); operator EPathFollowingRequestResult::Type() const; };
namespace EPathFollowingDebugTokens { enum Type : int { Description, ParamName, FailedValue, PassedValue }; }
enum class EPathFollowingVelocityMode : uint8 { Reset, Keep };
enum class EPathFollowingReachMode : uint8 { ExactLocation, OverlapAgent, OverlapGoal, OverlapAgentAndGoal };
class UPathFollowingComponent : public UActorComponent, public IAIResourceInterface, public IPathFollowingAgentInterface
{
	public:
		DECLARE_DELEGATE_TwoParams(FPostProcessMoveSignature, UPathFollowingComponent*, FVector&); DECLARE_DELEGATE_OneParam(FRequestCompletedSignature, EPathFollowingResult::Type); DECLARE_MULTICAST_DELEGATE_TwoParams(FMoveCompletedSignature, FAIRequestID, EPathFollowingResult::Type); DECLARE_MULTICAST_DELEGATE_TwoParams(FMoveComplete, FAIRequestID, const FPathFollowingResult&);
	UE_STUB_CLASS(UPathFollowingComponent, UActorComponent)
	UPathFollowingComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	FMoveComplete OnRequestFinished; FPostProcessMoveSignature PostProcessMove;
	virtual void AbortMove(const UObject& Instigator, FPathFollowingResultFlags::Type AbortFlags, FAIRequestID RequestID = FAIRequestID::CurrentRequest, EPathFollowingVelocityMode VelocityMode = EPathFollowingVelocityMode::Reset); virtual void Cleanup(); virtual void DescribeSelfToVisLog(FVisualLogEntry* Snapshot) const; bool DidMoveReachGoal() const;
	virtual void DisplayDebug(UCanvas* Canvas, const FDebugDisplayInfo& DebugDisplay, float& YL, float& YPos) const; virtual void FinishUsingCustomLink(INavLinkCustomInterface* CustomNavLink); float GetAcceptanceRadius() const; UObject* GetCurrentCustomLinkOb() const; FVector GetCurrentDirection() const; FVector GetCurrentMoveInput() const; FNavLocation GetCurrentNavLocation() const;
	virtual int32 GetCurrentPathElement() const; uint32 GetCurrentPathIndex() const; FAIRequestID GetCurrentRequestId() const; FVector GetCurrentTargetLocation() const; virtual FString GetDebugString() const; virtual void GetDebugStringTokens(TArray<FString>& Tokens, TArray<EPathFollowingDebugTokens::Type>& Flags) const; float GetDefaultAcceptanceRadius() const; virtual FVector GetMoveFocus(bool bAllowStrafe) const;
	AActor* GetMoveGoal() const; FVector GetMoveGoalLocationOffset() const; uint32 GetNextPathIndex() const; const FNavPathSharedPtr GetPath() const; UFUNCTION() EPathFollowingAction::Type GetPathActionType() const; UFUNCTION() FVector GetPathDestination() const; FVector::FReal GetRemainingPathCost() const; FString GetResultDesc(EPathFollowingResult::Type Result) const; EPathFollowingStatus::Type GetStatus() const;
	FString GetStatusDesc() const; bool HasDirectPath() const; bool HasMovementAuthority() const; bool HasPartialPath() const; bool HasReached(const AActor& TestGoal, EPathFollowingReachMode ReachMode, float AcceptanceRadius = DefaultAcceptanceRadius, bool bUseNavAgentGoalLocation = true) const;
	bool HasReached(const FVector& TestPoint, EPathFollowingReachMode ReachMode, float AcceptanceRadius = DefaultAcceptanceRadius) const; bool HasReached(const FAIMoveRequest& MoveRequest) const; bool HasStartedNavLinkMove() const; bool HasValidPath() const; virtual void Initialize(); bool IsBlockDetectionActive() const; bool IsCurrentSegmentNavigationLink() const; bool IsDecelerating() const;
	virtual bool IsFollowingNavLink() const; virtual bool IsPathFollowingAllowed() const; bool IsStopMovementOnFinishActive() const; virtual void OnActorBump(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit); virtual void OnLanded(); void OnPathEvent(FNavigationPath* InPath, ENavPathEvent::Type Event); virtual void OnPathfindingQuery(FPathFindingQuery& Query);
	virtual void OnPathFinished(const FPathFollowingResult& Result); void OnPathFinished(EPathFollowingResult::Type ResultCode, uint16 ExtraResultFlags); virtual void OnPathUpdated(); virtual void OnSegmentFinished(); virtual void OnStartedFalling(); virtual void OnUnableToMove(const UObject& Instigator);
	virtual void PauseMove(FAIRequestID RequestID = FAIRequestID::CurrentRequest, EPathFollowingVelocityMode VelocityMode = EPathFollowingVelocityMode::Reset); virtual FAIRequestID RequestMove(const FAIMoveRequest& RequestData, FNavPathSharedPtr InPath); FAIRequestID RequestMoveWithImmediateFinish(EPathFollowingResult::Type Result, EPathFollowingVelocityMode VelocityMode = EPathFollowingVelocityMode::Reset);
	virtual void ResumeMove(FAIRequestID RequestID = FAIRequestID::CurrentRequest); void SetAcceptanceRadius(const float InAcceptanceRadius); void SetBlockDetection(float DistanceThreshold, float Interval, int32 NumSamples); void SetBlockDetectionState(bool bEnable); void SetDestinationActor(const AActor* InDestinationActor); void SetLastMoveAtGoal(bool bFinishedAtGoal);
	virtual void SetMovementComponent(UNavMovementComponent* MoveComp); virtual void SetNavMovementInterface(INavMovementInterface* NavMoveInterface); void SetPreciseReachThreshold(float AgentRadiusMultiplier, float AgentHalfHeightMultiplier); void SetStopMovementOnFinish(bool bEnable); virtual void UpdateCachedComponents(); virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; virtual void ClearResourceLock(EAIRequestPriority::Type LockSource) override; virtual void ForceUnlockResource() override; virtual bool IsResourceLocked() const override; virtual void LockResource(EAIRequestPriority::Type LockSource) override; static uint32 GetNextRequestId();
	static void LogPathHelper(const AActor* LogOwner, FNavigationPath* InLogPath, const AActor* LogGoalActor); static void LogPathHelper(const AActor* LogOwner, FNavPathSharedPtr InLogPath, const AActor* LogGoalActor); static const float DefaultAcceptanceRadius; struct FBasedPosition GetCurrentTargetLocationBased() const;
protected:
	UPROPERTY() TObjectPtr<UNavMovementComponent> MovementComp; UPROPERTY() TObjectPtr<ANavigationData> MyNavData; FNavLocation CurrentNavLocation; FAIRequestID CurrentRequestId;
};
