#pragma once
#include "UObject/Object.h"
template<class T> class TObjectIterator { public: explicit TObjectIterator(EObjectFlags AdditionalExclusionFlags = RF_ClassDefaultObject, bool bIncludeDerivedClasses = true); void operator++(); explicit operator bool() const; bool operator!() const; T* operator*() const; T* operator->() const; bool operator!=(const TObjectIterator&) const; }; typedef TObjectIterator<UObject> FObjectIterator; template<class T> struct TObjectRange { TObjectIterator<T> begin() const; TObjectIterator<T> end() const; };
