#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"
class FPaintArgs; class FSlateWindowElementList;
class SImage : public SLeafWidget
{
	SLATE_DECLARE_WIDGET(SImage, SLeafWidget)
public:
	SLATE_BEGIN_ARGS(SImage) {} SLATE_ATTRIBUTE(const FSlateBrush*, Image) SLATE_ATTRIBUTE(FSlateColor, ColorAndOpacity) SLATE_ATTRIBUTE(TOptional<FVector2D>, DesiredSizeOverride) SLATE_ARGUMENT(bool, FlipForRightToLeftFlowDirection) SLATE_EVENT(FPointerEventHandler, OnMouseButtonDown) SLATE_END_ARGS()
public:
	SImage(); virtual ~SImage();
	void Construct(const FArguments& InArgs); void FlipForRightToLeftFlowDirection(bool InbFlipForRightToLeftFlowDirection); void InvalidateImage(); void SetColorAndOpacity(TAttribute<FSlateColor> InColorAndOpacity); void SetColorAndOpacity(FLinearColor InColorAndOpacity); void SetDesiredSizeOverride(TAttribute<TOptional<FVector2D>> InDesiredSizeOverride); void SetImage(TAttribute<const FSlateBrush*> InImage);
	virtual TSharedRef<FSlateAccessibleWidget> CreateAccessibleWidget() override; virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
protected:
	TSlateAttributeRef<FSlateColor> GetColorAndOpacityAttribute() const; TSlateAttributeRef<TOptional<FVector2D>> GetDesiredSizeOverrideAttribute() const; TSlateAttributeRef<const FSlateBrush*> GetImageAttribute() const; virtual FVector2D ComputeDesiredSize(float) const override;
private:
	TSlateAttribute<FSlateColor> ColorAndOpacityAttribute; TSlateAttribute<TOptional<FVector2D>> DesiredSizeOverrideAttribute; TSlateAttribute<const FSlateBrush*> ImageAttribute;
};
