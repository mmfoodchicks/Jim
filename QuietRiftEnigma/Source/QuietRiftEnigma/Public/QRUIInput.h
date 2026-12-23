#pragma once

#include "CoreMinimal.h"

class APlayerController;
class UUserWidget;

// One place that decides the controller's input mode when a QR modal
// opens or closes (audit 07-10 UI-0).
//
// Before this, every close path hard-set GameOnly. Closing one modal
// while another was still up (codex over the inventory, settings over
// the pause menu, a bench while the creative browser was open) dropped
// the player into game input. The widget left behind stayed on screen
// but could no longer take clicks or keys.
namespace QRUIInput
{
	// Cursor on, GameAndUI, mouse not locked, cursor kept during capture.
	// Keyboard focus goes to Focus when given, and the character counts it
	// as the screen on top (AQRCharacter::GetTopOpenModal), so call this
	// after AddToViewport and pass every screen. Does not force the widget
	// focusable; a widget that wants keys sets that itself.
	QUIETRIFTENIGMA_API void EnterUI(APlayerController* PC, UUserWidget* Focus);

	// Call AFTER removing or collapsing your own widget. Picks the mode
	// for whatever is still open:
	//  - pawn is not an AQRCharacter (main menu): UIOnly + cursor
	//  - another QR modal is still open: GameAndUI, focus on that modal
	//  - nothing open: GameOnly, cursor hidden
	QUIETRIFTENIGMA_API void ReturnToGame(APlayerController* PC);
}
