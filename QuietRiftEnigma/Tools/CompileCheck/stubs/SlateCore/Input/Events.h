#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "InputCoreTypes.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "Layout/Geometry.h"
#include "Types/SlateEnums.h"
#include "Types/SlateVector2.h"
class FWidgetPath; class SWidget; class SWindow;
enum class EFocusCause : uint8 { Mouse, Navigation, SetDirectly, Cleared, OtherWidgetLostFocus, WindowActivate };
struct FFocusEvent { UE_STUB_STRUCT(FFocusEvent) FFocusEvent(); FFocusEvent(const EFocusCause InCause, uint32 InUserIndex); EFocusCause GetCause() const; uint32 GetUser() const; private: EFocusCause Cause; uint32 UserIndex; };
struct FCaptureLostEvent { UE_STUB_STRUCT(FCaptureLostEvent) FCaptureLostEvent(); FCaptureLostEvent(int32 InUserIndex, int32 InPointerIndex); int32 UserIndex; int32 PointerIndex; };
struct FVirtualPointerPosition { FVirtualPointerPosition(); FVirtualPointerPosition(const UE::Slate::FDeprecateVector2DParameter& InCurrentCursorPosition, const UE::Slate::FDeprecateVector2DParameter& InLastCursorPosition); UE::Slate::FDeprecateVector2DResult CurrentCursorPosition; UE::Slate::FDeprecateVector2DResult LastCursorPosition; };
struct FInputEvent
{
	UE_STUB_STRUCT(FInputEvent)
	FInputEvent(); FInputEvent(const FModifierKeysState& InModifierKeys, const int32 InUserIndex, const bool bInIsRepeat); FInputEvent(const FModifierKeysState& InModifierKeys, const FInputDeviceId InDeviceId, const bool bInIsRepeat); virtual ~FInputEvent();
	bool AreCapsLocked() const; FGeometry FindGeometry(const TSharedRef<SWidget>& WidgetToFind) const; const FWidgetPath* GetEventPath() const; uint64 GetEventTimestamp() const; FInputDeviceId GetInputDeviceId() const; double GetMillisecondsSinceEvent() const; const FModifierKeysState& GetModifierKeys() const; FPlatformUserId GetPlatformUserId() const; uint32 GetUserIndex() const; TSharedRef<SWindow> GetWindow() const;
	bool IsAltDown() const; bool IsCommandDown() const; bool IsControlDown() const; virtual bool IsKeyEvent() const; bool IsLeftAltDown() const; bool IsLeftCommandDown() const; bool IsLeftControlDown() const; bool IsLeftShiftDown() const; virtual bool IsPointerEvent() const; bool IsRepeat() const; bool IsRightAltDown() const; bool IsRightCommandDown() const; bool IsRightControlDown() const; bool IsRightShiftDown() const;
	bool IsShiftDown() const; void SetEventPath(const FWidgetPath& InEventPath); virtual FText ToText() const;
protected:
	FModifierKeysState ModifierKeys; FInputDeviceId InputDeviceId; bool bIsRepeat; const FWidgetPath* EventPath;
};
struct FKeyEvent : public FInputEvent
{
	UE_STUB_STRUCT(FKeyEvent)
	FKeyEvent(); FKeyEvent(const FKey InKey, const FModifierKeysState& InModifierKeys, const uint32 InUserIndex, const bool bInIsRepeat, const uint32 InCharacterCode, const uint32 InKeyCode); FKeyEvent(const FKey InKey, const FModifierKeysState& InModifierKeys, const FInputDeviceId InDeviceId, const bool bInIsRepeat, const uint32 InCharacterCode, const uint32 InKeyCode, const TOptional<int32> InOptionalSlateUserIndex = TOptional<int32>()); virtual ~FKeyEvent();
	uint32 GetCharacter() const; FKey GetKey() const; uint32 GetKeyCode() const; virtual bool IsKeyEvent() const override; virtual FText ToText() const override;
private:
	uint32 CharacterCode; FKey Key; uint32 KeyCode;
};
struct FAnalogInputEvent : public FKeyEvent
{
	UE_STUB_STRUCT(FAnalogInputEvent)
	FAnalogInputEvent(); FAnalogInputEvent(const FKey InKey, const FModifierKeysState& InModifierKeys, const uint32 InUserIndex, const bool bInIsRepeat, const uint32 InCharacterCode, const uint32 InKeyCode, const float InAnalogValue); FAnalogInputEvent(const FKey InKey, const FModifierKeysState& InModifierKeys, const FInputDeviceId InDeviceId, const bool bInIsRepeat, const uint32 InCharacterCode, const uint32 InKeyCode, const float InAnalogValue, const TOptional<int32> InOptionalSlateUserIndex = TOptional<int32>()); virtual ~FAnalogInputEvent();
	float GetAnalogValue() const; virtual FText ToText() const override;
private:
	float AnalogValue;
};
struct FCharacterEvent : public FInputEvent
{
	UE_STUB_STRUCT(FCharacterEvent)
	FCharacterEvent(); FCharacterEvent(const TCHAR InCharacter, const FModifierKeysState& InModifierKeys, const uint32 InUserIndex, const bool bInIsRepeat); FCharacterEvent(const TCHAR InCharacter, const FModifierKeysState& InModifierKeys, const FInputDeviceId InDeviceId, const bool bInIsRepeat); virtual ~FCharacterEvent();
	TCHAR GetCharacter() const; virtual FText ToText() const override;
private:
	TCHAR Character;
};
struct FPointerEvent : public FInputEvent
{
	UE_STUB_STRUCT(FPointerEvent)
	FPointerEvent(FInputDeviceId InDeviceId, uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, const TSet<FKey>& InPressedButtons, FKey InEffectingButton, float InWheelDelta, const FModifierKeysState& InModifierKeys, const TOptional<int32> InOptionalSlateUserIndex);
	FPointerEvent(uint32 InUserIndex, uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, const TSet<FKey>& InPressedButtons, FKey InEffectingButton, float InWheelDelta, const FModifierKeysState& InModifierKeys);
	FPointerEvent(const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, const TSet<FKey>& InPressedButtons, const FModifierKeysState& InModifierKeys, EGestureEvent InGestureType, const UE::Slate::FDeprecateVector2DParameter& InGestureDelta, bool bInIsDirectionInvertedFromDevice);
	FPointerEvent(uint32 InUserIndex, uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InDelta, const TSet<FKey>& InPressedButtons, const FModifierKeysState& InModifierKeys);
	FPointerEvent(uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, const TSet<FKey>& InPressedButtons, FKey InEffectingButton, float InWheelDelta, const FModifierKeysState& InModifierKeys);
	FPointerEvent(uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InDelta, const TSet<FKey>& InPressedButtons, const FModifierKeysState& InModifierKeys);
	FPointerEvent(const FPointerEvent& Other, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition); FPointerEvent();
	FPointerEvent(uint32 InUserIndex, uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, float InForce, bool bPressLeftMouseButton, bool bInIsForceChanged, bool bInIsFirstMove, const FModifierKeysState& InModifierKeys, uint32 InTouchpadIndex);
	FPointerEvent(FInputDeviceId InDeviceId, uint32 InPointerIndex, const UE::Slate::FDeprecateVector2DParameter& InScreenSpacePosition, const UE::Slate::FDeprecateVector2DParameter& InLastScreenSpacePosition, float InForce, bool bPressLeftMouseButton, bool bInIsForceChanged, bool bInIsFirstMove, const FModifierKeysState& InModifierKeys, uint32 InTouchpadIndex, const TOptional<int32> InOptionalSlateUserIndex);
	virtual ~FPointerEvent();
	const UE::Slate::FDeprecateVector2DResult& GetCursorDelta() const; FKey GetEffectingButton() const; const UE::Slate::FDeprecateVector2DResult& GetGestureDelta() const; EGestureEvent GetGestureType() const; const UE::Slate::FDeprecateVector2DResult& GetLastScreenSpacePosition() const; uint32 GetPointerIndex() const; const TSet<FKey>& GetPressedButtons() const;
	const UE::Slate::FDeprecateVector2DResult& GetScreenSpacePosition() const; float GetTouchForce() const; uint32 GetTouchpadIndex() const; float GetWheelDelta() const; bool IsDirectionInvertedFromDevice() const; bool IsMouseButtonDown(FKey MouseButton) const; bool IsTouchEvent() const; bool IsTouchFirstMoveEvent() const; bool IsTouchForceChangedEvent() const; virtual bool IsPointerEvent() const override;
	virtual FText ToText() const override; template<typename PointerEventType> static PointerEventType MakeTranslatedEvent(const PointerEventType& InPointerEvent, const FVirtualPointerPosition& VirtualPosition);
private:
	bool bIsDirectionInvertedFromDevice; bool bIsTouchEvent; bool bIsTouchFirstMove; bool bIsTouchForceChanged; UE::Slate::FDeprecateVector2DResult CursorDelta; FKey EffectingButton; float Force; EGestureEvent GestureType; UE::Slate::FDeprecateVector2DResult LastScreenSpacePosition; uint32 PointerIndex; const TSet<FKey>* PressedButtons; UE::Slate::FDeprecateVector2DResult ScreenSpacePosition; uint32 TouchpadIndex;
	UE::Slate::FDeprecateVector2DResult WheelOrGestureDelta;
};
struct FMotionEvent : public FInputEvent
{
	UE_STUB_STRUCT(FMotionEvent)
	FMotionEvent(); FMotionEvent(uint32 InUserIndex, const FVector& InTilt, const FVector& InRotationRate, const FVector& InGravity, const FVector& InAcceleration); FMotionEvent(const FInputDeviceId InDeviceId, const FVector& InTilt, const FVector& InRotationRate, const FVector& InGravity, const FVector& InAcceleration);
	const FVector& GetAcceleration() const; const FVector& GetGravity() const; const FVector& GetRotationRate() const; const FVector& GetTilt() const;
private:
	FVector Acceleration; FVector Gravity; FVector RotationRate; FVector Tilt;
};
struct FNavigationEvent : public FInputEvent
{
	UE_STUB_STRUCT(FNavigationEvent)
	FNavigationEvent(); FNavigationEvent(const FModifierKeysState& InModifierKeys, const int32 InUserIndex, EUINavigation InNavigationType, ENavigationGenesis InNavigationGenesis); FNavigationEvent(const FModifierKeysState& InModifierKeys, const FInputDeviceId InDeviceId, EUINavigation InNavigationType, ENavigationGenesis InNavigationGenesis);
	ENavigationGenesis GetNavigationGenesis() const; EUINavigation GetNavigationType() const;
private:
	ENavigationGenesis NavigationGenesis; EUINavigation NavigationType;
};
class FWindowActivateEvent { public: enum EActivationType { EA_Activate, EA_ActivateByMouse, EA_Deactivate }; FWindowActivateEvent(EActivationType InActivationType, TSharedRef<SWindow> InAffectedWindow); void SetActivationType(EActivationType InActivationType); EActivationType GetActivationType() const; TSharedRef<SWindow> GetAffectedWindow() const; private: EActivationType ActivationType; TSharedRef<SWindow> AffectedWindow; };
