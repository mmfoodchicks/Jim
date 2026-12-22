#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/NetSerialization.h"
class AActor; class UActorComponent; class USceneComponent; struct FRigidBodyState;
enum class EVectorQuantization : uint8 { RoundWholeNumber, RoundOneDecimal, RoundTwoDecimals };
enum class ERotatorQuantization : uint8 { ByteComponents, ShortComponents };
struct FRepMovement
{
	UE_STUB_STRUCT(FRepMovement)
	UPROPERTY() FVector LinearVelocity; UPROPERTY() FVector AngularVelocity; UPROPERTY() FVector Location; UPROPERTY() FRotator Rotation; UPROPERTY() FVector Acceleration; UPROPERTY() uint8 bSimulatedPhysicSleep:1; UPROPERTY() uint8 bRepPhysics:1; UPROPERTY() uint8 bRepAcceleration:1; UPROPERTY() int32 ServerFrame; UPROPERTY() int32 ServerPhysicsHandle; UPROPERTY() EVectorQuantization LocationQuantizationLevel; UPROPERTY() EVectorQuantization VelocityQuantizationLevel; UPROPERTY() ERotatorQuantization RotationQuantizationLevel;
	FRepMovement(); bool SerializeQuantizedVector(FArchive& Ar, FVector& Vector, EVectorQuantization QuantizationLevel); bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); void FillFrom(const struct FRigidBodyState& RBState, const AActor* const Actor = nullptr, int32 InServerFrame = 0); void CopyTo(struct FRigidBodyState& RBState, const AActor* const Actor = nullptr) const; bool operator==(const FRepMovement& Other) const; bool operator!=(const FRepMovement& Other) const;
	static FVector RebaseOntoZeroOrigin(const FVector& Location, const FIntVector& LocalOrigin); static FVector RebaseOntoLocalOrigin(const FVector& Location, const FIntVector& LocalOrigin); static FVector RebaseOntoZeroOrigin(const FVector& Location, const AActor* const WorldContextActor); static FVector RebaseOntoLocalOrigin(const FVector& Location, const AActor* const WorldContextActor);
};
struct FRepAttachment { UE_STUB_STRUCT(FRepAttachment) UPROPERTY() TObjectPtr<class AActor> AttachParent; UPROPERTY() FVector_NetQuantize100 LocationOffset; UPROPERTY() FVector_NetQuantize100 RelativeScale3D; UPROPERTY() FRotator RotationOffset; UPROPERTY() FName AttachSocket; UPROPERTY() TObjectPtr<class USceneComponent> AttachComponent; FRepAttachment(); };
