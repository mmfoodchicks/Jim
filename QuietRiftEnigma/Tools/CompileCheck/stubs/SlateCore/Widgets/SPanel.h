#pragma once
#include "CoreMinimal.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Children.h"
#include "Widgets/SWidget.h"
class FPaintArgs; class FSlateWindowElementList;
class SPanel : public SWidget
{
	SLATE_DECLARE_WIDGET(SPanel, SWidget)
public:
	void Construct(); virtual FVector2D ComputeDesiredSize(float) const override = 0; virtual FChildren* GetChildren() override = 0; virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override = 0;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override; virtual void SetVisibility(TAttribute<EVisibility> InVisibility) override;
protected:
	int32 PaintArrangedChildren(const FPaintArgs& Args, const FArrangedChildren& ArrangedChildren, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const; SPanel(); virtual ~SPanel();
};
