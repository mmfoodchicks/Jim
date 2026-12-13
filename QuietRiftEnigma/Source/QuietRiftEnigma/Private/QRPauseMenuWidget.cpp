#include "QRPauseMenuWidget.h"
#include "QRGameMode.h"
#include "QRSaveGameSystem.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRLoadingScreenSubsystem.h"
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
}

TSharedRef<SWidget> UQRPauseMenuWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		// Full-screen dim background.
		UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Dim->SetBrushColor(FLinearColor(0, 0, 0, 0.55f));
		UCanvasPanelSlot* DimSlot = Canvas->AddChildToCanvas(Dim);
		if (DimSlot)
		{
			DimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			DimSlot->SetOffsets(FMargin(0));
		}

		// Center column with title + buttons.
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* ColSlot = Canvas->AddChildToCanvas(Column);
		if (ColSlot)
		{
			ColSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			ColSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			ColSlot->SetAutoSize(true);
		}

		UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Title->SetText(FText::FromString(TEXT("PAUSED")));
		Title->SetJustification(ETextJustify::Center);
		Title->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo Font = Title->GetFont();
			Font.Size = 42;
			Title->SetFont(Font);
		}
		UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Title);
		if (TitleSlot)
		{
			TitleSlot->SetHorizontalAlignment(HAlign_Center);
			TitleSlot->SetPadding(FMargin(0, 0, 0, 24));
		}

		ResumeButton        = MakeMenuButton(Column, TEXT("Resume"));
		SaveButton          = MakeMenuButton(Column, TEXT("Save Game"));
		SettingsButton      = MakeMenuButton(Column, TEXT("Settings"));
		QuitToMenuButton    = MakeMenuButton(Column, TEXT("Quit to Main Menu"));
		QuitToDesktopButton = MakeMenuButton(Column, TEXT("Quit to Desktop"));

		if (ResumeButton)        ResumeButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleResume);
		if (SaveButton)          SaveButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSave);
		if (SettingsButton)      SettingsButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleSettings);
		if (QuitToMenuButton)    QuitToMenuButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleQuitToMenu);
		if (QuitToDesktopButton) QuitToDesktopButton->OnClicked.AddDynamic(this, &UQRPauseMenuWidget::HandleQuitToDesktop);

		SaveStatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		SaveStatusText->SetJustification(ETextJustify::Center);
		SaveStatusText->SetText(FText::GetEmpty());
		{
			FSlateFontInfo Font = SaveStatusText->GetFont();
			Font.Size = 14;
			SaveStatusText->SetFont(Font);
		}
		if (UVerticalBoxSlot* StatusSlot = Column->AddChildToVerticalBox(SaveStatusText))
		{
			StatusSlot->SetHorizontalAlignment(HAlign_Center);
			StatusSlot->SetPadding(FMargin(0, 12, 0, 0));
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
		SetSaveStatus(TEXT("Saved"), FLinearColor(0.55f, 0.90f, 0.55f, 1.0f));
		QRUISound::PlayConfirm(this);
	}
	else
	{
		SetSaveStatus(TEXT("Save failed"), FLinearColor(0.95f, 0.45f, 0.40f, 1.0f));
		QRUISound::PlayDeny(this);
	}
}

UButton* UQRPauseMenuWidget::MakeMenuButton(UVerticalBox* Parent, const FString& Label)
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

	UVerticalBoxSlot* BtnSlot = Parent->AddChildToVerticalBox(Btn);
	if (BtnSlot)
	{
		BtnSlot->SetHorizontalAlignment(HAlign_Fill);
		BtnSlot->SetPadding(FMargin(0, 4));
	}
	return Btn;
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

void UQRPauseMenuWidget::HandleSave()
{
	QRUISound::PlayClick(this);
	AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
	if (!GM || !GM->SaveSystem)
	{
		SetSaveStatus(TEXT("Can't save here"), FLinearColor(0.95f, 0.45f, 0.40f, 1.0f));
		QRUISound::PlayDeny(this);
		return;
	}

	// Bind before saving: a refused write broadcasts synchronously.
	SetSaveStatus(TEXT("Saving..."), FLinearColor(0.85f, 0.85f, 0.85f, 1.0f));
	GM->SaveSystem->OnSaveComplete.AddUniqueDynamic(this, &UQRPauseMenuWidget::HandleSaveComplete);
	if (!GM->QuickSave())
	{
		UnbindSaveComplete();
		SetSaveStatus(GM->IsSaveProtected() ? TEXT("Load failed. Previous save protected.") : TEXT("Can't save right now"), FLinearColor(0.95f, 0.45f, 0.40f, 1.0f));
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
	SetSaveStatus(TEXT("Could not open the main menu. Try again."), FLinearColor(0.95f, 0.45f, 0.40f, 1.0f));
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
