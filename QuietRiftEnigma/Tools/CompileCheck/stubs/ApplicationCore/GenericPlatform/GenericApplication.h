#pragma once
#include "CoreMinimal.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
class FGenericWindow; class ICursor;
namespace EModifierKey { typedef uint8 Type; const Type None = 0, Control = 1 << 0, Alt = 1 << 1, Shift = 1 << 2, Command = 1 << 3; }
class FModifierKeysState
{
public:
	FModifierKeysState(); FModifierKeysState(const bool bInIsLeftShiftDown, const bool bInIsRightShiftDown, const bool bInIsLeftControlDown, const bool bInIsRightControlDown, const bool bInIsLeftAltDown, const bool bInIsRightAltDown, const bool bInIsLeftCommandDown, const bool bInIsRightCommandDown, const bool bInAreCapsLocked);
	bool AnyModifiersDown() const; bool AreCapsLocked() const; bool AreModifersDown(EModifierKey::Type ModiferKeys) const; bool IsAltDown() const; bool IsCommandDown() const; bool IsControlDown() const; bool IsLeftAltDown() const; bool IsLeftCommandDown() const; bool IsLeftControlDown() const; bool IsLeftShiftDown() const; bool IsRightAltDown() const; bool IsRightCommandDown() const; bool IsRightControlDown() const;
	bool IsRightShiftDown() const; bool IsShiftDown() const;
private:
	uint16 bAreCapsLocked; uint16 bIsLeftAltDown; uint16 bIsLeftCommandDown; uint16 bIsLeftControlDown; uint16 bIsLeftShiftDown; uint16 bIsRightAltDown; uint16 bIsRightCommandDown; uint16 bIsRightControlDown; uint16 bIsRightShiftDown;
};
