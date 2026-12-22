#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
class UVisualLoggerDebugSnapshotInterface : public UInterface { UE_STUB_CLASS(UVisualLoggerDebugSnapshotInterface, UInterface) UVisualLoggerDebugSnapshotInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IVisualLoggerDebugSnapshotInterface
{
	UE_STUB_INTERFACE(VisualLoggerDebugSnapshotInterface)
	virtual void GrabDebugSnapshot(struct FVisualLogEntry* Snapshot) const;
};
