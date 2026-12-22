#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Layout/BasicLayoutWidgetSlot.h"
#include "Layout/Children.h"
#include "Layout/Margin.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SPanel.h"
class FArrangedChildren; class FPaintArgs; class FSlateWindowElementList;
class SOverlay : public SPanel
{
	SLATE_DECLARE_WIDGET(SOverlay, SPanel)
public:
	class FOverlaySlot : public TBasicLayoutWidgetSlot<FOverlaySlot>
	{
	public:
		struct FSlotArguments : public TBasicLayoutWidgetSlot<FOverlaySlot>::FSlotArguments { using WidgetArgsType = FOverlaySlot::FSlotArguments; using TBasicLayoutWidgetSlot<FOverlaySlot>::FSlotArguments::FSlotArguments; WidgetArgsType& ZOrder(TOptional<int32> InArg); };
		FOverlaySlot(int32 InZOrder); void SetZOrder(int32 InOrder); int32 GetZOrder() const; void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs);
	private:
		int32 ZOrder;
	};
	SLATE_BEGIN_ARGS(SOverlay) {} SLATE_SUPPORTS_SLOT(SOverlay::FOverlaySlot) SLATE_END_ARGS()
	using FScopedWidgetSlotArguments = TPanelChildren<FOverlaySlot>::FScopedWidgetSlotArguments;
public:
	SOverlay(); ~SOverlay();
	FScopedWidgetSlotArguments AddSlot(int32 ZOrder = INDEX_NONE); void ClearChildren(); void Construct(const FArguments& InArgs); int32 GetNumWidgets() const; bool HasSlotWithZOrder(int32 ZOrder) const; bool RemoveSlot(TSharedRef<SWidget> Widget); void RemoveSlot(int32 ZOrder); virtual FChildren* GetChildren() override;
	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override; virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	static FOverlaySlot::FSlotArguments Slot(int32 ZOrder = INDEX_NONE);
protected:
	int32 GetChildIndexByZOrder(int32 ZOrder) const; virtual FVector2D ComputeDesiredSize(float) const override;
};
