#pragma once
#include "UObject/ObjectPtr.h"
struct FWeakObjectPtr { FWeakObjectPtr(); FWeakObjectPtr(const UObject*); UObject* Get() const; bool IsValid() const; void Reset(); bool operator==(const FWeakObjectPtr&) const; };
uint32 GetTypeHash(const FWeakObjectPtr&);
template<typename T> struct TStrongObjectPtr;
template<typename T>
struct TWeakObjectPtr
{
	typedef T ElementType;
	TWeakObjectPtr() {} TWeakObjectPtr(TYPE_OF_NULLPTR) {} TWeakObjectPtr(const TWeakObjectPtr&) = default; TWeakObjectPtr& operator=(const TWeakObjectPtr&) = default;
	template<typename U, std::enable_if_t<std::is_convertible_v<U, T*> && !std::is_same_v<std::decay_t<U>, std::nullptr_t>, int> = 0> TWeakObjectPtr(U Object) {}
	template<typename U, std::enable_if_t<std::is_convertible_v<U*, T*> && !std::is_same_v<U, T>, int> = 0> TWeakObjectPtr(const TWeakObjectPtr<U>& Other) {}
	template<typename U, std::enable_if_t<std::is_convertible_v<U, T*>, int> = 0> TWeakObjectPtr& operator=(U Object) { return *this; }
	void Reset(); T* Get() const; T* Get(bool bEvenIfPendingKill) const; T* GetEvenIfUnreachable() const; T& operator*() const; T* operator->() const; bool IsValid() const; bool IsValid(bool bEvenIfPendingKill, bool bThreadsafeTest = false) const; bool IsStale(bool bIncludingIfPendingKill = true, bool bThreadsafeTest = false) const; bool IsExplicitlyNull() const; explicit operator bool() const; bool operator!() const; TStrongObjectPtr<T> Pin() const;
	bool operator==(TYPE_OF_NULLPTR) const; template<typename U> bool operator==(const TWeakObjectPtr<U>& Rhs) const; template<typename U, std::enable_if_t<std::is_convertible_v<U, const volatile void*> || TIsTObjectPtr<U>::Value, int> = 0> bool operator==(const U& Rhs) const;
};
template<typename U, typename T, std::enable_if_t<std::is_pointer_v<U>, int> = 0> bool operator==(const U& A, const TWeakObjectPtr<T>& B);
template<typename T> uint32 GetTypeHash(const TWeakObjectPtr<T>& WeakObjectPtr);
template<typename T> TWeakObjectPtr<std::remove_cv_t<T>> MakeWeakObjectPtr(T* Ptr); template<typename T> TWeakObjectPtr<T> MakeWeakObjectPtr(TObjectPtr<T> Ptr);
template<typename T> FArchive& operator<<(FArchive& Ar, TWeakObjectPtr<T>& V);
typedef TWeakObjectPtr<UObject> FWeakObjectPtr_Stub;
