#include "QRUIInput.h"
#include "QRCharacter.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"

namespace QRUIInput
{
	void EnterUI(APlayerController* PC, UUserWidget* Focus)
	{
		if (!PC) return;
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		if (Focus)
		{
			Mode.SetWidgetToFocus(Focus->TakeWidget());
			if (AQRCharacter* Char = Cast<AQRCharacter>(PC->GetPawn())) Char->NoteScreen(Focus);
		}
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}

	void ReturnToGame(APlayerController* PC)
	{
		if (!PC) return;

		AQRCharacter* Char = Cast<AQRCharacter>(PC->GetPawn());
		if (!Char)
		{
			// Main menu (or no pawn yet): dropping to GameOnly with a hidden
			// cursor would leave every menu button unclickable.
			PC->SetInputMode(FInputModeUIOnly());
			PC->bShowMouseCursor = true;
			return;
		}

		if (UUserWidget* Top = Char->GetTopOpenModal())
		{
			EnterUI(PC, Top);
			return;
		}

		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}
