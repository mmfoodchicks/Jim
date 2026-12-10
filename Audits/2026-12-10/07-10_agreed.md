# Slices 7–10: agreed fix list (Opus audits + Fable review reconciled)

**Sources:**
- Opus audits: `07_ui_opus.md`, `08_data_opus.md`, `09_scripts_opus.md`, `10_water_ammo_opus.md`.
- Fable review: `07-10_fable.md`.

**Verdicts:**

| Doc | Verdict |
|---|---|
| 07 UI | AGREE AFTER FIXES |
| 08 Data | AGREE |
| 09 Scripts | AGREE |
| 10 Feature | AGREE AFTER FIXES |

Opus accepts every Fable amendment and every new finding (F7-1, F7-2, F8-1, F10-1 … F10-12). There are no open disagreements.

**Product choice (standing instruction: take the recommended option).** Saves older than v9 migrate to `bCreativeMode = true`. They were all played with free ammo and the creative browser.

## Order of work

### Step 1: D8-1 + S9-2 + S9-3 (scripts only)
- Apply the D8-1 path table.
- Drop the ICE/FROST/SNOW held-mesh rule in `qr_route_fab_meshes.py`.
- `Tools/qr_check_asset_paths.py` needs:
  - case-folded matching,
  - an allowlist file,
  - a non-zero exit only for hits that are not allowlisted.
- Add `qr_generate_crude_arsenal_assets.py` to the regenerate bat.
- Add one comment line to each POI prop generator.

### Step 2: Input soft-locks
**UI-0 helper.** `QRUIInput::EnterUI` / `ReturnToGame`:
- Callers remove their own widget **first**, then call `ReturnToGame`.
- Add a public `AQRCharacter::GetTopOpenModal()`.
- The creative browser is tested with `IsOpen()`.
- `EnterUI` does not force focusable.
- When a modal remains, `ReturnToGame` re-focuses it.

**The fixes that use it:**
- UI-1 + F7-1: build picker input, with no stacking.
- UI-2: grid Esc.
- UI-3: dialogue end.
- UI-13: codex closes on Esc only, and ignores key repeats.
- F7-2: pause resume, `OnPausePressed`, and the browser's `ApplyInputMode` all go through `ReturnToGame`.

### Step 3: Hotbar and grid actions
- **UI-5 hotbar prune:**
  - null the slot and broadcast;
  - touch the hand only if `HandSlot` is the pruned instance;
  - add a re-entry guard.
- **UI-4 grid Destroy/Drop:**
  - the confirm step returns before `CloseContextMenu`;
  - no `ClearHandSlot` for hand items;
  - Drop goes through `DropInstance`.
- **UI-6:** Tool → hand slot. This must come after UI-5.

### Step 4: UI-8, UI-7, UI-11
- UI-8: `AddToRoot` once per load; `LOAD_NoWarn` only on the footstep probe.
- UI-7: creative browser widgets use `NAME_None`.
- UI-11: HUD debug overlay becomes a member `UPROPERTY`.

### Step 5: UI-9, UI-10, UI-12
- **UI-9:** New Game confirm is armed per button (armed-button pointer + timestamp), and the label is rewritten.
- **UI-10:**
  - `QuickSave` returns a bool for the refusal cases;
  - the pause menu shows "Saving…" and binds `UQRSaveGameSystem::OnSaveComplete` for "Saved" / "Save failed".
- **UI-12:** use display names.

### Step 6: Slice 6 lands
- v8, stations, Research Bench.
- W6 filter recipes have already landed in slice 6 part 1.

### Step 7: v9 in one commit (F10-12)
- **Item instance fields** (in `FQRItemSaveData`):
  - `LiquidML`, `bLiquidSafe`, `LoadedRounds` on `UQRItemInstance`, replicated.
- **F10-9:** `AQRWorldItem` carries all three through capture and pickup.
- **Mode flag:**
  - `AQRGameState::bCreativeMode`, replicated (`GetLifetimeReplicatedProps` added).
  - Set from `AQRGameMode::InitGame` (`?Mode=`), saved.
  - Pre-v9 saves migrate to `true`.
  - **F10-10:** readers check the game state at use time.

### Step 8: A1, then A2 with its prerequisites
**A1:**
- Main menu: New Survival / New Creative.
- PIE with no option = creative.
- The creative browser is gated.

**A2** ships in the same commit as F10-1, F10-2, F10-4 and F10-5:
- **Ammo flag and ids.** Reuse `bUnlimitedAmmo`; do not add a second flag. `AmmoItemId` is hard-coded in `ConfigureForWeaponId`.
- **F10-1 — re-arm.** Re-arm only when the hand instance changes.
- **F10-3 — loaded rounds.** `LoadedRounds` is read and written per weapon instance.
- **F10-2 — jams.**
  - R while jammed calls `ClearJam`;
  - `bSimulateFouling = false`;
  - the cleaning kit is logged as a gap.
- **F10-4 — reload completion.** One `CompleteReload()` is used by both the timer and the anim notify.
- **F10-5 — reload rules:**
  - single-round weapons auto-reload;
  - `AmmoItemId == NAME_None` means free;
  - refuse a reload when the magazine is full.

### Step 9: W1–W4 with F10-6, F10-8, F10-11
**W1 water source:**
- `AQRWaterSource` with `TargetWidthCm`.
- The plane is raised 3 cm.
- Max slope is 4°.
- Starter slot 1009.

**W2 canteen:**
- `EQP_CANTEEN` is a master CSV row, category `Tool`, seeded by `qr_seed_items.py`.
- Recipe RC_EQP_CANTEEN plus a research entry.
- The starter canteen is granted in the game mode's fresh-game branch, survival only.

**W3 / F10-8 filling:**
- A fill is safe only with `EQP_WATER_FILTER` carried.
- Mixing: `bLiquidSafe = (LiquidML == 0) ? bNew : (bLiquidSafe && bNew)`.
- Brine without a filter is refused ("Too salty to carry: needs a filter").

**F10-6:** the water branch comes before the harvest branch, in both `DoInteract` and the prompt.

**F10-11:** the canteen level and safety show on the hotbar and in inspect.

### Step 10: W5 with F10-7
- **Boil:** checked before the crafting bench opens, through the server interact path.
- **Pellets:** branch on the item id before the category switch.

## Logged only
- **F8-1:** pump shotgun CSV reload is per shell. Relevant when the armory tables get wired.
- **UI-4 co-op:** the grid calls inventory mutators on the client.
- **Cleaning kit:** none exists yet (F10-2).
- **From the Opus audits:**
  - the AQRHUD dead parallel widgets;
  - mission HUD churn;
  - the settings flush per tick;
  - DeathScreen `Initialize(float)`;
  - no visual for R-rotate.
