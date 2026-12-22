// The prologue's three small display widgets: objective + prompt, hold-to-skip, text card.
#include "Prologue/QRObjectivePromptWidget.h"
#include "Prologue/QRSkipPromptWidget.h"
#include "Prologue/QRPrologueCardWidget.h"
#include "Prologue/QRPrologueRules.h"
#include "QRFieldUI.h"
#include "Components/ProgressBar.h"
#include "Engine/World.h"

namespace QRPrologueLook
{
	static UBorder* Plate(UWidgetTree* Tree, TObjectPtr<UTextBlock>& OutText, int32 Point, FLinearColor Tint, float Wrap)
	{
		UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(QRFieldUI::Glass);
		Panel->SetPadding(FMargin(14, 7));
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Text, Point, Tint);
		Text->SetAutoWrapText(true);
		USizeBox* Limit = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetMaxDesiredWidth(Wrap);
		Limit->SetContent(Text);
		Panel->SetContent(Limit);
		OutText = Text;
		return Panel;
	}

	static bool Paused(const UUserWidget* Widget)
	{
		const UWorld* World = Widget->GetWorld();
		return World && World->IsPaused();
	}

	static void Place(UCanvasPanel* Canvas, UWidget* Content, FVector2D Anchor, FVector2D Pivot)
	{
		UCanvasPanelSlot* Area = Canvas->AddChildToCanvas(Content);
		Area->SetAnchors(FAnchors(Anchor.X, Anchor.Y, Anchor.X, Anchor.Y));
		Area->SetAlignment(Pivot);
		Area->SetAutoSize(true);
	}
}

// ── Objective and prompt ─────────────────────────────────────────

TSharedRef<SWidget> UQRObjectivePromptWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		ObjectivePanel = QRPrologueLook::Plate(WidgetTree, ObjectiveText, 14, QRFieldUI::Dawn, 420.f);
		QRPrologueLook::Place(Canvas, QRFieldUI::Scaled(WidgetTree, ObjectivePanel), FVector2D(.03, .05), FVector2D(0., 0.));
		PromptPanel = QRPrologueLook::Plate(WidgetTree, PromptText, 16, QRFieldUI::Paper, 760.f);
		PromptText->SetJustification(ETextJustify::Center);
		QRPrologueLook::Place(Canvas, QRFieldUI::Scaled(WidgetTree, PromptPanel), FVector2D(.5, .70), FVector2D(.5, 1.));
		SetVisibility(ESlateVisibility::HitTestInvisible);
		Render();
	}
	return Super::RebuildWidget();
}

void UQRObjectivePromptWidget::SetObjective(const FText& Text)
{
	ObjectiveCopy = Text;
	Render();
}

void UQRObjectivePromptWidget::ShowPrompt(const FText& Text, float Seconds)
{
	PromptCopy = Text;
	bPromptTimed = Seconds > 0.f;
	PromptLeft = Seconds;
	Render();
}

void UQRObjectivePromptWidget::ClearPrompt()
{
	PromptCopy = FText::GetEmpty();
	bPromptTimed = false;
	Render();
}

void UQRObjectivePromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Widgets tick under the pause menu; the scene they belong to does not.
	if (!bPromptTimed || QRPrologueLook::Paused(this)) return;
	PromptLeft -= InDeltaTime;
	if (PromptLeft <= 0.f) ClearPrompt();
}

void UQRObjectivePromptWidget::Render()
{
	if (!ObjectiveText || !PromptText || !ObjectivePanel || !PromptPanel) return;
	ObjectiveText->SetText(ObjectiveCopy);
	PromptText->SetText(PromptCopy);
	ObjectivePanel->SetVisibility(ObjectiveCopy.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	PromptPanel->SetVisibility(PromptCopy.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

// ── Hold to skip ─────────────────────────────────────────────────

TSharedRef<SWidget> UQRSkipPromptWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(QRFieldUI::Glass);
		Panel->SetPadding(FMargin(12, 7));
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		Label = QRFieldUI::Line(WidgetTree, Column, FString(), 13, QRFieldUI::Paper, 0, 5);
		USizeBox* Track = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Track->SetHeightOverride(5.f);
		Track->SetMinDesiredWidth(170.f);
		Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		Bar->SetFillColorAndOpacity(QRFieldUI::Ice);
		Track->SetContent(Bar);
		Column->AddChildToVerticalBox(Track);
		QRPrologueLook::Place(Canvas, QRFieldUI::Scaled(WidgetTree, Panel), FVector2D(.965, .93), FVector2D(1., 1.));
		SetVisibility(ESlateVisibility::Collapsed);
		Label->SetText(Copy);
		Bar->SetPercent(Fraction);
	}
	return Super::RebuildWidget();
}

void UQRSkipPromptWidget::ShowHold(const FText& Text, float Fraction01)
{
	Copy = Text;
	Fraction = FMath::Clamp(Fraction01, 0.f, 1.f);
	if (Label) Label->SetText(Copy);
	if (Bar) Bar->SetPercent(Fraction);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UQRSkipPromptWidget::HideHold()
{
	Fraction = 0.f;
	SetVisibility(ESlateVisibility::Collapsed);
}

// ── Text card ────────────────────────────────────────────────────

TSharedRef<SWidget> UQRPrologueCardWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		Backing = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Backing->SetBrushColor(FLinearColor::Black);
		UCanvasPanelSlot* Fill = Canvas->AddChildToCanvas(Backing);
		Fill->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Fill->SetOffsets(FMargin(0));
		CardText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CardText->SetAutoWrapText(true);
		CardText->SetJustification(ETextJustify::Center);
		USizeBox* Limit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetMaxDesiredWidth(900.f);
		Limit->SetContent(CardText);
		QRPrologueLook::Place(Canvas, QRFieldUI::Scaled(WidgetTree, Limit), FVector2D(.5, .5), FVector2D(.5, .5));
		SetVisibility(ESlateVisibility::Collapsed);
	}
	return Super::RebuildWidget();
}

void UQRPrologueCardWidget::ShowCard(const FText& Text, float Seconds, EQRCardStyle Style)
{
	FullCopy = Text.ToString();
	CardStyle = Style;
	Duration = FMath::Max(Seconds, 0.5f);
	Elapsed = 0.f;
	ShownChars = -1;
	bShowing = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Render();
}

void UQRPrologueCardWidget::HideCard()
{
	bShowing = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UQRPrologueCardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShowing || QRPrologueLook::Paused(this)) return;
	Elapsed += InDeltaTime;
	if (Elapsed >= Duration) { HideCard(); return; }
	Render();
}

void UQRPrologueCardWidget::Render()
{
	if (!CardText || !Backing) return;
	const bool bLog = CardStyle == EQRCardStyle::ShipLog;
	Backing->SetVisibility(bLog ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bLog)
	{
		// Written out over the first 40% of its time, then held; the last half second fades.
		const float Rate = static_cast<float>(FullCopy.Len()) / FMath::Max(Duration * .4f, .1f);
		const int32 Chars = QRPrologueRules::TypewriterChars(Elapsed, FullCopy.Len(), Rate);
		if (Chars != ShownChars)
		{
			ShownChars = Chars;
			QRFieldUI::Type(CardText, 17, QRFieldUI::Paper, 60);
			CardText->SetText(FText::FromString(FullCopy.Left(Chars)));
		}
		SetRenderOpacity(FMath::Clamp((Duration - Elapsed) / .5f, 0.f, 1.f));
	}
	else
	{
		if (ShownChars != FullCopy.Len())
		{
			ShownChars = FullCopy.Len();
			QRFieldUI::Type(CardText, 44, QRFieldUI::Paper, 420);
			CardText->SetText(FText::FromString(FullCopy));
		}
		SetRenderOpacity(QRPrologueRules::CardAlpha(Elapsed, Duration, 1.6f, 1.6f));
	}
}
