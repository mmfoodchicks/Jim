#include "QRDeathScreenWidget.h"
#include "QRFieldUI.h"
#include "QRFieldPanels.h"
#include "Components/ProgressBar.h"
#include "Engine/World.h"

UQRDeathScreenWidget::UQRDeathScreenWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

TSharedRef<SWidget> UQRDeathScreenWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		FadeBorder = QRFieldUI::Shade(WidgetTree,Canvas);
		FadeBorder->SetBrushColor(QRFieldUI::Ink);
		Canvas->SetRenderOpacity(0);
		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,560,240,HAlign_Center,20,true);
		Panel->SetVerticalAlignment(VAlign_Center);
		auto* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Body);
		QRFieldUI::Line(WidgetTree,Body,TEXT("VITAL SIGNAL LOST"),13,QRFieldUI::Alert,250,10)
			->SetJustification(ETextJustify::Center);
		QRFieldUI::Line(WidgetTree,Body,TEXT("You died"),44,QRFieldUI::Paper,35,22)
			->SetJustification(ETextJustify::Center);
		auto* Strip = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Strip->SetHeightOverride(5);
		RecoveryBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		RecoveryBar->SetFillColorAndOpacity(QRFieldUI::Dawn);
		Strip->SetContent(RecoveryBar);
		Body->AddChildToVerticalBox(Strip)->SetPadding(FMargin(78,0,78,17));
		CountdownText = QRFieldUI::Line(WidgetTree,Body,TEXT("Respawning…"),16,QRFieldUI::Soft);
		CountdownText->SetJustification(ETextJustify::Center);
	}
	return Super::RebuildWidget();
}

void UQRDeathScreenWidget::StartCountdown(float RespawnSeconds)
{
	Duration = FMath::Max(0.f,RespawnSeconds);
	StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
	LastSeconds = -1;
}

void UQRDeathScreenWidget::NativeTick(const FGeometry& InGeometry, float DeltaTime)
{
	Super::NativeTick(InGeometry,DeltaTime);
	if (!FadeBorder || !GetWorld()) return;
	// Pause and time dilation affect GameMode's respawn timer too.
	const auto Step = QRFieldPanels::Countdown(Duration,GetWorld()->GetTimeSeconds()-StartTime);
	WidgetTree->RootWidget->SetRenderOpacity(Step.Fade);
	if (RecoveryBar) RecoveryBar->SetPercent(Step.Progress);
	if (CountdownText && LastSeconds!=Step.Seconds)
	{
		LastSeconds = Step.Seconds;
		CountdownText->SetText(FText::FromString(LastSeconds>0
			? FString::Printf(TEXT("Respawning in %d s"),LastSeconds) : FString(TEXT("Respawning…"))));
	}
}
