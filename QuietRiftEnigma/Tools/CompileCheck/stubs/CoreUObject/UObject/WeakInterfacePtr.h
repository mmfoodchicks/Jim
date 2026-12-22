#pragma once
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/ScriptInterface.h"
template<class T> struct TWeakInterfacePtr
{
	using ElementType = T; using UObjectType = UObject;
	TWeakInterfacePtr() = default; TWeakInterfacePtr(TYPE_OF_NULLPTR) {} TWeakInterfacePtr(const TWeakInterfacePtr& Other) = default; TWeakInterfacePtr(TWeakInterfacePtr&& Other) = default; TWeakInterfacePtr(T* Interface); TWeakInterfacePtr(const TScriptInterface<T>& ScriptInterface); template<typename U, std::enable_if_t<std::is_convertible_v<U, const UObject*> && !std::is_convertible_v<U, T*>, int> = 0> TWeakInterfacePtr(U&& Object);
	void Reset(); bool IsValid(bool bEvenIfPendingKill, bool bThreadsafeTest = false) const; bool IsValid() const; bool IsStale(bool bEvenIfPendingKill = false, bool bThreadsafeTest = false) const; T* operator->() const; T& operator*() const; T* Get() const; UObject* GetObject() const; TScriptInterface<T> ToScriptInterface() const; TWeakObjectPtr<UObject> GetWeakObjectPtr() const;
	TWeakInterfacePtr& operator=(const TWeakInterfacePtr& Other) = default; TWeakInterfacePtr& operator=(TWeakInterfacePtr&& Other) = default; TWeakInterfacePtr<T>& operator=(T* Other); TWeakInterfacePtr<T>& operator=(const TScriptInterface<T>& Other); bool operator==(const TWeakInterfacePtr<T>& Other) const; bool operator==(TYPE_OF_NULLPTR) const;
private:
	T* InterfaceInstance; TWeakObjectPtr<UObject> ObjectInstance;
};
