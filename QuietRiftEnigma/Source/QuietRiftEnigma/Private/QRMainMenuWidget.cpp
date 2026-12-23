#include "QRMainMenuWidget.h"
#include "QRDifficultyRules.h"
#include "QRCreatorWidget.h"
#include "QRFieldUI.h"
#include "QRFieldMenu.h"
#include "Components/EditableTextBox.h"
#include "Misc/ConfigCacheIni.h"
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
#include "Prologue/QRPrologueTypes.h"
#include "Misc/PackageName.h"

namespace QRMenuCoop
{
	// Same section the settings screen writes.
	const TCHAR* const Section = TEXT("/Script/QuietRiftEnigma.UserSettings");
}

UQRMainMenuWidget::UQRMainMenuWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	// QRMainMenuGameMode sets InputModeUIOnly with this widget as the focus
	// target; without keyboard focus SetWidgetToFocus silently fails and
	// no buttons receive input. Setting it here is cheaper than overriding
	// SupportsKeyboardFocus.
	SetIsFocusable(true);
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

		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,498,628,HAlign_Left,35,/*bFrameless*/true);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		QRFieldUI::ScrollColumn(WidgetTree,Panel,Column);
		// Whether they can be read is known a moment later (ShowSaves).
		const bool bHasSave = UQRSaveGameSystem::HasAnySave(AutosaveSlotName);
		bCanContinue = bHasSave;
		QRFieldUI::Line(WidgetTree,Column,TEXT("JOVIAN ORBIT    /    2057"),12,QRFieldUI::Ice,170,14);
		auto* Title = QRFieldUI::Line(WidgetTree,Column,TEXT("QUIET RIFT"),42,QRFieldUI::Paper,130);
		Title->SetShadowOffset(FVector2D(0,2));
		Title->SetShadowColorAndOpacity(FLinearColor(.0f,.0f,.0f,.8f));
		QRFieldUI::Line(WidgetTree,Column,TEXT("ENIGMA"),18,QRFieldUI::Dawn,510,16);
		Column->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Ice,2))->SetPadding(FMargin(0,0,0,10));
		SaveLine = QRFieldUI::Line(WidgetTree,Column,bHasSave ? TEXT("EXPEDITION    /    SAVE FOUND") : TEXT("BEGIN AN EXPEDITION"),11,QRFieldUI::Ice,100,4);
		ContinueButton = MakeMenuButton(Column, TEXT("Continue"));
		SavesButton = MakeMenuButton(Column, TEXT("Older saves"));
		SavesButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleSaves);
		auto* SavesBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SavesBox->SetMaxDesiredHeight(300);
		Column->AddChildToVerticalBox(SavesBox)->SetPadding(FMargin(12,0,0,4));
		auto* SavesScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		SavesBox->SetContent(SavesScroll);
		SavesPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		SavesScroll->AddChild(SavesPanel);
		SavesPanel->SetVisibility(ESlateVisibility::Collapsed);
		SavesButton->SetVisibility(ESlateVisibility::Collapsed);   // until there is a list
		NewGameButton     = MakeMenuButton(Column, TEXT("New Survival Game"), &NewGameLabel);
		// The prologue switch belongs to New Survival, so it sits right under it.
		bPrologueInstalled = FPackageName::DoesPackageExist(QRPrologue::ShipMapPackage);
		if (bPrologueInstalled)
		{
			bPlayPrologue = FQRPrologueSettings::GetBool(TEXT("PlayPrologue"), true);
			PrologueButton = MakeMenuButton(Column, TEXT("Play prologue"), &PrologueLabel);
			PrologueButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandlePrologueToggle);
			RefreshPrologueLabel();
		}
		NewCreativeButton = MakeMenuButton(Column, TEXT("New Creative Game"), &NewCreativeLabel);
		UButton* LevelButton = MakeMenuButton(Column, TEXT("Difficulty"), &DifficultyLabel);
		LevelButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleDifficulty);
		if (GConfig) GConfig->GetInt(QRMenuCoop::Section, TEXT("Difficulty"), NewDifficulty, GGameUserSettingsIni);
		RefreshDifficultyLabel();
		// Co-op. The switch applies to the three buttons above.
		HostButton = MakeMenuButton(Column, TEXT("Host co-op: OFF"), &HostLabel);
		JoinButton = MakeMenuButton(Column, TEXT("Join game"));
		JoinPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Column->AddChildToVerticalBox(JoinPanel)->SetPadding(FMargin(12,2,0,4));
		QRFieldUI::Line(WidgetTree,JoinPanel,TEXT("HOST ADDRESS"),11,QRFieldUI::Ice,100,2);
		AddressBox = QRFieldMenu::SearchBox(WidgetTree,JoinPanel,TEXT("192.168.1.20 or 192.168.1.20:7777"));
		QRFieldMenu::Wrap(WidgetTree,JoinPanel,TEXT("YOUR NAME (the host's save keeps your character under it)"),11,QRFieldUI::Ice,2,60);
		NameBox = QRFieldMenu::SearchBox(WidgetTree,JoinPanel,TEXT("Name"));
		ConnectButton    = MakeMenuButton(JoinPanel, TEXT("Connect"), &ConnectLabel);
		CancelJoinButton = MakeMenuButton(JoinPanel, TEXT("Cancel"));
		JoinPanel->SetVisibility(ESlateVisibility::Collapsed);
		if (GConfig)
		{
			FString SavedAddress, SavedName;
			GConfig->GetString(QRMenuCoop::Section, TEXT("JoinAddress"), SavedAddress, GGameUserSettingsIni);
			GConfig->GetString(QRMenuCoop::Section, TEXT("PlayerName"), SavedName, GGameUserSettingsIni);
			GConfig->GetBool(QRMenuCoop::Section, TEXT("HostCoop"), bHostCoop, GGameUserSettingsIni);
			AddressBox->SetText(FText::FromString(SavedAddress));
			NameBox->SetText(FText::FromString(SavedName));
		}
		RefreshHostLabel();
		HostButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleHostToggle);
		JoinButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleJoin);
		ConnectButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleConnect);
		CancelJoinButton->OnClicked.AddDynamic(this, &UQRMainMenuWidget::HandleCancelJoin);
		AddressBox->OnTextCommitted.AddDynamic(this, &UQRMainMenuWidget::HandleAddressCommitted);

		Column->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2))->SetPadding(FMargin(0,9));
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

		ContinueButton->SetIsEnabled(bCanContinue);
		QRFieldUI::MenuStyle(bHasSave ? ContinueButton.Get() : NewGameButton.Get(),QRFieldUI::Action);
		QRFieldUI::Type(TravelError,12,QRFieldUI::Dawn);
		TravelError->SetAutoWrapText(true);
		QRFieldUI::Line(WidgetTree,Column,bHasSave
			? TEXT("A new expedition writes over the quick save. The autosaves stay until eight newer ones have taken their place.")
			: TEXT("Continue unlocks after your first save."),12,QRFieldUI::Soft)->SetAutoWrapText(true);
	}
	return Super::RebuildWidget();
}

UButton* UQRMainMenuWidget::MakeMenuButton(UVerticalBox* Parent, const FString& Label, TObjectPtr<UTextBlock>* OutLabel)
{
	UButton* Button = QRFieldUI::MenuAction(WidgetTree,Parent,Label,OutLabel);
	QRFieldUI::MenuStyle(Button,QRFieldUI::MenuRow);
	return Button;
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
		QRFieldUI::MenuStyle(Button,QRFieldUI::Danger);
		Label->SetText(FText::FromString(TEXT("Write over the quick save? Click again")));
	}
	return false;
}

void UQRMainMenuWidget::Disarm()
{
	if (UTextBlock* L = ArmedLabel.Get())
	{
		L->SetText(ArmedOriginalText);
	}
	if (UButton* B = ArmedButton.Get()) QRFieldUI::MenuStyle(B,QRFieldUI::MenuRow);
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
	ChooseLook(/*bCreative*/ false);
}

void UQRMainMenuWidget::HandleNewCreativeGame()
{
	if (!ConfirmOverwrite(NewCreativeButton, NewCreativeLabel))
	{
		QRUISound::PlayDeny(this);
		return;
	}
	ChooseLook(/*bCreative*/ true);
}

void UQRMainMenuWidget::ChooseLook(bool bCreative)
{
	if (bTravelQueued) return;
	QRUISound::PlayClick(this);
	UQRCreatorWidget::OpenInMenu(GetOwningPlayer(), this,
		bCreative || !bPrologueInstalled || !bPlayPrologue ? TEXT("Start the game") : TEXT("Start the prologue"),
		FSimpleDelegate::CreateUObject(this, &UQRMainMenuWidget::StartNewGame, bCreative));
}

void UQRMainMenuWidget::StartNewGame(bool bCreative)
{
	if (bTravelQueued) return;
	QRUISound::PlayConfirm(this);
	const FString Level = FString(TEXT("?Difficulty=")) + ANSI_TO_TCHAR(QRDifficulty::Name(NewDifficulty));
	// Only a completed world's first save should replace the previous slot.
	if (!bCreative && bPrologueInstalled && bPlayPrologue)
	{
		// The ship first. It is played alone, so it is never opened as a
		// listen server; the host's co-op choice rides along and the ship
		// opens the world with it.
		// The game mode is named here as well as in the map, so a ship map saved before
		// the C++ was built still opens as the prologue and not as an empty survival world.
		const FString ShipOptions = FString::Printf(TEXT("Mode=Survival?Next=%s%s?game=%s"),
			*GameplayLevelName.ToString(), bHostCoop ? TEXT("?Coop=1") : TEXT(""), QRPrologue::ShipGameMode) + Level;
		QueueTravel(ShipOptions, NewGameLabel.Get(), EQRLoadReason::NewSurvival, FName(QRPrologue::ShipMapPackage));
		return;
	}
	// Survival wakes at the crash cradle with or without the ship (PROLOGUE_DESIGN.md 8.6).
	QueueTravel((bCreative ? TEXT("Mode=Creative?QRStart=New") : TEXT("Mode=Survival?QRStart=New?Start=CrashPod")) + Level,
		bCreative ? NewCreativeLabel.Get() : NewGameLabel.Get(),
		bCreative ? EQRLoadReason::NewCreative : EQRLoadReason::NewSurvival);
}

void UQRMainMenuWidget::RefreshDifficultyLabel()
{
	if (DifficultyLabel) DifficultyLabel->SetText(FText::FromString(FString::Printf(TEXT("Difficulty: %s  (%s)"),
		ANSI_TO_TCHAR(QRDifficulty::Name(NewDifficulty)), ANSI_TO_TCHAR(QRDifficulty::Means(NewDifficulty)))));
}

void UQRMainMenuWidget::HandleDifficulty()
{
	if (bTravelQueued) return;
	Disarm();
	QRUISound::PlayClick(this);
	NewDifficulty = QRDifficulty::Next(NewDifficulty);
	RefreshDifficultyLabel();
	if (!GConfig) return;
	GConfig->SetInt(QRMenuCoop::Section, TEXT("Difficulty"), NewDifficulty, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UQRMainMenuWidget::RefreshPrologueLabel()
{
	if (PrologueLabel)
	{
		PrologueLabel->SetText(FText::FromString(bPlayPrologue
			? TEXT("Play prologue: ON  (about 15 minutes, before New Survival)") : TEXT("Play prologue: OFF")));
	}
	if (PrologueButton) QRFieldUI::MenuStyle(PrologueButton, bPlayPrologue ? QRFieldUI::Action : QRFieldUI::MenuRow);
}

void UQRMainMenuWidget::HandlePrologueToggle()
{
	if (bTravelQueued) return;
	Disarm();
	QRUISound::PlayClick(this);
	bPlayPrologue = !bPlayPrologue;
	RefreshPrologueLabel();
	FQRPrologueSettings::SetBool(TEXT("PlayPrologue"), bPlayPrologue);
}

void UQRMainMenuWidget::HandleContinue()
{
	Load(FString());
}

void UQRMainMenuWidget::Load(const FString& SaveFile)
{
	if (bTravelQueued) return;
	Disarm();
	QRUISound::PlayConfirm(this);
	QueueTravel(SaveFile.IsEmpty() ? FString(TEXT("QRStart=Continue")) : TEXT("QRStart=Continue?Save=") + SaveFile,
		nullptr, EQRLoadReason::Continue);
}

void UQRSaveRowButton::Press()
{
	if (UQRMainMenuWidget* Me = Menu.Get()) Me->Load(SaveFile);
}

void UQRMainMenuWidget::HandleSaves()
{
	if (bTravelQueued || !SavesPanel) return;
	Disarm();
	QRUISound::PlayClick(this);
	SavesPanel->SetVisibility(SavesPanel->GetVisibility() == ESlateVisibility::Collapsed
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UQRMainMenuWidget::ShowSaves(const TArray<FQRSaveCard>& Cards, int32 Unreadable)
{
	if (!SavesPanel || !SavesButton || !SaveLine) return;
	const auto What = [](const FQRSaveCard& Card)
	{
		FString Out = FString::Printf(TEXT("Day %d"), Card.Label.Day);
		if (Card.Label.Hour >= 0.0) Out += TEXT(", ") + FString(QRShelf::Clock(Card.Label.Hour).c_str());
		if (!Card.Label.Place.empty()) Out += TEXT(", ") + FString(UTF8_TO_TCHAR(Card.Label.Place.c_str()));
		return Out;
	};
	bCanContinue = Cards.Num() > 0;
	if (!bTravelQueued) ContinueButton->SetIsEnabled(bCanContinue);
	if (bCanContinue) SaveLine->SetText(FText::FromString(What(Cards[0]).ToUpper()));
	else if (Unreadable > 0) SaveLine->SetText(FText::FromString(TEXT("NO SAVE CAN BE READ")));

	SavesPanel->ClearChildren();
	SavesButton->SetVisibility(Cards.Num() + Unreadable > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	for (const FQRSaveCard& Card : Cards)
	{
		auto* Row = WidgetTree->ConstructWidget<UQRSaveRowButton>(UQRSaveRowButton::StaticClass());
		Row->Menu = this;
		Row->SaveFile = Card.Slot;
		Row->OnClicked.AddDynamic(Row, &UQRSaveRowButton::Press);
		QRFieldUI::Style(Row, QRFieldUI::MenuRow);
		auto* Lines = QRFieldMenu::Card(WidgetTree, Row);
		QRFieldMenu::Wrap(WidgetTree, Lines, What(Card), 14, QRFieldUI::Paper);
		FString Small = Card.bAuto ? TEXT("Autosave") : TEXT("Quick save");
		if (Card.Label.Ticks > 0) Small += TEXT("   ") + FDateTime(Card.Label.Ticks).ToString(TEXT("%Y-%m-%d %H:%M"));
		if (Card.Label.bCreative) Small += TEXT("   Creative");
		if (Card.Label.Seed != Cards[0].Label.Seed) Small += TEXT("   another expedition");
		QRFieldMenu::Wrap(WidgetTree, Lines, Small, 11, QRFieldUI::Soft);
		SavesPanel->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,2));
	}
	if (Unreadable > 0)
	{
		QRFieldMenu::Wrap(WidgetTree, SavesPanel, Unreadable == 1 ? FString(TEXT("One more file cannot be read. A later save takes its place."))
			: FString::Printf(TEXT("%d more files cannot be read. Later saves take their place."), Unreadable), 11, QRFieldUI::Dawn);
	}
}

FReply UQRMainMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape && !bTravelQueued)
	{
		// Folds up what is unfolded. Leaving the game takes the Quit button.
		if (JoinPanel && JoinPanel->GetVisibility() != ESlateVisibility::Collapsed) HandleCancelJoin();
		else if (SavesPanel && SavesPanel->GetVisibility() != ESlateVisibility::Collapsed) HandleSaves();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UQRMainMenuWidget::EnableButtons(bool bEnable)
{
	for (UButton* Button : { NewGameButton.Get(), NewCreativeButton.Get(), SettingsButton.Get(), QuitButton.Get(),
		HostButton.Get(), JoinButton.Get(), ConnectButton.Get(), PrologueButton.Get(), SavesButton.Get() })
	{
		if (Button) Button->SetIsEnabled(bEnable);
	}
	if (SavesPanel) SavesPanel->SetIsEnabled(bEnable);
	if (ContinueButton) ContinueButton->SetIsEnabled(bEnable && bCanContinue);
}

void UQRMainMenuWidget::QueueTravel(const FString& BaseOptions, UTextBlock* Label, EQRLoadReason Reason, FName LevelOverride)
{
	// Hosting: the same world, opened as a listen server. Not the prologue ship (LevelOverride), which is solo.
	const FString Options = bHostCoop && LevelOverride.IsNone() ? BaseOptions + TEXT("?listen") : BaseOptions;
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
	EnableButtons(false);

	const FName Level = LevelOverride.IsNone() ? GameplayLevelName : LevelOverride;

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
	EnableButtons(true);
	if (TravelError)
	{
		TravelError->SetText(FText::FromString(TEXT("Could not open the game map. Try again.")));
		TravelError->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

// ─── Co-op ──────────────────────────────────────────────────

void UQRMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		SessionNoticeHandle = Loading->OnSessionNotice.AddUObject(this, &UQRMainMenuWidget::HandleSessionNotice);
	}
	UQRSaveGameSystem::ReadShelf(AutosaveSlotName, 0,
		[Me = TWeakObjectPtr<UQRMainMenuWidget>(this)](const TArray<FQRSaveCard>& Cards, int32 Unreadable)
		{
			if (UQRMainMenuWidget* Self = Me.Get()) Self->ShowSaves(Cards, Unreadable);
		});
	// A notice left by the session that sent us back here ("Lost the
	// connection to the host...").
	HandleSessionNotice();
}

void UQRMainMenuWidget::NativeDestruct()
{
	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		Loading->OnSessionNotice.Remove(SessionNoticeHandle);
	}
	Super::NativeDestruct();
}

void UQRMainMenuWidget::ShowMenuNote(const FString& Copy)
{
	if (!TravelError) return;
	TravelError->SetText(FText::FromString(Copy));
	TravelError->SetVisibility(Copy.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UQRMainMenuWidget::RefreshHostLabel()
{
	if (HostLabel)
	{
		HostLabel->SetText(FText::FromString(bHostCoop
			? TEXT("Host co-op: ON  (friends join by your IP, port 7777)") : TEXT("Host co-op: OFF")));
	}
	if (HostButton) QRFieldUI::MenuStyle(HostButton, bHostCoop ? QRFieldUI::Action : QRFieldUI::MenuRow);
}

void UQRMainMenuWidget::HandleHostToggle()
{
	if (bTravelQueued) return;
	Disarm();
	QRUISound::PlayClick(this);
	bHostCoop = !bHostCoop;
	RefreshHostLabel();
	if (GConfig)
	{
		GConfig->SetBool(QRMenuCoop::Section, TEXT("HostCoop"), bHostCoop, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void UQRMainMenuWidget::HandleJoin()
{
	if (bTravelQueued || !JoinPanel) return;
	Disarm();
	QRUISound::PlayClick(this);
	const bool bOpen = JoinPanel->GetVisibility() == ESlateVisibility::Collapsed;
	JoinPanel->SetVisibility(bOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	// Keyboard and gamepad land in the address field straight away.
	if (bOpen && AddressBox) AddressBox->SetKeyboardFocus();
	else if (JoinButton) JoinButton->SetKeyboardFocus();
}

void UQRMainMenuWidget::HandleAddressCommitted(const FText& /*Text*/, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter) HandleConnect();
}

void UQRMainMenuWidget::SetConnecting(bool bConnecting)
{
	EnableButtons(!bConnecting);
	if (AddressBox) AddressBox->SetIsEnabled(!bConnecting);
	if (NameBox) NameBox->SetIsEnabled(!bConnecting);
	if (ConnectLabel) ConnectLabel->SetText(FText::FromString(bConnecting ? TEXT("Connecting...") : TEXT("Connect")));
	// Cancel stays live: it is the way out of a connection that never answers.
	if (bConnecting && CancelJoinButton) CancelJoinButton->SetKeyboardFocus();
}

void UQRMainMenuWidget::HandleConnect()
{
	UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
	if (bTravelQueued || !Loading || Loading->IsJoining() || !AddressBox) return;
	Disarm();
	const FString Address = AddressBox->GetText().ToString();
	const FString GuestName = NameBox ? NameBox->GetText().ToString() : FString();
	FString Problem;
	if (!Loading->JoinSession(Address, GuestName, Problem))
	{
		QRUISound::PlayDeny(this);
		ShowMenuNote(Problem);
		return;
	}
	QRUISound::PlayConfirm(this);
	if (GConfig)
	{
		GConfig->SetString(QRMenuCoop::Section, TEXT("JoinAddress"), *Address.TrimStartAndEnd(), GGameUserSettingsIni);
		GConfig->SetString(QRMenuCoop::Section, TEXT("PlayerName"), *GuestName.TrimStartAndEnd(), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	SetConnecting(true);
	ShowMenuNote(FString::Printf(TEXT("Connecting to %s. Cancel to stop."), *Address.TrimStartAndEnd()));
}

void UQRMainMenuWidget::HandleCancelJoin()
{
	QRUISound::PlayClick(this);
	UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
	if (Loading && Loading->IsJoining())
	{
		Loading->CancelJoin();
		SetConnecting(false);
		ShowMenuNote(TEXT("Connection cancelled."));
		if (ConnectButton) ConnectButton->SetKeyboardFocus();
		return;
	}
	if (JoinPanel) JoinPanel->SetVisibility(ESlateVisibility::Collapsed);
	if (JoinButton) JoinButton->SetKeyboardFocus();
}

void UQRMainMenuWidget::HandleSessionNotice()
{
	UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this);
	if (!Loading) return;
	const FText Notice = Loading->ConsumeSessionNotice();
	if (Notice.IsEmpty()) return;
	QRUISound::PlayDeny(this);
	SetConnecting(false);
	ShowMenuNote(Notice.ToString());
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
	W->SetUserFocus(PC);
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
