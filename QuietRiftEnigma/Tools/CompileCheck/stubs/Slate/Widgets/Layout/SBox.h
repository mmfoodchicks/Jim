#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Layout/Children.h"
#include "Layout/Margin.h"
#include "Types/SlateStructs.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SPanel.h"
#include "Widgets/SWidget.h"
class FArrangedChildren; class FPaintArgs; class FSlateWindowElementList;
class SBox : public SPanel
{
	SLATE_DECLARE_WIDGET(SBox, SPanel)
public:
	SLATE_BEGIN_ARGS(SBox) {} SLATE_ARGUMENT(EHorizontalAlignment, HAlign) SLATE_ARGUMENT(EVerticalAlignment, VAlign) SLATE_ATTRIBUTE(FOptionalSize, WidthOverride) SLATE_ATTRIBUTE(FOptionalSize, HeightOverride) SLATE_ATTRIBUTE(FOptionalSize, MinDesiredWidth) SLATE_ATTRIBUTE(FOptionalSize, MinDesiredHeight) SLATE_ATTRIBUTE(FOptionalSize, MaxDesiredWidth) SLATE_ATTRIBUTE(FOptionalSize, MaxDesiredHeight) SLATE_ATTRIBUTE(FOptionalSize, MinAspectRatio) SLATE_ATTRIBUTE(FOptionalSize, MaxAspectRatio) SLATE_DEFAULT_SLOT(FArguments, Content)
		WidgetArgsType& Padding(const TAttribute<FMargin>& InAttribute) { _Padding = InAttribute; return *this; } FArguments& Padding(float Uniform); FArguments& Padding(float Horizontal, float Vertical); FArguments& Padding(float Left, float Top, float Right, float Bottom); TAttribute<FMargin> _Padding;
	SLATE_END_ARGS()
public:
	SBox(); virtual ~SBox();
	void Construct(const FArguments& InArgs); void SetContent(const TSharedRef<SWidget>& InContent); void SetHAlign(EHorizontalAlignment HAlign); void SetHeightOverride(TAttribute<FOptionalSize> InHeightOverride); void SetMaxAspectRatio(TAttribute<FOptionalSize> InMaxAspectRatio); void SetMaxDesiredHeight(TAttribute<FOptionalSize> InMaxDesiredHeight); void SetMaxDesiredWidth(TAttribute<FOptionalSize> InMaxDesiredWidth);
	void SetMinAspectRatio(TAttribute<FOptionalSize> InMinAspectRatio); void SetMinDesiredHeight(TAttribute<FOptionalSize> InMinDesiredHeight); void SetMinDesiredWidth(TAttribute<FOptionalSize> InMinDesiredWidth); void SetPadding(TAttribute<FMargin> InPadding); void SetVAlign(EVerticalAlignment VAlign); void SetWidthOverride(TAttribute<FOptionalSize> InWidthOverride); virtual FChildren* GetChildren() override;
	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override; virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
protected:
	float ComputeDesiredHeight() const; float ComputeDesiredWidth() const; virtual FVector2D ComputeDesiredSize(float) const override; struct FBoxOneChildSlot : public TSingleWidgetChildrenWithBasicLayoutSlot<EInvalidateWidgetReason::None> { using TSingleWidgetChildrenWithBasicLayoutSlot<EInvalidateWidgetReason::None>::TSingleWidgetChildrenWithBasicLayoutSlot; }; FBoxOneChildSlot ChildSlot;
private:
	TSlateAttribute<FOptionalSize> HeightOverride; TSlateAttribute<FOptionalSize> MaxAspectRatio; TSlateAttribute<FOptionalSize> MaxDesiredHeight; TSlateAttribute<FOptionalSize> MaxDesiredWidth; TSlateAttribute<FOptionalSize> MinAspectRatio; TSlateAttribute<FOptionalSize> MinDesiredHeight; TSlateAttribute<FOptionalSize> MinDesiredWidth; TSlateAttribute<FOptionalSize> WidthOverride;
};
