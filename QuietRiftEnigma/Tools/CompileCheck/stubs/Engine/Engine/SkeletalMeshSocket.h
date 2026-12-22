#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class AActor; class USkeletalMesh; class USkeletalMeshComponent;
class USkeletalMeshSocket : public UObject
{
	UE_STUB_CLASS(USkeletalMeshSocket, UObject)
	USkeletalMeshSocket(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	DECLARE_EVENT_TwoParams(USkeletalMeshSocket, FSocketChangedEvent, const class USkeletalMeshSocket*, const struct FPropertyChangedEvent&);
	UPROPERTY() bool bForceAlwaysAnimated; UPROPERTY() FName BoneName; UPROPERTY() FVector RelativeLocation; UPROPERTY() FRotator RelativeRotation; UPROPERTY() FVector RelativeScale; UPROPERTY() FName SocketName;
	bool AttachActor(AActor* Actor, USkeletalMeshComponent* SkelComp) const; void CopyFrom(const USkeletalMeshSocket* OtherSocket); UFUNCTION() FTransform GetSocketLocalTransform() const;
	UFUNCTION() FVector GetSocketLocation(const USkeletalMeshComponent* SkelComp) const; bool GetSocketMatrix(FMatrix& OutMatrix, const USkeletalMeshComponent* SkelComp) const;
	bool GetSocketMatrixWithOffset(FMatrix& OutMatrix, USkeletalMeshComponent* SkelComp, const FVector& InOffset, const FRotator& InRotation) const;
	bool GetSocketPositionWithOffset(FVector& OutPosition, USkeletalMeshComponent* SkelComp, const FVector& InOffset, const FRotator& InRotation) const; FTransform GetSocketTransform(const USkeletalMeshComponent* SkelComp) const;
	UFUNCTION() void InitializeSocketFromLocation(const USkeletalMeshComponent* SkelComp, FVector WorldLocation, FVector WorldNormal); FSocketChangedEvent& OnPropertyChanged();
	UFUNCTION() void SetSocketLocalTransform(FTransform InTransform); UFUNCTION() void SetSocketParent(USkeletalMesh* InSkeletalMesh, FName InBoneName);
protected:
	FSocketChangedEvent ChangedEvent;
};
