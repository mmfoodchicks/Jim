#include "QRPadSubsystem.h"
#include "QRCharacter.h"
#include "QRInputDefaults.h"
#include "QRKeys.h"
#include "QRSettingsWidget.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Input/Events.h"

/** Hears every key before the screens do. Owned by UQRPadSubsystem. */
class FQRPadInput : public IInputProcessor
{
public:
	explicit FQRPadInput(UGameInstance* InGame) : Game(InGame)
	{
		for (int32 I = 0; I < QRKeyRules::Rows; ++I)
		{
			const FKey Button = QRKeys::PadOf(static_cast<EQRKey>(I));
			if (!Button.IsValid()) continue;
			FMeaning& Row = Meanings.FindOrAdd(Button);
			(QRKeyRules::Table[I].bHold ? Row.Long : Row.Short) = I;
		}
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> /*Cursor*/) override
	{
		APlayerController* Player = Local();
		const float Seconds = FMath::Clamp(DeltaTime, 0.0f, 0.1f);
		SincePointer += Seconds;
		const bool bOnScreen = Player && Player->bShowMouseCursor;
		if (bOnScreen != bWasOnScreen)
		{
			// What was held in one is not held in the other.
			bWasOnScreen = bOnScreen;
			for (auto& Pair : Meanings) Pair.Value.State = QRPadRules::FButton();
			bRunning = false;
			LetGo(SlateApp);
		}
		if (!Player) return;
		if (bOnScreen) OnScreen(SlateApp, Seconds);
		else InWorld(*Player, Seconds);
	}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override
	{
		if (bSending) return false;
		const FKey Key = Event.GetKey();
		if (!Key.IsGamepadKey()) { QRKeys::NoteDevice(false); return false; }
		QRKeys::NoteDevice(true);
		if (Event.IsRepeat()) return bWasOnScreen;
		if (bWasOnScreen) return Click(SlateApp, Key, true);
		if (FMeaning* Row = Meanings.Find(Key))
		{
			QRPadRules::Press(Row->State);
			// A click of the stick runs until the stick is let go: nobody holds it down.
			if (Row->Short == int32(EQRKey::Sprint)) bRunning = !bRunning;
		}
		// The ship's scenes ask the player's input for these themselves.
		return false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override
	{
		if (bSending || !Event.GetKey().IsGamepadKey()) return false;
		if (FMeaning* Row = Meanings.Find(Event.GetKey())) QRPadRules::Release(Row->State);
		return bWasOnScreen ? Click(SlateApp, Event.GetKey(), false) : false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& /*SlateApp*/, const FAnalogInputEvent& Event) override
	{
		const FKey Key = Event.GetKey();
		const float Value = Event.GetAnalogValue();
		if (Key == EKeys::Gamepad_LeftX)       Walk.X = Value;
		else if (Key == EKeys::Gamepad_LeftY)  Walk.Y = Value;
		else if (Key == EKeys::Gamepad_RightX) View.X = Value;
		else if (Key == EKeys::Gamepad_RightY) View.Y = Value;
		else return false;
		if (FMath::Abs(Value) > QRPadRules::DeadZone) QRKeys::NoteDevice(true);
		return bWasOnScreen;
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& /*SlateApp*/, const FPointerEvent& Event) override
	{
		// Where the stick has put the pointer, the system reports a move of its own.
		if (!bSending && SincePointer > 0.3f && FVector2D(Event.GetCursorDelta()).SizeSquared() > 4.0) QRKeys::NoteDevice(false);
		return false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& /*SlateApp*/, const FPointerEvent& /*Event*/) override
	{
		if (!bSending) QRKeys::NoteDevice(false);
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("QRPadInput"); }

private:
	struct FMeaning
	{
		int32 Short = INDEX_NONE;   // rows of QRKeyRules::Table
		int32 Long  = INDEX_NONE;
		QRPadRules::FButton State;
	};

	APlayerController* Local() const
	{
		const UGameInstance* Instance = Game.Get();
		return Instance ? Instance->GetFirstLocalPlayerController() : nullptr;
	}

	void InWorld(APlayerController& Player, float Seconds)
	{
		const AQRCharacter* Person = Cast<AQRCharacter>(Player.GetPawn());
		UEnhancedInputLocalPlayerSubsystem* Input =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player.GetLocalPlayer());
		if (!Person || !Input) return;

		const auto Send = [Input](const UInputAction* Action, const FInputActionValue& Value)
		{
			if (Action) Input->InjectInputForAction(Action, Value, {}, {});
		};
		const QRPadRules::FStick Step = QRPadRules::Clean(Walk);
		if (Step.X != 0.0f || Step.Y != 0.0f) Send(Person->MoveAction, FInputActionValue(FVector2D(Step.X, Step.Y)));
		else bRunning = false;
		const QRPadRules::FStick Turn = QRPadRules::Clean(View, 1.7f);
		if (Turn.X != 0.0f || Turn.Y != 0.0f)
		{
			// As the mouse gives it: counts this frame, up is negative.
			const float Counts = QRPadRules::LookPerSecond * Seconds;
			Send(Person->LookAction, FInputActionValue(FVector2D(Turn.X * Counts, -Turn.Y * Counts * QRPadRules::LookRiseShare)));
		}

		for (auto& Pair : Meanings)
		{
			FMeaning& Row = Pair.Value;
			bool bFirst = false, bSecond = false;
			QRPadRules::Step(Row.State, Seconds, Row.Long != INDEX_NONE, bFirst, bSecond);
			if (Row.Short == int32(EQRKey::Sprint)) bFirst = bRunning;
			if (bFirst && Row.Short != INDEX_NONE) Send(UQRInputDefaults::ActionOf(*Person, static_cast<EQRKey>(Row.Short)), FInputActionValue(true));
			if (bSecond) Send(UQRInputDefaults::ActionOf(*Person, static_cast<EQRKey>(Row.Long)), FInputActionValue(true));
		}
	}

	void OnScreen(FSlateApplication& SlateApp, float Seconds)
	{
		const QRPadRules::FStick Step = QRPadRules::Clean(Walk, 1.6f);
		if (Step.X != 0.0f || Step.Y != 0.0f)
		{
			const FVector2D From(SlateApp.GetCursorPos());
			const FVector2D To = From + FVector2D(Step.X, -Step.Y) * double(QRPadRules::CursorCm * Seconds);
			TGuardValue<bool> Guard(bSending, true);
			SincePointer = 0.0f;
			SlateApp.SetCursorPos(To);
			SlateApp.ProcessMouseMoveEvent(FPointerEvent(FSlateApplication::CursorPointerIndex, To, From,
				SlateApp.GetPressedMouseButtons(), FKey(), 0.0f, SlateApp.GetModifierKeys()));
		}
		const QRPadRules::FStick Roll = QRPadRules::Clean(View);
		if (Roll.Y == 0.0f) { Wheel = 0.0f; return; }
		Wheel += Roll.Y * QRPadRules::WheelPerSecond * Seconds;
		if (FMath::Abs(Wheel) < 1.0f) return;
		const float Notch = Wheel > 0.0f ? 1.0f : -1.0f;
		Wheel -= Notch;
		TGuardValue<bool> Guard(bSending, true);
		SlateApp.ProcessMouseWheelOrGestureEvent(Pointer(SlateApp, EKeys::Invalid, Notch), nullptr);
	}

	static FPointerEvent Pointer(FSlateApplication& SlateApp, const FKey& Button, float Notch = 0.0f)
	{
		const FVector2D At(SlateApp.GetCursorPos());
		return FPointerEvent(FSlateApplication::CursorPointerIndex, At, At, SlateApp.GetPressedMouseButtons(), Button, Notch, SlateApp.GetModifierKeys());
	}

	// A button on a screen. Always answered here, so nothing gets it twice.
	bool Click(FSlateApplication& SlateApp, const FKey& Button, bool bDown)
	{
		TGuardValue<bool> Guard(bSending, true);
		const FKey Mouse = Button == EKeys::Gamepad_FaceButton_Bottom ? EKeys::LeftMouseButton
			: Button == EKeys::Gamepad_FaceButton_Left ? EKeys::RightMouseButton : FKey();
		if (Mouse.IsValid())
		{
			if (bDown)
			{
				Pressed.Add(Mouse);
				SlateApp.ProcessMouseButtonDownEvent(TSharedPtr<FGenericWindow>(), Pointer(SlateApp, Mouse));
			}
			else if (Pressed.Remove(Mouse) > 0) SlateApp.ProcessMouseButtonUpEvent(Pointer(SlateApp, Mouse));
			return true;
		}
		FKey Typed;
		// The settings page waits for a key of the keyboard: only "leave it" goes there.
		if (UQRSettingsWidget::IsAskingForKey() && Button != EKeys::Gamepad_FaceButton_Right) return true;
		if (Button == EKeys::Gamepad_FaceButton_Right || Button == EKeys::Gamepad_Special_Left || Button == EKeys::Gamepad_Special_Right) Typed = EKeys::Escape;
		else if (Button == EKeys::Gamepad_FaceButton_Top) Typed = QRKeys::Of(EQRKey::Reload);
		else if (Button == EKeys::Gamepad_DPad_Up)    Typed = EKeys::Up;
		else if (Button == EKeys::Gamepad_DPad_Down)  Typed = EKeys::Down;
		else if (Button == EKeys::Gamepad_DPad_Left)  Typed = EKeys::Left;
		else if (Button == EKeys::Gamepad_DPad_Right) Typed = EKeys::Right;
		if (!Typed.IsValid()) return true;
		const FKeyEvent Event(Typed, FModifierKeysState(), FSlateApplication::CursorUserIndex, false, 0, 0);
		if (bDown) SlateApp.ProcessKeyDownEvent(Event);
		else SlateApp.ProcessKeyUpEvent(Event);
		return true;
	}

	// A screen closed with the button still down: the mouse must not stay pressed.
	void LetGo(FSlateApplication& SlateApp)
	{
		if (Pressed.IsEmpty()) return;
		TGuardValue<bool> Guard(bSending, true);
		const TArray<FKey> Held = MoveTemp(Pressed);
		Pressed.Reset();
		for (const FKey& Mouse : Held) SlateApp.ProcessMouseButtonUpEvent(Pointer(SlateApp, Mouse));
	}

	TWeakObjectPtr<UGameInstance> Game;
	TMap<FKey, FMeaning> Meanings;
	TArray<FKey> Pressed;
	QRPadRules::FStick Walk, View;
	float Wheel = 0.0f;
	float SincePointer = 1.0f;
	bool bWasOnScreen = false;
	bool bRunning = false;
	bool bSending = false;   // what we send comes past here again
};

void UQRPadSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (IsRunningDedicatedServer() || !FSlateApplication::IsInitialized()) return;
	Input = MakeShared<FQRPadInput>(GetGameInstance());
	FSlateApplication::Get().RegisterInputPreProcessor(Input);
}

void UQRPadSubsystem::Deinitialize()
{
	if (Input.IsValid() && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Input);
	Input.Reset();
	Super::Deinitialize();
}
