#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"
#include "Components/ContentWidget.h"
class SCheckBox; class USlateBrushAsset; class USlateWidgetStyleAsset;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCheckBoxComponentStateChanged, bool, bIsChecked);
class UCheckBox : public UContentWidget
{
	UE_STUB_CLASS(UCheckBox, UContentWidget)
	UCheckBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") ECheckBoxState CheckedState; UPROPERTY() FGetCheckBoxState CheckedStateDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EButtonClickMethod::Type> ClickMethod; UPROPERTY() TEnumAsByte<EHorizontalAlignment> HorizontalAlignment; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IsFocusable;
	UPROPERTY() FOnCheckBoxComponentStateChanged OnCheckStateChanged; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EButtonPressMethod::Type> PressMethod; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EButtonTouchMethod::Type> TouchMethod; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FCheckBoxStyle WidgetStyle;
	UFUNCTION() ECheckBoxState GetCheckedState() const; EButtonClickMethod::Type GetClickMethod() const; bool GetIsFocusable() const; EButtonPressMethod::Type GetPressMethod() const; EButtonTouchMethod::Type GetTouchMethod() const; const FCheckBoxStyle& GetWidgetStyle() const; UFUNCTION() bool IsChecked() const; UFUNCTION() bool IsPressed() const; UFUNCTION() void SetCheckedState(ECheckBoxState InCheckedState);
	UFUNCTION() void SetClickMethod(EButtonClickMethod::Type InClickMethod); UFUNCTION() void SetIsChecked(bool InIsChecked); UFUNCTION() void SetPressMethod(EButtonPressMethod::Type InPressMethod); UFUNCTION() void SetTouchMethod(EButtonTouchMethod::Type InTouchMethod); void SetWidgetStyle(const FCheckBoxStyle& InStyle); virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	void InitCheckedStateDelegate(FGetCheckBoxState InCheckedStateDelegate); void InitIsFocusable(bool InIsFocusable); void SlateOnCheckStateChangedCallback(ECheckBoxState NewState); virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedPtr<SWidget> GetAccessibleWidget() const override; virtual TSharedRef<SWidget> RebuildWidget() override;
	TSharedPtr<SCheckBox> MyCheckbox;
#if WITH_EDITOR
	ECheckBoxState K2_Gate_CheckedState(); virtual TSharedRef<SWidget> RebuildDesignWidget(TSharedRef<SWidget> Content) override;
#endif
};
