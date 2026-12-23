#include "QRMapCornerWidget.h"
#include "QREyepieceRules.h"
#include "QRFieldGeometry.h"
#include "QRFieldUI.h"
#include "QRMapWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

UQRMapCornerWidget::UQRMapCornerWidget(const FObjectInitializer& OI) : Super(OI)
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

TSharedRef<SWidget> UQRMapCornerWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;
		UBorder* Rim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Rim->SetBrushColor(QRFieldUI::Well);
		Rim->SetPadding(FMargin(3.f));
		UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Rim->SetContent(Stack);

		USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Frame->SetWidthOverride(float(QREyepiece::Wide));
		Frame->SetHeightOverride(float(QREyepiece::High));
		Stack->AddChildToOverlay(Frame);
		Paper = WidgetTree->ConstructWidget<UQRMapSheetView>(UQRMapSheetView::StaticClass());
		Paper->InCorner(QREyepiece::MetresPerUnit);
		Frame->SetContent(Paper);

		Charge = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Charge, 10, QRFieldUI::Ink);
		UOverlaySlot* Foot = Stack->AddChildToOverlay(Charge);
		Foot->SetHorizontalAlignment(HAlign_Right);
		Foot->SetVerticalAlignment(VAlign_Bottom);
		Foot->SetPadding(FMargin(0.f, 0.f, 6.f, 3.f));

		using namespace QREyepiece;
		QRFieldUI::Dock(WidgetTree, Canvas, Rim, QRFieldGeometry::Region{ AtLeft, AtTop, AtRight, AtBottom }, HAlign_Left, VAlign_Top);
	}
	return Super::RebuildWidget();
}

void UQRMapCornerWidget::ShowCharge(int32 Percent, bool bFilling)
{
	if (!Charge) return;
	const bool bSay = bFilling || Percent <= int32(QREyepiece::LowAt);
	const FString Line = !bSay ? FString()
		: FString::Printf(TEXT("%s %d%%"), bFilling ? TEXT("Filling") : TEXT("Power"), Percent);
	if (Charge->GetText().ToString() != Line) Charge->SetText(FText::FromString(Line));
}
