#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Text/TextLayout.h"
#include "Input/Reply.h"
#include "Layout/Margin.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"
class FPaintArgs; class FSlateWindowElementList; class IBreakIterator; enum class ETextShapingMethod : uint8; struct FSlateBrush; struct FSlateTextBlockLayout;
class STextBlock : public SLeafWidget
{
	SLATE_DECLARE_WIDGET(STextBlock, SLeafWidget)
public:
	SLATE_BEGIN_ARGS(STextBlock) {} SLATE_ATTRIBUTE(FText, Text) SLATE_STYLE_ARGUMENT(FTextBlockStyle, TextStyle) SLATE_ATTRIBUTE(FSlateFontInfo, Font) SLATE_ATTRIBUTE(const FSlateBrush*, StrikeBrush) SLATE_ATTRIBUTE(const FSlateBrush*, HighlightShape) SLATE_ATTRIBUTE(FSlateColor, ColorAndOpacity) SLATE_ATTRIBUTE(FVector2D, ShadowOffset) SLATE_ATTRIBUTE(FLinearColor, ShadowColorAndOpacity) SLATE_ATTRIBUTE(FLinearColor, HighlightColor) SLATE_ATTRIBUTE(FText, HighlightText) SLATE_ATTRIBUTE(float, WrapTextAt) SLATE_ATTRIBUTE(float, LineHeightPercentage) SLATE_ATTRIBUTE(float, MinDesiredWidth) SLATE_ATTRIBUTE(bool, AutoWrapText) SLATE_ATTRIBUTE(bool, ApplyLineHeightToBottomLine) SLATE_ATTRIBUTE(ETextWrappingPolicy, WrappingPolicy) SLATE_ATTRIBUTE(ETextTransformPolicy, TransformPolicy) SLATE_ATTRIBUTE(FMargin, Margin) SLATE_ATTRIBUTE(ETextJustify::Type, Justification) SLATE_ARGUMENT(TOptional<ETextShapingMethod>, TextShapingMethod) SLATE_ARGUMENT(TOptional<ETextFlowDirection>, TextFlowDirection) SLATE_ARGUMENT(TSharedPtr<IBreakIterator>, LineBreakPolicy) SLATE_ARGUMENT(bool, SimpleTextMode) SLATE_ARGUMENT(TOptional<ETextOverflowPolicy>, OverflowPolicy) SLATE_EVENT(FPointerEventHandler, OnDoubleClicked) SLATE_END_ARGS()
public:
	STextBlock(); ~STextBlock();
	void Construct(const FArguments& InArgs); FSlateColor GetColorAndOpacity() const; FSlateFontInfo GetFont() const; FMargin GetMargin() const; float GetMinDesiredWidth() const; FLinearColor GetShadowColorAndOpacity() const; FVector2f GetShadowOffset() const; const FText& GetText() const;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const; void SetApplyLineHeightToBottomLine(TAttribute<bool> InApplyLineHeightToBottomLine); void SetAutoWrapText(TAttribute<bool> InAutoWrapText);
	void SetColorAndOpacity(TAttribute<FSlateColor> InColorAndOpacity); void SetFont(TAttribute<FSlateFontInfo> InFont); void SetHighlightColor(TAttribute<FLinearColor> InHighlightColor); void SetHighlightShape(TAttribute<const FSlateBrush*> InHighlightShape); void SetHighlightText(TAttribute<FText> InText); void SetJustification(TAttribute<ETextJustify::Type> InJustification);
	void SetLineHeightPercentage(TAttribute<float> InLineHeightPercentage); void SetMargin(TAttribute<FMargin> InMargin); void SetMinDesiredWidth(TAttribute<float> InMinDesiredWidth); void SetOverflowPolicy(TOptional<ETextOverflowPolicy> InOverflowPolicy); void SetShadowColorAndOpacity(TAttribute<FLinearColor> InShadowColorAndOpacity); void SetShadowOffset(TAttribute<FVector2D> InShadowOffset);
	void SetStrikeBrush(TAttribute<const FSlateBrush*> InStrikeBrush); void SetText(TAttribute<FText> InText); void SetTextFlowDirection(const TOptional<ETextFlowDirection>& InTextFlowDirection); void SetTextShapingMethod(const TOptional<ETextShapingMethod>& InTextShapingMethod); void SetTextStyle(const FTextBlockStyle* InTextStyle); void SetTransformPolicy(TAttribute<ETextTransformPolicy> InTransformPolicy);
	void SetWrappingPolicy(TAttribute<ETextWrappingPolicy> InWrappingPolicy); void SetWrapTextAt(TAttribute<float> InWrapTextAt); virtual FVector2D ComputeDesiredSize(float) const override; virtual TSharedRef<FSlateAccessibleWidget> CreateAccessibleWidget() override; virtual TOptional<FText> GetDefaultAccessibleText(EAccessibleType AccessibleType = EAccessibleType::Main) const override;
private:
	TSlateAttribute<bool> ApplyLineHeightToBottomLine; TSlateAttribute<bool> AutoWrapText; TSlateAttribute<FText> BoundText; bool bSimpleTextMode; TOptional<FVector2f> CachedSimpleDesiredSize; TSlateAttribute<FSlateColor> ColorAndOpacity; TSlateAttribute<FSlateFontInfo> Font; TSlateAttribute<FLinearColor> HighlightColor; TSlateAttribute<const FSlateBrush*> HighlightShape; TSlateAttribute<FText> HighlightText;
	TSlateAttribute<ETextJustify::Type> Justification; TSlateAttribute<float> LineHeightPercentage; TSlateAttribute<FMargin> Margin; TSlateAttribute<float> MinDesiredWidth; TSlateAttribute<FLinearColor> ShadowColorAndOpacity; TSlateAttribute<FVector2D> ShadowOffset; TSlateAttribute<const FSlateBrush*> StrikeBrush; FTextBlockStyle TextStyle; TSlateAttribute<ETextTransformPolicy> TransformPolicy;
	TSlateAttribute<ETextWrappingPolicy> WrappingPolicy; TSlateAttribute<float> WrapTextAt;
	const FSlateColor& GetColorAndOpacityRef() const; const FSlateFontInfo& GetFontRef() const; FSlateColor GetHighlightColor() const; const FSlateBrush* GetHighlightShape() const; const FLinearColor& GetShadowColorAndOpacityRef() const; const FSlateBrush* GetStrikeBrush() const; ETextTransformPolicy GetTransformPolicyImpl() const;
};
