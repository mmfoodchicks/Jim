#pragma once
#include "UObject/SoftObjectPath.h"
#include "Templates/Casts.h"
template<class TClass> class TSoftClassPtr;
template<class T = UObject>
struct TSoftObjectPtr
{
	typedef T ElementType;
	TSoftObjectPtr() {} TSoftObjectPtr(TYPE_OF_NULLPTR) {} TSoftObjectPtr(const TSoftObjectPtr&) = default; TSoftObjectPtr& operator=(const TSoftObjectPtr&) = default; template<class U, std::enable_if_t<std::is_convertible_v<U*, T*> && !std::is_same_v<U, T>, int> = 0> TSoftObjectPtr(const TSoftObjectPtr<U>& Other) {} template<typename U, std::enable_if_t<std::is_convertible_v<U*, const T*>, int> = 0> TSoftObjectPtr(U* Object) {} template<typename U, std::enable_if_t<std::is_convertible_v<U*, const T*>, int> = 0> TSoftObjectPtr(const TObjectPtr<U> Object) {}
	explicit TSoftObjectPtr(const FSoftObjectPath& ObjectPath) {} explicit TSoftObjectPtr(FSoftObjectPath&& ObjectPath) {}
	void Reset(); TSoftObjectPtr& operator=(FSoftObjectPath ObjectPath); TSoftObjectPtr& operator=(TYPE_OF_NULLPTR); template<typename U, std::enable_if_t<std::is_convertible_v<U*, const T*>, int> = 0> TSoftObjectPtr& operator=(U* Object) { return *this; } T& operator*() const; T* operator->() const; T* Get() const; bool IsValid() const; bool IsStale() const; bool IsPending() const; bool IsNull() const; T* LoadSynchronous() const; const FSoftObjectPath& GetUniqueID() const; const FSoftObjectPath& ToSoftObjectPath() const; FString ToString() const; FString GetLongPackageName() const; FString GetAssetName() const; explicit operator bool() const;
	bool operator==(const TSoftObjectPtr& Rhs) const; bool operator==(TYPE_OF_NULLPTR) const;
};
template<class T> uint32 GetTypeHash(const TSoftObjectPtr<T>& Ptr);
template<class TClass = UObject>
class TSoftClassPtr
{
public:
	typedef TClass ElementType;
	TSoftClassPtr() {} TSoftClassPtr(TYPE_OF_NULLPTR) {} TSoftClassPtr(const TSoftClassPtr&) = default; TSoftClassPtr& operator=(const TSoftClassPtr&) = default; template<class U, std::enable_if_t<std::is_convertible_v<U*, TClass*>, int> = 0> TSoftClassPtr(const TSoftClassPtr<U>& Other) {} TSoftClassPtr(const UClass* From) {} explicit TSoftClassPtr(const FSoftObjectPath& ObjectPath) {} template<class U, std::enable_if_t<std::is_convertible_v<U*, TClass*>, int> = 0> TSoftClassPtr(const TSubclassOf<U>& Other) {}
	void Reset(); TSoftClassPtr& operator=(UClass const* From); TSoftClassPtr& operator=(const FSoftObjectPath& ObjectPath); bool operator==(const TSoftClassPtr&) const; UClass* Get() const; UClass& operator*() const; UClass* operator->() const; bool IsValid() const; bool IsPending() const; bool IsNull() const; const FSoftObjectPath& GetUniqueID() const; const FSoftObjectPath& ToSoftObjectPath() const; FString ToString() const; FString GetLongPackageName() const; FString GetAssetName() const; UClass* LoadSynchronous() const; explicit operator bool() const;
};
template<class T> uint32 GetTypeHash(const TSoftClassPtr<T>& Ptr);
