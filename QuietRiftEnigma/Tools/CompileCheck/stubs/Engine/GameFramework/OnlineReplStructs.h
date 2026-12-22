#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Class.h"
#include "Online/CoreOnline.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "Engine/NetSerialization.h"
class FJsonValue; class UPackageMap;
struct FUniqueNetIdRepl : public FUniqueNetIdWrapper
{
	UE_STUB_STRUCT(FUniqueNetIdRepl)
	FUniqueNetIdRepl(); FUniqueNetIdRepl(TYPE_OF_NULLPTR); FUniqueNetIdRepl(const FUniqueNetIdRepl& InWrapper); FUniqueNetIdRepl(const FUniqueNetIdWrapper& InWrapper); FUniqueNetIdRepl(const FUniqueNetIdRef& InUniqueNetId); FUniqueNetIdRepl(const FUniqueNetIdPtr& InUniqueNetId); FUniqueNetIdRepl(const FUniqueNetId& InUniqueNetId); virtual ~FUniqueNetIdRepl(); FUniqueNetIdRepl& operator=(const FUniqueNetIdRepl&) = default;
	virtual void SetUniqueNetId(const FUniqueNetIdPtr& UniqueNetId) override; virtual void SetAccountId(const UE::Online::FAccountId& AccountId) override; bool ExportTextItem(FString& ValueStr, FUniqueNetIdRepl const& DefaultValue, UObject* Parent, int32 PortFlags, UObject* ExportRootScope) const; bool ImportTextItem(const TCHAR*& Buffer, int32 PortFlags, UObject* Parent, FOutputDevice* ErrorText);
	bool NetSerialize(FArchive& Ar, class UPackageMap* Map, bool& bOutSuccess); bool Serialize(FArchive& Ar); TSharedRef<FJsonValue> ToJson() const; void FromJson(const FString& InValue); static bool ShouldExportTextItemAsQuotedString(const FString& NetIdStr);
protected:
	void UniqueIdFromString(FName Type, const FString& Contents); void MakeReplicationData(); TArray<uint8> ReplicationBytes;
};
