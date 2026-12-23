#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "QRTypes.h"
#include "QRInventoryGridWidget.generated.h"

class UScrollBox;
class UCanvasPanel;
class UCanvasPanelSlot;
class UHorizontalBox;
class UVerticalBox;
class UBorder;
class UImage;
class UTexture2D;
class UTextBlock;
class UProgressBar;
class UQRInventoryComponent;
class UQRItemInstance;

/**
 * Tarkov-style spatial inventory overlay. Renders the three containers
 * (Body / ChestRig / Backpack) as fixed-cell grids and the hand slot
 * as a single cell. Each placed item is a colored Border button
 * positioned by its (GridX, GridY) × footprint.
 *
 * Click, rotate with R and place, or drag directly to storage or gear.
 * Preview uses actual post-DPI widget geometry. Right click for actions.
 * Escape cancels, including a drag already in flight.
 *
 * Mounted by AQRCharacter on the I key (toggle). The widget binds to
 * UQRInventoryComponent::OnInventoryChanged so it rebuilds when the
 * server confirms a placement / rotation.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRInventoryGridWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UQRInventoryGridWidget(const FObjectInitializer& OI);

	UFUNCTION(BlueprintCallable, Category = "QR|UI")
	void Bind(UQRInventoryComponent* InInventory);

	// Cell pixel size — overridable in BP, default 64.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "QR|UI")
	float CellSize = 64.0f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	// Right-click anywhere on the widget pops the context menu against
	// HoveredItem. Left-clicks fall through to the per-button handlers.
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry,
		const FPointerEvent& InMouseEvent) override;

private:
	UPROPERTY()
	TObjectPtr<UQRInventoryComponent> Inventory = nullptr;

	// Per-container grid canvases — one per EQRContainerKind value.
	UPROPERTY()
	TObjectPtr<UCanvasPanel> BodyGrid = nullptr;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> ChestGrid = nullptr;

	UPROPERTY()
	TObjectPtr<UCanvasPanel> BackpackGrid = nullptr;

	// Label+grid wrappers for the container grids, so the whole block
	// (heading included) collapses when the container isn't equipped.
	UPROPERTY()
	TObjectPtr<UVerticalBox> ChestGridBox = nullptr;

	UPROPERTY()
	TObjectPtr<UVerticalBox> BackpackGridBox = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> WeightText = nullptr;

	UPROPERTY()
	TObjectPtr<UProgressBar> LoadBar = nullptr;

	UPROPERTY()
	TObjectPtr<UProgressBar> VolumeBar = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> VolumeText = nullptr;

	bool FitsSlot(int32 KindIndex) const;
	void UpdateHint();
	UFUNCTION() void HandleSort();

	UPROPERTY()
	TObjectPtr<UScrollBox> StorageScroll;
	UPROPERTY()
	TObjectPtr<UVerticalBox> Unplaced;
	UPROPERTY()
	TObjectPtr<UQRItemInstance> PressedItem;
	UPROPERTY()
	TObjectPtr<UBorder> Preview;
	FVector2D PressPoint = FVector2D::ZeroVector;
	FVector2D LastPointer = FVector2D::ZeroVector;
	int32 DropGear = 0;
	int32 DropCell = INDEX_NONE;
	void UpdateDrop(const FVector2D& Pointer);
	void EndDrag(bool bCancel);


	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText = nullptr;

	// The suit and list use the same drop surface and equip buttons.
	UPROPERTY()
	TObjectPtr<UCanvasPanel> PaperDoll = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> GearViewLabel = nullptr;

	UPROPERTY()
	TObjectPtr<UTextBlock> ProtectionLabel = nullptr;

	bool bGearList = false;
	UFUNCTION() void ToggleGearView();
	void ShowEquipFailure();
	void RemoveGear(UQRItemInstance* Item);

	// Optional silhouette texture drawn behind the slots. If unset, a neutral
	// humanoid is drawn from simple shapes so the panel still reads as a body.
	// Designer can assign /Game/QuietRift/UI/T_BodySilhouette to swap it in.
	UPROPERTY(EditDefaultsOnly, Category = "QR|UI")
	TObjectPtr<UTexture2D> BodySilhouette = nullptr;

	UPROPERTY()
	TObjectPtr<UQRItemInstance> GrabbedItem = nullptr;
	bool bGrabbedRotation = false;

	// Item currently under the mouse (set by per-item OnHovered/OnUnhovered).
	// Right-click anywhere on the widget pops a context menu against this.
	UPROPERTY()
	TObjectPtr<UQRItemInstance> HoveredItem = nullptr;

	// Right-click context menu (built lazily). A content-sized Border holding
	// a vertical list of action buttons -- NOT an autosize canvas, which
	// collapses to 0x0 around fill-anchored children and kills hit-testing.
	UPROPERTY()
	TObjectPtr<UBorder> ContextMenu = nullptr;

	UPROPERTY()
	TObjectPtr<UQRItemInstance> ContextTarget = nullptr;

	// Full-screen click-catcher behind the context menu (closes on outside
	// click). Torn down together with the menu.
	UPROPERTY()
	TObjectPtr<UButton> ContextBackdrop = nullptr;

	// One-off inspect popup -- text dump of the item's metadata. A Border
	// (not a canvas) for the same hit-test reasons as ContextMenu.
	UPROPERTY()
	TObjectPtr<UBorder> InspectPopup = nullptr;

	UFUNCTION() void HandleInventoryChanged();

	// Paper-doll slot identity. KindIndex on UQRInventoryEquipButton maps to
	// this: 1=Helm 2=Body armour 3=Legs 4=Chest rig 5=Backpack 6=Primary hand
	// 7=Offhand.
	enum class EEquipKind : uint8 { None, Helm, Chest, Legs, Rig, Backpack, Hand, Offhand };

	// Paper-doll canvas footprint and slot square size (pixels).
	static constexpr float PaperDollWidth  = 366.0f;
	static constexpr float PaperDollHeight = 452.0f;
	static constexpr float PaperDollSlot   = 74.0f;

public:
	// Called from sub-button click handlers (UQRInventoryCellButton / UQRInventoryItemButton).
	UFUNCTION() void HandleCellClicked(int32 PackedKey);
	UFUNCTION() void HandleEquipSlotClicked(int32 KindIndex);
	void HandleItemClicked(UQRItemInstance* Item);

	// Hover tracking -- called by UQRInventoryItemButton on its OnHovered /
	// OnUnhovered, so right-click knows what's under the cursor.
	void HandleItemHovered(UQRItemInstance* Item);
	void HandleItemUnhovered(UQRItemInstance* Item);

	// Single dispatch for context-menu action buttons (UQRInventoryAction
	// Button). ActionId: 1=Equip 2=Remove 3=Inspect 4=Destroy (asks to
	// confirm) 5=Cancel 6=CloseBackdrop 7=InspectClose 8=ConfirmDestroy
	// 9=Drop 14=Repair 15=Use (eat, drink, treat, clean, unpack).
	void HandleContextAction(int32 ActionId);
	// Right-click on an equipped slot -> open the menu against its item.
	void OpenContextMenuForEquipped(UQRItemInstance* Item, FVector2D ScreenPos);

	// The line under the grids. Notes that would be a toast behind this
	// screen are read here (AQRCharacter::ShowNote).
	void ShowStatus(const FText& Message);

private:
	void Rebuild();
	void RebuildKind(UCanvasPanel* Panel, EQRContainerKind Kind);
	void AddCellGrid(UCanvasPanel* Panel, EQRContainerKind Kind);
	void AddItem(UCanvasPanel* Panel, EQRContainerKind Kind, UQRItemInstance* Item);
	void RefreshHeader();

	// Paper-doll construction. RebuildPaperDoll lays the seven slots over the
	// silhouette; AddSilhouette draws the body (texture or shape fallback);
	// AddPaperDollSlot places one equip button at a canvas offset.
	void RebuildPaperDoll();
	void AddSilhouette();
	void AddPaperDollSlot(const TCHAR* Label, int32 KindIndex,
		UQRItemInstance* Item);

	// Build + show / hide the context menu. ScreenPos is in absolute
	// screen pixels; the menu is positioned just below that point.
	// bConfirmDestroy shows only "Confirm destroy" + Cancel (UI-4).
	void OpenContextMenu(UQRItemInstance* Item, FVector2D ScreenPos, bool bConfirmDestroy = false);
	void CloseContextMenu();
	FVector2D LastContextMenuPos = FVector2D::ZeroVector;

	// What the numbered "Fit to", "Take off" and "Load" rows of the open menu
	// stand for: a gun, a slot (by its number) and a kind of arrow or round.
	static constexpr int32 FirstFitRow = 100;
	static constexpr int32 FirstUnfitRow = 120;
	static constexpr int32 FirstLoadRow = 140;
	UPROPERTY()
	TArray<TObjectPtr<UQRItemInstance>> FitTargets;
	TArray<FName> LoadChoices;
	class UQRWeaponComponent* FindWeapon() const;
	void HandleWeaponRow(UQRItemInstance* Item, int32 ActionId);

	// Quick access: hover an item and press 1-9 (or use the menu row) to
	// put that exact item on the hotbar. False + a status line when the
	// item can't go on the bar (worn gear, raw materials).
	class UQRHotbarComponent* FindHotbar() const;
	bool BindToHotbar(UQRItemInstance* Item, int32 SlotIndex);

	void ShowInspectPopup(UQRItemInstance* Item);
	void HideInspectPopup();

	// Predicates so the menu shows only the actions that apply.
	bool CanEquipItem(UQRItemInstance* Item) const;
	bool IsItemEquipped(UQRItemInstance* Item) const;
};

/**
 * Single placed-item button. Carries an item pointer + a back-reference
 * to its widget so click handlers dispatch correctly. Programmatic only.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRInventoryItemButton : public UButton
{
	GENERATED_BODY()

public:
	UQRInventoryItemButton();

	UPROPERTY()
	TWeakObjectPtr<UQRInventoryGridWidget> OwnerWidget;

	UPROPERTY()
	TObjectPtr<UQRItemInstance> Item = nullptr;

	UFUNCTION() void HandleClicked();
	UFUNCTION() void HandleHovered();
	UFUNCTION() void HandleUnhovered();
};

/**
 * Equipment slot. Click empty-handed to remove, or place a selected item.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRInventoryEquipButton : public UButton
{
	GENERATED_BODY()

public:
	UQRInventoryEquipButton();

	UPROPERTY()
	TWeakObjectPtr<UQRInventoryGridWidget> OwnerWidget;

	// 1=Helm 2=Chest armour 3=Legs armour 4=Rig 5=Backpack. Matches
	// UQRInventoryGridWidget::EEquipKind.
	UPROPERTY()
	int32 KindIndex = 0;

	// The item currently in this slot (null when empty) -- lets right-click
	// open the context menu against an equipped item.
	UPROPERTY()
	TObjectPtr<UQRItemInstance> SlotItem = nullptr;

	UFUNCTION() void HandleClicked();
	UFUNCTION() void HandleHovered();
	UFUNCTION() void HandleUnhovered();
};

/**
 * Context-menu action button. Carries an action id + owner back-ref and
 * binds OnClicked in its constructor (the pattern the cell/item buttons
 * use, which works reliably -- binding a plain UButton to a widget method
 * at runtime did not fire). ActionId: 1=Equip 2=Remove 3=Inspect
 * 4=Destroy 5=Cancel 6=CloseBackdrop 7=InspectClose.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRInventoryActionButton : public UButton
{
	GENERATED_BODY()

public:
	UQRInventoryActionButton();

	UPROPERTY()
	TWeakObjectPtr<UQRInventoryGridWidget> OwnerWidget;

	UPROPERTY()
	int32 ActionId = 0;

	UFUNCTION() void HandleClicked();
};

/**
 * Single empty-cell button. Carries (Kind, X, Y) so click dispatches a
 * placement when something is grabbed.
 */
UCLASS()
class QUIETRIFTENIGMA_API UQRInventoryCellButton : public UButton
{
	GENERATED_BODY()

public:
	UQRInventoryCellButton();

	UPROPERTY()
	TWeakObjectPtr<UQRInventoryGridWidget> OwnerWidget;

	UPROPERTY()
	EQRContainerKind Kind = EQRContainerKind::Body;

	UPROPERTY()
	int32 X = 0;

	UPROPERTY()
	int32 Y = 0;

	UFUNCTION() void HandleClicked();

	// Pack (Kind, X, Y) into an int32 so the owner widget's UFUNCTION
	// callback can take a single integer payload across the dynamic-
	// delegate boundary.
	static int32 Pack(EQRContainerKind Grid, int32 Col, int32 Row)
	{
		return (static_cast<int32>(Grid) << 24) | ((Col & 0xFFF) << 12) | (Row & 0xFFF);
	}
	int32 PackedKey() const { return Pack(Kind,X,Y); }
	static void Unpack(int32 Key, EQRContainerKind& OutKind, int32& OutX, int32& OutY)
	{
		OutKind = static_cast<EQRContainerKind>((Key >> 24) & 0xFF);
		OutX    = (Key >> 12) & 0xFFF;
		OutY    = Key         & 0xFFF;
	}
};
