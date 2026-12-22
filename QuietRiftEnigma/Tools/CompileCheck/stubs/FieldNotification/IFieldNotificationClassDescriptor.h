#pragma once
#include "CoreMinimal.h"
#include "FieldNotificationId.h"
namespace UE::FieldNotification
{
struct IClassDescriptor { virtual ~IClassDescriptor() = default; virtual void ForEachField(const UClass* Class, TFunctionRef<bool(FFieldId FielId)> Callback) const; FFieldId GetField(const UClass* Class, FName InFieldName) const; };
}
