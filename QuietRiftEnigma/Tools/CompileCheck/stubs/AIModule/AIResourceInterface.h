#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
#include "AITypes.h"
class UAIResourceInterface : public UInterface { UE_STUB_CLASS(UAIResourceInterface, UInterface) UAIResourceInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IAIResourceInterface
{
	UE_STUB_INTERFACE(AIResourceInterface)
	virtual void LockResource(EAIRequestPriority::Type LockSource); virtual void ClearResourceLock(EAIRequestPriority::Type LockSource); virtual void ForceUnlockResource(); virtual bool IsResourceLocked() const;
};
