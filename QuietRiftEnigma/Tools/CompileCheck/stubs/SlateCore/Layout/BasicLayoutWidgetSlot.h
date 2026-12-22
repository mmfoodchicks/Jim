#pragma once
#include "CoreMinimal.h"
#include "Layout/ChildrenBase.h"
#include "Layout/Margin.h"
#include "Layout/WidgetSlotWithAttributeSupport.h"
#include "Misc/Attribute.h"
#include "SlotBase.h"
#include "Types/SlateEnums.h"
#include "Types/SlateStructs.h"
template<typename MixedIntoType> class TPaddingWidgetSlotMixin
{
public:
	TPaddingWidgetSlotMixin(); TPaddingWidgetSlotMixin(const FMargin& Margin); static void RegisterAttributesMixin(FSlateWidgetSlotAttributeInitializer& AttributeInitializer);
	struct FSlotArgumentsMixin
	{
		typename MixedIntoType::FSlotArguments& Padding(TAttribute<FMargin> InPadding); typename MixedIntoType::FSlotArguments& Padding(float Uniform); typename MixedIntoType::FSlotArguments& Padding(float Horizontal, float Vertical); typename MixedIntoType::FSlotArguments& Padding(float Left, float Top, float Right, float Bottom);
	private:
		TAttribute<FMargin> _Padding;
	};
	void SetPadding(TAttribute<FMargin> InPadding); FMargin GetPadding() const;
protected:
	void ConstructMixin(const FChildren& SlotOwner, FSlotArgumentsMixin&& InArgs);
};
template<typename MixedIntoType> class TAlignmentWidgetSlotMixin
{
public:
	TAlignmentWidgetSlotMixin(); TAlignmentWidgetSlotMixin(const EHorizontalAlignment InHAlign, const EVerticalAlignment InVAlign);
	struct FSlotArgumentsMixin
	{
		typename MixedIntoType::FSlotArguments& HAlign(EHorizontalAlignment InHAlignment); typename MixedIntoType::FSlotArguments& VAlign(EVerticalAlignment InVAlignment);
	private:
		TOptional<EHorizontalAlignment> _HAlignment; TOptional<EVerticalAlignment> _VAlignment;
	};
	void SetHorizontalAlignment(EHorizontalAlignment Alignment); EHorizontalAlignment GetHorizontalAlignment() const; void SetVerticalAlignment(EVerticalAlignment Alignment); EVerticalAlignment GetVerticalAlignment() const;
protected:
	void ConstructMixin(const FChildren& SlotOwner, FSlotArgumentsMixin&& InArgs);
private:
	EHorizontalAlignment HAlignment; EVerticalAlignment VAlignment;
};
template<typename MixedIntoType> class TResizingWidgetSlotMixin
{
public:
	TResizingWidgetSlotMixin(); static void RegisterAttributesMixin(FSlateWidgetSlotAttributeInitializer& AttributeInitializer);
	struct FSlotArgumentsMixin
	{
		typename MixedIntoType::FSlotArguments& SizeParam(TOptional<FSizeParam> InSizeParam); typename MixedIntoType::FSlotArguments& MinSize(TAttribute<float> InMinSize); typename MixedIntoType::FSlotArguments& MaxSize(TAttribute<float> InMaxSize);
	};
	FSizeParam::ESizeRule GetSizeRule() const; float GetSizeValue() const; float GetShrinkSizeValue() const; float GetMinSize() const; float GetMaxSize() const; void SetSizeParam(FSizeParam InSizeParam); void SetSizeToAuto(); void SetSizeToStretch(TAttribute<float> InStretchCoefficient); void SetSizeToStretchContent(TAttribute<float> InStretchCoefficient, TAttribute<float> InShrinkStretchCoefficient = TAttribute<float>()); void SetMinSize(TAttribute<float> InMinSize); void SetMaxSize(TAttribute<float> InMaxSize);
protected:
	void ConstructMixin(const FChildren& SlotOwner, FSlotArgumentsMixin&& InArgs);
};
template<typename SlotType> class TBasicLayoutWidgetSlot : public TWidgetSlotWithAttributeSupport<SlotType>, public TPaddingWidgetSlotMixin<SlotType>, public TAlignmentWidgetSlotMixin<SlotType>
{
public:
	TBasicLayoutWidgetSlot(); TBasicLayoutWidgetSlot(FChildren& InOwner); TBasicLayoutWidgetSlot(const EHorizontalAlignment InHAlign, const EVerticalAlignment InVAlign); TBasicLayoutWidgetSlot(FChildren& InOwner, const EHorizontalAlignment InHAlign, const EVerticalAlignment InVAlign);
	struct FSlotArguments : public TWidgetSlotWithAttributeSupport<SlotType>::FSlotArguments, public TPaddingWidgetSlotMixin<SlotType>::FSlotArgumentsMixin, public TAlignmentWidgetSlotMixin<SlotType>::FSlotArgumentsMixin { using TSlotBase<SlotType>::FSlotArguments::FSlotArguments; };
	void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs); static void RegisterAttributes(FSlateWidgetSlotAttributeInitializer& AttributeInitializer);
};
class FBasicLayoutWidgetSlot : public TBasicLayoutWidgetSlot<FBasicLayoutWidgetSlot> { public: using TBasicLayoutWidgetSlot<FBasicLayoutWidgetSlot>::TBasicLayoutWidgetSlot; };
