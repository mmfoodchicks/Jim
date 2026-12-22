#pragma once
#include "CoreMinimal.h"
#include "Misc/Attribute.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "Input/Reply.h"
#include "Types/SlateEnums.h"
#include "Widgets/Accessibility/SlateWidgetAccessibleTypes.h"
enum EKeyboardType : int;
enum class ESlateAccessibleBehavior : uint8 { NotAccessible, Auto, Summary, Custom, ToolTip };
enum class ESlateVisibility : uint8 { Visible, Collapsed, Hidden, HitTestInvisible, SelfHitTestInvisible };
namespace ESlateSizeRule { enum Type : int { Automatic, Fill }; }
namespace EVirtualKeyboardType { enum Type : int { Default, Number, Web, Email, Password, AlphaNumeric }; EKeyboardType AsKeyboardType(Type InType); }
struct FSlateChildSize { UE_STUB_STRUCT(FSlateChildSize) FSlateChildSize(); FSlateChildSize(ESlateSizeRule::Type InSizeRule); UPROPERTY() float Value; UPROPERTY() TEnumAsByte<ESlateSizeRule::Type> SizeRule; };
struct FEventReply { UE_STUB_STRUCT(FEventReply) FEventReply(bool IsHandled = false); FReply NativeReply; };
class USlateAccessibleWidgetData : public UObject
{
	UE_STUB_CLASS(USlateAccessibleWidgetData, UObject) USlateAccessibleWidgetData(); DECLARE_DYNAMIC_DELEGATE_RetVal(FText, FGetText);
	UPROPERTY() bool bCanChildrenBeAccessible; UPROPERTY() ESlateAccessibleBehavior AccessibleBehavior; UPROPERTY() ESlateAccessibleBehavior AccessibleSummaryBehavior; UPROPERTY() FText AccessibleText; UPROPERTY() FGetText AccessibleTextDelegate; UPROPERTY() FText AccessibleSummaryText; UPROPERTY() FGetText AccessibleSummaryTextDelegate;
	TAttribute<FText> CreateAccessibleTextAttribute(); TAttribute<FText> CreateAccessibleSummaryTextAttribute();
};
