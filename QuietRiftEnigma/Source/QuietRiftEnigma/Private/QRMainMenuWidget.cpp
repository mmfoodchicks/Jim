#include "QRMainMenuWidget.h"
#include "QRFieldUI.h"
#include "QRLoadingScreenWidget.h"
#include "QRSaveGameSystem.h"
#include "QRSettingsWidget.h"
#include "QRUISound.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "QRBootLog.h"
#include "QRLoadingScreenSubsystem.h"

UQRMainMenuWidget::UQRMainMenuWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	// QRMainMenuGameMode sets InputModeUIOnly with this widget as the focus
	// target; without bIsFocusable=true SetWidgetToFocus silently fails and
	// no buttons receive input. Setting it here is cheaper than overriding
	// SupportsKeyboardFocus.
	bIsFocusable = true;
}

TSharedRef<SWidget> UQRMainMenuWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		auto* Sky = WidgetTree->ConstructWidget<UQRLoadingScreenWidget>(UQRLoadingScreenWidget::StaticClass());
		Sky->UseSceneryOnly();
		Sky->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* Background = Canvas->AddChildToCanvas(Sky);
		Background->SetAnchors(FAnchors(0,0,1,1));
		Background->SetOffsets(FMargin(0));

		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,436,530,HAlign_Left,30);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		QRFieldUI::ScrollColumn(WidgetTree,Panel,Column);
		const bool bHasSave = UGameplayStatics::DoesSaveGameExist(AutosaveSlotName, 0);
		QRFieldUI::Line(WidgetTree,Column,TEXT("MERIDIAN   /   JOVIAN ORBIT"),10,QRFieldUI::Ice,170,14);
		QRFieldUI::Line(WidgetTree,Column,TEXT("QUIET RIFT"),38,QRFieldUI::Paper,75);
		QRFieldUI::Line(WidgetTree,Column,TEXT("ENIGMA"),17,QRFieldUI::Dawn,440,26);
		ContinueButton = MakeMenuButton(Column, TEXT("Continue"));
		NewGameButton     = MakeMenuButton(Column, TEXT("New Survival Game"), &NewGameLabel);
		NewCreativeButton = MakeMenuButton(Column, TEXT("New Creative Game"), &NewCreativeLabel);
		SettingsButton = MakeMenuButton(Column, TEXT("Settings"));
		QuitButton     = MakeMenuButton(Column, TEXT("Quit"));

		TravelError = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TravelError->SetJustification(ETextJustify::Center);
		TravelError->SetVisibility(ESlateVisibility::Collapsed);
		Column->AddChildToVerticalBox(TravelError);

		if (NewGameButton)  NewGameButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleNewGame);
		if (NewCreativeButton) NewCreativeButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleNewCreativeGame);
		if (ContinueButton) ContinueButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleContinue);
		if (SettingsButton) SettingsButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleSettings);
		if (QuitButton)     QuitButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleQuit);

		ContinueButton->SetIsEnabled(bHasSave);
		QRFieldUI::Style(bHasSave ? ContinueButton.Get() : NewGameButton.Get(),QRFieldUI::Action,18,10);
		QRFieldUI::Type(TravelError,12,QRFieldUI::Dawn);
		TravelError->SetAutoWrapText(true);
		QRFieldUI::Line(WidgetTree,Column,bHasSave ? TEXT("QuickSave available") : TEXT("No saved expedition"),11,QRFieldUI::Soft);
	}
	return Super::RebuildWidget();
}

UButton* UQRMainMenuWidget::MakeMenuButton(UVerticalBox* Parent, const FString& Label, TObjectPtr<UTextBlock>* OutLabel)
{
	return QRFieldUI::MenuAction(WidgetTree,Parent,Label,OutLabel);
}

bool UQRMainMenuWidget::ConfirmOverwrite(UButton* Button, UTextBlock* Label)
{
	// Nothing to lose: go straight ahead.
	if (!UGameplayStatics::DoesSaveGameExist(AutosaveSlotName, 0)) return true;

	const double Now = FPlatformTime::Seconds();
	if (ArmedButton.Get() == Button && Now - ArmedAtSeconds <= ConfirmWindowSeconds)
	{
		Disarm();
		return true;
	}

	// First click (or the window ran out): arm this button.
	Disarm();
	ArmedButton    = Button;
	ArmedLabel     = Label;
	ArmedAtSeconds = Now;
	if (Label)
	{
		ArmedOriginalText = Label->GetText();
		QRFieldUI::Style(Button,QRFieldUI::Danger,18,10);
		Label->SetText(FText::FromString(TEXT("Overwrite save? Click again")));
	}
	return false;
}

void UQRMainMenuWidget::Disarm()
{
	if (UTextBlock* L = ArmedLabel.Get())
	{
		L->SetText(ArmedOriginalText);
	}
	if (UButton* B = ArmedButton.Get()) QRFieldUI::Style(B,QRFieldUI::Well,18,10);
	ArmedButton.Reset();
	ArmedLabel.Reset();
	ArmedAtSeconds = 0.0;
}

void UQRMainMenuWidget::HandleNewGame()
{
	if (!ConfirmOverwrite(NewGameButton, NewGameLabel))
	{
		QRUISound::PlayDeny(this);
		return;
	}
	StartNewGame(/*bCreative*/ false);
}

void UQRMainMenuWidget::HandleNewCreativeGame()
{
	if (!ConfirmOverwrite(NewCreativeButton, NewCreativeLabel))
	{
		QRUISound::PlayDeny(this);
		return;
	}
	StartNewGame(/*bCreative*/ true);
}

void UQRMainMenuWidget::StartNewGame(bool bCreative)
{
	if (bTravelQueued) return;
	QRUISound::PlayConfirm(this);
	// Only a completed world's first save should replace the previous slot.
	QueueTravel(bCreative ? TEXT("Mode=Creative?QRStart=New") : TEXT("Mode=Survival?QRStart=New"),
		bCreative ? NewCreativeLabel.Get() : NewGameLabel.Get(),
		bCreative ? EQRLoadReason::NewCreative : EQRLoadReason::NewSurvival);
}

void UQRMainMenuWidget::HandleContinue()
{
	if (bTravelQueued) return;
	Disarm();
	QRUISound::PlayConfirm(this);
	QueueTravel(TEXT("QRStart=Continue"), nullptr, EQRLoadReason::Continue);
}

void UQRMainMenuWidget::QueueTravel(const FString& Options, UTextBlock* Label, EQRLoadReason Reason)
{
	bTravelQueued = true;
	if (TravelError) TravelError->SetVisibility(ESlateVisibility::Collapsed);
	if (GameplayLevelName.IsNone())
	{
		RestoreAfterTravelFailure();
		return;
	}
	if (Label)
	{
		Label->SetText(FText::FromString(TEXT("Loading...")));
	}
	UButton* const Buttons[] = { NewGameButton.Get(), NewCreativeButton.Get(), ContinueButton.Get(),
		SettingsButton.Get(), QuitButton.Get() };
	for (UButton* B : Buttons)
	{
		if (B) B->SetIsEnabled(false);
	}

	const FName Level = GameplayLevelName;

	// Loading screen: full-screen bar from the click on, the map package
	// preloads asynchronously, then OpenLevel. It persists across the
	// travel and AQRGameMode's world build drives it to 100%.
	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		QRBoot::Mark(FString::Printf(TEXT("main menu: travel to '%s' options '%s' (loading screen + async preload)"),
			*Level.ToString(), *Options));
		Loading->TravelToMap(Level.ToString(), Options, Reason,
			FSimpleDelegate::CreateUObject(this, &UQRMainMenuWidget::RestoreAfterTravelFailure));
		if (Loading->IsTravelInProgress())
		{
			return;
		}
		// Refused (no world): fall through to the plain travel.
	}

	QRBoot::Mark(FString::Printf(TEXT("main menu: OpenLevel '%s' options '%s' (next frame)"),
		*Level.ToString(), *Options));

	UWorld* W = GetWorld();
	// A paused world never runs its timers: travel right away instead of
	// leaving the menu stuck on "Loading...".
	if (!W || W->IsPaused())
	{
		UGameplayStatics::OpenLevel(this, Level, /*bAbsolute*/ true, Options);
		return;
	}
	W->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
		[this, Level, Options]()
		{
			UGameplayStatics::OpenLevel(this, Level, /*bAbsolute*/ true, Options);
		}));
}

void UQRMainMenuWidget::RestoreAfterTravelFailure()
{
	if (!bTravelQueued) return;
	bTravelQueued = false;
	Disarm();
	if (NewGameLabel) NewGameLabel->SetText(FText::FromString(TEXT("New Survival Game")));
	if (NewCreativeLabel) NewCreativeLabel->SetText(FText::FromString(TEXT("New Creative Game")));
	for (UButton* Button : { NewGameButton.Get(), NewCreativeButton.Get(), SettingsButton.Get(), QuitButton.Get() })
	{
		if (Button) Button->SetIsEnabled(true);
	}
	if (ContinueButton) ContinueButton->SetIsEnabled(UGameplayStatics::DoesSaveGameExist(AutosaveSlotName, 0));
	if (TravelError)
	{
		TravelError->SetText(FText::FromString(TEXT("Could not open the game map. Try again.")));
		TravelError->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UQRMainMenuWidget::HandleSettings()
{
	Disarm();
	QRUISound::PlayClick(this);
	APlayerController* PC = GetOwningPlayer();
	if (!PC) return;

	UQRSettingsWidget* W = CreateWidget<UQRSettingsWidget>(PC, UQRSettingsWidget::StaticClass());
	if (!W) return;
	W->AddToViewport(/*ZOrder*/ 10);
}

void UQRMainMenuWidget::HandleQuit()
{
	Disarm();
	QRUISound::PlayDeny(this);
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	}
}
