#include "QRInventoryGridWidget.h"
#include "QRFieldUI.h"
#include "QRFieldGeometry.h"
#include "Components/ScrollBox.h"
#include "Components/ProgressBar.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRUISound.h"
#include "QRUIInput.h"
#include "QRHotbarComponent.h"
#include "QRWorldItem.h"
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
	bIsFocusable = true;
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
		QRFieldUI::Type(Title,22,QRFieldUI::Paper,35);
		Title->SetText(FText::FromString(TEXT("Inventory")));
		Head->AddChildToHorizontalBox(Title)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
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

			QRFieldUI::Line(WidgetTree,DollCol,TEXT("EQUIPMENT"),12,QRFieldUI::Ice,130,10);

			// Fixed-size canvas the silhouette + slots are positioned into. A
			// bare UCanvasPanel reports no desired size, so a SizeBox pins the
			// paper-doll footprint and the Border draws the backing panel.
			UBorder* DollFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			DollFrame->SetBrushColor(QRFieldUI::Well);
			UVerticalBoxSlot* DFS = DollCol->AddChildToVerticalBox(DollFrame);
			if (DFS) DFS->SetPadding(FMargin(0));

			USizeBox* DollSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			DollSize->SetWidthOverride(PaperDollWidth);
			DollSize->SetHeightOverride(PaperDollHeight);
			DollFrame->SetContent(DollSize);

			PaperDoll = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
			DollSize->SetContent(PaperDoll);
		}

		// Right column: the three labeled grids stacked.
		{
			UVerticalBox* GridCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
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
				QRFieldUI::Type(L,12,QRFieldUI::Ice,120);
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
		StatusText->SetAutoWrapText(true);
		UpdateHint();
		UVerticalBoxSlot* SS = Column->AddChildToVerticalBox(StatusText);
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
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQRInventoryGridWidget::HandleInventoryChanged);
		Inventory = nullptr;
	}
	Super::NativeDestruct();
}

void UQRInventoryGridWidget::HandleInventoryChanged()
{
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

void UQRInventoryGridWidget::RebuildPaperDoll()
{
	if (!PaperDoll || !Inventory) return;
	PaperDoll->ClearChildren();

	AddSilhouette();

	// Slot positions in PaperDoll-local coordinates. Layout mirrors Tarkov's
	// GEAR tab: head up top, body armour mid-chest, legs lower, rig + pack
	// on the flanks, both hands at the bottom. Sizes anchor to PaperDollSlot.
	static_assert(PaperDollWidth == QRFieldGeometry::DollWidth && PaperDollSlot == QRFieldGeometry::Slot &&
		PaperDollHeight == QRFieldGeometry::DollHeight);
	const float CX  = PaperDollWidth  * 0.5f;
	const float Sz  = PaperDollSlot;
	const float Pad = Sz * 0.5f;

	UQRItemInstance* Helm  = Inventory->GetEquippedArmour(EQRArmourSlot::Helm);
	UQRItemInstance* Chest = Inventory->GetEquippedArmour(EQRArmourSlot::Chest);
	UQRItemInstance* Legs  = Inventory->GetEquippedArmour(EQRArmourSlot::Legs);
	UQRItemInstance* Rig   = Inventory->EquippedChestRig.Get();
	UQRItemInstance* Pack  = Inventory->EquippedBackpack.Get();
	UQRItemInstance* Hand  = Inventory->HandSlot.Get();
	UQRItemInstance* Off   = Inventory->OffhandSlot.Get();

	// Head, body, legs run down the vertical centerline.
	AddPaperDollSlot(TEXT("Helm"),  1, Helm,  CX - Pad,  10.0f);
	AddPaperDollSlot(TEXT("Chest"), 2, Chest, CX - Pad,  10.0f + Sz + 12.0f);
	AddPaperDollSlot(TEXT("Legs"),  3, Legs,  CX - Pad,  10.0f + (Sz + 12.0f) * 2.0f);

	// Rig sits over the right shoulder, backpack over the left -- matches
	// the Tarkov GEAR tab's rig-right / pack-left arrangement.
	AddPaperDollSlot(TEXT("Rig"),      4, Rig,  QRFieldGeometry::RigX,  10.0f + Sz + 12.0f);
	AddPaperDollSlot(TEXT("Backpack"), 5, Pack, QRFieldGeometry::PackX,  10.0f + Sz + 12.0f);

	// Primary + offhand at the bottom, centered.
	const float HandY = PaperDollHeight - Sz - 12.0f;
	AddPaperDollSlot(TEXT("Hand"),    6, Hand, CX - Sz - 6.0f, HandY);
	AddPaperDollSlot(TEXT("Offhand"), 7, Off,  CX + 6.0f,      HandY);
}

void UQRInventoryGridWidget::AddSilhouette()
{
	if (!PaperDoll) return;

	if (BodySilhouette)
	{
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetBrushFromTexture(BodySilhouette, /*bMatchSize*/ false);
		Img->SetColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.90f, 0.35f));
		UCanvasPanelSlot* S = PaperDoll->AddChildToCanvas(Img);
		if (S)
		{
			S->SetAnchors(FAnchors(0, 0, 1, 1));
			S->SetOffsets(FMargin(0));
			S->SetZOrder(0);
		}
		return;
	}

	// Fallback: schematic humanoid drawn from three rounded Borders so the
	// paper-doll still reads as a body when no silhouette texture is set.
	auto AddShape = [&](float X, float Y, float W, float H, FLinearColor Tint)
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Tint);
		UCanvasPanelSlot* S = PaperDoll->AddChildToCanvas(B);
		if (S)
		{
			S->SetPosition(FVector2D(X, Y));
			S->SetSize(FVector2D(W, H));
			S->SetZOrder(0);
		}
	};

	const float CX = PaperDollWidth * 0.5f;
	const FLinearColor Skin(0.30f, 0.32f, 0.36f, 0.55f);

	// Head.
	AddShape(CX - 26, 14, 52, 56, Skin);
	// Torso.
	AddShape(CX - 60, 80, 120, 150, Skin);
	// Legs.
	AddShape(CX - 50, 235, 44, 200, Skin);
	AddShape(CX +  6, 235, 44, 200, Skin);
}

void UQRInventoryGridWidget::AddPaperDollSlot(const TCHAR* Label, int32 KindIndex,
	UQRItemInstance* Item, float X, float Y)
{
	if (!PaperDoll) return;

	UQRInventoryEquipButton* Btn = WidgetTree->ConstructWidget<UQRInventoryEquipButton>(UQRInventoryEquipButton::StaticClass());
	Btn->OwnerWidget = this;
	Btn->KindIndex = KindIndex;
	Btn->SlotItem = Item;

	const bool bMatch = GrabbedItem && FitsSlot(KindIndex);
	QRFieldUI::Style(Btn,bMatch ? QRFieldUI::Action : Item ? FLinearColor(.038f,.096f,.135f) : QRFieldUI::Ink,3,3);
	auto* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	auto* Tag = QRFieldUI::Line(WidgetTree,Box,FString(Label).ToUpper(),9,
		bMatch ? QRFieldUI::Dawn : QRFieldUI::Soft,15,4);
	Tag->SetJustification(ETextJustify::Center);
	const FString Full = Item && Item->Definition ? QRGridDisplayName(Item->Definition) : FString();
	if (Item && Item->Definition)
	{
		if (auto* Texture = Item->Definition->InventoryIcon.LoadSynchronous())
		{
			auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Frame->SetWidthOverride(28);
			Frame->SetHeightOverride(28);
			auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Icon->SetBrushFromTexture(Texture,false);
			Frame->SetContent(Icon);
			Box->AddChildToVerticalBox(Frame)->SetHorizontalAlignment(HAlign_Center);
		}
	}
	FString Short = Full.IsEmpty() ? (bMatch ? TEXT("Place") : TEXT("Empty")) : Full;
	if (Short.Len() > 8) Short = Short.Left(7) + TEXT("…");
	auto* Value = QRFieldUI::Line(WidgetTree,Box,Short,10,Item ? QRFieldUI::Paper : QRFieldUI::Soft);
	Value->SetJustification(ETextJustify::Center);
	Btn->SetToolTipText(FText::FromString(Full.IsEmpty() ? FString(Label) : Full));
	Btn->SetClipping(EWidgetClipping::ClipToBounds);
	Btn->SetContent(Box);

	UCanvasPanelSlot* S = PaperDoll->AddChildToCanvas(Btn);
	if (S)
	{
		S->SetPosition(FVector2D(X, Y));
		// Rig + backpack icons are a bit wider, to read as containers.
		const bool bWide = (KindIndex == 4 || KindIndex == 5);
		S->SetSize(FVector2D(bWide ? QRFieldGeometry::Wide : PaperDollSlot, PaperDollSlot));
		S->SetZOrder(5);
	}
}

bool UQRInventoryGridWidget::FitsSlot(int32 KindIndex) const
{
	if (!GrabbedItem || !GrabbedItem->Definition) return false;
	const UQRItemDefinition* Def = GrabbedItem->Definition;
	const FString Id = Def->ItemId.ToString().ToUpper();
	switch (static_cast<EEquipKind>(KindIndex))
	{
	case EEquipKind::Helm: return Id.StartsWith(TEXT("ARM_")) && Id.Contains(TEXT("HELM"));
	case EEquipKind::Chest: return Id.StartsWith(TEXT("ARM_")) && Id.Contains(TEXT("CHEST"));
	case EEquipKind::Legs: return Id.StartsWith(TEXT("ARM_")) && Id.Contains(TEXT("LEGS"));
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
			bEquipped = Inventory->TryEquipArmour(GrabbedItem);
			break;
		case EEquipKind::Rig:
		case EEquipKind::Backpack:
			bEquipped = (Inventory->TryEquipContainer(GrabbedItem)
				== EQRInventoryResult::Success);
			break;
		case EEquipKind::Hand:
			bEquipped = Inventory->TryEquipToHandSlot(GrabbedItem);
			break;
		case EEquipKind::Offhand:
			bEquipped = Inventory->TryEquipToOffhand(GrabbedItem);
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
			if (StatusText) StatusText->SetText(FText::FromString(TEXT("Could not equip. Check free space and carry limits.")));
		}
		return;
	}

	// Only an empty cursor may remove gear.
	UQRItemInstance* Removed = nullptr;
	switch (Kind)
	{
	case EEquipKind::Helm:     Inventory->TryUnequipArmour(EQRArmourSlot::Helm, Removed); break;
	case EEquipKind::Chest:    Inventory->TryUnequipArmour(EQRArmourSlot::Chest, Removed); break;
	case EEquipKind::Legs:     Inventory->TryUnequipArmour(EQRArmourSlot::Legs, Removed); break;
	case EEquipKind::Rig:      Inventory->TryUnequipContainer(EQRContainerSlotType::ChestRig, Removed); break;
	case EEquipKind::Backpack: Inventory->TryUnequipContainer(EQRContainerSlotType::Backpack, Removed); break;
	case EEquipKind::Hand:     Inventory->ClearHandSlot(); break;
	case EEquipKind::Offhand:  Inventory->ClearOffhand();  break;
	default: break;
	}
	Rebuild();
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
		if (Item->ContainerKind != Kind) continue;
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
	if (Item->Definition)
	{
		auto* Tile = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const FString Full = QRGridDisplayName(Item->Definition);
		ItemBtn->SetToolTipText(FText::FromString(Full));
		const int32 Limit = FMath::Max(3,int32((W*CellSize-10)/8));
		if (UTexture2D* Tex = Item->Definition->InventoryIcon.LoadSynchronous())
		{
			auto* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			const float Side = FMath::Max(8.f,FMath::Min(54.f,CellSize * H - (Item->Quantity>1 ? 27.f : 10.f)));
			Frame->SetWidthOverride(Side);
			Frame->SetHeightOverride(Side);
			auto* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Icon->SetBrushFromTexture(Tex,false);
			Frame->SetContent(Icon);
			Tile->AddChildToVerticalBox(Frame)->SetHorizontalAlignment(HAlign_Center);
		}
		else
		{
			const FString Short = Full.Len()>Limit ? Full.Left(Limit-1)+TEXT("…") : Full;
			QRFieldUI::Line(WidgetTree,Tile,Short,10,QRFieldUI::Paper)->SetJustification(ETextJustify::Center);
		}
		if (Item->Quantity>1)
			QRFieldUI::Line(WidgetTree,Tile,FString::Printf(TEXT("×%d"),Item->Quantity),10,QRFieldUI::Dawn)->SetJustification(ETextJustify::Center);
		ItemBtn->SetContent(Tile);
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
	FString Hint = TEXT("Click to pick up     •     Right-click for actions     •     Esc to close");
	if (Focus && Focus->Definition)
	{
		Hint = FString::Printf(TEXT("%s    ×%d    •    %.2f kg    •    %s"),
			*QRGridDisplayName(Focus->Definition).Left(50), Focus->Quantity,
			Focus->Quantity*Focus->Definition->MassKg,
			GrabbedItem ? (bGrabbedRotation ? TEXT("Rotated   /   R to turn   /   Esc to cancel") :
				TEXT("Choose a lit cell or slot   /   R to turn   /   Esc to cancel")) : TEXT("Right-click for actions"));
	}
	StatusText->SetText(FText::FromString(Hint));
}

void UQRInventoryGridWidget::HandleItemClicked(UQRItemInstance* Item)
{
	if (!Item) return;
	QRUISound::PlayClick(this);

	if (GrabbedItem == Item)
	{
		// Click the grabbed item again to cancel.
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
	if (!Inventory || !GrabbedItem)
	{
		// Click on cell with nothing grabbed = no-op.
		return;
	}

	EQRContainerKind Kind;
	int32 X = 0, Y = 0;
	UQRInventoryCellButton::Unpack(PackedKey, Kind, X, Y);

	const bool bOk = Inventory->TryMoveItem(GrabbedItem, Kind, X, Y, bGrabbedRotation);
	if (bOk)
	{
		QRUISound::PlayConfirm(this);
	}
	else
	{
		QRUISound::PlayDeny(this);
		if (StatusText) StatusText->SetText(FText::FromString(TEXT("No room there. Choose a lit cell or press R to rotate.")));
		return;
	}
	GrabbedItem = nullptr;
	bGrabbedRotation = false;
	Rebuild();
}

FReply UQRInventoryGridWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::R && GrabbedItem)
	{
		bGrabbedRotation = !bGrabbedRotation;
		QRUISound::PlayClick(this);
		Rebuild(); // refresh legal destinations without committing the rotation
		return FReply::Handled();
	}
	if (Key == EKeys::Escape)
	{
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
	const FString Id = Item->Definition->ItemId.ToString().ToUpper();
	switch (Item->Definition->Category)
	{
	case EQRItemCategory::Weapon:    return true;   // hand slot
	case EQRItemCategory::Tool:      return true;   // hand slot (UI-6: axes, pickaxes)
	case EQRItemCategory::Clothing:
		return Id.Contains(TEXT("HELM"))  ||
		       Id.Contains(TEXT("CHEST")) ||
		       Id.Contains(TEXT("LEGS"));
	case EQRItemCategory::ChestRig:  return true;
	case EQRItemCategory::Backpack:  return true;
	default:                         return false;
	}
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
	if (InspectPopup) return FReply::Handled();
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
		Header->SetText(FText::FromString(QRGridDisplayName(Item->Definition)));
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

	// ActionId: 1=Equip 2=Remove 3=Inspect 4=Destroy 5=Cancel 9=Drop.
	if (CanEquipItem(Item) && !IsItemEquipped(Item)) AddRow(TEXT("Equip"),  1);
	if (IsItemEquipped(Item))                         AddRow(TEXT("Remove"), 2);
	AddRow(TEXT("Inspect"), 3);
	AddRow(TEXT("Drop"),    9);
	AddRow(TEXT("Destroy"), 4);
	AddRow(TEXT("Cancel"),  5);
}

bool UQRInventoryGridWidget::UnequipForRemoval(UQRItemInstance* Item)
{
	if (!Inventory || !Item) return false;
	UQRItemInstance* Removed = nullptr;
	if (Inventory->EquippedHelm        == Item) return Inventory->TryUnequipArmour(EQRArmourSlot::Helm,  Removed);
	if (Inventory->EquippedChestArmour == Item) return Inventory->TryUnequipArmour(EQRArmourSlot::Chest, Removed);
	if (Inventory->EquippedLegsArmour  == Item) return Inventory->TryUnequipArmour(EQRArmourSlot::Legs,  Removed);
	if (Inventory->EquippedChestRig    == Item)
		return Inventory->TryUnequipContainer(EQRContainerSlotType::ChestRig, Removed) == EQRInventoryResult::Success;
	if (Inventory->EquippedBackpack    == Item)
		return Inventory->TryUnequipContainer(EQRContainerSlotType::Backpack, Removed) == EQRInventoryResult::Success;
	// Loose, in hand or in the offhand: nothing to take off.
	return true;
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
	if (!Inventory || !Item || !Item->Definition) { CloseContextMenu(); return; }

	switch (ActionId)
	{
	case 1: // Equip
	{
		const EQRItemCategory Cat = Item->Definition->Category;
		if      (Cat == EQRItemCategory::Clothing)  Inventory->TryEquipArmour(Item);
		else if (Cat == EQRItemCategory::ChestRig
		      || Cat == EQRItemCategory::Backpack)  Inventory->TryEquipContainer(Item);
		else if (Cat == EQRItemCategory::Weapon
		      || Cat == EQRItemCategory::Tool)      Inventory->TryEquipToHandSlot(Item);
		break;
	}
	case 2: // Remove (unequip)
	{
		UQRItemInstance* Removed = nullptr;
		if      (Inventory->EquippedHelm        == Item) Inventory->TryUnequipArmour(EQRArmourSlot::Helm,  Removed);
		else if (Inventory->EquippedChestArmour == Item) Inventory->TryUnequipArmour(EQRArmourSlot::Chest, Removed);
		else if (Inventory->EquippedLegsArmour  == Item) Inventory->TryUnequipArmour(EQRArmourSlot::Legs,  Removed);
		else if (Inventory->EquippedChestRig    == Item) Inventory->TryUnequipContainer(EQRContainerSlotType::ChestRig, Removed);
		else if (Inventory->EquippedBackpack    == Item) Inventory->TryUnequipContainer(EQRContainerSlotType::Backpack, Removed);
		else if (Inventory->HandSlot            == Item) Inventory->ClearHandSlot();
		else if (Inventory->OffhandSlot         == Item) Inventory->ClearOffhand();
		break;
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
		bool bDone = false;
		if (UnequipForRemoval(Item))
		{
			bDone = Inventory->ConsumeInstance(Item, Item->Quantity);
		}
		if (bDone)
		{
			if (HoveredItem == Item) { HoveredItem = nullptr; UpdateHint(); }
		}
		else
		{
			QRUISound::PlayDeny(this);
		}
		break;
	}
	case 9: // Drop to the ground
	{
		UQRHotbarComponent* Hotbar = Inventory->GetOwner()
			? Inventory->GetOwner()->FindComponentByClass<UQRHotbarComponent>() : nullptr;
		AQRWorldItem* Dropped = nullptr;
		if (Hotbar && UnequipForRemoval(Item))
		{
			Dropped = Hotbar->DropInstance(Item, -1);
		}
		if (Dropped)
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
	if (!Item || !Item->Definition) return;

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

	Field(TEXT("Name"),     QRGridDisplayName(Def));
	Field(TEXT("Category"), StaticEnum<EQRItemCategory>()->GetDisplayNameTextByValue(
		static_cast<int64>(Def->Category)).ToString());
	Field(TEXT("Mass"),     FString::Printf(TEXT("%.2f kg"), Def->MassKg));
	Field(TEXT("Volume"),   FString::Printf(TEXT("%.2f L"),  Def->VolumeLiters));
	Field(TEXT("Stack"),    FString::Printf(TEXT("%d / %d"),Item->Quantity,Def->MaxStackSize));
	if (Def->MaxDurability > 0.0f)
		Field(TEXT("Durability"), FString::Printf(TEXT("%.0f / %.0f"), Item->Durability < 0 ? Def->MaxDurability : Item->Durability, Def->MaxDurability));
	if (Def->LiquidCapacityML > 0)   // F10-11: level + safety
		Field(TEXT("Water"), FString::Printf(TEXT("%s (holds %d mL)"),
			*Item->GetLiquidLabel(), Def->LiquidCapacityML));
	if (!Def->Description.IsEmpty())
		Field(TEXT("Description"), Def->Description.ToString());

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
