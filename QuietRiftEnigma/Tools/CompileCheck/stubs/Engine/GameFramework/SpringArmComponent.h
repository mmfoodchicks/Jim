#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "Components/SceneComponent.h"
class USpringArmComponent : public USceneComponent
{
	UE_STUB_CLASS(USpringArmComponent, USceneComponent) USpringArmComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); static const FName SocketName;
	UPROPERTY() uint32 bClampToMaxPhysicsDeltaTime:1; UPROPERTY() uint32 bDoCollisionTest:1; UPROPERTY() uint32 bDrawDebugLagMarkers:1; UPROPERTY() uint32 bEnableCameraLag:1; UPROPERTY() uint32 bEnableCameraRotationLag:1; UPROPERTY() uint32 bInheritPitch:1; UPROPERTY() uint32 bInheritRoll:1; UPROPERTY() uint32 bInheritYaw:1; bool bIsCameraFixed; UPROPERTY() uint32 bUseCameraLagSubstepping:1;
	UPROPERTY() uint32 bUsePawnControlRotation:1; UPROPERTY() float CameraLagMaxDistance; UPROPERTY() float CameraLagMaxTimeStep; UPROPERTY() float CameraLagSpeed; UPROPERTY() float CameraRotationLagSpeed; FVector PreviousArmOrigin; FVector PreviousDesiredLoc; FRotator PreviousDesiredRot; UPROPERTY() TEnumAsByte<ECollisionChannel> ProbeChannel; UPROPERTY() float ProbeSize; UPROPERTY() FVector SocketOffset;
	UPROPERTY() float TargetArmLength; UPROPERTY() FVector TargetOffset; FVector UnfixedCameraPosition;
protected:
	FVector RelativeSocketLocation; FQuat RelativeSocketRotation;
public:
	virtual FRotator GetDesiredRotation() const; UFUNCTION() FRotator GetTargetRotation() const; UFUNCTION() FVector GetUnfixedCameraPosition() const; UFUNCTION() bool IsCollisionFixApplied() const; virtual FTransform GetSocketTransform(FName InSocketName, ERelativeTransformSpace TransformSpace = RTS_World) const override; virtual bool HasAnySockets() const override;
	virtual void QuerySupportedSockets(TArray<FComponentSocketDescription>& OutSockets) const override; virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) override; virtual void OnRegister() override; virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; virtual void PostLoad() override;
protected:
	virtual FVector BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, bool bHitSomething, float DeltaTime); virtual void UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime);
};
