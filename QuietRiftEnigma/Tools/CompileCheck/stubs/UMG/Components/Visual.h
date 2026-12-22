#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
class UVisual : public UObject
{
	UE_STUB_CLASS(UVisual, UObject)
	UVisual(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual void ReleaseSlateResources(bool bReleaseChildren); virtual void BeginDestroy() override; virtual bool NeedsLoadForServer() const override;
};
