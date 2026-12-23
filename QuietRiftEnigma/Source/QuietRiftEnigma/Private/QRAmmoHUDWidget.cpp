#include "QRAmmoHUDWidget.h"
#include "QRItemCatalog.h"
#include "QRFieldUI.h"
#include "QRWeaponComponent.h"
#include "QRCombatRules.h"
#include "QRHotbarComponent.h"
#include "QRInventoryComponent.h"
#include "QRItemInstance.h"
#include "QRItemDefinition.h"
#include "QRTypes.h"
#include "QRKeys.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

UQRAmmoHUDWidget::UQRAmmoHUDWidget(const FObjectInitializer& OI)
	: Super(OI)
{
}

TSharedRef<SWidget> UQRAmmoHUDWidget::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Canvas;

		// Dark translucent panel, anchored bottom-right.
		Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("AmmoPanel"));
		Panel->SetBrushColor(QRFieldUI::Glass);
		Panel->SetPadding(FMargin(14.0f, 10.0f));
		Panel->SetHorizontalAlignment(HAlign_Fill);
		Panel->SetVerticalAlignment(VAlign_Fill);

		UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(
			UVerticalBox::StaticClass(), TEXT("AmmoStack"));

		// Held-weapon icon.
		WeaponIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("WeaponIcon"));
		WeaponIcon->SetVisibility(ESlateVisibility::Collapsed);
		WeaponIcon->SetDesiredSizeOverride(FVector2D(132.0f, 54.0f));
		if (UVerticalBoxSlot* S = Stack->AddChildToVerticalBox(WeaponIcon))
		{
			S->SetHorizontalAlignment(HAlign_Right);
			S->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
		}

		// Weapon name — shown only when no icon is authored.
		WeaponName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WeaponName"));
		QRFieldUI::Type(WeaponName,12,QRFieldUI::Ice,45);
		WeaponName->SetJustification(ETextJustify::Right);
		WeaponName->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* S = Stack->AddChildToVerticalBox(WeaponName))
		{
			S->SetHorizontalAlignment(HAlign_Right);
		}

		// Magazine / reserve row.
		UHorizontalBox* CountRow = WidgetTree->ConstructWidget<UHorizontalBox>(
			UHorizontalBox::StaticClass(), TEXT("CountRow"));

		MagText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MagText"));
		QRFieldUI::Type(MagText,32,QRFieldUI::Paper);
		MagText->SetText(FText::FromString(TEXT("0")));
		if (UHorizontalBoxSlot* S = CountRow->AddChildToHorizontalBox(MagText))
		{
			S->SetVerticalAlignment(VAlign_Center);
		}

		ReserveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ReserveText"));
		QRFieldUI::Type(ReserveText,16,QRFieldUI::Dawn,20);
		ReserveText->SetText(FText::FromString(TEXT("/ 0")));
		if (UHorizontalBoxSlot* S = CountRow->AddChildToHorizontalBox(ReserveText))
		{
			S->SetVerticalAlignment(VAlign_Bottom);
			S->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 6.0f));
		}

		if (UVerticalBoxSlot* S = Stack->AddChildToVerticalBox(CountRow))
		{
			S->SetHorizontalAlignment(HAlign_Right);
		}

		Panel->SetContent(Stack);

		QRFieldUI::Dock(WidgetTree,Canvas,Panel,QRFieldGeometry::Readout,HAlign_Right,VAlign_Bottom);

		// Hidden until a weapon is equipped.
		Panel->SetVisibility(ESlateVisibility::Collapsed);
	}

	return Super::RebuildWidget();
}

void UQRAmmoHUDWidget::Bind(UQRWeaponComponent* InWeapon, UQRHotbarComponent* InHotbar,
	UQRInventoryComponent* InInventory)
{
	if (Weapon)
	{
		Weapon->OnAmmoChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleAmmoChanged);
		Weapon->OnWeaponReloaded.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleReloaded);
	}
	if (Hotbar)
	{
		Hotbar->OnActiveSlotChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleActiveSlotChanged);
		Hotbar->OnSlotChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleSlotChanged);
	}
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleInventoryChanged);
	}

	Weapon = InWeapon;
	Hotbar = InHotbar;
	Inventory = InInventory;

	if (Weapon)
	{
		Weapon->OnAmmoChanged.AddDynamic(this, &UQRAmmoHUDWidget::HandleAmmoChanged);
		Weapon->OnWeaponReloaded.AddDynamic(this, &UQRAmmoHUDWidget::HandleReloaded);
	}
	if (Hotbar)
	{
		Hotbar->OnActiveSlotChanged.AddDynamic(this, &UQRAmmoHUDWidget::HandleActiveSlotChanged);
		Hotbar->OnSlotChanged.AddDynamic(this, &UQRAmmoHUDWidget::HandleSlotChanged);
	}
	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &UQRAmmoHUDWidget::HandleInventoryChanged);
	}

	RefreshAll();
}

void UQRAmmoHUDWidget::NativeDestruct()
{
	if (Weapon)
	{
		Weapon->OnAmmoChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleAmmoChanged);
		Weapon->OnWeaponReloaded.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleReloaded);
	}
	if (Hotbar)
	{
		Hotbar->OnActiveSlotChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleActiveSlotChanged);
		Hotbar->OnSlotChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleSlotChanged);
	}
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UQRAmmoHUDWidget::HandleInventoryChanged);
	}
	Super::NativeDestruct();
}

void UQRAmmoHUDWidget::HandleAmmoChanged(int32 /*Remaining*/)            { RefreshAll(); }
void UQRAmmoHUDWidget::HandleReloaded()                                 { RefreshAll(); }
void UQRAmmoHUDWidget::HandleActiveSlotChanged(int32 /*NewActiveSlot*/)  { RefreshAll(); }
void UQRAmmoHUDWidget::HandleSlotChanged(int32, UQRItemInstance*)        { RefreshAll(); }
void UQRAmmoHUDWidget::HandleInventoryChanged()                         { RefreshAll(); }

void UQRAmmoHUDWidget::RefreshAll()
{
	if (!Panel) return;

	// Only show the readout while a weapon is in hand (equipped from the
	// grid counts, on the quick bar or not).
	const UQRItemInstance* Active = Inventory ? Inventory->HandSlot.Get() : nullptr;
	const UQRItemDefinition* Def = (Active && Active->IsValid()) ? Active->Definition.Get() : nullptr;
	const bool bWeapon = Def && Def->Category == EQRItemCategory::Weapon;

	if (!bWeapon || !Weapon)
	{
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	Panel->SetVisibility(ESlateVisibility::HitTestInvisible);

	// Weapon icon, with the name as a fallback when no icon is authored.
	UTexture2D* IconTex = Def->InventoryIcon.LoadSynchronous();
	if (WeaponIcon)
	{
		if (IconTex)
		{
			WeaponIcon->SetBrushFromTexture(IconTex);
			WeaponIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			WeaponIcon->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (WeaponName)
	{
		const FString Name = Def->DisplayName.IsEmpty()
			? FQRItemCatalog::DisplayNameOf(Def->ItemId).ToString()
			: Def->DisplayName.ToString();
		WeaponName->SetText(FText::FromString(Name));
		WeaponName->SetVisibility(IconTex
			? ESlateVisibility::Collapsed
			: ESlateVisibility::HitTestInvisible);
	}

	// Magazine count. Melee weapons and shields have no magazine.
	const bool bHasMag = Weapon->UsesAmmo();
	if (MagText)
	{
		// A jam shows where the count was: the gun won't fire until R clears it.
		MagText->SetText(Weapon->bIsJammed ? FText::FromString(Weapon->IsClearingJam() ? TEXT("...") : TEXT("JAM"))
			: bHasMag ? FText::AsNumber(Weapon->CurrentAmmo) : FText::FromString(TEXT("-")));
		MagText->SetColorAndOpacity(FSlateColor(Weapon->bIsJammed ? QRFieldUI::Alert : QRFieldUI::Paper));
	}

	// Reserve: rounds of THIS weapon's ammo carried (the slice 7 note --
	// it used to sum every Ammo-category stack), or infinity when the
	// weapon spends nothing (creative, or a gun with no ammo id).
	if (ReserveText)
	{
		FString R;
		if (bHasMag)
		{
			// Loose rounds, and what lies ready in spare magazines.
			int32 InSpares = 0;
			const int32 Spares = Weapon->IsAmmoFree() ? 0 : Weapon->CountSpareMagazines(InSpares);
			R = Weapon->IsAmmoFree()
				? FString(TEXT("/ \u221E"))
				: FString::Printf(TEXT("/ %d"), Weapon->GetReserveAmmo() + InSpares);
			if (Spares > 0) R += FString::Printf(TEXT("   %d %s"), Spares, Spares == 1 ? TEXT("magazine") : TEXT("magazines"));
		}
		if (Weapon->FoulingFactor > QRCombatRules::FoulingGrace) R += TEXT("   fouled");
		// The arrow on the string, or rounds that are not plain good ones.
		if (const FString Kind = Weapon->GetKindNote().ToString(); !Kind.IsEmpty()) R += TEXT("   ") + Kind;
		// The count is gone while jammed: say how to get it back.
		if (Weapon->bIsJammed) R = Weapon->IsClearingJam() ? TEXT("Clearing the jam") : TEXT("Press R to clear");
		ReserveText->SetText(FText::FromString(QRKeys::Say(R)));
	}
}
