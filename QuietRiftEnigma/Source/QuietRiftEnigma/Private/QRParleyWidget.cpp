#include "QRParleyWidget.h"
#include "QRFieldMenu.h"
#include "QRCampEnvoy.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRFactionCamp.h"
#include "QRMissionSheetWidget.h"
#include "QRCaptive.h"
#include "QRCaptiveRules.h"
#include "QRRefugee.h"
#include "QRSurvivalComponent.h"
#include "QRUIInput.h"
#include "QRUISound.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace QRParleyPanel
{
	// Walk this far away and the talk ends by itself.
	constexpr float LeaveCm = 800.0f;
	constexpr int32 Layer = 225;

	static void Write(UTextBlock* Target, const FString& Value)
	{
		if (Target && Target->GetText().ToString() != Value) Target->SetText(FText::FromString(Value));
	}

	static FString Spoken(const char* Words)
	{
		return FString(TEXT("\"")) + ANSI_TO_TCHAR(Words) + TEXT("\"");
	}
}

UQRParleyWidget::UQRParleyWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

FString UQRParleyWidget::StandingWord(EQRFactionStance Stance)
{
	switch (Stance)
	{
	case EQRFactionStance::Allied:   return TEXT("Friends");
	case EQRFactionStance::Friendly: return TEXT("On good terms");
	case EQRFactionStance::Neutral:  return TEXT("Careful with you");
	case EQRFactionStance::Hostile:  return TEXT("They do not trust you");
	case EQRFactionStance::AtWar:    return TEXT("At war with you");
	default:                         return TEXT("Unknown");
	}
}

FString UQRParleyWidget::StandingLine(EQRFactionStance Stance)
{
	switch (Stance)
	{
	case EQRFactionStance::Allied:   return TEXT("They will not raid you, and you get their best price.");
	case EQRFactionStance::Friendly: return TEXT("They trade with you, and they will not raid you.");
	case EQRFactionStance::Neutral:  return TEXT("They listen, but they do not trade with strangers. Trust opens the gate.");
	case EQRFactionStance::Hostile:  return TEXT("They may come for you. Time and help would change their mind.");
	default:                         return TEXT("Nobody here will deal with you.");
	}
}

FString UQRParleyWidget::NeedsLine(int32 Larder)
{
	static const TCHAR* const Names[] = { TEXT("food"), TEXT("clean water"), TEXT("medicine") };
	TArray<FString> Short;
	for (int32 What = 0; What < QRCamp::Stores; ++What)
	{
		if (static_cast<float>(QRCamp::DaysIn(Larder, What)) < QRCamp::ShortDays) Short.Add(Names[What]);
	}
	if (Short.IsEmpty()) return TEXT("They have what they need for now.");
	const FString Last = Short.Pop();
	return Short.IsEmpty() ? FString::Printf(TEXT("They are short of %s."), *Last)
		: FString::Printf(TEXT("They are short of %s and %s."), *FString::Join(Short, TEXT(", ")), *Last);
}

void UQRParleyWidget::Toggle(AQRCharacter* Me, AQRNPCActor* Who)
{
	APlayerController* PC = Me ? Cast<APlayerController>(Me->GetController()) : nullptr;
	UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(Me);
	if (!PC || !PC->IsLocalController() || !Relay) return;
	if (UQRParleyWidget* Open = OpenFor(Me))
	{
		Open->Close();
		return;
	}
	// Another panel came up while a guest waited for the answer.
	const AQRCampEnvoy* Gate = Cast<AQRCampEnvoy>(Who);
	if (!Who || (Gate && !Gate->Camp) || Me->GetTopOpenModal()) return;
	UQRParleyWidget* Panel = CreateWidget<UQRParleyWidget>(PC, UQRParleyWidget::StaticClass());
	if (!Panel) return;
	Relay->Parley = Panel;
	Panel->Relay = Relay;
	Panel->AnswerHandle = Relay->OnAnswer.AddUObject(Panel, &UQRParleyWidget::HandleAnswer);
	Panel->AddToViewport(QRParleyPanel::Layer);
	Panel->Greet(Who);
	QRUIInput::EnterUI(PC, Panel);
}

UQRParleyWidget* UQRParleyWidget::OpenFor(const AQRCharacter* Me)
{
	const UQRColonyRelayComponent* Relay = UQRColonyRelayComponent::For(Me);
	UQRParleyWidget* Panel = Relay ? Relay->Parley.Get() : nullptr;
	return Panel && Panel->IsInViewport() ? Panel : nullptr;
}

const AQRFactionCamp* UQRParleyWidget::Camp() const
{
	const AQRCampEnvoy* Who = Envoy.Get();
	return Who ? Who->Camp.Get() : nullptr;
}

const AQRNPCActor* UQRParleyWidget::Partner() const
{
	if (const AQRCampEnvoy* Gate = Envoy.Get()) return Gate->CanTalk() ? Gate : nullptr;
	if (const AQRCaptive* Held = Captive.Get()) return Held->CanTalk() ? Held : nullptr;
	const AQRRefugee* Asking = Newcomer.Get();
	return Asking && Asking->CanTalk() ? Asking : nullptr;
}

UButton* UQRParleyWidget::AddOption(UVerticalBox* Column, const FText& Label)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	QRFieldUI::Style(B);
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetAutoWrapText(true);
	T->SetText(Label);
	QRFieldUI::Type(T, 13, QRFieldUI::Paper);
	CastChecked<UButtonSlot>(B->AddChild(T))->SetHorizontalAlignment(HAlign_Fill);
	Column->AddChildToVerticalBox(B)->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
	return B;
}

TSharedRef<SWidget> UQRParleyWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		// A click beside the sheet must not fire the gun in hand.
		Canvas->SetVisibility(ESlateVisibility::Visible);

		UBorder* Panel = QRFieldUI::Sheet(WidgetTree, Canvas, 480, 654, HAlign_Right, 22);
		TalkSheet = Panel->GetParent();
		UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Body);
		CaptionText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT("AT THE GATE"), 11, QRFieldUI::Ice, 3, 145);
		NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(NameText, 22, QRFieldUI::Paper, 30);
		Body->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree, NameText))->SetPadding(FMargin(0, 0, 0, 6));
		TrustLabel = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 12, QRFieldUI::Dawn, 5);
		USizeBox* Gauge = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Gauge->SetHeightOverride(5);
		TrustBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		Gauge->SetContent(TrustBar);
		TrustGauge = Gauge;
		Body->AddChildToVerticalBox(Gauge);
		StatusText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 13, QRFieldUI::Soft, 10);
		CastChecked<UVerticalBoxSlot>(StatusText->Slot)->SetPadding(FMargin(0, 7, 0, 10));

		UBorder* Speech = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Speech->SetBrushColor(QRFieldUI::Well);
		Speech->SetPadding(FMargin(14, 10));
		USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Height->SetHeightOverride(120);
		Height->SetContent(Speech);
		Body->AddChildToVerticalBox(Height)->SetPadding(FMargin(0, 0, 0, 12));
		SpeechScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Speech->SetContent(SpeechScroll);
		SpeechText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		SpeechText->SetAutoWrapText(true);
		QRFieldUI::Type(SpeechText, 15, QRFieldUI::Paper);
		SpeechScroll->AddChild(SpeechText);

		UScrollBox* Choices = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Choices)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Choices->AddChild(Column);
		NewcomerOptions = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Choices->AddChild(NewcomerOptions);
		AddOption(NewcomerOptions, NSLOCTEXT("QR", "NewcomerWhat", "What happened to you?"))
			->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleWho);
		AddOption(NewcomerOptions, NSLOCTEXT("QR", "NewcomerStay", "Come in. We will find you a place."))
			->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleTakeIn);
		AddOption(NewcomerOptions, NSLOCTEXT("QR", "NewcomerGo", "We have no room. You have to move on."))
			->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleSendOn);
		CaptiveOptions = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Choices->AddChild(CaptiveOptions);
		for (int32 Word = QRCaptive::Go; Word <= QRCaptive::Here; ++Word)
		{
			UQRParleyButton* B = WidgetTree->ConstructWidget<UQRParleyButton>(UQRParleyButton::StaticClass());
			QRFieldUI::Style(B);
			B->Panel  = this;
			B->Action = Word;
			B->OnClicked.AddDynamic(B, &UQRParleyButton::Press);
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			T->SetAutoWrapText(true);
			QRFieldUI::Type(T, 13, QRFieldUI::Paper);
			CastChecked<UButtonSlot>(B->AddChild(T))->SetHorizontalAlignment(HAlign_Fill);
			CaptiveOptions->AddChildToVerticalBox(B)->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
		}
		GateOptions = Column;
		ContractButton = AddOption(Column, FText::GetEmpty());
		ContractButton->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleContract);
		ContractLabel = Cast<UTextBlock>(ContractButton->GetChildAt(0));
		ContractButton->SetVisibility(ESlateVisibility::Collapsed);
		AddOption(Column, NSLOCTEXT("QR", "ParleyWho", "Who are you people?"))
			->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleWho);
		UButton* Trade = AddOption(Column, FText::GetEmpty());
		Trade->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleTrade);
		TradeLabel = Cast<UTextBlock>(Trade->GetChildAt(0));
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree, QRFieldUI::Action, 1))->SetPadding(FMargin(0, 8, 0, 2));
		UButton* Bye = AddOption(Body, NSLOCTEXT("QR", "TalkBye", "Goodbye"));
		QRFieldUI::Style(Bye, QRFieldUI::Action);
		Bye->OnClicked.AddDynamic(this, &UQRParleyWidget::HandleBye);
		BuildTrade(Canvas);
	}
	return Super::RebuildWidget();
}

void UQRParleyWidget::Greet(AQRNPCActor* Who)
{
	Envoy = Cast<AQRCampEnvoy>(Who);
	Newcomer = Cast<AQRRefugee>(Who);
	Captive = Cast<AQRCaptive>(Who);
	const bool bAsking = Newcomer.IsValid(), bCaptive = Captive.IsValid();
	auto Show = [](UWidget* Part, bool bShow)
	{
		if (Part) Part->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	};
	Show(TrustLabel, !bAsking && !bCaptive);
	Show(TrustGauge, !bAsking && !bCaptive);
	Show(GateOptions, !bAsking && !bCaptive);
	Show(NewcomerOptions, bAsking);
	Show(CaptiveOptions, bCaptive);
	if (const AQRCaptive* Held = Captive.Get())
	{
		QRParleyPanel::Write(CaptionText, Held->Who() == QRCaptive::Who::LockedUp ? TEXT("LET OUT") :
			Held->Stands() == QRCaptive::State::Beaten ? TEXT("THE GUN IS ON THE GROUND") : TEXT("PRISONER"));
		Say(QRParleyPanel::Spoken(QRCaptive::Opening(Held->Who(), Held->Stands())));
	}
	if (const AQRRefugee* Asking = Newcomer.Get())
	{
		QRParleyPanel::Write(CaptionText, TEXT("AT THE EDGE OF THE CAMP"));
		Say(QRParleyPanel::Spoken(QRCamp::Of(static_cast<QRCamp::Why>(Asking->Reason)).Ask));
	}
	if (const AQRFactionCamp* Theirs = Camp()) Say(TEXT("\"") + Theirs->Greeting() + TEXT("\""));
	RefreshStatus();
}

void UQRParleyWidget::Say(const FString& Line)
{
	if (!SpeechText || Line.IsEmpty()) return;
	SpeechText->SetText(FText::FromString(Line));
	if (SpeechScroll) SpeechScroll->ScrollToStart();
}

void UQRParleyWidget::RefreshStatus()
{
	if (const AQRCaptive* Held = Captive.Get())
	{
		QRParleyPanel::Write(NameText, Held->Title());
		const FString From = Held->FromCamp.IsEmpty() ? FString() : FString::Printf(TEXT("Of %s. "), *Held->FromCamp);
		QRParleyPanel::Write(StatusText, From + (Held->Who() == QRCaptive::Who::LockedUp
			? TEXT("They were locked up here. Walk home with them, or they stay where they are.") : Held->Stands() == QRCaptive::State::Held
			? TEXT("They eat from your depots. Ask them a question every day, and after some days they may want to stay. With nobody on guard they slip away at night, and for as long as you hold them their camp gets angrier.")
			: TEXT("If you let them go, their camp hears of it. If you take them home, they have to be fed and guarded.")));
		for (int32 I = 0; CaptiveOptions && I < CaptiveOptions->GetChildrenCount(); ++I)
		{
			UQRParleyButton* B = Cast<UQRParleyButton>(CaptiveOptions->GetChildAt(I));
			if (!B) continue;
			B->SetVisibility(LingerFor <= 0.0f && (Held->Offers & QRCaptive::Bit(B->Action)) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (UTextBlock* T = Cast<UTextBlock>(B->GetChildAt(0))) QRParleyPanel::Write(T, ANSI_TO_TCHAR(QRCaptive::Label(B->Action, Held->Who())));
		}
		return;
	}
	if (const AQRRefugee* Asking = Newcomer.Get())
	{
		QRParleyPanel::Write(NameText, Asking->GroupCount == 1 ? FString(TEXT("Somebody who wants to stay"))
			: FString::Printf(TEXT("%d people who want to stay"), Asking->GroupCount));
		QRParleyPanel::Write(StatusText, (Asking->Reason == static_cast<uint8>(QRCamp::Why::Word) ? FString(TEXT("They have no camp of their own."))
			: Asking->FromCamp.IsEmpty() ? FString(TEXT("They come from a camp nobody here knew."))
			: FString::Printf(TEXT("They left %s."), *Asking->FromCamp)) +
			TEXT("\nIf you take them in, they eat from your depots, need somewhere to sleep and take up work. If you send them away, some of the camp will hold it against you, and raiders take anybody."));
		return;
	}
	const AQRFactionCamp* Theirs = Camp();
	if (!Theirs) return;
	const EQRFactionStance Stance = Theirs->Stance();
	const float Trust = Theirs->Trust();
	QRParleyPanel::Write(NameText, Theirs->Title());
	QRParleyPanel::Write(TrustLabel, FString::Printf(TEXT("Trust    %d    •    %s"),
		FMath::RoundToInt(Trust), *StandingWord(Stance)));
	QRParleyPanel::Write(StatusText, StandingLine(Stance) + TEXT("\n") + NeedsLine(Theirs->Larder));
	// One note for each person who asks for something; they hold it until the
	// end, so it is also where one says that it is done.
	const FQRQuestNote* Asks = UQRMissionSheetWidget::NoteOf(this, Envoy.Get());
	ContractAsked = Asks ? Asks->Id : FName();
	if (ContractButton) ContractButton->SetVisibility(Asks ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (Asks) QRParleyPanel::Write(ContractLabel, FString::Printf(TEXT("\"%s\"  -  %s"), *Asks->Title, Asks->Ways.Num() > 1 ? TEXT("hear what they ask of you") : TEXT("tell them how it stands")));
	QRParleyPanel::Write(TradeLabel, Theirs->OnGoodTerms() ? TEXT("Let us trade, or give you a hand.")
		: TEXT("We brought something you may need."));
	if (TrustBar)
	{
		TrustBar->SetPercent(FMath::Clamp((Trust + 100.0f) / 200.0f, 0.0f, 1.0f));
		TrustBar->SetFillColorAndOpacity(Theirs->OnGoodTerms() ? QRFieldUI::Ice : QRFieldUI::Dawn);
	}
}

void UQRParleyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshIn -= InDeltaTime;
	if (RefreshIn > 0.0f) return;
	RefreshIn = 0.25f;

	const AQRNPCActor* Who = Partner();
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (LingerFor > 0.0f && Me && !(Me->Survival && Me->Survival->bIsDead))
	{
		LingerFor -= 0.25f;
		if (LingerFor <= 0.0f) Close();
		return;
	}
	if (!Who || !Me || (Me->Survival && Me->Survival->bIsDead) ||
		FVector::Dist(Who->GetActorLocation(), Me->GetActorLocation()) > QRParleyPanel::LeaveCm)
	{
		Close();
		return;
	}
	RefreshStatus();
	if (bTrading) RefreshTrade(false);
}

FReply UQRParleyWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey() != EKeys::Escape && !QRKeys::Is(EQRKey::Interact, Key.GetKey()))
	{
		return Super::NativeOnPreviewKeyDown(Geometry, Key);
	}
	if (!Key.IsRepeat())
	{
		if (bTrading) HandleBack(); else HandleBye();
	}
	return FReply::Handled();
}

void UQRParleyWidget::HandleWho()
{
	QRUISound::PlayClick(this);
	if (const AQRFactionCamp* Theirs = Camp()) Say(TEXT("\"") + Theirs->WhoTheyAre() + TEXT("\""));
	else if (const AQRRefugee* Asking = Newcomer.Get())
	{
		Say(QRParleyPanel::Spoken(QRCamp::Of(static_cast<QRCamp::Why>(Asking->Reason)).Tell));
	}
}

void UQRParleyWidget::HandleTakeIn()
{
	if (LingerFor <= 0.0f) Order(QRParley::TakeIn, FGuid());
}

void UQRParleyWidget::HandleSendOn()
{
	if (LingerFor <= 0.0f) Order(QRParley::SendOn, FGuid());
}

void UQRParleyWidget::HandleContract()
{
	QRUISound::PlayClick(this);
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const FName About = ContractAsked;
	Close();
	UQRMissionSheetWidget::Open(Me, About);
}

void UQRParleyWidget::HandleBye()
{
	QRUISound::PlayClick(this);
	Close();
}

void UQRParleyWidget::HandleAnswer(const FString& Message, bool bDone)
{
	if (Captive.IsValid() && !Message.IsEmpty()) QRUISound::PlayClick(this);
	else if (!bDone) QRUISound::PlayDeny(this);
	else if (Message.IsEmpty()) QRUISound::PlayClick(this);
	else QRUISound::PlayConfirm(this);
	if (bTrading)
	{
		// The hint stays until there is something to say.
		if (!Message.IsEmpty()) QRParleyPanel::Write(NoteText, Message);
		RefreshTrade(true);
	}
	else Say(Message);
	if (bDone && !Envoy.IsValid())
	{
		LingerFor = 5.0f;
		if (NewcomerOptions) NewcomerOptions->SetVisibility(ESlateVisibility::Collapsed);
		if (CaptiveOptions) CaptiveOptions->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	RefreshStatus();
}

void UQRParleyWidget::NativeDestruct()
{
	if (UQRColonyRelayComponent* Wire = Relay.Get()) Wire->OnAnswer.Remove(AnswerHandle);
	Super::NativeDestruct();
}

void UQRParleyWidget::Close()
{
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
