#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "PerPlatformProperties.h"
#include "Engine/EngineBaseTypes.h"
// forward declarations: found by compiling alone
class UParticleEmitter; class UParticleSystemComponent; class UParticleSystem; class UInterpCurveEdSetup;
class UFXSystemAsset : public UObject
{
	UE_STUB_CLASS(UFXSystemAsset, UObject)
	UFXSystemAsset(); UFXSystemAsset(const FObjectInitializer& ObjectInitializer);
	UPROPERTY() uint32 MaxPoolSize; UPROPERTY() uint32 PoolPrimeSize;
	const FGraphEventRef& GetPrecachePSOsEvent() const; const bool HasLaunchedPSOPrecaching() const;
};
class UParticleSystem : public UFXSystemAsset
{
	UE_STUB_CLASS(UParticleSystem, UFXSystemAsset)
	UParticleSystem(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FColor BackgroundColor; UPROPERTY() uint8 bAllowManagedTicking:1; UPROPERTY() uint8 bAutoDeactivate:1; UPROPERTY() uint8 bHasPhysics:1; UPROPERTY() uint8 bOrientZAxisTowardCamera:1;
	UPROPERTY() uint8 bRegenerateLODDuplicate:1; UPROPERTY() uint8 bShouldResetPeakCounts:1; UPROPERTY() uint8 bUseDelayRange:1; UPROPERTY() uint8 bUseFixedRelativeBoundingBox:1; UPROPERTY() uint8 bUseRealtimeThumbnail:1;
	UPROPERTY() TObjectPtr<UInterpCurveEdSetup> CurveEdSetup; UPROPERTY() FBox CustomOcclusionBounds; UPROPERTY() float Delay; UPROPERTY() float DelayLow; UPROPERTY() int32 EditorLODSetting;
	UPROPERTY() TArray<TObjectPtr<UParticleEmitter>> Emitters; UPROPERTY() FBox FixedRelativeBoundingBox; UPROPERTY() FString FloorMesh; UPROPERTY() FVector FloorPosition; UPROPERTY() FRotator FloorRotation;
	UPROPERTY() float FloorScale; UPROPERTY() FVector FloorScale3D; UPROPERTY() float InsignificanceDelay; UPROPERTY() float LODDistanceCheckTime; UPROPERTY() TArray<float> LODDistances; UPROPERTY() FVector MacroUVPosition;
	UPROPERTY() float MacroUVRadius; UPROPERTY() uint32 MinTimeBetweenTicks; UPROPERTY() TObjectPtr<UParticleSystemComponent> PreviewComponent; UPROPERTY() float SecondsBeforeInactive; UPROPERTY() FRotator ThumbnailAngle;
	UPROPERTY() float ThumbnailDistance; UPROPERTY() TObjectPtr<class UTexture2D> ThumbnailImage; UPROPERTY() uint8 ThumbnailImageOutOfDate:1; UPROPERTY() float ThumbnailWarmup; UPROPERTY() float UpdateTime_Delta;
	UPROPERTY() float UpdateTime_FPS; UPROPERTY() float WarmupTickRate; UPROPERTY() float WarmupTime;
	bool AllowManagedTicking() const; void BuildEmitters(); virtual bool CalculateMaxActiveParticleCounts(); bool CanBePooled() const; bool CanTickInAnyThread(); void ComputeCanTickInAnyThread();
	UFUNCTION() bool ContainsEmitterType(UClass* TypeData); bool DoesAnyEmitterHaveMotionBlur(int32 LODLevelIndex) const; virtual float GetLODDistance(int32 LODLevelIndex); virtual int32 GetLODLevelCount();
	void GetParametersUtilized(TArray<TArray<FString>>& ParticleSysParamList, TArray<TArray<FString>>& ParticleParameterList); bool HasGPUEmitter() const; bool IsImmortal() const; bool IsLooping() const; void PrecachePSOs();
	bool RemoveAllDuplicateModules(bool bInMarkForCooker, TMap<UObject*, bool>* OutRemovedModules); void SetDelay(float InDelay); virtual bool SetLODDistance(int32 LODLevelIndex, float InDistance); void SetupLODValidity();
	void SetupSoloing(); bool ShouldManageSignificance() const; bool ToggleSoloing(UParticleEmitter* InEmitter); bool TurnOffSoloing(); void UpdateAllModuleLists(); bool UsesCPUCollision() const; bool WillBecomeZombie() const;
protected:
	uint8 bAnyEmitterLoopsForever:1; uint8 bIsElligibleForAsyncTick:1; uint8 bIsElligibleForAsyncTickComputed:1; uint8 bIsImmortal:1; uint8 bShouldManageSignificance:1; uint8 bWillBecomeZombie:1;
};
