#include "QRLoadingScreenWidget.h"
#include "Blueprint/WidgetTree.h"
#include "SQRMoviePlayerLoadingScreen.h"

#define LOCTEXT_NAMESPACE "QRLoading"

namespace QRLoadingLook
{
	FText ReasonLine(EQRLoadReason Reason)
	{
		switch (Reason)
		{
		case EQRLoadReason::NewSurvival: return LOCTEXT("ReasonSurvival", "NEW SURVIVAL GAME");
		case EQRLoadReason::NewCreative: return LOCTEXT("ReasonCreative", "NEW CREATIVE GAME");
		case EQRLoadReason::ReturnToMenu: return LOCTEXT("ReasonReturn", "MAIN MENU");
		case EQRLoadReason::Continue:    return LOCTEXT("ReasonContinue", "CONTINUING");
		case EQRLoadReason::JoinGame:    return LOCTEXT("ReasonJoin", "JOINING GAME");
		default:                         return FText::GetEmpty();
		}
	}

	FText TravelLabel(EQRLoadReason Reason)
	{
		return Reason == EQRLoadReason::ReturnToMenu
			? LOCTEXT("TravelMenu", "Returning to the menu...")
			: LOCTEXT("TravelGame", "Charting the moon...");
	}

	FText DefaultStageLabel(FName StageId)
	{
		if (StageId == FName(QRLoadStage::Travel) || StageId == FName(QRLoadStage::Prepare))
			return LOCTEXT("StagePrepare", "Charting the moon...");
		if (StageId == FName(QRLoadStage::WorldGen))  return LOCTEXT("StageWorldGen", "Seeding biomes...");
		if (StageId == FName(QRLoadStage::Landmarks)) return LOCTEXT("StageLandmarks", "Placing landmarks...");
		if (StageId == FName(QRLoadStage::Wildlife))  return LOCTEXT("StageWildlife", "Waking the wildlife...");
		if (StageId == FName(QRLoadStage::Colony))    return LOCTEXT("StageColony", "Raising the colony...");
		if (StageId == FName(QRLoadStage::Flora))     return LOCTEXT("StageFlora", "Growing flora and ore...");
		if (StageId == FName(QRLoadStage::Paths))     return LOCTEXT("StagePaths", "Building paths...");
		if (StageId == FName(QRLoadStage::Light))     return LOCTEXT("StageLight", "Settling the light...");
		return LOCTEXT("StageGeneric", "Loading...");
	}

	static const TArray<FText>& Tips()
	{
		// Every line is checked against the canon docs; nothing here may
		// contradict CLAUDE.md's world canon (blue sky, breathable air).
		static const TArray<FText> List = {
			LOCTEXT("Tip01", "From here, Jupiter looks eight times as wide as Earth's Moon."),
			LOCTEXT("Tip02", "The air is breathable. Watch your O2 in caves, underwater and in hazard zones."),
			LOCTEXT("Tip03", "This moon gets just one twenty-seventh of Earth's sunlight."),
			LOCTEXT("Tip04", "On clear nights, Jupiter casts 500 times as much light as a full Moon on Earth."),
			LOCTEXT("Tip05", "Look closely at a leaf. Crystal veins carry light through the tissue."),
			LOCTEXT("Tip06", "Local creatures build shells and other hard parts from silica."),
			LOCTEXT("Tip07", "Toxic and edible Rustcaps look alike. Study them before eating."),
			LOCTEXT("Tip08", "Without a depot, miners leave the ore where they dig."),
			LOCTEXT("Tip09", "Colonists eat from the depots every day. Keep food in reserve."),
			LOCTEXT("Tip10", "High morale helps colonists stand their ground during a raid."),
			LOCTEXT("Tip11", "Remnant structures still draw power. Some respond when you approach."),
			LOCTEXT("Tip12", "Changing colony leaders costs stability."),
			LOCTEXT("Tip13", "Boil wild water or use a purification pellet in your canteen."),
			LOCTEXT("Tip14", "Wildlife grows more aggressive after dark. Stay close to camp."),
			LOCTEXT("Tip15", "Taking satellite outposts slows Concordat raids."),
			LOCTEXT("Tip16", "Seventeen probes came before the Meridian's Threshold. None came back."),
		};
		return List;
	}

	int32 NumTips()
	{
		return Tips().Num();
	}

	FText GetTip(int32 Index)
	{
		const TArray<FText>& List = Tips();
		if (List.Num() == 0) return FText::GetEmpty();
		const int32 Wrapped = ((Index % List.Num()) + List.Num()) % List.Num();
		return List[Wrapped];
	}
}

// ─────────────────────────────────────────────────────────────────────
// Widget
// ─────────────────────────────────────────────────────────────────────
UQRLoadingScreenWidget::UQRLoadingScreenWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	// Not focusable (the UUserWidget default): it never takes keyboard
	// focus, so menus / game input stay where they are under it.
}

TSharedRef<SWidget> UQRLoadingScreenWidget::RebuildWidget()
{
	// Keep a designer-authored widget tree if present.
	if (WidgetTree && WidgetTree->RootWidget) return Super::RebuildWidget();
	Screen = SNew(SQRMoviePlayerLoadingScreen).SceneryOnly(bSceneryOnly);
	return Screen.ToSharedRef();
}

void UQRLoadingScreenWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Screen.Reset();
}

void UQRLoadingScreenWidget::SetProgress(float Value)
{
	if (Screen) Screen->SetProgress(Value);
}

void UQRLoadingScreenWidget::SetStageText(const FText& Value)
{
	if (Screen) Screen->SetStage(Value);
}

void UQRLoadingScreenWidget::SetDetailText(const FText& Value)
{
	if (Screen) Screen->SetDetail(Value);
}

void UQRLoadingScreenWidget::SetReasonText(const FText& Value)
{
	if (Screen) Screen->SetReason(Value);
}

void UQRLoadingScreenWidget::ShowTip(const FText& Tip, bool bInstant)
{
	if (!Screen) return;
	if (bInstant)
	{
		Screen->SetTip(Tip);
		TipAlpha = 1.0f;
		bTipFadingOut = false;
		bTipFadingIn = false;
		Screen->SetTipAlpha(1.0f);
		return;
	}
	PendingTip = Tip;
	bTipFadingOut = true;
	bTipFadingIn = false;
}

void UQRLoadingScreenWidget::SetFading(bool bFading)
{
	// SelfHitTestInvisible keeps the blocker child hit-testable while
	// loading; HitTestInvisible turns the whole tree off during the fade.
	SetVisibility(bFading ? ESlateVisibility::HitTestInvisible : ESlateVisibility::SelfHitTestInvisible);
}

void UQRLoadingScreenWidget::SetScreenOpacity(float Alpha)
{
	SetRenderOpacity(FMath::Clamp(Alpha, 0.0f, 1.0f));
}

void UQRLoadingScreenWidget::AdvanceVisuals(float DeltaSeconds)
{
	if (!Screen || (!bTipFadingOut && !bTipFadingIn)) return;

	constexpr float HalfFadeSeconds = 0.45f;
	const float Step = FMath::Max(0.0f, DeltaSeconds) / HalfFadeSeconds;
	if (bTipFadingOut)
	{
		TipAlpha -= Step;
		if (TipAlpha <= 0.0f)
		{
			TipAlpha = 0.0f;
			Screen->SetTip(PendingTip);
			bTipFadingOut = false;
			bTipFadingIn = true;
		}
	}
	else
	{
		TipAlpha += Step;
		if (TipAlpha >= 1.0f)
		{
			TipAlpha = 1.0f;
			bTipFadingIn = false;
		}
	}
	Screen->SetTipAlpha(TipAlpha);
}

#undef LOCTEXT_NAMESPACE
