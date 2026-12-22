#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Class.h"
#include "Engine/NetSerialization.h"
#include "Animation/AnimationAsset.h"
class ACharacter; class FArchive; class FReferenceCollector; class UCharacterMovementComponent; class UCurveFloat; class UCurveVector; class UPackageMap;
enum class ERootMotionAccumulateMode : uint8 { Override = 0, Additive = 1 };
enum class ERootMotionSourceStatusFlags : uint8 { Prepared = 0x01, Finished = 0x02, MarkedForRemoval = 0x04 };
enum class ERootMotionSourceSettingsFlags : uint8 { UseSensitiveLiftoffCheck = 0x01, DisablePartialEndTick = 0x02, IgnoreZAccumulate = 0x04 };
enum class ERootMotionFinishVelocityMode : uint8 { MaintainLastRootMotionVelocity = 0, SetVelocity, ClampVelocity };
struct FRootMotionSourceStatus { UE_STUB_STRUCT(FRootMotionSourceStatus) UPROPERTY() uint8 Flags; FRootMotionSourceStatus(); void Clear(); void SetFlag(ERootMotionSourceStatusFlags Flag); void UnSetFlag(ERootMotionSourceStatusFlags Flag); bool HasFlag(ERootMotionSourceStatusFlags Flag) const; };
struct FRootMotionSourceSettings { UE_STUB_STRUCT(FRootMotionSourceSettings) UPROPERTY() uint8 Flags; FRootMotionSourceSettings(); void Clear(); void SetFlag(ERootMotionSourceSettingsFlags Flag); void UnSetFlag(ERootMotionSourceSettingsFlags Flag); bool HasFlag(ERootMotionSourceSettingsFlags Flag) const; };
struct FRootMotionFinishVelocitySettings { UE_STUB_STRUCT(FRootMotionFinishVelocitySettings) UPROPERTY() ERootMotionFinishVelocityMode Mode; UPROPERTY() FVector SetVelocity; UPROPERTY() float ClampVelocity; FRootMotionFinishVelocitySettings(); };
struct FRootMotionSource
{
	UE_STUB_STRUCT(FRootMotionSource) FRootMotionSource(); virtual ~FRootMotionSource();
	ERootMotionAccumulateMode AccumulateMode; bool bInLocalSpace; bool bNeedsSimulatedCatchup; bool bSimulatedNeedsSmoothing; float CurrentTime; float Duration; UPROPERTY() FRootMotionFinishVelocitySettings FinishVelocityParams; FName InstanceName; uint16 LocalID; UPROPERTY() float PreviousTime; uint16 Priority; UPROPERTY() FRootMotionMovementParams RootMotionParams; UPROPERTY() FRootMotionSourceSettings Settings;
	UPROPERTY() float StartTime; FRootMotionSourceStatus Status;
public:
	virtual void AddReferencedObjects(FReferenceCollector& Collector); virtual void CheckTimeOut(); virtual FRootMotionSource* Clone(); float GetDuration() const; virtual UScriptStruct* GetScriptStruct() const; float GetStartTime() const; float GetTime() const; virtual bool IsActive() const; bool IsStartTimeValid() const; virtual bool IsTimeOutEnabled() const; virtual bool Matches(const FRootMotionSource* Other) const;
	virtual bool MatchesAndHasSameState(const FRootMotionSource* Other) const; virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess); virtual void PrepareRootMotion(float SimulationTime, float MovementTickTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent); virtual void SetTime(float NewTime); virtual FString ToSimpleString();
	virtual bool UpdateStateFrom(const FRootMotionSource* SourceToTakeStateFrom, bool bMarkForSimulatedCatchup);
};
struct FRootMotionSourceGroup
{
	UE_STUB_STRUCT(FRootMotionSourceGroup) FRootMotionSourceGroup(); bool operator==(const FRootMotionSourceGroup& Other) const; bool operator!=(const FRootMotionSourceGroup& Other) const;
	uint8 bHasAdditiveSources:1; uint8 bHasOverrideSources:1; uint8 bHasOverrideSourcesWithIgnoreZAccumulate:1; uint8 bIsAdditiveVelocityApplied:1; FRootMotionSourceSettings LastAccumulatedSettings; FVector_NetQuantize10 LastPreAdditiveVelocity; TArray<TSharedPtr<FRootMotionSource>> PendingAddRootMotionSources; TArray<TSharedPtr<FRootMotionSource>> RootMotionSources;
public:
	static void NetSerializeRMSArray(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess, TArray<TSharedPtr<FRootMotionSource>>& RootMotionSourceArray, uint8 MaxNumRootMotionSourcesToSerialize); void AccumulateAdditiveRootMotionVelocity(float DeltaTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent, FVector& InOutVelocity) const;
	void AccumulateOverrideRootMotionVelocity(float DeltaTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent, FVector& InOutVelocity) const; void AddStructReferencedObjects(FReferenceCollector& Collector) const; uint16 ApplyRootMotionSource(TSharedPtr<FRootMotionSource> SourcePtr); void ApplyTimeStampReset(float DeltaTime);
	void CleanUpInvalidRootMotion(float DeltaTime, const ACharacter& Character, UCharacterMovementComponent& MoveComponent); void Clear(); void CullInvalidSources(); bool GetOverrideRootMotionRotation(float DeltaTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent, FQuat& OutRotation) const; TSharedPtr<FRootMotionSource> GetRootMotionSource(FName InstanceName);
	TSharedPtr<FRootMotionSource> GetRootMotionSourceByID(uint16 RootMotionSourceID); bool HasActiveRootMotionSources() const; bool HasAdditiveVelocity() const; bool HasOverrideVelocity() const; bool HasOverrideVelocityWithIgnoreZAccumulate() const; bool HasRootMotionToApply() const; bool HasVelocity() const; bool NeedsSimulatedSmoothing() const;
	bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess, uint8 MaxNumRootMotionSourcesToSerialize = MAX_uint8); void PrepareRootMotion(float DeltaTime, const ACharacter& Character, const UCharacterMovementComponent& InMoveComponent, bool bForcePrepareAll = false); void RemoveRootMotionSource(FName InstanceName); void RemoveRootMotionSourceByID(uint16 RootMotionSourceID);
	void SetPendingRootMotionSourceMinStartTimes(float NewStartTime); void UpdateStateFrom(const FRootMotionSourceGroup& GroupToTakeStateFrom, bool bMarkForSimulatedCatchup = false);
protected:
	void AccumulateRootMotionVelocity(ERootMotionAccumulateMode RootMotionType, float DeltaTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent, FVector& InOutVelocity) const; void AccumulateRootMotionVelocityFromSource(const FRootMotionSource& RootMotionSource, float DeltaTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent, FVector& InOutVelocity) const;
};
