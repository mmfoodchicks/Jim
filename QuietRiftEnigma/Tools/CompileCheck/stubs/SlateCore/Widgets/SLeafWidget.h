#pragma once
#include "CoreMinimal.h"
#include "Layout/Children.h"
#include "Widgets/SWidget.h"
class FArrangedChildren; class FPaintArgs; class FSlateWindowElementList;
class SLeafWidget : public SWidget
{
	SLATE_DECLARE_WIDGET(SLeafWidget, SWidget)
public:
	virtual void SetVisibility(TAttribute<EVisibility> InVisibility) override final; virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override = 0; virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override = 0; virtual FChildren* GetChildren() override final; virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override final;
protected:
	SLeafWidget(); virtual ~SLeafWidget();
};
