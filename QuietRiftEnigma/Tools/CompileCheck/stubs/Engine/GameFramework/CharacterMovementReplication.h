#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/CoreNet.h"
#include "Containers/BitArray.h"
#include "Engine/EngineTypes.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/RootMotionSource.h"
class UPrimitiveComponent; class UCharacterMovementComponent; class UPackageMap; class FSavedMove_Character;
struct FCharacterNetworkMoveData
{
	enum class ENetworkMoveType { NewMove, PendingMove, OldMove }; FCharacterNetworkMoveData(); virtual ~FCharacterNetworkMoveData(); virtual void ClientFillNetworkMoveData(const FSavedMove_Character& ClientMove, ENetworkMoveType MoveType); virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap, ENetworkMoveType MoveType);
	ENetworkMoveType NetworkMoveType; float TimeStamp; FVector_NetQuantize10 Acceleration; FVector_NetQuantize100 Location; FRotator ControlRotation; uint8 CompressedMoveFlags; UPrimitiveComponent* MovementBase; FName MovementBaseBoneName; uint8 MovementMode;
};
struct FCharacterNetworkMoveDataContainer { FCharacterNetworkMoveDataContainer(); virtual ~FCharacterNetworkMoveDataContainer(); virtual void ClientFillNetworkMoveData(const FSavedMove_Character* ClientNewMove, const FSavedMove_Character* ClientPendingMove, const FSavedMove_Character* ClientOldMove); virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap); FCharacterNetworkMoveData* GetNewMoveData() const; FCharacterNetworkMoveData* GetPendingMoveData() const; FCharacterNetworkMoveData* GetOldMoveData() const; bool bHasPendingMove; bool bIsDualHybridRootMotionMove; bool bHasOldMove; bool bDisableCombinedScopedMove; protected: FCharacterNetworkMoveData* NewMoveData; FCharacterNetworkMoveData* PendingMoveData; FCharacterNetworkMoveData* OldMoveData; private: FCharacterNetworkMoveData BaseDefaultMoveData[3]; };
struct FClientAdjustment { FClientAdjustment(); float TimeStamp; float DeltaTime; FVector NewLoc; FVector NewVel; FRotator NewRot; FVector GravityDirection; UPrimitiveComponent* NewBase; FName NewBaseBoneName; bool bAckGoodMove; bool bBaseRelativePosition; bool bBaseRelativeVelocity; uint8 MovementMode; };
struct FCharacterMoveResponseDataContainer { FCharacterMoveResponseDataContainer(); virtual ~FCharacterMoveResponseDataContainer(); virtual void ServerFillResponseData(const UCharacterMovementComponent& CharacterMovement, const FClientAdjustment& PendingAdjustment); virtual bool Serialize(UCharacterMovementComponent& CharacterMovement, FArchive& Ar, UPackageMap* PackageMap); bool IsGoodMove() const; bool IsCorrection() const; bool bHasBase; bool bHasRotation; bool bRootMotionMontageCorrection; bool bRootMotionSourceCorrection; FClientAdjustment ClientAdjustment; FRootMotionSourceGroup* RootMotionSourceCorrection; float RootMotionTrackPosition; FVector_NetQuantizeNormal RootMotionRotation; };
struct FCharacterNetworkSerializationPackedBits { UE_STUB_STRUCT(FCharacterNetworkSerializationPackedBits) FCharacterNetworkSerializationPackedBits(); bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess); UPackageMap* GetPackageMap() const; TBitArray<> DataBits; private: TWeakObjectPtr<UPackageMap> SavedPackageMap; };
struct FCharacterServerMovePackedBits : public FCharacterNetworkSerializationPackedBits { UE_STUB_STRUCT(FCharacterServerMovePackedBits) FCharacterServerMovePackedBits(); };
struct FCharacterMoveResponsePackedBits : public FCharacterNetworkSerializationPackedBits { UE_STUB_STRUCT(FCharacterMoveResponsePackedBits) FCharacterMoveResponsePackedBits(); };
