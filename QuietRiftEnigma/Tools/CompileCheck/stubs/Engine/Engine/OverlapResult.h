#pragma once
#include "Engine/ActorInstanceHandle.h"
#include "UObject/WeakObjectPtr.h"
class UPrimitiveComponent; namespace Chaos { class FPhysicsObject; using FPhysicsObjectHandle = FPhysicsObject*; }
struct FOverlapResult
{
	UE_STUB_STRUCT(FOverlapResult)
	UPROPERTY() FActorInstanceHandle OverlapObjectHandle; UPROPERTY() TWeakObjectPtr<class UPrimitiveComponent> Component; Chaos::FPhysicsObjectHandle PhysicsObject; TWeakObjectPtr<UObject> PhysicsObjectOwner; int32 ItemIndex; UPROPERTY() uint32 bBlockingHit:1;
	FOverlapResult(); class AActor* GetActor() const; class UPrimitiveComponent* GetComponent() const; int32 GetItemIndex() const; void SetItemIndex(const int32 InItemIndex); int32 GetItemIndexInternal() const;
};
