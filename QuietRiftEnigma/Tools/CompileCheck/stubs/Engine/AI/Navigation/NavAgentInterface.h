#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class AActor; class IPathFollowingAgentInterface; struct FNavAgentProperties;
class UNavAgentInterface : public UInterface { UE_STUB_CLASS(UNavAgentInterface, UInterface) UNavAgentInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INavAgentInterface { UE_STUB_INTERFACE(NavAgentInterface) virtual const FNavAgentProperties& GetNavAgentPropertiesRef() const; virtual FVector GetNavAgentLocation() const = 0; virtual void GetMoveGoalReachTest(const AActor* MovingActor, const FVector& MoveOffset, FVector& GoalOffset, float& GoalRadius, float& GoalHalfHeight) const; virtual bool ShouldPostponePathUpdates() const; virtual bool IsFollowingAPath() const; virtual IPathFollowingAgentInterface* GetPathFollowingAgent() const; };
