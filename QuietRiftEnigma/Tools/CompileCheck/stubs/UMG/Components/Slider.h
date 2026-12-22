#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/SWidget.h"
#include "Components/Widget.h"
class SSlider;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMouseCaptureBeginEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMouseCaptureEndEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnControllerCaptureBeginEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnControllerCaptureEndEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFloatValueChangedEvent, float, Value);
class USlider : public UWidget
{
	UE_STUB_CLASS(USlider, UWidget)
	USlider(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool bPreventThrottling; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IndentHandle; UPROPERTY() bool IsFocusable; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool Locked; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MaxValue; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MinValue; UPROPERTY() bool MouseUsesStep;
	UPROPERTY() FOnControllerCaptureBeginEvent OnControllerCaptureBegin; UPROPERTY() FOnControllerCaptureEndEvent OnControllerCaptureEnd; UPROPERTY() FOnMouseCaptureBeginEvent OnMouseCaptureBegin; UPROPERTY() FOnMouseCaptureEndEvent OnMouseCaptureEnd; UPROPERTY() FOnFloatValueChangedEvent OnValueChanged; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EOrientation> Orientation;
	UPROPERTY() bool RequiresControllerLock; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor SliderBarColor; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor SliderHandleColor; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float StepSize; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float Value; UPROPERTY() FGetFloat ValueDelegate;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FSliderStyle WidgetStyle;
	float GetMaxValue() const; float GetMinValue() const; UFUNCTION() float GetNormalizedValue() const; EOrientation GetOrientation() const; FLinearColor GetSliderBarColor() const; FLinearColor GetSliderHandleColor() const; float GetStepSize() const; UFUNCTION() float GetValue() const; const FSliderStyle& GetWidgetStyle() const; bool HasIndentHandle() const; bool IsLocked() const;
	UFUNCTION() void SetIndentHandle(bool InValue); UFUNCTION() void SetLocked(bool InValue); UFUNCTION() void SetMaxValue(float InValue); UFUNCTION() void SetMinValue(float InValue); void SetOrientation(EOrientation InOrientation); UFUNCTION() void SetSliderBarColor(FLinearColor InValue); UFUNCTION() void SetSliderHandleColor(FLinearColor InValue); UFUNCTION() void SetStepSize(float InValue);
	UFUNCTION() void SetValue(float InValue); void SetWidgetStyle(const FSliderStyle& InStyle); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	void HandleOnControllerCaptureBegin(); void HandleOnControllerCaptureEnd(); void HandleOnMouseCaptureBegin(); void HandleOnMouseCaptureEnd(); void HandleOnValueChanged(float InValue); virtual TSharedPtr<SWidget> GetAccessibleWidget() const override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SSlider> MySlider;
#if WITH_EDITOR
	float K2_Gate_Value();
#endif
};
