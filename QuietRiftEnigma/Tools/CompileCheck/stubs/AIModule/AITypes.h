#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Templates/SubclassOf.h"
#include "UObject/WeakObjectPtr.h"
class AActor; class UNavigationQueryFilter; struct FAICustomMoveData;
namespace FAISystem
{
	inline const FRotator InvalidRotation = FRotator(3.402823466e+38f); inline const FVector InvalidLocation = FVector(3.402823466e+38f); inline const FVector InvalidDirection = FVector::ZeroVector; inline constexpr float InvalidRange = -1.f; inline constexpr float InfiniteInterval = -3.402823466e+38f; inline constexpr uint32 InvalidUnsignedID = uint32(INDEX_NONE);
	bool IsValidLocation(const FVector& TestLocation); bool IsValidDirection(const FVector& TestVector); bool IsValidRotation(const FRotator& TestRotation); bool IsValidOrientation(const FQuat& TestOrientation);
}
namespace EAIOptionFlag { enum Type : int { Default, Enable, Disable, MAX }; }
namespace FAISystem { bool PickAIOption(EAIOptionFlag::Type Option, bool DefaultOption); EAIOptionFlag::Type BoolToAIOption(bool Value); }
namespace EAIForceParam { enum Type : int { Force, DoNotForce, MAX }; }
namespace EAILogicResuming { enum Type : int { Continue, RestartedInstead }; }
namespace EAIRequestPriority { enum Type : int { SoftScript, Logic, HardScript, Reaction, Ultimate, MAX }; inline const int32 Lowest = EAIRequestPriority::Logic; }
namespace EAILockSource { enum Type : int { Animation, Logic, Script, Gameplay, MAX }; }
struct FAIRequestID
{
	UE_STUB_STRUCT(FAIRequestID)
protected:
	uint32 RequestID; static const uint32 AnyRequestID = 0xffffffff; static const uint32 InvalidRequestID = 0;
public:
	FAIRequestID(uint32 InRequestID = InvalidRequestID); bool IsEquivalent(uint32 OtherID) const; bool IsEquivalent(FAIRequestID Other) const; bool IsValid() const; uint32 GetID() const; void operator=(uint32 OtherID); operator uint32() const; FString ToString() const;
	static const FAIRequestID AnyRequest; static const FAIRequestID CurrentRequest; static const FAIRequestID InvalidRequest;
};
typedef TSharedPtr<FAICustomMoveData, ESPMode::NotThreadSafe> FCustomMoveSharedPtr;
struct FAIMoveRequest
{
	UE_STUB_STRUCT(FAIMoveRequest)
	FAIMoveRequest(); FAIMoveRequest(const AActor* InGoalActor); FAIMoveRequest(const FVector& InGoalLocation);
	bool CanStrafe() const; float GetAcceptanceRadius() const; float GetCostLimitFactor() const; FVector GetDestination() const; AActor* GetGoalActor() const; FVector GetGoalLocation() const; float GetMinimumCostLimit() const; TSubclassOf<UNavigationQueryFilter> GetNavigationFilter() const; const FCustomMoveSharedPtr& GetUserData() const; int32 GetUserFlags() const; bool IsApplyingCostLimitFromHeuristic() const;
	bool IsMoveToActorRequest() const; bool IsNavigableEndLocationRequired() const; bool IsProjectingGoal() const; bool IsReachTestIncludingAgentRadius() const; bool IsReachTestIncludingGoalRadius() const; bool IsUsingPartialPaths() const; bool IsUsingPathfinding() const; bool IsValid() const; FAIMoveRequest& SetAcceptanceRadius(float Radius); FAIMoveRequest& SetAllowPartialPath(bool bAllowPartial);
	FAIMoveRequest& SetApplyCostLimitFromHeuristic(bool bApply, float InCostLimitFactor, float InMinimumCostLimit); FAIMoveRequest& SetCanStrafe(bool bStrafe); void SetGoalActor(const AActor* InGoalActor); void SetGoalLocation(const FVector& InGoalLocation); FAIMoveRequest& SetNavigationFilter(TSubclassOf<UNavigationQueryFilter> Filter); FAIMoveRequest& SetProjectGoalLocation(bool bProject);
	FAIMoveRequest& SetReachTestIncludesAgentRadius(bool bIncludeRadius); FAIMoveRequest& SetReachTestIncludesGoalRadius(bool bIncludeRadius); FAIMoveRequest& SetRequireNavigableEndLocation(bool bRequire); FAIMoveRequest& SetStartFromPreviousPath(const bool bInStartFromPreviousPath); FAIMoveRequest& SetUsePathfinding(bool bPathfinding); FAIMoveRequest& SetUserData(const FCustomMoveSharedPtr& InUserData);
	FAIMoveRequest& SetUserFlags(int32 InUserFlags); const bool ShouldStartFromPreviousPath() const; FString ToString() const; bool UpdateGoalLocation(const FVector& NewLocation) const;
protected:
	UPROPERTY() TObjectPtr<AActor> GoalActor; mutable FVector GoalLocation; TSubclassOf<UNavigationQueryFilter> FilterClass; uint32 bInitialized:1; uint32 bMoveToActor:1; uint32 bUsePathfinding:1; uint32 bAllowPartialPath:1; uint32 bRequireNavigableEndLocation:1; uint32 bApplyCostLimitFromHeuristic:1; uint32 bProjectGoalOnNavigation:1; uint32 bReachTestIncludesAgentRadius:1; uint32 bReachTestIncludesGoalRadius:1;
	uint32 bCanStrafe:1; float AcceptanceRadius; FCustomMoveSharedPtr UserData; int32 UserFlags;
};
struct FIntervalCountdown
{
	UE_STUB_STRUCT(FIntervalCountdown)
	FIntervalCountdown(const float InInterval = 0.f);
	UPROPERTY() float Interval; float TimeLeft;
	float GetElapsedTime() const; float GetElapsedTimeWithFallback(const float FallbackValue) const; void Reset(); void Set(const float InNewTimeLeft); bool Tick(const float TimeDelta);
};
