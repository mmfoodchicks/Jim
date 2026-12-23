#include "QRMountHusbandryNameWidget.h"
#include "QRMountHusbandryComponent.h"
#include "QRCharacter.h"
#include "QRFieldMenu.h"
#include "QRSurvivalComponent.h"
#include "QRUIInput.h"
#include "QRUISound.h"
#include "QRWildlifeBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace QRNameSheet
{
	constexpr double LeaveCm = 900.0;   // the animal or the person walked off
	constexpr int32 Layer = 150;        // as the talk panel
}

UQRMountHusbandryNameWidget::UQRMountHusbandryNameWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

void UQRMountHusbandryNameWidget::Open(AQRCharacter* Me, AQRWildlifeBase* Animal)
{
	APlayerController* PC = Me ? Cast<APlayerController>(Me->GetController()) : nullptr;
	if (!Animal || !PC || !PC->IsLocalController() || Me->GetTopOpenModal()) return;
	UQRMountHusbandryNameWidget* Panel = CreateWidget<UQRMountHusbandryNameWidget>(PC, UQRMountHusbandryNameWidget::StaticClass());
	if (!Panel) return;
	Panel->Beast = Animal;
	Panel->AddToViewport(QRNameSheet::Layer);
	// Straight into the line, so the next key is the first letter.
	QRUIInput::EnterUI(PC, Panel);
	if (Panel->NameBox) Panel->NameBox->SetUserFocus(PC);
}

TSharedRef<SWidget> UQRMountHusbandryNameWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		// A click beside the sheet must not fire the gun in hand.
		Canvas->SetVisibility(ESlateVisibility::Visible);

		UBorder* Panel = QRFieldUI::Sheet(WidgetTree, Canvas, 420, 214, HAlign_Center, 22);
		UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Body);
		const AQRWildlifeBase* Animal = Beast.Get();
		const UQRMountHusbandryComponent* Care = Animal ? Animal->FindComponentByClass<UQRMountHusbandryComponent>() : nullptr;
		QRFieldMenu::Wrap(WidgetTree, Body, Animal ? Animal->SpeciesDisplayName.ToString().ToUpper() : FString(), 11, QRFieldUI::Ice, 3, 145);
		QRFieldMenu::Wrap(WidgetTree, Body, TEXT("What do you call it?"), 22, QRFieldUI::Paper, 8);
		const FString Now = Care && !Care->MountName.IsEmpty() ? TEXT("Now ") + Care->MountName : FString(TEXT("A short name"));
		NameBox = QRFieldMenu::SearchBox(WidgetTree, Body, *Now);
		NameBox->OnTextCommitted.AddDynamic(this, &UQRMountHusbandryNameWidget::HandleCommitted);

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Body->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 8, 0, 0));
		QRFieldMenu::Control(WidgetTree, Row, TEXT("Give the name"), QRFieldUI::Action)->OnClicked.AddDynamic(this, &UQRMountHusbandryNameWidget::Give);
		QRFieldMenu::Control(WidgetTree, Row, TEXT("Leave it"), QRFieldUI::Well)->OnClicked.AddDynamic(this, &UQRMountHusbandryNameWidget::Close);
	}
	return Super::RebuildWidget();
}

FReply UQRMountHusbandryNameWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Key)
{
	if (Key.GetKey() != EKeys::Escape) return Super::NativeOnPreviewKeyDown(Geometry, Key);
	if (!Key.IsRepeat()) Close();
	return FReply::Handled();
}

void UQRMountHusbandryNameWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const AQRWildlifeBase* Animal = Beast.Get();
	const AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	if (!Animal || Animal->IsDead() || !Me || !Me->Survival || Me->Survival->bIsDead ||
		FVector::Dist(Animal->GetActorLocation(), Me->GetActorLocation()) > QRNameSheet::LeaveCm) Close();
}

void UQRMountHusbandryNameWidget::HandleCommitted(const FText& /*Text*/, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter) Give();
}

void UQRMountHusbandryNameWidget::Give()
{
	AQRCharacter* Me = Cast<AQRCharacter>(GetOwningPlayerPawn());
	const FString Typed = NameBox ? NameBox->GetText().ToString().TrimStartAndEnd() : FString();
	if (Me && Beast.IsValid() && !Typed.IsEmpty())
	{
		QRUISound::PlayClick(this);
		Me->RequestNameAnimal(Beast.Get(), Typed);
	}
	Close();
}

void UQRMountHusbandryNameWidget::Close()
{
	if (!IsInViewport()) return;   // Enter also takes the focus away
	APlayerController* PC = GetOwningPlayer();
	RemoveFromParent();
	QRUIInput::ReturnToGame(PC);
}
