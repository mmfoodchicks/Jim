#include "QRDeathScreenWidget.h"
#include "QRFieldUI.h"
#include "QRFieldPanels.h"
#include "QRCharacter.h"
#include "QRKeys.h"
#include "GameFramework/PlayerController.h"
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
		Heading = QRFieldUI::Line(WidgetTree,Body,TEXT("VITAL SIGNAL LOST"),13,QRFieldUI::Alert,250,10);
		Heading->SetJustification(ETextJustify::Center);
		Title = QRFieldUI::Line(WidgetTree,Body,TEXT("You died"),44,QRFieldUI::Paper,35,22);
		Title->SetJustification(ETextJustify::Center);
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

void UQRDeathScreenWidget::StartCountdown(float RespawnSeconds, bool bFallen)
{
	bDown = bFallen;
	HelperName.Reset();
	GiveUpHeld = 0.f;
	if (Heading) Heading->SetText(FText::FromString(bDown ? TEXT("VITAL SIGNAL WEAK") : TEXT("VITAL SIGNAL LOST")));
	if (Title) Title->SetText(FText::FromString(bDown ? TEXT("You are down") : TEXT("You died")));
	// Down, the world stays in sight: the friend may be on the way.
	if (FadeBorder) FadeBorder->SetRenderOpacity(bDown ? .55f : 1.f);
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
	if (bDown)
	{
		TickDown(DeltaTime,Step.Seconds);
		return;
	}
	if (CountdownText && LastSeconds!=Step.Seconds)
	{
		LastSeconds = Step.Seconds;
		CountdownText->SetText(FText::FromString(LastSeconds>0
			? FString::Printf(TEXT("Respawning in %d s"),LastSeconds) : FString(TEXT("Respawning…"))));
	}
}

void UQRDeathScreenWidget::ShowHelp(const FString& Name, float Seconds, float Left)
{
	if (!bDown) return;
	HelperName = Name;
	Duration = FMath::Max(0.f,Name.IsEmpty() ? Left : Seconds);
	StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.;
	LastSeconds = -1;
}

void UQRDeathScreenWidget::TickDown(float DeltaTime, int32 Seconds)
{
	WidgetTree->RootWidget->SetRenderOpacity(1.f);
	// Read straight off the controller: the pawn's own keys are off by now.
	constexpr float HoldToGiveUp = 1.5f;
	const APlayerController* PC = GetOwningPlayer();
	// Whoever falls in mid jump still has the key down: it must come up first.
	const bool bKeyDown = PC && (PC->IsInputKeyDown(QRKeys::Of(EQRKey::Jump)) || PC->IsInputKeyDown(QRKeys::PadOf(EQRKey::Jump)));
	bKeyCameUp |= PC && !bKeyDown;
	const bool bHeld = bKeyCameUp && bKeyDown && HelperName.IsEmpty();
	const float Before = GiveUpHeld;
	GiveUpHeld = bHeld ? GiveUpHeld+DeltaTime : 0.f;
	if (Before<HoldToGiveUp && GiveUpHeld>=HoldToGiveUp)
	{
		if (AQRCharacter* Body = Cast<AQRCharacter>(GetOwningPlayerPawn())) Body->Server_GiveUp();
	}
	if (!CountdownText || LastSeconds==Seconds) return;
	LastSeconds = Seconds;
	CountdownText->SetText(FText::FromString(HelperName.IsEmpty()
		? FString::Printf(TEXT("A friend has %d:%02d to help you up. Hold %s to give up."),Seconds/60,Seconds%60,*QRKeys::Name(EQRKey::Jump))
		: FString::Printf(TEXT("%s is helping you up: %d s"),*HelperName,Seconds)));
}
