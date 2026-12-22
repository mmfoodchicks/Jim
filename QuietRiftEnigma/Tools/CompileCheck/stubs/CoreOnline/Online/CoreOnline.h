#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Templates/SharedPointer.h"
namespace UE::Online { struct FAccountId; }
typedef TSharedRef<const class FUniqueNetId> FUniqueNetIdRef; typedef TSharedPtr<const class FUniqueNetId> FUniqueNetIdPtr;
class FUniqueNetId : public TSharedFromThis<FUniqueNetId>
{
protected:
	virtual bool Compare(const FUniqueNetId& Other) const; FUniqueNetId(); FUniqueNetId(const FUniqueNetId& Src); FUniqueNetId& operator=(const FUniqueNetId& Src);
public:
	virtual ~FUniqueNetId(); friend bool operator==(const FUniqueNetId& Lhs, const FUniqueNetId& Rhs); friend bool operator!=(const FUniqueNetId& Lhs, const FUniqueNetId& Rhs); virtual FName GetType() const; virtual const uint8* GetBytes() const = 0; virtual int32 GetSize() const = 0; virtual bool IsValid() const = 0; virtual FString ToString() const = 0; virtual FString ToDebugString() const = 0; FString GetHexEncodedString() const; virtual uint32 GetTypeHash() const;
};
struct FUniqueNetIdWrapper
{
	FUniqueNetIdWrapper(); FUniqueNetIdWrapper(const FUniqueNetIdRef& InUniqueNetId); FUniqueNetIdWrapper(const FUniqueNetIdPtr& InUniqueNetId); FUniqueNetIdWrapper(const FUniqueNetId& InUniqueNetId); FUniqueNetIdWrapper(const UE::Online::FAccountId& AccountId); virtual ~FUniqueNetIdWrapper();
	FName GetType() const; FString ToString() const; FString ToDebugString() const; bool IsValid() const; virtual void SetUniqueNetId(const FUniqueNetIdPtr& InUniqueNetId); virtual void SetAccountId(const UE::Online::FAccountId& AccountId); FUniqueNetIdPtr GetUniqueNetId() const; const FUniqueNetId& operator*() const; const FUniqueNetId* operator->() const; bool IsV1() const; bool IsV2() const; FUniqueNetIdPtr GetV1() const; const FUniqueNetIdPtr& GetV1Unsafe() const; static FUniqueNetIdWrapper Invalid();
	friend uint32 GetTypeHash(FUniqueNetIdWrapper const& Value); friend bool operator==(FUniqueNetIdWrapper const& Lhs, FUniqueNetIdWrapper const& Rhs); friend bool operator!=(FUniqueNetIdWrapper const& Lhs, FUniqueNetIdWrapper const& Rhs);
};
