#pragma once
#include "UObject/Class.h"
#include "Templates/SubclassOf.h"
namespace UE::Stub { template<typename From, typename To> using TCopyConst = std::conditional_t<std::is_const_v<From>, const To, To>; }
template<typename To, typename From> UE::Stub::TCopyConst<From, To>* Cast(From* Src) { static_assert(sizeof(From) > 0 && sizeof(To) > 0, "Cast between incomplete types"); static_assert(std::is_base_of_v<UObjectBase, std::remove_cv_t<From>> || std::is_polymorphic_v<From>, "Cast needs a UObject or interface"); return nullptr; }
template<typename To, typename From> UE::Stub::TCopyConst<From, To>* Cast(const TObjectPtr<From>& Src) { return Cast<To>(Src.Get()); }
template<typename To, typename From> UE::Stub::TCopyConst<From, To>* Cast(const TWeakObjectPtr<From>& Src) { return Cast<To>(Src.Get()); }
template<typename To, typename From> UE::Stub::TCopyConst<From, To>* CastChecked(From* Src, ECastCheckedType::Type CheckType = ECastCheckedType::NullChecked) { static_assert(sizeof(From) > 0 && sizeof(To) > 0, "Cast between incomplete types"); return nullptr; }
template<typename To, typename From> UE::Stub::TCopyConst<From, To>* CastChecked(const TObjectPtr<From>& Src, ECastCheckedType::Type CheckType = ECastCheckedType::NullChecked) { return CastChecked<To>(Src.Get()); }
template<typename To, typename From> UE::Stub::TCopyConst<From, To>* ExactCast(From* Src); template<typename To, typename From> TSubclassOf<To> CastClass_Stub(From*);
template<class T> bool Implements_Stub(const UObject*);
