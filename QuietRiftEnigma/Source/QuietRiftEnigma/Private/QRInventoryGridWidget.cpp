#include "QRInventoryGridWidget.h"
#include "QRCharacter.h"
#include "QRFoodLore.h"
#include "QRWeaponComponent.h"
#include "QRArmoryIds.h"
#include "QRCartridgeRules.h"
#include "QRFieldUI.h"
#include "QRItemPresentation.h"
#include "QRItemCatalog.h"
#include "QRFieldGeometry.h"
#include "Components/ScrollBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRHotbarComponent.h"
#include "QRKeys.h"
#include "GameFramework/Actor.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"

// UI-12: player-facing name — DisplayName, falling back to the id when the
// row has no name authored yet.
static FString QRGridDisplayName(const UQRItemDefinition* Def)
{
	if (!Def) return TEXT("?");
	return Def->DisplayName.IsEmpty() ? Def->ItemId.ToString() : Def->DisplayName.ToString();
}

// The same for a stack: cartridges say how they are loaded.
static FString QRGridStackName(const UQRItemInstance* Item)
{
	return Item && Item->IsCartridge() ? Item->GetShownName() : QRGridDisplayName(Item ? Item->Definition.Get() : nullptr);
}

// ─── Click handlers for sub-buttons ──────────────────────────────────

UQRInventoryItemButton::UQRInventoryItemButton()
{
	OnClicked.AddDynamic(this, &UQRInventoryItemButton::HandleClicked);
	OnHovered.AddDynamic(this, &UQRInventoryItemButton::HandleHovered);
	OnUnhovered.AddDynamic(this, &UQRInventoryItemButton::HandleUnhovered);
}

void UQRInventoryItemButton::HandleClicked()
{
	if (OwnerWidget.IsValid() && Item)
	{
		OwnerWidget->HandleItemClicked(Item);
	}
}

void UQRInventoryItemButton::HandleHovered()
{
	if (OwnerWidget.IsValid()) OwnerWidget->HandleItemHovered(Item);
}

void UQRInventoryItemButton::HandleUnhovered()
{
	if (OwnerWidget.IsValid()) OwnerWidget->HandleItemUnhovered(Item);
}

UQRInventoryCellButton::UQRInventoryCellButton()
{
	OnClicked.AddDynamic(this, &UQRInventoryCellButton::HandleClicked);
}

void UQRInventoryCellButton::HandleClicked()
{
	if (OwnerWidget.IsValid())
	{
		OwnerWidget->HandleCellClicked(PackedKey());
	}
}

UQRInventoryEquipButton::UQRInventoryEquipButton()
{
	OnClicked.AddDynamic(this, &UQRInventoryEquipButton::HandleClicked);
	OnHovered.AddDynamic(this, &UQRInventoryEquipButton::HandleHovered);
	OnUnhovered.AddDynamic(this, &UQRInventoryEquipButton::HandleUnhovered);
}

void UQRInventoryEquipButton::HandleClicked()
{
	if (OwnerWidget.IsValid())
	{
		OwnerWidget->HandleEquipSlotClicked(KindIndex);
	}
}

void UQRInventoryEquipButton::HandleHovered()
{
	// Track the equipped item so right-clicking an occupied slot opens the
	// context menu against it.
	if (OwnerWidget.IsValid()) OwnerWidget->HandleItemHovered(SlotItem);
}

void UQRInventoryEquipButton::HandleUnhovered()
{
	if (OwnerWidget.IsValid()) OwnerWidget->HandleItemUnhovered(SlotItem);
}

UQRInventoryActionButton::UQRInventoryActionButton()
{
	OnClicked.AddDynamic(this, &UQRInventoryActionButton::HandleClicked);
}

void UQRInventoryActionButton::HandleClicked()
{
	if (OwnerWidget.IsValid())
	{
		OwnerWidget->HandleContextAction(ActionId);
	}
}

// ─── Main widget ─────────────────────────────────────────────────────

UQRInventoryGridWidget::UQRInventoryGridWidget(const FObjectInitializer& OI)
	: Super(OI)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UQRInventoryGridWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Canvas;

		QRFieldUI::Shade(WidgetTree,Canvas);
		auto* Panel = QRFieldUI::Sheet(WidgetTree,Canvas,1056,656);
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Column);
		auto* Head = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Column->AddChildToVerticalBox(Head);
		auto* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(Title,21,QRFieldUI::Paper,115);
		Title->SetText(FText::FromString(TEXT("INVENTORY")));
		Head->AddChildToHorizontalBox(QRFieldUI::FitLine(WidgetTree,Title))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto Meter = [&](TObjectPtr<UTextBlock>& Text, TObjectPtr<UProgressBar>& Bar)
		{
			auto* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Text = QRFieldUI::Line(WidgetTree,Stack,TEXT(""),12,QRFieldUI::Soft,0,5);
			auto* Gauge = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Gauge->SetWidthOverride(258);
			Gauge->SetHeightOverride(5);
			Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			Gauge->SetContent(Bar);
			Stack->AddChildToVerticalBox(Gauge);
			auto* MeterSlot = Head->AddChildToHorizontalBox(Stack);
			MeterSlot->SetPadding(FMargin(22,0,0,0));
			MeterSlot->SetVerticalAlignment(VAlign_Center);
		};
		Meter(WeightText,LoadBar);
		Meter(VolumeText,VolumeBar);
		auto* SortButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		QRFieldUI::Style(SortButton);
		auto* SortText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(SortText,12,QRFieldUI::Paper);
		SortText->SetText(FText::FromString(TEXT("Sort storage")));
		SortButton->SetContent(SortText);
		SortButton->SetToolTipText(FText::FromString(TEXT("Pack each container by size and category. Items stay in their own bag.")));
		SortButton->OnClicked.AddDynamic(this,&UQRInventoryGridWidget::HandleSort);
		Head->AddChildToHorizontalBox(SortButton)->SetPadding(FMargin(18,0,0,0));

		// Main row: paper-doll on the left, the three container grids stacked
		// on the right (Tarkov GEAR-tab layout).
		UHorizontalBox* MainRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(MainRow);
		RowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		if (RowSlot) RowSlot->SetPadding(FMargin(0, 8, 0, 8));

		// Left column: "Equipment" label + the paper-doll canvas.
		{
			UVerticalBox* DollCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UHorizontalBoxSlot* DollColSlot = MainRow->AddChildToHorizontalBox(DollCol);
			if (DollColSlot)
			{
				DollColSlot->SetPadding(FMargin(0, 0, 18, 0));
				DollColSlot->SetVerticalAlignment(VAlign_Top);
			}

			auto* Heading = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			DollCol->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0,4,0,6));
			auto* Equipment = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Equipment,12,QRFieldUI::Ice,130);
			Equipment->SetText(FText::FromString(TEXT("EQUIPMENT")));
			auto* HeadingSlot = Heading->AddChildToHorizontalBox(Equipment);
			HeadingSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			HeadingSlot->SetVerticalAlignment(VAlign_Center);
			auto* Toggle = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			QRFieldUI::Style(Toggle,QRFieldUI::Action,12,5);
			GearViewLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(GearViewLabel,11,QRFieldUI::Paper);
			GearViewLabel->SetText(FText::FromString(TEXT("List view")));
			Toggle->SetContent(GearViewLabel);
			Toggle->SetToolTipText(FText::FromString(TEXT("Switch between the suit diagram and detailed gear list.")));
			Toggle->OnClicked.AddDynamic(this,&UQRInventoryGridWidget::ToggleGearView);
			Heading->AddChildToHorizontalBox(Toggle);

			// Fixed-size canvas the silhouette + slots are positioned into. A
			// bare UCanvasPanel reports no desired size, so a SizeBox pins the
			// paper-doll footprint and the Border draws the backing panel.
			UBorder* DollFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			DollFrame->SetBrushColor(QRFieldUI::Well);
			DollFrame->SetPadding(FMargin(0));
			UVerticalBoxSlot* DFS = DollCol->AddChildToVerticalBox(DollFrame);
			if (DFS) DFS->SetPadding(FMargin(0));

			USizeBox* DollSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			DollSize->SetWidthOverride(PaperDollWidth);
			DollSize->SetHeightOverride(PaperDollHeight);
			DollFrame->SetContent(DollSize);

			PaperDoll = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
			DollSize->SetContent(PaperDoll);
			DollCol->AddChildToVerticalBox(QRFieldUI::Rule(WidgetTree,QRFieldUI::Action,2));
			ProtectionLabel = QRFieldUI::Line(WidgetTree,DollCol,TEXT(""),12,QRFieldUI::Dawn,20);
			CastChecked<UVerticalBoxSlot>(ProtectionLabel->Slot)->SetPadding(FMargin(0,6,0,0));
		}

		// Right column: the three labeled grids stacked.
		{
			UVerticalBox* GridCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
			// An oversized pickup or an old save can have an item in Items
			// without a legal rectangle. Keep it accessible to drag or equip.
			Unplaced = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			GridCol->AddChildToVerticalBox(Unplaced);
			StorageScroll = Scroll;
			Scroll->AddChild(GridCol);
			MainRow->AddChildToHorizontalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

			auto AddLabeledGrid = [&](const FString& Label, TObjectPtr<UCanvasPanel>& OutGrid,
				TObjectPtr<UVerticalBox>* OutWrapper)
			{
				// Wrap label + grid so a container's whole block collapses
				// together when it isn't equipped.
				UVerticalBox* Wrapper = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
				GridCol->AddChildToVerticalBox(Wrapper);
				if (OutWrapper) *OutWrapper = Wrapper;

				// Tarkov-style section header: dark strip, uppercase label,
				// slight letterspacing feel via padding.
				UBorder* HeaderStrip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				HeaderStrip->SetBrushColor(QRFieldUI::Well);
				HeaderStrip->SetPadding(FMargin(8.0f, 3.0f));
				UTextBlock* L = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				L->SetText(FText::FromString(Label.ToUpper()));
				QRFieldUI::Type(L,13,OutWrapper ? QRFieldUI::Ice : QRFieldUI::Dawn,100);
				HeaderStrip->SetContent(L);
				UVerticalBoxSlot* LS = Wrapper->AddChildToVerticalBox(HeaderStrip);
				if (LS) LS->SetPadding(FMargin(0, 10, 0, 2));

				OutGrid = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
				auto* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				Box->SetContent(OutGrid);
				auto* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
				Fit->SetStretch(EStretch::ScaleToFitX);
				Fit->SetStretchDirection(EStretchDirection::DownOnly);
				CastChecked<UScaleBoxSlot>(Fit->AddChild(Box))->SetHorizontalAlignment(HAlign_Left);
				UVerticalBoxSlot* GS = Wrapper->AddChildToVerticalBox(Fit);
				if (GS) GS->SetPadding(FMargin(0, 0, 0, 6));
			};
			// Tarkov layout: bare body = POCKETS only (4x1). Rig/backpack
			// sections appear when their container is equipped.
			AddLabeledGrid(TEXT("Pockets"),   BodyGrid,     nullptr);
			AddLabeledGrid(TEXT("Chest Rig"), ChestGrid,    &ChestGridBox);
			AddLabeledGrid(TEXT("Backpack"),  BackpackGrid, &BackpackGridBox);
		}

		StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		QRFieldUI::Type(StatusText,12,QRFieldUI::Soft);
		UpdateHint();
		// Long item hints must not push the fixed gear canvas into the footer.
		UVerticalBoxSlot* SS = Column->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree,StatusText));
		if (SS) SS->SetPadding(FMargin(0, 12, 0, 0));
	}
	return Super::RebuildWidget();
}

void UQRInventoryGridWidget::Bind(UQRInventoryComponent* InInventory)
{
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQRInventoryGridWidget::HandleInventoryChanged);
	}
	Inventory = InInventory;
	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &UQRInventoryGridWidget::HandleInventoryChanged);
	}
	GrabbedItem = nullptr;
	bGrabbedRotation = false;
	Rebuild();
}

void UQRInventoryGridWidget::NativeDestruct()
{
	EndDrag(true);
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQRInventoryGridWidget::HandleInventoryChanged);
		Inventory = nullptr;
	}
	Super::NativeDestruct();
}

void UQRInventoryGridWidget::HandleInventoryChanged()
{
	if (PressedItem && (!Inventory || !Inventory->Items.Contains(PressedItem))) EndDrag(true);
	if (ContextTarget && (!Inventory || (!Inventory->Items.Contains(ContextTarget) && !IsItemEquipped(ContextTarget))))
		CloseContextMenu();
	Rebuild();
}

void UQRInventoryGridWidget::Rebuild()
{
	if (!Inventory) return;
	HoveredItem = nullptr;
	if (GrabbedItem && !Inventory->Items.Contains(GrabbedItem))
	{
		GrabbedItem = nullptr;
		bGrabbedRotation = false;
	}
	UpdateHint();
	RebuildPaperDoll();
	RebuildKind(BodyGrid,     EQRContainerKind::Body);
	RebuildKind(ChestGrid,    EQRContainerKind::ChestRig);
	RebuildKind(BackpackGrid, EQRContainerKind::Backpack);

	if (Unplaced)
	{
		Unplaced->ClearChildren();
		for (UQRItemInstance* Item : Inventory->Items)
		{
			if (!Item || !Item->IsValid() || (Item->ContainerKind!=EQRContainerKind::None && Item->GridX>=0 && Item->GridY>=0)) continue;
			if (!Unplaced->GetChildrenCount())
				QRFieldUI::Line(WidgetTree,Unplaced,Inventory->bNeedsFreeCells
					? TEXT("NEEDS SPACE  (nothing new fits until this is stowed)") : TEXT("NEEDS SPACE"),12,QRFieldUI::Dawn,90,6);
			auto* Tile = WidgetTree->ConstructWidget<UQRInventoryItemButton>(UQRInventoryItemButton::StaticClass());
			Tile->Item = Item;
			Tile->OwnerWidget = this;
			QRFieldUI::Style(Tile,Item==GrabbedItem ? QRFieldUI::Action : QRFieldUI::Well);
			auto* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Label,12,QRFieldUI::Paper);
			Label->SetAutoWrapText(true);
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s    ×%d    •    %d × %d"),
				*QRGridStackName(Item),Item->Quantity,Item->Definition->GridFootprintW,Item->Definition->GridFootprintH)));
			Tile->SetToolTipText(FText::FromString(QRItemPresentation::Tooltip(Item)));
			Tile->SetContent(Label);
			Unplaced->AddChildToVerticalBox(Tile)->SetPadding(FMargin(0,0,0,4));
		}
	}

	// Tarkov behavior: an unequipped container contributes NO section to
	// the items panel (the GEAR slot on the paper-doll is its only UI).
	// Equipping the rig/backpack makes its grid section appear.
	const bool bRig  = Inventory->EquippedChestRig  != nullptr;
	const bool bPack = Inventory->EquippedBackpack  != nullptr;
	if (ChestGridBox)    ChestGridBox->SetVisibility(
		bRig  ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (BackpackGridBox) BackpackGridBox->SetVisibility(
		bPack ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	RefreshHeader();
}

void UQRInventoryGridWidget::ToggleGearView()
{
	if (PressedItem || ContextMenu || InspectPopup || !GearViewLabel) return;
	bGearList = !bGearList;
	GearViewLabel->SetText(FText::FromString(bGearList ? TEXT("Suit view") : TEXT("List view")));
	HoveredItem = nullptr;
	RebuildPaperDoll();
	UpdateHint();
	QRUISound::PlayClick(this);
}

void UQRInventoryGridWidget::RebuildPaperDoll()
{
	if (!PaperDoll || !Inventory) return;
	PaperDoll->ClearChildren();

	if (!bGearList) AddSilhouette();

	// Slot columns leave room for the suit even with a full pack.
	static_assert(PaperDollWidth == QRFieldGeometry::DollWidth && PaperDollSlot == QRFieldGeometry::Slot &&
		PaperDollHeight == QRFieldGeometry::DollHeight);
	UQRItemInstance* Helm  = Inventory->GetEquippedArmour(EQRArmourSlot::Helm);
	UQRItemInstance* Chest = Inventory->GetEquippedArmour(EQRArmourSlot::Chest);
	UQRItemInstance* Legs  = Inventory->GetEquippedArmour(EQRArmourSlot::Legs);
	UQRItemInstance* Rig   = Inventory->EquippedChestRig.Get();
	UQRItemInstance* Pack  = Inventory->EquippedBackpack.Get();
	UQRItemInstance* Hand  = Inventory->HandSlot.Get();
	UQRItemInstance* Off   = Inventory->OffhandSlot.Get();

	if (ProtectionLabel)
	{
		float Total = 0;
		int32 Pieces = 0;
		for (const auto* Item : {Helm,Chest,Legs})
		{
			if (!Item || !Item->Definition) continue;
			++Pieces;
			if (!Item->IsBroken()) Total += UQRInventoryComponent::ArmourProtection(Item->Definition);
		}
		// Match the cap in UQRSurvivalComponent::SetArmourDamageReduction.
		ProtectionLabel->SetText(FText::FromString(FString::Printf(TEXT("Armour    %d / 3      •      %.0f%% protection"),
			Pieces,100.f*FMath::Clamp(Total,0.f,.95f))));
	}
	AddPaperDollSlot(TEXT("Helm"),1,Helm);
	AddPaperDollSlot(TEXT("Chest"),2,Chest);
	AddPaperDollSlot(TEXT("Legs"),3,Legs);
	AddPaperDollSlot(TEXT("Rig"),4,Rig);
	AddPaperDollSlot(TEXT("Backpack"),5,Pack);
	AddPaperDollSlot(TEXT("Hand"),6,Hand);
	AddPaperDollSlot(TEXT("Offhand"),7,Off);
}

void UQRInventoryGridWidget::AddSilhouette()
{
	unsigned Mask=0;
	if (Inventory->EquippedHelm) Mask|=2;
	if (Inventory->EquippedChestArmour) Mask|=4;
	if (Inventory->EquippedLegsArmour) Mask|=8;
	if (Inventory->EquippedChestRig) Mask|=16;
	if (Inventory->EquippedBackpack) Mask|=32;
	if (Inventory->HandSlot) Mask|=64;
	if (Inventory->OffhandSlot) Mask|=128;
	auto* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Img->SetBrushFromTexture(BodySilhouette ? BodySilhouette.Get() : QRItemPresentation::Suit(Mask),false);
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	auto* Area = PaperDoll->AddChildToCanvas(Img);
	Area->SetPosition(FVector2D((PaperDollWidth-184)/2,24));
	Area->SetSize(FVector2D(184,404));
}

void UQRInventoryGridWidget::AddPaperDollSlot(const TCHAR* Label, int32 KindIndex,
	UQRItemInstance* Item)
{
	if (!PaperDoll) return;

	UQRInventoryEquipButton* Btn = WidgetTree->ConstructWidget<UQRInventoryEquipButton>(UQRInventoryEquipButton::StaticClass());
	Btn->OwnerWidget = this;
	Btn->KindIndex = KindIndex;
	Btn->SlotItem = Item;

	const auto Rect = QRFieldGeometry::Gear(KindIndex,bGearList);
	const bool bMatch = GrabbedItem && FitsSlot(KindIndex);
	const bool bReserved = KindIndex==int32(EEquipKind::Offhand) && Inventory->HandSlot &&
		Inventory->HandSlot->Definition && Inventory->HandSlot->Definition->bIsTwoHanded;
	const UQRItemDefinition* Def = Item ? Item->Definition.Get() : nullptr;
	const FString Full = Def ? QRGridDisplayName(Def) : FString();
	const int32 Condition = Def ? QRFieldGeometry::Condition(Item->Durability,Def->MaxDurability) : -1;
	const bool bWornOut = Condition>=0 && Condition<=20;
	const FLinearColor Background = bMatch ? QRFieldUI::Action :
		Def ? FLinearColor(.028f,.065f,.095f) : QRFieldUI::Ink;
	QRFieldUI::Style(Btn,Background,bGearList ? 10.f : 2.f,3);
	Btn->SetClipping(EWidgetClipping::ClipToBounds);
	if (Item && Inventory->IsWaitingFor(Item)) Btn->SetRenderOpacity(.45f);
	Btn->SetToolTipText(FText::FromString(Def ? QRItemPresentation::Tooltip(Item) :
		bReserved ? FString(TEXT("Your main item occupies both hands.")) : FString(Label)));

	auto* Labels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	const FString Empty = bReserved ? TEXT("In use") : bMatch ? TEXT("Place") : TEXT("Empty");
	auto TextLine = [&](const FString& Copy, int32 Size, FLinearColor Color, int32 Tracking)
	{
		auto* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(FText::FromString(Copy));
		QRFieldUI::Type(Text,Size,Color,Tracking);
		Labels->AddChildToVerticalBox(QRFieldUI::FitLine(WidgetTree,Text,bGearList ? HAlign_Left : HAlign_Center));
	};
	TextLine(FString(Label).ToUpper(),bGearList ? 10 : 9,bMatch ? QRFieldUI::Dawn : QRFieldUI::Soft,bGearList ? 105 : 15);

	auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	const float Side = bGearList ? 42.f : 30.f;
	Frame->SetWidthOverride(Side);
	Frame->SetHeightOverride(Side);
	if (auto* Texture = Def ? QRItemPresentation::Icon(Def) : QRItemPresentation::EmptyGear(KindIndex))
	{
		auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetBrushFromTexture(Texture,false);
		if (!Def) Icon->SetRenderOpacity(bMatch ? .9f : .42f);
		Frame->SetContent(Icon);
	}

	UWidget* SlotContent = Labels;
	if (bGearList)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto* Visual = Row->AddChildToHorizontalBox(Frame);
		Visual->SetPadding(FMargin(0,0,10,0));
		Visual->SetVerticalAlignment(VAlign_Center);
		TextLine(Def ? Full : Empty,13,Def ? QRFieldUI::Paper : QRFieldUI::Soft,0);
		auto* Center = Row->AddChildToHorizontalBox(Labels);
		Center->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Center->SetVerticalAlignment(VAlign_Center);
		Center->SetPadding(FMargin(0,0,8,0));

		FString Stat;
		if (Condition>=0) Stat = Condition==0 ? FString(TEXT("Broken")) : FString::Printf(TEXT("%d%%"),Condition);
		else if (Def && Def->ContainerGridW>0 && Def->ContainerGridH>0 && Def->ContainerSlot!=EQRContainerSlotType::None)
			Stat = FString::Printf(TEXT("%d × %d"),Def->ContainerGridW,Def->ContainerGridH);
		else if (Def && Item->Quantity>1) Stat = FString::Printf(TEXT("×%d"),Item->Quantity);
		if (!Stat.IsEmpty())
		{
			auto* Detail = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			QRFieldUI::Type(Detail,12,bWornOut ? QRFieldUI::Alert : QRFieldUI::Ice);
			Detail->SetText(FText::FromString(Stat));
			Row->AddChildToHorizontalBox(Detail)->SetVerticalAlignment(VAlign_Center);
		}
		SlotContent = Row;
	}
	else
	{
		Labels->AddChildToVerticalBox(Frame)->SetHorizontalAlignment(HAlign_Center);
		FString Short = Def ? Full : Empty;
		if (Short.Len()>8) Short = Short.Left(7)+TEXT("…");
		TextLine(Short,10,Def ? QRFieldUI::Paper : QRFieldUI::Soft,0);
		if (Condition>=0)
		{
			auto* Wear = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			Wear->SetPercent(Condition*.01f);
			Wear->SetFillColorAndOpacity(bWornOut ? QRFieldUI::Alert : QRFieldUI::Ice);
			auto* Bar = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Bar->SetHeightOverride(3);
			Bar->SetContent(Wear);
			Labels->AddChildToVerticalBox(Bar)->SetPadding(FMargin(5,2,5,0));
		}
	}
	auto* Inner = CastChecked<UButtonSlot>(Btn->AddChild(SlotContent));
	Inner->SetHorizontalAlignment(HAlign_Fill);
	Inner->SetVerticalAlignment(VAlign_Center);
	auto* Area = PaperDoll->AddChildToCanvas(Btn);
	Area->SetPosition(FVector2D(Rect.X,Rect.Y));
	Area->SetSize(FVector2D(Rect.W,Rect.H));
	Area->SetZOrder(5);
}

bool UQRInventoryGridWidget::FitsSlot(int32 KindIndex) const
{
	if (!Inventory || !GrabbedItem || !GrabbedItem->Definition || !Inventory->Items.Contains(GrabbedItem)) return false;
	const UQRItemDefinition* Def = GrabbedItem->Definition;
	const EQRArmourSlot Worn = UQRInventoryComponent::WearSlotOf(Def);
	switch (static_cast<EEquipKind>(KindIndex))
	{
	case EEquipKind::Helm: return Worn == EQRArmourSlot::Helm;
	case EEquipKind::Chest: return Worn == EQRArmourSlot::Chest;
	case EEquipKind::Legs: return Worn == EQRArmourSlot::Legs;
	// One already worn is swapped for it, contents and all.
	case EEquipKind::Rig: return Def->ContainerSlot == EQRContainerSlotType::ChestRig;
	case EEquipKind::Backpack: return Def->ContainerSlot == EQRContainerSlotType::Backpack;
	case EEquipKind::Hand: return true;
	case EEquipKind::Offhand: return !Def->bIsTwoHanded && Inventory &&
		(!Inventory->HandSlot || !Inventory->HandSlot->Definition || !Inventory->HandSlot->Definition->bIsTwoHanded);
	default: return false;
	}
}

void UQRInventoryGridWidget::HandleEquipSlotClicked(int32 KindIndex)
{
	if (!Inventory) return;
	const EEquipKind Kind = static_cast<EEquipKind>(KindIndex);

	// Single-click: equip the grabbed item (if it matches this slot), or
	// unequip whatever is in the slot back to the body grid.
	if (GrabbedItem)
	{
		if (!FitsSlot(KindIndex))
		{
			QRUISound::PlayDeny(this);
			if (StatusText) StatusText->SetText(FText::FromString(TEXT("That item does not fit here. Choose a highlighted slot.")));
			return;
		}
		bool bEquipped = false;
		switch (Kind)
		{
		case EEquipKind::Helm:
		case EEquipKind::Chest:
		case EEquipKind::Legs:
			bEquipped = Inventory->Request(EQRInventoryRequest::EquipArmour, GrabbedItem);
			break;
		case EEquipKind::Rig:
		case EEquipKind::Backpack:
			bEquipped = Inventory->Request(EQRInventoryRequest::EquipContainer, GrabbedItem);
			break;
		case EEquipKind::Hand:
			bEquipped = Inventory->Request(EQRInventoryRequest::EquipHand, GrabbedItem);
			break;
		case EEquipKind::Offhand:
			bEquipped = Inventory->Request(EQRInventoryRequest::EquipOffhand, GrabbedItem);
			break;
		default: break;
		}
		if (bEquipped)
		{
			GrabbedItem = nullptr;
			bGrabbedRotation = false;
			Rebuild();
			QRUISound::PlayConfirm(this);
		}
		else
		{
			QRUISound::PlayDeny(this);
			ShowEquipFailure();
		}
		return;
	}

	// Resolve at click time. A pickup or a replicated change can rebuild
	// the slot widgets while the pointer is down.
	UQRItemInstance* Worn = nullptr;
	switch (Kind)
	{
	case EEquipKind::Helm: Worn = Inventory->EquippedHelm; break;
	case EEquipKind::Chest: Worn = Inventory->EquippedChestArmour; break;
	case EEquipKind::Legs: Worn = Inventory->EquippedLegsArmour; break;
	case EEquipKind::Rig: Worn = Inventory->EquippedChestRig; break;
	case EEquipKind::Backpack: Worn = Inventory->EquippedBackpack; break;
	case EEquipKind::Hand: Worn = Inventory->HandSlot; break;
	case EEquipKind::Offhand: Worn = Inventory->OffhandSlot; break;
	default: break;
	}
	// An empty wear slot, and the thing for it is in the hands (too big for
	// the pockets): put it on.
	UQRItemInstance* Held = Inventory->HandSlot;
	const UQRItemDefinition* HeldDef = (!Worn && Held && Held->IsValid()) ? Held->Definition.Get() : nullptr;
	if (HeldDef)
	{
		const EQRArmourSlot Wear = UQRInventoryComponent::WearSlotOf(HeldDef);
		const bool bArmour = (Kind == EEquipKind::Helm && Wear == EQRArmourSlot::Helm)
			|| (Kind == EEquipKind::Chest && Wear == EQRArmourSlot::Chest)
			|| (Kind == EEquipKind::Legs && Wear == EQRArmourSlot::Legs);
		const bool bPack = (Kind == EEquipKind::Rig && HeldDef->ContainerSlot == EQRContainerSlotType::ChestRig)
			|| (Kind == EEquipKind::Backpack && HeldDef->ContainerSlot == EQRContainerSlotType::Backpack);
		if (bArmour || bPack)
		{
			if (Inventory->Request(bArmour ? EQRInventoryRequest::EquipArmour : EQRInventoryRequest::EquipContainer, Held))
				QRUISound::PlayConfirm(this);
			else
			{
				QRUISound::PlayDeny(this);
				ShowEquipFailure();
			}
			return;
		}
	}
	RemoveGear(Worn);
}

void UQRInventoryGridWidget::ShowEquipFailure()
{
	if (StatusText) StatusText->SetText(FText::FromString(
		TEXT("No room for what you are wearing or for what it holds. Empty a few cells or your hands first.")));
}

void UQRInventoryGridWidget::RemoveGear(UQRItemInstance* Item)
{
	if (!Item || !IsItemEquipped(Item)) return;
	if (!Inventory->Request(EQRInventoryRequest::TakeOff, Item))
	{
		QRUISound::PlayDeny(this);
		if (StatusText) StatusText->SetText(FText::FromString(
			Item->Definition && Item->Definition->ContainerSlot != EQRContainerSlotType::None
				? (Inventory->HandSlot == Item || Inventory->OffhandSlot == Item
					? TEXT("No free cells for it. Click its empty slot to wear it, or drop it.")
					: TEXT("No room for what is in it. Empty it, or free some cells in your other grids."))
				: UQRInventoryComponent::WearSlotOf(Item->Definition) != EQRArmourSlot::None
					&& (Inventory->HandSlot == Item || Inventory->OffhandSlot == Item)
				? TEXT("No free cells for it. Click its empty slot to wear it, or drop it.")
				: TEXT("No free cells for that. Make room first, or drop it.")));
		return;
	}
	// The inventory change delegate has already refreshed both columns.
	QRUISound::PlayClick(this);
}

void UQRInventoryGridWidget::RebuildKind(UCanvasPanel* Panel, EQRContainerKind Kind)
{
	if (!Panel || !Inventory) return;
	Panel->ClearChildren();

	int32 W = 0, H = 0;
	if (!Inventory->GetGridSize(Kind, W, H) || W <= 0 || H <= 0) return;

	// The canvas lives in a size box inside a width-limited scroll area.
	if (USizeBox* Bounds = Cast<USizeBox>(Panel->GetParent()))
	{
		Bounds->SetWidthOverride(W * CellSize);
		Bounds->SetHeightOverride(H * CellSize);
	}

	AddCellGrid(Panel, Kind);

	// Layer placed items on top.
	for (UQRItemInstance* Item : Inventory->Items)
	{
		if (!Item || !Item->IsValid()) continue;
		if (Item->ContainerKind != Kind || Item->GridX<0 || Item->GridY<0) continue;
		AddItem(Panel, Kind, Item);
	}
}

void UQRInventoryGridWidget::AddCellGrid(UCanvasPanel* Panel, EQRContainerKind Kind)
{
	int32 W = 0, H = 0;
	if (!Inventory || !Inventory->GetGridSize(Kind, W, H)) return;

	int32 SpanX=1, SpanY=1;
	if (GrabbedItem)
	{
		Inventory->GetItemFootprint(GrabbedItem,SpanX,SpanY);
		if (GrabbedItem->bRotated!=bGrabbedRotation) Swap(SpanX,SpanY);
	}
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			UQRInventoryCellButton* CellBtn = WidgetTree->ConstructWidget<UQRInventoryCellButton>(UQRInventoryCellButton::StaticClass());
			CellBtn->OwnerWidget = this;
			CellBtn->Kind = Kind;
			CellBtn->X = X;
			CellBtn->Y = Y;

			// Every lit cell is a legal top-left for the entire rotated item.
			const bool bFits = GrabbedItem && Inventory->IsRectFree(Kind,X,Y,SpanX,SpanY,GrabbedItem);
			QRFieldUI::Style(CellBtn,bFits ? FLinearColor(.025f,.137f,.138f) : QRFieldUI::Well,0,0);

			UCanvasPanelSlot* S = Panel->AddChildToCanvas(CellBtn);
			if (S)
			{
				S->SetPosition(FVector2D(X * CellSize, Y * CellSize));
				S->SetSize(FVector2D(CellSize - 1.0f, CellSize - 1.0f));
				S->SetZOrder(0);
			}
		}
	}
}

void UQRInventoryGridWidget::AddItem(UCanvasPanel* Panel, EQRContainerKind Kind, UQRItemInstance* Item)
{
	int32 W = 0, H = 0;
	Inventory->GetItemFootprint(Item, W, H);
	if (W <= 0 || H <= 0) return;

	UQRInventoryItemButton* ItemBtn = WidgetTree->ConstructWidget<UQRInventoryItemButton>(UQRInventoryItemButton::StaticClass());
	ItemBtn->OwnerWidget = this;
	ItemBtn->Item        = Item;

	// Tint based on whether this is the currently-grabbed item.
	const bool bIsGrabbed = (GrabbedItem == Item);
	QRFieldUI::Style(ItemBtn,bIsGrabbed ? FLinearColor(.31f,.15f,.035f) : QRFieldUI::Action,2,2);
	ItemBtn->SetClipping(EWidgetClipping::ClipToBounds);
	// Asked for and no answer yet (a guest), or on its way out of the pack.
	if (Inventory->IsWaitingFor(Item) || Inventory->GetReachItem() == Item) ItemBtn->SetRenderOpacity(.45f);
	if (Item->Definition)
	{
		auto* Tile = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Tile->SetVisibility(ESlateVisibility::HitTestInvisible);
		ItemBtn->SetToolTipText(FText::FromString(QRItemPresentation::Tooltip(Item)));
		const int32 Pct = QRFieldGeometry::Condition(Item->Durability,Item->Definition->MaxDurability);
		bool bGeneric = false;
		auto* Tex = QRItemPresentation::Icon(Item->Definition,&bGeneric);
		const bool bCaption = !Tex || bGeneric;
		const float Bottom = Pct>=0 ? 5.f : 0.f;
		if (Tex)
		{
			auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			const float Side = FMath::Clamp(FMath::Min(float(W*CellSize),float(H*CellSize)-Bottom-(bCaption?16.f:0.f))-8.f,8.f,96.f);
			Frame->SetWidthOverride(Side);
			Frame->SetHeightOverride(Side);
			auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Icon->SetBrushFromTexture(Tex,false);
			Frame->SetContent(Icon);
			auto* ArtLayer = Tile->AddChildToOverlay(Frame);
			ArtLayer->SetHorizontalAlignment(HAlign_Center);
			ArtLayer->SetVerticalAlignment(VAlign_Center);
			ArtLayer->SetPadding(FMargin(0,0,0,Bottom+(bCaption?16.f:0.f)));
		}
		if (bCaption)
		{
			const FString Full = QRGridStackName(Item);
			const int32 Limit = FMath::Max(3,int32((W*CellSize-10)/8));
			auto* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Title->SetText(FText::FromString(Full.Len()>Limit ? Full.Left(Limit-1)+TEXT("…") : Full));
			QRFieldUI::Type(Title,10,QRFieldUI::Paper);
			auto* NameLayer = Tile->AddChildToOverlay(QRFieldUI::FitLine(WidgetTree,Title,HAlign_Center));
			NameLayer->SetVerticalAlignment(VAlign_Bottom);
			NameLayer->SetPadding(FMargin(0,0,0,Bottom));
		}
		// Rough and match rounds look like good ones: say so on the tile.
		if (!bCaption && Item->IsCartridge() && !Item->GetLoad().IsNone())
		{
			auto* Loaded = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Loaded->SetText(FText::FromString(ANSI_TO_TCHAR(QRCartridge::Adjective(QRCartridge::LoadOf(QRRuleId(Item->GetLoad()))))));
			QRFieldUI::Type(Loaded,10,QRFieldUI::Paper);
			Tile->AddChildToOverlay(QRFieldUI::FitLine(WidgetTree,Loaded,HAlign_Left))->SetVerticalAlignment(VAlign_Top);
		}
		if (const FString Rounds = Item->GetRoundsLabel(); Item->Quantity>1 || !Rounds.IsEmpty())
		{
			auto* Badge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Badge->SetBrushColor(QRFieldUI::Ink);
			Badge->SetPadding(FMargin(3,0));
			auto* CountText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			CountText->SetText(FText::FromString(Rounds.IsEmpty() ? FString::Printf(TEXT("×%d"),Item->Quantity) : Rounds));
			QRFieldUI::Type(CountText,12,QRFieldUI::Dawn);
			Badge->SetContent(CountText);
			auto* CountLayer = Tile->AddChildToOverlay(QRFieldUI::FitLine(WidgetTree,Badge,HAlign_Right));
			CountLayer->SetVerticalAlignment(bCaption ? VAlign_Top : VAlign_Bottom);
			CountLayer->SetPadding(FMargin(0,0,0,Bottom));
		}
		if (Pct>=0)
		{
			auto* Wear = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			Wear->SetPercent(Pct*.01f);
			Wear->SetFillColorAndOpacity(Pct<=20 ? QRFieldUI::Alert : QRFieldUI::Ice);
			auto* Track = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Track->SetHeightOverride(4);
			Track->SetContent(Wear);
			Tile->AddChildToOverlay(Track)->SetVerticalAlignment(VAlign_Bottom);
		}
		auto* TileSlot = CastChecked<UButtonSlot>(ItemBtn->AddChild(Tile));
		TileSlot->SetHorizontalAlignment(HAlign_Fill);
		TileSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UCanvasPanelSlot* S = Panel->AddChildToCanvas(ItemBtn);
	if (S)
	{
		S->SetPosition(FVector2D(Item->GridX * CellSize, Item->GridY * CellSize));
		S->SetSize(FVector2D(W * CellSize - 2.0f, H * CellSize - 2.0f));
		S->SetZOrder(10);  // above cells
	}
}

void UQRInventoryGridWidget::RefreshHeader()
{
	if (!WeightText || !Inventory) return;
	const float Cur = Inventory->GetCurrentWeightKg();
	const float Max = Inventory->MaxCarryWeightKg;
	const float Liters = Inventory->GetCurrentVolumeLiters();
	auto Meter = [](UTextBlock* Text, UProgressBar* Bar, const TCHAR* Title, const TCHAR* Unit,
		float Used, float Capacity, bool bWarn)
	{
		if (!Text || !Bar) return;
		Text->SetText(FText::FromString(FString::Printf(TEXT("%s     %.1f / %.1f %s"),Title,Used,Capacity,Unit)));
		Text->SetColorAndOpacity(FSlateColor(bWarn ? QRFieldUI::Dawn : QRFieldUI::Paper));
		Bar->SetFillColorAndOpacity(bWarn ? QRFieldUI::Dawn : QRFieldUI::Ice);
		Bar->SetPercent(FMath::Clamp(Used/FMath::Max(.01f,Capacity),0.f,1.f));
	};
	const bool bHeavy = Inventory->IsSprintBlocked();
	Meter(WeightText,LoadBar,bHeavy ? TEXT("No sprint") : TEXT("Weight"),TEXT("kg"),Cur,Max,bHeavy || Cur>Max);
	Meter(VolumeText,VolumeBar,TEXT("Volume"),TEXT("L"),Liters,Inventory->MaxVolumeLiters,Liters>=Inventory->MaxVolumeLiters);
}

void UQRInventoryGridWidget::UpdateHint()
{
	if (!StatusText) return;
	UQRItemInstance* Focus = GrabbedItem ? GrabbedItem.Get() : HoveredItem.Get();
	FString Hint = TEXT("Drag or click to move     •     R to rotate     •     1-9 over an item: quick slot     •     Right-click for actions     •     Esc to close");
	if (Focus && Focus->Definition)
	{
		Hint = FString::Printf(TEXT("%s    ×%d    •    %.2f kg    •    %s"),
			*QRGridStackName(Focus).Left(50), Focus->Quantity,
			Focus->GetMassKg(),
			GrabbedItem ? (bGrabbedRotation ? TEXT("Rotated   /   R to turn   /   Esc to cancel") :
				TEXT("Choose a lit cell, slot or matching stack   /   R to turn   /   Esc to cancel")) : TEXT("1-9 for a quick slot   /   Right-click for actions"));
	}
	StatusText->SetText(FText::FromString(QRKeys::Say(Hint)));
}

void UQRInventoryGridWidget::HandleItemClicked(UQRItemInstance* Item)
{
	if (!Item || !Inventory || !Inventory->Items.Contains(Item)) return;
	QRUISound::PlayClick(this);

	if (GrabbedItem == Item)
	{
		// Click the grabbed item again to cancel.
		GrabbedItem = nullptr;
		bGrabbedRotation = false;
	}
	else if (GrabbedItem && Inventory->MergeTargetAt(GrabbedItem, Item->ContainerKind, Item->GridX, Item->GridY, bGrabbedRotation) == Item
		&& Inventory->Request(EQRInventoryRequest::Move, GrabbedItem, Item->ContainerKind, Item->GridX, Item->GridY, bGrabbedRotation))
	{
		// Clicked onto a stack of the same thing: it was poured in.
		QRUISound::PlayConfirm(this);
		GrabbedItem = nullptr;
		bGrabbedRotation = false;
	}
	else
	{
		GrabbedItem = Item;
		bGrabbedRotation = Item->bRotated;
	}
	Rebuild();
}

void UQRInventoryGridWidget::HandleCellClicked(int32 PackedKey)
{
	if (!Inventory || !GrabbedItem || !Inventory->Items.Contains(GrabbedItem))
	{
		// Click on cell with nothing grabbed = no-op.
		return;
	}

	EQRContainerKind Kind;
	int32 X = 0, Y = 0;
	UQRInventoryCellButton::Unpack(PackedKey, Kind, X, Y);

	const bool bOk = Inventory->Request(EQRInventoryRequest::Move, GrabbedItem, Kind, X, Y, bGrabbedRotation);
	if (bOk)
	{
		QRUISound::PlayConfirm(this);
	}
	else
	{
		QRUISound::PlayDeny(this);
		if (StatusText) StatusText->SetText(FText::FromString(QRKeys::Say(FString(TEXT("No room there. Choose a lit cell or press R to rotate.")))));
		return;
	}
	GrabbedItem = nullptr;
	bGrabbedRotation = false;
	Rebuild();
}

FReply UQRInventoryGridWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (QRKeys::Is(EQRKey::Reload, Key) && GrabbedItem && !ContextMenu && !InspectPopup && !InKeyEvent.IsRepeat())
	{
		bGrabbedRotation = !bGrabbedRotation;
		QRUISound::PlayClick(this);
		Rebuild(); // refresh legal destinations without committing the rotation
		if (Preview) UpdateDrop(LastPointer);
		return FReply::Handled();
	}
	// 1-9 over an item binds it to that hotbar slot. Handled here so the
	// key never also reaches the game's own 1-9 (select) binding.
	for (int32 i = 0; i < 9; ++i)
	{
		if (!QRKeys::Is(static_cast<EQRKey>(int32(EQRKey::Slot1) + i), Key)) continue;
		if (InKeyEvent.IsRepeat()) return FReply::Handled();
		UQRItemInstance* Target = GrabbedItem ? GrabbedItem.Get() : HoveredItem.Get();
		if (Target && !ContextMenu && !InspectPopup) BindToHotbar(Target, i);
		return FReply::Handled();
	}
	if (Key == EKeys::Escape)
	{
		if (PressedItem)
		{
			EndDrag(true);
			Rebuild();
			return FReply::Handled().ReleaseMouseCapture();
		}
		if (InspectPopup) { HideInspectPopup(); return FReply::Handled(); }
		if (ContextMenu) { CloseContextMenu(); return FReply::Handled(); }
		if (GrabbedItem)
		{
			GrabbedItem = nullptr;
			bGrabbedRotation = false;
			Rebuild();
			return FReply::Handled();
		}
		// UI-2: Esc removed the grid but left UI input on — the player
		// could not move until they pressed I twice.
		APlayerController* PC = GetOwningPlayer();
		RemoveFromParent();
		QRUIInput::ReturnToGame(PC);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

// ─── Right-click + context menu ───────────────────────────────────

void UQRInventoryGridWidget::HandleItemHovered(UQRItemInstance* Item)
{
	HoveredItem = Item;
	UpdateHint();
}

void UQRInventoryGridWidget::HandleItemUnhovered(UQRItemInstance* Item)
{
	if (HoveredItem == Item) { HoveredItem = nullptr; UpdateHint(); }
}

bool UQRInventoryGridWidget::CanEquipItem(UQRItemInstance* Item) const
{
	if (!Item || !Item->Definition) return false;
	// Worn, or held in the hand: what the quick bar takes can be held.
	return UQRInventoryComponent::WearSlotOf(Item->Definition) != EQRArmourSlot::None
		|| Item->Definition->ContainerSlot != EQRContainerSlotType::None
		|| UQRHotbarComponent::IsQuickUsable(Item);
}

bool UQRInventoryGridWidget::IsItemEquipped(UQRItemInstance* Item) const
{
	if (!Item || !Inventory) return false;
	if (Inventory->HandSlot                       == Item) return true;
	if (Inventory->OffhandSlot                    == Item) return true;
	if (Inventory->EquippedHelm                   == Item) return true;
	if (Inventory->EquippedChestArmour            == Item) return true;
	if (Inventory->EquippedLegsArmour             == Item) return true;
	if (Inventory->EquippedChestRig               == Item) return true;
	if (Inventory->EquippedBackpack               == Item) return true;
	return false;
}

FReply UQRInventoryGridWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry,
	const FPointerEvent& InMouseEvent)
{
	if (InspectPopup || PressedItem) return FReply::Handled();
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		// Local position within this widget -- robust against the widget not
		// sitting at screen 0,0 (the menu was placing wrong before).
		const FVector2D Local = InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition());
		if (HoveredItem)
		{
			OpenContextMenu(HoveredItem, Local);
		}
		else
		{
			CloseContextMenu();
		}
		return FReply::Handled();
	}
	// Outside-click close is handled by the full-screen backdrop button the
	// menu spawns; nothing to do here for LMB.
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

// "2 Cloth Patch"
static FString QRRepairCost(const UQRItemDefinition* Def)
{
	return FString::Printf(TEXT("%d %s"), Def->RepairCount, *FQRItemCatalog::DisplayNameOf(Def->RepairItemId).ToString());
}

static UTextBlock* _MakeMenuLabel(UWidgetTree* Tree, const FString& Text)
{
	UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	FSlateFontInfo Font = T->GetFont();
	Font.Size = 12;
	T->SetFont(Font);
	return T;
}

void UQRInventoryGridWidget::OpenContextMenu(UQRItemInstance* Item, FVector2D ScreenPos, bool bConfirmDestroy)
{
	CloseContextMenu();
	if (!Item) return;

	ContextTarget = Item;
	LastContextMenuPos = ScreenPos;

	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root) return;

	// Full-screen invisible backdrop that intercepts off-menu clicks. It's a
	// real UQRInventoryActionButton with ActionId=6 -> CloseContextMenu.
	{
		UQRInventoryActionButton* Backdrop = WidgetTree->ConstructWidget<UQRInventoryActionButton>(UQRInventoryActionButton::StaticClass());
		Backdrop->OwnerWidget = this;
		Backdrop->ActionId = 6;
		FButtonStyle BStyle = Backdrop->GetStyle();
		const FLinearColor Clear(0, 0, 0, 0.01f);   // hit-testable but invisible
		BStyle.Normal.TintColor  = FSlateColor(Clear);
		BStyle.Hovered.TintColor = FSlateColor(Clear);
		BStyle.Pressed.TintColor = FSlateColor(Clear);
		Backdrop->SetStyle(BStyle);
		UCanvasPanelSlot* BD = Root->AddChildToCanvas(Backdrop);
		if (BD)
		{
			BD->SetAnchors(FAnchors(0, 0, 1, 1));
			BD->SetOffsets(FMargin(0));
			BD->SetZOrder(100);   // above grids, below the menu itself
		}
		ContextBackdrop = Backdrop;
	}

	// Clamp in root coordinates, with a scroll fallback for short windows.
	ContextMenu = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	ContextMenu->SetBrushColor(QRFieldUI::Ink);
	ContextMenu->SetPadding(FMargin(2));

	UCanvasPanelSlot* RootSlot = Root->AddChildToCanvas(ContextMenu);
	if (RootSlot)
	{
		RootSlot->SetAnchors(FAnchors(0, 0));
		const FVector2D View = GetCachedGeometry().GetLocalSize();
		const auto Horizontal = QRFieldGeometry::Popup(View.X,ScreenPos.X,248.);
		const auto Vertical = QRFieldGeometry::Popup(View.Y,ScreenPos.Y,bConfirmDestroy ? 156. : 320.);
		RootSlot->SetSize(FVector2D(Horizontal.Size,Vertical.Size));
		RootSlot->SetPosition(FVector2D(Horizontal.Position,Vertical.Position));
		RootSlot->SetZOrder(101);   // above the backdrop
	}

	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	auto* Actions = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Actions->AddChild(List);
	ContextMenu->SetContent(Actions);

	// Header: item id, dim.
	{
		UTextBlock* Header = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Header->SetAutoWrapText(true);
		Header->SetText(FText::FromString(QRGridStackName(Item)));
		Header->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f, 1.0f)));
		FSlateFontInfo Font = Header->GetFont();
		Font.Size = 11;
		Header->SetFont(Font);
		UVerticalBoxSlot* HS = List->AddChildToVerticalBox(Header);
		if (HS) HS->SetPadding(FMargin(10, 6, 10, 8));
	}

	// Helper -- the proven button-subclass pattern (bind in the button's
	// own ctor). The previous fix had this but the autosize-collapse bug
	// killed the hit area; now that ContextMenu is a Border the buttons
	// get real geometry.
	auto AddRow = [&](const FString& Label, int32 ActionId)
	{
		UQRInventoryActionButton* B = WidgetTree->ConstructWidget<UQRInventoryActionButton>(UQRInventoryActionButton::StaticClass());
		B->OwnerWidget = this;
		B->ActionId = ActionId;
		QRFieldUI::Style(B,(ActionId==4 || ActionId==8) ? QRFieldUI::Danger : QRFieldUI::Well,8,5);

		// Pad the label inside the button so the row has a sane minimum width.
		UTextBlock* T = _MakeMenuLabel(WidgetTree, Label);
		USizeBox* Sz = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Sz->SetMinDesiredWidth(140.0f);
		Sz->SetContent(T);
		B->SetContent(Sz);

		UVerticalBoxSlot* S = List->AddChildToVerticalBox(B);
		if (S) S->SetPadding(FMargin(2));
	};

	// UI-4: one misclick used to destroy an item. Destroy now re-opens
	// the menu with only the confirm row.
	if (bConfirmDestroy)
	{
		AddRow(TEXT("Confirm destroy"), 8);
		AddRow(TEXT("Cancel"),          5);
		return;
	}

	// ActionId: 1=Equip 2=Remove 3=Inspect 4=Destroy 5=Cancel 9=Drop 14=Repair
	// 15=Use.
	const FText UseLabel = AQRCharacter::UseVerb(Item);
	if (!UseLabel.IsEmpty()) AddRow(UseLabel.ToString(), 15);
	if (UQRFoodLore::CanTaste(Item)) AddRow(TEXT("Taste a little"), 16);
	if (UQRFoodLore::CanTest(Cast<AQRCharacter>(Inventory->GetOwner()), Item)) AddRow(TEXT("Test at the Research Bench"), 17);
	if (CanEquipItem(Item) && !IsItemEquipped(Item)) AddRow(TEXT("Equip"),  1);
	// Armour or a pack too big for the pockets is carried in the hands, and
	// from there it had no way on: only Remove (no cells) and Drop.
	const bool bHeldWearable = (Inventory->HandSlot == Item || Inventory->OffhandSlot == Item)
		&& (UQRInventoryComponent::WearSlotOf(Item->Definition) != EQRArmourSlot::None
			|| Item->Definition->ContainerSlot != EQRContainerSlotType::None);
	if (bHeldWearable)                                AddRow(TEXT("Wear"),   1);
	if (IsItemEquipped(Item))                         AddRow(TEXT("Remove"), 2);
	if (!Item->Definition->RepairItemId.IsNone() && Item->Durability >= 0.0f
		&& Item->Durability < Item->Definition->MaxDurability - 0.5f)
	{
		AddRow(FString::Printf(TEXT("Repair  (%s)"), *QRRepairCost(Item->Definition)), 14);
	}
	FitTargets.Reset();
	LoadChoices.Reset();
	if (const UQRWeaponComponent* Guns = FindWeapon())
	{
		// A part: every carried gun that takes it now.
		if (UQRWeaponComponent::SlotOfPart(Item->Definition->ItemId) != EQRAttachSlot::None)
		{
			auto Offer = [&](UQRItemInstance* Gun)
			{
				FText Why;
				if (!Gun || FitTargets.Num() >= 8 || FitTargets.Contains(Gun) || !Guns->CanFit(Gun, Item, Why)) return;
				AddRow(FString::Printf(TEXT("Fit to %s"), *QRGridDisplayName(Gun->Definition).Left(30)), FirstFitRow+FitTargets.Num());
				FitTargets.Add(Gun);
			};
			Offer(Inventory->HandSlot);
			Offer(Inventory->OffhandSlot);
			for (UQRItemInstance* Gun : Inventory->Items) Offer(Gun);
		}
		// A spare magazine: rounds in, rounds out.
		if (Guns->CanFill(Item)) AddRow(Item->RoundsInside() > 0 ? TEXT("Fill up") : TEXT("Fill"), 18);
		if (Item->RoundsInside() > 0) AddRow(TEXT("Take the rounds out"), 19);
		// A gun: what is on it.
		for (int32 At = int32(EQRAttachSlot::Muzzle); At <= int32(EQRAttachSlot::Optic); ++At)
		{
			const FName Part = UQRWeaponComponent::GetFittedPart(Item, EQRAttachSlot(At));
			if (!Part.IsNone())
				AddRow(FString::Printf(TEXT("Take off %s"), *FQRItemCatalog::DisplayNameOf(Part).ToString().Left(30)), FirstUnfitRow+At);
		}
		// The weapon in hand, or a stack of arrows or rounds for it: what it
		// shoots next.
		TArray<FName> Types;
		Guns->GetCarriedAmmoTypes(Types);
		for (const FName& Type : Types)
		{
			const bool bThisStack = UQRWeaponComponent::KindOf(Item) == Type;
			if (Type == Guns->GetLoadedKind() || (Inventory->HandSlot != Item && !bThisStack)) continue;
			AddRow(bThisStack && Inventory->HandSlot
				? FString::Printf(TEXT("Load in %s"), *QRGridDisplayName(Inventory->HandSlot->Definition).Left(30))
				: FString::Printf(TEXT("Load %s"), *UQRWeaponComponent::KindName(Type).ToString().Left(30)), FirstLoadRow+LoadChoices.Num());
			LoadChoices.Add(Type);
		}
	}
	AddRow(TEXT("Inspect"), 3);
	if (Inventory && Inventory->Items.Contains(Item) && Item->Quantity>1 && Item->LiquidML==0 && Item->LoadedRounds<0)
	{
		AddRow(TEXT("Split one"),10);
		if (Item->Quantity>3)
			AddRow(FString::Printf(TEXT("Split half  (%d)"),Item->Quantity/2),11);
	}
	if (UQRHotbarComponent* Bar = FindHotbar())
	{
		const int32 Bound = Bar->FindSlotOf(Item);
		const int32 Free  = Bar->FirstEmptySlot();
		if (Bound >= 0) AddRow(FString::Printf(TEXT("Off quick slot %d"), Bound+1), 13);
		else if (Free >= 0 && UQRHotbarComponent::IsQuickUsable(Item))
			AddRow(FString::Printf(TEXT("Quick slot %d"), Free+1), 12);
	}
	AddRow(TEXT("Drop"),    9);
	AddRow(TEXT("Destroy"), 4);
	AddRow(TEXT("Cancel"),  5);
}

UQRWeaponComponent* UQRInventoryGridWidget::FindWeapon() const
{
	const AQRCharacter* Carrier = Inventory ? Cast<AQRCharacter>(Inventory->GetOwner()) : nullptr;
	return Carrier ? Carrier->Weapon.Get() : nullptr;
}

void UQRInventoryGridWidget::ShowStatus(const FText& Message)
{
	if (StatusText && !Message.IsEmpty()) StatusText->SetText(QRKeys::Say(Message));
}

void UQRInventoryGridWidget::HandleWeaponRow(UQRItemInstance* Item, int32 ActionId)
{
	UQRWeaponComponent* Guns = FindWeapon();
	UQRItemInstance* Gun = FitTargets.IsValidIndex(ActionId-FirstFitRow) ? FitTargets[ActionId-FirstFitRow].Get() : nullptr;
	const FName Arrow = LoadChoices.IsValidIndex(ActionId-FirstLoadRow) ? LoadChoices[ActionId-FirstLoadRow] : FName();
	CloseContextMenu();
	if (!Guns) return;
	// The weapon says how it went (OnWeaponNotice); a guest hears it when the
	// host answers.
	if (ActionId >= FirstLoadRow) { if (!Arrow.IsNone()) Guns->RequestLoadAmmo(Arrow); }
	else if (ActionId >= FirstUnfitRow) Guns->RequestUnfit(Item, EQRAttachSlot(ActionId-FirstUnfitRow));
	else if (Gun) Guns->RequestFit(Gun, Item);
	Rebuild();
}

UQRHotbarComponent* UQRInventoryGridWidget::FindHotbar() const
{
	const AActor* OwnerActor = Inventory ? Inventory->GetOwner() : nullptr;
	return OwnerActor ? OwnerActor->FindComponentByClass<UQRHotbarComponent>() : nullptr;
}

bool UQRInventoryGridWidget::BindToHotbar(UQRItemInstance* Item, int32 SlotIndex)
{
	UQRHotbarComponent* Bar = FindHotbar();
	if (!Bar || !Item || !Item->Definition) return false;
	FString Msg;
	bool bOk = false;
	if (SlotIndex < 0)
	{
		// Menu "Off quick slot": clear wherever it sits.
		const int32 Bound = Bar->FindSlotOf(Item);
		if (Bound >= 0) { Bar->RequestBind(Bound, nullptr); bOk = true; }
		Msg = FString::Printf(TEXT("%s is off the quick bar."), *QRGridDisplayName(Item->Definition).Left(40));
	}
	else if (!UQRHotbarComponent::IsQuickUsable(Item))
	{
		Msg = TEXT("Only what you can use or hold goes on the quick bar.");
	}
	else if (Bar->FindSlotOf(Item) == SlotIndex)
	{
		Msg = FString::Printf(TEXT("Already on quick slot %d."), SlotIndex+1);
		bOk = true;
	}
	else
	{
		Bar->RequestBind(SlotIndex, Item);
		bOk = true;
		Msg = FString::Printf(TEXT("%s on quick slot %d."), *QRGridDisplayName(Item->Definition).Left(40), SlotIndex+1);
	}
	if (bOk) QRUISound::PlayConfirm(this);
	else QRUISound::PlayDeny(this);
	if (StatusText) StatusText->SetText(FText::FromString(Msg));
	return bOk;
}

void UQRInventoryGridWidget::OpenContextMenuForEquipped(UQRItemInstance* Item, FVector2D ScreenPos)
{
	OpenContextMenu(Item, ScreenPos);
}

void UQRInventoryGridWidget::CloseContextMenu()
{
	if (ContextBackdrop)
	{
		ContextBackdrop->RemoveFromParent();
		ContextBackdrop = nullptr;
	}
	if (ContextMenu)
	{
		ContextMenu->RemoveFromParent();
		ContextMenu = nullptr;
	}
	ContextTarget = nullptr;
}

void UQRInventoryGridWidget::HandleContextAction(int32 ActionId)
{
	// 6 = backdrop click (close), 7 = inspect popup close.
	if (ActionId == 6) { CloseContextMenu(); return; }
	if (ActionId == 7) { HideInspectPopup();  return; }

	UQRItemInstance* Item = ContextTarget;
	if (!Inventory || !Item || !Item->Definition || (!Inventory->Items.Contains(Item) && !IsItemEquipped(Item)))
	{
		CloseContextMenu();
		return;
	}

	if (ActionId >= FirstFitRow) { HandleWeaponRow(Item, ActionId); return; }

	switch (ActionId)
	{
	case 15: // Use. What came of it arrives as a note (ShowStatus).
	{
		AQRCharacter* User = Cast<AQRCharacter>(Inventory->GetOwner());
		CloseContextMenu();
		if (User) User->RequestUseItem(Item);
		Rebuild();
		return;
	}
	case 16: // Taste a little
	case 17: // Test at the Research Bench. The answer arrives as a note.
	{
		AQRCharacter* User = Cast<AQRCharacter>(Inventory->GetOwner());
		CloseContextMenu();
		UQRFoodLore::Ask(User, ActionId == 16 ? UQRFoodLore::Taste : UQRFoodLore::Test, Item);
		Rebuild();
		return;
	}
	case 18: // Fill a spare magazine
	case 19: // Take the rounds out of it. The weapon says how it went.
		CloseContextMenu();
		if (UQRWeaponComponent* Guns = FindWeapon()) Guns->RequestFill(Item, ActionId == 19);
		Rebuild();
		return;
	case 1: // Equip
	{
		const bool bWorn = UQRInventoryComponent::WearSlotOf(Item->Definition) != EQRArmourSlot::None;
		const bool bPack = Item->Definition->ContainerSlot != EQRContainerSlotType::None;
		const bool bOk = Inventory->Request(bWorn ? EQRInventoryRequest::EquipArmour
			: bPack ? EQRInventoryRequest::EquipContainer : EQRInventoryRequest::EquipHand, Item);
		CloseContextMenu();
		Rebuild();
		if (bOk) QRUISound::PlayConfirm(this);
		else
		{
			QRUISound::PlayDeny(this);
			ShowEquipFailure();
		}
		return;
	}
	case 14: // Repair
	{
		const UQRItemDefinition* Def = Item->Definition;
		const FString Cost = QRRepairCost(Def);
		const int32 After = QRFieldGeometry::Condition(
			FMath::Min(Def->MaxDurability, Item->Durability + Def->MaxDurability * Def->RepairShare), Def->MaxDurability);
		CloseContextMenu();
		const bool bOk = Inventory->Request(EQRInventoryRequest::Repair, Item);
		Rebuild();
		if (bOk) QRUISound::PlayConfirm(this);
		else     QRUISound::PlayDeny(this);
		if (StatusText) StatusText->SetText(FText::FromString(bOk
			? FString::Printf(TEXT("%s repaired to %d%%."), *QRGridDisplayName(Def).Left(40), After)
			: FString::Printf(TEXT("Needs %s."), *Cost)));
		return;
	}
	case 2: // Remove (unequip)
		CloseContextMenu();
		RemoveGear(Item);
		return;
	case 10:
	case 11:
	{
		const int32 Take = ActionId==10 ? 1 : Item->Quantity/2;
		CloseContextMenu();
		if (!Inventory->Request(EQRInventoryRequest::Split,Item,EQRContainerKind::None,Take))
		{
			QRUISound::PlayDeny(this);
			if (StatusText) StatusText->SetText(FText::FromString(TEXT("Could not split. Check free slots and grid space.")));
		}
		else QRUISound::PlayConfirm(this);
		return;
	}
	case 3: // Inspect
		ShowInspectPopup(Item);
		CloseContextMenu();
		return;  // keep inspect popup open
	case 4: // Destroy -- ask first. Return before the trailing
	        // CloseContextMenu, which would null ContextTarget again.
	{
		const FVector2D Pos = LastContextMenuPos;
		CloseContextMenu();
		OpenContextMenu(Item, Pos, /*bConfirmDestroy*/ true);
		return;
	}
	case 8: // Confirm destroy
	{
		// The old path did Items.Remove directly: no OnInventoryChanged, so
		// the hotbar kept a ghost of the item, offhand items were missed,
		// and a failed pack unequip silently did nothing.
		if (Inventory->Request(EQRInventoryRequest::Destroy, Item))
		{
			if (HoveredItem == Item) { HoveredItem = nullptr; UpdateHint(); }
		}
		else
		{
			QRUISound::PlayDeny(this);
		}
		break;
	}
	case 12: // Quick slot (first free)
	case 13: // Off the quick bar
	{
		UQRHotbarComponent* Bar = FindHotbar();
		const int32 QuickSlot = (ActionId == 12 && Bar) ? Bar->FirstEmptySlot() : -1;
		CloseContextMenu();
		if (ActionId == 12 && QuickSlot < 0)
		{
			QRUISound::PlayDeny(this);
			if (StatusText) StatusText->SetText(FText::FromString(TEXT("Quick bar is full. Hover an item and press 1-9 to replace a slot.")));
		}
		else BindToHotbar(Item, QuickSlot);
		Rebuild();
		return;
	}
	case 9: // Drop to the ground
	{
		UQRHotbarComponent* Bar = FindHotbar();
		if (Bar && Bar->RequestDrop(Item))
		{
			if (HoveredItem == Item) { HoveredItem = nullptr; UpdateHint(); }
		}
		else
		{
			QRUISound::PlayDeny(this);
		}
		break;
	}
	case 5: // Cancel
	default:
		break;
	}

	CloseContextMenu();
	Rebuild();
}

void UQRInventoryGridWidget::ShowInspectPopup(UQRItemInstance* Item)
{
	HideInspectPopup();
	if (!Inventory || !Item || !Item->Definition) return;

	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root) return;

	InspectPopup = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	InspectPopup->SetBrushColor(FLinearColor(.002f,.005f,.01f,.8f));
	auto* RS = Root->AddChildToCanvas(InspectPopup);
	RS->SetAnchors(FAnchors(0,0,1,1));
	RS->SetOffsets(FMargin(0));
	RS->SetZOrder(200);
	auto* Layer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	InspectPopup->SetContent(Layer);
	auto* Frame = QRFieldUI::Sheet(WidgetTree,Layer,490,486);
	auto* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Frame->SetContent(Body);
	QRFieldUI::Line(WidgetTree,Body,TEXT("ITEM DETAILS"),13,QRFieldUI::Ice,125,12);
	auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Body->AddChildToVerticalBox(Scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Scroll->AddChild(Col);

	const UQRItemDefinition* Def = Item->Definition;
	auto Field = [&](const FString& Label, const FString& Value)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetAutoWrapText(true);
		T->SetText(FText::FromString(FString::Printf(TEXT("%s    %s"), *Label, *Value)));
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		FSlateFontInfo F = T->GetFont(); F.Size = 12; T->SetFont(F);
		UVerticalBoxSlot* S = Col->AddChildToVerticalBox(T);
		if (S) S->SetPadding(FMargin(14, 4));
	};

	QRFieldUI::Line(WidgetTree,Col,QRGridStackName(Item),18,QRFieldUI::Paper,0,6)->SetAutoWrapText(true);
	const FString Grade = FQRItemCatalog::Grade(Def->ItemId);
	if (!Grade.IsEmpty()) QRFieldUI::Line(WidgetTree,Col,Grade,12,QRFieldUI::Dawn,0,8);

	// Show real worn-slot differences, with cost metrics scored in reverse.
	const UQRItemInstance* Worn = nullptr;
	if (Def->ContainerSlot!=EQRContainerSlotType::None) Worn = Inventory->GetEquippedContainer(Def->ContainerSlot);
	else if (Def->WearSlot!=EQRArmourSlot::None) Worn = Inventory->GetEquippedArmour(Def->WearSlot);
	else if (Inventory->HandSlot && Inventory->HandSlot->Definition &&
		Inventory->HandSlot->Definition->Category==Def->Category) Worn = Inventory->HandSlot.Get();
	const float Coverage = UQRInventoryComponent::ArmourProtection(Def);
	if (Coverage>0) Field(TEXT("Protection"),FString::Printf(TEXT("%.1f%%"),Coverage*100));
	if (Def->ContainerSlot!=EQRContainerSlotType::None)
		Field(TEXT("Storage"),FString::Printf(TEXT("%d × %d    +%.1f kg    +%.1f L"),
			Def->ContainerGridW,Def->ContainerGridH,Def->ContainerCarryBonusKg,Def->ContainerVolumeBonusLiters));
	if (Worn && Worn!=Item && Worn->Definition)
	{
		const UQRItemDefinition* Old = Worn->Definition;
		auto* Compare = QRFieldUI::Line(WidgetTree,Col,TEXT("Compared with ")+QRGridDisplayName(Old),13,QRFieldUI::Ice,0,5);
		Compare->SetAutoWrapText(true);
		auto Delta = [&](const TCHAR* Label, float Change, const TCHAR* Unit, bool bCost=false)
		{
			if (FMath::Abs(Change)<.005f) return;
			const bool bGain = (Change>0)!=bCost;
			QRFieldUI::Line(WidgetTree,Col,FString::Printf(TEXT("%s    %+.2f %s"),Label,Change,Unit),12,
				bGain ? FLinearColor(.37f,.93f,.64f) : FLinearColor(1.f,.51f,.36f),0,4);
		};
		Delta(TEXT("Weight"),Def->MassKg-Old->MassKg,TEXT("kg"),true);
		Delta(TEXT("Volume"),Def->VolumeLiters-Old->VolumeLiters,TEXT("L"),true);
		Delta(TEXT("Protection"),100*(Coverage-UQRInventoryComponent::ArmourProtection(Old)),TEXT("percentage points"));
		Delta(TEXT("Carry limit"),Def->ContainerCarryBonusKg-Old->ContainerCarryBonusKg,TEXT("kg"));
		Delta(TEXT("Pack volume"),Def->ContainerVolumeBonusLiters-Old->ContainerVolumeBonusLiters,TEXT("L"));
		Delta(TEXT("Grid"),float(Def->ContainerGridW*Def->ContainerGridH-Old->ContainerGridW*Old->ContainerGridH),TEXT("cells"));
		if (Def->MaxDurability>0 && Old->MaxDurability>0)
			Delta(TEXT("Durability"),Item->Durability-Worn->Durability,TEXT("points"));
	}
	Field(TEXT("Category"), StaticEnum<EQRItemCategory>()->GetDisplayNameTextByValue(
		static_cast<int64>(Def->Category)).ToString());
	Field(TEXT("Mass"),     FString::Printf(TEXT("%.2f kg"), Def->MassKg));
	Field(TEXT("Volume"),   FString::Printf(TEXT("%.2f L"),  Def->VolumeLiters));
	Field(TEXT("Stack"),    FString::Printf(TEXT("%d / %d"),Item->Quantity,Def->MaxStackSize));
	if (Def->MaxDurability > 0.0f)
		Field(TEXT("Durability"), FString::Printf(TEXT("%.0f / %.0f"), Item->Durability < 0 ? Def->MaxDurability : Item->Durability, Def->MaxDurability));
	if (!Def->RepairItemId.IsNone())
		Field(TEXT("Repair"), FString::Printf(TEXT("%s, mends %.0f%%"), *QRRepairCost(Def), Def->RepairShare*100.f));
	if (Def->Category==EQRItemCategory::Food)
	{
		const float Age=Item->SpoilProgress;
		Field(TEXT("Condition"),Age>=1.f ? TEXT("Rotten") : Age>=.75f ? TEXT("Spoiled") :
			Age>=.4f ? TEXT("Aging") : TEXT("Fresh"));
		Field(TEXT("Food"),UQRFoodLore::Describe(Item).ToString());   // what people here know about eating it
	}
	if (const FString Loaded = Item->DescribeLoad(); !Loaded.IsEmpty())   // rough, good or match rounds
		Field(TEXT("Rounds"), Loaded);
	if (Def->LiquidCapacityML > 0)   // F10-11: level + safety
		Field(TEXT("Water"), FString::Printf(TEXT("%s (holds %d mL)"),
			*Item->GetLiquidLabel(), Def->LiquidCapacityML));
	if (!Def->Description.IsEmpty())
		Field(TEXT("Description"), QRKeys::Say(Def->Description.ToString()));

	UQRInventoryActionButton* Close = WidgetTree->ConstructWidget<UQRInventoryActionButton>(UQRInventoryActionButton::StaticClass());
	Close->OwnerWidget = this;
	Close->ActionId = 7;   // InspectClose
	Close->SetContent(_MakeMenuLabel(WidgetTree, TEXT("Close")));
	QRFieldUI::Style(Close,QRFieldUI::Action);
	UVerticalBoxSlot* CS = Body->AddChildToVerticalBox(Close);
	if (CS) CS->SetPadding(FMargin(14, 10, 14, 14));
}

void UQRInventoryGridWidget::HideInspectPopup()
{
	if (InspectPopup)
	{
		InspectPopup->RemoveFromParent();
		InspectPopup = nullptr;
	}
}

void UQRInventoryGridWidget::HandleSort()
{
	if (!Inventory || PressedItem) return;
	GrabbedItem = nullptr;
	bGrabbedRotation = false;
	const bool bSorted = Inventory->Request(EQRInventoryRequest::Sort, nullptr);
	if (!bSorted) Rebuild();
	if (StatusText) StatusText->SetText(FText::FromString(bSorted
		? TEXT("Sorted each container by size and category.")
		: TEXT("Could not fit the new layout. Original positions kept.")));
}

// Capture the press before the child button eats it. A short click still
// invokes the original keyboard/two-click path when the pointer is released.
FReply UQRInventoryGridWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geo, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton()==EKeys::LeftMouseButton && HoveredItem && !ContextMenu && !InspectPopup &&
		Inventory && Inventory->Items.Contains(HoveredItem) && !PressedItem)
	{
		PressedItem = HoveredItem;
		PressPoint = Event.GetScreenSpacePosition();
		return FReply::Handled().CaptureMouse(TakeWidget()).SetUserFocus(TakeWidget());
	}
	return Super::NativeOnPreviewMouseButtonDown(Geo,Event);
}

FReply UQRInventoryGridWidget::NativeOnMouseMove(const FGeometry& Geo, const FPointerEvent& Event)
{
	if (!PressedItem) return Super::NativeOnMouseMove(Geo,Event);
	const FVector2D Pointer = Event.GetScreenSpacePosition();
	if (!Preview && (Pointer-PressPoint).SizeSquared()>=36.)
	{
		auto* Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
		if (!Canvas || !Inventory || !Inventory->Items.Contains(PressedItem))
		{
			EndDrag(true);
			return FReply::Handled().ReleaseMouseCapture();
		}
		if (GrabbedItem!=PressedItem) bGrabbedRotation = PressedItem->bRotated;
		GrabbedItem = PressedItem;
		Preview = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Preview->SetVisibility(ESlateVisibility::HitTestInvisible);
		Canvas->AddChildToCanvas(Preview)->SetZOrder(80);
		Rebuild();
	}
	if (Preview) UpdateDrop(Pointer);
	return FReply::Handled();
}

void UQRInventoryGridWidget::UpdateDrop(const FVector2D& Pointer)
{
	LastPointer = Pointer;
	DropGear = 0;
	DropCell = INDEX_NONE;
	if (!Preview || !Inventory || !GrabbedItem || !StorageScroll || !PaperDoll) return;
	const FGeometry& RootGeo = GetCachedGeometry();
	auto Show = [&](FVector2D Start, FVector2D End, bool bOK)
	{
		auto* Area = CastChecked<UCanvasPanelSlot>(Preview->Slot);
		Area->SetPosition(Start);
		Area->SetSize(End-Start);
		Preview->SetBrushColor(bOK ? FLinearColor(.07f,.85f,.65f,.56f) : FLinearColor(.94f,.16f,.09f,.58f));
	};
	for (int32 I=0; I<PaperDoll->GetChildrenCount(); ++I)
	{
		auto* Gear = Cast<UQRInventoryEquipButton>(PaperDoll->GetChildAt(I));
		if (!Gear) continue;
		const FGeometry& G = Gear->GetCachedGeometry();
		if (!G.IsUnderLocation(Pointer)) continue;
		if (FitsSlot(Gear->KindIndex)) DropGear = Gear->KindIndex;
		Show(RootGeo.AbsoluteToLocal(G.LocalToAbsolute(FVector2D::ZeroVector)),
			RootGeo.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize())),DropGear!=0);
		return;
	}
	const FGeometry& Clip = StorageScroll->GetCachedGeometry();
	if (Clip.IsUnderLocation(Pointer))
	{
		for (auto Kind : {EQRContainerKind::Body,EQRContainerKind::ChestRig,EQRContainerKind::Backpack})
		{
			auto* Grid = Kind==EQRContainerKind::Body ? BodyGrid.Get() :
				Kind==EQRContainerKind::ChestRig ? ChestGrid.Get() : BackpackGrid.Get();
			int32 W,H;
			if (!Grid || !Inventory->GetGridSize(Kind,W,H) || CellSize<=0) continue;
			const FGeometry& G = Grid->GetCachedGeometry();
			if (!G.IsUnderLocation(Pointer)) continue;
			const FVector2D Local = G.AbsoluteToLocal(Pointer);
			const int32 X = QRFieldGeometry::DropIndex(Local.X,CellSize,W);
			const int32 Y = QRFieldGeometry::DropIndex(Local.Y,CellSize,H);
			if (X<0 || Y<0) continue;
			int32 SX,SY;
			Inventory->GetItemFootprint(GrabbedItem,SX,SY);
			if (GrabbedItem->bRotated!=bGrabbedRotation) Swap(SX,SY);
			if (Inventory->IsRectFree(Kind,X,Y,SX,SY,GrabbedItem) || Inventory->MergeTargetAt(GrabbedItem,Kind,X,Y,bGrabbedRotation))
				DropCell = UQRInventoryCellButton::Pack(Kind,X,Y);
			const FVector2D Start = G.LocalToAbsolute(FVector2D(X*CellSize,Y*CellSize));
			const FVector2D End = G.LocalToAbsolute(FVector2D((X+SX)*CellSize,(Y+SY)*CellSize));
			const FVector2D Max = Clip.LocalToAbsolute(Clip.GetLocalSize());
			const FVector2D Min = Clip.LocalToAbsolute(FVector2D::ZeroVector);
			Show(RootGeo.AbsoluteToLocal(FVector2D(FMath::Max(Start.X,Min.X),FMath::Max(Start.Y,Min.Y))),
				RootGeo.AbsoluteToLocal(FVector2D(FMath::Min(End.X,Max.X),FMath::Min(End.Y,Max.Y))),DropCell!=INDEX_NONE);
			return;
		}
	}
	const FVector2D At = RootGeo.AbsoluteToLocal(Pointer);
	Show(At-FVector2D(9,9),At+FVector2D(9,9),false);
}

void UQRInventoryGridWidget::EndDrag(bool bCancel)
{
	PressedItem = nullptr;
	if (!Preview) return;
	Preview->RemoveFromParent();
	Preview = nullptr;
	if (bCancel)
	{
		GrabbedItem = nullptr;
		bGrabbedRotation = false;
	}
}

FReply UQRInventoryGridWidget::NativeOnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& Event)
{
	if (!PressedItem && HasMouseCapture() && Event.GetEffectingButton()==EKeys::LeftMouseButton)
		return FReply::Handled().ReleaseMouseCapture();
	if (!PressedItem || Event.GetEffectingButton()!=EKeys::LeftMouseButton)
		return Super::NativeOnMouseButtonUp(Geo,Event);
	auto* Item = PressedItem.Get();
	const bool bDrag = Preview!=nullptr;
	if (bDrag) UpdateDrop(Event.GetScreenSpacePosition());
	EndDrag(false);
	if (!bDrag) HandleItemClicked(Item);
	else if (DropGear) HandleEquipSlotClicked(DropGear);
	else if (DropCell!=INDEX_NONE) HandleCellClicked(DropCell);
	else
	{
		GrabbedItem = nullptr;
		bGrabbedRotation = false;
		Rebuild();
		QRUISound::PlayDeny(this);
	}
	return FReply::Handled().ReleaseMouseCapture();
}

void UQRInventoryGridWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	Super::NativeOnMouseCaptureLost(Event);
	if (PressedItem)
	{
		EndDrag(true);
		Rebuild();
	}
}
