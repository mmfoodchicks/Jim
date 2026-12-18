#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRMissionHUDWidget.generated.h"

class UTextBlock;
class UBorder;
class UProgressBar;
class USizeBox;
class UVerticalBox;
class UQRMissionDirector;

/**
 * Mission names and separate progress columns. Rows are shared across
 * distance updates and recreated when the mission count changes.
 *
 * Programmatic UMG like every other widget in the project; designer can
 * subclass to restyle. Mounted by AQRCharacter::BeginPlay on the local
 * player (single-player / listen-host v1 — remote co-op clients get it
 * when mission state replicates in a later pass).
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRMissionHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(UQRMissionDirector* InDirector);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;

	// Live distance readout: the tracker used to refresh only on mission
	// EVENTS, so "(664m)" froze at whatever it was when the mission was
	// issued. Ticks at 2 Hz.
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY() TArray<TObjectPtr<UProgressBar>> Meters;
	UPROPERTY() TArray<TObjectPtr<USizeBox>> Tracks;
	float DistanceRefreshAccum = 0.0f;
	UPROPERTY() TObjectPtr<UBorder> MissionPanel;
	UPROPERTY() TObjectPtr<UTextBlock> Heading;
	UPROPERTY() TObjectPtr<UTextBlock> Hint;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> Names;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> Readouts;

	UPROPERTY()
	TObjectPtr<UQRMissionDirector> Director = nullptr;

	UPROPERTY()
	TObjectPtr<UVerticalBox> MissionList = nullptr;

	UFUNCTION() void HandleIssued(FName MissionId);
	UFUNCTION() void HandleCompleted(FName MissionId);
	UFUNCTION() void HandleProgress(FName MissionId, int32 NewProgress);

	void Refresh();
};
