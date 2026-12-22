#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Kismet/KismetSystemLibrary.h"
class AActor;
namespace ESuggestProjVelocityTraceOption { enum Type : int { DoNotTrace, TraceFullPath, OnlyTraceWhileAscending }; }
struct FPredictProjectilePathPointData { UE_STUB_STRUCT(FPredictProjectilePathPointData) UPROPERTY() FVector Location; UPROPERTY() FVector Velocity; UPROPERTY() float Time; FPredictProjectilePathPointData(); FPredictProjectilePathPointData(FVector InLocation, FVector InVelocity, float InTime); void Set(FVector InLocation, FVector InVelocity, float InTime); void Reset(); };
struct FPredictProjectilePathParams
{
	UE_STUB_STRUCT(FPredictProjectilePathParams)
	UPROPERTY() FVector StartLocation; UPROPERTY() FVector LaunchVelocity; UPROPERTY() bool bTraceWithCollision; UPROPERTY() float ProjectileRadius; UPROPERTY() float MaxSimTime; UPROPERTY() bool bTraceWithChannel; UPROPERTY() TEnumAsByte<ECollisionChannel> TraceChannel; UPROPERTY() TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes; UPROPERTY() TArray<TObjectPtr<AActor>> ActorsToIgnore; UPROPERTY() float SimFrequency; UPROPERTY() float OverrideGravityZ; UPROPERTY() TEnumAsByte<EDrawDebugTrace::Type> DrawDebugType; UPROPERTY() float DrawDebugTime; UPROPERTY() bool bTraceComplex;
	FPredictProjectilePathParams(); FPredictProjectilePathParams(float InProjectileRadius, FVector InStartLocation, FVector InLaunchVelocity, float InMaxSimTime); FPredictProjectilePathParams(float InProjectileRadius, FVector InStartLocation, FVector InLaunchVelocity, float InMaxSimTime, ECollisionChannel InTraceChannel, AActor* ActorToIgnore = nullptr); FPredictProjectilePathParams(float InProjectileRadius, FVector InStartLocation, FVector InLaunchVelocity, float InMaxSimTime, EObjectTypeQuery ObjectType, AActor* ActorToIgnore = nullptr);
};
struct FPredictProjectilePathResult { UE_STUB_STRUCT(FPredictProjectilePathResult) UPROPERTY() TArray<FPredictProjectilePathPointData> PathData; UPROPERTY() FPredictProjectilePathPointData LastTraceDestination; UPROPERTY() FHitResult HitResult; void AddPoint(FVector Location, FVector Velocity, float Time); void Reset(int32 ReserveSize = 0); };
