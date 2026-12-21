#pragma once
#include "CoreMinimal.h"
struct FTopLevelAssetPath { FTopLevelAssetPath(); explicit FTopLevelAssetPath(const UObject* InObject); FTopLevelAssetPath(FName InPackageName, FName InAssetName); explicit FTopLevelAssetPath(const TCHAR* InPath); explicit FTopLevelAssetPath(const FString& InPath); FTopLevelAssetPath(TYPE_OF_NULLPTR); FName GetPackageName() const; FName GetAssetName() const; FString ToString() const; bool IsValid() const; bool IsNull() const; bool operator==(const FTopLevelAssetPath&) const; }; uint32 GetTypeHash(const FTopLevelAssetPath&);
