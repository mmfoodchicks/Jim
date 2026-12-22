#pragma once
#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/GCObject.h"
#include "UObject/UObjectGlobals.h"
typedef int32 TAsyncLoadPriority;   // UObject/UObjectGlobals.h
#ifndef UE_STUB_SOURCE_LOCATION
#define UE_STUB_SOURCE_LOCATION
namespace UE { class FSourceLocation { public: static FSourceLocation Current(); }; }   // Misc/SourceLocation.h
#endif
struct FStreamableHandle;
using FStreamableDelegate = TDelegate<void()>; using FStreamableDelegateWithHandle = TDelegate<void(TSharedPtr<FStreamableHandle>)>; using FStreamableUpdateDelegate = TDelegate<void(TSharedRef<struct FStreamableHandle>)>;
struct FStreamableAsyncLoadParams { TArray<FSoftObjectPath> TargetsToStream; FStreamableDelegateWithHandle OnComplete; FStreamableDelegateWithHandle OnCancel; FStreamableUpdateDelegate OnUpdate; TOptional<TAsyncLoadPriority> Priority; TOptional<bool> bManageActiveHandle; TOptional<bool> bStartStalled; };
struct FStreamableHandle : public TSharedFromThis<FStreamableHandle>
{
	FStreamableHandle(); ~FStreamableHandle(); FStreamableHandle(const FStreamableHandle&) = delete; FStreamableHandle& operator=(const FStreamableHandle&) = delete;
	bool HasLoadCompleted() const; bool WasCanceled() const; bool IsLoadingInProgress() const; bool IsActive() const; bool IsStalled() const; bool IsCombinedHandle() const; bool HasLoadCompletedOrStalled() const; bool HasError() const; const FString& GetDebugName() const; void GetRequestedAssets(TArray<FSoftObjectPath>& AssetList, bool bIncludeChildren = true) const; void GetLoadedAssets(TArray<UObject*>& LoadedAssets) const; template<typename T> void GetLoadedAssets(TArray<T*>& LoadedAssets) const; UObject* GetLoadedAsset() const; template<typename T> T* GetLoadedAsset() const; void GetLoadedCount(int32& LoadedCount, int32& RequestedCount) const; float GetProgress() const; float GetLoadProgress() const; struct FStreamableManager* GetOwningManager() const; TAsyncLoadPriority GetPriority() const;
	void CancelHandle(); void ReleaseHandle(); void StartStalledHandle(); bool BindCompleteDelegate(FStreamableDelegate NewDelegate); bool BindCompleteDelegate(FStreamableDelegateWithHandle NewDelegate); bool BindCancelDelegate(FStreamableDelegate NewDelegate); bool BindCancelDelegate(FStreamableDelegateWithHandle NewDelegate); bool BindUpdateDelegate(FStreamableUpdateDelegate NewDelegate); bool HasCompleteDelegate() const; bool HasCancelDelegate() const; bool HasUpdateDelegate() const;
};
struct FStreamableManager : public FGCObject
{
	static constexpr TAsyncLoadPriority DefaultAsyncLoadPriority = 0; static constexpr TAsyncLoadPriority AsyncLoadHighPriority = 100; FStreamableManager(); ~FStreamableManager(); FStreamableManager(const FStreamableManager&) = delete; FStreamableManager& operator=(const FStreamableManager&) = delete;
	TSharedPtr<FStreamableHandle> RequestAsyncLoad(FStreamableAsyncLoadParams&& Params, FString DebugName = FString(), UE::FSourceLocation Location = UE::FSourceLocation::Current());
	template<typename PathContainerType, typename FuncType = FStreamableDelegate> TSharedPtr<FStreamableHandle> RequestAsyncLoad(PathContainerType&& TargetsToStream, FuncType&& DelegateToCall = FuncType(), TAsyncLoadPriority Priority = DefaultAsyncLoadPriority, bool bManageActiveHandle = false, bool bStartStalled = false, FString DebugName = FString(), UE::FSourceLocation Location = UE::FSourceLocation::Current());
	template<typename PathContainerType> TSharedPtr<FStreamableHandle> RequestSyncLoad(PathContainerType&& TargetsToStream, bool bManageActiveHandle = false, FString DebugName = FString(), UE::FSourceLocation Location = UE::FSourceLocation::Current());
	UObject* LoadSynchronous(const FSoftObjectPath& Target, bool bManageActiveHandle = false, TSharedPtr<FStreamableHandle>* RequestHandlePointer = nullptr, UE::FSourceLocation Location = UE::FSourceLocation::Current()); template<typename T> T* LoadSynchronous(const FSoftObjectPath& Target, bool bManageActiveHandle = false, TSharedPtr<FStreamableHandle>* RequestHandlePointer = nullptr, UE::FSourceLocation Location = UE::FSourceLocation::Current()); template<typename T> T* LoadSynchronous(const TSoftObjectPtr<T>& Target, bool bManageActiveHandle = false, TSharedPtr<FStreamableHandle>* RequestHandlePointer = nullptr, UE::FSourceLocation Location = UE::FSourceLocation::Current()); template<typename T> TSubclassOf<T> LoadSynchronous(const TSoftClassPtr<T>& Target, bool bManageActiveHandle = false, TSharedPtr<FStreamableHandle>* RequestHandlePointer = nullptr, UE::FSourceLocation Location = UE::FSourceLocation::Current());
	void Unload(const FSoftObjectPath& Target); bool IsAsyncLoadComplete(const FSoftObjectPath& Target) const; bool GetActiveHandles(const FSoftObjectPath& Target, TArray<TSharedRef<FStreamableHandle>>& HandleList, bool bOnlyManagedHandles = false) const; bool AreAllAsyncLoadsComplete() const; FSoftObjectPath ResolveRedirects(const FSoftObjectPath& Target) const; void SetManagerName(FString InName); const FString& GetManagerName() const; virtual void AddReferencedObjects(FReferenceCollector& Collector) override; virtual FString GetReferencerName() const override;
};
