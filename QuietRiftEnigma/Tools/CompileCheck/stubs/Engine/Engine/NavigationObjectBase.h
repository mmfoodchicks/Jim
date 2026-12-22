#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Actor.h"
#include "AI/Navigation/NavigationTypes.h"
#include "AI/Navigation/NavAgentInterface.h"
class APhysicsVolume; class UBillboardComponent; class UCapsuleComponent;
class ANavigationObjectBase : public AActor, public INavAgentInterface
{
	UE_STUB_CLASS(ANavigationObjectBase, AActor) ANavigationObjectBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	uint32 bIsPIEPlayerStart:1;
private:
	TObjectPtr<UBillboardComponent> BadSprite; TObjectPtr<UCapsuleComponent> CapsuleComponent; TObjectPtr<UBillboardComponent> GoodSprite;
public:
	virtual void FindBase(); UBillboardComponent* GetBadSprite() const; UCapsuleComponent* GetCapsuleComponent() const; UBillboardComponent* GetGoodSprite() const; APhysicsVolume* GetNavPhysicsVolume(); virtual bool ShouldBeBased(); virtual void Validate(); virtual void GetSimpleCollisionCylinder(float& CollisionRadius, float& CollisionHalfHeight) const override;
	virtual void GetMoveGoalReachTest(const AActor* MovingActor, const FVector& MoveOffset, FVector& GoalOffset, float& GoalRadius, float& GoalHalfHeight) const override; virtual FVector GetNavAgentLocation() const override;
#if WITH_EDITOR
	virtual void PostEditMove(bool bFinished) override; virtual void PostEditUndo() override;
#endif
};
