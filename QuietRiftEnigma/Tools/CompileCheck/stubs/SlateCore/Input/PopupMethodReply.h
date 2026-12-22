#pragma once
#include "CoreMinimal.h"
#include "Input/ReplyBase.h"
enum class EPopupMethod : uint8 { CreateNewWindow, UseCurrentWindow };
enum class EShouldThrottle : uint8 { No, Yes };
class FPopupMethodReply : public TReplyBase<FPopupMethodReply>
{
public:
	EPopupMethod GetPopupMethod() const; EShouldThrottle GetShouldThrottle() const; bool IsSet() const; FPopupMethodReply& SetShouldThrottle(EShouldThrottle InShouldThrottle); static FPopupMethodReply Unhandled(); static FPopupMethodReply UseMethod(EPopupMethod WithMethod);
private:
	EPopupMethod PopupMethod; EShouldThrottle ShouldThrottle;
	FPopupMethodReply(bool bIsHandled, EPopupMethod InMethod);
};
