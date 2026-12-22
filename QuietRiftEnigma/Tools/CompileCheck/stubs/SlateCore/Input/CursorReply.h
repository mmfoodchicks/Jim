#pragma once
#include "CoreMinimal.h"
#include "GenericPlatform/ICursor.h"
#include "Input/ReplyBase.h"
class SWidget; class SWindow;
class FCursorReply : public TReplyBase<FCursorReply>
{
public:
	EMouseCursor::Type GetCursorType() const; TSharedPtr<SWidget> GetCursorWidget() const; TSharedPtr<SWindow> GetCursorWindow() const; void SetCursorWidget(TSharedPtr<SWindow> InCursorWindow, TSharedPtr<SWidget> InCursorWidget); static FCursorReply Cursor(EMouseCursor::Type InCursor); static FCursorReply Unhandled();
private:
	TSharedPtr<SWidget> CursorWidget; TSharedPtr<SWindow> CursorWindow; EMouseCursor::Type MouseCursor;
	FCursorReply(); FCursorReply(EMouseCursor::Type InCursorType);
};
