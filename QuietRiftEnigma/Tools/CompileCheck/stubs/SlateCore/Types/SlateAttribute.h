#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "Widgets/InvalidateWidgetReason.h"
class SWidget; class FSlateAttributeInitializer; class FSlateWidgetSlotAttributeInitializer;
// Only what is needed to declare, set and bind a widget attribute. The comparison and invalidation predicates are left out.
namespace SlateAttributePrivate
{
class ISlateAttributeContainer { public: virtual ~ISlateAttributeContainer(); virtual FName GetContainerName() const = 0; virtual uint32 GetContainerSortOrder() const = 0; virtual SWidget& GetContainerWidget() const = 0; };
template<typename ObjectType, typename WidgetType> struct TSlateAttribute_Stub
{
	explicit TSlateAttribute_Stub(WidgetType& InWidget); TSlateAttribute_Stub(WidgetType& InWidget, const ObjectType& InValue); const ObjectType& Get() const; bool Set(WidgetType& Widget, const ObjectType& NewValue); bool Assign(WidgetType& Widget, const TAttribute<ObjectType>& OtherAttribute); bool Assign(WidgetType& Widget, const TAttribute<ObjectType>& OtherAttribute, const ObjectType& DefaultValue); bool IsBound(const WidgetType& Widget) const; void Unbind(WidgetType& Widget); void UpdateNow(WidgetType& Widget);
};
}
template<typename ObjectType> struct TSlateAttributeRef { TAttribute<ObjectType> ToAttribute() const; bool IsBound() const; const ObjectType& Get() const; void UpdateNow(); };
