#pragma once
#include "Engine/ActorInstanceHandle.h"
#include "Engine/NetSerialization.h"
#include "UObject/WeakObjectPtr.h"
class AActor; class UPhysicalMaterial; class UPrimitiveComponent; namespace Chaos { class FPhysicsObject; using FPhysicsObjectHandle = FPhysicsObject*; }
struct FHitResult
{
	UE_STUB_STRUCT(FHitResult)
	UPROPERTY() int32 FaceIndex; UPROPERTY() float Time; UPROPERTY() float Distance; UPROPERTY() FVector_NetQuantize Location; UPROPERTY() FVector_NetQuantize ImpactPoint; UPROPERTY() FVector_NetQuantizeNormal Normal; UPROPERTY() FVector_NetQuantizeNormal ImpactNormal; UPROPERTY() FVector_NetQuantize TraceStart; UPROPERTY() FVector_NetQuantize TraceEnd; UPROPERTY() float PenetrationDepth; UPROPERTY() int32 MyItem; UPROPERTY() int32 Item; UPROPERTY() uint8 ElementIndex; UPROPERTY() uint8 bBlockingHit:1; UPROPERTY() uint8 bStartPenetrating:1;
	UPROPERTY() TWeakObjectPtr<UPhysicalMaterial> PhysMaterial; UPROPERTY() FActorInstanceHandle HitObjectHandle; UPROPERTY() TWeakObjectPtr<UPrimitiveComponent> Component; Chaos::FPhysicsObjectHandle PhysicsObject; TWeakObjectPtr<UObject> PhysicsObjectOwner; UPROPERTY() FName BoneName; UPROPERTY() FName MyBoneName;
	FHitResult(); explicit FHitResult(float InTime); explicit FHitResult(EForceInit InInit); explicit FHitResult(ENoInit NoInit); explicit FHitResult(FVector Start, FVector End); FHitResult(class AActor* InActor, class UPrimitiveComponent* InComponent, FVector const& HitLoc, FVector const& HitNorm);
	void Init(); void Init(FVector Start, FVector End); void Reset(float InTime = 1.f, bool bPreserveTraceData = true); FActorInstanceHandle GetHitObjectHandle() const; bool HasValidHitObjectHandle() const; AActor* GetActor() const; UPrimitiveComponent* GetComponent() const; bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); bool IsValidBlockingHit() const; FString ToString() const;
	static FHitResult* GetFirstBlockingHit(TArray<FHitResult>& InHits); static int32 GetNumBlockingHits(const TArray<FHitResult>& InHits); static int32 GetNumOverlapHits(const TArray<FHitResult>& InHits); static FHitResult GetReversedHit(const FHitResult& Hit);
};
