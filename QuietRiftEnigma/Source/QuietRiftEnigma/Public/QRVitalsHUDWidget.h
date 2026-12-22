#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRVitalsHUDWidget.generated.h"

class UVerticalBox;
class UHorizontalBox;
class UImage;
class UProgressBar;
class UTextBlock;
class UTexture2D;
class UQRSurvivalComponent;

/**
 * Programmatic vitals HUD. Bottom-left stack of progress bars driven by
 * UQRSurvivalComponent's replicated Health / Hunger / Thirst / Fatigue
 * / Oxygen values. Each row is "<label>  [▓▓▓░░░] <int>".
 *
 * Same pattern as UQRHotbarHUDWidget — no UMG asset required, the
 * widget tree is constructed in C++. Designer can swap a polished WBP
 * subclass via AQRCharacter::VitalsHUDClass later.
 *
 * The bound survival comp's OnHealthChanged delegate triggers refreshes
 * for Health; the other vitals refresh on NativeTick (twice per second)
 * since they don't have per-stat delegates. That's cheap — 5 rows, no
 * tweens.
 *
 * Below them a quieter row: the player's stance as a small figure, and how
 * far their steps carry in metres. That number is QRNoise's, the one the
 * animals hear by.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRVitalsHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRVitalsHUDWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(UQRSurvivalComponent* InSurvival);

	// GDD: HUDStanceIndicatorEnabled, HUDNoiseMeterEnabled.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QR|UI")
	bool bStanceIndicatorEnabled = true;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "QR|UI")
	bool bNoiseMeterEnabled = true;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& InGeometry, float DeltaTime) override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY()
	TObjectPtr<UQRSurvivalComponent> Survival = nullptr;

	UPROPERTY()
	TObjectPtr<UVerticalBox> Root = nullptr;

	// Index order matches EVitalIndex below — Health/Stamina/Hunger/Thirst/Oxygen.
	UPROPERTY()
	TArray<TObjectPtr<UProgressBar>> Bars;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> Labels;

	// Per-row containers so we can collapse the whole row (label + bar)
	// when a vital isn't worth showing -- e.g. O2 on a breathable
	// atmosphere world is hidden when full and only appears in caves,
	// underwater, or during a hazard.
	UPROPERTY()
	TArray<TObjectPtr<UHorizontalBox>> Rows;

	UPROPERTY()
	TObjectPtr<UTextBlock> ExposureLabel;

	// The stance and noise row.
	UPROPERTY()
	TObjectPtr<UImage> StanceSign;
	UPROPERTY()
	TArray<TObjectPtr<UTexture2D>> StanceSigns;   // by QRStanceArt::Pose
	UPROPERTY()
	TObjectPtr<UProgressBar> NoiseBar;
	UPROPERTY()
	TObjectPtr<UTextBlock> NoiseReach;
	int32 PoseShown = INDEX_NONE;
	int32 MetresShown = INDEX_NONE;
	float NoiseShown = 0.0f;
	void MakeNoiseRow();
	void RefreshNoise(float DeltaTime);

	float RefreshAccum = 0.0f;

	UFUNCTION()
	void HandleHealthChanged(float NewHealth);

	void RefreshAll();
	TArray<FLinearColor> Colors;
	void MakeRow(int32 Index, const TCHAR* LabelText, FLinearColor FillColor);
};
