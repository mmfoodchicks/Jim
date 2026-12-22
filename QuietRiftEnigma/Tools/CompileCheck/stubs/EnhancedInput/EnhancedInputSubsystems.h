#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "EnhancedInputSubsystemInterface.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
class AActor; class APlayerController; class UInputComponent;
class UEnhancedInputLocalPlayerSubsystem : public ULocalPlayerSubsystem, public IEnhancedInputSubsystemInterface
{
	public:
		DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUserSettingsPostInitialized, UEnhancedInputUserSettings*, Settings); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnControlMappingsRebuilt); DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMappingContextAdded, const UInputMappingContext*, MappingContext); DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMappingContextRemoved, const UInputMappingContext*, MappingContext);
	UE_STUB_CLASS(UEnhancedInputLocalPlayerSubsystem, ULocalPlayerSubsystem)
	UEnhancedInputLocalPlayerSubsystem();
	UPROPERTY() FOnControlMappingsRebuilt ControlMappingsRebuiltDelegate; UPROPERTY() FOnMappingContextAdded OnMappingContextAdded; UPROPERTY() FOnMappingContextRemoved OnMappingContextRemoved; UPROPERTY() FOnUserSettingsPostInitialized OnPostUserSettingsInitialized;
	virtual void Deinitialize() override; virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override; virtual void AddMappingContext(const UInputMappingContext* MappingContext, int32 Priority, const FModifyContextOptions& Options = FModifyContextOptions()) override; virtual void ControlMappingsRebuiltThisFrame() override; virtual UEnhancedPlayerInput* GetPlayerInput() const override;
	virtual UEnhancedInputUserSettings* GetUserSettings() const override; template<class UserSettingClass> UserSettingClass* GetUserSettings() const; virtual void InitalizeUserSettings() override; virtual void RemoveMappingContext(const UInputMappingContext* MappingContext, const FModifyContextOptions& Options = FModifyContextOptions()) override;
protected:
	virtual TMap<TObjectPtr<const UInputAction>, FInjectedInput>& GetContinuouslyInjectedInputs() override;
};
// UEnhancedInputWorldSubsystem and UEnhancedInputEngineSubsystem are left out.
