#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
struct FSlateSound
{
	UE_STUB_STRUCT(FSlateSound)
	FSlateSound(); FSlateSound(const FSlateSound&) = default; FSlateSound& operator=(const FSlateSound&) = default;
	UObject* GetResourceObject() const; void SetResourceObject(UObject* InResourceObject);
protected:
	UPROPERTY() TObjectPtr<UObject> ResourceObject; mutable FName LegacyResourceName_DEPRECATED; mutable TWeakObjectPtr<UObject> LegacyResourceObject_DEPRECATED;
};
