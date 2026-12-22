#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/NameTypes.h"
struct FMemoryImageMaterialParameterInfo;
enum EMaterialParameterAssociation : int { LayerParameter, BlendParameter, GlobalParameter };
struct FMaterialParameterInfo
{
	UE_STUB_STRUCT(FMaterialParameterInfo)
	FMaterialParameterInfo(const FMemoryImageMaterialParameterInfo& Rhs); explicit FMaterialParameterInfo(const TCHAR* InName, EMaterialParameterAssociation InAssociation = EMaterialParameterAssociation::GlobalParameter, int32 InIndex = INDEX_NONE); FMaterialParameterInfo(FName InName = FName(), EMaterialParameterAssociation InAssociation = EMaterialParameterAssociation::GlobalParameter, int32 InIndex = INDEX_NONE);
	UPROPERTY() FName Name; UPROPERTY() TEnumAsByte<EMaterialParameterAssociation> Association; UPROPERTY() int32 Index;
	FString ToString() const; void AppendString(FString& Out) const; friend FArchive& operator<<(FArchive& Ar, FMaterialParameterInfo& Ref); friend bool operator==(const FMaterialParameterInfo& Lhs, const FMaterialParameterInfo& Rhs); friend bool operator!=(const FMaterialParameterInfo& Lhs, const FMaterialParameterInfo& Rhs); friend uint32 GetTypeHash(const FMaterialParameterInfo& Value);
};
struct FMemoryImageMaterialParameterInfo
{
	FMemoryImageMaterialParameterInfo() = default; FMemoryImageMaterialParameterInfo(const FMaterialParameterInfo& Rhs); FMemoryImageMaterialParameterInfo(const FName& InName, EMaterialParameterAssociation InAssociation = EMaterialParameterAssociation::GlobalParameter, int32 InIndex = INDEX_NONE); explicit FMemoryImageMaterialParameterInfo(const TCHAR* InName, EMaterialParameterAssociation InAssociation = EMaterialParameterAssociation::GlobalParameter, int32 InIndex = INDEX_NONE);
	FName GetName() const; FString ToString() const; int32 Index = INDEX_NONE; TEnumAsByte<EMaterialParameterAssociation> Association;
};
struct FHashedMaterialParameterInfo
{
	FHashedMaterialParameterInfo(const FHashedMaterialParameterInfo& Rhs) = default; FHashedMaterialParameterInfo(const FMaterialParameterInfo& Rhs); FHashedMaterialParameterInfo(const FMemoryImageMaterialParameterInfo& Rhs); FHashedMaterialParameterInfo(FName InName = FName(), EMaterialParameterAssociation InAssociation = EMaterialParameterAssociation::GlobalParameter, int32 InIndex = INDEX_NONE); FHashedMaterialParameterInfo(const TCHAR* InName, EMaterialParameterAssociation InAssociation = EMaterialParameterAssociation::GlobalParameter, int32 InIndex = INDEX_NONE);
	FName GetName() const; int32 Index = INDEX_NONE; TEnumAsByte<EMaterialParameterAssociation> Association;
};
