#pragma once
#include "UObject/ObjectMacros.h"
struct FObjectPtr { FObjectPtr(); FObjectPtr(UObject*); UObject* Get() const; };
template<typename T> struct TIsTObjectPtr { enum { Value = false }; };
template<typename T> struct TIsTObjectPtr<TObjectPtr<T>> { enum { Value = true }; };
template<typename T>
struct TObjectPtr
{
	typedef T ElementType;
	TObjectPtr() {} TObjectPtr(TYPE_OF_NULLPTR) {} explicit TObjectPtr(ENoInit) {}
	TObjectPtr(const TObjectPtr&) = default; TObjectPtr(TObjectPtr&&) = default; TObjectPtr& operator=(const TObjectPtr&) = default; TObjectPtr& operator=(TObjectPtr&&) = default;
	template<typename U, std::enable_if_t<!TIsTObjectPtr<std::decay_t<U>>::Value && std::is_convertible_v<U, T*>, int> = 0> TObjectPtr(const U& Object) {}
	template<typename U, std::enable_if_t<!TIsTObjectPtr<std::decay_t<U>>::Value && !std::is_same_v<std::decay_t<U>, std::nullptr_t> && std::is_convertible_v<U, T*>, int> = 0> TObjectPtr& operator=(U&& Object) { return *this; }
	template<typename U, std::enable_if_t<!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>, int> = 0> TObjectPtr(const TObjectPtr<U>& Other) {}
	T* Get() const; T* operator->() const; T& operator*() const; operator T*() const;
	template<typename U, std::enable_if_t<!std::is_same_v<U, T> && std::is_convertible_v<T*, U*>, int> = 0> explicit operator U*() const;
	explicit operator bool() const; bool operator!() const; bool IsResolved() const;
	bool operator==(TYPE_OF_NULLPTR) const;
	template<typename U> bool operator==(const TObjectPtr<U>& Other) const; template<typename U, std::enable_if_t<!TIsTObjectPtr<std::decay_t<U>>::Value && std::is_pointer_v<std::decay_t<U>>, int> = 0> bool operator==(U&& Other) const;
};
template<typename U, typename T, std::enable_if_t<std::is_pointer_v<std::decay_t<U>>, int> = 0> bool operator==(const U& A, const TObjectPtr<T>& B);
template<typename T> uint32 GetTypeHash(const TObjectPtr<T>& ObjectPtr);
template<typename T> T* ToRawPtr(const TObjectPtr<T>& Ptr); template<typename T> T* ToRawPtr(T* Ptr);
template<typename T, typename A> TArray<T*, A>& ToRawPtrTArrayUnsafe(TArray<TObjectPtr<T>, A>& Array);
template<typename T> TArray<T*> ObjectPtrDecay(const TArray<TObjectPtr<T>>& Array); template<typename T> TArray<TObjectPtr<T>>& ObjectPtrWrap(TArray<T*>& Array); template<typename T> const TArray<TObjectPtr<T>>& ObjectPtrWrap(const TArray<T*>& Array);
template<typename T> TObjectPtr<T> MakeObjectPtr(T* Object);
template<typename T> FArchive& operator<<(FArchive& Ar, TObjectPtr<T>& V);
