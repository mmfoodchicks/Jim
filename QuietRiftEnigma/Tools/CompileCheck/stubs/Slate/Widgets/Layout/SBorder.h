#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Input/Reply.h"
#include "Layout/Margin.h"
#include "SlotBase.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateColor.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SWidget.h"
class FPaintArgs; class FSlateWindowElementList; struct FSlateBrush;
class SBorder : public SCompoundWidget
{
	SLATE_DECLARE_WIDGET(SBorder, SCompoundWidget)
public:
	SLATE_BEGIN_ARGS(SBorder) {} SLATE_DEFAULT_SLOT(FArguments, Content) SLATE_ARGUMENT(EHorizontalAlignment, HAlign) SLATE_ARGUMENT(EVerticalAlignment, VAlign) SLATE_EVENT(FPointerEventHandler, OnMouseButtonDown) SLATE_EVENT(FPointerEventHandler, OnMouseButtonUp) SLATE_EVENT(FPointerEventHandler, OnMouseMove) SLATE_EVENT(FPointerEventHandler, OnMouseDoubleClick) SLATE_ATTRIBUTE(const FSlateBrush*, BorderImage) SLATE_ATTRIBUTE(FVector2D, ContentScale) SLATE_ATTRIBUTE(FVector2D, DesiredSizeScale) SLATE_ATTRIBUTE(FLinearColor, ColorAndOpacity) SLATE_ATTRIBUTE(FSlateColor, BorderBackgroundColor) SLATE_ATTRIBUTE(FSlateColor, ForegroundColor) SLATE_ATTRIBUTE(bool, ShowEffectWhenDisabled) SLATE_ARGUMENT(bool, FlipForRightToLeftFlowDirection)
		WidgetArgsType& Padding(const TAttribute<FMargin>& InAttribute) { _Padding = InAttribute; return *this; } FArguments& Padding(float Uniform); FArguments& Padding(float Horizontal, float Vertical); FArguments& Padding(float Left, float Top, float Right, float Bottom); TAttribute<FMargin> _Padding;
	SLATE_END_ARGS()
public:
	SBorder(); virtual ~SBorder();
	void ClearContent(); void Construct(const FArguments& InArgs); FSlateColor GetBorderBackgroundColor() const; const FSlateBrush* GetBorderImage() const; const TSharedRef<SWidget>& GetContent() const; void SetBorderBackgroundColor(TAttribute<FSlateColor> InColorAndOpacity); void SetBorderImage(TAttribute<const FSlateBrush*> InBorderImage); virtual void SetContent(TSharedRef<SWidget> InContent);
	void SetDesiredSizeScale(TAttribute<FVector2D> InDesiredSizeScale); void SetHAlign(EHorizontalAlignment HAlign); void SetPadding(TAttribute<FMargin> InPadding); void SetShowEffectWhenDisabled(TAttribute<bool> InShowEffectWhenDisabled); void SetVAlign(EVerticalAlignment VAlign);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
protected:
	TSlateAttributeRef<FSlateColor> GetBorderBackgroundColorAttribute() const; TSlateAttributeRef<const FSlateBrush*> GetBorderImageAttribute() const; FVector2D GetDesiredSizeScale() const; TSlateAttributeRef<FVector2D> GetDesiredSizeScaleAttribute() const; bool GetShowDisabledEffect() const; TSlateAttributeRef<bool> GetShowDisabledEffectAttribute() const; virtual FVector2D ComputeDesiredSize(float) const override;
private:
	bool bFlipForRightToLeftFlowDirection; TSlateAttribute<FSlateColor> BorderBackgroundColorAttribute; TSlateAttribute<const FSlateBrush*> BorderImageAttribute; TSlateAttribute<FVector2D> DesiredSizeScaleAttribute; TSlateAttribute<bool> ShowDisabledEffectAttribute;
};
