#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Framework/SlateDelegates.h"
#include "Widgets/SWidget.h"
#include "Components/ContentWidget.h"
class SButton; class USlateWidgetStyleAsset;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnButtonClickedEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnButtonPressedEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnButtonReleasedEvent); DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnButtonHoverEvent);
class UButton : public UContentWidget
{
	UE_STUB_CLASS(UButton, UContentWidget)
	UButton(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor BackgroundColor; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EButtonClickMethod::Type> ClickMethod; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FLinearColor ColorAndOpacity; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IsFocusable; FOnDragDetected OnButtonDragDetected;
	FOnDragEnter OnButtonDragEnter; FOnDragLeave OnButtonDragLeave; FOnDragOver OnButtonDragOver; FOnDrop OnButtonDrop; UPROPERTY() FOnButtonClickedEvent OnClicked; UPROPERTY() FOnButtonHoverEvent OnHovered; FSimpleDelegate OnLostFocus; UPROPERTY() FOnButtonPressedEvent OnPressed; FSimpleDelegate OnReceivedFocus; UPROPERTY() FOnButtonReleasedEvent OnReleased; UPROPERTY() FOnButtonHoverEvent OnUnhovered;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EButtonPressMethod::Type> PressMethod; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<EButtonTouchMethod::Type> TouchMethod; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FButtonStyle WidgetStyle;
	FLinearColor GetBackgroundColor() const; EButtonClickMethod::Type GetClickMethod() const; FLinearColor GetColorAndOpacity() const; bool GetIsFocusable() const; EButtonPressMethod::Type GetPressMethod() const; const FButtonStyle& GetStyle() const; EButtonTouchMethod::Type GetTouchMethod() const; UFUNCTION() bool IsPressed() const; UFUNCTION() void SetAllowDragDrop(bool bInAllowDragDrop);
	UFUNCTION() void SetBackgroundColor(FLinearColor InBackgroundColor); UFUNCTION() void SetClickMethod(EButtonClickMethod::Type InClickMethod); UFUNCTION() void SetColorAndOpacity(FLinearColor InColorAndOpacity); UFUNCTION() void SetPressMethod(EButtonPressMethod::Type InPressMethod); UFUNCTION() void SetStyle(const FButtonStyle& InStyle); UFUNCTION() void SetTouchMethod(EButtonTouchMethod::Type InTouchMethod);
	virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; virtual void PostLoad() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	void InitIsFocusable(bool InIsFocusable); FReply SlateHandleClicked(); FReply SlateHandleDragDetected(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent); void SlateHandleDragEnter(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent); void SlateHandleDragLeave(const FDragDropEvent& DragDropEvent); FReply SlateHandleDragOver(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent);
	FReply SlateHandleDrop(const FGeometry& MyGeometry, const FDragDropEvent& DragDropEvent); void SlateHandleHovered(); void SlateHandleOnLostFocus(); void SlateHandleOnReceivedFocus(); void SlateHandlePressed(); void SlateHandleReleased(); void SlateHandleUnhovered(); virtual UClass* GetSlotClass() const override; virtual void OnSlotAdded(UPanelSlot* Slot) override; virtual void OnSlotRemoved(UPanelSlot* Slot) override;
	virtual TSharedPtr<SWidget> GetAccessibleWidget() const override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SButton> MyButton;
#if WITH_EDITOR
	virtual TSharedRef<SWidget> RebuildDesignWidget(TSharedRef<SWidget> Content) override;
#endif
};
