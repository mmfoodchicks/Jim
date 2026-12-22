#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/WeakObjectPtr.h"
#include "AI/Navigation/NavigationTypes.h"
#include "GameFramework/MovementComponent.h"
#include "GameFramework/NavMovementInterface.h"
class IPathFollowingAgentInterface; class UCapsuleComponent;
class UNavMovementComponent : public UMovementComponent, public INavMovementInterface
{
	UE_STUB_CLASS(UNavMovementComponent, UMovementComponent) UNavMovementComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	FMovementProperties MovementState; UPROPERTY() FNavAgentProperties NavAgentProps;
private:
	TObjectPtr<UObject> PathFollowingComp;
protected:
	UPROPERTY() FNavMovementProperties NavMovementProperties;
public:
	virtual FNavAgentProperties& GetNavAgentPropertiesRef() override; virtual const FNavAgentProperties& GetNavAgentPropertiesRef() const override; virtual FNavMovementProperties* GetNavMovementProperties() override; virtual const FNavMovementProperties& GetNavMovementProperties() const override; virtual IPathFollowingAgentInterface* GetPathFollowingAgent() override; virtual const IPathFollowingAgentInterface* GetPathFollowingAgent() const override; UPROPERTY() float FixedPathBrakingDistance_DEPRECATED; UPROPERTY() uint8 bUpdateNavAgentWithOwnersCollision_DEPRECATED:1; UPROPERTY() uint8 bUseAccelerationForPaths_DEPRECATED:1; UPROPERTY() uint8 bUseFixedBrakingDistanceForPaths_DEPRECATED:1; UPROPERTY() uint8 bStopMovementAbortPaths_DEPRECATED:1;
	void ClearFixedBrakingDistance(); virtual FVector GetActorFeetLocation() const; virtual FBasedPosition GetActorFeetLocationBased() const; FVector GetActorLocation() const; FVector GetActorNavLocation() const; FTransform GetActorTransform() const; bool IsJumpAllowed() const; void SetJumpAllowed(bool bAllowed); void SetUpdateNavAgentWithOwnersCollisions(bool bUpdateWithOwner);
	bool ShouldUpdateNavAgentWithOwnersCollision() const; virtual void StopMovementImmediately() override; virtual void Serialize(FArchive& Ar) override; virtual bool CanStartPathFollowing() const override; virtual bool CanStopPathFollowing() const override; virtual FVector GetFeetLocation() const override; virtual FBasedPosition GetFeetLocationBased() const override; virtual FVector GetForwardVector() const override;
	virtual FVector GetLocation() const override; virtual float GetMaxSpeedForNavMovement() const override; virtual UObject* GetOwnerAsObject() const override; virtual void GetSimpleCollisionCylinder(float& CollisionRadius, float& CollisionHalfHeight) const override; virtual FVector GetSimpleCollisionCylinderExtent() const override; virtual TObjectPtr<UObject> GetUpdatedObject() const override;
	UFUNCTION() virtual FVector GetVelocityForNavMovement() const override; UFUNCTION() virtual bool IsCrouching() const override; UFUNCTION() virtual bool IsFalling() const override; UFUNCTION() virtual bool IsFlying() const override; UFUNCTION() virtual bool IsMovingOnGround() const override; UFUNCTION() virtual bool IsSwimming() const override;
	virtual void RequestDirectMove(const FVector& MoveVelocity, bool bForceMaxSpeed) override; virtual void RequestPathMove(const FVector& MoveInput) override; virtual void ResetMoveState() override; virtual void SetPathFollowingAgent(IPathFollowingAgentInterface* InPathFollowingAgent) override; virtual void UpdateNavAgent(const UObject& ObjectToUpdateFrom) override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
