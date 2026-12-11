#include "QRMainMenuGameMode.h"
#include "QRMainMenuWidget.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"
#include "QRLoadingScreenSubsystem.h"

AQRMainMenuGameMode::AQRMainMenuGameMode()
{
	MainMenuClass = UQRMainMenuWidget::StaticClass();
}

void AQRMainMenuGameMode::BeginPlay()
{
	Super::BeginPlay();

	ShowMainMenu();

	// Quit to Menu travelled here behind the loading screen: the menu now
	// sits under it, so fade it out. Called on every path (even when the
	// menu could not be built) so the screen never waits on its watchdog.
	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		Loading->RequestReveal();
	}
}

void AQRMainMenuGameMode::ShowMainMenu()
{
	if (!MainMenuClass) return;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC) return;

	MainMenu = CreateWidget<UQRMainMenuWidget>(PC, MainMenuClass);
	if (!MainMenu) return;

	MainMenu->AddToViewport(/*ZOrder*/ 1);
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(MainMenu->TakeWidget());
	PC->SetInputMode(Mode);
}
