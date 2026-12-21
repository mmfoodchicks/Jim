#pragma once
#include "UObject/Class.h"
template<typename T>
class TSubclassOf
{
public:
	typedef T ElementType;
	TSubclassOf() {} TSubclassOf(TYPE_OF_NULLPTR) {} TSubclassOf(UClass* From) {} template<typename U, std::enable_if_t<!std::is_same_v<U, UClass> && std::is_convertible_v<U*, UClass*>, int> = 0> TSubclassOf(U* From) {}
	template<typename Other, std::enable_if_t<std::is_convertible_v<Other*, T*>, int> = 0> TSubclassOf(const TSubclassOf<Other>& Other_) {} TSubclassOf(const TObjectPtr<UClass>& From) {} TSubclassOf(const TSubclassOf&) = default; TSubclassOf& operator=(const TSubclassOf&) = default; TSubclassOf& operator=(UClass* From) { return *this; }
	UClass* operator*() const; UClass* Get() const; UClass* operator->() const; operator UClass*() const; T* GetDefaultObject() const;
};
template<typename T> uint32 GetTypeHash(const TSubclassOf<T>& SubclassOf);
