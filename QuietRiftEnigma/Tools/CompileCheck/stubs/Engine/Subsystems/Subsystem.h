#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
class FSubsystemCollectionBase;
// The engine classes only have a default constructor. The FObjectInitializer one is for the constructors uht.py writes.
class USubsystem : public UObject
{
	UE_STUB_CLASS(USubsystem, UObject) USubsystem(); USubsystem(const FObjectInitializer& ObjectInitializer);
	virtual bool ShouldCreateSubsystem(UObject* Outer) const; virtual void Initialize(FSubsystemCollectionBase& Collection); virtual void Deinitialize(); virtual int32 GetFunctionCallspace(UFunction* Function, FFrame* Stack) override;
private:
	friend class FSubsystemCollectionBase; FSubsystemCollectionBase* InternalOwningSubsystem;
};
class UDynamicSubsystem : public USubsystem { UE_STUB_CLASS(UDynamicSubsystem, USubsystem) UDynamicSubsystem(); UDynamicSubsystem(const FObjectInitializer& ObjectInitializer); };
