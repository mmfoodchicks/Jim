#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRLoadingScreenTypes.h"
#include "QRMainMenuWidget.generated.h"

class UButton;
class UVerticalBox;
class UTextBlock;

/**
 * Main menu shown by AQRMainMenuGameMode on L_MainMenu. Programmatic
 * C++ UMG over the orbital backdrop with Survival, Creative, Continue,
 * Settings and Quit. Continue is enabled only if a save exists.
 *
 * New Game / Continue open the gameplay map. Settings opens the
 * settings widget. Quit closes the application.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRMainMenuWidget(const FObjectInitializer& OI);

	// Gameplay level to open on New Game / Continue; override per project.
	// A LONG package path: a short name ("L_DevTest") makes the engine
	// resolve it with FPackageName::SearchForPackageOnDisk, a recursive
	// file scan of the Engine, Game and every plugin content folder, on
	// the game thread, before the map even starts loading.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Menu")
	FName GameplayLevelName = TEXT("/Game/Maps/L_DevTest");

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|Menu")
	FString AutosaveSlotName = TEXT("QuickSave");

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY()
	TObjectPtr<UButton> NewGameButton = nullptr;

	// A1: "New Creative Game" (free ammo + item browser). NewGameButton is
	// "New Survival Game".
	UPROPERTY()
	TObjectPtr<UButton> NewCreativeButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> ContinueButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> SettingsButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> QuitButton = nullptr;

	UFUNCTION() void HandleNewGame();
	UFUNCTION() void HandleNewCreativeGame();

	// Confirmed replacement. Open a new world without deleting the previous save during travel.
	void StartNewGame(bool bCreative);
	UFUNCTION() void HandleContinue();

	// Shows "Loading..." on Label, disables every button (a second click
	// can't queue a second travel), then hands the travel to the loading
	// screen (UQRLoadingScreenSubsystem::TravelToMap: screen up, async map
	// preload with a real bar, then OpenLevel). Without the subsystem it
	// falls back to opening the gameplay map NEXT frame, so the label
	// paints before the synchronous map load starts.
	void QueueTravel(const FString& Options, UTextBlock* Label, EQRLoadReason Reason);
	void RestoreAfterTravelFailure();
	bool bTravelQueued = false;

	UPROPERTY()
	TObjectPtr<UTextBlock> TravelError = nullptr;
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleQuit();

	UButton* MakeMenuButton(UVerticalBox* Parent, const FString& Label, TObjectPtr<UTextBlock>* OutLabel = nullptr);

	// UI-9: New Game used to delete the save on the first click. Now, when
	// a save exists, the first click arms that button ("Overwrite save?
	// Click again") and a second click within ConfirmWindowSeconds goes
	// ahead. Armed per button (pointer + timestamp) so a second New-style
	// button can share it. Any other button disarms.
	bool ConfirmOverwrite(UButton* Button, UTextBlock* Label);
	void Disarm();

	UPROPERTY()
	TObjectPtr<UTextBlock> NewGameLabel = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> NewCreativeLabel = nullptr;

	TWeakObjectPtr<UButton>    ArmedButton;
	TWeakObjectPtr<UTextBlock> ArmedLabel;
	FText  ArmedOriginalText;
	double ArmedAtSeconds = 0.0;
	static constexpr double ConfirmWindowSeconds = 4.0;
};
