#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QRLoadingScreenTypes.h"
#include "QRLoadingScreenWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UCanvasPanelSlot;
class UTextBlock;
class UVerticalBox;

/**
 * Full-screen loading screen (LOADING_SCREEN_DESIGN.md §11). Programmatic
 * UMG, no WBP and no new assets: the moon's dim Rayleigh-blue sky as
 * stacked strips, Jupiter as a small cream-tan banded disc about four
 * degrees wide low over a basalt horizon, the title, a stage line, a thin
 * forward-only bar with a percent, an optional detail line and a rotating
 * field-note tip.
 *
 * Owned and driven by UQRLoadingScreenSubsystem (outer = game instance,
 * added to the game viewport with AddViewportWidgetContent), which pushes
 * every value from its core ticker. The widget has no game logic and no
 * tick of its own, so it keeps working across map travel and while the
 * world is paused. A designer subclass with its own tree is allowed: every
 * setter null-checks the parts it drives.
 */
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

	// Small sub-line under the bar; empty collapses it.
	void SetDetailText(const FText& InText);

	// Small letter-spaced line under the title ("NEW SURVIVAL GAME").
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

private:
	bool bSceneryOnly = false;
	void BuildTree();
	UBorder*    MakeSolid(const FLinearColor& Color);
	UBorder*    MakeRound(const FLinearColor& Color);
	UTextBlock* MakeText(const FText& Text, int32 Size, const FLinearColor& Color, int32 LetterSpacing);
	void AddCircle(UCanvasPanel* Canvas, float Diameter, const FLinearColor& Color);
	void AddJupiter(UCanvasPanel* Canvas);
	void AddRidge(UCanvasPanel* Canvas, float AnchorMinX, float AnchorMaxX, float CenterY,
		float HalfHeight, float OverhangLeft, float OverhangRight, const FLinearColor& Color);

	UPROPERTY()
	TObjectPtr<UTextBlock> StageText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> PercentText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> ReasonText = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> TipText = nullptr;

	// Fill of the bar: its canvas slot's right anchor IS the progress.
	UPROPERTY()
	TObjectPtr<UCanvasPanelSlot> BarFillSlot = nullptr;

	// Transparent top layer: eats clicks, hides the cursor while loading.
	UPROPERTY()
	TObjectPtr<UBorder> InputBlocker = nullptr;

	FText PendingTip;
	float TipAlpha = 1.0f;
	bool  bTipFadingOut = false;
	bool  bTipFadingIn = false;
	int32 LastPercent = -1;
	float LastBarFraction = -1.0f;
};

/**
 * Look + copy shared by the UMG screen and the pure-Slate MoviePlayer twin
 * (SQRMoviePlayerLoadingScreen), so both read the same. Colours are the
 * design-doc sRGB values; layout numbers are slate units at 1080p (the UMG
 * DPI curve scales them with the screen height).
 *
 * Canon (CLAUDE.md world canon): breathable N2/O2 air gives an Earth-like
 * blue sky, dimmer at ~1/27 sunlight; Jupiter is ~4 degrees wide (8x our
 * Moon), cream-tan and banded; the ground is dark basalt.
 */
namespace QRLoadingLook
{
	inline constexpr int32 SkyStripCount    = 22;     // gradient steps of the sky
	inline constexpr float HorizonFraction  = 0.76f;  // sky share of the screen height
	inline constexpr float JupiterDiameter  = 74.0f;  // ~4 deg of a ~59 deg vertical view at 1080p
	inline constexpr float JupiterLimbWidth = 3.0f;   // darker rim (limb darkening)
	inline constexpr float JupiterAnchorX   = 0.70f;
	inline constexpr float JupiterAnchorY   = 0.60f;

	// One cloud band (or the Great Red Spot) on the disc. DyFrac is the
	// band centre from the disc centre in radii (+ = south / down).
	struct FJupiterBand
	{
		float DyFrac;
		float Height;
		float WidthFrac;   // of the disc chord at DyFrac (when FixedWidth is 0)
		float FixedWidth;  // > 0: a short oval instead of a full band
		float XOffsetFrac; // oval centre from the disc centre, in radii
		FLinearColor Color;
	};

	FLinearColor SkyColor(float T01);   // 0 = top of the sky, 1 = horizon haze
	FLinearColor GroundColor();
	FLinearColor RidgeFarColor();
	FLinearColor JupiterColor();
	FLinearColor JupiterLimbColor();
	FLinearColor HaloColor(float Alpha);
	FLinearColor TitleColor();
	FLinearColor TextColor();
	FLinearColor DimTextColor();
	FLinearColor TipColor();
	FLinearColor TrackColor();
	FLinearColor FillColor();

	const TArray<FJupiterBand>& JupiterBands();

	// Top-left, width and height of Band inside the JupiterDiameter box,
	// trimmed to the disc's chord at that height.
	void BandRect(const FJupiterBand& Band, float& OutX, float& OutY, float& OutW, float& OutH);

	FText TitleText();
	FText ReasonLine(EQRLoadReason Reason);
	FText TravelLabel(EQRLoadReason Reason);
	FText DefaultStageLabel(FName StageId);

	// Field-note tips, grounded in GAME_OVERVIEW.md, the CLAUDE.md world
	// canon and PLANET_MATERIALS_SCIENCE.md.
	int32 NumTips();
	FText GetTip(int32 Index);
}
