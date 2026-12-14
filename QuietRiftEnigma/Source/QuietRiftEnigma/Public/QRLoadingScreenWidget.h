#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRLoadingScreenTypes.h"
#include "QRLoadingScreenWidget.generated.h"

class SQRMoviePlayerLoadingScreen;

// Game-instance UMG host for the same orbital composition used during
// synchronous map travel. No player, world or input focus is required.
UCLASS()
class QUIETRIFTENIGMA_API UQRLoadingScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRLoadingScreenWidget(const FObjectInitializer& OI);

	// Bar + percent, 0..1. The subsystem already keeps it forward-only.
	void SetProgress(float Fraction01);

	// Reuse the same horizon on the main menu without progress or an input blocker.
	void UseSceneryOnly() { bSceneryOnly = true; }

	void SetStageText(const FText& InText);

	// Small sub-line under the stage; empty collapses it.
	void SetDetailText(const FText& InText);

	// Small letter-spaced mode line ("NEW SURVIVAL GAME").
	void SetReasonText(const FText& InText);

	// Cross-fades to Tip (or swaps at once when bInstant).
	void ShowTip(const FText& Tip, bool bInstant);

	// Reveal: the whole screen ignores the mouse while it fades.
	void SetFading(bool bFading);

	void SetScreenOpacity(float Alpha);

	// Tip cross-fade; called by the subsystem's ticker every frame.
	void AdvanceVisuals(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	bool bSceneryOnly = false;
	TSharedPtr<SQRMoviePlayerLoadingScreen> Screen;
	FText PendingTip;
	float TipAlpha = 1.0f;
	bool  bTipFadingOut = false;
	bool  bTipFadingIn = false;
};

namespace QRLoadingLook
{
	FText ReasonLine(EQRLoadReason Reason);
	FText TravelLabel(EQRLoadReason Reason);
	FText DefaultStageLabel(FName StageId);

	// Field-note tips, grounded in GAME_OVERVIEW.md, the CLAUDE.md world
	// canon and PLANET_MATERIALS_SCIENCE.md.
	int32 NumTips();
	FText GetTip(int32 Index);
}
