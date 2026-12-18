#include "QRHotbarHUDWidget.h"
#include "QRFieldUI.h"
#include "QRItemPresentation.h"
#include "QRHotbarComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Engine/Texture2D.h"

UQRHotbarHUDWidget::UQRHotbarHUDWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRHotbarHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HotbarRow"));

		auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		auto* Caption = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Caption->SetBrushColor(QRFieldUI::Ink);
		Caption->SetPadding(FMargin(12,4));
		ActiveName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(ActiveName,13,QRFieldUI::Dawn,15);
		ActiveName->SetJustification(ETextJustify::Center);
		ActiveName->SetAutoWrapText(true);
		auto* Limit = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Limit->SetMaxDesiredWidth(570);
		Limit->SetContent(ActiveName);
		Caption->SetContent(Limit);
		Caption->SetVisibility(ESlateVisibility::Collapsed);
		ActiveCaption = Caption;
		auto* CaptionSlot = Stack->AddChildToVerticalBox(Caption);
		CaptionSlot->SetHorizontalAlignment(HAlign_Center);
		CaptionSlot->SetPadding(FMargin(0,0,0,6));
		Stack->AddChildToVerticalBox(Row);

		SlotBorders.Reset();
		SlotLabels.Reset();
		SlotIcons.Reset();
		SlotKeys.Reset();
		SlotLines.Reset();
		for (int32 I=0; I<9; ++I)
		{
			auto* Tile = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Tile->SetWidthOverride(QRFieldGeometry::Tile);
			Tile->SetHeightOverride(QRFieldGeometry::Tile);
			auto* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Border->SetBrushColor(QRFieldUI::Glass);
			Border->SetPadding(FMargin(0));
			Border->SetClipping(EWidgetClipping::ClipToBounds);
			Tile->SetContent(Border);
			Row->AddChildToHorizontalBox(Tile)->SetPadding(FMargin(QRFieldGeometry::Gap*.5f,0));

			auto* Cell = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			Border->SetContent(Cell);
			auto Place = [&](UWidget* Content, EHorizontalAlignment X, EVerticalAlignment Y, FMargin CellInset)
			{
				auto* Layer = Cell->AddChildToOverlay(Content);
				Layer->SetHorizontalAlignment(X);
				Layer->SetVerticalAlignment(Y);
				Layer->SetPadding(CellInset);
			};
			auto* Line = QRFieldUI::Rule(WidgetTree,QRFieldUI::Dawn,3);
			Place(Line,HAlign_Fill,VAlign_Top,FMargin(0));
			SlotLines.Add(Line);

			auto* Key = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Key->SetText(FText::AsNumber(I+1));
			Place(Key,HAlign_Left,VAlign_Top,FMargin(5,4,0,0));
			SlotKeys.Add(Key);

			auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Frame->SetWidthOverride(QRFieldGeometry::IconSize);
			Frame->SetHeightOverride(QRFieldGeometry::IconSize);
			auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Frame->SetContent(Icon);
			Place(Frame,HAlign_Center,VAlign_Top,FMargin(6,9,0,0));
			SlotIcons.Add(Icon);

			auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			auto* Footer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Footer->SetHeightOverride(QRFieldGeometry::Footer);
			Footer->SetContent(QRFieldUI::FitLine(WidgetTree,Label,HAlign_Center));
			Place(Footer,HAlign_Fill,VAlign_Bottom,FMargin(3,0,3,3));
			SlotLabels.Add(Label);
			SlotBorders.Add(Border);
		}
		RefreshAll();
		QRFieldUI::Dock(WidgetTree,Root,Stack,QRFieldGeometry::Belt,HAlign_Center,VAlign_Bottom);
	}

	return Super::RebuildWidget();
}

void UQRHotbarHUDWidget::NativeDestruct()
{
	if (Hotbar)
	{
		Hotbar->OnSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleSlotChanged);
		Hotbar->OnActiveSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleActiveSlotChanged);
	}
	Hotbar = nullptr;
	Super::NativeDestruct();
}

void UQRHotbarHUDWidget::Bind(UQRHotbarComponent* InHotbar)
{
	if (Hotbar == InHotbar) return;
	if (Hotbar)
	{
		Hotbar->OnSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleSlotChanged);
		Hotbar->OnActiveSlotChanged.RemoveDynamic(this, &UQRHotbarHUDWidget::HandleActiveSlotChanged);
	}
	Hotbar = InHotbar;
	if (Hotbar)
	{
		Hotbar->OnSlotChanged.AddDynamic(this, &UQRHotbarHUDWidget::HandleSlotChanged);
		Hotbar->OnActiveSlotChanged.AddDynamic(this, &UQRHotbarHUDWidget::HandleActiveSlotChanged);
	}
	RefreshAll();
}

void UQRHotbarHUDWidget::HandleSlotChanged(int32 SlotIndex, UQRItemInstance* /*NewItem*/)
{
	if (SlotIndex < 0) RefreshAll();
	else RefreshSlot(SlotIndex);
}

void UQRHotbarHUDWidget::HandleActiveSlotChanged(int32 /*NewActiveSlot*/)
{
	RefreshAll();
}

void UQRHotbarHUDWidget::RefreshAll()
{
	if (ActiveCaption) ActiveCaption->SetVisibility(ESlateVisibility::Collapsed);
	for (int32 i = 0; i < SlotBorders.Num(); ++i) RefreshSlot(i);
}

void UQRHotbarHUDWidget::RefreshSlot(int32 SlotIndex)
{
	if (!SlotBorders.IsValidIndex(SlotIndex) || !SlotLabels.IsValidIndex(SlotIndex)
		|| !SlotIcons.IsValidIndex(SlotIndex)) return;

	const UQRItemInstance* Item = Hotbar ? Hotbar->GetSlot(SlotIndex) : nullptr;
	const UQRItemDefinition* Def = Item ? Item->Definition : nullptr;

	// Mid-swap the bar lights the slot being drawn, not the one going away.
	const bool bActive = Hotbar && Hotbar->GetDisplaySlot() == SlotIndex;
	auto* IconTex = QRItemPresentation::Icon(Def);
	auto* Icon = SlotIcons[SlotIndex].Get();
	Icon->SetVisibility(IconTex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (IconTex) Icon->SetBrushFromTexture(IconTex,false);

	FString Caption, Compact;
	FLinearColor Tint = QRFieldUI::Paper;
	if (Def)
	{
		const FString Name = Def->DisplayName.IsEmpty() ? Def->ItemId.ToString() : Def->DisplayName.ToString();
		const FString Liquid = Item->GetLiquidLabel();
		Caption = Name;
		// Safety and quantity get a dedicated line away from the number.
		if (!Liquid.IsEmpty())
		{
			Caption += TEXT("    •    ")+Liquid;
			Compact = Item->LiquidML<=0 ? TEXT("Empty") : Item->bLiquidSafe ? TEXT("Safe") : TEXT("Unsafe");
			Tint = Item->LiquidML<=0 ? QRFieldUI::Soft : Item->bLiquidSafe ? QRFieldUI::Ice : QRFieldUI::Alert;
		}
		else if (Item->Quantity>1)
		{
			Compact = FString::Printf(TEXT("×%d"),Item->Quantity);
			Caption += TEXT("    ")+Compact;
		}
		else if (Def->MaxDurability>0 && Item->IsBroken())
		{
			Compact = TEXT("Broken");
			Caption += TEXT("    •    Broken");
			Tint = QRFieldUI::Alert;
		}
		else if (!IconTex || Def->InventoryIcon.IsNull())
			Compact = Name.Len()>9 ? Name.Left(8)+TEXT("…") : Name;
	}
	if (bActive && ActiveName && ActiveCaption)
	{
		ActiveName->SetText(FText::FromString(Caption));
		ActiveCaption->SetVisibility(Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	QRFieldUI::Type(SlotKeys[SlotIndex],11,bActive ? QRFieldUI::Dawn : QRFieldUI::Soft);
	QRFieldUI::Type(SlotLabels[SlotIndex],11,Tint);
	SlotLabels[SlotIndex]->SetText(FText::FromString(Compact));
	SlotLines[SlotIndex]->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	SlotBorders[SlotIndex]->SetBrushColor(bActive ? FLinearColor(.069f,.102f,.133f,.97f) :
		Def ? QRFieldUI::Glass : FLinearColor(.004f,.012f,.024f,.57f));
}
