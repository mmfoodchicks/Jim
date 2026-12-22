#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/DataAsset.h"
#include "InputActionValue.h"
#include "InputTriggers.h"
class UInputModifier; class UPlayerMappableKeySettings; class FDataValidationContext; enum class EDataValidationResult : uint8;
enum class EInputActionAccumulationBehavior : uint8 { TakeHighestAbsoluteValue, Cumulative };
class UInputAction : public UDataAsset
{
	UE_STUB_CLASS(UInputAction, UDataAsset)
	UInputAction(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() EInputActionAccumulationBehavior AccumulationBehavior; UPROPERTY() FText ActionDescription; UPROPERTY() bool bConsumeInput; UPROPERTY() bool bConsumesActionAndAxisMappings; UPROPERTY() bool bReserveAllMappings; UPROPERTY() bool bTriggerWhenPaused; UPROPERTY() TArray<TObjectPtr<UInputModifier>> Modifiers; UPROPERTY() int32 TriggerEventsThatConsumeLegacyKeys;
	UPROPERTY() TArray<TObjectPtr<UInputTrigger>> Triggers; UPROPERTY() EInputActionValueType ValueType;
	const TObjectPtr<UPlayerMappableKeySettings>& GetPlayerMappableKeySettings() const; ETriggerEventsSupported GetSupportedTriggerEvents() const;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
protected:
	UPROPERTY() TObjectPtr<UPlayerMappableKeySettings> PlayerMappableKeySettings;
};
class UEnhancedPlayerInput;
struct FTriggerStateTracker
{
	ETriggerState EvaluateTriggers(const UEnhancedPlayerInput* PlayerInput, const TArray<UInputTrigger*>& Triggers, FInputActionValue ModifiedValue, float DeltaTime); bool GetMappingTriggerApplied() const; ETriggerState GetState() const; void SetMappingTriggerApplied(bool bNewVal); void SetStateForNoTriggers(ETriggerState State);
};
struct FInputActionInstance
{
	UE_STUB_STRUCT(FInputActionInstance)
	FInputActionInstance(); FInputActionInstance(const UInputAction* InSourceAction);
	void AddInputTrigger(UInputTrigger* InputTrigger); float GetElapsedTime() const; ETriggerState GetEvaluatedActionTriggerState() const; float GetLastTriggeredWorldTime() const; const TArray<TObjectPtr<UInputModifier>>& GetModifiers() const; TObjectPtr<const UInputAction> GetSourceAction() const; float GetTriggeredTime() const; ETriggerEvent GetTriggerEvent() const;
	const TArray<TObjectPtr<UInputTrigger>>& GetTriggers() const; FInputActionValue GetValue() const; void RemoveInputTrigger(UInputTrigger* InputTrigger);
protected:
	ETriggerState LastTriggerState; UPROPERTY() TObjectPtr<const UInputAction> SourceAction; FTriggerStateTracker TriggerStateTracker;
	ETriggerEvent TriggerEvent; float LastTriggeredWorldTime; TArray<TObjectPtr<UInputTrigger>> Triggers; TArray<TObjectPtr<UInputModifier>> Modifiers; FInputActionValue Value; float ElapsedProcessedTime; float ElapsedTriggeredTime;
};
