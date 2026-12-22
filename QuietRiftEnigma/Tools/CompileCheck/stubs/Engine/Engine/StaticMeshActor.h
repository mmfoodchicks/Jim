#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "GameFramework/Actor.h"
#include "Engine/EngineTypes.h"
class UStaticMeshComponent;
class AStaticMeshActor : public AActor
{
	UE_STUB_CLASS(AStaticMeshActor, AActor)
	AStaticMeshActor(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	static FName StaticMeshComponentName; UPROPERTY() bool bStaticMeshReplicateMovement; UPROPERTY() EPhysicsReplicationMode StaticMeshPhysicsReplicationMode;
	UStaticMeshComponent* GetStaticMeshComponent() const; UFUNCTION() void SetMobility(EComponentMobility::Type InMobility); virtual void CheckForErrors(); virtual bool GetReferencedContentObjects(TArray<UObject*>& Objects) const;
protected:
	virtual void BeginPlay();
private:
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> StaticMeshComponent;
};
