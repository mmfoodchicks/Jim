#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
struct FHitResult;
class UPathFollowingAgentInterface : public UInterface { UE_STUB_CLASS(UPathFollowingAgentInterface, UInterface) UPathFollowingAgentInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IPathFollowingAgentInterface
{
	UE_STUB_INTERFACE(PathFollowingAgentInterface)
	virtual void OnUnableToMove(const UObject& Instigator); virtual void OnStartedFalling(); virtual void OnLanded(); virtual void OnMoveBlockedBy(const FHitResult& BlockingImpact); virtual bool IsFollowingNavLink() const; // from memory: the docs page lists no members
};
