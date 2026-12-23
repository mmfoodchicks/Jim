#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRPauseMenuWidget.generated.h"

class UButton;
class UCanvasPanel;
class UBorder;
class UVerticalBox;
class UTextBlock;
enum class EQRPrologueSkip : uint8;

/**
 * Left-aligned pause actions over the current world. Save feedback
 * comes from the save system. Settings opens above this widget.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRPauseMenuWidget(const FObjectInitializer& OI);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY()
	TObjectPtr<UButton> ResumeButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> SaveButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> SettingsButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> QuitToMenuButton = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> QuitToDesktopButton = nullptr;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleSave();
	UFUNCTION() void HandleSettings();
	// Host: how hard the world is, from now on.
	UFUNCTION() void HandleDifficulty();
	UPROPERTY() TObjectPtr<UTextBlock> DifficultyLabel;
	FString DifficultyLine() const;
	UFUNCTION() void HandleQuitToMenu();
	UFUNCTION() void HandleQuitToDesktop();

	// UI-10: Save used to give no feedback. A status line under the
	// buttons shows "Saving...", then "Saved" / "Save failed" from
	// UQRSaveGameSystem::OnSaveComplete.
	UPROPERTY()
	TObjectPtr<UTextBlock> SaveStatusText = nullptr;

	UFUNCTION() void HandleSaveComplete(bool bSuccess);
	void UnbindSaveComplete();
	void SetSaveStatus(const FString& Text, const FLinearColor& Color);

	UButton* MakeMenuButton(UVerticalBox* Parent, const FString& Label);

	// Quit to Menu already handed to the loading screen: a second click or
	// key press must not save + travel again.
	// ── Prologue ship only (PROLOGUE_DESIGN.md 9.6) ──────────────
	// Built when UQRPrologueSubsystem::IsPrologueWorld(); null everywhere else.
	UPROPERTY() TObjectPtr<UButton> SkipStationButton = nullptr;
	UPROPERTY() TObjectPtr<UButton> SkipAssessmentButton = nullptr;
	UPROPERTY() TObjectPtr<UButton> SkipPrologueButton = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> SkipPrologueLabel = nullptr;
	double SkipPrologueArmedAt = 0.0;
	UFUNCTION() void HandleSkipStation();
	UFUNCTION() void HandleSkipAssessment();
	UFUNCTION() void HandleSkipPrologue();
	void ResumeThenSkip(EQRPrologueSkip What);

	void RestoreAfterTravelFailure();
	TWeakObjectPtr<class APawn> TravelPawn;
	bool bQuitToMenuStarted = false;
};
