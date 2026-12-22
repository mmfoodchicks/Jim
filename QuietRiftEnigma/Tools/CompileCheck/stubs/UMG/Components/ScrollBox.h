#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "InputCoreTypes.h"
#include "Layout/Margin.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/SWidget.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Components/PanelWidget.h"
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUserScrolledEvent, float, CurrentOffset); DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnScrollBarVisibilityChangedEvent, ESlateVisibility, NewVisibility); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnScrollBoxFocusReceivedEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnScrollBoxFocusLostEvent);
class UScrollBox : public UPanelWidget
{
	UE_STUB_CLASS(UScrollBox, UPanelWidget)
	UScrollBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool AllowOverscroll; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool AlwaysShowScrollbar; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool AlwaysShowScrollbarTrack; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool BackPadScrolling;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bAllowRightClickDragScrolling; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool bAnimateWheelScrolling; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") EConsumeMouseWheel ConsumeMouseWheel; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool FrontPadScrolling;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") EDescendantScrollDestination NavigationDestination; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float NavigationScrollPadding; UPROPERTY() FOnScrollBoxFocusLostEvent OnFocusLost; UPROPERTY() FOnScrollBoxFocusReceivedEvent OnFocusReceived; UPROPERTY() FOnScrollBarVisibilityChangedEvent OnScrollBarVisibilityChanged;
	UPROPERTY() FOnUserScrolledEvent OnUserScrolled; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EOrientation> Orientation; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FMargin ScrollbarPadding; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FVector2D ScrollbarThickness; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") ESlateVisibility ScrollBarVisibility;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") EScrollWhenFocusChanges ScrollWhenFocusChanges; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float WheelScrollMultiplier; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FScrollBarStyle WidgetBarStyle; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FScrollBoxStyle WidgetStyle;
	UFUNCTION() void EndInertialScrolling(); UFUNCTION() FKey GetAnalogMouseWheelKey() const; EConsumeMouseWheel GetConsumeMouseWheel() const; UFUNCTION() bool GetConsumePointerInput() const; UFUNCTION() bool GetIsFocusable() const; UFUNCTION() bool GetIsScrolling() const; bool GetIsTouchScrollingEnabled() const; EDescendantScrollDestination GetNavigationDestination() const; float GetNavigationScrollPadding() const;
	EOrientation GetOrientation() const; UFUNCTION() float GetOverscrollOffset() const; UFUNCTION() float GetOverscrollPercentage() const; float GetScrollAnimationInterpolationSpeed() const; FMargin GetScrollbarPadding() const; FVector2D GetScrollbarThickness() const; ESlateVisibility GetScrollBarVisibility() const; UFUNCTION() float GetScrollOffset() const; UFUNCTION() float GetScrollOffsetOfEnd() const;
	EScrollWhenFocusChanges GetScrollWhenFocusChanges() const; UFUNCTION() float GetViewFraction() const; UFUNCTION() float GetViewOffsetFraction() const; float GetWheelScrollMultiplier() const; const FScrollBarStyle& GetWidgetBarStyle() const; const FScrollBoxStyle& GetWidgetStyle() const; bool IsAllowOverscroll() const; bool IsAllowRightClickDragScrolling() const; bool IsAlwaysShowScrollbar() const;
	bool IsAlwaysShowScrollbarTrack() const; bool IsAnimateWheelScrolling() const; bool IsBackPadScrolling() const; bool IsFrontPadScrolling() const; UFUNCTION() void ScrollToEnd(); UFUNCTION() void ScrollToStart(); UFUNCTION() void ScrollWidgetIntoView(UWidget* WidgetToFind, bool AnimateScroll = true, EDescendantScrollDestination ScrollDestination = EDescendantScrollDestination::IntoView, float Padding = 0);
	UFUNCTION() void SetAllowOverscroll(bool NewAllowOverscroll); void SetAllowRightClickDragScrolling(bool bShouldAllowRightClickDragScrolling); UFUNCTION() void SetAlwaysShowScrollbar(bool NewAlwaysShowScrollbar); void SetAlwaysShowScrollbarTrack(bool NewAlwaysShowScrollbarTrack); UFUNCTION() void SetAnalogMouseWheelKey(FKey InMouseWheelKey); UFUNCTION() void SetAnimateWheelScrolling(bool bShouldAnimateWheelScrolling);
	UFUNCTION() void SetConsumeMouseWheel(EConsumeMouseWheel NewConsumeMouseWheel); UFUNCTION() void SetConsumePointerInput(bool bInConsumePointerInput); UFUNCTION() void SetIsFocusable(bool bInIsFocusable); UFUNCTION() void SetIsTouchScrollingEnabled(bool bInEnableTouchScrolling); UFUNCTION() void SetNavigationDestination(const EDescendantScrollDestination NewNavigationDestination);
	UFUNCTION() void SetOrientation(EOrientation NewOrientation); UFUNCTION() void SetScrollAnimationInterpolationSpeed(float NewScrollAnimationInterpolationSpeed); UFUNCTION() void SetScrollbarPadding(const FMargin& NewScrollbarPadding); UFUNCTION() void SetScrollbarThickness(const FVector2D& NewScrollbarThickness); UFUNCTION() void SetScrollBarVisibility(ESlateVisibility NewScrollBarVisibility);
	UFUNCTION() void SetScrollOffset(float NewScrollOffset); UFUNCTION() void SetScrollWhenFocusChanges(EScrollWhenFocusChanges NewScrollWhenFocusChanges); UFUNCTION() void SetWheelScrollMultiplier(float NewWheelScrollMultiplier); void SetWidgetBarStyle(const FScrollBarStyle& NewWidgetBarStyle); void SetWidgetStyle(const FScrollBoxStyle& NewWidgetStyle);
	virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; virtual void Serialize(FArchive& Ar) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override; virtual void OnDescendantDeselectedByDesigner(UWidget* DescendantWidget) override; virtual void OnDescendantSelectedByDesigner(UWidget* DescendantWidget) override;
#endif
protected:
	void InitBackPadScrolling(bool InBackPadScrolling); void InitFrontPadScrolling(bool InFrontPadScrolling); void InitNavigationScrollPadding(float InNavigationScrollPadding); void SlateHandleFocusLost(); void SlateHandleFocusReceived(); void SlateHandleScrollBarVisibilityChanged(EVisibility NewVisibility); void SlateHandleUserScrolled(float CurrentOffset); virtual UClass* GetSlotClass() const override;
	virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SScrollBox> MyScrollBox;
private:
	UPROPERTY() FKey AnalogMouseWheelKey; UPROPERTY() bool bConsumePointerInput; UPROPERTY() bool bEnableTouchScrolling; UPROPERTY() bool bIsFocusable; UPROPERTY() float ScrollAnimationInterpolationSpeed;
};
