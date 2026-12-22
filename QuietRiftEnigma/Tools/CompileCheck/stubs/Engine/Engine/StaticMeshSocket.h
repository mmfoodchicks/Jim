#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class AActor; class UStaticMeshComponent;
class UStaticMeshSocket : public UObject
{
	UE_STUB_CLASS(UStaticMeshSocket, UObject)
	UStaticMeshSocket(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	DECLARE_EVENT_TwoParams(UStaticMeshSocket, FSocketChangedEvent, const class UStaticMeshSocket*, const struct FPropertyChangedEvent&);
	UPROPERTY() bool bSocketCreatedAtImport; UPROPERTY() TObjectPtr<class UStaticMesh> PreviewStaticMesh; UPROPERTY() FVector RelativeLocation; UPROPERTY() FRotator RelativeRotation; UPROPERTY() FVector RelativeScale;
	UPROPERTY() FName SocketName; UPROPERTY() FString Tag;
	bool AttachActor(AActor* Actor, UStaticMeshComponent* MeshComp) const; bool GetSocketMatrix(FMatrix& OutMatrix, UStaticMeshComponent const* MeshComp) const;
	bool GetSocketTransform(FTransform& OutTransform, UStaticMeshComponent const* MeshComp) const;
};
