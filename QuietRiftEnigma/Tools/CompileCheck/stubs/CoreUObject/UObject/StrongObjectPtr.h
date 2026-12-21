#pragma once
#include "UObject/WeakObjectPtrTemplates.h"
template<typename T> struct TStrongObjectPtr { TStrongObjectPtr(TYPE_OF_NULLPTR = nullptr); explicit TStrongObjectPtr(T* InObject); TStrongObjectPtr(const TObjectPtr<T>& InObject); T& operator*() const; T* operator->() const; bool IsValid() const; explicit operator bool() const; T* Get() const; void Reset(); void Reset(T* InNewObject); };
