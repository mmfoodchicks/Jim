#include "Prologue/QRSubtitleWidget.h"
#include "QRFieldUI.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "QRSubtitles"

namespace QRSubtitleLook
{
	static constexpr int32 BasePoint = 18;
	static constexpr float WrapWidth = 980.f;

	static UBorder* Row(UWidgetTree* Tree, UVerticalBox* Column, TObjectPtr<UTextBlock>& OutText)
	{
		UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, .62f));
		Panel->SetPadding(FMargin(14, 5));
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Text, BasePoint, FLinearColor::White);
		Text->SetAutoWrapText(true);
		Text->SetJustification(ETextJustify::Center);
		// Wrapping needs a width to wrap to: the size box gives the longest line allowed.
		USizeBox* Limit = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetMaxDesiredWidth(WrapWidth);
		Limit->SetContent(Text);
		Panel->SetContent(Limit);
		UVerticalBoxSlot* Placed = Column->AddChildToVerticalBox(Panel);
		Placed->SetHorizontalAlignment(HAlign_Center);
		Placed->SetPadding(FMargin(0, 2));
		OutText = Text;
		return Panel;
	}
}

TSharedRef<SWidget> UQRSubtitleWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UpperPanel = QRSubtitleLook::Row(WidgetTree, Column, UpperText);
		LowerPanel = QRSubtitleLook::Row(WidgetTree, Column, LowerText);
		// The band between the hotbar and the middle of the screen; lines grow upward from its foot.
		UCanvasPanelSlot* Area = Canvas->AddChildToCanvas(QRFieldUI::Scaled(WidgetTree, Column));
		Area->SetAnchors(FAnchors(.5f, .84f, .5f, .84f));
		Area->SetAlignment(FVector2D(.5f, 1.f));
		Area->SetAutoSize(true);
		SetVisibility(ESlateVisibility::HitTestInvisible);
		Render();
	}
	return Super::RebuildWidget();
}

void UQRSubtitleWidget::ShowLine(const FText& SpeakerName, const FText& Line, float Seconds)
{
	if (Line.IsEmpty()) return;
	const int32 Row = Lines.Push(ClockSeconds, FMath::Max(Seconds, 0.5f));
	RowName[Row] = SpeakerName;
	RowLine[Row] = Line;
	Render();
}

void UQRSubtitleWidget::ClearLines()
{
	Lines.Clear();
	Render();
}

void UQRSubtitleWidget::SetTextScale(float NewScale)
{
	TextScale = FMath::Clamp(NewScale, .8f, 1.6f);
	Render();
}

void UQRSubtitleWidget::SetShowSpeakerNames(bool bShow)
{
	bSpeakerNames = bShow;
	Render();
}

void UQRSubtitleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// The voice stops with the pause menu, so its line must wait too.
	const UWorld* World = GetWorld();
	if (World && World->IsPaused()) return;
	ClockSeconds += InDeltaTime;
	if (Lines.Tick(ClockSeconds)) Render();
}

FText UQRSubtitleWidget::Compose(int32 Row) const
{
	if (!bSpeakerNames || RowName[Row].IsEmpty()) return RowLine[Row];
	return FText::Format(LOCTEXT("NamedLine", "{0}: {1}"), RowName[Row].ToUpper(), RowLine[Row]);
}

void UQRSubtitleWidget::Render()
{
	if (!UpperText || !LowerText || !UpperPanel || !LowerPanel) return;
	const int32 Point = FMath::RoundToInt(QRSubtitleLook::BasePoint * TextScale);
	QRFieldUI::Type(UpperText, Point, FLinearColor::White);
	QRFieldUI::Type(LowerText, Point, FLinearColor::White);

	const bool bFirst = Lines.Id[0] != 0;
	const bool bSecond = Lines.Id[1] != 0;
	if (bFirst && bSecond)
	{
		const int32 Older = Lines.TopRow();
		UpperText->SetText(Compose(Older));
		LowerText->SetText(Compose(1 - Older));
	}
	else if (bFirst || bSecond)
	{
		LowerText->SetText(Compose(bFirst ? 0 : 1));
	}
	UpperPanel->SetVisibility(bFirst && bSecond ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	LowerPanel->SetVisibility(bFirst || bSecond ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

#undef LOCTEXT_NAMESPACE
