#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/UObjectGlobals.h"
#include "GameFramework/NavMovementComponent.h"
class AController; class APawn;
enum class EPhysicsStateAction : uint8 { AddForce, AddTorque, AddForceAtPosition, AddLinearVelocity, AddAngularVelocity, AddVelocityAtPosition, AddLinearImpulse, AddAngularImpulse, AddImpulseAtPosition, AddAcceleration, NumActions };
class UPawnMovementComponent : public UNavMovementComponent
{
	UE_STUB_CLASS(UPawnMovementComponent, UNavMovementComponent) UPawnMovementComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
protected:
	UPROPERTY() TObjectPtr<class APawn> PawnOwner;
public:
	UFUNCTION() virtual void AddInputVector(FVector WorldVector, bool bForce = false); void ApplyAsyncPhysicsStateAction(const UPrimitiveComponent* ActionComponent, const FName& BoneName, const EPhysicsStateAction ActionType, const FVector& ActionDatas, const FVector& ActionPosition = FVector::ZeroVector); UFUNCTION() virtual FVector ConsumeInputVector(); UFUNCTION() FVector GetLastInputVector() const;
	UFUNCTION() APawn* GetPawnOwner() const; UFUNCTION() FVector GetPendingInputVector() const; UFUNCTION() virtual bool IsMoveInputIgnored() const; virtual void NotifyBumpedPawn(APawn* BumpedPawn); virtual void OnTeleported() override; virtual void SetUpdatedComponent(USceneComponent* NewUpdatedComponent) override; virtual void Serialize(FArchive& Ar) override;
	virtual void RequestPathMove(const FVector& MoveInput) override;
protected:
	virtual AController* GetController() const; void MarkForClientCameraUpdate();
};
