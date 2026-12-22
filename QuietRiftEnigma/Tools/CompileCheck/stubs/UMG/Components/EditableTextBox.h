#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Text/TextLayout.h"
#include "Layout/Margin.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/SWidget.h"
#include "Widgets/Input/IVirtualKeyboardEntry.h"
#include "Widgets/Text/ISlateEditableTextWidget.h"
#include "Components/TextWidgetTypes.h"
#include "Components/Widget.h"
class SEditableTextBox; class USlateWidgetStyleAsset;
class UEditableTextBox : public UWidget
{
	public:
		DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEditableTextBoxChangedEvent, const FText&, Text); DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEditableTextBoxCommittedEvent, const FText&, Text, ETextCommit::Type, CommitMethod);
	UE_STUB_CLASS(UEditableTextBox, UWidget)
	UEditableTextBox(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	UPROPERTY() bool AllowContextMenu; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool ClearKeyboardFocusOnCommit; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FText HintText; UPROPERTY() FGetText HintTextDelegate; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IsCaretMovedWhenGainFocus; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IsPassword;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool IsReadOnly; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") TEnumAsByte<ETextJustify::Type> Justification; UPROPERTY() TEnumAsByte<EVirtualKeyboardType::Type> KeyboardType; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") float MinimumDesiredWidth; UPROPERTY() FOnEditableTextBoxChangedEvent OnTextChanged;
	UPROPERTY() FOnEditableTextBoxCommittedEvent OnTextCommitted; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") ETextOverflowPolicy OverflowPolicy; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool RevertTextOnEscape; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool SelectAllTextOnCommit; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") bool SelectAllTextWhenFocused;
	UPROPERTY() FShapedTextOptions ShapedTextOptions; UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FText Text; UPROPERTY() FGetText TextDelegate; UPROPERTY() EVirtualKeyboardDismissAction VirtualKeyboardDismissAction; UPROPERTY() FVirtualKeyboardOptions VirtualKeyboardOptions; UPROPERTY() EVirtualKeyboardTrigger VirtualKeyboardTrigger;
	UPROPERTY() UE_DEPRECATED(5.1, "Use the getter or setter.") FEditableTextBoxStyle WidgetStyle;
	UFUNCTION() void ClearError(); bool GetClearKeyboardFocusOnCommit() const; FText GetHintText() const; bool GetIsCaretMovedWhenGainFocus() const; bool GetIsPassword() const; bool GetIsReadOnly() const; ETextJustify::Type GetJustification() const; float GetMinimumDesiredWidth() const; bool GetRevertTextOnEscape() const; bool GetSelectAllTextOnCommit() const; bool GetSelectAllTextWhenFocused() const;
	UFUNCTION() FText GetText() const; ETextOverflowPolicy GetTextOverflowPolicy() const; const FEditableTextBoxStyle& GetWidgetStyle() const; UFUNCTION() bool HasError() const; void SetClearKeyboardFocusOnCommit(bool bClearKeyboardFocusOnCommit); UFUNCTION() void SetError(FText InError); UFUNCTION() void SetForegroundColor(FLinearColor color); UFUNCTION() void SetHintText(FText InText);
	void SetIsCaretMovedWhenGainFocus(bool bIsCaretMovedWhenGainFocus); UFUNCTION() void SetIsPassword(bool bIsPassword); UFUNCTION() void SetIsReadOnly(bool bReadOnly); UFUNCTION() void SetJustification(ETextJustify::Type InJustification); void SetMinDesiredWidth(float InMinDesiredWidth); void SetRevertTextOnEscape(bool bRevertTextOnEscape); void SetSelectAllTextOnCommit(bool bSelectAllTextOnCommit);
	void SetSelectAllTextWhenFocused(bool bSelectAllTextWhenFocused); UFUNCTION() void SetText(FText InText); UFUNCTION() void SetTextOverflowPolicy(ETextOverflowPolicy InOverflowPolicy); void SetWidgetStyle(const FEditableTextBoxStyle& InStyle); virtual void SynchronizeProperties() override; virtual void ReleaseSlateResources(bool bReleaseChildren) override; virtual void Serialize(FArchive& Ar) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
protected:
	virtual void HandleOnTextChanged(const FText& Text); virtual void HandleOnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod); virtual TSharedPtr<SWidget> GetAccessibleWidget() const override; virtual TSharedRef<SWidget> RebuildWidget() override; TSharedPtr<SEditableTextBox> MyEditableTextBlock;
#if WITH_EDITOR
	FText K2_Gate_HintText(); FText K2_Gate_Text();
#endif
private:
	bool bIsFontDeprecationDone;
};
