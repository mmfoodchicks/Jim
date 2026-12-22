#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Components/ActorComponent.h"
#include "Templates/SubclassOf.h"
#include "BehaviorTree/Blackboard/BlackboardKey.h"
class UBlackboardComponent; class UBlackboardData; class UBlackboardKeyType; class UBrainComponent; struct FVisualLogEntry;
enum class EBlackboardNotificationResult : uint8 { RemoveObserver, ContinueObserving };
namespace EBlackboardCompare { enum Type : int; }
namespace EBlackboardDescription { enum Type : int { OnlyValue, KeyWithValue, DetailedKeyWithValue, Full }; }
DECLARE_DELEGATE_RetVal_TwoParams(EBlackboardNotificationResult, FOnBlackboardChangeNotification, const UBlackboardComponent&, FBlackboard::FKey);
class UBlackboardComponent : public UActorComponent
{
	UE_STUB_CLASS(UBlackboardComponent, UActorComponent)
	UBlackboardComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	void CacheBrainComponent(UBrainComponent& BrainComponent); UFUNCTION() void ClearValue(FBlackboard::FKey KeyID); UFUNCTION() void ClearValue(const FName& KeyName); EBlackboardCompare::Type CompareKeyValues(TSubclassOf<UBlackboardKeyType> KeyType, FBlackboard::FKey KeyA, FBlackboard::FKey KeyB) const; bool CopyKeyValue(FBlackboard::FKey SourceKeyID, FBlackboard::FKey DestinationID);
	FString DescribeKeyValue(const FName& KeyName, EBlackboardDescription::Type Mode) const; FString DescribeKeyValue(FBlackboard::FKey KeyID, EBlackboardDescription::Type Mode) const; virtual void DescribeSelfToVisLog(FVisualLogEntry* Snapshot) const; UBlackboardData* GetBlackboardAsset() const; UBrainComponent* GetBrainComponent() const; FString GetDebugInfoString(EBlackboardDescription::Type Mode) const;
	FBlackboard::FKey GetKeyID(const FName& KeyName) const; FName GetKeyName(FBlackboard::FKey KeyID) const; TSubclassOf<UBlackboardKeyType> GetKeyType(FBlackboard::FKey KeyID) const; UFUNCTION() bool GetLocationFromEntry(FBlackboard::FKey KeyID, FVector& ResultLocation) const; UFUNCTION() bool GetLocationFromEntry(const FName& KeyName, FVector& ResultLocation) const; int32 GetNumKeys() const;
	UFUNCTION() bool GetRotationFromEntry(const FName& KeyName, FRotator& ResultRotation) const; UFUNCTION() bool GetRotationFromEntry(FBlackboard::FKey KeyID, FRotator& ResultRotation) const; template<class TDataClass> typename TDataClass::FDataType GetValue(const FName& KeyName) const; template<class TDataClass> typename TDataClass::FDataType GetValue(FBlackboard::FKey KeyID) const;
	UFUNCTION() bool GetValueAsBool(const FName& KeyName) const; UFUNCTION() UClass* GetValueAsClass(const FName& KeyName) const; UFUNCTION() uint8 GetValueAsEnum(const FName& KeyName) const; UFUNCTION() float GetValueAsFloat(const FName& KeyName) const; UFUNCTION() int32 GetValueAsInt(const FName& KeyName) const; UFUNCTION() FName GetValueAsName(const FName& KeyName) const;
	UFUNCTION() UObject* GetValueAsObject(const FName& KeyName) const; UFUNCTION() FRotator GetValueAsRotator(const FName& KeyName) const; UFUNCTION() FString GetValueAsString(const FName& KeyName) const; UFUNCTION() FVector GetValueAsVector(const FName& KeyName) const; bool HasValidAsset() const; bool InitializeBlackboard(UBlackboardData& NewAsset); virtual bool IsCompatibleWith(const UBlackboardData* TestAsset) const;
	bool IsKeyInstanceSynced(FBlackboard::FKey KeyID) const; template<class TDataClass> bool IsKeyOfType(const FName& KeyName) const; template<class TDataClass> bool IsKeyOfType(FBlackboard::FKey KeyID) const; bool IsValidKey(FBlackboard::FKey KeyID) const; UFUNCTION() bool IsVectorValueSet(FBlackboard::FKey KeyID) const; void PauseObserverNotifications();
	FDelegateHandle RegisterObserver(FBlackboard::FKey KeyID, const UObject* NotifyOwner, FOnBlackboardChangeNotification ObserverDelegate); void ResumeObserverNotifications(bool bSendQueuedObserverNotifications); template<class TDataClass> bool SetValue(const FName& KeyName, typename TDataClass::FDataType Value); template<class TDataClass> bool SetValue(FBlackboard::FKey KeyID, typename TDataClass::FDataType Value);
	UFUNCTION() void SetValueAsBool(const FName& KeyName, bool BoolValue); UFUNCTION() void SetValueAsClass(const FName& KeyName, UClass* ClassValue); UFUNCTION() void SetValueAsEnum(const FName& KeyName, uint8 EnumValue); UFUNCTION() void SetValueAsFloat(const FName& KeyName, float FloatValue); UFUNCTION() void SetValueAsInt(const FName& KeyName, int32 IntValue);
	UFUNCTION() void SetValueAsName(const FName& KeyName, FName NameValue); UFUNCTION() void SetValueAsObject(const FName& KeyName, UObject* ObjectValue); UFUNCTION() void SetValueAsRotator(const FName& KeyName, FRotator VectorValue); UFUNCTION() void SetValueAsString(const FName& KeyName, FString StringValue); UFUNCTION() void SetValueAsVector(const FName& KeyName, FVector VectorValue);
	void UnregisterObserver(FBlackboard::FKey KeyID, FDelegateHandle ObserverHandle); void UnregisterObserversFrom(const UObject* NotifyOwner); virtual void InitializeComponent() override; virtual void UninitializeComponent() override;
protected:
	UPROPERTY() TObjectPtr<UBrainComponent> BrainComp; UPROPERTY() TObjectPtr<UBlackboardData> DefaultBlackboardAsset; UPROPERTY() TObjectPtr<UBlackboardData> BlackboardAsset;
};
