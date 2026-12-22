#pragma once
#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "UObject/WeakObjectPtr.h"
class IAssetCompilingManager; class UObject;
struct FAssetCompileData { TWeakObjectPtr<UObject> Asset; FAssetCompileData(); FAssetCompileData(const TWeakObjectPtr<UObject>& InAsset); };
DECLARE_MULTICAST_DELEGATE_OneParam(FAssetPostCompileEvent, const TArray<FAssetCompileData>&);
class FAssetCompilingManager
{
public:
	static FAssetCompilingManager& Get();
	void FinishAllCompilation(); void FinishCompilationForObjects(TArrayView<UObject* const> InObjects); int32 GetNumRemainingAssets() const; TArrayView<IAssetCompilingManager* const> GetRegisteredManagers() const;
	void MarkCompilationAsCanceled(TArrayView<UObject* const> InObjects); FAssetPostCompileEvent& OnAssetPostCompileEvent(); void ProcessAsyncTasks(bool bLimitExecutionTime);
	bool RegisterManager(IAssetCompilingManager* InAssetCompilingManager); void Shutdown(); bool UnregisterManager(IAssetCompilingManager* InAssetCompilingManager);
};
