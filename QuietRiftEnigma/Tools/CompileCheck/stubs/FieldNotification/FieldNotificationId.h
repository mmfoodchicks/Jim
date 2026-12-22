#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
namespace UE::FieldNotification
{
struct FFieldVariant;
struct FFieldId
{
	FFieldId() = default; FFieldId(FName InFieldName, int32 InBitNumber); bool IsValid() const; int32 GetIndex() const; FName GetName() const; FFieldVariant ToVariant(UObject* InContainer) const; bool operator==(const FFieldId& Other) const; bool operator!=(const FFieldId& Other) const;
private:
	FName FieldName; int32 BitNumber = INDEX_NONE;
};
}
struct FFieldNotificationId
{
	UE_STUB_STRUCT(FFieldNotificationId) FFieldNotificationId() = default; FFieldNotificationId(FName InFieldName); UPROPERTY() FName FieldName; FName GetFieldName() const; bool IsValid() const; bool operator==(const FFieldNotificationId& Other) const; bool operator!=(const FFieldNotificationId& Other) const;
};
