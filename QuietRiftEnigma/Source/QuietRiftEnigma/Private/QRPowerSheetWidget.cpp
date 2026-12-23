#include "QRPowerSheetWidget.h"
#include "QRFieldMenu.h"
#include "QRCharacter.h"
#include "QRColonyBoardComponent.h"
#include "QRPowerNote.h"
#include "QRPowerPiece.h"
#include "QRSurvivalComponent.h"
#include "QRUIInput.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace QRPowerSheet
{
	constexpr float LeaveCm = 800.0f;   // walk this far away and the sheet closes
	constexpr int32 Layer = 226;

	// One sheet a screen: the same key that opened it closes it.
	static TWeakObjectPtr<UQRPowerSheetWidget> Up;

	static uint32 StateOf(const TArray<FQRGridNote>& Grids, int32 First)
	{
		uint32 Out = HashCombine(uint32(Grids.Num()), uint32(First));
		auto Take = [&Out](const TArray<FString>& Lines)
		{
			Out = HashCombine(Out, uint32(Lines.Num()));
			for (const FString& Line : Lines) Out = HashCombine(Out, GetTypeHash(Line));
		};
		for (const FQRGridNote& Note : Grids)
		{
			Out = HashCombine(Out, uint32(Note.State));
			Out = HashCombine(Out, GetTypeHash(Note.Sum));
			Out = HashCombine(Out, GetTypeHash(Note.Stored));
			Take(Note.Makes);
			Take(Note.Needs);
			Take(Note.Dark);
			Take(Note.Help);
		}
		return Out;
	}
}

UQRPowerSheetWidget::UQRPowerSheetWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

void UQRPowerSheetWidget::Open(AQRCharacter* Me, const AQRPowerPiece* Piece)
{
	APlayerController* PC = Me ? Cast<APlayerController>(Me->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || !Piece) return;
	if (UQRPowerSheetWidget* Have = QRPowerSheet::Up.Get(); Have && Have->IsInViewport())
	{
		Have->Close();
		return;
	}
	if (Me->GetTopOpenModal() || !UQRColonyBoardComponent::Get(Me)) return;
	UQRPowerSheetWidget* Panel = CreateWidget<UQRPowerSheetWidget>(PC, UQRPowerSheetWidget::StaticClass());
	if (!Panel) return;
	QRPowerSheet::Up = Panel;
	Panel->From = Piece;
	Panel->AddToViewport(QRPowerSheet::Layer);
	Panel->Fill();
	QRUIInput::EnterUI(PC, Panel);
}

TSharedRef<SWidget> UQRPowerSheetWidget::RebuildWidget()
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
		QRFieldMenu::Wrap(WidgetTree, Body, TEXT("POWER"), 11, QRFieldUI::Ice, 3, 145);
		TitleText = QRFieldMenu::Wrap(WidgetTree, Body, TEXT(""), 22, QRFieldUI::Paper, 8);

		UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		Body->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Book = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Scroll->AddChild(Book);

		Body->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree, QRFieldUI::Action, 1))->SetPadding(FMargin(0, 8, 0, 2));
		UButton* Leave = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		QRFieldUI::Style(Leave, QRFieldUI::Action);
		UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Caption->SetText(NSLOCTEXT("QR", "PowerSheetClose", "Close"));
		QRFieldUI::Type(Caption, 13, QRFieldUI::Paper);
		CastChecked<UButtonSlot>(Leave->AddChild(Caption))->SetHorizontalAlignment(HAlign_Fill);
		Leave->OnClicked.AddDynamic(this, &UQRPowerSheetWidget::Close);
		Body->AddChildToVerticalBox(Leave)->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UQRPowerSheetWidget::List(const TCHAR* Caption, const TArray<FString>& Lines, const FLinearColor& Tint)
{
	if (Lines.IsEmpty()) return;
	UTextBlock* Head = QRFieldUI::Line(WidgetTree, Book, Caption, 10, QRFieldUI::Ice, 145);
	CastChecked<UVerticalBoxSlot>(Head->Slot)->SetPadding(FMargin(0, 9, 0, 2));
	for (const FString& Line : Lines) QRFieldMenu::Wrap(WidgetTree, Book, Line, 13, Tint, 2);
}

void UQRPowerSheetWidget::Page(const FQRGridNote& Note, const FString& Title)
{
	const QRPower::State Now = QRPower::State(Note.State);
	const bool bGood = Now == QRPower::State::Powered;
	Book->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree, QRFieldUI::Action, 1))->SetPadding(FMargin(0, 6, 0, 6));
	QRFieldMenu::Wrap(WidgetTree, Book, Title, 16, bGood ? QRFieldUI::Paper : QRFieldUI::Dawn, 2);
	if (Now != QRPower::State::Unplugged)
	{
		QRFieldMenu::Wrap(WidgetTree, Book, Note.Sum, 13, QRFieldUI::Paper, 2);
		QRFieldMenu::Wrap(WidgetTree, Book, TEXT("Stored: ") + Note.Stored, 13, QRFieldUI::Paper, 3);
		if (Note.bBanks)
		{
			USizeBox* Gauge = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Gauge->SetHeightOverride(5);
			UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			Bar->SetPercent(float(Note.BankPercent) / 100.0f);
			Bar->SetFillColorAndOpacity(Note.BankPercent < 25 ? QRFieldUI::Dawn : QRFieldUI::Ice);
			Gauge->SetContent(Bar);
			Book->AddChildToVerticalBox(Gauge);
		}
	}
	List(TEXT("STANDS STILL FOR WANT OF POWER"), Note.Dark, QRFieldUI::Dawn);
	List(TEXT("WHAT WOULD HELP"), Note.Help, QRFieldUI::Paper);
	List(TEXT("MAKES"), Note.Makes, QRFieldUI::Soft);
	List(TEXT("NEEDS"), Note.Needs, QRFieldUI::Soft);
}

void UQRPowerSheetWidget::Fill()
{
	const UQRColonyBoardComponent* Board = UQRColonyBoardComponent::Get(this);
	const AQRPowerPiece* Piece = From.Get();
	if (!Board || !Piece || !Book) return;
	const TArray<FQRGridNote>& Grids = Board->Grids;
	// The grid of the piece in front of the player first; a lamp on no line
	// shows the last page, where all of those are named.
	int32 First = Piece->GridNumber > 0 ? int32(Piece->GridNumber) - 1 : Grids.Num() - 1;
	if (!Grids.IsValidIndex(First)) First = 0;
	const uint32 Now = QRPowerSheet::StateOf(Grids, First);
	if (Now == ShownState && Book->GetChildrenCount() > 0) return;
	ShownState = Now;

	int32 Lines = 0, Short = 0;
	for (const FQRGridNote& Note : Grids)
	{
		const QRPower::State Is = QRPower::State(Note.State);
		if (Is == QRPower::State::Unplugged) continue;
		++Lines;
		if (Is != QRPower::State::Powered) ++Short;
	}
	TitleText->SetText(FText::FromString(Lines == 0 ? FString(TEXT("There is no grid yet"))
		: Short == 0 ? (Lines == 1 ? FString(TEXT("The grid has its power")) : FString::Printf(TEXT("All %d grids have their power"), Lines))
		: Lines == 1 ? FString(TEXT("The grid is short")) : FString::Printf(TEXT("%d of %d grids are short"), Short, Lines)));

	Book->ClearChildren();
	const APawn* Me = GetOwningPlayerPawn();
	for (int32 Turn = 0; Turn < Grids.Num(); ++Turn)
	{
		const int32 Index = Turn == 0 ? First : Turn <= First ? Turn - 1 : Turn;
		const FQRGridNote& Note = Grids[Index];
		const QRPower::State Is = QRPower::State(Note.State);
		FString Title = TEXT("On no grid");
		if (Is != QRPower::State::Unplugged)
		{
			Title = FString::Printf(TEXT("Grid %d: %s"), Index + 1, ANSI_TO_TCHAR(QRPower::StateWord(Is)));
			if (Index == First) Title += TEXT("   /   this one");
			else if (Me) Title += FString::Printf(TEXT("   /   %d m from here"), FMath::RoundToInt32(FVector::Dist(Note.At, Me->GetActorLocation()) / 100.0));
		}
		Page(Note, Title);
	}
	if (Grids.IsEmpty())
		QRFieldMenu::Wrap(WidgetTree, Book, TEXT("A generator, solar array, wind spire, battery bank or relay starts one. Lamps, heaters and benches within 12 m plug in."), 13, QRFieldUI::Paper);
}

void UQRPowerSheetWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshIn -= InDeltaTime;
	if (RefreshIn > 0.0f) return;
	RefreshIn = 0.5f;
	const AQRPowerPiece* Piece = From.Get();
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (!Piece || !Me || (Me->Survival && Me->Survival->bIsDead)
		|| FVector::Dist(Piece->GetActorLocation(), Me->GetActorLocation()) > QRPowerSheet::LeaveCm)
	{
		Close();
		return;
	}
	Fill();
}

FReply UQRPowerSheetWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey() != EKeys::Escape && !QRKeys::Is(EQRKey::Interact, Key.GetKey())) return Super::NativeOnPreviewKeyDown(Geometry, Key);
	if (!Key.IsRepeat()) Close();
	return FReply::Handled();
}

void UQRPowerSheetWidget::Close()
{
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
