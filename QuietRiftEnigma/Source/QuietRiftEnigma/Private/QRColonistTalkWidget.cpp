#include "QRColonistTalkWidget.h"
#include "QRNPCColonist.h"
#include "QRNPCBrainComponent.h"
#include "QRCharacter.h"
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

namespace
{
	// Walk this far away and the conversation ends by itself.
	constexpr float QRTalkLeaveDistanceCm = 800.0f;

	void QRSetFontSize(UTextBlock* T, int32 Size)
	{
		if (!T) return;
		FSlateFontInfo Font = T->GetFont();
		Font.Size = Size;
		T->SetFont(Font);
	}

	void QRShow(UWidget* W, bool bShow)
	{
		if (W) W->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

UQRColonistTalkWidget::UQRColonistTalkWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

UButton* UQRColonistTalkWidget::AddOption(UVerticalBox* Column, const FText& Label, TObjectPtr<UTextBlock>* OutLabel)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	B->SetBackgroundColor(FLinearColor(0.16f, 0.17f, 0.15f, 0.92f));
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Label);
	T->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.92f, 0.86f, 1.0f)));
	QRSetFontSize(T, 14);
	B->AddChild(T);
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

		// Right of centre, clear of the crosshair and the hotbar. Fixed
		// width so the wrapped reply text has a width to wrap at.
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(440.0f);
		if (UCanvasPanelSlot* PS = Canvas->AddChildToCanvas(Width))
		{
			PS->SetAnchors(FAnchors(0.5f, 0.5f));
			PS->SetAlignment(FVector2D(0.0f, 0.5f));
			PS->SetOffsets(FMargin(90.0f, 0.0f, 0.0f, 0.0f));
			PS->SetAutoSize(true);
		}
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.02f, 0.025f, 0.02f, 0.86f));
		Panel->SetPadding(FMargin(20.0f));
		Width->AddChild(Panel);

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);

		NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameText->SetColorAndOpacity(FSlateColor(FLinearColor(0.88f, 0.84f, 0.62f, 1.0f)));
		QRSetFontSize(NameText, 20);
		Column->AddChildToVerticalBox(NameText);

		StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		StatusText->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 0.7f, 0.66f, 1.0f)));
		StatusText->SetAutoWrapText(true);
		QRSetFontSize(StatusText, 12);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(StatusText))
		{
			S->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 8.0f));
		}

		ReplyText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ReplyText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		ReplyText->SetAutoWrapText(true);
		QRSetFontSize(ReplyText, 15);
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(ReplyText))
		{
			S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
		}

		ChatButton   = AddOption(Column, NSLOCTEXT("QR", "TalkChat",   "Who are you?"));
		FoodButton   = AddOption(Column, NSLOCTEXT("QR", "TalkFood",   "Give food"));
		NeedButton   = AddOption(Column, FText::GetEmpty(), &NeedLabel);
		JoinButton   = AddOption(Column, NSLOCTEXT("QR", "TalkJoin",   "Join my camp"), &JoinLabel);
		FollowButton = AddOption(Column, NSLOCTEXT("QR", "TalkFollow", "Follow me"));
		WaitButton   = AddOption(Column, NSLOCTEXT("QR", "TalkWait",   "Wait here"));
		ResumeButton = AddOption(Column, NSLOCTEXT("QR", "TalkResume", "Back to your routine"));
		RoleButton   = AddOption(Column, FText::GetEmpty(), &RoleLabel);
		ByeButton    = AddOption(Column, NSLOCTEXT("QR", "TalkBye",    "Goodbye"));

		ChatButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleChat);
		FoodButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleFood);
		NeedButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleNeed);
		JoinButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleJoin);
		FollowButton->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleFollow);
		WaitButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleWait);
		ResumeButton->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleResume);
		RoleButton  ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleRole);
		ByeButton   ->OnClicked.AddDynamic(this, &UQRColonistTalkWidget::HandleBye);
	}
	return Super::RebuildWidget();
}

void UQRColonistTalkWidget::Bind(AQRNPCColonist* InColonist)
{
	Colonist = InColonist;
	if (!InColonist) return;

	// Opening line, local only (no trust change until "Who are you?").
	if (InColonist->bRecruited)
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
	if (ReplyText && !Reply.IsEmpty()) ReplyText->SetText(Reply);
	RefreshStatus();
}

void UQRColonistTalkWidget::RefreshStatus()
{
	const AQRNPCColonist* C = Colonist.Get();
	if (!C) return;

	if (NameText)
	{
		NameText->SetText(C->bRecruited
			? FText::Format(NSLOCTEXT("QR", "TalkNameMember", "{0}  -  {1}"), C->DisplayName, C->GetRoleLabel())
			: FText::Format(NSLOCTEXT("QR", "TalkNameStranger", "{0}  -  survivor"), C->DisplayName));
	}

	const UQRNPCBrainComponent* Brain = C->Brain;
	const FText Orders = (Brain && Brain->IsFollowing()) ? NSLOCTEXT("QR", "TalkOrdFollow", "Following you.")
		: (Brain && Brain->IsHolding()) ? NSLOCTEXT("QR", "TalkOrdWait", "Waiting where you left them.")
		: FText::GetEmpty();

	if (StatusText)
	{
		if (C->bRecruited)
		{
			StatusText->SetText(FText::Format(NSLOCTEXT("QR", "TalkStatusMember",
				"Colony member. {0}"), Orders));
		}
		else
		{
			const FText NeedLine = C->bNeedMet
				? NSLOCTEXT("QR", "TalkNeedMet", "You helped them.")
				: FText::Format(NSLOCTEXT("QR", "TalkNeedLine", "Needs {0}."), C->GetNeedLabel());
			StatusText->SetText(FText::Format(NSLOCTEXT("QR", "TalkStatusStranger",
				"Trust {0} / {1}.  {2}  {3}"),
				FText::AsNumber(FMath::RoundToInt(C->Rapport)),
				FText::AsNumber(FMath::RoundToInt(C->RecruitRapportNeeded)),
				NeedLine, Orders));
		}
	}

	QRShow(NeedButton, !C->bRecruited && !C->bNeedMet);
	if (NeedLabel)
	{
		NeedLabel->SetText(FText::Format(NSLOCTEXT("QR", "TalkGiveNeed", "Give them {0}"), C->GetNeedLabel()));
	}
	QRShow(JoinButton, !C->bRecruited);
	if (JoinLabel)
	{
		JoinLabel->SetText(C->CanJoinNow()
			? NSLOCTEXT("QR", "TalkJoinReady", "Join my camp")
			: NSLOCTEXT("QR", "TalkJoinNotYet", "Join my camp (they don't trust you yet)"));
	}
	QRShow(RoleButton, C->bRecruited);
	if (RoleLabel)
	{
		RoleLabel->SetText(FText::Format(NSLOCTEXT("QR", "TalkRole", "Change job (now: {0})"), C->GetRoleLabel()));
	}
	QRShow(ResumeButton, Brain && (Brain->IsFollowing() || Brain->IsHolding()));
}

void UQRColonistTalkWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	RefreshAccum += InDeltaTime;
	if (RefreshAccum < 0.25f) return;
	RefreshAccum = 0.0f;

	const AQRNPCColonist* C = Colonist.Get();
	const APawn* Me = GetOwningPlayerPawn();
	if (!C || C->IsColonistDead() || !Me ||
		FVector::Dist(C->GetActorLocation(), Me->GetActorLocation()) > QRTalkLeaveDistanceCm)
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
void UQRColonistTalkWidget::HandleBye()    { QRUISound::PlayClick(this); Close(); }

void UQRColonistTalkWidget::Close()
{
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
