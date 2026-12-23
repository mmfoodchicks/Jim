#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "InputCoreTypes.h"
#include "QRSettingsWidget.generated.h"

class USlider;
class UTextBlock;
class UButton;
class UVerticalBox;
class UCheckBox;

class UQRSettingsWidget;

/** One row of the key list: asks for a new key. */
UCLASS()
class QUIETRIFTENIGMA_API UQRKeyButton : public UButton
{
	GENERATED_BODY()

public:
	UQRKeyButton();
	int32 Row = 0;   // of QRKeyRules::Table
	TWeakObjectPtr<UQRSettingsWidget> Page;

private:
	UFUNCTION() void HandleClicked();
};

/** Live settings shared by the main and pause menus. Undo restores the opening values. */
UCLASS()
class QUIETRIFTENIGMA_API UQRSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRSettingsWidget(const FObjectInitializer& OI);

	// The next key or mouse button belongs to this row. Esc leaves it as it is.
	void AskKey(int32 Row);
	// The page waits for a key right now (the pad must not type into it).
	static bool IsAskingForKey();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
private:
	float OpeningSensitivity = 1.f, OpeningFOV = 90.f, OpeningVolume = 1.f, OpeningScale = 100.f;
	bool bOpeningLeft = false;
	void ApplyValues(float Sens, float Angle, float Volume, float Percent, bool bLeft);
	UFUNCTION() void HandleDefaults();
	UFUNCTION() void HandleUndo();

	UPROPERTY()
	TObjectPtr<USlider> SensitivitySlider = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> SensitivityValue = nullptr;

	UPROPERTY()
	TObjectPtr<USlider> FOVSlider = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> FOVValue = nullptr;

	UPROPERTY()
	TObjectPtr<USlider> VolumeSlider = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> VolumeValue = nullptr;

	UPROPERTY()
	TObjectPtr<UButton> CloseButton = nullptr;

	// Left-handed toggle. Mirrors the held weapon mesh to the player's left
	// hand. Persisted in the same config block as the sliders, and pushed
	// live to AQRCharacter::SetLeftHanded on the local pawn.
	UPROPERTY()
	TObjectPtr<UCheckBox> LeftHandedCheck = nullptr;

	UPROPERTY()
	TObjectPtr<USlider> InterfaceSlider;
	UPROPERTY()
	TObjectPtr<UTextBlock> InterfaceValue;
	UFUNCTION() void HandleInterfaceScale(float Percent);

	UFUNCTION() void HandleSensitivity(float NewValue);
	UFUNCTION() void HandleFOV(float NewValue);
	UFUNCTION() void HandleVolume(float NewValue);
	UFUNCTION() void HandleLeftHanded(bool bNew);
	UFUNCTION() void HandleClose();

	// ── Subtitles and comfort (keys read through FQRPrologueSettings) ──
	// One handler serves the five check boxes: it writes all five keys.
	static constexpr int32 ComfortCount = 6;
	UPROPERTY() TArray<TObjectPtr<UCheckBox>> ComfortChecks;
	UPROPERTY() TObjectPtr<USlider> SubtitleSlider;
	UPROPERTY() TObjectPtr<UTextBlock> SubtitleValue;
	UPROPERTY() TObjectPtr<UButton> VoiceButton;
	UPROPERTY() TObjectPtr<UTextBlock> VoiceLabel;
	bool bOpeningComfort[ComfortCount] = {};
	float OpeningSubtitlePercent = 100.f;
	int32 OpeningVoice = 0;
	int32 PlayerVoice = 0;
	UFUNCTION() void HandleComfortChanged(bool bNew);
	UFUNCTION() void HandleSubtitleScale(float Percent);
	UFUNCTION() void HandlePlayerVoice();
	void ApplyComfort(const bool* Checks, float SubtitlePercent, int32 Voice);
	void RefreshVoiceLabel();
	UCheckBox* MakeCheckRow(UVerticalBox* Parent, const FString& Label, bool bChecked);

	// ── Keys ──
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> KeyNames;
	UPROPERTY() TObjectPtr<UTextBlock> KeyLine;
	TArray<FKey> OpeningKeys;
	int32 Asking = INDEX_NONE;
	void MakeKeyRows(UVerticalBox* Column);
	void TakeKey(const FKey& Key);
	void ApplyKeys(const FString& Line);
	UFUNCTION() void HandleKeyDefaults();

	void MakeSliderRow(UVerticalBox* Parent, const FString& Label,
		float Min, float Max, float Current,
		TObjectPtr<USlider>& OutSlider, TObjectPtr<UTextBlock>& OutValue);
};
