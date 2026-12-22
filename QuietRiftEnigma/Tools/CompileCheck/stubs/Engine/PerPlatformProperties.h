#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
template<typename _StructType, typename _ValueType, EName _BasePropertyName> struct TPerPlatformProperty_Stub { typedef _ValueType ValueType; typedef _StructType StructType; _ValueType GetValue() const; _ValueType GetDefault() const; };
struct FPerPlatformInt { UE_STUB_STRUCT(FPerPlatformInt) UPROPERTY() int32 Default; UPROPERTY() TMap<FName, int32> PerPlatform; FPerPlatformInt(); FPerPlatformInt(int32 InDefaultValue); int32 GetValue() const; int32 GetDefault() const; int32 GetValueForPlatform(FName PlatformName) const; };
struct FFreezablePerPlatformInt { int32 Default; FFreezablePerPlatformInt(); FFreezablePerPlatformInt(int32 InDefaultValue); int32 GetValue() const; };
struct FPerPlatformFloat { UE_STUB_STRUCT(FPerPlatformFloat) UPROPERTY() float Default; UPROPERTY() TMap<FName, float> PerPlatform; FPerPlatformFloat(); FPerPlatformFloat(float InDefaultValue); float GetValue() const; float GetDefault() const; float GetValueForPlatform(FName PlatformName) const; };
struct FPerPlatformBool { UE_STUB_STRUCT(FPerPlatformBool) UPROPERTY() bool Default; UPROPERTY() TMap<FName, bool> PerPlatform; FPerPlatformBool(); FPerPlatformBool(bool InDefaultValue); bool GetValue() const; bool GetDefault() const; bool GetValueForPlatform(FName PlatformName) const; };
