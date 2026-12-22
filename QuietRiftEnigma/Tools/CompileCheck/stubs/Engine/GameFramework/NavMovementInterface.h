#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
#include "AI/Navigation/NavigationTypes.h"
class IPathFollowingAgentInterface; struct FBasedPosition; struct FNavMovementProperties;
class UNavMovementInterface : public UInterface { UE_STUB_CLASS(UNavMovementInterface, UInterface) UNavMovementInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INavMovementInterface
{
	UE_STUB_INTERFACE(NavMovementInterface) virtual FNavAgentProperties& GetNavAgentPropertiesRef(); virtual const FNavAgentProperties& GetNavAgentPropertiesRef() const; virtual FNavMovementProperties* GetNavMovementProperties(); virtual const FNavMovementProperties& GetNavMovementProperties() const; virtual IPathFollowingAgentInterface* GetPathFollowingAgent(); virtual const IPathFollowingAgentInterface* GetPathFollowingAgent() const;
	virtual bool CanEverCrouch() const; virtual bool CanEverFly() const; virtual bool CanEverJump() const; virtual bool CanEverMoveOnGround() const; virtual bool CanEverSwim() const; virtual bool CanStartPathFollowing() const; virtual bool CanStopPathFollowing() const; virtual FVector GetFeetLocation() const; virtual FBasedPosition GetFeetLocationBased() const; virtual FVector GetForwardVector() const;
	virtual FVector GetLocation() const; UFUNCTION() virtual float GetMaxSpeedForNavMovement() const; virtual FVector GetNavLocation() const; virtual UObject* GetOwnerAsObject() const; virtual float GetPathFollowingBrakingDistance(float MaxSpeed) const; virtual void GetSimpleCollisionCylinder(float& CollisionRadius, float& CollisionHalfHeight) const; virtual FVector GetSimpleCollisionCylinderExtent() const;
	virtual TObjectPtr<UObject> GetUpdatedObject() const; UFUNCTION() virtual FVector GetVelocityForNavMovement() const; UFUNCTION() virtual bool IsCrouching() const; UFUNCTION() virtual bool IsFalling() const; UFUNCTION() virtual bool IsFlying() const; UFUNCTION() virtual bool IsMovingOnGround() const; UFUNCTION() virtual bool IsSwimming() const;
	UFUNCTION() virtual void RequestDirectMove(const FVector& MoveVelocity, bool bForceMaxSpeed); UFUNCTION() virtual void RequestPathMove(const FVector& MoveInput); virtual void ResetMoveState(); virtual void SetFixedBrakingDistance(float DistanceToEndOfPath); virtual void SetPathFollowingAgent(IPathFollowingAgentInterface* InPathFollowingAgent); UFUNCTION() virtual void StopActiveMovement();
	virtual void StopMovementImmediately(); UFUNCTION() virtual void StopMovementKeepPathing(); virtual void UpdateNavAgent(const UObject& ObjectToUpdateFrom); virtual bool UseAccelerationForPathFollowing() const;
};
