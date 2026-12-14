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
		QRFieldUI::Type(ActiveName,12,QRFieldUI::Paper);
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
		for (int32 i = 0; i < 9; ++i)
		{
			USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
				*FString::Printf(TEXT("SlotSize_%d"), i));
			SizeBox->SetWidthOverride(74.0f);
			SizeBox->SetHeightOverride(74.0f);

			// Slot tile — dark translucent slate; the active slot is
			// re-tinted amber in RefreshSlot.
			UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(),
				*FString::Printf(TEXT("SlotBorder_%d"), i));
			Border->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.07f, 0.82f));
			Border->SetPadding(FMargin(3.0f));
			Border->SetClipping(EWidgetClipping::ClipToBounds);
			Border->SetHorizontalAlignment(HAlign_Fill);
			Border->SetVerticalAlignment(VAlign_Fill);

			// Overlay stacks the item icon (fill) under the text label.
			UOverlay* Cell = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),
				*FString::Printf(TEXT("SlotCell_%d"), i));

			UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),
				*FString::Printf(TEXT("SlotIcon_%d"), i));
			Icon->SetVisibility(ESlateVisibility::Collapsed);
			if (UOverlaySlot* IconSlot = Cell->AddChildToOverlay(Icon))
			{
				IconSlot->SetPadding(FMargin(15,0,15,30));
				IconSlot->SetHorizontalAlignment(HAlign_Fill);
				IconSlot->SetVerticalAlignment(VAlign_Fill);
			}

			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),
				*FString::Printf(TEXT("SlotLabel_%d"), i));
			Label->SetText(FText::FromString(FString::Printf(TEXT("%d"), i + 1)));
			Label->SetJustification(ETextJustify::Center);
			{
				FSlateFontInfo Font = Label->GetFont();
				Font.Size = 11;
				Label->SetFont(Font);
			}
			if (UOverlaySlot* LabelSlot = Cell->AddChildToOverlay(Label))
			{
				LabelSlot->SetHorizontalAlignment(HAlign_Fill);
				LabelSlot->SetVerticalAlignment(VAlign_Bottom);
			}

			Border->SetContent(Cell);
			SizeBox->SetContent(Border);

			UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(SizeBox);
			HSlot->SetPadding(FMargin(4.0f, 0.0f));

			SlotBorders.Add(Border);
			SlotLabels.Add(Label);
			SlotIcons.Add(Icon);
		}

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

	// Resolve the item's icon. Many auto-seeded items have no icon yet,
	// so fall back to the item name as text when the texture is missing.
	UTexture2D* IconTex = QRItemPresentation::Icon(Def);

	if (UImage* Icon = SlotIcons[SlotIndex])
	{
		if (IconTex)
		{
			Icon->SetBrushFromTexture(IconTex);
			Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			Icon->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// A stable slot number, a compact tile and a separate, full active label.
	const bool bActive = Hotbar && Hotbar->ActiveSlotIndex == SlotIndex;
	FString Caption;
	FString Compact = FString::FromInt(SlotIndex+1);
	if (Def)
	{
		const FString Name = Def->DisplayName.IsEmpty() ? Def->ItemId.ToString() : Def->DisplayName.ToString();
		const FString Liquid = Item->GetLiquidLabel();
		const FString Count = Item->Quantity>1 ? FString::Printf(TEXT("×%d"),Item->Quantity) : FString();
		Caption = Name;
		if (!Liquid.IsEmpty()) Caption += TEXT("    •    ")+Liquid;
		else if (!Count.IsEmpty()) Caption += TEXT("    ")+Count;
		if (!IconTex || Def->InventoryIcon.IsNull()) Compact += TEXT("\n") + (Name.Len()>7 ? Name.Left(6)+TEXT("…") : Name);
		FString Amount = Count;
		if (!Liquid.IsEmpty())
		{
			Amount = Item->LiquidML<=0 ? TEXT("Empty") : Item->bLiquidSafe ? TEXT("Safe") : TEXT("Unsafe");
		}
		if (!Amount.IsEmpty()) Compact += (IconTex ? TEXT("  ") : TEXT("\n")) + Amount;
	}
	if (bActive && ActiveName && ActiveCaption)
	{
		ActiveName->SetText(FText::FromString(Caption));
		ActiveCaption->SetVisibility(Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	QRFieldUI::Type(SlotLabels[SlotIndex],10,bActive ? QRFieldUI::Ink : QRFieldUI::Paper);
	SlotLabels[SlotIndex]->SetText(FText::FromString(Compact));
	SlotBorders[SlotIndex]->SetBrushColor(bActive ? QRFieldUI::Dawn : FLinearColor(.009f,.023f,.045f,.84f));
}
