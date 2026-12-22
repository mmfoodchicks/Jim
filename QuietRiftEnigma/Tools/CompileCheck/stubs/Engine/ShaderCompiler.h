#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class FShaderCommonCompileJob; class FShaderCompileJob; class FShaderMapResource; class FShaderPipelineCompileJob; class FShaderCompileXGEThreadRunnable_Windows; class FAsyncCompilationNotification; class UMaterialInterface; class FArchive; struct FShaderMapFinalizeResults; class FShaderCompilingManager;
enum class EShaderCompileJobPriority : uint8 { None = 0xff, Low = 0, Normal, High, ForceLocal, Num };
class FShaderCompilingManager
{
public:
	FShaderCompilingManager(); ~FShaderCompilingManager();
	bool AllowAsynchronousShaderCompiling() const; void CancelCompilation(const TCHAR* MaterialName, const TArray<int32>& ShaderMapIdsToCancel);
	void FinishCompilation(const TCHAR* MaterialName, const TArray<int32>& ShaderMapIdsToFinishCompiling); const FString& GetAbsoluteShaderDebugInfoDirectory() const; int32 GetNumLocalWorkers() const;
	int32 GetNumOutstandingJobs() const; int32 GetNumPendingJobs() const; int32 GetNumRemainingJobs() const; bool HasShaderJobs() const; bool IgnoreAllThrottling() const; void IncrementNumDumpedShaderSources();
	bool IsCompiling() const; bool IsCompilingShaderMap(uint32 Id); bool IsExclusiveDistributedCompilingEnabled() const; bool IsRemoteCompilingEnabled() const; bool IsShaderCompilationSkipped() const;
	void OnDistributedShaderCompilingChanged(); void OnMachineResourcesChanged(int32 NumberOfCores, int32 NumberOfCoresIncludingHyperthreads); void PrintStats();
	void ProcessAsyncResults(bool bLimitExecutionTime, bool bBlockOnGlobalShaderCompletion); void ProcessAsyncResults(float TimeSlice, bool bBlockOnGlobalShaderCompletion); void ProcessFinishedJob(FShaderCommonCompileJob* FinishedJob);
	void SetAllowForIncompleteShaderMaps(bool toggle); void SetExternalJobs(int32 NumJobs); void SetTargetMemoryLimitInMiB(int32 NewLimit); bool ShouldDisplayCompilingNotification() const;
	bool ShouldRecompileToDumpShaderDebugInfo(const FShaderCompileJob& Job) const; void SkipShaderCompilation(bool toggle); virtual void FinishAllCompilation(); virtual void Shutdown();
};
extern FShaderCompilingManager* GShaderCompilingManager;
