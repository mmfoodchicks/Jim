#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRResearchWidget.generated.h"

class UScrollBox;
class UProgressBar;
class UTextBlock;
class AQRCraftingBench;
class UQRResearchComponent;

// Widgets of one research row, refreshed at 2 Hz. Owned by the widget
// tree; weak here.
struct FQRResearchRowRefs
{
	FName                      NodeId;
	TWeakObjectPtr<UTextBlock> Detail;
	TWeakObjectPtr<UTextBlock> ButtonLabel;
	TWeakObjectPtr<UButton>    Button;
};

/**
 * Research Bench overlay (S6-8). Pure C++ UMG, opened by F on a bench
 * built as BLD_STATION_RESEARCH_BENCH.
 *
 *  ┌──────────────────────────────────────┐
 *  │  Research Bench                      │
 *  │  Researching: Woodwork — 37 / 100    │
 *  │  [progress bar]                      │
 *  │  Open research (4 of 59 done)        │
 *  │   Woodwork  T0 · Materials  [Start]  │
 *  │     Supply: Glassbark Log 3/8 ...    │
 *  │   …                                  │
 *  │  [Study Parts] [Stop] [Close]        │
 *  └──────────────────────────────────────┘
 *
 * Start pays an RS_ project's supply cost from the bench pool (player in
 * reach + bench storage) and puts the bench on it; a paid project that
 * was stopped shows Resume. Study Parts teaches the colony every needed
 * reference part the pool holds (parts are kept). Family points from
 * crafting, harvesting and remnants still flow in passively.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRResearchWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRResearchWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(AQRCraftingBench* InBench);

	// Called by a row button.
	void HandleProjectClicked(FName NodeId);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& InGeometry, float DeltaTime) override;

private:
	UPROPERTY() TObjectPtr<AQRCraftingBench> Bench = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   ProjectText = nullptr;
	UPROPERTY() TObjectPtr<UProgressBar> ProjectBar = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock>   ListTitle = nullptr;
	UPROPERTY() TObjectPtr<UScrollBox>   NodeList = nullptr;
	UPROPERTY() TObjectPtr<UButton>      StudyButton = nullptr;
	UPROPERTY() TObjectPtr<UButton>      StopButton = nullptr;
	UPROPERTY() TObjectPtr<UButton>      CloseButton = nullptr;

	TArray<FQRResearchRowRefs> RowRefs;
	FString ListSignature;
	bool bListDirty = true;
	float RefreshAccum = 0.0f;

	UQRResearchComponent* GetResearch() const;
	void RebuildList();
	void RefreshDynamic();
	FString BuildNodeDetail(FName NodeId) const;
	void SetStatus(const FText& Msg, bool bError);

	UFUNCTION() void HandleStudy();
	UFUNCTION() void HandleStop();
	UFUNCTION() void HandleClose();
};

/** Row button: remembers its node and forwards the click. */
UCLASS()
class QUIETRIFTENIGMA_API UQRResearchProjectButton : public UButton
{
	GENERATED_BODY()

public:
	UQRResearchProjectButton();

	UPROPERTY() FName NodeId;
	UPROPERTY() TWeakObjectPtr<UQRResearchWidget> OwnerWidget;

	UFUNCTION() void HandleClicked();
};
