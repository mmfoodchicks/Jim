#include "QRMissionHUDWidget.h"
#include "QRFieldUI.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "QRMissionDirector.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

TSharedRef<SWidget> UQRMissionHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(QRFieldUI::Glass);
		Panel->SetPadding(FMargin(16,12));
		QRFieldUI::Dock(WidgetTree,Canvas,Panel,QRFieldGeometry::Objectives,HAlign_Right,VAlign_Top);

		MissionList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Limit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetWidthOverride(310);
		Limit->SetContent(MissionList);
		Panel->SetContent(Limit);
		Refresh();
	}
	return Super::RebuildWidget();
}

void UQRMissionHUDWidget::Bind(UQRMissionDirector* InDirector)
{
	if (Director)
	{
		Director->OnMissionIssued.RemoveDynamic(this,    &UQRMissionHUDWidget::HandleIssued);
		Director->OnMissionCompleted.RemoveDynamic(this, &UQRMissionHUDWidget::HandleCompleted);
		Director->OnMissionProgress.RemoveDynamic(this,  &UQRMissionHUDWidget::HandleProgress);
	}
	Director = InDirector;
	if (Director)
	{
		Director->OnMissionIssued.AddDynamic(this,    &UQRMissionHUDWidget::HandleIssued);
		Director->OnMissionCompleted.AddDynamic(this, &UQRMissionHUDWidget::HandleCompleted);
		Director->OnMissionProgress.AddDynamic(this,  &UQRMissionHUDWidget::HandleProgress);
	}
	Refresh();
}

void UQRMissionHUDWidget::NativeDestruct()
{
	if (Director)
	{
		Director->OnMissionIssued.RemoveDynamic(this,    &UQRMissionHUDWidget::HandleIssued);
		Director->OnMissionCompleted.RemoveDynamic(this, &UQRMissionHUDWidget::HandleCompleted);
		Director->OnMissionProgress.RemoveDynamic(this,  &UQRMissionHUDWidget::HandleProgress);
		Director = nullptr;
	}
	Super::NativeDestruct();
}

void UQRMissionHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	DistanceRefreshAccum += InDeltaTime;
	if (DistanceRefreshAccum >= 1.0f)
	{
		DistanceRefreshAccum = 0.0f;
		Refresh();
	}
}

void UQRMissionHUDWidget::HandleIssued(FName)            { Refresh(); }
void UQRMissionHUDWidget::HandleCompleted(FName)         { Refresh(); }
void UQRMissionHUDWidget::HandleProgress(FName, int32)   { Refresh(); }

void UQRMissionHUDWidget::Refresh()
{
	if (!MissionList) return;
	const int32 Count = Director ? Director->ActiveMissions.Num() : 0;
	SetVisibility(Count ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	// Reuse the rows on the one-second distance refresh. Mission IDs
	// can change without the number of objectives changing.
	if (Names.Num()!=Count)
	{
		MissionList->ClearChildren();
		Names.Reset();
		Readouts.Reset();
		if (!Count) return;
		QRFieldUI::Line(WidgetTree,MissionList,TEXT("MISSIONS"),11,QRFieldUI::Dawn,180,7);
		MissionList->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,FLinearColor(.14f,.30f,.35f),1));
		for (int32 I=0; I<Count; ++I)
		{
			auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			MissionList->AddChildToVerticalBox(Row)->SetPadding(FMargin(0,8,0,1));
			auto* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(NameLabel,13,QRFieldUI::Paper);
			NameLabel->SetAutoWrapText(true);
			auto* TitleSlot = Row->AddChildToHorizontalBox(NameLabel);
			TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TitleSlot->SetPadding(FMargin(0,0,10,0));
			Names.Add(NameLabel);
			auto* Readout = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Readout,12,QRFieldUI::Ice);
			Readout->SetJustification(ETextJustify::Right);
			Row->AddChildToHorizontalBox(Readout)->SetVerticalAlignment(VAlign_Top);
			Readouts.Add(Readout);
		}
	}

	for (int32 I=0; I<Count; ++I)
	{
		const FQRActiveMission& M = Director->ActiveMissions[I];
		FText Name = FText::FromName(M.MissionId);
		if (Director->MissionTemplateTable)
		{
			const auto* Row = Director->MissionTemplateTable->FindRow<FQRMissionTemplateRow>(
				M.MissionId,TEXT("QRMissionHUD"),false);
			if (Row && !Row->DisplayName.IsEmpty()) Name = Row->DisplayName;
		}
		if (!Names[I]->GetText().EqualTo(Name)) Names[I]->SetText(Name);
		FString Info = FString::Printf(TEXT("%d / %d"),M.CurrentProgress,M.TargetQuantity);
		if (M.bHasTargetLocation && M.Family==EQRMissionFamily::ScoutPOI)
		{
			if (auto* Pawn = GetOwningPlayerPawn())
				Info += FString::Printf(TEXT("\n%.0f m"),FVector::Dist2D(M.TargetLocation,Pawn->GetActorLocation())/100.);
		}
		if (Readouts[I]->GetText().ToString()!=Info) Readouts[I]->SetText(FText::FromString(Info));
	}
}
