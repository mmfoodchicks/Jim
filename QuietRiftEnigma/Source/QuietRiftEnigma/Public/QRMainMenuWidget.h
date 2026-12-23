#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Types/SlateEnums.h"
#include "QRLoadingScreenTypes.h"
#include "QRMainMenuWidget.generated.h"

class UVerticalBox;
class UTextBlock;
class UEditableTextBox;

class UQRMainMenuWidget;
struct FQRSaveCard;

// One row in the list of saves.
UCLASS()
class QUIETRIFTENIGMA_API UQRSaveRowButton : public UButton
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UQRMainMenuWidget> Menu;
	FString SaveFile;

	UFUNCTION() void Press();
};

/**
 * Main menu shown by AQRMainMenuGameMode on L_MainMenu. Programmatic
 * C++ UMG over the orbital backdrop with Survival, Creative, Continue,
 * Settings and Quit. Continue is enabled only if a save can be read.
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
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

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

	// Who the player is: the character creator, whose Start goes on to StartNewGame.
	void ChooseLook(bool bCreative);

	// Confirmed replacement. Open a new world without deleting the previous save during travel.
	void StartNewGame(bool bCreative);
	UFUNCTION() void HandleContinue();

	// ── Saves (UQRSaveGameSystem) ────────────────────────────────
	// The game keeps the quick save and its last eight autosaves. Continue
	// takes the newest that can be read; "Older saves" lists them all. The
	// files are read on a worker when the menu opens.
	UPROPERTY() TObjectPtr<UTextBlock> SaveLine = nullptr;
	UPROPERTY() TObjectPtr<UButton> SavesButton = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> SavesPanel = nullptr;
	bool bCanContinue = false;
	UFUNCTION() void HandleSaves();
	void ShowSaves(const TArray<FQRSaveCard>& Cards, int32 Unreadable);
	void Load(const FString& SaveFile);   // empty: the newest
	friend class UQRSaveRowButton;

	void EnableButtons(bool bEnable);

	// Shows "Loading..." on Label, disables every button (a second click
	// can't queue a second travel), then hands the travel to the loading
	// screen (UQRLoadingScreenSubsystem::TravelToMap: screen up, async map
	// preload with a real bar, then OpenLevel). Without the subsystem it
	// falls back to opening the gameplay map NEXT frame, so the label
	// paints before the synchronous map load starts.
	// LevelOverride: a map other than GameplayLevelName (the prologue ship).
	void QueueTravel(const FString& BaseOptions, UTextBlock* Label, EQRLoadReason Reason, FName LevelOverride = NAME_None);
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
	// ── Co-op (direct address; no online service) ────────────────
	// "Host co-op" is a switch: while on, New Survival / New Creative /
	// Continue open the world as a listen server ("?listen") that guests
	// reach by the host's IP on UDP 7777. "Join game" opens an address
	// field (remembered in GameUserSettings.ini) and a name field: with no
	// account service the name is what the host's save files a guest under.
	// Steam / EOS would add what is missing here: a session list, invites,
	// NAT traversal and account ids.
	UPROPERTY() TObjectPtr<UButton> HostButton = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> HostLabel = nullptr;
	UPROPERTY() TObjectPtr<UButton> JoinButton = nullptr;
	UPROPERTY() TObjectPtr<UVerticalBox> JoinPanel = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> AddressBox = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> NameBox = nullptr;
	UPROPERTY() TObjectPtr<UButton> ConnectButton = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ConnectLabel = nullptr;
	UPROPERTY() TObjectPtr<UButton> CancelJoinButton = nullptr;
	bool bHostCoop = false;

	UFUNCTION() void HandleHostToggle();
	UFUNCTION() void HandleJoin();
	UFUNCTION() void HandleConnect();
	UFUNCTION() void HandleCancelJoin();
	UFUNCTION() void HandleAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	void HandleSessionNotice();
	void RefreshHostLabel();
	void SetConnecting(bool bConnecting);
	void ShowMenuNote(const FString& Copy);
	FDelegateHandle SessionNoticeHandle;

	// ── Prologue ─────────────────────────────────────────────────
	// A switch under New Survival, shown only when the ship map is in the
	// build. On: New Survival opens the ship first and the ship opens the
	// world. Off or absent: New Survival opens the world, as it always has.
	UPROPERTY() TObjectPtr<UButton> PrologueButton = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PrologueLabel = nullptr;
	bool bPlayPrologue = true;
	bool bPrologueInstalled = false;
	UFUNCTION() void HandlePrologueToggle();
	void RefreshPrologueLabel();

	// ── Difficulty ───────────────────────────────────────────────
	// Easy, Normal or Hard for the next new game (QRDifficultyRules.h),
	// remembered in GameUserSettings.ini. A loaded game keeps its own.
	UPROPERTY() TObjectPtr<UTextBlock> DifficultyLabel = nullptr;
	int32 NewDifficulty = 1;
	UFUNCTION() void HandleDifficulty();
	void RefreshDifficultyLabel();

	FText  ArmedOriginalText;
	double ArmedAtSeconds = 0.0;
	static constexpr double ConfirmWindowSeconds = 4.0;
};
