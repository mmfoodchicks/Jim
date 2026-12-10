# Slices 7-10: UI, Data, Scripts, Water + Ammo feature (Fable second review)

**Reviewer:** Fable (second pass on `07_ui_opus.md`, `08_data_opus.md`, `09_scripts_opus.md`, `10_water_ammo_opus.md`)
**Date:** 2026-12-10
**Method:** every cited function opened and re-grepped; every proposed asset path and item id checked on
disk; an independent offline `/Game/` path check run over scripts and source. Static only.
Paths relative to `QuietRiftEnigma/Source/QuietRiftEnigma/` unless stated.

| Doc | Verdict | Tally |
|---|---|---|
| 07 UI | **AGREE AFTER FIXES** | 7 agree, 7 amend, 0 disagree; 2 misses |
| 08 Data | **AGREE** | 3 agree, 1 amend; 1 miss (L) |
| 09 Scripts | **AGREE** | 3 agree; S9-3 can be resolved, not just logged |
| 10 Feature | **AGREE AFTER FIXES** | direction fine; A2 does not work as written (2 blockers); 10 misses |

No finding is refuted. The UI findings are all real. The feature design's ammo half misses that the
character re-arms the weapon on every inventory change, which cancels real reload completely.

**Not re-derived:** D8-3, D8-4 and the "Checked, no issue" lists in 08 and 09 were spot-checked only
(food CSV blank columns, importer list, armory ids, bat list). UI-12 line cites were confirmed by grep,
not read in full.

---

## 07 UI

| # | Verdict | Reason / corrected fix |
|---|---|---|
| UI-0 | AMEND | Right idea. Four changes needed, see below. |
| UI-1 | AGREE, fix AMEND | Confirmed `QRCharacter.cpp:1476-1489`: no input-mode change at all. Also fix F7-1 in the same edit. |
| UI-2 | AMEND | Confirmed `QRInventoryGridWidget.cpp:654-664`. "ReturnToGame **before** the remove" is wrong: the helper would see the grid still in the viewport and keep GameAndUI. Call it **after** `RemoveFromParent()`. |
| UI-3 | AGREE | `QRDialogueWidget.cpp:104-107`. Same ordering rule: remove, then `ReturnToGame`. |
| UI-4 | AGREE, fix AMEND | Confirmed `:886-899`. `ConsumeInstance` handles Items, Hand and Offhand and broadcasts (`QRInventoryComponent.cpp:255`). See below. |
| UI-5 | AMEND | Finding true. The fix can unequip an unrelated held item. See below. |
| UI-6 | AGREE | `:681-693`, `:870`. `EQRItemCategory::Tool` exists. One-line change in each place. |
| UI-7 | AGREE | `QRCreativeBrowserWidget.cpp:186-205`. Same-name `NewObject` replaces the old widget in place. `NAME_None` is correct. Severity is closer to L, the fix is free. |
| UI-8 | AGREE | Correct: GC keeps `RF_Standalone` assets only when `GIsEditor`, so `-game` and packaged builds can collect them. `AddToRoot` once per successful load is the right fix (a static `TStrongObjectPtr` would be destroyed after the UObject system at exit). Note `LazyLoadSound` already passes `LOAD_NoWarn | LOAD_Quiet`; only the footstep probe (`QRUISound.cpp:111`) lacks it. |
| UI-9 | AGREE, fix AMEND | `QRMainMenuWidget.cpp:130-136`. `MakeButton` returns only the `UButton`; keep the label `UTextBlock*` to rewrite it. Feature A1 adds a second New button, so make the armed state per button (an armed-button pointer plus a timestamp), not one bool. |
| UI-10 | AMEND | `QuickSave` is async: a `bool` return only says "queued" or "refused". See below. |
| UI-11 | AGREE | `QRUI/Private/QRHUD.cpp:117`. Member `UPROPERTY` is correct. |
| UI-12 | AGREE | Cosmetic. |
| UI-13 | AGREE, fix AMEND | Codex has no key handler (`HandleClose` exists at `:228`). Handle **Esc only**, and ignore `InKeyEvent.IsRepeat()`. See below. |

Logged notes: all agreed. The ammo-HUD and creative-gate notes are picked up by the feature review.

### UI-0 amendments
1. **Call order.** `ReturnToGame` decides by what is still in the viewport, so every caller must remove
   its own widget first. State this in the header comment. `GetOwningPlayer()` still works after
   `RemoveFromParent()`.
2. **Access.** `CraftingWidgetOpen`, `DialogueWidgetOpen` and `BuildSelectorOpen` are private on
   `AQRCharacter` (`QRCharacter.h:515-522`), so a namespace function cannot read them. Add one public
   `UUserWidget* AQRCharacter::GetTopOpenModal() const` and have the helper call that.
3. **Creative browser.** It is never removed from the viewport: it collapses and tracks `bOpen`. Test
   `CreativeBrowser->IsOpen()`, not `IsInViewport()`, or the helper will think it is always open and
   never return to GameOnly.
4. **Focus is not guaranteed.** Only the grid, codex and main menu set `bIsFocusable`. For the pause
   menu, dialogue, build picker, settings and crafting widgets, `SetWidgetToFocus` fails silently and
   keys keep going to the game. That is what the build picker wants (G must still exit build mode), so
   `EnterUI` should not set focusable on its own. Any widget that later gains a `NativeOnKeyDown` must
   set it in its constructor.

When a modal remains, the helper should re-focus that widget, not leave focus unset.

### UI-4 amendments
- The confirm step must `return` before the trailing `CloseContextMenu()`, which nulls `ContextTarget`
  (`:844-856`). Save the item, close, re-open in confirm mode, return.
- For Destroy on a hand item, skip `ClearHandSlot()`: `ConsumeInstance` already clears the hand, and
  clearing first pushes the item through the grid for nothing. The unequip ladder is only needed for
  armour, rig and pack.
- `DropInstance(Item, -1)` is sound: `DropActiveItem` (`QRHotbarComponent.cpp:135-191`) has no
  dependency on the active slot beyond `GetActiveItem()`.
- Logged, co-op: the grid calls inventory mutators directly on the client.

### UI-5 amendment
The proposed prune calls `ApplyActiveSlotToHand()` when the active slot is cleared. With a null slot
that calls `ClearHandSlot()`, which unequips **whatever is in the hand**. Case: slot 1 holds a food
stack, the player equips a rifle from the grid (UI-6 makes this more common), crafting drains the
stack, the prune fires and the rifle is put away.

Corrected rule:
- Null the slot and broadcast `OnSlotChanged(i, nullptr)`.
- Touch the hand only if `Inv->HandSlot` is the pruned instance.
- Guard the handler against re-entry with a bool: `ClearHandSlot` broadcasts `OnInventoryChanged`.

The prune test itself is safe: `ReturnInstanceToGrid` always does `Items.AddUnique`, so a live hotbar
instance is always in `Items` or an equip slot at broadcast time. `HandleSlotChanged(-1, ...)` is
already handled by the hotbar HUD (`QRHotbarHUDWidget.cpp:127-131`).

### UI-10 corrected fix
- `QuickSave` returns `bool` for the refusals in `BuildSaveData` (load in flight, player dead). The
  timer binds `HandleAutosaveTick`, not `QuickSave`, so the signature change is safe.
- The real result arrives on `UQRSaveGameSystem::OnSaveComplete(bool)`
  (`QRSaveNet/Public/QRSaveGameSystem.h:9,42`). The pause menu shows "Saving..." and binds that
  delegate for "Saved" or "Save failed". The callback arrives on the game thread while paused.

### UI-13 corrected fix
Do not handle K in the widget. If the widget closes on the K key-down and the key is held past the
OS repeat delay, the repeat goes to the game viewport, Enhanced Input sees K as newly down, and the
codex reopens. The existing K binding already closes it. Esc has the same shape (a held Esc opens
the pause menu after the codex closes); skipping repeats in the handler keeps it to a long hold.

---

## 08 Data

| # | Verdict | Reason / corrected fix |
|---|---|---|
| D8-1 | AGREE, fix AMEND | All 21 wrong paths confirmed missing and every replacement exists on disk (rocks, Polar props, skyscrapers 01/05/09/12, OWD `Variation/`, MWAM landscape, `Rocks/MI_Rock_Jungle_Large`, sniper 1 and 4, `SM_Jungle_HollowTree1`). My independent run found no real miss beyond the table. Two notes below. |
| D8-2 | AMEND | Tables are unread, correct. "Stats match for all 7" is wrong, see F8-1. |
| D8-3 | AGREE | 15 rows, stat columns blank. Logged is right. |
| D8-4 | AGREE | No change. |

**D8-1 notes**
- **Held ice item.** In `qr_route_fab_meshes.py:168` the ICE/FROST/SNOW rule assigns a held-item mesh.
  `SM_Ground_Glass` is a ground prop, and a ground-sized mesh as a held item is a guess I cannot
  check (LFS pointer). Delete that rule so those items keep their generated mesh. The substitution is
  fine in the biome profile.
- **The checker needs a filter.** A plain regex run reports 86 hits for 21 real ones. The rest are
  probe lists, output folders, comment text and four C++ prefix strings (`BP_`, `FR_`, `SM_REM_STR_`,
  `DT_MissionTemplates`). The script needs case-folded matching (Linux sessions; `MPMECH/MESHES`), an
  allowlist file, and a non-zero exit code only for hits outside the allowlist.

## 09 Scripts

| # | Verdict | Reason |
|---|---|---|
| S9-1 | AGREE | Same as D8-1. |
| S9-2 | AGREE | `qr_generate_crude_arsenal_assets.py` is missing from the bat list (`:73-89`). It has a `__main__` entry and writes to `weapons_assets`, so it fits the loop as is. |
| S9-3 | AGREE, can close | `qr_generate_poi_props.py` is canonical: it defines the 18 named `SM_POI_*` props the runtime loads. `qr_generate_poi_props_assets.py` is a table-driven template that needs `--dt_file` and names no specific prop. It must stay out of the bat. No deletion needed; add one comment line to each. |

---

## 10 Feature: water + ammo

| Item | Verdict | Reason / corrected design |
|---|---|---|
| W1 | AMEND | Subclassing works, and `TargetWidthCm` is needed (a plane's Z extent is 0, so the height scale clamps to 100x). Do not override `CanBeHarvested`: it is non-virtual and stays true as long as `Harvest` is never called. Two ordering fixes in F10-6. Raise the plane about 3 cm to avoid z-fighting, and use max slope 4 degrees: at 10 degrees a flat 3.5 m plane is 30 cm under the ground on one side. Slot 1009 is free (`QRStarterSlotBase` 1000, nine used). |
| W2 | AMEND | Ids fine; `EQP_CANTEEN` is unused. `Equipment` is not an `EQRItemCategory` value: use `Tool`. `EQP_` assets are made by `qr_seed_items.py` from the master CSV, not by `qr_seed_drop_items.py`: add a master CSV row and seed it there, and set `liquid_capacity_ml`. Fallback mesh `SM_CON_SOLVENT_BOTTLE` exists. Dropped-state plumbing is incomplete, F10-9. |
| W3 | AMEND | Drop "one pellets pouch is consumed on fill": it silently burns a pouch on every top-up. Filling is safe only with `EQP_WATER_FILTER` carried; pellets are the explicit W5 action. State the mixing rule as `bLiquidSafe = (LiquidML == 0) ? bNewSafe : (bLiquidSafe && bNewSafe)`. Brine: F10-8. |
| W4 | AGREE | Branch before the category switch is right. |
| W5 | AMEND | Boil is unreachable as written (F10-7). Pellets use-held would drop the pouch (F10-7). |
| W6 | AGREE | All inputs are real ids: `MAT_CLEAR_GRIT` and `MAT_FIBER_BUNDLE` in the master CSV; `MAT_SLAGROOT_CINDER`, `MAT_RESIN_BLOCK`, `RAW_HIDE`, `MAT_SMOKEBARK_RESIN` in the drop seeder and C++ yields. |
| A1 | AMEND | Workable. `AQRGameState` has no replicated properties today, so it needs `GetLifetimeReplicatedProps`. `AQRGameMode` has no `InitGame` override yet. Timing and migration: F10-10. |
| A2 | AMEND | Does not work as written: F10-1, F10-2 (blockers), F10-3, F10-4, F10-5. Reuse the existing replicated `bUnlimitedAmmo` (`QRWeaponComponent.h:124`); it already gates `CanFire`, the decrement and the jam roll. A second `bFreeAmmo` would leave two flags to disagree. Hard-code `AmmoItemId` in the `ConfigureForWeaponId` name ladder: nothing in C++ reads `DT_ArmoryWeapons`. Only the player owns a `UQRWeaponComponent`, so "NPC weapons keep free ammo" has no subject. |

### New findings (feature)

**F10-1 (B) The character refills the magazine on every inventory change.**
`RefreshHeldItemMesh` is bound to `OnInventoryChanged` (`QRCharacter.cpp:303`). For a held weapon it
runs `ConfigureForWeaponId`, then sets `bUnlimitedAmmo = true`, `CurrentAmmo = MagazineCapacity` and
`WeaponState = Ready` (`:1860-1868`). Under A2:
- the reload's own `TryRemoveItem` broadcasts, the block refills the mag and sets Ready, and
  `FinishReload` then returns early because the state is no longer Reloading;
- picking up any item, eating or swapping slots also refills the mag.

Fix: cache the last configured hand instance and run the block only when the instance changes. Set
`bUnlimitedAmmo` from the mode flag there. Never write `CurrentAmmo` or `WeaponState` in survival
except from the loaded-rounds value in F10-3.

**F10-2 (B) Survival turns on jams, and a jam is permanent.**
With `bUnlimitedAmmo` false, `TryFire` rolls `GetJamChance()` (2% base plus fouling,
`QRWeaponComponent.cpp:348`) and fouling accumulates (`:393`). `ClearJam()` and `Clean()` have no
caller anywhere, and `BeginReload` returns while jammed (`:421`). The first jam ends that gun for the
rest of the game. The code comment at `:344` records this exact failure. Fix: R while jammed calls
`ClearJam()` (toast "Jam cleared"); keep fouling at zero behind a `bSimulateFouling = false` flag
until a cleaning item exists. Log the cleaning kit as a gap.

**F10-3 (M) Loaded rounds are not stored per weapon.**
`CurrentAmmo` lives on the one weapon component. After F10-1 is fixed, swapping pistol to rifle
either carries the count across (clamped) or resets it. Add `int32 LoadedRounds` to
`UQRItemInstance` (replicated, in `FQRItemSaveData`, same v9 as the liquid fields). Read it when the
hand instance changes; write it back on `OnAmmoChanged`. Creative ignores it.

**F10-4 (M) The reload notify bypasses the inventory.**
`UQRReloadFinishNotify` calls `FinishReload(MagazineCapacity)` (`QRReloadFinishNotify.cpp:17-18`).
Move the "take rounds from the inventory" step into one `CompleteReload()` that both the timer and
the notify call.

**F10-5 (M) Single-round weapons and weapons with no ammo id.**
- Bow and crossbow are `Mag(1, ...)`. In survival every shot leaves the state Empty until R is
  pressed. Auto-start the reload after a shot when `MagazineCapacity == 1` and rounds are carried.
- Sling and the default branch have no row in the A2 table. `AmmoItemId == NAME_None` on a weapon
  that uses ammo must mean free ammo, or those weapons can never reload.
- `BeginReload` should also refuse when the mag is already full, so rounds are not charged for nothing.

**F10-6 (M) A water source falls into the generic harvest branch.**
`DoInteract` casts to `AQRHarvestableBase` (`QRCharacter.cpp:1156`) and calls `Harvest`. With no
yields nothing is spent, but the player gets "Nothing usable this time." on every drink. Put the
`AQRWaterSource` branch first and make the harvest branch an `else`. Same for the prompt
(`:1294`): the verb depends on the viewer's held item, which `GetInteractVerb() const` cannot see,
so the water prompt needs its own branch before the generic one.

**F10-7 (M) Both purify actions are unreachable.**
- **Boil.** `TryInteract` opens the crafting widget for any `AQRCraftingBench` and returns before
  `DoInteract` (`:828-849`). The boil check must run before that branch and go through the server
  interact path. Prompt: "[F] Boil water".
- **Pellets.** The master seeder maps `Consumable` to `COMPONENT`
  (`qr_seed_master_items.py:50`), so `CON_FILTER_PELLETS_POUCH` reaches the end of `DoUseHeld`,
  which drops the held item. Branch on the item id before the category switch, next to the canteen
  branch.

**F10-8 (M) Brine loses its penalty inside a canteen.**
The canteen stores volume and a safe flag only. Brine carried in a canteen hydrates at full value.
Simplest fix: refuse to fill from brine without a filter ("Too salty to carry: needs a filter");
with a filter it becomes ordinary safe water.

**F10-9 (M) A dropped canteen or weapon loses its state at runtime.**
`AQRWorldItem::CaptureInstanceState` copies durability, spoil and edibility only
(`QRWorldItem.cpp:84-91`). The design covers the save struct but not the actor, and the file list
omits `QRWorldItem.h/.cpp`. Add `LiquidML`, `bLiquidSafe` and `LoadedRounds` to the actor, the
capture, and the pickup restore. Otherwise drop-and-pickup empties the canteen, and with F10-3 it
would be a free way to change a magazine's count.

**F10-10 (M) Mode flag: timing and old saves.**
- The save loads asynchronously after the character's `BeginPlay`. "AQRCharacter sets the flag in
  BeginPlay" reads the pre-load value on Continue. Read `AQRGameState::bCreativeMode` at use time
  (the F10-1 block, the browser gate, the HUD). Clients have no game mode, so always read the game
  state.
- Saves older than v9 were all played with free ammo and the browser. Migrating them to
  `bCreativeMode = false` turns them into survival games with whatever ammo they happen to hold. I
  recommend the migration sets `true` for pre-v9 saves. This is a product choice; flip it if the
  user prefers.
- Grant the starter canteen in the game mode's no-save branch (`QRGameMode.cpp:195`,
  `bResumingSave`), once, in survival. Not in character `BeginPlay`, which also runs on respawn and
  Continue. Log a warning if the definition asset is missing (seeder not re-run).

**F10-11 (L) Nothing shows the canteen's level or safety.** Add "600 mL, unsafe" to the hotbar
label and the inspect popup.

**F10-12 (L) Save version sequencing.** The Opus order lands A1 and A2 first, and both write v9
fields. They cannot land before slice 6's v8. Add every v9 field (liquid, loaded rounds, mode flag)
in one commit so there is one bump and one migration step.

### New findings (UI, data)

**F7-1 (M) The build picker stacks.** Each use-held press on a `BLD_` item creates another picker
and overwrites `BuildSelectorOpen` (`QRCharacter.cpp:1481-1486`). G removes only the last one. Since
the picker cannot be clicked today, pressing again is the natural reaction. After UI-1 the game still
receives the press (GameAndUI). Fix: if `BuildSelectorOpen` is in the viewport, do not create
another; just call `SelectPiece`.

**F7-2 (M) Pause resume and browser close force GameOnly under an open modal.**
`OnPausePressed` (`:1631-1632`), `UQRPauseMenuWidget::HandleResume` (`:111-112`) and
`UQRCreativeBrowserWidget::ApplyInputMode` (`:161-162`) set GameOnly and hide the cursor without
checking what else is open. Case: crafting widget open (not focusable, so Esc reaches the game),
Esc, Resume: the bench UI is still up with no cursor. Opus left these paths alone on the grounds
that the fallthrough is the same; it is not. All three should call `ReturnToGame` after removing or
collapsing their own widget.

**F8-1 (L) The pump shotgun does not match the CSV.** Code: 12 damage x 8 pellets, reload 4.8 s
(`QRWeaponComponent.cpp:212-214`). CSV: `BaseDamage` 16, `ReloadS` 0.8. Damage is the open "12x8
kept" decision. The reload differs because the CSV value is per shell. Relevant when the table is
wired: a straight read would give a 0.8 s full reload.

---

## Recommended implementation order (all four docs)

1. **D8-1 + S9-2** (scripts only, no code risk). The user re-runs `qr_seed_biome_profiles.run()` and
   `everything()`. Add the S9-3 comments.
2. **UI-0 (amended), then UI-1 + F7-1, UI-2, UI-3, UI-13, F7-2.** All input soft-locks in one pass.
3. **UI-5 (amended), then UI-4, then UI-6.** UI-5 must precede UI-6, or grid-equipped tools get
   unequipped by the prune.
4. **UI-8, UI-7, UI-11.**
5. **UI-9 (per-button arming), UI-10, UI-12.**
6. **Slice 6 lands** (v8, stations, W6 recipes).
7. **v9 plumbing in one commit:** item instance fields (`LiquidML`, `bLiquidSafe`, `LoadedRounds`),
   world-item carry (F10-9), `bCreativeMode` with the migration choice (F10-10).
8. **A1**, then **A2 with F10-1, F10-2, F10-4, F10-5** in the same commit. A2 without F10-1 and
   F10-2 is either a no-op or a soft-lock.
9. **W1 to W4** with F10-6, F10-8, F10-11.
10. **W5** with F10-7.

**Change from Opus's order:** the v9 fields move ahead of A1/A2 as their own step, and A2 gains four
prerequisites. Everything else keeps Opus's sequence.

**Blockers in the fixes as written:** UI-2 call order, UI-5 unequip side effect, A2 (F10-1, F10-2),
W5 (F10-7).
