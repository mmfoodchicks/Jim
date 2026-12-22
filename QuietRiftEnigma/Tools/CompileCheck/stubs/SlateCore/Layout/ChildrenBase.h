#pragma once
#include "CoreMinimal.h"
#include "SlotBase.h"
class SWidget;
class FChildren
{
public:
	explicit FChildren(SWidget* InOwner); explicit FChildren(SWidget* InOwner, FName InName); FChildren(std::nullptr_t) = delete; virtual ~FChildren(); FChildren(const FChildren&) = delete; FChildren& operator=(const FChildren&) = delete;
	virtual int32 Num() const = 0; virtual TSharedRef<SWidget> GetChildAt(int32 Index) = 0; virtual TSharedRef<const SWidget> GetChildAt(int32 Index) const = 0; SWidget& GetOwner() const; FName GetName() const; template<typename Predicate> void ForEachWidget(Predicate&& Pred) const; template<typename Predicate> void ForEachWidget(Predicate&& Pred); virtual int32 NumSlot() const; virtual const FSlotBase& GetSlotAt(int32 ChildIndex) const = 0; virtual bool SupportSlotWithSlateAttribute() const;
protected:
	SWidget* Owner; FName Name;
};
