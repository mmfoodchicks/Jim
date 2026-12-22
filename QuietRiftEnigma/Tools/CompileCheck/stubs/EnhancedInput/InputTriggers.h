#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "InputActionValue.h"
class UEnhancedPlayerInput; class UInputAction;
enum class ETriggerState : uint8 { None, Ongoing, Triggered };
enum class ETriggerEvent : uint8 { None = (0x0), Triggered = (1 << 0), Started = (1 << 1), Ongoing = (1 << 2), Canceled = (1 << 3), Completed = (1 << 4) };
ENUM_CLASS_FLAGS(ETriggerEvent)
enum class ETriggerType : uint8 { Explicit, Implicit, Blocker };
enum class ETriggerEventsSupported : uint8 { None = (0x0), Instant = (1 << 0), Uninterruptible = (1 << 1), Ongoing = (1 << 2), All = (Instant | Uninterruptible | Ongoing) };
ENUM_CLASS_FLAGS(ETriggerEventsSupported)
// The docs have no page for UInputTrigger or UInputTriggerTimedBase; these two are from memory.
class UInputTrigger : public UObject
{
	UE_STUB_CLASS(UInputTrigger, UObject)
	UInputTrigger(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float ActuationThreshold; UPROPERTY() bool bShouldAlwaysTick; UPROPERTY() FInputActionValue LastValue;
	UFUNCTION() bool IsActuated(const FInputActionValue& ForValue) const; UFUNCTION(BlueprintNativeEvent) ETriggerType GetTriggerType() const; UFUNCTION(BlueprintNativeEvent) ETriggerState UpdateState(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime); virtual ETriggerEventsSupported GetSupportedTriggerEvents() const; virtual FString GetDebugState() const;
protected:
	virtual ETriggerType GetTriggerType_Implementation() const; virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime);
};
class UInputTriggerTimedBase : public UInputTrigger
{
	UE_STUB_CLASS(UInputTriggerTimedBase, UInputTrigger)
	UInputTriggerTimedBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float HeldDuration; UPROPERTY() bool bAffectedByTimeDilation; virtual ETriggerEventsSupported GetSupportedTriggerEvents() const override; virtual FString GetDebugState() const override;
protected:
	virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime) override; float CalculateHeldDuration(const UEnhancedPlayerInput* const PlayerInput, const float DeltaTime) const;
};
class UInputTriggerDown : public UInputTrigger
{
	UE_STUB_CLASS(UInputTriggerDown, UInputTrigger)
	UInputTriggerDown(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual ETriggerEventsSupported GetSupportedTriggerEvents() const override;
protected:
	virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime) override;
};
class UInputTriggerPressed : public UInputTrigger
{
	UE_STUB_CLASS(UInputTriggerPressed, UInputTrigger)
	UInputTriggerPressed(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual ETriggerEventsSupported GetSupportedTriggerEvents() const override;
protected:
	virtual FString GetDebugState() const override; virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime) override;
};
class UInputTriggerReleased : public UInputTrigger
{
	UE_STUB_CLASS(UInputTriggerReleased, UInputTrigger)
	UInputTriggerReleased(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual ETriggerEventsSupported GetSupportedTriggerEvents() const override;
protected:
	virtual FString GetDebugState() const override; virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime) override;
};
class UInputTriggerHold : public UInputTriggerTimedBase
{
	UE_STUB_CLASS(UInputTriggerHold, UInputTriggerTimedBase)
	UInputTriggerHold(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bIsOneShot; UPROPERTY() float HoldTimeThreshold;
	virtual FString GetDebugState() const override; virtual ETriggerEventsSupported GetSupportedTriggerEvents() const override;
protected:
	virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime) override;
private:
	bool bTriggered;
};
class UInputTriggerTap : public UInputTriggerTimedBase
{
	UE_STUB_CLASS(UInputTriggerTap, UInputTriggerTimedBase)
	UInputTriggerTap(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float TapReleaseTimeThreshold;
	virtual ETriggerEventsSupported GetSupportedTriggerEvents() const override;
protected:
	virtual ETriggerState UpdateState_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue ModifiedValue, float DeltaTime) override;
};
