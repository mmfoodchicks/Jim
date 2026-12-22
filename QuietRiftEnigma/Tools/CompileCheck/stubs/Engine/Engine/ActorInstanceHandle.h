#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtr.h"
class AActor; class ULevel; class UPrimitiveComponent; class USceneComponent; struct FActorInstanceManagerInterface;
struct FActorInstanceHandle
{
	UE_STUB_STRUCT(FActorInstanceHandle)
	FActorInstanceHandle(); FActorInstanceHandle(AActor* InActor); FActorInstanceHandle(const UPrimitiveComponent* RelevantComponent, int32 CollisionInstanceIndex); FActorInstanceHandle(AActor* InActor, const UPrimitiveComponent* RelevantComponent, int32 CollisionInstanceIndex); FActorInstanceHandle(const FActorInstanceHandle& Other);
	static FActorInstanceHandle MakeActorHandleToResolve(const TWeakObjectPtr<UPrimitiveComponent>& WeakComponent, int32 CollisionInstanceIndex); static FActorInstanceHandle MakeDehydratedActorHandle(UObject& Manager, int32 InInstanceIndex);
	bool IsValid() const; bool DoesRepresentClass(const UClass* OtherClass) const; bool DoesRepresent_Stub() const; UClass* GetRepresentedClass() const; ULevel* GetLevel() const; FVector GetLocation() const; FRotator GetRotation() const; FTransform GetTransform() const; FName GetFName() const; FString GetName() const; AActor* GetManagingActor() const; USceneComponent* GetRootComponent() const; AActor* FetchActor() const; template<typename T> T* FetchActor() const; int32 GetInstanceIndex() const; AActor* GetCachedActor() const; void SetCachedActor(AActor* InActor) const; bool IsUnresolvedDehydratedActor() const;
	FActorInstanceHandle& operator=(const FActorInstanceHandle& Other); FActorInstanceHandle& operator=(FActorInstanceHandle&& Other); FActorInstanceHandle& operator=(AActor* OtherActor); bool operator==(const FActorInstanceHandle& Other) const; bool operator!=(const FActorInstanceHandle& Other) const; bool operator==(const AActor* OtherActor) const; bool operator!=(const AActor* OtherActor) const; explicit operator bool() const; friend uint32 GetTypeHash(const FActorInstanceHandle& Handle); friend FArchive& operator<<(FArchive& Ar, FActorInstanceHandle& Handle);
private:
	mutable TWeakObjectPtr<UObject> ReferenceObject; int32 InstanceIndex;
};
