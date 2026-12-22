#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "InputCoreTypes.h"
class UInputAction; class UInputModifier; class UInputTrigger; class UPlayerMappableKeySettings;
struct FEnhancedActionKeyMapping
{
	UE_STUB_STRUCT(FEnhancedActionKeyMapping)
	FEnhancedActionKeyMapping(const UInputAction* InAction = nullptr, const FKey InKey = EKeys::Invalid);
	UPROPERTY() TObjectPtr<const UInputAction> Action; UPROPERTY() uint8 bHasAlwaysTickTrigger:1; UPROPERTY() uint8 bShouldBeIgnored:1; UPROPERTY() FKey Key; UPROPERTY() TArray<TObjectPtr<UInputModifier>> Modifiers; UPROPERTY() TArray<TObjectPtr<UInputTrigger>> Triggers;
	bool Equals(const FEnhancedActionKeyMapping& Other) const; const FText& GetDisplayCategory() const; const FText& GetDisplayName() const; FName GetMappingName() const; bool IsPlayerMappable() const; bool operator==(const FEnhancedActionKeyMapping& Other) const; UPlayerMappableKeySettings* GetPlayerMappableKeySettings() const; template<class T> T* GetPlayerMappableKeySettings() const;
	template<typename T> static bool CompareByObjectTypes(const TArray<TObjectPtr<T>>& A, const TArray<TObjectPtr<T>>& B);
protected:
	UPROPERTY() TObjectPtr<UPlayerMappableKeySettings> PlayerMappableKeySettings;
};
