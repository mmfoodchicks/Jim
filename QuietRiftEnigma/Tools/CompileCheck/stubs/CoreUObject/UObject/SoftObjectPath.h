#pragma once
#include "UObject/Class.h"
struct FSoftObjectPath
{
	UE_STUB_STRUCT(FSoftObjectPath)
	FSoftObjectPath(); FSoftObjectPath(const FSoftObjectPath&) = default; FSoftObjectPath& operator=(const FSoftObjectPath&) = default; FSoftObjectPath(const FString& Path); FSoftObjectPath(FStringView); FSoftObjectPath(FTopLevelAssetPath InAssetPath, FString InSubPathString = FString()); FSoftObjectPath(const WIDECHAR* Path); explicit FSoftObjectPath(FName Path); FSoftObjectPath(const UObject* InObject); FSoftObjectPath(TYPE_OF_NULLPTR); FSoftObjectPath& operator=(const FString&); FSoftObjectPath& operator=(const TCHAR*);
	FString ToString() const; FTopLevelAssetPath GetAssetPath() const; FTopLevelAssetPath GetWithoutSubPath() const; FString GetAssetPathString() const; FName GetAssetPathName() const; const FString& GetSubPathString() const; FName GetLongPackageFName() const; FString GetLongPackageName() const; FString GetAssetName() const; FName GetAssetFName() const; void SetPath(const FString& Path); UObject* TryLoad(struct FUObjectSerializeContext* InLoadContext = nullptr) const; int32 LoadAsync_Stub(); UObject* ResolveObject() const; void Reset(); bool IsValid() const; bool IsNull() const; bool IsAsset() const; bool operator==(FSoftObjectPath const& Other) const; bool operator!=(FSoftObjectPath const& Other) const;
};
uint32 GetTypeHash(FSoftObjectPath const& This); FArchive& operator<<(FArchive& Ar, FSoftObjectPath&);
struct FSoftClassPath : public FSoftObjectPath { UE_STUB_STRUCT(FSoftClassPath) FSoftClassPath(); FSoftClassPath(const FSoftClassPath&) = default; FSoftClassPath& operator=(const FSoftClassPath&) = default; FSoftClassPath(const FString& PathString); FSoftClassPath(const WIDECHAR* PathString); FSoftClassPath(const UClass* InClass); template<typename T> UClass* TryLoadClass() const; UClass* ResolveClass() const; };
