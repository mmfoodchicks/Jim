#pragma once
#include "CoreMinimal.h"
#include "UObject/UnrealType.h"
#include "UObject/CoreNet.h"
class AActor; class UActorChannel; class UClass;
struct FDoRepLifetimeParams { ELifetimeCondition Condition = COND_None; ELifetimeRepNotifyCondition RepNotifyCondition = REPNOTIFY_OnChanged; bool bIsPushBased = false; };
namespace NetworkingPrivate { struct FRepPropertyDescriptor { FRepPropertyDescriptor(const FProperty* Property); FRepPropertyDescriptor(const TCHAR* InPropertyName, const int32 InRepIndex, const int32 InArrayDim); const TCHAR* PropertyName; const int32 RepIndex; const int32 ArrayDim; private: void* operator new(size_t) = delete; void* operator new[](size_t) = delete; void operator delete(void*) = delete; void operator delete[](void*) = delete; }; }
FProperty* GetReplicatedProperty(const UClass* CallingClass, const UClass* PropClass, const FName& PropName); bool ValidateReplicatedClassInheritance(const UClass* CallingClass, const UClass* PropClass, const TCHAR* PropertyName);
void RegisterReplicatedLifetimeProperty(const FProperty* ReplicatedProperty, TArray<FLifetimeProperty>& OutLifetimeProps, const FDoRepLifetimeParams& Params); void RegisterReplicatedLifetimeProperty(const NetworkingPrivate::FRepPropertyDescriptor& PropertyDescriptor, TArray<FLifetimeProperty>& OutLifetimeProps, const FDoRepLifetimeParams& Params);
void ResetReplicatedLifetimeProperty(const UClass* ThisClass, const UClass* PropertyClass, FName PropertyName, ELifetimeCondition LifetimeCondition, TArray<FLifetimeProperty>& OutLifetimeProps); void ResetReplicatedLifetimeProperty(const UClass* ThisClass, const UClass* PropertyClass, FName PropertyName, const FDoRepLifetimeParams& Params, TArray<FLifetimeProperty>& OutLifetimeProps);
void ResetReplicatedLifetimeProperty(const NetworkingPrivate::FRepPropertyDescriptor& PropertyDescriptor, ELifetimeCondition LifetimeCondition, TArray<FLifetimeProperty>& OutLifetimeProps); void ResetReplicatedLifetimeProperty(const NetworkingPrivate::FRepPropertyDescriptor& PropertyDescriptor, const FDoRepLifetimeParams& Params, TArray<FLifetimeProperty>& OutLifetimeProps);
void DisableReplicatedLifetimeProperty(const UClass* ThisClass, const UClass* PropertyClass, FName PropertyName, TArray<FLifetimeProperty>& OutLifetimeProps);
namespace UE::Net { bool IsPropertyReplicated(const FProperty& Property); }
template<typename RealPropertyType> FDoRepLifetimeParams FixupParams(const FDoRepLifetimeParams& Params) { return Params; }
#define DOREPLIFETIME_WITH_PARAMS(c,v,params) { FProperty* ReplicatedProperty = GetReplicatedProperty(StaticClass(), c::StaticClass(), GET_MEMBER_NAME_CHECKED(c,v)); RegisterReplicatedLifetimeProperty(ReplicatedProperty, OutLifetimeProps, FixupParams<decltype(c::v)>(params)); }
// The engine reads c::ENetFields_Private::v here, which UnrealHeaderTool generates.
#define DOREPLIFETIME_WITH_PARAMS_FAST(c,v,params) { static const bool bIsValid_##c_##v = ValidateReplicatedClassInheritance(StaticClass(), c::StaticClass(), TEXT(#v)); const TCHAR* DoRepPropertyName_##c_##v(TEXT(#v)); const NetworkingPrivate::FRepPropertyDescriptor PropertyDescriptor_##c_##v(DoRepPropertyName_##c_##v, (int32)sizeof(c::v), 1); RegisterReplicatedLifetimeProperty(PropertyDescriptor_##c_##v, OutLifetimeProps, FixupParams<decltype(c::v)>(params)); }
#define DOREPLIFETIME(c,v) DOREPLIFETIME_WITH_PARAMS(c,v,FDoRepLifetimeParams())
#define DOREPLIFETIME_CONDITION(c,v,cond) { FDoRepLifetimeParams LocalDoRepParams; LocalDoRepParams.Condition = cond; DOREPLIFETIME_WITH_PARAMS(c,v,LocalDoRepParams); }
#define DOREPLIFETIME_CONDITION_NOTIFY(c,v,cond,rncond) { FDoRepLifetimeParams LocalDoRepParams; LocalDoRepParams.Condition = cond; LocalDoRepParams.RepNotifyCondition = rncond; DOREPLIFETIME_WITH_PARAMS(c,v,LocalDoRepParams); }
#define DISABLE_REPLICATED_PROPERTY(c,v) DisableReplicatedLifetimeProperty(StaticClass(), c::StaticClass(), GET_MEMBER_NAME_CHECKED(c,v), OutLifetimeProps);
#define RESET_REPLIFETIME_CONDITION(c,v,cond) ResetReplicatedLifetimeProperty(StaticClass(), c::StaticClass(), GET_MEMBER_NAME_CHECKED(c,v), cond, OutLifetimeProps);
#define RESET_REPLIFETIME(c,v) RESET_REPLIFETIME_CONDITION(c, v, COND_None)
#define DOREPLIFETIME_ACTIVE_OVERRIDE(c,v,active) { static FProperty* sp##v = GetReplicatedProperty(StaticClass(), c::StaticClass(), GET_MEMBER_NAME_CHECKED(c,v)); ChangedPropertyTracker.SetCustomIsActiveOverride(this, sp##v->RepIndex, active); }
