#pragma once
#include "UObject/UObjectGlobals.h"
template<typename InterfaceType> class TScriptInterface { public: TScriptInterface() {} TScriptInterface(TYPE_OF_NULLPTR) {} template<typename U, std::enable_if_t<std::is_convertible_v<U, UObject*>, int> = 0> TScriptInterface(U SourceObject) {} TScriptInterface& operator=(TYPE_OF_NULLPTR); UObject* GetObject() const; InterfaceType* GetInterface() const; void SetObject(UObject*); void SetInterface(void*); InterfaceType* operator->() const; InterfaceType& operator*() const; explicit operator bool() const; };
