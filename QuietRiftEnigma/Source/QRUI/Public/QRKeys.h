#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "QRKeyRules.h"

/**
 * What the keys are now. The table and the rules are in QRKeyRules.h; this
 * keeps the player's own choices ([/Script/QuietRiftEnigma.UserSettings] in
 * GameUserSettings.ini, one line Key_<Id> each) and names them in texts.
 *
 * Screens ask Is(...) instead of testing EKeys::F, and any text that names a
 * key goes through Say(...) before it is shown.
 */
namespace QRKeys
{
	QRUI_API FKey Of(EQRKey What);
	// The second default (C for crouching), while nobody else uses it. May be invalid.
	QRUI_API FKey AlsoOf(EQRKey What);
	QRUI_API FKey PadOf(EQRKey What);
	QRUI_API bool Is(EQRKey What, const FKey& Pressed);

	// The key may be given to something: no pad, no mouse axis, not Esc.
	QRUI_API bool MayUse(const FKey& Key);
	// Gives What the key and whoever had it the old one. Returns who had it, or Count.
	QRUI_API EQRKey Give(EQRKey What, const FKey& Key);
	QRUI_API void Reset();
	QRUI_API bool AnyChanged();
	// Goes up with every change: the character builds its key map again.
	QRUI_API int32 Edition();

	// "F", "LMB", or the pad's button while a pad is in use.
	QRUI_API FString Name(EQRKey What);
	QRUI_API FString NameOfKey(const FKey& Key);
	QRUI_API FString Say(const FString& Text);
	QRUI_API FText   Say(const FText& Text);

	// The last thing the player touched was a pad (FQRPadInput).
	QRUI_API bool UsesPad();
	QRUI_API void NoteDevice(bool bPad);
}
