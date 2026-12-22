#pragma once
#include "CoreMinimal.h"
#include "Layout/Visibility.h"
#include "Layout/ArrangedWidget.h"
struct FWidgetAndPointer;
class FArrangedChildren
{
	public:
		typedef TArray<FArrangedWidget, TInlineAllocator<4>> FArrangedWidgetArray;
public:
	FArrangedChildren(EVisibility InVisibilityFilter, bool bInAllow3DWidgets = false);
	bool Accepts(EVisibility InVisibility) const; void AddWidget(EVisibility VisibilityOverride, const FArrangedWidget& InWidgetGeometry); void AddWidget(const FArrangedWidget& InWidgetGeometry); bool Allows3DWidgets() const; void Append(const FArrangedChildren& Source); void Empty(); int32 FindItemIndex(const FArrangedWidget& ItemToFind) const; EVisibility GetFilter() const;
	const FArrangedWidgetArray& GetInternalArray() const; FArrangedWidgetArray& GetInternalArray(); void InsertWidget(EVisibility VisibilityOverride, const FArrangedWidget& InWidgetGeometry, int32 Index); void InsertWidget(const FArrangedWidget& InWidgetGeometry, int32 Index); bool IsValidIndex(int32 Index); FArrangedWidget& Last(); const FArrangedWidget& Last() const; int32 Num() const;
	void Remove(int32 Index, int32 Count = 1); void Reserve(FArrangedWidgetArray::SizeType Number); void Reverse(); void SetFilter(EVisibility InVisibility); FArrangedWidget& operator[](int32 Index); const FArrangedWidget& operator[](int32 Index) const;
private:
	FArrangedWidgetArray Array; bool bAllow3DWidgets; EVisibility VisibilityFilter;
};
