#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "NiagaraCommon.h"
#include "Particles/ParticleSystem.h"
struct FNiagaraVariableBase; struct FNiagaraVariable; struct FNiagaraEmitterHandle; class FVTableHelper; enum class ERendererStencilMask : uint8;
class UNiagaraComponent; class UNiagaraScript; class UNiagaraEmitter; class UNiagaraEffectType; class UNiagaraSystem; class UNiagaraBakerSettings; class UNiagaraEditorDataBase; class UNiagaraDataChannelReader_Stub;
class INiagaraParameterDefinitionsSubscriber { public: virtual ~INiagaraParameterDefinitionsSubscriber(); };
class UNiagaraSystem : public UFXSystemAsset, public INiagaraParameterDefinitionsSubscriber
{
	UE_STUB_CLASS(UNiagaraSystem, UFXSystemAsset)
	UNiagaraSystem(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); UNiagaraSystem(FVTableHelper& Helper);
	static const FGuid ComputeEmitterExecutionOrderMessageId; static int32 kStartNewOverlapGroupBit; static const FGuid ResolveDIsMessageId; UPROPERTY() uint8 bCastShadow:1; UPROPERTY() uint8 bDumpDebugEmitterInfo:1;
	UPROPERTY() uint8 bDumpDebugSystemInfo:1; UPROPERTY() uint32 bFixedBounds:1; uint8 bFullyLoaded:1; UPROPERTY() uint8 bOverrideCastShadow:1; UPROPERTY() uint8 bOverrideCustomDepthStencilValue:1;
	UPROPERTY() uint8 bOverrideCustomDepthStencilWriteMask:1; UPROPERTY() uint8 bOverrideReceivesDecals:1; UPROPERTY() uint8 bOverrideRenderCustomDepth:1; UPROPERTY() uint8 bOverrideTranslucencySortDistanceOffset:1;
	UPROPERTY() uint8 bOverrideTranslucencySortPriority:1; UPROPERTY() uint8 bReceivesDecals:1; UPROPERTY() uint8 bRenderCustomDepth:1; UPROPERTY() uint8 bRequireCurrentFrameData:1; UPROPERTY() uint8 bSupportLargeWorldCoordinates:1;
	UPROPERTY() FText Category; UPROPERTY() int32 CustomDepthStencilValue; UPROPERTY() ERendererStencilMask CustomDepthStencilWriteMask; UPROPERTY() FSoftObjectPath PreviewMoviePath;
	UPROPERTY() TArray<TObjectPtr<UNiagaraScript>> ScratchPadScripts; UPROPERTY() FText TemplateAssetDescription; UPROPERTY() TObjectPtr<class UTexture2D> ThumbnailImage; UPROPERTY() float TranslucencySortDistanceOffset;
	UPROPERTY() int32 TranslucencySortPriority; UPROPERTY() UE_DEPRECATED(5.0, "bExposeToLibrary_DEPRECATED") bool bExposeToLibrary_DEPRECATED;
	UPROPERTY() UE_DEPRECATED(5.0, "bIsTemplateAsset_DEPRECATED") bool bIsTemplateAsset_DEPRECATED;
	static void DeclareConstructClasses(TArray<FTopLevelAssetPath>& OutConstructClasses, const UClass* SpecificSubclass); static void RecomputeExecutionOrderForDataInterface(UNiagaraDataInterface* DataInterface);
	FNiagaraEmitterHandle AddEmitterHandle(UNiagaraEmitter& SourceEmitter, FName EmitterName, FGuid EmitterVersion); void AddEmitterHandleDirect(FNiagaraEmitterHandle& EmitterHandleToAdd);
	void AddToInstanceCountStat(int32 NumInstances, bool bSolo) const; bool AllDIsPostSimulateCanOverlapFrames() const; bool AllowCullingForLocalPlayers() const; bool AllowScalabilityForLocalPlayerFX() const;
	bool AllowValidation() const; bool AsyncWorkCanOverlapTickGroups() const; void CacheFromCompiledData();
	bool CanObtainEmitterAttribute(const FNiagaraVariableBase& InVarWithUniqueNameNamespace, FNiagaraTypeDefinition& OutBoundType) const;
	bool CanObtainSystemAttribute(const FNiagaraVariableBase& InVar, FNiagaraTypeDefinition& OutBoundType) const; bool CanObtainUserVariable(const FNiagaraVariableBase& InVar) const; bool CompileRequestsShouldBlockGC() const;
	bool ComputeEmitterPriority(int32 EmitterIdx, TArray<int32, TInlineAllocator<32>>& EmitterPriorities, const TBitArray<TInlineAllocator<32>>& EmitterDependencyGraph); void ComputeEmittersExecutionOrder();
	void ComputeRenderersDrawOrder(); FNiagaraEmitterHandle DuplicateEmitterHandle(const FNiagaraEmitterHandle& EmitterHandleToDuplicate, FName EmitterName); void EnsureFullyLoaded() const; void ForceGraphToRecompileOnNextCheck();
	void GatherStaticVariables(TArray<FNiagaraVariable>& OutVars, TArray<FNiagaraVariable>& OutEmitterVars) const; int32& GetActiveInstancesCount(); const FGuid& GetAssetGuid() const;
	const UNiagaraBakerSettings* GetBakerGeneratedSettings() const; UNiagaraBakerSettings* GetBakerSettings(); bool GetCompileForEdit() const; const FString& GetCrashReporterTag() const; ENiagaraCullProxyMode GetCullProxyMode() const;
	const UNiagaraEditorDataBase* GetEditorData() const; UNiagaraEditorDataBase* GetEditorData(); UNiagaraEffectType* GetEffectType() const; FNiagaraEmitterHandle& GetEmitterHandle(int Idx);
	const FNiagaraEmitterHandle& GetEmitterHandle(int Idx) const; TArray<FNiagaraEmitterHandle>& GetEmitterHandles(); const TArray<FNiagaraEmitterHandle>& GetEmitterHandles() const; FBox GetFixedBounds() const;
	float GetFixedTickDeltaTime() const; FBox GetInitialStreamingBounds() const; bool GetIsolateEnabled() const; TOptional<float> GetMaxDeltaTime() const;
	void GetMaxInstanceCounts(int32& OutSystemInstanceMax, int32& OutFXTypeInstanceMax, bool bBudgetAdjusted) const; int GetNumEmitters() const; bool GetOverrideScalabilitySettings() const;
	UNiagaraParameterCollectionInstance* GetParameterCollectionOverride(UNiagaraParameterCollection* Collection); int32 GetRandomSeed() const; TConstArrayView<int32> GetRendererDrawOrder() const;
	const UNiagaraScript* GetSystemSpawnScript() const; UNiagaraScript* GetSystemSpawnScript(); const TCHAR* GetSystemStateModeString() const; const UNiagaraScript* GetSystemUpdateScript() const;
	UNiagaraScript* GetSystemUpdateScript(); int32 GetWarmupTickCount() const; float GetWarmupTickDelta() const; float GetWarmupTime() const; void GraphSourceChanged();
	void HandleVariableRemoved(const FNiagaraVariable& InOldVariable, bool bUpdateContexts); void HandleVariableRenamed(const FNiagaraVariable& InOldVariable, const FNiagaraVariable& InNewVariable, bool bUpdateContexts);
	bool HasActiveCompilations() const; bool HasAnyGPUEmitters() const; bool HasDIsWithPostSimulateTick() const; bool HasFixedTickDelta() const; bool HasOutstandingCompilationRequests(bool bIncludingGPUShaders) const;
	void InvalidateActiveCompiles(); void InvalidateCachedData(); bool IsAllowedByScalability() const; bool IsInitialOwnerVelocityFromActor() const; bool IsLooping() const; bool IsReadyToRun() const; bool IsValid() const;
	void KillAllActiveCompilations(); bool NeedsDeterminism() const; bool NeedsGPUContextInitForDataInterfaces() const; bool NeedsRequestCompile() const; bool NeedsSortedSignificanceCull() const; bool NeedsWarmup() const;
	void OnCompiledDataInterfaceChanged(); void OnCompiledUObjectChanged(); bool PollForCompilationComplete(bool bFlushRequestCompile); void PrecachePSOs(); void PrepareRapidIterationParametersForCompilation();
	void RefreshSystemParametersFromEmitter(const FNiagaraEmitterHandle& EmitterHandle); void RegisterActiveInstance(); void RemoveEmitterHandle(const FNiagaraEmitterHandle& EmitterHandleToDelete);
	void RemoveEmitterHandlesById(const TSet<FGuid>& HandlesToRemove); void RemoveSystemParametersForEmitter(const FNiagaraEmitterHandle& EmitterHandle); void ReportAnalyticsData(bool bIsCooking); void ResetToEmptySystem();
	void ResolveWarmupTickCount(); void SetBakeOutRapidIterationOnCook(bool bBakeOut); void SetBakerGeneratedSettings(UNiagaraBakerSettings* Settings); void SetCompileForEdit(bool bNewCompileForEdit);
	void SetEffectType(UNiagaraEffectType* EffectType); void SetFixedBounds(const FBox& Box); void SetIsolateEnabled(bool bIsolate); void SetOverrideScalabilitySettings(bool bOverride); void SetTrimAttributesOnCook(bool bTrim);
	void SetWarmupTickDelta(float InWarmupTickDelta); void SetWarmupTime(float InWarmupTime); bool ShouldCompressAttributes() const; bool ShouldDisableDebugSwitches() const; bool ShouldIgnoreParticleReadsForAttributeTrim() const;
	bool ShouldTrimAttributes() const; bool ShouldUseRapidIterationParameters() const; bool SupportsLargeWorldCoordinates() const; void UnregisterActiveInstance(); void UpdateScalability(); void UpdateSystemAfterLoad();
	bool UsesCollection(const UNiagaraParameterCollection* Collection) const; bool UsesScript(const UNiagaraScript* Script) const; void WaitForCompilationComplete(bool bIncludingGPUShaders, bool bShowProgress);
	void WaitForCompilationComplete_SkipPendingOnDemand(bool bIncludingGPUShaders, bool bShowProgress); virtual TArray<INiagaraParameterDefinitionsSubscriber*> GetOwnedParameterDefinitionsSubscribers();
	virtual FString GetSourceObjectPathName() const;
protected:
	UPROPERTY() uint8 bInitialOwnerVelocityFromActor:1;
	void GenerateStatID() const; void UpdateStatID() const;
};
