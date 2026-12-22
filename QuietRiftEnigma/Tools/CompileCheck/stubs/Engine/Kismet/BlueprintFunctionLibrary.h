#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
struct FFrame;
class UBlueprintFunctionLibrary : public UObject
{
	UE_STUB_CLASS(UBlueprintFunctionLibrary, UObject) UBlueprintFunctionLibrary(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual int32 GetFunctionCallspace(UFunction* Function, FFrame* Stack) override;
};
