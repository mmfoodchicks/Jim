#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Layout/BasicLayoutWidgetSlot.h"
#include "Layout/Children.h"
#include "Layout/Margin.h"
#include "SlotBase.h"
#include "Types/SlateStructs.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SPanel.h"
#include "Widgets/SWidget.h"
class FArrangedChildren;
class SBoxPanel : public SPanel
{
	SLATE_DECLARE_WIDGET(SBoxPanel, SPanel)
public:
	template<typename SlotType> class TSlot : public TBasicLayoutWidgetSlot<SlotType>, public TResizingWidgetSlotMixin<SlotType>
	{
	public:
		TSlot(); struct FSlotArguments : public TBasicLayoutWidgetSlot<SlotType>::FSlotArguments, public TResizingWidgetSlotMixin<SlotType>::FSlotArgumentsMixin { using TBasicLayoutWidgetSlot<SlotType>::FSlotArguments::FSlotArguments; }; void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs); static void RegisterAttributes(FSlateWidgetSlotAttributeInitializer& AttributeInitializer);
	};
	class FSlot : public TSlot<FSlot> { public: struct FSlotArguments : public TSlot<FSlot>::FSlotArguments { using TSlot<FSlot>::FSlotArguments::FSlotArguments; }; void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs); };
	template<typename SlotType> struct FScopedWidgetSlotArguments : public SlotType::FSlotArguments { FScopedWidgetSlotArguments(TUniquePtr<SlotType> InSlot, TPanelChildren<FSlot>& Children, int32 InIndex); FScopedWidgetSlotArguments(FScopedWidgetSlotArguments&&) = default; FScopedWidgetSlotArguments& operator=(FScopedWidgetSlotArguments&&) = default; ~FScopedWidgetSlotArguments(); };
	int32 RemoveSlot(const TSharedRef<SWidget>& SlotWidget); void ClearChildren(); int32 NumSlots() const; bool IsValidSlotIndex(int32 Index) const; virtual FChildren* GetChildren() override; virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
protected:
	virtual FVector2D ComputeDesiredSize(float) const override; SBoxPanel(EOrientation InOrientation); SBoxPanel(); ~SBoxPanel(); EOrientation GetOrientation() const; void SetOrientation(EOrientation InOrientation); TPanelChildren<FSlot> Children; EOrientation Orientation;
};
class SHorizontalBox : public SBoxPanel
{
	SLATE_DECLARE_WIDGET(SHorizontalBox, SBoxPanel)
public:
	class FSlot : public SBoxPanel::TSlot<FSlot>
	{
	public:
		struct FSlotArguments : public SBoxPanel::TSlot<FSlot>::FSlotArguments { using WidgetArgsType = FSlot::FSlotArguments; using SBoxPanel::TSlot<FSlot>::FSlotArguments::FSlotArguments; FSlotArguments& AutoWidth(); FSlotArguments& FillWidth(TAttribute<float> InStretchCoefficient); FSlotArguments& FillContentWidth(TAttribute<float> InStretchCoefficient, TAttribute<float> InShrinkStretchCoefficient = TAttribute<float>()); FSlotArguments& MinWidth(TAttribute<float> InMinWidth); FSlotArguments& MaxWidth(TAttribute<float> InMaxWidth); };
		void SetAutoWidth(); void SetFillWidth(TAttribute<float> InStretchCoefficient); void SetFillContentWidth(TAttribute<float> InStretchCoefficient, TAttribute<float> InShrinkStretchCoefficient = TAttribute<float>()); void SetMinWidth(TAttribute<float> InMinWidth); void SetMaxWidth(TAttribute<float> InMaxWidth); void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs);
	};
	static FSlot::FSlotArguments Slot(); SLATE_BEGIN_ARGS(SHorizontalBox) {} SLATE_SLOT_ARGUMENT(SHorizontalBox::FSlot, Slots) SLATE_END_ARGS()
	SHorizontalBox(); using FScopedWidgetSlotArguments = SBoxPanel::FScopedWidgetSlotArguments<FSlot>; FScopedWidgetSlotArguments AddSlot(); FScopedWidgetSlotArguments InsertSlot(int32 Index = INDEX_NONE); FSlot& GetSlot(int32 SlotIndex); const FSlot& GetSlot(int32 SlotIndex) const; void Construct(const FArguments& InArgs);
};
class SVerticalBox : public SBoxPanel
{
	SLATE_DECLARE_WIDGET(SVerticalBox, SBoxPanel)
public:
	class FSlot : public SBoxPanel::TSlot<FSlot>
	{
	public:
		struct FSlotArguments : public SBoxPanel::TSlot<FSlot>::FSlotArguments { using WidgetArgsType = FSlot::FSlotArguments; using SBoxPanel::TSlot<FSlot>::FSlotArguments::FSlotArguments; FSlotArguments& AutoHeight(); FSlotArguments& FillHeight(TAttribute<float> InStretchCoefficient); FSlotArguments& FillContentHeight(TAttribute<float> InStretchCoefficient, TAttribute<float> InShrinkStretchCoefficient = TAttribute<float>()); FSlotArguments& MinHeight(TAttribute<float> InMinHeight); FSlotArguments& MaxHeight(TAttribute<float> InMaxHeight); };
		void SetAutoHeight(); void SetFillHeight(TAttribute<float> InStretchCoefficient); void SetFillContentHeight(TAttribute<float> InStretchCoefficient, TAttribute<float> InShrinkStretchCoefficient = TAttribute<float>()); void SetMinHeight(TAttribute<float> InMinHeight); void SetMaxHeight(TAttribute<float> InMaxHeight); void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs);
	};
	static FSlot::FSlotArguments Slot(); SLATE_BEGIN_ARGS(SVerticalBox) {} SLATE_SLOT_ARGUMENT(SVerticalBox::FSlot, Slots) SLATE_END_ARGS()
	SVerticalBox(); using FScopedWidgetSlotArguments = SBoxPanel::FScopedWidgetSlotArguments<FSlot>; FScopedWidgetSlotArguments AddSlot(); FScopedWidgetSlotArguments InsertSlot(int32 Index = INDEX_NONE); FSlot& GetSlot(int32 SlotIndex); const FSlot& GetSlot(int32 SlotIndex) const; void Construct(const FArguments& InArgs);
};
