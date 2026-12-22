#pragma once
#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"
#include "FieldNotificationId.h"
#include "INotifyFieldValueChanged.h"
DECLARE_DYNAMIC_DELEGATE_TwoParams(FFieldValueChangedDynamicDelegate, UObject*, Object, FFieldNotificationId, Field);
namespace UE::FieldNotification
{
class FFieldMulticastDelegate // the invocation list is not modelled
{
public:
	using FDelegate = INotifyFieldValueChanged::FFieldValueChangedDelegate; using FDynamicDelegate = FFieldValueChangedDynamicDelegate;
	FDelegateHandle Add(const UObject* InObject, FFieldId InFieldId, FDelegate InNewDelegate); FDelegateHandle Add(const UObject* InObject, FFieldId InFieldId, const FDynamicDelegate& InDynamicDelegate); void Broadcast(UObject* InObject, FFieldId InFieldId); void Reset();
};
}
