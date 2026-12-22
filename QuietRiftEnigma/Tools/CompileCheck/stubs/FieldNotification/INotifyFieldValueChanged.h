#pragma once
#include "CoreMinimal.h"
#include "Delegates/IDelegateInstance.h"
#include "FieldNotificationId.h"
#include "IFieldNotificationClassDescriptor.h"
#include "UObject/Interface.h"
class UNotifyFieldValueChanged : public UInterface { UE_STUB_CLASS(UNotifyFieldValueChanged, UInterface) UNotifyFieldValueChanged(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class INotifyFieldValueChanged : public IInterface
{
	UE_STUB_INTERFACE(NotifyFieldValueChanged)
	using FFieldValueChangedDelegate = TDelegate<void(UObject*, UE::FieldNotification::FFieldId)>; // the engine also gives it FNotThreadSafeNotCheckedDelegateUserPolicy
	virtual FDelegateHandle AddFieldValueChangedDelegate(UE::FieldNotification::FFieldId InFieldId, FFieldValueChangedDelegate InNewDelegate) = 0; virtual bool RemoveFieldValueChangedDelegate(UE::FieldNotification::FFieldId InFieldId, FDelegateHandle InHandle) = 0;
	virtual int32 RemoveAllFieldValueChangedDelegates(FDelegateUserObjectConst InUserObject) = 0; virtual int32 RemoveAllFieldValueChangedDelegates(UE::FieldNotification::FFieldId InFieldId, FDelegateUserObjectConst InUserObject) = 0; virtual const UE::FieldNotification::IClassDescriptor& GetFieldNotificationDescriptor() const = 0; virtual void BroadcastFieldValueChanged(UE::FieldNotification::FFieldId InFieldId) = 0;
};
