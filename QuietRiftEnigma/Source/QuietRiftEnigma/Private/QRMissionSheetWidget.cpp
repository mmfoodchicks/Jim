#include "QRMissionSheetWidget.h"
#include "QRFieldMenu.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRMissionQuests.h"
#include "QRSurvivalComponent.h"
#include "QRUIInput.h"
#include "QRUISound.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace QRMissionSheet
{
	constexpr float LeaveCm = 800.0f;   // walk this far away and the sheet closes
	constexpr int32 Layer = 226;        // over the talk panel it is opened from
	constexpr float LastWords = 9.0f;   // seconds

	// One sheet a screen: the same key that opened it closes it.
	static TWeakObjectPtr<UQRMissionSheetWidget> Up;

	static uint32 StateOf(const FQRQuestNote& Note)
	{
		uint32 Out = HashCombine(GetTypeHash(Note.Words), uint32(Note.Shut));
		for (const FString& Way : Note.Ways) Out = HashCombine(Out, GetTypeHash(Way));
		for (const FString& Price : Note.Prices) Out = HashCombine(Out, GetTypeHash(Price));
		return Out;
	}
}

void UQRMissionAnswerButton::Press()
{
	if (UQRMissionSheetWidget* Mine = Sheet.Get()) Mine->Answer(Way);
}

UQRMissionSheetWidget::UQRMissionSheetWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

const FQRQuestNote* UQRMissionSheetWidget::NoteOf(const UObject* WorldContext, const AActor* Holder)
{
	const UQRColonyBoardComponent* Board = Holder ? UQRColonyBoardComponent::Get(WorldContext) : nullptr;
	return Board ? Board->Quests.FindByPredicate([Holder](const FQRQuestNote& Note) { return Note.Holder == Holder; }) : nullptr;
}

const FQRQuestNote* UQRMissionSheetWidget::NoteOf(const UObject* WorldContext, FName Quest)
{
	const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(WorldContext);
	return Board ? Board->Quests.FindByPredicate([Quest](const FQRQuestNote& Note) { return Note.Id == Quest; }) : nullptr;
}

void UQRMissionSheetWidget::Open(AQRCharacter* Me, FName Quest)
{
	APlayerController* PC = Me ? Cast<APlayerController>(Me->GetController()) : nullptr;
	UQRColonyRelayComponent* Wire = UQRColonyRelayComponent::For(Me);
	if (!PC || !PC->IsLocalController() || !Wire) return;
	if (UQRMissionSheetWidget* Have = QRMissionSheet::Up.Get(); Have && Have->IsInViewport())
	{
		Have->Close();
		return;
	}
	if (Me->GetTopOpenModal() || !NoteOf(Me, Quest)) return;
	UQRMissionSheetWidget* Panel = CreateWidget<UQRMissionSheetWidget>(PC, UQRMissionSheetWidget::StaticClass());
	if (!Panel) return;
	QRMissionSheet::Up = Panel;
	Panel->Shown = Quest;
	Panel->Relay = Wire;
	Panel->AnswerHandle = Wire->OnAnswer.AddUObject(Panel, &UQRMissionSheetWidget::HandleAnswer);
	Panel->AddToViewport(QRMissionSheet::Layer);
	Panel->Fill();
	QRUIInput::EnterUI(PC, Panel);
}

TSharedRef<SWidget> UQRMissionSheetWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		// A click beside the sheet must not fire the gun in hand.
		Canvas->SetVisibility(ESlateVisibility::Visible);

		UBorder* Panel = QRFieldUI::Sheet(WidgetTree, Canvas, 480, 654, HAlign_Right, 22);
		UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Body);
		QRFieldMenu::Wrap(WidgetTree, Body, TEXT("SOMETHING IS ASKED OF YOU"), 11, QRFieldUI::Ice, 3, 145);
		TitleText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 22, QRFieldUI::Paper, 4);
		TimeText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 12, QRFieldUI::Dawn, 8);

		UBorder* Speech = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Speech->SetBrushColor(QRFieldUI::Well);
		Speech->SetPadding(FMargin(14, 10));
		USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Height->SetHeightOverride(170);
		Height->SetContent(Speech);
		Body->AddChildToVerticalBox(Height)->SetPadding(FMargin(0, 0, 0, 12));
		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Speech->SetContent(Scroll);
		WordsText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		WordsText->SetAutoWrapText(true);
		QRFieldUI::Type(WordsText, 15, QRFieldUI::Paper);
		Scroll->AddChild(WordsText);

		UScrollBox* Choices = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Choices)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Answers = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Choices->AddChild(Answers);

		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree, QRFieldUI::Action, 1))->SetPadding(FMargin(0, 8, 0, 2));
		UButton* Later = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		QRFieldUI::Style(Later, QRFieldUI::Action);
		UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Caption->SetText(NSLOCTEXT("QR", "QuestLater", "Not now"));
		QRFieldUI::Type(Caption, 13, QRFieldUI::Paper);
		CastChecked<UButtonSlot>(Later->AddChild(Caption))->SetHorizontalAlignment(HAlign_Fill);
		Later->OnClicked.AddDynamic(this, &UQRMissionSheetWidget::Close);
		Body->AddChildToVerticalBox(Later)->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UQRMissionSheetWidget::Fill()
{
	const FQRQuestNote* Note = NoteOf(this, Shown);
	if (!Note || !Answers || LingerFor > 0.0f) return;
	const FString Time = Note->HoursLeft <= 0 ? FString(TEXT("It can wait."))
		: Note->HoursLeft == 1 ? FString(TEXT("Less than an hour left."))
		: FString::Printf(TEXT("%d hours left."), Note->HoursLeft);
	if (TimeText->GetText().ToString() != Time) TimeText->SetText(FText::FromString(Time));
	const uint32 State = QRMissionSheet::StateOf(*Note);
	if (State == ShownState) return;
	ShownState = State;
	TitleText->SetText(FText::FromString(Note->Title));
	WordsText->SetText(FText::FromString(Note->Words));
	Answers->ClearChildren();
	for (int32 I = 0; I < Note->Ways.Num(); ++I)
	{
		const bool bShut = (Note->Shut >> I & 1) != 0;
		UQRMissionAnswerButton* Pick = WidgetTree->ConstructWidget<UQRMissionAnswerButton>(UQRMissionAnswerButton::StaticClass());
		QRFieldUI::Style(Pick);
		Pick->Sheet = this;
		Pick->Way = I;
		Pick->SetIsEnabled(!bShut);
		UVerticalBox* Card = QRFieldMenu::Card(WidgetTree, Pick);
		QRFieldMenu::Wrap(WidgetTree, Card, Note->Ways[I], 14, bShut ? QRFieldUI::Soft : QRFieldUI::Paper, 2);
		if (Note->Prices.IsValidIndex(I) && !Note->Prices[I].IsEmpty())
			QRFieldMenu::Wrap(WidgetTree, Card, Note->Prices[I], 12, bShut ? QRFieldUI::Dawn : QRFieldUI::Soft);
		Pick->OnClicked.AddDynamic(Pick, &UQRMissionAnswerButton::Press);
		Answers->AddChildToVerticalBox(Pick)->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
	}
}

void UQRMissionSheetWidget::Answer(int32 Way)
{
	const FQRQuestNote* Note = NoteOf(this, Shown);
	UQRColonyRelayComponent* Wire = Relay.Get();
	if (!Note || !Note->Holder || !Wire || bWaiting || LingerFor > 0.0f) return;
	bWaiting = true;
	Wire->Server_Order(Note->Holder, uint8(UQRMissionQuests::AnswerFrom + Way), nullptr, FGuid(), Shown);
}

void UQRMissionSheetWidget::HandleAnswer(const FString& Message, bool bDone)
{
	if (!bWaiting) return;
	bWaiting = false;
	if (!bDone)
	{
		QRUISound::PlayDeny(this);
		TimeText->SetText(FText::FromString(Message));
		RefreshIn = 4.0f;   // long enough to read it
		return;
	}
	QRUISound::PlayConfirm(this);
	LingerFor = QRMissionSheet::LastWords;
	WordsText->SetText(FText::FromString(Message));
	TimeText->SetText(FText::GetEmpty());
	Answers->ClearChildren();
}

void UQRMissionSheetWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (LingerFor > 0.0f)
	{
		LingerFor -= InDeltaTime;
		if (LingerFor <= 0.0f) Close();
		return;
	}
	RefreshIn -= InDeltaTime;
	if (RefreshIn > 0.0f || bWaiting) return;
	RefreshIn = 0.25f;
	const FQRQuestNote* Note = NoteOf(this, Shown);
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (!Note || !Note->Holder || !Me || (Me->Survival && Me->Survival->bIsDead) ||
		FVector::Dist(Note->Holder->GetActorLocation(), Me->GetActorLocation()) > QRMissionSheet::LeaveCm)
	{
		Close();   // somebody else answered, or one of the two walked off
		return;
	}
	Fill();
}

FReply UQRMissionSheetWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey() != EKeys::Escape && !QRKeys::Is(EQRKey::Interact, Key.GetKey())) return Super::NativeOnPreviewKeyDown(Geometry, Key);
	if (!Key.IsRepeat()) Close();
	return FReply::Handled();
}

void UQRMissionSheetWidget::NativeDestruct()
{
	if (UQRColonyRelayComponent* Wire = Relay.Get()) Wire->OnAnswer.Remove(AnswerHandle);
	Super::NativeDestruct();
}

void UQRMissionSheetWidget::Close()
{
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
