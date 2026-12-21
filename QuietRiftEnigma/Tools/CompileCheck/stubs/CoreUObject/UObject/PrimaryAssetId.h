#pragma once
#include "UObject/ObjectMacros.h"
struct FPrimaryAssetType { UE_STUB_STRUCT(FPrimaryAssetType) FPrimaryAssetType(); FPrimaryAssetType(FName InName); FPrimaryAssetType(EName InName); FPrimaryAssetType(const WIDECHAR* InName); FName GetName() const; bool IsValid() const; FString ToString() const; bool operator==(const FPrimaryAssetType&) const; };
struct FPrimaryAssetId { UE_STUB_STRUCT(FPrimaryAssetId) FPrimaryAssetType PrimaryAssetType; FName PrimaryAssetName; FPrimaryAssetId(); FPrimaryAssetId(FPrimaryAssetType InAssetType, FName InAssetName); explicit FPrimaryAssetId(const FString& TypeAndName); bool IsValid() const; FString ToString() const; bool operator==(const FPrimaryAssetId&) const; };
uint32 GetTypeHash(const FPrimaryAssetType&); uint32 GetTypeHash(const FPrimaryAssetId&);
