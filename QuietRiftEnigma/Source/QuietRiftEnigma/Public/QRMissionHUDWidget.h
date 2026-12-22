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
 * player. Missions come from the replicated colony board, so a guest
 * sees them too; Bind(nullptr) is fine on a guest (the director only
 * adds instant refreshes on the host).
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

	// The main story: its own block above the missions, and a card that
	// shows the colony's record once when the ending is reached.
	UPROPERTY() TObjectPtr<UVerticalBox> StoryBox;
	UPROPERTY() TObjectPtr<UTextBlock> StoryTitle;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> StoryLines;
	UPROPERTY() TObjectPtr<UTextBlock> StoryHint;
	UPROPERTY() TObjectPtr<UBorder> RecordCard;
	UPROPERTY() TObjectPtr<UTextBlock> RecordText;
	// -1 until the board has been read once: a record already written
	// when the widget first sees it (a loaded game) is not shown again.
	int32 RecordState = -1;
	float RecordSeconds = 0.0f;
	bool RefreshStory(const class UQRColonyBoardComponent* Board, bool bOpening);

	UFUNCTION() void HandleIssued(FName MissionId);
	UFUNCTION() void HandleCompleted(FName MissionId);
	UFUNCTION() void HandleProgress(FName MissionId, int32 NewProgress);

	void Refresh();
};
