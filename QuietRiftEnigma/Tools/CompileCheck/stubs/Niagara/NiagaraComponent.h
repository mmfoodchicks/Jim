#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "NiagaraCommon.h"
#include "Particles/ParticleSystemComponent.h"
class UStaticMesh; class USkeletalMesh;
class FNiagaraSystemInstance; class FNiagaraSystemInstanceController; class UNiagaraSystem; class UNiagaraComponent; class UNiagaraParameterCollection; class UNiagaraSimCache; class UNiagaraCullProxyComponent; class UNiagaraDataInterface; class UTexture; class UTextureRenderTarget; struct FNiagaraVariableBase; struct FNiagaraEmitterHandle;
using FNiagaraSystemInstanceControllerPtr = TSharedPtr<FNiagaraSystemInstanceController, ESPMode::ThreadSafe>; using FNiagaraSystemInstanceControllerConstPtr = TSharedPtr<const FNiagaraSystemInstanceController, ESPMode::ThreadSafe>;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNiagaraSystemFinished, class UNiagaraComponent*, PSystem);
class UNiagaraComponent : public UFXSystemComponent
{
	UE_STUB_CLASS(UNiagaraComponent, UFXSystemComponent)
	UNiagaraComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	DECLARE_MULTICAST_DELEGATE(FOnSystemInstanceChanged); DECLARE_MULTICAST_DELEGATE(FOnSynchronizedWithAssetParameters);
	UPROPERTY() EAttachmentRule AutoAttachLocationRule; UPROPERTY() TWeakObjectPtr<USceneComponent> AutoAttachParent; UPROPERTY() EAttachmentRule AutoAttachRotationRule; UPROPERTY() EAttachmentRule AutoAttachScaleRule;
	UPROPERTY() FName AutoAttachSocketName; UPROPERTY() uint32 bAutoAttachWeldSimulatedBodies:1; UPROPERTY() uint32 bAutoManageAttachment:1; uint32 bEnablePreviewLODDistance:1; UPROPERTY() uint32 bWaitForCompilationOnActivate:1;
	UPROPERTY() float MaxTimeBeforeForceUpdateTransform; UPROPERTY() FOnNiagaraSystemFinished OnSystemFinished; ENCPoolMethod PoolingMethod; float PreviewLODDistance; float PreviewMaxDistance;
	UPROPERTY() TOptional<int32> SimCacheDebugNumFramesToCapture;
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass);
	UFUNCTION() void AdvanceSimulation(int32 TickCount, float TickDeltaSeconds); UFUNCTION() void AdvanceSimulationByTime(float SimulateTime, float TickDeltaSeconds); void BeginUpdateContextReset();
	UFUNCTION() void ClearEmitterFixedBounds(FName EmitterName); UFUNCTION() void ClearSimCache(bool bResetSystem); UFUNCTION() void ClearSystemFixedBounds(); void DestroyInstance(); void DestroyInstanceNotComponent();
	void EndUpdateContextReset(); void EnsureOverrideParametersConsistent() const; UFUNCTION() ENiagaraAgeUpdateMode GetAgeUpdateMode() const; UFUNCTION() bool GetAllowScalability() const; UFUNCTION() UNiagaraSystem* GetAsset() const;
	UFUNCTION() float GetCustomTimeDilation() const; UFUNCTION() UNiagaraDataInterface* GetDataInterface(const FString& Name); UFUNCTION() float GetDesiredAge() const; UFUNCTION() FBox GetEmitterFixedBounds(FName EmitterName) const;
	ENiagaraExecutionState GetExecutionState() const; UFUNCTION() bool GetForceLocalPlayerEffect() const; UFUNCTION() bool GetForceSolo() const; UFUNCTION() bool GetLockDesiredAgeDeltaTimeToSeekDelta() const;
	UFUNCTION() float GetMaxSimTime() const; UFUNCTION() ENiagaraOcclusionQueryMode GetOcclusionQueryMode() const; UFUNCTION() float GetPreviewLODDistance() const; UFUNCTION() bool GetPreviewLODDistanceEnabled() const;
	UFUNCTION() int32 GetRandomSeedOffset() const; bool GetRenderingEnabled() const; ENiagaraExecutionState GetRequestedExecutionState() const; int32 GetScalabilityManagerHandle() const; UFUNCTION() float GetSeekDelta() const;
	UFUNCTION() UNiagaraSimCache* GetSimCache() const; UFUNCTION() FBox GetSystemFixedBounds() const; FNiagaraSystemInstance* GetSystemInstance() const; FNiagaraSystemInstanceControllerPtr GetSystemInstanceController();
	FNiagaraSystemInstanceControllerConstPtr GetSystemInstanceController() const; UFUNCTION() ENiagaraTickBehavior GetTickBehavior() const; UFUNCTION() bool GetVariableBool(FName InVariableName, bool& bIsValid) const;
	UFUNCTION() FLinearColor GetVariableColor(FName InVariableName, bool& bIsValid) const; UFUNCTION() float GetVariableFloat(FName InVariableName, bool& bIsValid) const;
	UFUNCTION() int32 GetVariableInt(FName InVariableName, bool& bIsValid) const; UFUNCTION() FMatrix GetVariableMatrix(FName InVariableName, bool& bIsValid) const;
	UFUNCTION() FVector GetVariablePosition(FName InVariableName, bool& bIsValid) const; UFUNCTION() FQuat GetVariableQuat(FName InVariableName, bool& bIsValid) const;
	UFUNCTION() FVector2D GetVariableVec2(FName InVariableName, bool& bIsValid) const; UFUNCTION() FVector GetVariableVec3(FName InVariableName, bool& bIsValid) const;
	UFUNCTION() FVector4 GetVariableVec4(FName InVariableName, bool& bIsValid) const; bool HasParameterOverride(const FNiagaraVariableBase& InKey) const; UFUNCTION() void InitForPerformanceBaseline(); bool InitializeSystem();
	bool IsActiveForUpdateContext() const; bool IsComplete() const; bool IsLocalPlayerEffect() const; UFUNCTION() bool IsPaused() const; bool IsRegisteredWithScalabilityManager() const; bool IsUsingCullProxy() const;
	bool IsWorldReadyToRun() const; void OnPooledReuse(UWorld* NewWorld); FOnSynchronizedWithAssetParameters& OnSynchronizedWithAssetParameters(); FOnSystemInstanceChanged& OnSystemInstanceChanged();
	void PostLoadNormalizeOverrideNames(); UFUNCTION() void ReinitializeSystem(); void RemoveParameterOverride(const FNiagaraVariableBase& InKey); UFUNCTION() void ResetSystem(); bool ResolveOwnerAllowsScalability(bool bRegister);
	UFUNCTION() void SeekToDesiredAge(float InDesiredAge); UFUNCTION() void SetAgeUpdateMode(ENiagaraAgeUpdateMode InAgeUpdateMode); UFUNCTION() void SetAllowScalability(bool bAllow);
	UFUNCTION() void SetAsset(UNiagaraSystem* InAsset, bool bResetExistingOverrideParameters); UFUNCTION() void SetAutoDestroy(bool bInAutoDestroy); UFUNCTION() void SetCanRenderWhileSeeking(bool bInCanRenderWhileSeeking);
	UFUNCTION() void SetCustomTimeDilation(float Dilation); UFUNCTION() void SetDesiredAge(float InDesiredAge); UFUNCTION() void SetEmitterFixedBounds(FName EmitterName, FBox LocalBounds);
	UFUNCTION() void SetForceLocalPlayerEffect(bool bIsPlayerEffect); UFUNCTION() void SetForceSolo(bool bInForceSolo); UFUNCTION() void SetGpuComputeDebug(bool bEnableDebug);
	UFUNCTION() void SetLockDesiredAgeDeltaTimeToSeekDelta(bool bLock); void SetLODDistance(float InLODDistance, float InMaxLODDistance); UFUNCTION() void SetMaxSimTime(float InMaxTime);
	UFUNCTION() void SetNiagaraVariableActor(const FString& InVariableName, AActor* Actor); UFUNCTION() void SetNiagaraVariableBool(const FString& InVariableName, bool InValue);
	UFUNCTION() void SetNiagaraVariableFloat(const FString& InVariableName, float InValue); UFUNCTION() void SetNiagaraVariableInt(const FString& InVariableName, int32 InValue);
	UFUNCTION() void SetNiagaraVariableLinearColor(const FString& InVariableName, const FLinearColor& InValue); UFUNCTION() void SetNiagaraVariableMatrix(const FString& InVariableName, const FMatrix& InValue);
	UFUNCTION() void SetNiagaraVariableObject(const FString& InVariableName, UObject* Object); UFUNCTION() void SetNiagaraVariablePosition(const FString& InVariableName, FVector InValue);
	UFUNCTION() void SetNiagaraVariableQuat(const FString& InVariableName, const FQuat& InValue); UFUNCTION() void SetNiagaraVariableVec2(const FString& InVariableName, FVector2D InValue);
	UFUNCTION() void SetNiagaraVariableVec3(const FString& InVariableName, FVector InValue); UFUNCTION() void SetNiagaraVariableVec4(const FString& InVariableName, const FVector4& InValue);
	UFUNCTION() void SetOcclusionQueryMode(ENiagaraOcclusionQueryMode Mode); UFUNCTION() void SetPaused(bool bInPaused);
	UFUNCTION() void SetPreviewLODDistance(bool bEnablePreviewLODDistance, float PreviewLODDistance, float PreviewMaxDistance); UFUNCTION() void SetRandomSeedOffset(int32 NewRandomSeedOffset);
	UFUNCTION() void SetRenderingEnabled(bool bInRenderingEnabled); UFUNCTION() void SetSeekDelta(float InSeekDelta); UFUNCTION() void SetSimCache(UNiagaraSimCache* SimCache, bool bResetSystem);
	UFUNCTION() void SetSystemFixedBounds(FBox LocalBounds); void SetSystemSignificanceIndex(int32 InIndex); UFUNCTION() void SetTickBehavior(ENiagaraTickBehavior NewTickBehavior); void SetUserParametersToDefaultValues();
	UFUNCTION() void SetVariableActor(FName InVariableName, AActor* Actor); UFUNCTION() void SetVariableBool(FName InVariableName, bool InValue); UFUNCTION() void SetVariableFloat(FName InVariableName, float InValue);
	UFUNCTION() void SetVariableInt(FName InVariableName, int32 InValue); UFUNCTION() void SetVariableLinearColor(FName InVariableName, const FLinearColor& InValue);
	UFUNCTION() void SetVariableMaterial(FName InVariableName, UMaterialInterface* Object); UFUNCTION() void SetVariableMatrix(FName InVariableName, const FMatrix& InValue);
	UFUNCTION() void SetVariableObject(FName InVariableName, UObject* Object); UFUNCTION() void SetVariablePosition(FName InVariableName, FVector InValue); UFUNCTION() void SetVariableQuat(FName InVariableName, const FQuat& InValue);
	UFUNCTION() void SetVariableStaticMesh(FName InVariableName, UStaticMesh* InValue); UFUNCTION() void SetVariableTexture(FName InVariableName, UTexture* Texture);
	UFUNCTION() void SetVariableTextureRenderTarget(FName InVariableName, UTextureRenderTarget* TextureRenderTarget); UFUNCTION() void SetVariableVec2(FName InVariableName, FVector2D InValue);
	UFUNCTION() void SetVariableVec3(FName InVariableName, FVector InValue); UFUNCTION() void SetVariableVec4(FName InVariableName, const FVector4& InValue); void UpgradeDeprecatedParameterOverrides();
	virtual void ActivateSystem(bool bFlagAsJustAttached); virtual void DeactivateImmediate(); virtual uint32 GetApproxMemoryUsage() const; virtual UFXSystemAsset* GetFXSystemAsset() const; virtual void ReleaseToPool();
	virtual void SetActorParameter(FName ParameterName, AActor* Param);
	virtual void SetAutoAttachmentParameters(USceneComponent* Parent, FName SocketName, EAttachmentRule LocationRule, EAttachmentRule RotationRule, EAttachmentRule ScaleRule);
	virtual void SetBoolParameter(FName ParameterName, bool Param); virtual void SetColorParameter(FName ParameterName, FLinearColor Param); virtual void SetEmitterEnable(FName EmitterName, bool bNewEnableState);
	virtual void SetFloatParameter(FName ParameterName, float Param); virtual void SetIntParameter(FName ParameterName, int Param); virtual void SetUseAutoManageAttachment(bool bAutoManage);
	virtual void SetVectorParameter(FName ParameterName, FVector Param); virtual FPrimitiveSceneProxy* CreateSceneProxy(); virtual int32 GetNumMaterials() const;
	virtual void GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials = false) const; virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const; virtual bool IsVisible() const;
	virtual void OnAttachmentChanged(); virtual void OnChildAttached(USceneComponent* ChildComponent); virtual void OnChildDetached(USceneComponent* ChildComponent); virtual void Activate(bool bReset);
	virtual const UObject* AdditionalStatObject() const; virtual void Deactivate(); virtual bool IsReadyForOwnerToAutoDestroy() const; virtual void OnComponentCreated(); virtual void OnComponentDestroyed(bool bDestroyingHierarchy);
	virtual void PostApplyToComponent(); virtual bool RequiresGameThreadEndOfFrameRecreate() const; virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction);
protected:
	ENiagaraAgeUpdateMode AgeUpdateMode; UPROPERTY() TObjectPtr<UNiagaraSystem> Asset; FDelegateHandle AssetExposedParametersChangedHandle; uint32 bActivateShouldResetWhenReady:1; UPROPERTY() uint32 bAllowScalability:1;
	uint32 bAutoDestroy:1; uint32 bAwaitingActivationDueToNotReady:1; bool bCanRenderWhileSeeking; uint32 bDesiredPauseState:1; uint32 bDidAutoAttach:1; uint32 bDuringUpdateContextReset:1; UPROPERTY() uint32 bEnableGpuComputeDebug:1;
	uint32 bForceLocalPlayerEffect:1; uint32 bForceSolo:1; uint32 bIsCulledByScalability:1; uint32 bIsFullyComplete:1; bool bIsSeeking; bool bLockDesiredAgeDeltaTimeToSeekDelta; UPROPERTY() uint32 bOverrideWarmupSettings:1;
	uint32 bOwnerAllowsScalabiltiy:1; uint32 bRecachePSOs:1; uint32 bRenderingEnabled:1; UPROPERTY() TObjectPtr<class UNiagaraCullProxyComponent> CullProxy; FBox CurrLocalBounds; float CustomTimeDilation; float DesiredAge;
	float ForceUpdateTransformTime; float LastHandledDesiredAge; float MaxSimTime; FOnSynchronizedWithAssetParameters OnSynchronizedWithAssetParametersDelegate; FOnSystemInstanceChanged OnSystemInstanceChangedDelegate;
	UPROPERTY() int32 RandomSeedOffset; FVector SavedAutoAttachRelativeLocation; FRotator SavedAutoAttachRelativeRotation; FVector SavedAutoAttachRelativeScale3D; UNiagaraEffectType* ScalabilityEffectType;
	int32 ScalabilityManagerHandle; float SeekDelta; UPROPERTY() TObjectPtr<class UNiagaraSimCache> SimCache; FBox SystemFixedBounds; FNiagaraSystemInstanceControllerPtr SystemInstanceController;
	UPROPERTY() ENiagaraTickBehavior TickBehavior; UPROPERTY() int32 WarmupTickCount; UPROPERTY() float WarmupTickDelta;
	virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift); virtual void CreateRenderState_Concurrent(FRegisterComponentContext* Context); virtual void DestroyRenderState_Concurrent();
	virtual void OnEndOfFrameUpdateDuringTick(); virtual void OnRegister(); virtual void OnUnregister(); virtual void SendRenderDynamicData_Concurrent();
};
