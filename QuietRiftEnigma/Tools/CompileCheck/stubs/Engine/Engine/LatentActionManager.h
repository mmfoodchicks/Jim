#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/WeakObjectPtr.h"
struct FLatentActionInfo { UE_STUB_STRUCT(FLatentActionInfo) UPROPERTY() int32 Linkage; UPROPERTY() int32 UUID; UPROPERTY() FName ExecutionFunction; UPROPERTY() TObjectPtr<UObject> CallbackTarget; FLatentActionInfo(); FLatentActionInfo(int32 InLinkage, int32 InUUID, const TCHAR* InFunctionName, UObject* InCallbackTarget); };
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnLatentActionsChanged, UObject*, enum class ELatentActionChangeType)
struct FLatentActionManager
{
	UE_STUB_STRUCT(FLatentActionManager)
	typedef TMultiMap<int32, class FPendingLatentAction*> FActionList; static FOnLatentActionsChanged& OnLatentActionsChanged(); ~FLatentActionManager();
	void ProcessLatentActions(UObject* InObject, float DeltaTime); template<typename ActionType> ActionType* FindExistingAction(UObject* InActionObject, int32 UUID); void RemoveActionsForObject(TWeakObjectPtr<UObject> InObject); void BeginFrame(); void AddNewAction(UObject* InActionObject, int32 UUID, FPendingLatentAction* NewAction); int32 GetNumActionsForObject(TWeakObjectPtr<UObject> InObject);
};
