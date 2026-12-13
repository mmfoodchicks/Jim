#include "QRMainMenuWidget.h"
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

		// Full-screen dark gradient background placeholder.
		UBorder* BG = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		BG->SetBrushColor(FLinearColor(0.03f, 0.04f, 0.06f, 1.0f));
		UCanvasPanelSlot* BGSlot = Canvas->AddChildToCanvas(BG);
		if (BGSlot)
		{
			BGSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			BGSlot->SetOffsets(FMargin(0));
		}

		// Centered title + button column.
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* ColSlot = Canvas->AddChildToCanvas(Column);
		if (ColSlot)
		{
			ColSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			ColSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			ColSlot->SetAutoSize(true);
		}

		UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Title->SetText(FText::FromString(TEXT("QUIET RIFT")));
		Title->SetJustification(ETextJustify::Center);
		Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.90f, 0.95f, 1.0f)));
		{
			FSlateFontInfo Font = Title->GetFont();
			Font.Size = 60;
			Title->SetFont(Font);
		}
		UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Title);
		if (TitleSlot) TitleSlot->SetHorizontalAlignment(HAlign_Center);

		UTextBlock* Subtitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Subtitle->SetText(FText::FromString(TEXT("ENIGMA")));
		Subtitle->SetJustification(ETextJustify::Center);
		Subtitle->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.65f, 0.75f, 1.0f)));
		{
			FSlateFontInfo Font = Subtitle->GetFont();
			Font.Size = 22;
			Subtitle->SetFont(Font);
		}
		UVerticalBoxSlot* SubSlot = Column->AddChildToVerticalBox(Subtitle);
		if (SubSlot)
		{
			SubSlot->SetHorizontalAlignment(HAlign_Center);
			SubSlot->SetPadding(FMargin(0, 0, 0, 60));
		}

		NewGameButton     = MakeMenuButton(Column, TEXT("New Survival Game"), &NewGameLabel);
		NewCreativeButton = MakeMenuButton(Column, TEXT("New Creative Game"), &NewCreativeLabel);
		ContinueButton    = MakeMenuButton(Column, TEXT("Continue"));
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

		// Disable Continue if no save exists. We check the default UE
		// save layer directly via UGameplayStatics to avoid spinning up
		// the QR save system actor just to ask.
		const bool bHasSave = UGameplayStatics::DoesSaveGameExist(AutosaveSlotName, 0);
		if (ContinueButton)
		{
			ContinueButton->SetIsEnabled(bHasSave);
		}
	}
	return Super::RebuildWidget();
}

UButton* UQRMainMenuWidget::MakeMenuButton(UVerticalBox* Parent, const FString& Label, TObjectPtr<UTextBlock>* OutLabel)
{
	if (!Parent || !WidgetTree) return nullptr;

	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	UTextBlock* TB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TB->SetText(FText::FromString(Label));
	TB->SetJustification(ETextJustify::Center);
	TB->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	{
		FSlateFontInfo Font = TB->GetFont();
		Font.Size = 18;
		TB->SetFont(Font);
	}
	Btn->AddChild(TB);
	if (OutLabel) *OutLabel = TB;

	UVerticalBoxSlot* BtnSlot = Parent->AddChildToVerticalBox(Btn);
	if (BtnSlot)
	{
		BtnSlot->SetHorizontalAlignment(HAlign_Fill);
		BtnSlot->SetPadding(FMargin(0, 6));
	}
	return Btn;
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
