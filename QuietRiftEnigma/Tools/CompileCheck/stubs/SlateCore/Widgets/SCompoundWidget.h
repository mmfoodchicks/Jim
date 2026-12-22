#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Layout/Children.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateColor.h"
#include "Styling/WidgetStyle.h"
#include "Widgets/SWidget.h"
class FArrangedChildren; class FPaintArgs;
class SCompoundWidget : public SWidget
{
	SLATE_DECLARE_WIDGET(SCompoundWidget, SWidget)
public:
	FLinearColor GetColorAndOpacity() const; const FVector2D GetContentScale() const; void SetColorAndOpacity(TAttribute<FLinearColor> InColorAndOpacity); void SetContentScale(TAttribute<FVector2D> InContentScale); void SetForegroundColor(TAttribute<FSlateColor> InForegroundColor); virtual FChildren* GetChildren() override; virtual FSlateColor GetForegroundColor() const override;
	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override; virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual void SetVisibility(TAttribute<EVisibility> InVisibility) override;
protected:
	TSlateAttributeRef<FLinearColor> GetColorAndOpacityAttribute() const; TSlateAttributeRef<FVector2D> GetContentScaleAttribute() const; TSlateAttributeRef<FSlateColor> GetForegroundColorAttribute() const; virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	struct FCompoundWidgetOneChildSlot : public TSingleWidgetChildrenWithBasicLayoutSlot<EInvalidateWidgetReason::None> { using TSingleWidgetChildrenWithBasicLayoutSlot<EInvalidateWidgetReason::None>::TSingleWidgetChildrenWithBasicLayoutSlot; }; SCompoundWidget(); virtual ~SCompoundWidget(); FCompoundWidgetOneChildSlot ChildSlot;
private:
	TSlateAttribute<FLinearColor> ColorAndOpacityAttribute; TSlateAttribute<FVector2D> ContentScaleAttribute; TSlateAttribute<FSlateColor> ForegroundColorAttribute;
};
