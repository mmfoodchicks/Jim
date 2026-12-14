#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

struct FSlateDynamicImageBrush;
class STextBlock;
struct FSlateBrush;

// Two separate instances of one view. The MoviePlayer gets a snapshot at
// OpenLevel, never a pointer to the game instance, UMG widget or live state.
class SQRMoviePlayerLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQRMoviePlayerLoadingScreen)
		: _Progress(0.f), _MapTravel(false), _SceneryOnly(false) {}
		SLATE_ARGUMENT(FText, StageText)
		SLATE_ARGUMENT(FText, ReasonText)
		SLATE_ARGUMENT(FText, TipText)
		SLATE_ARGUMENT(float, Progress)
		SLATE_ARGUMENT(bool, MapTravel)
		SLATE_ARGUMENT(bool, SceneryOnly)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetProgress(float Value);
	void SetStage(const FText& Value);
	void SetDetail(const FText& Value);
	void SetReason(const FText& Value);
	void SetTip(const FText& Value);
	void SetTipAlpha(float Value);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	TSharedPtr<FSlateDynamicImageBrush> Art;
	TSharedPtr<FSlateDynamicImageBrush> Shade;
	const FSlateBrush* White = nullptr;
	TSharedPtr<STextBlock> Stage, Detail, Percent, Reason, Tip;
	float Fraction = 0;
	int32 LastPercent = -1;
	bool bSceneryOnly = false;
};
