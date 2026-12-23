#pragma once
// By hand: only what the game uses.
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Input/Events.h"
class FGenericWindow; class IInputProcessor;
class FSlateApplication
{
public:
	static const uint32 CursorPointerIndex; static const uint32 CursorUserIndex;
	static bool IsInitialized(); static FSlateApplication& Get();
	bool RegisterInputPreProcessor(TSharedPtr<class IInputProcessor> InputProcessor, const int32 Index = INDEX_NONE);
	void UnregisterInputPreProcessor(TSharedPtr<class IInputProcessor> InputProcessor);
	UE::Slate::FDeprecateVector2DResult GetCursorPos() const; UE::Slate::FDeprecateVector2DResult GetLastCursorPos() const; void SetCursorPos(const FVector2D& MouseCoordinate);
	const TSet<FKey>& GetPressedMouseButtons() const; FModifierKeysState GetModifierKeys() const;
	bool ProcessMouseMoveEvent(const FPointerEvent& MouseEvent, bool bIsSynthetic = false);
	bool ProcessMouseButtonDownEvent(const TSharedPtr<FGenericWindow>& PlatformWindow, const FPointerEvent& InMouseEvent);
	bool ProcessMouseButtonUpEvent(const FPointerEvent& MouseEvent);
	bool ProcessMouseWheelOrGestureEvent(const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent);
	bool ProcessKeyDownEvent(const FKeyEvent& InKeyEvent); bool ProcessKeyUpEvent(const FKeyEvent& InKeyEvent);
};
