#include "QRDialogueWidget.h"
#include "InputCoreTypes.h"
#include "QRDialogueComponent.h"
#include "QRFieldUI.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"

UQRDialogueWidget::UQRDialogueWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRDialogueWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,812,238,HAlign_Center,20,false,VAlign_Bottom);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		SpeakerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(SpeakerText,16,QRFieldUI::Dawn,60);
		Column->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree,SpeakerText))->SetPadding(FMargin(0,0,0,6));
		Column->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,1))->SetPadding(FMargin(0,0,0,9));
		Lines = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Column->AddChildToVerticalBox(Lines)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LineText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LineText->SetAutoWrapText(true);
		QRFieldUI::Type(LineText,16,QRFieldUI::Paper);
		Lines->AddChild(LineText);
		ContinueButton = QRFieldUI::MenuAction(WidgetTree,Column,TEXT("Continue    /    Enter"));
		QRFieldUI::Style(ContinueButton,QRFieldUI::Action,24,8);
		CastChecked<UVerticalBoxSlot>(ContinueButton->Slot)->SetHorizontalAlignment(HAlign_Right);
		ContinueButton->OnClicked.AddDynamic(this, &UQRDialogueWidget::HandleContinue);
	}
	return Super::RebuildWidget();
}

void UQRDialogueWidget::Bind(UQRDialogueComponent* InDialogue)
{
	if (Dialogue)
	{
		Dialogue->OnLineSpoken.RemoveDynamic(this, &UQRDialogueWidget::HandleLineSpoken);
		Dialogue->OnDialogueEnded.RemoveDynamic(this, &UQRDialogueWidget::HandleEnded);
	}
	Dialogue = InDialogue;
	if (Dialogue)
	{
		Dialogue->OnLineSpoken.AddDynamic(this, &UQRDialogueWidget::HandleLineSpoken);
		Dialogue->OnDialogueEnded.AddDynamic(this, &UQRDialogueWidget::HandleEnded);

		// Catch the case where Bind fires after the first line already
		// emitted (we missed the broadcast) — pull current line manually.
		if (Dialogue->IsTalking())
		{
			if (SpeakerText) SpeakerText->SetText(Dialogue->GetCurrentSpeaker());
			if (LineText)    LineText->SetText(Dialogue->GetCurrentSubstitutedText());
		}
	}
}

void UQRDialogueWidget::HandleLineSpoken(FText Speaker, FText SubstitutedText)
{
	if (SpeakerText) SpeakerText->SetText(Speaker);
	if (LineText)    LineText->SetText(SubstitutedText);
	if (Lines) Lines->ScrollToStart();
}

void UQRDialogueWidget::HandleEnded()
{
	// UI-3: the conversation ending closed the overlay but left the
	// controller in GameAndUI with the cursor up — WASD dead until the
	// player pressed F on nothing.
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}

void UQRDialogueWidget::HandleContinue()
{
	QRUISound::PlayClick(this);
	if (Dialogue) Dialogue->Advance();
}

// Enter, Space or E reads on; Esc walks away. The button is not the only way out.
FReply UQRDialogueWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	const FKey Pressed = Key.GetKey();
	const bool bLeave = Pressed==EKeys::Escape;
	if (!bLeave && Pressed!=EKeys::Enter && Pressed!=EKeys::SpaceBar && Pressed!=EKeys::E)
		return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (Key.IsRepeat()) return FReply::Handled();
	// Leaving ends the talk itself, so the speaker is free for the next F;
	// the ending closes this box. With nobody talking there is only the box.
	if (!bLeave) HandleContinue();
	else if (Dialogue && Dialogue->IsTalking()) Dialogue->EndConversation();
	else HandleEnded();
	return FReply::Handled();
}

void UQRDialogueWidget::NativeDestruct()
{
	if (Dialogue)
	{
		Dialogue->OnLineSpoken.RemoveDynamic(this, &UQRDialogueWidget::HandleLineSpoken);
		Dialogue->OnDialogueEnded.RemoveDynamic(this, &UQRDialogueWidget::HandleEnded);
		Dialogue = nullptr;
	}
	Super::NativeDestruct();
}
