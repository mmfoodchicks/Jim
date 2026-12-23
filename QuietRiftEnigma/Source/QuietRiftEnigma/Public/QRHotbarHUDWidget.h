#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRHotbarHUDWidget.generated.h"

class UHorizontalBox;
class UBorder;
class UTextBlock;
class UImage;
class USizeBox;
class UProgressBar;
class UQRHotbarComponent;
class UQRItemInstance;

/**
 * Nine numbered slots. The warm line marks the active tile, with its
 * full title above the row. Liquid safety stays visible on inactive tiles.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRHotbarHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRHotbarHUDWidget(const FObjectInitializer& OI);

	// Bind to a character's UQRHotbarComponent so the HUD updates when
	// slots / active index change.
	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(UQRHotbarComponent* InHotbar);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& InGeometry, float DeltaTime) override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY()
	TObjectPtr<UQRHotbarComponent> Hotbar = nullptr;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> SlotBorders;

	UPROPERTY()
	TObjectPtr<UTextBlock> ActiveName = nullptr;

	UPROPERTY()
	TObjectPtr<UBorder> ActiveCaption = nullptr;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SlotLabels;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> SlotIcons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SlotKeys;

	UPROPERTY()
	TArray<TObjectPtr<USizeBox>> SlotLines;

	UPROPERTY()
	TArray<TObjectPtr<UProgressBar>> WearBars;

	// Breath left for sprinting, or the animal's when riding. Only shown
	// while it is not full.
	UPROPERTY()
	TObjectPtr<UProgressBar> BreathBar = nullptr;
	void UpdateBreath();

	// Something being got out of the pack (QRReachRules.h): its name and how
	// far along. Only there while it lasts, above the rest.
	UPROPERTY()
	TObjectPtr<UWidget> ReachBox = nullptr;
	UPROPERTY()
	TObjectPtr<UTextBlock> ReachName = nullptr;
	UPROPERTY()
	TObjectPtr<UProgressBar> ReachBar = nullptr;
	void UpdateReach();

	// Somebody wants to sleep: who is waited for, and what this player can do
	// about it (UQRNightDirector). Above everything else here.
	UPROPERTY()
	TObjectPtr<UTextBlock> NightLine = nullptr;
	FString NightShown;
	void UpdateNight();

	float WearElapsed = 0.f;
	void UpdateWear(int32 Index);

	// Draw indicator: the gold rule over the slot being drawn fills with
	// the hotbar's real lower / raise. -1 = none showing.
	int32 DrawSlot = -1;
	void UpdateDrawIndicator();
	void RefreshAll();
	void RefreshSlot(int32 SlotIndex);

	UFUNCTION()
	void HandleSlotChanged(int32 SlotIndex, UQRItemInstance* NewItem);

	UFUNCTION()
	void HandleActiveSlotChanged(int32 NewActiveSlot);
};
