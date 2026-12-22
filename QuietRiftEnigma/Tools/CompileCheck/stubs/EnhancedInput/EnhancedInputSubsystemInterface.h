#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Interface.h"
#include "EnhancedActionKeyMapping.h"
#include "GameplayTagContainer.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
class UCanvas; class UEnhancedInputUserSettings; class UEnhancedPlayerInput; class UEnhancedPlayerMappableKeyProfile; class UInputAction; class UInputMappingContext; class UInputModifier; class UInputTrigger; struct FInputActionInstance; struct FMappingQueryIssue; enum class EMappingQueryIssue : uint8; enum class EMappingQueryResult : uint8;
enum class EInputMappingRebuildType : uint8 { None, Rebuild, RebuildWithFlush };
struct FInjectedInput { UE_STUB_STRUCT(FInjectedInput) FInputActionValue RawValue; UPROPERTY() TArray<TObjectPtr<UInputTrigger>> Triggers; UPROPERTY() TArray<TObjectPtr<UInputModifier>> Modifiers; };
struct FModifyContextOptions { UE_STUB_STRUCT(FModifyContextOptions) FModifyContextOptions(); UPROPERTY() uint8 bIgnoreAllPressedKeysUntilRelease:1; UPROPERTY() uint8 bForceImmediately:1; UPROPERTY() uint8 bNotifyUserSettings:1; };
class UEnhancedInputSubsystemInterface : public UInterface { UE_STUB_CLASS(UEnhancedInputSubsystemInterface, UInterface) UEnhancedInputSubsystemInterface(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get()); };
class IEnhancedInputSubsystemInterface
{
	UE_STUB_INTERFACE(EnhancedInputSubsystemInterface)
public:
	UFUNCTION() virtual void AddMappingContext(const UInputMappingContext* MappingContext, int32 Priority, const FModifyContextOptions& Options = FModifyContextOptions()); UFUNCTION() virtual void AddTagToInputMode(const FGameplayTag& TagToAdd, const FModifyContextOptions& Options = FModifyContextOptions());
	UFUNCTION() virtual void AppendTagsToInputMode(const FGameplayTagContainer& TagsToAdd, const FModifyContextOptions& Options = FModifyContextOptions()); UFUNCTION() virtual void ClearAllMappings(); UFUNCTION() virtual TArray<FEnhancedActionKeyMapping> GetAllPlayerMappableActionKeyMappings() const; UFUNCTION() virtual FGameplayTagContainer GetInputMode() const; virtual UEnhancedPlayerInput* GetPlayerInput() const = 0;
	UFUNCTION() virtual UEnhancedInputUserSettings* GetUserSettings() const; bool HasContinuousInputInjectionForAction(const UInputAction* Action) const; UFUNCTION() virtual bool HasMappingContext(const UInputMappingContext* MappingContext, int32& OutFoundPriority) const; virtual bool HasMappingContext(const UInputMappingContext* MappingContext) const;
	UFUNCTION() virtual void InjectInputForAction(const UInputAction* Action, FInputActionValue RawValue, const TArray<UInputModifier*>& Modifiers, const TArray<UInputTrigger*>& Triggers); UFUNCTION() virtual void InjectInputForPlayerMapping(const FName MappingName, FInputActionValue RawValue, const TArray<UInputModifier*>& Modifiers, const TArray<UInputTrigger*>& Triggers);
	UFUNCTION() virtual void InjectInputVectorForAction(const UInputAction* Action, FVector Value, const TArray<UInputModifier*>& Modifiers, const TArray<UInputTrigger*>& Triggers); UFUNCTION() virtual void InjectInputVectorForPlayerMapping(const FName MappingName, FVector Value, const TArray<UInputModifier*>& Modifiers, const TArray<UInputTrigger*>& Triggers);
	UFUNCTION() virtual TArray<FKey> QueryKeysMappedToAction(const UInputAction* Action) const; UFUNCTION() virtual EMappingQueryResult QueryMapKeyInActiveContextSet(const UInputMappingContext* InputContext, const UInputAction* Action, FKey Key, TArray<FMappingQueryIssue>& OutIssues, EMappingQueryIssue BlockingIssues);
	UFUNCTION() virtual EMappingQueryResult QueryMapKeyInContextSet(const TArray<UInputMappingContext*>& PrioritizedActiveContexts, const UInputMappingContext* InputContext, const UInputAction* Action, FKey Key, TArray<FMappingQueryIssue>& OutIssues, EMappingQueryIssue BlockingIssues);
	UFUNCTION() virtual void RemoveMappingContext(const UInputMappingContext* MappingContext, const FModifyContextOptions& Options = FModifyContextOptions()); UFUNCTION() virtual void RemoveTagFromInputMode(const FGameplayTag& TagToRemove, const FModifyContextOptions& Options = FModifyContextOptions());
	UFUNCTION() virtual void RemoveTagsFromInputMode(const FGameplayTagContainer& TagsToRemove, const FModifyContextOptions& Options = FModifyContextOptions()); UFUNCTION() virtual void RequestRebuildControlMappings(const FModifyContextOptions& Options = FModifyContextOptions(), EInputMappingRebuildType RebuildType = EInputMappingRebuildType::Rebuild);
	UFUNCTION() virtual void SetInputMode(const FGameplayTagContainer& NewMode, const FModifyContextOptions& Options = FModifyContextOptions()); UFUNCTION() virtual void StartContinuousInputInjectionForAction(const UInputAction* Action, FInputActionValue RawValue, const TArray<UInputModifier*>& Modifiers, const TArray<UInputTrigger*>& Triggers);
	UFUNCTION() virtual void StartContinuousInputInjectionForPlayerMapping(const FName MappingName, FInputActionValue RawValue, const TArray<UInputModifier*>& Modifiers, const TArray<UInputTrigger*>& Triggers); UFUNCTION() virtual void StopContinuousInputInjectionForAction(const UInputAction* Action); UFUNCTION() virtual void StopContinuousInputInjectionForPlayerMapping(const FName MappingName);
	UFUNCTION() virtual void UpdateValueOfContinuousInputInjectionForAction(const UInputAction* Action, FInputActionValue RawValue); UFUNCTION() virtual void UpdateValueOfContinuousInputInjectionForPlayerMapping(const FName MappingName, FInputActionValue RawValue); void ValidateTrackedMappingContextsAreUnregistered();
	static void GetAllRelevantInputModifiersForDebug(const UEnhancedPlayerInput* PlayerInput, const FInputActionInstance* InstanceData, TArray<UInputModifier*>& OutModifiers); static void PurgeDebugVisualizations();
protected:
	virtual void BindUserSettingDelegates(); virtual void ControlMappingsRebuiltThisFrame(); virtual TMap<TObjectPtr<const UInputAction>, FInjectedInput>& GetContinuouslyInjectedInputs() = 0; void HandleControlMappingRebuildDelegate(); virtual void InitalizeUserSettings(); virtual void OnUserKeyProfileChanged(const UEnhancedPlayerMappableKeyProfile* InNewProfile);
	virtual void OnUserSettingsChanged(UEnhancedInputUserSettings* Settings); void ShowMappingContextDebugInfo(UCanvas* Canvas, const UEnhancedPlayerInput* PlayerInput); void TickForcedInput(float DeltaTime);
};
