#pragma once
#include "CoreMinimal.h"
#include "Layout/BasicLayoutWidgetSlot.h"
#include "Layout/ChildrenBase.h"
#include "SlotBase.h"
#include "Types/SlateAttribute.h"
class FNoChildren : public FChildren { public: static FNoChildren NoChildrenInstance; FNoChildren(SWidget* InOwner); FNoChildren(SWidget* InOwner, FName InName); virtual int32 Num() const override; virtual TSharedRef<SWidget> GetChildAt(int32) override; virtual TSharedRef<const SWidget> GetChildAt(int32) const override; private: virtual const FSlotBase& GetSlotAt(int32 ChildIndex) const override; };
template<typename SlotType> class TSingleWidgetChildrenWithSlot : public FChildren, protected TSlotBase<SlotType>
{
public:
	TSingleWidgetChildrenWithSlot(SWidget* InOwner); TSingleWidgetChildrenWithSlot(SWidget* InOwner, FName InName); TSingleWidgetChildrenWithSlot(std::nullptr_t) = delete;
	virtual int32 Num() const override; virtual TSharedRef<SWidget> GetChildAt(int32 Index) override; virtual TSharedRef<const SWidget> GetChildAt(int32 Index) const override; TSlotBase<SlotType>& AsSlot(); const TSlotBase<SlotType>& AsSlot() const;
	using TSlotBase<SlotType>::AttachWidget; using TSlotBase<SlotType>::DetachWidget; using TSlotBase<SlotType>::GetWidget; using TSlotBase<SlotType>::Invalidate;
	SlotType& operator[](const TSharedRef<SWidget>& InChildWidget); SlotType& Expose(SlotType*& OutVarToInit);
private:
	virtual const FSlotBase& GetSlotAt(int32 ChildIndex) const override;
};
template<typename MixedIntoType> class TAlignmentSingleWidgetSlotMixin { public: TAlignmentSingleWidgetSlotMixin(); TAlignmentSingleWidgetSlotMixin(const EHorizontalAlignment InHAlign, const EVerticalAlignment InVAlign); MixedIntoType& HAlign(EHorizontalAlignment InHAlignment); MixedIntoType& VAlign(EVerticalAlignment InVAlignment); void SetHorizontalAlignment(EHorizontalAlignment Alignment); EHorizontalAlignment GetHorizontalAlignment() const; void SetVerticalAlignment(EVerticalAlignment Alignment); EVerticalAlignment GetVerticalAlignment() const; };
template<typename MixedIntoType, EInvalidateWidgetReason InPaddingInvalidationReason> class TPaddingSingleWidgetSlotMixin { public: MixedIntoType& Padding(TAttribute<FMargin> InPadding); MixedIntoType& Padding(float Uniform); MixedIntoType& Padding(float Horizontal, float Vertical); MixedIntoType& Padding(float Left, float Top, float Right, float Bottom); void SetPadding(TAttribute<FMargin> InPadding); const FMargin& GetPadding() const; };
template<EInvalidateWidgetReason InPaddingInvalidationReason = EInvalidateWidgetReason::Layout> class TSingleWidgetChildrenWithBasicLayoutSlot : public TSingleWidgetChildrenWithSlot<TSingleWidgetChildrenWithBasicLayoutSlot<InPaddingInvalidationReason>>, public TPaddingSingleWidgetSlotMixin<TSingleWidgetChildrenWithBasicLayoutSlot<InPaddingInvalidationReason>, InPaddingInvalidationReason>, public TAlignmentSingleWidgetSlotMixin<TSingleWidgetChildrenWithBasicLayoutSlot<InPaddingInvalidationReason>>
{
public:
	TSingleWidgetChildrenWithBasicLayoutSlot(SWidget* InOwner); TSingleWidgetChildrenWithBasicLayoutSlot(SWidget* InOwner, const EHorizontalAlignment InHAlign, const EVerticalAlignment InVAlign); TSingleWidgetChildrenWithBasicLayoutSlot(std::nullptr_t) = delete;
};
using FSingleWidgetChildrenWithBasicLayoutSlot = TSingleWidgetChildrenWithBasicLayoutSlot<>;
template<typename SlotType> class TPanelChildren : public FChildren
{
public:
	TPanelChildren(SWidget* InOwner); TPanelChildren(SWidget* InOwner, FName InName); TPanelChildren(std::nullptr_t) = delete;
	struct FScopedWidgetSlotArguments : public SlotType::FSlotArguments
	{
		FScopedWidgetSlotArguments(TUniquePtr<SlotType> InSlot, TPanelChildren<SlotType>& InChildren, int32 InIndex); FScopedWidgetSlotArguments(TUniquePtr<SlotType> InSlot, TPanelChildren<SlotType>& InChildren, int32 InIndex, TFunction<void(const SlotType*, int32)> OnAdded); FScopedWidgetSlotArguments(const FScopedWidgetSlotArguments&) = delete; FScopedWidgetSlotArguments& operator=(const FScopedWidgetSlotArguments&) = delete; FScopedWidgetSlotArguments(FScopedWidgetSlotArguments&&) = default; FScopedWidgetSlotArguments& operator=(FScopedWidgetSlotArguments&&) = default; ~FScopedWidgetSlotArguments();
	};
	int32 AddSlot(typename SlotType::FSlotArguments&& SlotArgument); void AddSlots(TArray<typename SlotType::FSlotArguments> SlotArguments); void InsertSlot(typename SlotType::FSlotArguments&& SlotArgument, int32 Index); void RemoveAt(int32 Index); int32 Remove(const TSharedRef<SWidget>& SlotWidget); void Empty(int32 Slack = 0); void Move(int32 IndexToMove, int32 IndexToDestination); void Reserve(int32 NumToReserve); bool IsValidIndex(int32 Index) const; const SlotType& operator[](int32 Index) const; SlotType& operator[](int32 Index); template<class PREDICATE_CLASS> void Sort(const PREDICATE_CLASS& Predicate); template<class PREDICATE_CLASS> void StableSort(const PREDICATE_CLASS& Predicate); void Swap(int32 IndexA, int32 IndexB);
	virtual int32 Num() const override; virtual bool SupportSlotWithSlateAttribute() const override; virtual TSharedRef<SWidget> GetChildAt(int32 Index) override; virtual TSharedRef<const SWidget> GetChildAt(int32 Index) const override;
protected:
	virtual const FSlotBase& GetSlotAt(int32 ChildIndex) const override; TArray<TUniquePtr<SlotType>> Children;
};
