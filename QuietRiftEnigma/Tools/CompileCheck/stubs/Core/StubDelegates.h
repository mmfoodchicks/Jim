// Native and dynamic delegates with the engine's binding rules.
#pragma once
#include "StubString.h"

class UObject;
template<typename T> struct TWeakObjectPtr;
class FDelegateHandle
{
public:
	enum EGenerateNewHandleType { GenerateNewHandle };
	FDelegateHandle(); explicit FDelegateHandle(EGenerateNewHandleType); bool IsValid() const; void Reset(); bool operator==(const FDelegateHandle&) const; bool operator!=(const FDelegateHandle&) const;
};
uint32 GetTypeHash(const FDelegateHandle&);

namespace UE::Stub
{
	// UObject-bound delegates refuse other classes, as the engine's static_asserts do.
	template<typename U> constexpr bool TIsUObjectV = std::is_convertible_v<const U*, const UObject*>;
	template<typename Ret, typename F, typename... A> void CheckCall() { static_assert(std::is_invocable_r_v<Ret, F&, A...>, "functor does not match the delegate signature"); }
}

struct FDefaultDelegateUserPolicy {}; struct FDefaultTSDelegateUserPolicy {};
template<typename Sig, typename UserPolicy = FDefaultDelegateUserPolicy> class TDelegate;
template<typename RetValType, typename... ParamTypes, typename UserPolicy>
class TDelegate<RetValType(ParamTypes...), UserPolicy>
{
public:
	typedef RetValType RetType; typedef RetValType TFuncType(ParamTypes...);
	// Not deduced, like the engine's TMemFunPtrType<...>::Type: a derived object may bind an inherited method.
	template<typename UserClass, typename... VarTypes> using TMethodPtr = std::type_identity_t<RetValType (UserClass::*)(ParamTypes..., VarTypes...)>;
	template<typename UserClass, typename... VarTypes> using TConstMethodPtr = std::type_identity_t<RetValType (UserClass::*)(ParamTypes..., VarTypes...) const>;
	template<typename... VarTypes> using TFuncPtr = RetValType (*)(ParamTypes..., VarTypes...);
	TDelegate(); TDelegate(TYPE_OF_NULLPTR); TDelegate(const TDelegate&); TDelegate(TDelegate&&); TDelegate& operator=(const TDelegate&); TDelegate& operator=(TDelegate&&);

	template<typename... VarTypes> static TDelegate CreateStatic(TFuncPtr<std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename FunctorType, typename... VarTypes> static TDelegate CreateLambda(FunctorType&& InFunctor, VarTypes&&... Vars) { UE::Stub::CheckCall<RetValType, std::decay_t<FunctorType>, ParamTypes..., std::decay_t<VarTypes>&...>(); return TDelegate(); }
	template<typename UserClass, typename FunctorType, typename... VarTypes> static TDelegate CreateWeakLambda(UserClass* InUserObject, FunctorType&& InFunctor, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "CreateWeakLambda needs a UObject"); UE::Stub::CheckCall<RetValType, std::decay_t<FunctorType>, ParamTypes..., std::decay_t<VarTypes>&...>(); return TDelegate(); }
	template<typename UserClass, typename... VarTypes> static TDelegate CreateRaw(UserClass* InUserObject, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(!UE::Stub::TIsUObjectV<UserClass>, "CreateRaw cannot bind a UObject"); return TDelegate(); }
	template<typename UserClass, typename... VarTypes> static TDelegate CreateRaw(const UserClass* InUserObject, TConstMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(!UE::Stub::TIsUObjectV<UserClass>, "CreateRaw cannot bind a UObject"); return TDelegate(); }
	template<typename UserClass, typename... VarTypes> static TDelegate CreateSP(UserClass* InUserObject, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> static TDelegate CreateSP(const UserClass* InUserObject, TConstMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, ESPMode Mode, typename... VarTypes> static TDelegate CreateSP(const TSharedRef<UserClass, Mode>& InUserObjectRef, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> static TDelegate CreateUObject(UserClass* InUserObject, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "CreateUObject needs a UObject"); return TDelegate(); }
	template<typename UserClass, typename... VarTypes> static TDelegate CreateUObject(const UserClass* InUserObject, TConstMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "CreateUObject needs a UObject"); return TDelegate(); }
	template<typename UObjectTemplate, typename... VarTypes> static TDelegate CreateUFunction(UObjectTemplate* InUserObject, const FName& InFunctionName, VarTypes&&... Vars);

	template<typename... VarTypes> void BindStatic(TFuncPtr<std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename FunctorType, typename... VarTypes> void BindLambda(FunctorType&& InFunctor, VarTypes&&... Vars) { *this = CreateLambda((FunctorType&&)InFunctor, (VarTypes&&)Vars...); }
	template<typename UserClass, typename FunctorType, typename... VarTypes> void BindWeakLambda(UserClass* InUserObject, FunctorType&& InFunctor, VarTypes&&... Vars) { *this = CreateWeakLambda(InUserObject, (FunctorType&&)InFunctor, (VarTypes&&)Vars...); }
	template<typename UserClass, typename... VarTypes> void BindRaw(UserClass* InUserObject, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(!UE::Stub::TIsUObjectV<UserClass>, "BindRaw cannot bind a UObject"); }
	template<typename UserClass, typename... VarTypes> void BindRaw(const UserClass* InUserObject, TConstMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> void BindSP(UserClass* InUserObject, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> void BindSP(const UserClass* InUserObject, TConstMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> void BindUObject(UserClass* InUserObject, TMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "BindUObject needs a UObject"); }
	template<typename UserClass, typename... VarTypes> void BindUObject(const UserClass* InUserObject, TConstMethodPtr<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "BindUObject needs a UObject"); }
	template<typename UObjectTemplate, typename... VarTypes> void BindUFunction(UObjectTemplate* InUserObject, const FName& InFunctionName, VarTypes&&... Vars);

	RetValType Execute(ParamTypes... Params) const; bool ExecuteIfBound(ParamTypes... Params) const; bool IsBound() const; bool IsBoundToObject(const void* InUserObject) const; void Unbind(); FDelegateHandle GetHandle() const; UObject* GetUObject() const;
};

template<typename Sig, typename UserPolicy = FDefaultDelegateUserPolicy> class TMulticastDelegate;
template<typename... ParamTypes, typename UserPolicy>
class TMulticastDelegate<void(ParamTypes...), UserPolicy>
{
public:
	typedef TDelegate<void(ParamTypes...), UserPolicy> FDelegate;
	template<typename U, typename... V> using TM = typename FDelegate::template TMethodPtr<U, V...>;
	template<typename U, typename... V> using TCM = typename FDelegate::template TConstMethodPtr<U, V...>;
	FDelegateHandle Add(FDelegate&& InNewDelegate); FDelegateHandle Add(const FDelegate& InNewDelegate);
	template<typename... VarTypes> FDelegateHandle AddStatic(typename FDelegate::template TFuncPtr<std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename FunctorType, typename... VarTypes> FDelegateHandle AddLambda(FunctorType&& InFunctor, VarTypes&&... Vars) { FDelegate::CreateLambda((FunctorType&&)InFunctor, (VarTypes&&)Vars...); return {}; }
	template<typename UserClass, typename FunctorType, typename... VarTypes> FDelegateHandle AddWeakLambda(UserClass* InUserObject, FunctorType&& InFunctor, VarTypes&&... Vars) { FDelegate::CreateWeakLambda(InUserObject, (FunctorType&&)InFunctor, (VarTypes&&)Vars...); return {}; }
	template<typename UserClass, typename... VarTypes> FDelegateHandle AddRaw(UserClass* InUserObject, TM<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(!UE::Stub::TIsUObjectV<UserClass>, "AddRaw cannot bind a UObject"); return {}; }
	template<typename UserClass, typename... VarTypes> FDelegateHandle AddRaw(const UserClass* InUserObject, TCM<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> FDelegateHandle AddSP(UserClass* InUserObject, TM<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars);
	template<typename UserClass, typename... VarTypes> FDelegateHandle AddUObject(UserClass* InUserObject, TM<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "AddUObject needs a UObject"); return {}; }
	template<typename UserClass, typename... VarTypes> FDelegateHandle AddUObject(const UserClass* InUserObject, TCM<UserClass, std::decay_t<VarTypes>...> InFunc, VarTypes&&... Vars) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "AddUObject needs a UObject"); return {}; }
	template<typename UObjectTemplate, typename... VarTypes> FDelegateHandle AddUFunction(UObjectTemplate* InUserObject, const FName& InFunctionName, VarTypes&&... Vars);
	bool Remove(FDelegateHandle Handle); int32 RemoveAll(const void* InUserObject); void Clear(); bool IsBound() const; bool IsBoundToObject(void const* InUserObject) const;
	void Broadcast(ParamTypes... Params) const;
};
template<typename Owner, typename... P> class TStubEvent : public TMulticastDelegate<void(P...)> { friend Owner; };

typedef TDelegate<void()> FSimpleDelegate;
typedef TMulticastDelegate<void()> FSimpleMulticastDelegate;

#define DECLARE_DELEGATE(DelegateName) typedef TDelegate<void()> DelegateName;
#define DECLARE_DELEGATE_OneParam(DelegateName, P1) typedef TDelegate<void(P1)> DelegateName;
#define DECLARE_DELEGATE_TwoParams(DelegateName, P1, P2) typedef TDelegate<void(P1, P2)> DelegateName;
#define DECLARE_DELEGATE_ThreeParams(DelegateName, P1, P2, P3) typedef TDelegate<void(P1, P2, P3)> DelegateName;
#define DECLARE_DELEGATE_FourParams(DelegateName, P1, P2, P3, P4) typedef TDelegate<void(P1, P2, P3, P4)> DelegateName;
#define DECLARE_DELEGATE_FiveParams(DelegateName, P1, P2, P3, P4, P5) typedef TDelegate<void(P1, P2, P3, P4, P5)> DelegateName;
#define DECLARE_DELEGATE_SixParams(DelegateName, P1, P2, P3, P4, P5, P6) typedef TDelegate<void(P1, P2, P3, P4, P5, P6)> DelegateName;
#define DECLARE_DELEGATE_SevenParams(DelegateName, P1, P2, P3, P4, P5, P6, P7) typedef TDelegate<void(P1, P2, P3, P4, P5, P6, P7)> DelegateName;
#define DECLARE_DELEGATE_EightParams(DelegateName, P1, P2, P3, P4, P5, P6, P7, P8) typedef TDelegate<void(P1, P2, P3, P4, P5, P6, P7, P8)> DelegateName;
#define DECLARE_DELEGATE_NineParams(DelegateName, P1, P2, P3, P4, P5, P6, P7, P8, P9) typedef TDelegate<void(P1, P2, P3, P4, P5, P6, P7, P8, P9)> DelegateName;
#define DECLARE_DELEGATE_RetVal(R, DelegateName) typedef TDelegate<R()> DelegateName;
#define DECLARE_DELEGATE_RetVal_OneParam(R, DelegateName, P1) typedef TDelegate<R(P1)> DelegateName;
#define DECLARE_DELEGATE_RetVal_TwoParams(R, DelegateName, P1, P2) typedef TDelegate<R(P1, P2)> DelegateName;
#define DECLARE_DELEGATE_RetVal_ThreeParams(R, DelegateName, P1, P2, P3) typedef TDelegate<R(P1, P2, P3)> DelegateName;
#define DECLARE_DELEGATE_RetVal_FourParams(R, DelegateName, P1, P2, P3, P4) typedef TDelegate<R(P1, P2, P3, P4)> DelegateName;
#define DECLARE_DELEGATE_RetVal_FiveParams(R, DelegateName, P1, P2, P3, P4, P5) typedef TDelegate<R(P1, P2, P3, P4, P5)> DelegateName;
#define DECLARE_DELEGATE_RetVal_SixParams(R, DelegateName, P1, P2, P3, P4, P5, P6) typedef TDelegate<R(P1, P2, P3, P4, P5, P6)> DelegateName;
#define DECLARE_DELEGATE_RetVal_SevenParams(R, DelegateName, P1, P2, P3, P4, P5, P6, P7) typedef TDelegate<R(P1, P2, P3, P4, P5, P6, P7)> DelegateName;
#define DECLARE_DELEGATE_RetVal_EightParams(R, DelegateName, P1, P2, P3, P4, P5, P6, P7, P8) typedef TDelegate<R(P1, P2, P3, P4, P5, P6, P7, P8)> DelegateName;
#define DECLARE_DELEGATE_RetVal_NineParams(R, DelegateName, P1, P2, P3, P4, P5, P6, P7, P8, P9) typedef TDelegate<R(P1, P2, P3, P4, P5, P6, P7, P8, P9)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE(DelegateName) typedef TMulticastDelegate<void()> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_OneParam(DelegateName, P1) typedef TMulticastDelegate<void(P1)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_TwoParams(DelegateName, P1, P2) typedef TMulticastDelegate<void(P1, P2)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_ThreeParams(DelegateName, P1, P2, P3) typedef TMulticastDelegate<void(P1, P2, P3)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_FourParams(DelegateName, P1, P2, P3, P4) typedef TMulticastDelegate<void(P1, P2, P3, P4)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_FiveParams(DelegateName, P1, P2, P3, P4, P5) typedef TMulticastDelegate<void(P1, P2, P3, P4, P5)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_SixParams(DelegateName, P1, P2, P3, P4, P5, P6) typedef TMulticastDelegate<void(P1, P2, P3, P4, P5, P6)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_SevenParams(DelegateName, P1, P2, P3, P4, P5, P6, P7) typedef TMulticastDelegate<void(P1, P2, P3, P4, P5, P6, P7)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_EightParams(DelegateName, P1, P2, P3, P4, P5, P6, P7, P8) typedef TMulticastDelegate<void(P1, P2, P3, P4, P5, P6, P7, P8)> DelegateName;
#define DECLARE_MULTICAST_DELEGATE_NineParams(DelegateName, P1, P2, P3, P4, P5, P6, P7, P8, P9) typedef TMulticastDelegate<void(P1, P2, P3, P4, P5, P6, P7, P8, P9)> DelegateName;
#define DECLARE_TS_MULTICAST_DELEGATE(DelegateName) typedef TMulticastDelegate<void(), FDefaultTSDelegateUserPolicy> DelegateName;
#define DECLARE_TS_MULTICAST_DELEGATE_OneParam(DelegateName, P1) typedef TMulticastDelegate<void(P1), FDefaultTSDelegateUserPolicy> DelegateName;
#define DECLARE_TS_MULTICAST_DELEGATE_TwoParams(DelegateName, P1, P2) typedef TMulticastDelegate<void(P1, P2), FDefaultTSDelegateUserPolicy> DelegateName;
#define DECLARE_TS_MULTICAST_DELEGATE_ThreeParams(DelegateName, P1, P2, P3) typedef TMulticastDelegate<void(P1, P2, P3), FDefaultTSDelegateUserPolicy> DelegateName;
#define DECLARE_TS_MULTICAST_DELEGATE_FourParams(DelegateName, P1, P2, P3, P4) typedef TMulticastDelegate<void(P1, P2, P3, P4), FDefaultTSDelegateUserPolicy> DelegateName;
#define DECLARE_EVENT(OwningType, EventName) typedef TStubEvent<OwningType> EventName;
#define DECLARE_EVENT_OneParam(OwningType, EventName, P1) typedef TStubEvent<OwningType, P1> EventName;
#define DECLARE_EVENT_TwoParams(OwningType, EventName, P1, P2) typedef TStubEvent<OwningType, P1, P2> EventName;
#define DECLARE_EVENT_ThreeParams(OwningType, EventName, P1, P2, P3) typedef TStubEvent<OwningType, P1, P2, P3> EventName;
#define DECLARE_EVENT_FourParams(OwningType, EventName, P1, P2, P3, P4) typedef TStubEvent<OwningType, P1, P2, P3, P4> EventName;
#define DECLARE_EVENT_FiveParams(OwningType, EventName, P1, P2, P3, P4, P5) typedef TStubEvent<OwningType, P1, P2, P3, P4, P5> EventName;
#define DECLARE_EVENT_SixParams(OwningType, EventName, P1, P2, P3, P4, P5, P6) typedef TStubEvent<OwningType, P1, P2, P3, P4, P5, P6> EventName;
#define DECLARE_EVENT_SevenParams(OwningType, EventName, P1, P2, P3, P4, P5, P6, P7) typedef TStubEvent<OwningType, P1, P2, P3, P4, P5, P6, P7> EventName;
#define DECLARE_EVENT_EightParams(OwningType, EventName, P1, P2, P3, P4, P5, P6, P7, P8) typedef TStubEvent<OwningType, P1, P2, P3, P4, P5, P6, P7, P8> EventName;
#define DECLARE_EVENT_NineParams(OwningType, EventName, P1, P2, P3, P4, P5, P6, P7, P8, P9) typedef TStubEvent<OwningType, P1, P2, P3, P4, P5, P6, P7, P8, P9> EventName;

// ── Dynamic delegates ────────────────────────────────────────────────────
class FScriptDelegate { public: void BindUFunction(UObject* InObject, const FName& InFunctionName); bool IsBound() const; bool IsBoundToObject(void const* InUserObject) const; void Unbind(); void Clear(); UObject* GetUObject(); const UObject* GetUObject() const; FName GetFunctionName() const; bool operator==(const FScriptDelegate&) const; };
class FMulticastScriptDelegate { public: bool IsBound() const; bool Contains(const FScriptDelegate&) const; bool Contains(const UObject*, FName) const; void Add(const FScriptDelegate&); void AddUnique(const FScriptDelegate&); void Remove(const FScriptDelegate&); void Remove(const UObject*, FName); void RemoveAll(const UObject*); void Clear(); TArray<UObject*> GetAllObjects() const; };
template<typename Sig> class TStubDynamicDelegate;
template<typename Ret, typename... P> class TStubDynamicDelegate<Ret(P...)> : public FScriptDelegate
{
public:
	template<typename UserClass> void __Internal_BindDynamic(UserClass* InUserObject, std::type_identity_t<Ret (UserClass::*)(P...)> InMethodPtr, FName InFunctionName) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "BindDynamic needs a UObject"); }
	Ret Execute(P... Params) const; bool ExecuteIfBound(P... Params) const;
};
template<typename Sig> class TStubDynamicMulticastDelegate;
template<typename... P> class TStubDynamicMulticastDelegate<void(P...)> : public FMulticastScriptDelegate
{
public:
	typedef TStubDynamicDelegate<void(P...)> FDelegate;
	template<typename U> using TPtr = void (U::*)(P...);
	template<typename UserClass> bool __Internal_IsAlreadyBound(UserClass* InUserObject, std::type_identity_t<TPtr<UserClass>> InMethodPtr, FName InFunctionName) const;
	template<typename UserClass> void __Internal_AddDynamic(UserClass* InUserObject, std::type_identity_t<TPtr<UserClass>> InMethodPtr, FName InFunctionName) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "AddDynamic needs a UObject"); }
	template<typename UserClass> void __Internal_AddUniqueDynamic(UserClass* InUserObject, std::type_identity_t<TPtr<UserClass>> InMethodPtr, FName InFunctionName) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "AddUniqueDynamic needs a UObject"); }
	template<typename UserClass> void __Internal_RemoveDynamic(UserClass* InUserObject, std::type_identity_t<TPtr<UserClass>> InMethodPtr, FName InFunctionName) { static_assert(UE::Stub::TIsUObjectV<UserClass>, "RemoveDynamic needs a UObject"); }
	void Broadcast(P... Params) const;
};
#define STATIC_FUNCTION_FNAME(str) FName(str)
#define BindDynamic(UserObject, FuncName) __Internal_BindDynamic(UserObject, FuncName, STATIC_FUNCTION_FNAME(TEXT(#FuncName)))
#define AddDynamic(UserObject, FuncName) __Internal_AddDynamic(UserObject, FuncName, STATIC_FUNCTION_FNAME(TEXT(#FuncName)))
#define AddUniqueDynamic(UserObject, FuncName) __Internal_AddUniqueDynamic(UserObject, FuncName, STATIC_FUNCTION_FNAME(TEXT(#FuncName)))
#define RemoveDynamic(UserObject, FuncName) __Internal_RemoveDynamic(UserObject, FuncName, STATIC_FUNCTION_FNAME(TEXT(#FuncName)))
#define IsAlreadyBound(UserObject, FuncName) __Internal_IsAlreadyBound(UserObject, FuncName, STATIC_FUNCTION_FNAME(TEXT(#FuncName)))

#define UE_STUB_DYN(DelegateName, ...) class DelegateName : public TStubDynamicDelegate<__VA_ARGS__> { };
#define UE_STUB_DYNM(DelegateName, ...) class DelegateName : public TStubDynamicMulticastDelegate<__VA_ARGS__> { };
#define DECLARE_DYNAMIC_DELEGATE(D) UE_STUB_DYN(D, void())
#define DECLARE_DYNAMIC_DELEGATE_OneParam(D, T1, N1) UE_STUB_DYN(D, void(T1))
#define DECLARE_DYNAMIC_DELEGATE_TwoParams(D, T1, N1, T2, N2) UE_STUB_DYN(D, void(T1, T2))
#define DECLARE_DYNAMIC_DELEGATE_ThreeParams(D, T1, N1, T2, N2, T3, N3) UE_STUB_DYN(D, void(T1, T2, T3))
#define DECLARE_DYNAMIC_DELEGATE_FourParams(D, T1, N1, T2, N2, T3, N3, T4, N4) UE_STUB_DYN(D, void(T1, T2, T3, T4))
#define DECLARE_DYNAMIC_DELEGATE_FiveParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5) UE_STUB_DYN(D, void(T1, T2, T3, T4, T5))
#define DECLARE_DYNAMIC_DELEGATE_SixParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6) UE_STUB_DYN(D, void(T1, T2, T3, T4, T5, T6))
#define DECLARE_DYNAMIC_DELEGATE_SevenParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7) UE_STUB_DYN(D, void(T1, T2, T3, T4, T5, T6, T7))
#define DECLARE_DYNAMIC_DELEGATE_EightParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7, T8, N8) UE_STUB_DYN(D, void(T1, T2, T3, T4, T5, T6, T7, T8))
#define DECLARE_DYNAMIC_DELEGATE_NineParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7, T8, N8, T9, N9) UE_STUB_DYN(D, void(T1, T2, T3, T4, T5, T6, T7, T8, T9))
#define DECLARE_DYNAMIC_DELEGATE_RetVal(R, D) UE_STUB_DYN(D, R())
#define DECLARE_DYNAMIC_DELEGATE_RetVal_OneParam(R, D, T1, N1) UE_STUB_DYN(D, R(T1))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_TwoParams(R, D, T1, N1, T2, N2) UE_STUB_DYN(D, R(T1, T2))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_ThreeParams(R, D, T1, N1, T2, N2, T3, N3) UE_STUB_DYN(D, R(T1, T2, T3))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_FourParams(R, D, T1, N1, T2, N2, T3, N3, T4, N4) UE_STUB_DYN(D, R(T1, T2, T3, T4))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_FiveParams(R, D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5) UE_STUB_DYN(D, R(T1, T2, T3, T4, T5))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_SixParams(R, D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6) UE_STUB_DYN(D, R(T1, T2, T3, T4, T5, T6))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_SevenParams(R, D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7) UE_STUB_DYN(D, R(T1, T2, T3, T4, T5, T6, T7))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_EightParams(R, D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7, T8, N8) UE_STUB_DYN(D, R(T1, T2, T3, T4, T5, T6, T7, T8))
#define DECLARE_DYNAMIC_DELEGATE_RetVal_NineParams(R, D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7, T8, N8, T9, N9) UE_STUB_DYN(D, R(T1, T2, T3, T4, T5, T6, T7, T8, T9))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE(D) UE_STUB_DYNM(D, void())
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(D, T1, N1) UE_STUB_DYNM(D, void(T1))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(D, T1, N1, T2, N2) UE_STUB_DYNM(D, void(T1, T2))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(D, T1, N1, T2, N2, T3, N3) UE_STUB_DYNM(D, void(T1, T2, T3))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(D, T1, N1, T2, N2, T3, N3, T4, N4) UE_STUB_DYNM(D, void(T1, T2, T3, T4))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5) UE_STUB_DYNM(D, void(T1, T2, T3, T4, T5))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_SixParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6) UE_STUB_DYNM(D, void(T1, T2, T3, T4, T5, T6))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_SevenParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7) UE_STUB_DYNM(D, void(T1, T2, T3, T4, T5, T6, T7))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_EightParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7, T8, N8) UE_STUB_DYNM(D, void(T1, T2, T3, T4, T5, T6, T7, T8))
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_NineParams(D, T1, N1, T2, N2, T3, N3, T4, N4, T5, N5, T6, N6, T7, N7, T8, N8, T9, N9) UE_STUB_DYNM(D, void(T1, T2, T3, T4, T5, T6, T7, T8, T9))
#define DECLARE_DYNAMIC_MULTICAST_SPARSE_DELEGATE_StubSparse(D, ...) UE_STUB_DYNM(D, void(__VA_ARGS__))
