#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRSettingsWidget.generated.h"

class USlider;
class UTextBlock;
class UButton;
class UVerticalBox;
class UCheckBox;

/** Live settings shared by the main and pause menus. Undo restores the opening values. */
UCLASS()
class QUIETRIFTENIGMA_API UQRSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRSettingsWidget(const FObjectInitializer& OI);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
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

	void MakeSliderRow(UVerticalBox* Parent, const FString& Label,
		float Min, float Max, float Current,
		TObjectPtr<USlider>& OutSlider, TObjectPtr<UTextBlock>& OutValue);
};
