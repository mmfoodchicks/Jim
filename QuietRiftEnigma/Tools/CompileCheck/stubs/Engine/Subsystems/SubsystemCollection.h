#pragma once
#include "CoreMinimal.h"
#include "Subsystems/Subsystem.h"
#include "Templates/SubclassOf.h"
#include "UObject/GCObject.h"
class USubsystem; class UDynamicSubsystem;
class FSubsystemCollectionBase
{
public:
	virtual ~FSubsystemCollectionBase(); void Initialize(UObject* NewOuter); void Deinitialize(); bool IsInitialized() const; const UClass* GetBaseType() const; void AddReferencedObjects(UObject* Referencer, FReferenceCollector& Collector); USubsystem* InitializeDependency(TSubclassOf<USubsystem> SubsystemClass);
	template<typename TSubsystemClass> TSubsystemClass* InitializeDependency() { static_assert(std::is_base_of_v<USubsystem, TSubsystemClass>, "TSubsystemClass must be derived from USubsystem"); return nullptr; }
	static void ActivateExternalSubsystem(UClass* SubsystemClass); static void DeactivateExternalSubsystem(UClass* SubsystemClass);
protected:
	FSubsystemCollectionBase(UClass* InBaseType); FSubsystemCollectionBase(); USubsystem* GetSubsystemInternal(UClass* SubsystemClass) const; void ForEachSubsystem(TFunctionRef<void(USubsystem*)> Operation) const; TArray<USubsystem*> GetSubsystemArrayCopy(UClass* SubsystemClass) const;
private:
	TMap<TObjectPtr<UClass>, TObjectPtr<USubsystem>> SubsystemMap; UClass* BaseType; UObject* Outer; bool bPopulating;
};
template<typename TBaseType> class FSubsystemCollection : public FSubsystemCollectionBase, public FGCObject
{
public:
	FSubsystemCollection(); template<typename TSubsystemClass> TSubsystemClass* GetSubsystem(const TSubclassOf<TSubsystemClass>& SubsystemClass) const; template<typename TSubsystemClass> TArray<TSubsystemClass*> GetSubsystemArrayCopy(const TSubclassOf<TSubsystemClass>& SubsystemClass) const; void ForEachSubsystem(TFunctionRef<void(TBaseType*)> Operation, const TSubclassOf<TBaseType>& SubsystemClass = {}) const;
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override; virtual FString GetReferencerName() const override;
};
