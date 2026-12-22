#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Layout/Children.h"
#include "Layout/Margin.h"
#include "SlotBase.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/Anchors.h"
#include "Widgets/SPanel.h"
#include "Widgets/SWidget.h"
class FArrangedChildren; class FPaintArgs; class FSlateWindowElementList;
class SConstraintCanvas : public SPanel
{
	public:
		class FSlot : public TSlotBase<FSlot>
		{
			SLATE_SLOT_BEGIN_ARGS(FSlot, TSlotBase<FSlot>) SLATE_ATTRIBUTE(FMargin, Offset) SLATE_ATTRIBUTE(FAnchors, Anchors) SLATE_ATTRIBUTE(FVector2D, Alignment) SLATE_ATTRIBUTE(bool, AutoSize) SLATE_ARGUMENT(TOptional<float>, ZOrder) SLATE_SLOT_END_ARGS()
		public:
			FSlot(); void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs); FVector2D GetAlignment() const; FAnchors GetAnchors() const; bool GetAutoSize() const; FMargin GetOffset() const; float GetZOrder() const; void SetAlignment(const TAttribute<FVector2D>& InAlignment); void SetAnchors(const TAttribute<FAnchors>& InAnchors); void SetAutoSize(const TAttribute<bool>& InAutoSize); void SetOffset(const TAttribute<FMargin>& InOffset); void SetZOrder(float InZOrder);
		private:
			TAttribute<FMargin> OffsetAttr; TAttribute<FAnchors> AnchorsAttr; TAttribute<FVector2D> AlignmentAttr; TAttribute<bool> AutoSizeAttr; float ZOrder;
		};
		SLATE_BEGIN_ARGS(SConstraintCanvas) {} SLATE_SUPPORTS_SLOT(FSlot) SLATE_END_ARGS()
		using FScopedWidgetSlotArguments = TPanelChildren<FSlot>::FScopedWidgetSlotArguments;
public:
	SConstraintCanvas(); ~SConstraintCanvas();
	FScopedWidgetSlotArguments AddSlot(); void ClearChildren(); void Construct(const FArguments& InArgs); int32 RemoveSlot(const TSharedRef<SWidget>& SlotWidget); virtual FChildren* GetChildren() override; virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override; static FSlot::FSlotArguments Slot();
protected:
	virtual FVector2D ComputeDesiredSize(float) const override; TPanelChildren<FSlot> Children;
};
