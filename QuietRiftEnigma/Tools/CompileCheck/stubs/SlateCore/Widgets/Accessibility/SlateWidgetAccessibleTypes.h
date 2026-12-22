#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
enum class EAccessibleType : uint8 { Main, Summary };
enum class EAccessibleBehavior : uint8 { NotAccessible, Auto, Summary, Custom, ToolTip };
struct FAccessibleWidgetData { FAccessibleWidgetData(EAccessibleBehavior InBehavior = EAccessibleBehavior::NotAccessible, EAccessibleBehavior InSummaryBehavior = EAccessibleBehavior::NotAccessible, bool bInCanChildrenBeAccessible = true); FAccessibleWidgetData(const TAttribute<FText>& InAccessibleText, const TAttribute<FText>& InAccessibleSummaryText = TAttribute<FText>(), bool bInCanChildrenBeAccessible = true); uint8 bCanChildrenBeAccessible:1; EAccessibleBehavior AccessibleBehavior; EAccessibleBehavior AccessibleSummaryBehavior; TAttribute<FText> AccessibleText; TAttribute<FText> AccessibleSummaryText; };
