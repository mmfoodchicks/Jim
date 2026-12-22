#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "InputActionValue.h"
class UEnhancedPlayerInput;
enum class EDeadZoneType : uint8 { Axial, Radial, UnscaledRadial };
enum class EInputAxisSwizzle : uint8 { YXZ, ZYX, XZY, YZX, ZXY };
class UInputModifier : public UObject
{
	UE_STUB_CLASS(UInputModifier, UObject)
	UInputModifier(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UFUNCTION(BlueprintNativeEvent) FLinearColor GetVisualizationColor(FInputActionValue SampleValue, FInputActionValue FinalValue) const; UFUNCTION(BlueprintNativeEvent) FInputActionValue ModifyRaw(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) const;
protected:
	virtual FLinearColor GetVisualizationColor_Implementation(FInputActionValue SampleValue, FInputActionValue FinalValue) const; virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime);
};
class UInputModifierDeadZone : public UInputModifier
{
	UE_STUB_CLASS(UInputModifierDeadZone, UInputModifier)
	UInputModifierDeadZone(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() float LowerThreshold; UPROPERTY() EDeadZoneType Type; UPROPERTY() float UpperThreshold;
protected:
	virtual FLinearColor GetVisualizationColor_Implementation(FInputActionValue SampleValue, FInputActionValue FinalValue) const override; virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent);
#endif
};
class UInputModifierScalar : public UInputModifier
{
	UE_STUB_CLASS(UInputModifierScalar, UInputModifier)
	UInputModifierScalar(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() FVector Scalar;
protected:
	virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) override;
};
class UInputModifierNegate : public UInputModifier
{
	UE_STUB_CLASS(UInputModifierNegate, UInputModifier)
	UInputModifierNegate(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bX; UPROPERTY() bool bY; UPROPERTY() bool bZ;
protected:
	virtual FLinearColor GetVisualizationColor_Implementation(FInputActionValue SampleValue, FInputActionValue FinalValue) const override; virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) override;
};
class UInputModifierSwizzleAxis : public UInputModifier
{
	UE_STUB_CLASS(UInputModifierSwizzleAxis, UInputModifier)
	UInputModifierSwizzleAxis(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() EInputAxisSwizzle Order;
protected:
	virtual FLinearColor GetVisualizationColor_Implementation(FInputActionValue SampleValue, FInputActionValue FinalValue) const override; virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) override;
};
