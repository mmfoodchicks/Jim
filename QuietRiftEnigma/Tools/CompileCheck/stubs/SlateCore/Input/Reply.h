#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"
#include "Input/ReplyBase.h"
#include "Types/SlateEnums.h"
class SWidget;
class FReply : public TReplyBase<FReply>
{
public:
	FReply(const FReply&); FReply& operator=(const FReply&);
	bool AffectsAllUsers() const; FReply& BeginDragDrop(TSharedRef<FDragDropOperation> InDragDropContent); FReply& CancelFocusRequest(); FReply& CaptureMouse(TSharedRef<SWidget> InMouseCaptor); FReply& ClearUserFocus(bool bInAllUsers = false); FReply& ClearUserFocus(EFocusCause ReasonFocusIsChanging, bool bInAllUsers = false); FReply& DetectDrag(const TSharedRef<SWidget>& DetectDragInMe, FKey MouseButton);
	FReply& EndDragDrop(); TSharedPtr<SWidget> GetDetectDragRequest() const; FKey GetDetectDragRequestButton() const; const TSharedPtr<FDragDropOperation>& GetDragDropContent() const; EFocusCause GetFocusCause() const; TSharedPtr<SWidget> GetMouseCaptor() const; TSharedPtr<SWidget> GetMouseLockWidget() const; TSharedPtr<SWidget> GetNavigationDestination() const; ENavigationGenesis GetNavigationGenesis() const;
	ENavigationSource GetNavigationSource() const; EUINavigation GetNavigationType() const; const TOptional<FIntPoint>& GetRequestedMousePos() const; TSharedPtr<SWidget> GetUserFocusRecepient() const; FReply& LockMouseToWidget(TSharedRef<SWidget> InWidget); FReply& PreventThrottling(); FReply& ReleaseMouseCapture(); FReply& ReleaseMouseLock(); FReply& SetMousePos(const FIntPoint& NewMousePos);
	FReply& SetNavigation(TSharedRef<SWidget> InNavigationDestination, const ENavigationGenesis InNavigationGenesis, const ENavigationSource InNavigationSource = ENavigationSource::FocusedWidget); FReply& SetNavigation(EUINavigation InNavigationType, const ENavigationGenesis InNavigationGenesis, const ENavigationSource InNavigationSource = ENavigationSource::FocusedWidget);
	FReply& SetUserFocus(TSharedRef<SWidget> GiveMeFocus, EFocusCause ReasonFocusIsChanging = EFocusCause::SetDirectly, bool bInAllUsers = false); bool ShouldEndDragDrop() const; bool ShouldReleaseMouse() const; bool ShouldReleaseMouseLock() const; bool ShouldReleaseUserFocus() const; bool ShouldSetUserFocus() const; bool ShouldThrottle() const; bool ShouldUseHighPrecisionMouse() const; FString ToString() const;
	FReply& UseHighPrecisionMouseMovement(TSharedRef<SWidget> InMouseCaptor); static FReply Handled(); static FReply Unhandled();
private:
	uint32 bAllUsers:1; uint32 bEndDragDrop:1; uint32 bPreventThrottling:1; uint32 bReleaseMouseCapture:1; uint32 bReleaseUserFocus:1; uint32 bSetUserFocus:1; uint32 bShouldReleaseMouseLock:1; uint32 bUseHighPrecisionMouse:1; FKey DetectDragForMouseButton; TWeakPtr<SWidget> DetectDragForWidget; TSharedPtr<FDragDropOperation> DragDropContent; TWeakPtr<SWidget> EventHandler; EFocusCause FocusChangeReason;
	TWeakPtr<SWidget> FocusRecipient; TWeakPtr<SWidget> MouseCaptor; TWeakPtr<SWidget> MouseLockWidget; TWeakPtr<SWidget> NavigationDestination; ENavigationGenesis NavigationGenesis; ENavigationSource NavigationSource; EUINavigation NavigationType; TOptional<FIntPoint> RequestedMousePos;
	FReply(bool bIsHandled); friend class FSlateApplication;
};
