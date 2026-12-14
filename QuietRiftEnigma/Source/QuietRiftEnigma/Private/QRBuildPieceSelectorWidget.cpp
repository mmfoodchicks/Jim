#include "QRBuildPieceSelectorWidget.h"
#include "QRFieldUI.h"
#include "QRBuildModeComponent.h"
#include "QRBuildTypes.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Engine/DataTable.h"
#include "GameFramework/PlayerController.h"

UQRBuildPieceButton::UQRBuildPieceButton()
{
	OnClicked.AddDynamic(this, &UQRBuildPieceButton::HandleClicked);
}

void UQRBuildPieceButton::HandleClicked()
{
	QRUISound::PlayConfirm(this);
	if (TargetBuild.IsValid() && !PieceId.IsNone())
	{
		TargetBuild->SelectPiece(PieceId);
	}
	// Dismiss the picker. Build mode stays active; the bench's Build...
	// button (or a held BLD_ item) shows it again.
	if (UQRBuildPieceSelectorWidget* Sel = Cast<UQRBuildPieceSelectorWidget>(OwningWidget.Get()))
	{
		Sel->CloseAndReturnToGame();
	}
	else if (OwningWidget.IsValid())
	{
		OwningWidget->RemoveFromParent();
	}
}


UQRBuildPieceSelectorWidget::UQRBuildPieceSelectorWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRBuildPieceSelectorWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		UBorder* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,408,584,HAlign_Right);
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);

		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TitleText->SetText(FText::FromString(TEXT("Build Pieces")));
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		{
			FSlateFontInfo Font = TitleText->GetFont();
			Font.Size = 22;
			TitleText->SetFont(Font);
		}
		UVerticalBoxSlot* TS = Column->AddChildToVerticalBox(TitleText);
		if (TS) TS->SetPadding(FMargin(0, 0, 0, 12));

		List = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		UVerticalBoxSlot* LS = Column->AddChildToVerticalBox(List);
		if (LS) LS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		QRFieldUI::Style(CloseButton,QRFieldUI::Action);
		UTextBlock* CT = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		CT->SetText(FText::FromString(TEXT("Close")));
		CT->SetJustification(ETextJustify::Center);
		CT->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		CloseButton->AddChild(CT);
		UVerticalBoxSlot* CBS = Column->AddChildToVerticalBox(CloseButton);
		if (CBS) CBS->SetPadding(FMargin(0, 12, 0, 0));
		CloseButton->OnClicked.AddDynamic(this, &UQRBuildPieceSelectorWidget::HandleClose);
	}
	return Super::RebuildWidget();
}

void UQRBuildPieceSelectorWidget::Bind(UQRBuildModeComponent* InBuild)
{
	Build = InBuild;
	RebuildList();
}

void UQRBuildPieceSelectorWidget::RebuildList()
{
	if (!List) return;
	List->ClearChildren();
	if (!Build || !Build->PieceCatalog) return;

	for (const TPair<FName, uint8*>& Pair : Build->PieceCatalog->GetRowMap())
	{
		const FQRBuildPieceRow* Row = reinterpret_cast<const FQRBuildPieceRow*>(Pair.Value);
		if (!Row) continue;
		FString Display = Row->DisplayName.IsEmpty()
			? Pair.Key.ToString()
			: Row->DisplayName.ToString();

		// Research-locked pieces (crafting stations) stay listed so the
		// player can see what research opens them, but can't be picked.
		FText LockReason;
		const bool bUnlocked = Build->IsPieceUnlocked(Pair.Key, LockReason);
		if (!bUnlocked)
		{
			Display += FString::Printf(TEXT("  (%s)"), *LockReason.ToString());
		}

		UQRBuildPieceButton* Btn = WidgetTree->ConstructWidget<UQRBuildPieceButton>(UQRBuildPieceButton::StaticClass());
		QRFieldUI::Style(Btn,QRFieldUI::Action);
		Btn->PieceId      = Pair.Key;
		Btn->TargetBuild  = Build;
		Btn->OwningWidget = this;

		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(FText::FromString(Display));
		Label->SetJustification(ETextJustify::Left);
		Label->SetColorAndOpacity(FSlateColor(bUnlocked ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f)));
		Btn->AddChild(Label);
		Btn->SetIsEnabled(bUnlocked);

		List->AddChild(Btn);
	}
}

void UQRBuildPieceSelectorWidget::HandleClose()
{
	QRUISound::PlayClick(this);
	CloseAndReturnToGame();
}

void UQRBuildPieceSelectorWidget::CloseAndReturnToGame()
{
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
