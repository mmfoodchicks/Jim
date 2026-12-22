#pragma once
#include "CoreMinimal.h"
#include "SlotBase.h"
#include "Types/SlateAttribute.h"
template<typename SlotType> class TWidgetSlotWithAttributeSupport : public TSlotBase<SlotType>, public SlateAttributePrivate::ISlateAttributeContainer
{
	using Super = TSlotBase<SlotType>;
public:
	using TSlotBase<SlotType>::TSlotBase; virtual ~TWidgetSlotWithAttributeSupport();
	void Construct(const FChildren& SlotOwner, typename Super::FSlotArguments&& InArgs); void RequestSortAttribute(); static void RegisterAttributes(FSlateWidgetSlotAttributeInitializer& AttributeInitializer);
private:
	virtual FName GetContainerName() const override; virtual uint32 GetContainerSortOrder() const override; virtual SWidget& GetContainerWidget() const override;
};
