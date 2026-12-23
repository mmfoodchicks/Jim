#include "QRColonistTalkWidget.h"
#include "QREyepieceComponent.h"
#include "QRColonyBoardComponent.h"
#include "QRMissionSheetWidget.h"
#include "QRFieldMenu.h"
#include "QRMenuState.h"
#include "Components/ProgressBar.h"
#include "InputCoreTypes.h"
#include "Components/ScrollBox.h"
#include "QRNPCColonist.h"
#include "QRPeople.h"
#include "QRCampLife.h"
#include "QRNPCBrainComponent.h"
#include "QRCharacter.h"
#include "QRSurvivalComponent.h"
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
#include "Components/SizeBox.h"

namespace QRTalkMenu
{
	// Walk this far away and the conversation ends by itself.
	constexpr float LeaveDistanceCm = 800.0f;

	static void Show(UWidget* W, bool bShow)
	{
		if (W) W->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	static FString Creed(const AQRNPCColonist& Who)
	{
		const UQRCampLife* Life = UQRCampLife::Get(&Who);
		return Life ? Life->CreedLine(Who) : FString();
	}
}

UQRColonistTalkWidget::UQRColonistTalkWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

UButton* UQRColonistTalkWidget::AddOption(UVerticalBox* Column, const FText& Label, TObjectPtr<UTextBlock>* OutLabel)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	QRFieldUI::Style(B);

	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetAutoWrapText(true);
	T->SetText(Label);
	QRFieldUI::Type(T,13,QRFieldUI::Paper);
	CastChecked<UButtonSlot>(B->AddChild(T))->SetHorizontalAlignment(HAlign_Fill);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(B))
	{
		S->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
	}
	if (OutLabel) *OutLabel = T;
	return B;
}

TSharedRef<SWidget> UQRColonistTalkWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,480,654,HAlign_Right,22);
		auto* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Body);
		Identity = QRFieldMenu::Wrap(WidgetTree,Body,TEXT("SURVIVOR"),11,QRFieldUI::Ice,3,145);
		NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(NameText,22,QRFieldUI::Paper,30);
		Body->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree,NameText))->SetPadding(FMargin(0,0,0,6));
		TrustLabel = QRFieldMenu::Wrap(WidgetTree,Body,TEXT(""),12,QRFieldUI::Dawn,5);
		auto* Gauge = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Gauge->SetHeightOverride(5);
		TrustBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		Gauge->SetContent(TrustBar);
		Body->AddChildToVerticalBox(Gauge);
		StatusText = QRFieldMenu::Wrap(WidgetTree,Body,TEXT(""),13,QRFieldUI::Soft,10);
		CastChecked<UVerticalBoxSlot>(StatusText->Slot)->SetPadding(FMargin(0,7,0,10));

		// Keep replies in sight while browsing orders. Long responses scroll
		// independently and every new line begins at the top.
		auto* Speech = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Speech->SetBrushColor(QRFieldUI::Well);
		Speech->SetPadding(FMargin(14,10));
		auto* Height = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Height->SetHeightOverride(106);
		Height->SetContent(Speech);
		Body->AddChildToVerticalBox(Height)->SetPadding(FMargin(0,0,0,12));
		ReplyScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Speech->SetContent(ReplyScroll);
		ReplyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ReplyText->SetAutoWrapText(true);
		QRFieldUI::Type(ReplyText,15,QRFieldUI::Paper);
		ReplyScroll->AddChild(ReplyText);

		auto* Choices = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Choices)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Choices->AddChild(Column);
		QuestButton  = AddOption(Column, FText::GetEmpty(), &QuestLabel);
		QRFieldUI::Style(QuestButton, QRFieldUI::Action);
		QuestButton->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleQuest);
		ChatButton   = AddOption(Column, NSLOCTEXT("QR", "TalkChat",   "Who are you?"));
		FoodButton   = AddOption(Column, NSLOCTEXT("QR", "TalkFood",   "Give food"));
		NeedButton   = AddOption(Column, FText::GetEmpty(), &NeedLabel);
		JoinButton   = AddOption(Column, NSLOCTEXT("QR", "TalkJoin",   "Join my camp"), &JoinLabel);
		StayButton   = AddOption(Column, NSLOCTEXT("QR", "TalkStay",   "Please stay with us"));
		QRFieldUI::Style(StayButton,QRFieldUI::Action);
		LensButton   = AddOption(Column, NSLOCTEXT("QR", "TalkLens",   "Fit a lens in my map eyepiece    /    1 Optic Lens"));
		QRFieldUI::Style(LensButton,QRFieldUI::Action);
		auto* Orders = QRFieldUI::Line(WidgetTree,Column,TEXT("ORDERS"),10,QRFieldUI::Ice,145);
		CastChecked<UVerticalBoxSlot>(Orders->Slot)->SetPadding(FMargin(0,11,0,2));
		FollowButton = AddOption(Column, NSLOCTEXT("QR", "TalkFollow", "Follow me"));
		WaitButton   = AddOption(Column, NSLOCTEXT("QR", "TalkWait",   "Wait here"));
		ResumeButton = AddOption(Column, NSLOCTEXT("QR", "TalkResume", "Back to your routine"));
		RoleButton   = AddOption(Column, FText::GetEmpty(), &RoleLabel);
		KeepButton   = AddOption(Column, FText::GetEmpty(), &KeepLabel);
		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,1))->SetPadding(FMargin(0,8,0,2));
		ByeButton = AddOption(Body,NSLOCTEXT("QR", "TalkBye","Goodbye"));
		QRFieldUI::Style(ByeButton,QRFieldUI::Action);
		ChatButton->SetToolTipText(FText::FromString(TEXT("A survivor gains trust on the first chat of the day.")));
		StayButton->SetToolTipText(FText::FromString(TEXT("They have given notice. Ask once a day: trust helps, trouble weighs. Putting the cause right always works.")));
		KeepButton->SetToolTipText(FText::FromString(TEXT("Heads of department move people who stand idle to work that is short. Never somebody whose job you chose.")));
		FoodButton->SetToolTipText(FText::FromString(TEXT("Give one food item. Up to two food gifts per day.")));

		ChatButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleChat);
		FoodButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleFood);
		NeedButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleNeed);
		JoinButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleJoin);
		FollowButton->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleFollow);
		WaitButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleWait);
		ResumeButton->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleResume);
		RoleButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleRole);
		StayButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleStay);
		KeepButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleKeep);
		LensButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleLens);
		ByeButton   ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleBye);
	}
	return Super::RebuildWidget();
}

void UQRColonistTalkWidget::Bind(AQRNPCColonist* InColonist)
{
	Colonist = InColonist;
	if (!InColonist) return;

	// Opening line, local only (no trust change until "Who are you?").
	if (UQRMissionSheetWidget::NoteOf(this, InColonist))
	{
		ShowReply(NSLOCTEXT("QR", "TalkHelloAsks", "\"Have you got a minute? There is something I have to ask you.\""));
	}
	else if (InColonist->bRecruited)
	{
		ShowReply(NSLOCTEXT("QR", "TalkHelloMember", "\"Need something?\""));
	}
	else if (InColonist->bNeedMet)
	{
		ShowReply(NSLOCTEXT("QR", "TalkHelloFriend", "\"Good to see you again.\""));
	}
	else
	{
		ShowReply(NSLOCTEXT("QR", "TalkHelloStranger",
			"They watch you warily. Another survivor of the wreck, by the look of it."));
	}
	RefreshStatus();
}

void UQRColonistTalkWidget::ShowReply(const FText& Reply)
{
	if (ReplyText && !Reply.IsEmpty())
	{
		ReplyText->SetText(Reply);
		if (ReplyScroll) ReplyScroll->ScrollToStart();
	}
	RefreshStatus();
}

void UQRColonistTalkWidget::RefreshStatus()
{
	const AQRNPCColonist* C = Colonist.Get();
	if (!C) return;

	// The order travels with the villager; a guest has no brain state to ask.
	const UQRNPCBrainComponent* Brain = C->HasAuthority() ? C->Brain.Get() : nullptr;
	const bool bFollow = Brain ? Brain->IsFollowing() : C->OrderNote==1;
	const bool bWait = Brain ? Brain->IsHolding() : C->OrderNote==2;
	const bool bReady = C->CanJoinNow();
	auto Write = [](UTextBlock* Target, const FText& Value)
	{
		if (Target && !Target->GetText().EqualTo(Value)) Target->SetText(Value);
	};
	const FQRQuestNote* Asks = UQRMissionSheetWidget::NoteOf(this, C);
	QuestAsked = Asks ? Asks->Id : FName();
	QRTalkMenu::Show(QuestButton, Asks != nullptr);
	if (Asks) Write(QuestLabel, FText::Format(NSLOCTEXT("QR", "TalkQuest", "\"{0}\"  -  hear what this is about"), FText::FromString(Asks->Title)));
	Write(NameText,C->DisplayName);
	Write(Identity,C->bRecruited
		? FText::Format(NSLOCTEXT("QR","MemberRole","COLONY    /    {0}"),C->GetRoleLabel())
		: NSLOCTEXT("QR","WreckSurvivor","SURVIVOR"));
	const FText Order = bFollow ? NSLOCTEXT("QR","TalkOrdFollow","Following you.")
		: bWait ? NSLOCTEXT("QR","TalkOrdWait","Waiting where you left them.")
		: FText::GetEmpty();
	if (TrustBar)
	{
		TrustBar->SetPercent(C->bRecruited ? 1.f : QRMenuState::Trust(C->Rapport,C->RecruitRapportNeeded));
		TrustBar->SetFillColorAndOpacity(bReady || C->bRecruited ? QRFieldUI::Ice : QRFieldUI::Dawn);
	}
	QRTalkMenu::Show(TrustLabel,!C->bRecruited);
	if (C->bRecruited)
	{
		Write(StatusText,FText::FromString(C->Profile()+TEXT("\n")+QRPeople::Meaning(*C)+TEXT("\n")+QRTalkMenu::Creed(*C)+
			(Order.IsEmpty() ? FString() : FString(TEXT("\n"))+Order.ToString())));
	}
	else
	{
		Write(TrustLabel,FText::Format(NSLOCTEXT("QR","TalkTrust","Trust    {0} / {1}    •    {2}"),
			FText::AsNumber(FMath::RoundToInt(C->Rapport)),FText::AsNumber(FMath::RoundToInt(C->RecruitRapportNeeded)),
			bReady ? NSLOCTEXT("QR","CanRecruit","Ready to join") : NSLOCTEXT("QR","AwaitTrust","Building trust")));
		const FText NeedLine = C->bNeedMet ? NSLOCTEXT("QR","TalkNeedMet","You helped them.")
			: FText::Format(NSLOCTEXT("QR","TalkNeedLine","Needs {0}."),C->GetNeedLabel());
		Write(StatusText,FText::FromString(C->Profile()+TEXT("\n")+QRPeople::Meaning(*C)+TEXT("\n")+QRTalkMenu::Creed(*C)+TEXT("\n")+NeedLine.ToString()+TEXT(" ")+Order.ToString()));
	}
	QRTalkMenu::Show(NeedButton, !C->bRecruited && !C->bNeedMet);
	Write(NeedLabel,FText::Format(NSLOCTEXT("QR","TalkGiveNeed","Give them {0}"),C->GetNeedLabel()));
	QRTalkMenu::Show(JoinButton,!C->bRecruited);
	Write(JoinLabel,bReady ? NSLOCTEXT("QR","TalkJoinReady","Join my camp")
		: NSLOCTEXT("QR","AskRecruit","Ask about joining my camp"));
	if (JoinButton && LastJoinState!=int32(bReady))
	{
		QRFieldUI::Style(JoinButton,bReady ? QRFieldUI::Action : QRFieldUI::Well);
		LastJoinState = int32(bReady);
	}
	QRTalkMenu::Show(RoleButton,C->bRecruited && !C->Leads());
	QRTalkMenu::Show(StayButton,C->bRecruited && C->GaveNotice());
	const AQRCharacter* Asking = Cast<AQRCharacter>(GetOwningPlayerPawn());
	QRTalkMenu::Show(LensButton,Asking && Asking->Eyepiece && Asking->Eyepiece->CanAsk(C));
	QRTalkMenu::Show(KeepButton,C->bRecruited && !C->Leads());
	Write(KeepLabel,C->Career.bJobFixed ? NSLOCTEXT("QR","TalkJobFree","You chose this job    /    Let the heads decide")
		: NSLOCTEXT("QR","TalkJobKeep","The heads may move them    /    Keep this job"));
	QRTalkMenu::Show(FollowButton,!C->Leads());
	QRTalkMenu::Show(WaitButton,!C->Leads());
	Write(RoleLabel,FText::Format(NSLOCTEXT("QR","TalkRoleNew","Change job    /    {0}"),C->GetRoleLabel()));
	QRTalkMenu::Show(ResumeButton,!C->Leads() && (bFollow || bWait));
}

FReply UQRColonistTalkWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey()!=EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry,Key);
	if (!Key.IsRepeat()) HandleBye();
	return FReply::Handled();
}

void UQRColonistTalkWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	RefreshAccum += InDeltaTime;
	if (RefreshAccum < 0.25f) return;
	RefreshAccum = 0.0f;

	const AQRNPCColonist* C = Colonist.Get();
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (!C || C->IsColonistDead() || !Me || (Me->Survival && Me->Survival->bIsDead) ||
		FVector::Dist(C->GetActorLocation(), Me->GetActorLocation()) > QRTalkMenu::LeaveDistanceCm)
	{
		Close();
		return;
	}
	RefreshStatus();
}

void UQRColonistTalkWidget::Send(uint8 Cmd)
{
	QRUISound::PlayClick(this);
	AQRCharacter* Ch = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (Ch && Colonist.IsValid())
	{
		Ch->RequestColonistTalk(Colonist.Get(), Cmd);
	}
}

void UQRColonistTalkWidget::HandleChat()   { Send(static_cast<uint8>(EQRColonistTalkCmd::Chat)); }
void UQRColonistTalkWidget::HandleFood()   { Send(static_cast<uint8>(EQRColonistTalkCmd::GiveFood)); }
void UQRColonistTalkWidget::HandleNeed()   { Send(static_cast<uint8>(EQRColonistTalkCmd::GiveNeed)); }
void UQRColonistTalkWidget::HandleJoin()   { Send(static_cast<uint8>(EQRColonistTalkCmd::Join)); }
void UQRColonistTalkWidget::HandleFollow() { Send(static_cast<uint8>(EQRColonistTalkCmd::Follow)); }
void UQRColonistTalkWidget::HandleWait()   { Send(static_cast<uint8>(EQRColonistTalkCmd::Wait)); }
void UQRColonistTalkWidget::HandleResume() { Send(static_cast<uint8>(EQRColonistTalkCmd::Resume)); }
void UQRColonistTalkWidget::HandleRole()   { Send(static_cast<uint8>(EQRColonistTalkCmd::NextRole)); }
void UQRColonistTalkWidget::HandleStay()   { Send(static_cast<uint8>(EQRColonistTalkCmd::Stay)); }
void UQRColonistTalkWidget::HandleKeep()   { Send(static_cast<uint8>(EQRColonistTalkCmd::KeepJob)); }
void UQRColonistTalkWidget::HandleBye()    { QRUISound::PlayClick(this); Close(); }

void UQRColonistTalkWidget::HandleLens()
{
	QRUISound::PlayClick(this);
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (Me && Me->Eyepiece && Colonist.IsValid()) Me->Eyepiece->AskToFit(Colonist.Get());
}

void UQRColonistTalkWidget::HandleQuest()
{
	QRUISound::PlayClick(this);
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const FName About = QuestAsked;
	Close();   // the sheet takes its place
	UQRMissionSheetWidget::Open(Me, About);
}

void UQRColonistTalkWidget::Close()
{
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
