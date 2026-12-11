#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/**
 * Pure-Slate twin of UQRLoadingScreenWidget for the MoviePlayer screen that
 * standalone / packaged builds show during the synchronous LoadMap
 * (LOADING_SCREEN_DESIGN.md §8). It runs on the movie thread, so it holds
 * no UObjects: sky strips, Jupiter disc, title, stage line, a throbber and
 * one tip, all built from plain brushes and texts captured at construction.
 * Never used in PIE / editor.
 */
class SQRMoviePlayerLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQRMoviePlayerLoadingScreen) {}
		SLATE_ARGUMENT(FText, StageText)
		SLATE_ARGUMENT(FText, ReasonText)
		SLATE_ARGUMENT(FText, TipText)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	// Owned here; every child border points at one of these.
	FSlateBrush SolidBrush;
	FSlateBrush RoundBrush;
};
