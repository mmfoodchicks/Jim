#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Types/SlateEnums.h"
#include "Input/ReplyBase.h"
class SWidget; class FNavigationMetaData;
enum class EUINavigationRule : uint8 { Escape, Explicit, Wrap, Stop, Custom, CustomBoundary, Invalid };
DECLARE_DELEGATE_RetVal_OneParam(TSharedPtr<SWidget>, FNavigationDelegate, EUINavigation)
class FNavigationReply
{
public:
	FNavigationReply();
	EUINavigationRule GetBoundaryRule() const; const FNavigationDelegate& GetFocusDelegate() const; const TSharedPtr<SWidget>& GetFocusRecipient() const; const TSharedPtr<SWidget> GetHandler() const; static FNavigationReply Custom(const FNavigationDelegate& InFocusDelegate); static FNavigationReply CustomBoundary(const FNavigationDelegate& InFocusDelegate); static FNavigationReply Escape();
	static FNavigationReply Explicit(TSharedPtr<SWidget> InFocusRecipient); static FNavigationReply Stop(); static FNavigationReply Wrap();
private:
	EUINavigationRule BoundaryRule; TSharedPtr<SWidget> EventHandler; FNavigationDelegate FocusDelegate; TSharedPtr<SWidget> FocusRecipient;
	FNavigationReply(EUINavigationRule InBoundaryRule, TSharedPtr<SWidget> InFocusRecipient, const FNavigationDelegate& InFocusDelegate); friend class SWidget; friend class FNavigationMetaData;
};
