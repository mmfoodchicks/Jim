#pragma once
#include "GameplayTagContainer.h"
class UGameplayTagsManager : public UObject { UE_STUB_CLASS(UGameplayTagsManager, UObject) UGameplayTagsManager(); static UGameplayTagsManager& Get(); FGameplayTag RequestGameplayTag(FName TagName, bool ErrorIfNotFound = true) const; FGameplayTagContainer RequestGameplayTagChildren(const FGameplayTag& GameplayTag) const; FGameplayTag AddNativeGameplayTag(FName TagName, const FString& TagDevComment = TEXT("(Native)")); };
