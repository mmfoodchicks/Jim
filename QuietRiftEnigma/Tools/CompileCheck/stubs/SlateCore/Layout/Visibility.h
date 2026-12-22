#pragma once
#include "CoreMinimal.h"
struct EVisibility
{
	static const EVisibility Visible; static const EVisibility Collapsed; static const EVisibility Hidden; static const EVisibility HitTestInvisible; static const EVisibility SelfHitTestInvisible; static const EVisibility All;
	EVisibility(); bool operator==(const EVisibility& Other) const; bool operator!=(const EVisibility& Other) const; bool AreChildrenHitTestVisible() const; bool IsHitTestVisible() const; bool IsVisible() const; static bool DoesVisibilityPassFilter(const EVisibility InVisibility, const EVisibility InVisibilityFilter); FString ToString() const;
private:
	enum Private { VISPRIVATE_Visible = 0x1 << 0, VISPRIVATE_Collapsed = 0x1 << 1, VISPRIVATE_Hidden = 0x1 << 2, VISPRIVATE_SelfHitTestVisible = 0x1 << 3, VISPRIVATE_ChildrenHitTestVisible = 0x1 << 4, VIS_Visible = VISPRIVATE_Visible | VISPRIVATE_SelfHitTestVisible | VISPRIVATE_ChildrenHitTestVisible, VIS_Collapsed = VISPRIVATE_Collapsed, VIS_Hidden = VISPRIVATE_Hidden, VIS_HitTestInvisible = VISPRIVATE_Visible, VIS_SelfHitTestInvisible = VISPRIVATE_Visible | VISPRIVATE_ChildrenHitTestVisible, VIS_All = VISPRIVATE_Visible | VISPRIVATE_Hidden | VISPRIVATE_Collapsed | VISPRIVATE_SelfHitTestVisible | VISPRIVATE_ChildrenHitTestVisible };
	EVisibility(Private InValue);
public:
	TEnumAsByte<Private> Value;
};
