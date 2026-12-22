#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Margin.h"
#include "Sound/SlateSound.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateWidgetStyle.h"
#include "Types/SlateEnums.h"
enum class EConsumeMouseWheel : uint8 { WhenScrollingPossible, Always, Never };
namespace ESlateCheckBoxType { enum Type : int { CheckBox, ToggleButton }; }
enum class ECheckBoxState : uint8 { Unchecked, Checked, Undetermined };
enum class ETextTransformPolicy : uint8 { None = 0, ToLower, ToUpper };
enum class ETextOverflowPolicy : uint8 { Clip = 0, Ellipsis, MultilineEllipsis, MiddleEllipsis };
struct FCheckBoxStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FCheckBoxStyle)
	FCheckBoxStyle(); FCheckBoxStyle(const FCheckBoxStyle&); virtual ~FCheckBoxStyle(); FCheckBoxStyle& operator=(const FCheckBoxStyle&);
	UPROPERTY() FSlateBrush BackgroundHoveredImage; UPROPERTY() FSlateBrush BackgroundImage; UPROPERTY() FSlateBrush BackgroundPressedImage; UPROPERTY() FSlateColor BorderBackgroundColor; UPROPERTY() TEnumAsByte<ESlateCheckBoxType::Type> CheckBoxType; UPROPERTY() FSlateColor CheckedForeground; UPROPERTY() FSlateColor CheckedHoveredForeground; UPROPERTY() FSlateBrush CheckedHoveredImage;
	UPROPERTY() FSlateBrush CheckedImage; UPROPERTY() FSlateColor CheckedPressedForeground; UPROPERTY() FSlateBrush CheckedPressedImage; UPROPERTY() FSlateSound CheckedSlateSound; UPROPERTY() FSlateColor ForegroundColor; UPROPERTY() FSlateColor HoveredForeground; UPROPERTY() FSlateSound HoveredSlateSound; UPROPERTY() FMargin Padding; UPROPERTY() FSlateColor PressedForeground; UPROPERTY() FSlateBrush UncheckedHoveredImage;
	UPROPERTY() FSlateBrush UncheckedImage; UPROPERTY() FSlateBrush UncheckedPressedImage; UPROPERTY() FSlateSound UncheckedSlateSound; UPROPERTY() FSlateColor UndeterminedForeground; UPROPERTY() FSlateBrush UndeterminedHoveredImage; UPROPERTY() FSlateBrush UndeterminedImage; UPROPERTY() FSlateBrush UndeterminedPressedImage;
	void PostSerialize(const FArchive& Ar); FCheckBoxStyle& SetBackgroundHoveredImage(const FSlateBrush& InBackgroundHoveredImage); FCheckBoxStyle& SetBackgroundImage(const FSlateBrush& InBackgroundImage); FCheckBoxStyle& SetBackgroundPressedImage(const FSlateBrush& InBackgroundPressedImage); FCheckBoxStyle& SetBorderBackgroundColor(const FSlateColor& InBorderBackgroundColor);
	FCheckBoxStyle& SetCheckBoxType(ESlateCheckBoxType::Type InCheckBoxType); FCheckBoxStyle& SetCheckedForegroundColor(const FSlateColor& InCheckedForeground); FCheckBoxStyle& SetCheckedHoveredForegroundColor(const FSlateColor& InCheckedHoveredForeground); FCheckBoxStyle& SetCheckedHoveredImage(const FSlateBrush& InCheckedHoveredImage); FCheckBoxStyle& SetCheckedImage(const FSlateBrush& InCheckedImage);
	FCheckBoxStyle& SetCheckedPressedForegroundColor(const FSlateColor& InCheckedPressedForeground); FCheckBoxStyle& SetCheckedPressedImage(const FSlateBrush& InCheckedPressedImage); FCheckBoxStyle& SetCheckedSound(const FSlateSound& InCheckedSound); FCheckBoxStyle& SetForegroundColor(const FSlateColor& InForegroundColor); FCheckBoxStyle& SetHoveredForegroundColor(const FSlateColor& InHoveredForeground);
	FCheckBoxStyle& SetHoveredSound(const FSlateSound& InHoveredSound); FCheckBoxStyle& SetPadding(const FMargin& InPadding); FCheckBoxStyle& SetPressedForegroundColor(const FSlateColor& InPressedForeground); FCheckBoxStyle& SetUncheckedHoveredImage(const FSlateBrush& InUncheckedHoveredImage); FCheckBoxStyle& SetUncheckedImage(const FSlateBrush& InUncheckedImage);
	FCheckBoxStyle& SetUncheckedPressedImage(const FSlateBrush& InUncheckedPressedImage); FCheckBoxStyle& SetUncheckedSound(const FSlateSound& InUncheckedSound); FCheckBoxStyle& SetUndeterminedForegroundColor(const FSlateColor& InUndeterminedForeground); FCheckBoxStyle& SetUndeterminedHoveredImage(const FSlateBrush& InUndeterminedHoveredImage); FCheckBoxStyle& SetUndeterminedImage(const FSlateBrush& InUndeterminedImage);
	FCheckBoxStyle& SetUndeterminedPressedImage(const FSlateBrush& InUndeterminedPressedImage); void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FCheckBoxStyle& GetDefault(); static const FName TypeName;
};
struct FTextBlockStyle : public FSlateWidgetStyle
{
	struct CompareParams;
	UE_STUB_STRUCT(FTextBlockStyle)
	FTextBlockStyle(); FTextBlockStyle(const FTextBlockStyle&); virtual ~FTextBlockStyle(); FTextBlockStyle& operator=(const FTextBlockStyle&);
	UPROPERTY() FSlateColor ColorAndOpacity; UPROPERTY() FSlateFontInfo Font; UPROPERTY() FSlateColor HighlightColor; UPROPERTY() FSlateBrush HighlightShape; UPROPERTY() ETextOverflowPolicy OverflowPolicy; UPROPERTY() FSlateColor SelectedBackgroundColor; UPROPERTY() FLinearColor ShadowColorAndOpacity; UPROPERTY() FDeprecateSlateVector2D ShadowOffset; UPROPERTY() FSlateBrush StrikeBrush;
	UPROPERTY() ETextTransformPolicy TransformPolicy; UPROPERTY() FSlateBrush UnderlineBrush;
	FTextBlockStyle& SetColorAndOpacity(const FSlateColor& InColorAndOpacity); FTextBlockStyle& SetFont(const UObject* InFontObject, const float InSize, const FName& InTypefaceFontName = NAME_None); FTextBlockStyle& SetFont(const ANSICHAR* InFontName, float InSize); FTextBlockStyle& SetFont(const WIDECHAR* InFontName, float InSize); FTextBlockStyle& SetFont(const FString& InFontName, float InSize);
	FTextBlockStyle& SetFont(const FName& InFontName, float InSize); FTextBlockStyle& SetFont(const FSlateFontInfo& InFont); FTextBlockStyle& SetFont(TSharedPtr<const FCompositeFont> InCompositeFont, const float InSize, const FName& InTypefaceFontName = NAME_None); FTextBlockStyle& SetFontMaterial(UObject* InMaterial); FTextBlockStyle& SetFontName(const FString& InFontName);
	FTextBlockStyle& SetFontName(const FName& InFontName); FTextBlockStyle& SetFontName(const ANSICHAR* InFontName); FTextBlockStyle& SetFontName(const WIDECHAR* InFontName); FTextBlockStyle& SetFontOutlineMaterial(UObject* InMaterial); FTextBlockStyle& SetFontSize(float InSize); FTextBlockStyle& SetHighlightColor(const FSlateColor& InHighlightColor);
	FTextBlockStyle& SetHighlightShape(const FSlateBrush& InHighlightShape); FTextBlockStyle& SetOverflowPolicy(const ETextOverflowPolicy& InOverflowPolicy); FTextBlockStyle& SetSelectedBackgroundColor(const FSlateColor& InSelectedBackgroundColor); FTextBlockStyle& SetShadowColorAndOpacity(const FLinearColor& InShadowColorAndOpacity);
	FTextBlockStyle& SetShadowOffset(const UE::Slate::FDeprecateVector2DParameter& InShadowOffset); FTextBlockStyle& SetStrikeBrush(const FSlateBrush& InStrikeBrush); FTextBlockStyle& SetTransformPolicy(const ETextTransformPolicy& InTransformPolicy); FTextBlockStyle& SetTypefaceFontName(const FName& InTypefaceFontName); FTextBlockStyle& SetUnderlineBrush(const FSlateBrush& InUnderlineBrush); void UnlinkColors();
	virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FTextBlockStyle& GetDefault(); bool IsIdenticalTo(const FTextBlockStyle& InOther) const; bool IsIdenticalTo(const CompareParams& InNewStyleParams) const; static const FName TypeName;
};
struct FButtonStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FButtonStyle)
	FButtonStyle(); FButtonStyle(const FButtonStyle&); virtual ~FButtonStyle(); FButtonStyle& operator=(const FButtonStyle&);
	UPROPERTY() FSlateSound ClickedSlateSound; UPROPERTY() FSlateBrush Disabled; UPROPERTY() FSlateColor DisabledForeground; UPROPERTY() FSlateBrush Hovered; UPROPERTY() FSlateColor HoveredForeground; UPROPERTY() FSlateSound HoveredSlateSound; UPROPERTY() FSlateBrush Normal; UPROPERTY() FSlateColor NormalForeground; UPROPERTY() FMargin NormalPadding; UPROPERTY() FSlateBrush Pressed;
	UPROPERTY() FSlateColor PressedForeground; UPROPERTY() FMargin PressedPadding; UPROPERTY() FSlateSound PressedSlateSound;
	void PostSerialize(const FArchive& Ar); FButtonStyle& SetClickedSound(const FSlateSound& InClickedSound); FButtonStyle& SetDisabled(const FSlateBrush& InDisabled); FButtonStyle& SetDisabledForeground(const FSlateColor& InDisabledForeground); FButtonStyle& SetHovered(const FSlateBrush& InHovered); FButtonStyle& SetHoveredForeground(const FSlateColor& InHoveredForeground);
	FButtonStyle& SetHoveredSound(const FSlateSound& InHoveredSound); FButtonStyle& SetNormal(const FSlateBrush& InNormal); FButtonStyle& SetNormalForeground(const FSlateColor& InNormalForeground); FButtonStyle& SetNormalPadding(const FMargin& InNormalPadding); FButtonStyle& SetPressed(const FSlateBrush& InPressed); FButtonStyle& SetPressedForeground(const FSlateColor& InPressedForeground);
	FButtonStyle& SetPressedPadding(const FMargin& InPressedPadding); FButtonStyle& SetPressedSound(const FSlateSound& InPressedSound); void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FButtonStyle& GetDefault(); static const FName TypeName;
};
struct FComboButtonStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FComboButtonStyle)
	FComboButtonStyle(); FComboButtonStyle(const FComboButtonStyle&); virtual ~FComboButtonStyle(); FComboButtonStyle& operator=(const FComboButtonStyle&);
	UPROPERTY() FButtonStyle ButtonStyle; UPROPERTY() FMargin ContentPadding; UPROPERTY() TEnumAsByte<EVerticalAlignment> DownArrowAlign; UPROPERTY() FSlateBrush DownArrowImage; UPROPERTY() FMargin DownArrowPadding; UPROPERTY() FSlateBrush MenuBorderBrush; UPROPERTY() FMargin MenuBorderPadding; UPROPERTY() FLinearColor ShadowColorAndOpacity; UPROPERTY() FDeprecateSlateVector2D ShadowOffset;
	FComboButtonStyle& SetButtonStyle(const FButtonStyle& InButtonStyle); FComboButtonStyle& SetContentPadding(const FMargin& InContentPadding); FComboButtonStyle& SetDownArrowAlignment(const EVerticalAlignment& InVAlign); FComboButtonStyle& SetDownArrowImage(const FSlateBrush& InDownArrowImage); FComboButtonStyle& SetDownArrowPadding(const FMargin& InDownArrowPadding);
	FComboButtonStyle& SetMenuBorderBrush(const FSlateBrush& InMenuBorderBrush); FComboButtonStyle& SetMenuBorderPadding(const FMargin& InMenuBorderPadding); FComboButtonStyle& SetShadowColorAndOpacity(const FLinearColor& InShadowColorAndOpacity); FComboButtonStyle& SetShadowOffset(const UE::Slate::FDeprecateVector2DParameter& InShadowOffset); void UnlinkColors();
	virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FComboButtonStyle& GetDefault(); static const FName TypeName;
};
struct FComboBoxStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FComboBoxStyle)
	FComboBoxStyle(); FComboBoxStyle(const FComboBoxStyle&); virtual ~FComboBoxStyle(); FComboBoxStyle& operator=(const FComboBoxStyle&);
	UPROPERTY() FComboButtonStyle ComboButtonStyle; UPROPERTY() FMargin ContentPadding; UPROPERTY() FMargin MenuRowPadding; UPROPERTY() FSlateSound PressedSlateSound; UPROPERTY() FSlateSound SelectionChangeSlateSound;
	void PostSerialize(const FArchive& Ar); FComboBoxStyle& SetComboButtonStyle(const FComboButtonStyle& InComboButtonStyle); FComboBoxStyle& SetContentPadding(const FMargin& InContentPadding); FComboBoxStyle& SetMenuRowPadding(const FMargin& InMenuRowPadding); FComboBoxStyle& SetPressedSound(const FSlateSound& InPressedSound); FComboBoxStyle& SetSelectionChangeSound(const FSlateSound& InSelectionChangeSound);
	void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FComboBoxStyle& GetDefault(); static const FName TypeName;
};
struct FEditableTextStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FEditableTextStyle)
	FEditableTextStyle(); FEditableTextStyle(const FEditableTextStyle&); virtual ~FEditableTextStyle(); FEditableTextStyle& operator=(const FEditableTextStyle&);
	UPROPERTY() FSlateBrush BackgroundImageComposing; UPROPERTY() FSlateBrush BackgroundImageSelected; UPROPERTY() FSlateBrush CaretImage; UPROPERTY() FSlateColor ColorAndOpacity; UPROPERTY() FSlateFontInfo Font;
	FEditableTextStyle& SetBackgroundImageComposing(const FSlateBrush& InBackgroundImageComposing); FEditableTextStyle& SetBackgroundImageSelected(const FSlateBrush& InBackgroundImageSelected); FEditableTextStyle& SetCaretImage(const FSlateBrush& InCaretImage); FEditableTextStyle& SetColorAndOpacity(const FSlateColor& InColorAndOpacity); FEditableTextStyle& SetFont(const FSlateFontInfo& InFont);
	FEditableTextStyle& SetFont(const FName& InFontName, float InSize); FEditableTextStyle& SetFontMaterial(UObject* InMaterial); FEditableTextStyle& SetFontOutlineMaterial(UObject* InMaterial); void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FEditableTextStyle& GetDefault(); static const FName TypeName;
};
struct FScrollBarStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FScrollBarStyle)
	FScrollBarStyle(); FScrollBarStyle(const FScrollBarStyle&); virtual ~FScrollBarStyle(); FScrollBarStyle& operator=(const FScrollBarStyle&);
	UPROPERTY() FSlateBrush DraggedThumbImage; UPROPERTY() FSlateBrush HorizontalBackgroundImage; UPROPERTY() FSlateBrush HorizontalBottomSlotImage; UPROPERTY() FSlateBrush HorizontalTopSlotImage; UPROPERTY() FSlateBrush HoveredThumbImage; UPROPERTY() FSlateBrush NormalThumbImage; UPROPERTY() float Thickness; UPROPERTY() FSlateBrush VerticalBackgroundImage; UPROPERTY() FSlateBrush VerticalBottomSlotImage;
	UPROPERTY() FSlateBrush VerticalTopSlotImage;
	FScrollBarStyle& SetDraggedThumbImage(const FSlateBrush& InDraggedThumbImage); FScrollBarStyle& SetHorizontalBackgroundImage(const FSlateBrush& InHorizontalBackgroundImage); FScrollBarStyle& SetHorizontalBottomSlotImage(const FSlateBrush& Value); FScrollBarStyle& SetHorizontalTopSlotImage(const FSlateBrush& Value); FScrollBarStyle& SetHoveredThumbImage(const FSlateBrush& InHoveredThumbImage);
	FScrollBarStyle& SetNormalThumbImage(const FSlateBrush& InNormalThumbImage); FScrollBarStyle& SetThickness(float InThickness); FScrollBarStyle& SetVerticalBackgroundImage(const FSlateBrush& InVerticalBackgroundImage); FScrollBarStyle& SetVerticalBottomSlotImage(const FSlateBrush& Value); FScrollBarStyle& SetVerticalTopSlotImage(const FSlateBrush& Value); void UnlinkColors();
	virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FScrollBarStyle& GetDefault(); static const FName TypeName;
};
struct FEditableTextBoxStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FEditableTextBoxStyle)
	FEditableTextBoxStyle(); FEditableTextBoxStyle(const FEditableTextBoxStyle&); virtual ~FEditableTextBoxStyle(); FEditableTextBoxStyle& operator=(const FEditableTextBoxStyle&);
	UPROPERTY() FSlateColor BackgroundColor; UPROPERTY() FSlateBrush BackgroundImageFocused; UPROPERTY() FSlateBrush BackgroundImageHovered; UPROPERTY() FSlateBrush BackgroundImageNormal; UPROPERTY() FSlateBrush BackgroundImageReadOnly; UPROPERTY() FSlateColor FocusedForegroundColor; UPROPERTY() FSlateColor ForegroundColor; UPROPERTY() FMargin HScrollBarPadding; UPROPERTY() FMargin Padding;
	UPROPERTY() FSlateColor ReadOnlyForegroundColor; UPROPERTY() FScrollBarStyle ScrollBarStyle; UPROPERTY() FTextBlockStyle TextStyle; UPROPERTY() FMargin VScrollBarPadding;
	FEditableTextBoxStyle& SetBackgroundColor(const FSlateColor& InBackgroundColor); FEditableTextBoxStyle& SetBackgroundImageFocused(const FSlateBrush& InBackgroundImageFocused); FEditableTextBoxStyle& SetBackgroundImageHovered(const FSlateBrush& InBackgroundImageHovered); FEditableTextBoxStyle& SetBackgroundImageNormal(const FSlateBrush& InBackgroundImageNormal);
	FEditableTextBoxStyle& SetBackgroundImageReadOnly(const FSlateBrush& InBackgroundImageReadOnly); FEditableTextBoxStyle& SetFocusedForegroundColor(const FSlateColor& InFocusedForegroundColor); FEditableTextBoxStyle& SetForegroundColor(const FSlateColor& InForegroundColor); FEditableTextBoxStyle& SetHScrollBarPadding(const FMargin& InPadding); FEditableTextBoxStyle& SetPadding(const FMargin& InPadding);
	FEditableTextBoxStyle& SetReadOnlyForegroundColor(const FSlateColor& InReadOnlyForegroundColor); FEditableTextBoxStyle& SetScrollBarStyle(const FScrollBarStyle& InScrollBarStyle); FEditableTextBoxStyle& SetTextStyle(const FTextBlockStyle& InTextStyle); FEditableTextBoxStyle& SetVScrollBarPadding(const FMargin& InPadding); void UnlinkColors();
	virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FEditableTextBoxStyle& GetDefault(); static const FName TypeName;
};
struct FInlineEditableTextBlockStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FInlineEditableTextBlockStyle)
	FInlineEditableTextBlockStyle(); FInlineEditableTextBlockStyle(const FInlineEditableTextBlockStyle&); virtual ~FInlineEditableTextBlockStyle(); FInlineEditableTextBlockStyle& operator=(const FInlineEditableTextBlockStyle&);
	UPROPERTY() FEditableTextBoxStyle EditableTextBoxStyle; UPROPERTY() FTextBlockStyle TextStyle;
	FInlineEditableTextBlockStyle& SetEditableTextBoxStyle(const FEditableTextBoxStyle& InEditableTextBoxStyle); FInlineEditableTextBlockStyle& SetTextStyle(const FTextBlockStyle& InTextStyle); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FInlineEditableTextBlockStyle& GetDefault(); static const FName TypeName;
};
struct FProgressBarStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FProgressBarStyle)
	FProgressBarStyle(); FProgressBarStyle(const FProgressBarStyle&); virtual ~FProgressBarStyle(); FProgressBarStyle& operator=(const FProgressBarStyle&);
	UPROPERTY() FSlateBrush BackgroundImage; UPROPERTY() bool EnableFillAnimation; UPROPERTY() FSlateBrush FillImage; UPROPERTY() FSlateBrush MarqueeImage;
	FProgressBarStyle& SetBackgroundImage(const FSlateBrush& InBackgroundImage); FProgressBarStyle& SetEnableFillAnimation(bool InEnableFillAnimation); FProgressBarStyle& SetFillImage(const FSlateBrush& InFillImage); FProgressBarStyle& SetMarqueeImage(const FSlateBrush& InMarqueeImage); void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override;
	virtual const FName GetTypeName() const override; static const FProgressBarStyle& GetDefault(); static const FName TypeName;
};
struct FSliderStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FSliderStyle)
	FSliderStyle(); FSliderStyle(const FSliderStyle&); virtual ~FSliderStyle(); FSliderStyle& operator=(const FSliderStyle&);
	UPROPERTY() float BarThickness; UPROPERTY() FSlateBrush DisabledBarImage; UPROPERTY() FSlateBrush DisabledThumbImage; UPROPERTY() FSlateBrush HoveredBarImage; UPROPERTY() FSlateBrush HoveredThumbImage; UPROPERTY() FSlateBrush NormalBarImage; UPROPERTY() FSlateBrush NormalThumbImage;
	FSliderStyle& SetBarThickness(float InBarThickness); FSliderStyle& SetDisabledBarImage(const FSlateBrush& InDisabledBarImage); FSliderStyle& SetDisabledThumbImage(const FSlateBrush& InDisabledThumbImage); FSliderStyle& SetHoveredBarImage(const FSlateBrush& InHoveredBarImage); FSliderStyle& SetHoveredThumbImage(const FSlateBrush& InHoveredThumbImage);
	FSliderStyle& SetNormalBarImage(const FSlateBrush& InNormalBarImage); FSliderStyle& SetNormalThumbImage(const FSlateBrush& InNormalThumbImage); void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FSliderStyle& GetDefault(); static const FName TypeName;
};
struct FSpinBoxStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FSpinBoxStyle)
	FSpinBoxStyle(); FSpinBoxStyle(const FSpinBoxStyle&); virtual ~FSpinBoxStyle(); FSpinBoxStyle& operator=(const FSpinBoxStyle&);
	UPROPERTY() FSlateBrush ActiveBackgroundBrush; UPROPERTY() FSlateBrush ActiveFillBrush; UPROPERTY() FSlateBrush ArrowsImage; UPROPERTY() FSlateBrush BackgroundBrush; FSlateColor ForegroundColor; UPROPERTY() FSlateBrush HoveredBackgroundBrush; UPROPERTY() FSlateBrush HoveredFillBrush; UPROPERTY() FSlateBrush InactiveFillBrush; UPROPERTY() FMargin InsetPadding; UPROPERTY() FMargin TextPadding;
	FSpinBoxStyle& SetActiveBackgroundBrush(const FSlateBrush& InBackgroundBrush); FSpinBoxStyle& SetActiveFillBrush(const FSlateBrush& InActiveFillBrush); FSpinBoxStyle& SetArrowsImage(const FSlateBrush& InArrowsImage); FSpinBoxStyle& SetBackgroundBrush(const FSlateBrush& InBackgroundBrush); FSpinBoxStyle& SetForegroundColor(const FSlateColor& InForegroundColor);
	FSpinBoxStyle& SetHoveredBackgroundBrush(const FSlateBrush& InHoveredBackgroundBrush); FSpinBoxStyle& SetHoveredFillBrush(const FSlateBrush& InHoveredBrush); FSpinBoxStyle& SetInactiveFillBrush(const FSlateBrush& InInactiveFillBrush); FSpinBoxStyle& SetInsetPadding(const FMargin& InInsetPadding); FSpinBoxStyle& SetTextPadding(const FMargin& InTextPadding); void UnlinkColors();
	virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FSpinBoxStyle& GetDefault(); static const FName TypeName;
};
struct FTableRowStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FTableRowStyle)
	FTableRowStyle(); FTableRowStyle(const FTableRowStyle&); virtual ~FTableRowStyle(); FTableRowStyle& operator=(const FTableRowStyle&);
	UPROPERTY() FSlateBrush ActiveBrush; UPROPERTY() FSlateBrush ActiveHighlightedBrush; UPROPERTY() FSlateBrush ActiveHoveredBrush; UPROPERTY() bool bUseParentRowBrush; UPROPERTY() FSlateBrush DropIndicator_Above; UPROPERTY() FSlateBrush DropIndicator_Below; UPROPERTY() FSlateBrush DropIndicator_Onto; UPROPERTY() FSlateBrush EvenRowBackgroundBrush; UPROPERTY() FSlateBrush EvenRowBackgroundHoveredBrush;
	UPROPERTY() FSlateBrush InactiveBrush; UPROPERTY() FSlateBrush InactiveHighlightedBrush; UPROPERTY() FSlateBrush InactiveHoveredBrush; UPROPERTY() FSlateBrush OddRowBackgroundBrush; UPROPERTY() FSlateBrush OddRowBackgroundHoveredBrush; UPROPERTY() FSlateBrush ParentRowBackgroundBrush; UPROPERTY() FSlateBrush ParentRowBackgroundHoveredBrush; UPROPERTY() FSlateColor SelectedTextColor;
	UPROPERTY() FSlateBrush SelectorFocusedBrush; UPROPERTY() FSlateColor TextColor;
	FTableRowStyle& SetActiveBrush(const FSlateBrush& InActiveBrush); FTableRowStyle& SetActiveHighlightedBrush(const FSlateBrush& InActiveHighlightedBrush); FTableRowStyle& SetActiveHoveredBrush(const FSlateBrush& InActiveHoveredBrush); FTableRowStyle& SetDropIndicator_Above(const FSlateBrush& InValue); FTableRowStyle& SetDropIndicator_Below(const FSlateBrush& InValue);
	FTableRowStyle& SetDropIndicator_Onto(const FSlateBrush& InValue); FTableRowStyle& SetEvenRowBackgroundBrush(const FSlateBrush& InEvenRowBackgroundBrush); FTableRowStyle& SetEvenRowBackgroundHoveredBrush(const FSlateBrush& InEvenRowBackgroundHoveredBrush); FTableRowStyle& SetInactiveBrush(const FSlateBrush& InInactiveBrush); FTableRowStyle& SetInactiveHighlightedBrush(const FSlateBrush& InInactiveHighlightedBrush);
	FTableRowStyle& SetInactiveHoveredBrush(const FSlateBrush& InInactiveHoveredBrush); FTableRowStyle& SetOddRowBackgroundBrush(const FSlateBrush& InOddRowBackgroundBrush); FTableRowStyle& SetOddRowBackgroundHoveredBrush(const FSlateBrush& InOddRowBackgroundHoveredBrush); FTableRowStyle& SetParentRowBackgroundBrush(const FSlateBrush& InParentRowBackgroundBrush);
	FTableRowStyle& SetParentRowBackgroundHoveredBrush(const FSlateBrush& InParentRowBackgroundHoveredBrush); FTableRowStyle& SetSelectedTextColor(const FSlateColor& InSelectedTextColor); FTableRowStyle& SetSelectorFocusedBrush(const FSlateBrush& InSelectorFocusedBrush); FTableRowStyle& SetTextColor(const FSlateColor& InTextColor); FTableRowStyle& SetUseParentRowBrush(bool InUseParentRowBrush); void UnlinkColors();
	virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FTableRowStyle& GetDefault(); static const FName TypeName;
};
struct FScrollBoxStyle : public FSlateWidgetStyle
{
	UE_STUB_STRUCT(FScrollBoxStyle)
	FScrollBoxStyle(); FScrollBoxStyle(const FScrollBoxStyle&); virtual ~FScrollBoxStyle(); FScrollBoxStyle& operator=(const FScrollBoxStyle&);
	UPROPERTY() float BarThickness; UPROPERTY() FSlateBrush BottomShadowBrush; UPROPERTY() FMargin HorizontalScrolledContentPadding; UPROPERTY() FSlateBrush LeftShadowBrush; UPROPERTY() FSlateBrush RightShadowBrush; UPROPERTY() FSlateBrush TopShadowBrush; UPROPERTY() FMargin VerticalScrolledContentPadding;
	FScrollBoxStyle& SetBarThickness(float InBarThickness); FScrollBoxStyle& SetBottomShadowBrush(const FSlateBrush& InBottomShadowBrush); FScrollBoxStyle& SetHorizontalScrolledContentPadding(const FMargin& InPadding); FScrollBoxStyle& SetLeftShadowBrush(const FSlateBrush& InLeftShadowBrush); FScrollBoxStyle& SetRightShadowBrush(const FSlateBrush& InRightShadowBrush);
	FScrollBoxStyle& SetTopShadowBrush(const FSlateBrush& InTopShadowBrush); FScrollBoxStyle& SetVerticalScrolledContentPadding(const FMargin& InPadding); void UnlinkColors(); virtual void GetResources(TArray<const FSlateBrush*>& OutBrushes) const override; virtual const FName GetTypeName() const override; static const FScrollBoxStyle& GetDefault(); static const FName TypeName;
};
