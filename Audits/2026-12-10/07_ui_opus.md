# Slice 7 — UI widgets, HUD, QRUISound (Opus audit)

Scope covered:
- **Game-module widgets:**
  - Ammo HUD, BuildPieceSelector, Codex, CreativeBrowser, DeathScreen.
  - Dialogue, HotbarHUD, InventoryGrid, MainMenu, MissionHUD.
  - PauseMenu, ScopeOverlay, Settings, VitalsHUD.
- **QRUI module:** QRHUD and QRDevOverlay.
- **QRUISound.**
- **Out of scope:** the crafting widget is covered by slice 6 (S6-5).

Severity:
- **B** — broken. Soft-lock, crash, or lost or ghost items.
- **M** — wrong behaviour the player will hit.
- **L** — polish or hygiene.

## Findings

### UI-1 (B) The build-piece picker cannot be clicked
- **Where it opens:** `AQRCharacter::TryUseHeld` (`QRCharacter.cpp:1454-1466`).
  It mounts `UQRBuildPieceSelectorWidget` at Z220 but leaves the
  controller in `GameOnly` with the cursor hidden, so none of its
  buttons can be clicked.
- **No input restore:** selecting a piece (`UQRBuildPieceButton::HandleClicked`)
  and Close (`HandleClose`) only call `RemoveFromParent`. The G exit path
  (`OnDropPressed`) does the same.
- **Fix:**
  - On open, call `QRUIInput::EnterUI(PC, W)` (the new helper, see UI-0).
  - Piece click, Close and the G path call `QRUIInput::ReturnToGame`.
  - Build placement still follows the camera once the picker is gone.

### UI-2 (B) Esc in the inventory grid leaves the player stuck in UI input
- `UQRInventoryGridWidget::NativeOnKeyDown` (`:654-663`) calls
  `RemoveFromParent()` on Esc and nothing else.
- The cursor stays visible and input stays GameAndUI, so mouse-look is
  dead until the player opens and closes I again.
- **Fix:** `QRUIInput::ReturnToGame(GetOwningPlayer())` before the remove.

### UI-3 (B) The end of a dialogue leaves the player stuck in UI input
- `UQRDialogueWidget::HandleEnded` (`QRDialogueWidget.cpp:104`) only
  calls `RemoveFromParent`.
- The F-to-close path in `QRCharacter.cpp:787-801` restores input. The
  natural end of a dialogue does not.
- **Fix:** call `ReturnToGame` in HandleEnded.

### UI-4 (B) Grid Destroy bypasses the inventory API, and Offhand is unhandled
Destroy (`QRInventoryGridWidget.cpp:894-905`) does
`Inventory->Items.Remove(Item)` directly. Problems:
- **No broadcast:** `OnInventoryChanged` never fires. The hotbar keeps a
  pointer to the removed instance, so the player can still select it,
  hold it and use it (a ghost item, see UI-5). The ammo and hotbar HUDs
  go stale.
- **Offhand items:** Remove (case 2) has no branch for `OffhandSlot`.
  Destroy's `Items.Remove` misses too, because offhand lives outside
  `Items`. Both actions are silent no-ops on an offhand item.
- **Failed unequip:** if unequipping a worn container fails (no room for
  its contents), Destroy silently does nothing.
- **No confirmation:** one misclick destroys an item.
- **Fix:**
  - **Remove** gains `else if (OffhandSlot == Item) ClearOffhand()`.
  - **Destroy** runs the same unequip ladder (plus offhand), then
    `ConsumeInstance(Item, Item->Quantity)`. That call broadcasts and
    handles Items, Hand and Offhand. If it returns false, play
    `QRUISound::PlayDeny`.
  - **Confirm step:** clicking Destroy re-opens the context menu with
    "Confirm destroy" (action 8) and Cancel.
  - **New Drop action (9):** `UQRHotbarComponent::DropInstance(Item, -1)`.
    `DropActiveItem` is refactored to call it, so the ground snap, wear
    and spoil capture, and `ForgetInstance` logic is shared. Worn
    containers and armour are unequipped first.

### UI-5 (B) The hotbar never prunes instances that other systems remove
- `UQRHotbarComponent` holds raw instance pointers. It only calls
  `ForgetInstance` on its own drop and consume paths.
- These all remove or replace an instance without the hotbar noticing:
  - Crafting, via `TryRemoveItem` by id, which drains stacks.
  - Depot deposits.
  - Grid Destroy.
  - Death drops.
  - A save load.
- The slot keeps pointing at an instance that left the inventory
  (`IsValid()` may still be true), which gives ghost items.
- The hotbar HUD's `xN` label also never refreshes when a stack changes
  outside the hotbar, for example when eating from the grid or when
  gathering adds to the same stack.
- **Fix:**
  - `BeginPlay` binds the owner inventory's `OnInventoryChanged` to a
    new `HandleOwnerInventoryChanged`.
  - On authority, it nulls any slot whose instance is `!IsValid()` or is
    in neither `Items` nor `GetEquippedInstances`, and calls
    `ApplyActiveSlotToHand` if the active slot was cleared.
  - It always broadcasts `OnSlotChanged(-1)`, so the HUD re-reads the
    quantities.
  - Unbind in `EndPlay`.

### UI-6 (M) Tools can't be equipped from the inventory context menu
- `CanEquipItem` (`:681`) and the Equip case (`:870`) only accept the
  Weapon, Clothing, ChestRig and Backpack categories.
- Since slice 5, gathering reads `Inventory->HandSlot` for an axe or
  pickaxe (`QRCharacter.cpp:1145`). A tool picked up into the grid can
  only reach the hand through the hotbar.
- **Fix:** accept `EQRItemCategory::Tool` and send it to
  `TryEquipToHandSlot`, the same as Weapon.

### UI-7 (M) The creative browser reuses fixed widget names on every rebuild
- `RebuildResultList` constructs `ResBtn_<ItemId>`, `ResLbl_<ItemId>` and
  `Empty` with fixed names (`QRCreativeBrowserWidget.cpp:188,193,205`).
  It does this on every search keystroke, under the same WidgetTree
  outer.
- `ClearChildren` only detaches the old widgets; they are still live
  objects under that outer. So `NewObject` with the same name takes the
  "replace existing object" path on a widget Slate may still hold. That
  path is unsafe in UE5 (a replaced live UObject, with an ensure or a
  crash).
- **Fix:** pass `NAME_None` and let UE make the names unique.

### UI-8 (M) QRUISound caches raw pointers to assets that can be garbage collected
- Every `PlayX` keeps a function-static `USoundBase*`, and
  `GFootstepCache` is a static raw array.
- The comment says the audio component keeps the asset alive. That is
  only true while the sound is playing. After that nothing references
  it.
- In a packaged or standalone build, an unreferenced asset loaded with
  `LoadObject` can be garbage collected, which leaves a dangling pointer
  passed to `PlaySound2D`, and that crashes. The editor hides this
  because editor assets carry `RF_Standalone`.
- **Fix:** `AddToRoot()` the sound when it loads successfully, in one
  helper used by `LazyLoadSound` and the footstep loader. These are a
  handful of tiny cues.
- **Also add a negative cache:**
  - The footstep probe tries 8 variants with `LoadObject` (no
    `LOAD_NoWarn`), then 8 more for the Concrete fallback.
  - If the Essential_Foosteps_SK pack is missing, that repeats on every
    footstep: 16 failed loads plus warnings each step.
  - `LazyLoadSound` also retries two paths on every click.
  - A tried-flag matrix and per-cue flag stop the retries, and
    `LOAD_NoWarn | LOAD_Quiet` goes on the probes.

### UI-9 (M) Main menu "New Game" deletes the save without asking
- `UQRMainMenuWidget::HandleNewGame` (`:130-134`) calls
  `DeleteGameInSlot` straight away when a save exists. One click wipes
  the run.
- **Fix:**
  - If `DoesSaveGameExist`, the first click turns the button label into
    "Overwrite save? Click again" and arms a flag.
  - A second click within 4 s proceeds.
  - Any other button disarms the flag.

### UI-10 (M) Pause menu Save gives no feedback
- `HandleSave` calls `QuickSave`, which only logs. The player can't tell
  whether the save worked.
- **Fix:**
  - `AQRGameMode::QuickSave` returns `bool`. Existing callers ignore it.
  - The pause menu shows "Saved" or "Save failed" in a status line under
    the buttons, and plays Confirm or Deny.

### UI-11 (L) AQRHUD debug overlay is held in a function-static TObjectPtr
- `AQRHUD::ShowDebugOverlay` (`QRHUD.cpp:117`) stores the widget in a
  `static TObjectPtr`.
- Garbage collection doesn't see it, and it survives across PIE
  sessions. The next session gets a stale pointer, so `RemoveFromParent`
  runs on a dead widget.
- **Fix:** make it a member `UPROPERTY() TObjectPtr<UUserWidget> DebugOverlayWidget`.

### UI-12 (L) Labels show raw ids and enum integers
- The paper doll (`:411`) and the context header (`:801`) print
  `ItemId`.
- Inspect prints `Category` as an int (`:954`).
- Grid tiles show the name with no quantity (`:566`).
- **Fix:**
  - Use `DisplayName` with `ItemId` as the fallback (the same helper the
    tiles use).
  - Print the category through `StaticEnum<EQRItemCategory>()->GetDisplayNameTextByValue`.
  - Append `xN` on tiles when the quantity is above 1.

### UI-13 (L) Esc doesn't close the codex
- The codex opens in GameAndUI with focus, but `UQRCodexWidget` has no
  key handler. Esc goes to the game binding and opens the pause menu on
  top of the codex.
- **Fix:** `NativeOnKeyDown` handles Esc and K by closing and calling
  `ReturnToGame`. The character's toggle sees `!IsInViewport` and stays
  consistent.

## UI-0 — a shared input helper (prerequisite for UI-1/2/3/13)

New `QRUIInput.h/.cpp` in the game module:

```cpp
namespace QRUIInput
{
    // Cursor on, GameAndUI, DoNotLock, cursor not hidden during capture, focus Widget.
    void EnterUI(APlayerController* PC, UUserWidget* Focus);
    // Return to gameplay input unless another QR modal is still up:
    //   no QR pawn (main menu)      -> UIOnly + cursor
    //   pause menu in viewport      -> GameAndUI focused on it
    //   inventory/codex/crafting/dialogue/build-picker/creative open -> GameAndUI
    //   otherwise                   -> GameOnly, cursor hidden
    void ReturnToGame(APlayerController* PC);
}
```

- `UQRSettingsWidget::HandleClose` already contains this logic inline.
  It switches to the helper so there is a single source of truth.
- The character's own toggles (I, K, F-close) keep their direct
  `GameOnly` calls. Their fallthrough is the same, and changing them is
  out of scope.

## Logged, not fixed in this slice

- **Ammo HUD reserve counts every ammo stack.** `RefreshAll` sums the
  whole Ammo category, while reload is free (`HandleReloadTimerElapsed`
  tops the mag off). This belongs with the survival-vs-creative ammo
  work (task #9): the HUD should count the same compatible stack that
  reload will consume.
- **The creative browser isn't gated on a creative mode** (no such flag
  exists yet). Also task #9: the creative/survival flag gates the
  browser.
- **`AQRHUD` has a parallel Inventory/Research/Codex widget system with
  no callers.** The character owns the real widgets, and the classes
  default to null, so it is harmless. Left in place for designer WBP
  overrides.
- **`UQRMissionHUDWidget` rebuilds its text widgets every 1 s.** This is
  churn, not a bug.
- **The settings sliders call `GConfig->Flush` on every value change**
  (a disk write per drag tick). Low; a release-only flush is a later
  polish item.
- **`UQRDeathScreenWidget::Initialize(float)` hides
  `UUserWidget::Initialize()`.** It compiles with a warning at most. A
  rename to `Setup` is cosmetic and is left out to avoid churn.
- **The inventory grid's R-rotate gives no visual hint.** That needs a
  grabbed-item ghost preview, which is a feature.

## Recommended implementation order

1. **UI-0 helper**, then UI-1, UI-2, UI-3 and UI-13 (input soft-locks).
2. **UI-5** (hotbar prune), then **UI-4** (Destroy, Offhand, Drop,
   confirm), then **UI-6** (Tool equip).
3. **UI-7, UI-8** (crash hygiene).
4. **UI-9, UI-10** (menu safety and feedback).
5. **UI-11, UI-12** (polish).

No save-format change. No new assets. No editor steps.
