#pragma once
#include "CoreMinimal.h"
class SWidget;
class FReplyBase { public: bool IsEventHandled() const; const TSharedPtr<SWidget> GetHandler() const; protected: friend class SWidget; FReplyBase(bool InIsHandled); bool bIsHandled; TSharedPtr<SWidget> EventHandler; };
template<typename ReplyType> class TReplyBase : public FReplyBase { public: TReplyBase(bool bIsHandled_Stub); protected: friend class SWidget; friend class FSlateApplication; ReplyType& SetHandler(const TSharedRef<SWidget>& InHandler); ReplyType& Me(); };
