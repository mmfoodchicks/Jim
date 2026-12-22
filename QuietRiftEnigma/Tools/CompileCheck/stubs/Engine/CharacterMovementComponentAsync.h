#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "GameFramework/RootMotionSource.h"
class UCharacterMovementComponent; class ACharacter; class FCharacterMovementComponentAsyncCallback; struct FCharacterMovementComponentAsyncInput; struct FCharacterMovementComponentAsyncOutput; struct FCharacterAsyncInput; struct FCharacterAsyncOutput;
struct FRootMotionAsyncData { FRootMotionAsyncData(); void Clear(); bool bHasAnimRootMotion; bool bHasOverrideRootMotion; bool bHasOverrideWithIgnoreZAccumulate; bool bHasAdditiveRootMotion; bool bUseSensitiveLiftoff; float TimeAccumulated; FTransform AnimTransform; FVector OverrideVelocity; FVector AdditiveVelocity; FQuat OverrideRotation; };
struct FFindFloorResult { UE_STUB_STRUCT(FFindFloorResult) UPROPERTY() uint32 bBlockingHit:1; UPROPERTY() uint32 bWalkableFloor:1; UPROPERTY() uint32 bLineTrace:1; UPROPERTY() float FloorDist; UPROPERTY() float LineDist; UPROPERTY() FHitResult HitResult; FFindFloorResult(); bool IsWalkableFloor() const; void Clear(); float GetDistanceToFloor() const; void SetFromSweep(const FHitResult& InHit, const float InSweepFloorDist, const bool bIsWalkableFloor); void SetFromLineTrace(const FHitResult& InHit, const float InSweepFloorDist, const float InLineDist, const bool bIsWalkableFloor); };
struct FStepDownResult { uint32 bComputedFloor:1; FFindFloorResult FloorResult; FStepDownResult(); };
enum EShrinkCapsuleExtent : int { SHRINK_None, SHRINK_RadiusCustom, SHRINK_HeightCustom, SHRINK_AllCustom };
