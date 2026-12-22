#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Templates/SubclassOf.h"
#include "UObject/SoftObjectPath.h"
class AActor; class UBodySetup; class ANavigationData;
namespace ENavigationOptionFlag { enum Type : int { Default, Enable, Disable, MAX }; }
namespace ENavigationQueryResult { enum Type : int { Invalid, Error, Fail, Success }; }
namespace EHasCustomNavigableGeometry { enum Type : int; }
struct FMovementProperties { UE_STUB_STRUCT(FMovementProperties) UPROPERTY() uint8 bCanCrouch:1; UPROPERTY() uint8 bCanJump:1; UPROPERTY() uint8 bCanWalk:1; UPROPERTY() uint8 bCanSwim:1; UPROPERTY() uint8 bCanFly:1; FMovementProperties(); };
struct FNavAgentProperties : public FMovementProperties
{
	UE_STUB_STRUCT(FNavAgentProperties) UPROPERTY() float AgentRadius; UPROPERTY() float AgentHeight; UPROPERTY() float AgentStepHeight; UPROPERTY() float NavWalkingSearchHeightScale; UPROPERTY() FSoftClassPath PreferredNavData; static const FNavAgentProperties DefaultProperties;
	FNavAgentProperties(const FNavAgentProperties&); FNavAgentProperties& operator=(const FNavAgentProperties&); FNavAgentProperties(float Radius = -1.f, float Height = -1.f); void UpdateWithCollisionComponent(class UShapeComponent* CollisionComponent); bool IsValid() const; bool HasStepHeightOverride() const; bool IsEquivalent(const FNavAgentProperties& Other, float Precision = 5.f) const; bool operator==(const FNavAgentProperties& Other) const; FVector GetExtent() const; bool IsNavDataMatching(const FNavAgentProperties& Other) const; void SetPreferredNavData(TSubclassOf<ANavigationData> NavDataClass);
};
uint32 GetTypeHash(const FNavAgentProperties& A);
typedef uint64 NavNodeRef; const NavNodeRef INVALID_NAVNODEREF = 0;
struct FNavLocation { FVector Location; NavNodeRef NodeRef; FNavLocation(); explicit FNavLocation(const FVector& InLocation, NavNodeRef InNodeRef = INVALID_NAVNODEREF); bool HasNodeRef() const; operator FVector() const; };
struct FNavMovementProperties { UE_STUB_STRUCT(FNavMovementProperties) UPROPERTY() float FixedPathBrakingDistance; UPROPERTY() uint8 bUpdateNavAgentWithOwnersCollision:1; UPROPERTY() uint8 bUseAccelerationForPaths:1; UPROPERTY() uint8 bUseFixedBrakingDistanceForPaths:1; UPROPERTY() uint8 bStopMovementAbortPaths:1; FNavMovementProperties(); };
struct FNavAgentSelector { UE_STUB_STRUCT(FNavAgentSelector) static constexpr uint32 InitializedBit = 0x80000000; explicit FNavAgentSelector(const uint32 InBits = 0x7fffffff); bool Contains(int32 AgentIndex) const; bool IsInitialized() const; void MarkInitialized(); void Empty(); void Set(int32 AgentIndex); };
