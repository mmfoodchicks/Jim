#include "QRPauseMenuWidget.h"
#include "QRDifficultyRules.h"
#include "QRFieldUI.h"
#include "QRGameState.h"
#include "QRCodexSubsystem.h"
#include "QRItemPresentation.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "QRGameMode.h"
#include "QRSaveGameSystem.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRLoadingScreenSubsystem.h"
#include "Prologue/QRPrologueSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

UQRPauseMenuWidget::UQRPauseMenuWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRPauseMenuWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		// Keep the player's actual view visible. A one-row alpha mask
		// darkens only the side carrying the title and controls.
		auto* Backdrop = QRFieldUI::Shade(WidgetTree,Canvas);
		if (auto* Mask = QRItemPresentation::PauseShade())
		{
			auto* Gradient = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Gradient->SetBrushFromTexture(Mask,false);
			Gradient->SetVisibility(ESlateVisibility::HitTestInvisible);
			auto* Bounds = Canvas->AddChildToCanvas(Gradient);
			Bounds->SetAnchors(FAnchors(0,0,1,1));
			Bounds->SetOffsets(FMargin(0));
			Backdrop->SetRenderOpacity(.36f);
		}
		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,498,628,HAlign_Left,35,true);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		QRFieldUI::ScrollColumn(WidgetTree,Panel,Column);
		auto* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
		FString Expedition = AQRGameState::IsCreativeMode(this) ? TEXT("CREATIVE") : TEXT("SURVIVAL");
		// The replicated clock: a co-op guest has no game mode to ask.
		if (const AQRGameState* Clock = GetWorld() ? GetWorld()->GetGameState<AQRGameState>() : nullptr)
			Expedition += FString::Printf(TEXT("    /    DAY %02d    /    %s"),
				Clock->GetDayNumber(),Clock->IsNight() ? TEXT("NIGHT") : TEXT("DAYLIGHT"));
		QRFieldUI::Line(WidgetTree,Column,Expedition,11,QRFieldUI::Ice,155,10);
		const bool bSolo = GetWorld() && GetWorld()->GetNetMode()==NM_Standalone;
		QRFieldUI::Line(WidgetTree,Column,bSolo ? TEXT("PAUSED") : TEXT("MENU"),36,QRFieldUI::Paper,130,6);
		Column->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Dawn,2))->SetPadding(FMargin(0,0,0,18));

		if (auto* Book = GetWorld() ? GetWorld()->GetSubsystem<UQRCodexSubsystem>() : nullptr)
		{
			int32 Logged = 0;
			for (FName Section : Book->GetKnownCategories())
				for (const auto& Record : Book->GetEntriesByCategory(Section))
					if (!Record.Id.IsNone() && Record.State!=EQRCodexDiscoveryState::Undiscovered) ++Logged;
			QRFieldUI::Line(WidgetTree,Column,FString::Printf(TEXT("FIELD JOURNAL    /    %d records"),Logged),12,QRFieldUI::Ice,60,8);
		}
		if (!bSolo) QRFieldUI::Line(WidgetTree,Column,TEXT("The world is still running."),13,QRFieldUI::Dawn,0,8);
		ResumeButton        = MakeMenuButton(Column, TEXT("Resume"));
		SaveButton          = MakeMenuButton(Column, TEXT("Save Game"));
		SettingsButton      = MakeMenuButton(Column, TEXT("Settings"));
		if (GM)
		{
			UButton* LevelButton = QRFieldUI::MenuAction(WidgetTree, Column, DifficultyLine(), &DifficultyLabel);
			QRFieldUI::MenuStyle(LevelButton, QRFieldUI::MenuRow);
			LevelButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleDifficulty);
		}
		else if (!bSolo) QRFieldUI::Line(WidgetTree, Column, DifficultyLine(), 12, QRFieldUI::Soft, 0, 6);
		// On the prologue ship: no save (the ship keeps its own log), and the ways past it.
		UQRPrologueSubsystem* Prologue = UQRPrologueSubsystem::Get(this);
		const bool bOnShip = Prologue && Prologue->IsPrologueWorld();
		if (bOnShip)
		{
			SaveButton->SetVisibility(ESlateVisibility::Collapsed);
			if (Prologue->GetState() < EQRPrologueState::Handoff)
			{
				if (!Prologue->GetSkipOfferStation().IsNone())
				{
					SkipStationButton = MakeMenuButton(Column, TEXT("Skip this station"));
					SkipStationButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSkipStation);
				}
				if (Prologue->GetState() == EQRPrologueState::ShipOpen)
				{
					SkipAssessmentButton = MakeMenuButton(Column, TEXT("Skip assessment"));
					SkipAssessmentButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSkipAssessment);
				}
				SkipPrologueButton = QRFieldUI::MenuAction(WidgetTree,Column,TEXT("Skip prologue"),&SkipPrologueLabel);
				QRFieldUI::MenuStyle(SkipPrologueButton,QRFieldUI::MenuRow);
				SkipPrologueButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSkipPrologue);
			}
		}
		Column->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2))->SetPadding(FMargin(0,9));
		QuitToMenuButton    = MakeMenuButton(Column, TEXT("Quit to Main Menu"));
		QuitToDesktopButton = MakeMenuButton(Column, TEXT("Quit to Desktop"));

		QRFieldUI::MenuStyle(ResumeButton,QRFieldUI::Action);
		if (ResumeButton)        ResumeButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleResume);
		if (SaveButton)          SaveButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSave);
		if (SettingsButton)      SettingsButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSettings);
		if (QuitToMenuButton)    QuitToMenuButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleQuitToMenu);
		if (QuitToDesktopButton) QuitToDesktopButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleQuitToDesktop);

		SaveStatusText = QRFieldUI::Line(WidgetTree,Column,TEXT(""),13,QRFieldUI::Soft,10);
		SaveStatusText->SetAutoWrapText(true);
		CastChecked<UVerticalBoxSlot>(SaveStatusText->Slot)->SetPadding(FMargin(0,12,0,0));
		if (!GM || !GM->SaveSystem)
		{
			SaveButton->SetIsEnabled(false);
			SetSaveStatus(bOnShip ? TEXT("The ship keeps its own log.")
				: (!GM && !bSolo ? TEXT("Only the host can save.") : TEXT("Saving is not ready yet. Try again shortly.")),QRFieldUI::Soft);
		}
	}
	return Super::RebuildWidget();
}

void UQRPauseMenuWidget::NativeDestruct()
{
	UnbindSaveComplete();
	Super::NativeDestruct();
}

void UQRPauseMenuWidget::SetSaveStatus(const FString& Text, const FLinearColor& Color)
{
	if (!SaveStatusText) return;
	SaveStatusText->SetText(FText::FromString(Text));
	SaveStatusText->SetColorAndOpacity(FSlateColor(Color));
}

void UQRPauseMenuWidget::UnbindSaveComplete()
{
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (GM && GM->SaveSystem)
	{
		GM->SaveSystem->OnSaveComplete.RemoveDynamic(this, &UQRPauseMenuWidget::HandleSaveComplete);
	}
}

void UQRPauseMenuWidget::HandleSaveComplete(bool bSuccess)
{
	UnbindSaveComplete();
	if (bSuccess)
	{
		SetSaveStatus(TEXT("Game saved"), QRFieldUI::Ice);
		QRUISound::PlayConfirm(this);
	}
	else
	{
		SetSaveStatus(TEXT("Save failed. Try again."), QRFieldUI::Alert);
		QRUISound::PlayDeny(this);
	}
}

UButton* UQRPauseMenuWidget::MakeMenuButton(UVerticalBox* Parent, const FString& Label)
{
	auto* Button = QRFieldUI::MenuAction(WidgetTree,Parent,Label);
	QRFieldUI::MenuStyle(Button,QRFieldUI::MenuRow);
	return Button;
}

FString UQRPauseMenuWidget::DifficultyLine() const
{
	const int32 Level = AQRGameState::DifficultyOf(this);
	return FString::Printf(TEXT("Difficulty: %s  (%s)"), ANSI_TO_TCHAR(QRDifficulty::Name(Level)), ANSI_TO_TCHAR(QRDifficulty::Means(Level)));
}

void UQRPauseMenuWidget::HandleDifficulty()
{
	AQRGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!Mode) return;
	QRUISound::PlayClick(this);
	Mode->SetDifficulty(QRDifficulty::Next(AQRGameState::DifficultyOf(this)));
	if (DifficultyLabel) DifficultyLabel->SetText(FText::FromString(DifficultyLine()));
}

void UQRPauseMenuWidget::HandleResume()
{
	QRUISound::PlayClick(this);
	UGameplayStatics::SetGamePaused(this, false);
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	// F7-2: a modal open under the pause menu (inventory, codex, bench)
	// keeps focus instead of being stranded with game input on.
	QRUIInput::ReturnToGame(PC);
}

void UQRPauseMenuWidget::ResumeThenSkip(EQRPrologueSkip What)
{
	// Unpause first: the director acts on the request at once and its clocks must be running.
	UQRPrologueSubsystem* Prologue = UQRPrologueSubsystem::Get(this);
	HandleResume();
	if (Prologue) Prologue->RequestSkip(What);
}

void UQRPauseMenuWidget::HandleSkipStation()
{
	ResumeThenSkip(EQRPrologueSkip::Station);
}

void UQRPauseMenuWidget::HandleSkipAssessment()
{
	ResumeThenSkip(EQRPrologueSkip::Assessment);
}

void UQRPauseMenuWidget::HandleSkipPrologue()
{
	// Two clicks within four seconds, like New Game over a save.
	const double Now = FPlatformTime::Seconds();
	if (SkipPrologueArmedAt > 0.0 && Now - SkipPrologueArmedAt <= 4.0)
	{
		ResumeThenSkip(EQRPrologueSkip::Prologue);
		return;
	}
	SkipPrologueArmedAt = Now;
	QRUISound::PlayClick(this);
	if (SkipPrologueLabel) SkipPrologueLabel->SetText(FText::FromString(TEXT("Skip to the surface? Click again")));
	if (SkipPrologueButton) QRFieldUI::MenuStyle(SkipPrologueButton,QRFieldUI::Danger);
}

void UQRPauseMenuWidget::HandleSave()
{
	QRUISound::PlayClick(this);
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !GM->SaveSystem)
	{
		SetSaveStatus(TEXT("Can't save here"), QRFieldUI::Alert);
		QRUISound::PlayDeny(this);
		return;
	}

	// Bind before saving: a refused write broadcasts synchronously.
	SetSaveStatus(TEXT("Saving..."), QRFieldUI::Dawn);
	GM->SaveSystem->OnSaveComplete.AddUniqueDynamic(this, &UQRPauseMenuWidget::HandleSaveComplete);
	if (!GM->QuickSave())
	{
		UnbindSaveComplete();
		SetSaveStatus(GM->IsSaveProtected() ? TEXT("Load failed. Previous save protected.") : TEXT("Can't save right now"), QRFieldUI::Alert);
		QRUISound::PlayDeny(this);
	}
}

void UQRPauseMenuWidget::HandleSettings()
{
	QRUISound::PlayClick(this);
	// Settings widget is wired through the player character so we
	// don't take a hard dep on its class here. AQRCharacter watches
	// for this notify-style call via a console hook for now —
	// designer can wire a real button in BP.
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->ConsoleCommand(TEXT("QR_OpenSettings"));
	}
}

void UQRPauseMenuWidget::HandleQuitToMenu()
{
	if (bQuitToMenuStarted) return;
	QRUISound::PlayClick(this);
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		// Finish before the menu checks whether Continue is available.
		GM->QuickSaveBlocking();
	}

	// Loading screen: up now, the menu map preloads asynchronously, then
	// OpenLevel; AQRMainMenuGameMode reveals once the menu is built. The
	// world STAYS PAUSED behind the screen (the screen ticks on the core
	// ticker, not world timers), so nothing runs or drains meanwhile.
	if (UQRLoadingScreenSubsystem* Loading = UQRLoadingScreenSubsystem::Get(this))
	{
		Loading->TravelToMap(TEXT("/Game/Maps/L_MainMenu"), FString(), EQRLoadReason::ReturnToMenu,
			FSimpleDelegate::CreateUObject(this, &UQRPauseMenuWidget::RestoreAfterTravelFailure));
		if (Loading->IsTravelInProgress())
		{
			bQuitToMenuStarted = true;
			SetIsEnabled(false);   // no second click / keyboard activation
			// Esc (unpause), inventory, fire... are pawn bindings: switch
			// them off so the paused world can't be resumed behind the screen.
			if (APlayerController* PC = GetOwningPlayer())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					TravelPawn = Pawn;
					Pawn->DisableInput(PC);
				}
			}
			return;
		}
		// Refused (no world): fall through to the plain travel.
	}

	UGameplayStatics::SetGamePaused(this, false);
	// Long package path: a short map name costs a recursive content-folder
	// scan (FPackageName::SearchForPackageOnDisk) before the load.
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/L_MainMenu")));
}

void UQRPauseMenuWidget::RestoreAfterTravelFailure()
{
	if (!bQuitToMenuStarted) return;
	bQuitToMenuStarted = false;
	SetIsEnabled(true);
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (TravelPawn.IsValid() && PC->GetPawn() == TravelPawn.Get()) TravelPawn->EnableInput(PC);
	}
	TravelPawn.Reset();
	SetSaveStatus(TEXT("Could not open the main menu. Try again."), QRFieldUI::Alert);
}

void UQRPauseMenuWidget::HandleQuitToDesktop()
{
	QRUISound::PlayDeny(this);
	if (AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr)
	{
		// Blocking: the process can exit before an async write lands.
		GM->QuickSaveBlocking();
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, /*bIgnorePlatformRestrictions*/ false);
	}
}
