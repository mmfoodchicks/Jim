#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Widgets/InvalidateWidgetReason.h"
class FChildren; class SWidget;
class FSlotBase
{
public:
	struct FSlotArguments
	{
		FSlotArguments() = default; FSlotArguments(const TSharedRef<SWidget>& InWidget); FSlotArguments(const FSlotArguments&) = delete; FSlotArguments& operator=(const FSlotArguments&) = delete; FSlotArguments(FSlotArguments&&) = default; FSlotArguments& operator=(FSlotArguments&&) = default; void AttachWidget(const TSharedRef<SWidget>& InChildWidget); const TSharedPtr<SWidget>& GetAttachedWidget() const;
	private:
		TSharedPtr<SWidget> ChildWidget;
	};
	FSlotBase(); FSlotBase(const FChildren& InParent); FSlotBase(const TSharedRef<SWidget>& InWidget); FSlotBase(const FSlotBase&) = delete; FSlotBase& operator=(const FSlotBase&) = delete; virtual ~FSlotBase();
	const FChildren* GetOwner() const; SWidget* GetOwnerWidget() const; void SetOwner(const FChildren& Children); void AttachWidget(const TSharedRef<SWidget>& InWidget); void AttachWidget(TSharedRef<SWidget>&& InWidget); const TSharedRef<SWidget>& GetWidget() const; const TSharedPtr<SWidget> DetachWidget(); void Invalidate(EInvalidateWidgetReason InvalidateReason);
protected:
	template<typename TargetValueType, typename SourceValueType> bool SetAttribute(TAttribute<TargetValueType>& TargetValue, const TAttribute<SourceValueType>& SourceValue, EInvalidateWidgetReason BaseInvalidationReason);
private:
	const FChildren* Owner; TSharedRef<SWidget> Widget;
};
template<typename SlotType> class TSlotBase : public FSlotBase
{
public:
	using FSlotBase::FSlotBase;
	struct FSlotArguments : public FSlotBase::FSlotArguments
	{
		FSlotArguments(TUniquePtr<SlotType> InSlot); FSlotArguments(FSlotArguments&&) = default; FSlotArguments& operator=(FSlotArguments&&) = default;
		typename SlotType::FSlotArguments& operator[](const TSharedRef<SWidget>& InChildWidget); typename SlotType::FSlotArguments& operator[](TSharedRef<SWidget>&& InChildWidget); typename SlotType::FSlotArguments& Expose(SlotType*& OutVarToInit); typename SlotType::FSlotArguments& Me(); SlotType* GetSlot() const; TUniquePtr<SlotType> StealSlot();
	private:
		TUniquePtr<SlotType> Slot;
	};
	void Construct(const FChildren& SlotOwner, FSlotArguments&& InArgs); SlotType& operator[](const TSharedRef<SWidget>& InChildWidget); SlotType& operator[](TSharedRef<SWidget>&& InChildWidget); SlotType& Expose(SlotType*& OutVarToInit);
protected:
	enum EConstructSlotIsFChildren { ConstructSlotIsFChildren }; TSlotBase(const FChildren& Children, EConstructSlotIsFChildren);
};
