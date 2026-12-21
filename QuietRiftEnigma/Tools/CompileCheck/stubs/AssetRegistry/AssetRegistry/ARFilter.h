#pragma once
#include "UObject/UObjectGlobals.h"
struct FARFilter { TArray<FName> PackageNames; TArray<FName> PackagePaths; TArray<FSoftObjectPath> SoftObjectPaths; TArray<FTopLevelAssetPath> ClassPaths; TMultiMap<FName, TOptional<FString>> TagsAndValues; TSet<FTopLevelAssetPath> RecursiveClassPathsExclusionSet; bool bRecursivePaths = false; bool bRecursiveClasses = false; bool bIncludeOnlyOnDiskAssets = false; bool IsEmpty() const; void Clear(); };
