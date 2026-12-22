#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
// The engine class also derives from FCommonViewportClient (UnrealClient.h), which is not modelled.
class UScriptViewportClient : public UObject { UE_STUB_CLASS(UScriptViewportClient, UObject) UScriptViewportClient(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); virtual UWorld* GetWorld() const override; };
