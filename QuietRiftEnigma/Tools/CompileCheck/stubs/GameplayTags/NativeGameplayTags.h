#pragma once
#include "GameplayTagContainer.h"
class FNativeGameplayTag : public FNoncopyable { public: FNativeGameplayTag(FName PluginName, FName ModuleName, FName TagName, const FString& TagDevComment, int32 = 0); ~FNativeGameplayTag(); operator FGameplayTag() const; FGameplayTag GetTag() const; };
#define UE_DECLARE_GAMEPLAY_TAG_EXTERN(TagName) extern FNativeGameplayTag TagName;
#define UE_DEFINE_GAMEPLAY_TAG_COMMENT(TagName, Tag, Comment) FNativeGameplayTag TagName(TEXT("Plugin"), TEXT("Module"), Tag, TEXT(Comment));
#define UE_DEFINE_GAMEPLAY_TAG(TagName, Tag) FNativeGameplayTag TagName(TEXT("Plugin"), TEXT("Module"), Tag, TEXT(""));
#define UE_DEFINE_GAMEPLAY_TAG_STATIC(TagName, Tag) static FNativeGameplayTag TagName(TEXT("Plugin"), TEXT("Module"), Tag, TEXT(""));
