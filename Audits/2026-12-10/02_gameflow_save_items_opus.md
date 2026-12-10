# Slice 2: Game flow, save/load, items, loot, build mode (Opus pass)

**Reviewer:** Opus (first pass)
**Date:** 2026-12-10
**Branch:** `claude/unreal-cpp-blueprint-catchup-nGaRb` @ 2579502d

**Scope read:**
- QRGameMode.cpp, entire file
- QRSaveNet: all of it (SaveTypes, SaveGameSystem, SaveSnapshotLibrary)
- QRItems:
  - QRInventoryComponent: add/remove, hand slot, count/weight, tick
  - QRItemInstance
  - QRLootLibrary
- QRWorldItem
- QRHotbarComponent drop path
- QRLootContainerComponent
- QRLootedRegistry
- QRDepotActor
- QRCrashSiteActor::PopulateLoot
- QRBuildModeComponent, entire file
- QRMainMenuWidget New/Continue
- QRPauseMenuWidget save/quit
- Config/DefaultGame.ini asset-manager section
- Prior audit `FULL_GAME_AUDIT_2026-08-09.md` §G open items

Paths are relative to `QuietRiftEnigma/Source/` unless noted. Severity scale
and co-op policy are the same as slice 1.

---

## Part A: Defects

### S2-P1 [high, needs PIE confirm] Placed and restored build pieces probably all land at the world origin
- **Where:** `QuietRiftEnigma/Private/QRBuildModeComponent.cpp:350-383`
  `SpawnPlacedPiece`, used by both `TryConfirmPlacement` (`:342`) and
  `RestoreFromSave` (`:426`).
- **Evidence:** the spawned AActor has no root, so the spawn transform is
  discarded. Then this order runs:
  1. `NewObject<UStaticMeshComponent>`
  2. `RegisterComponent()` (`:363`)
  3. `SetMobility(Static)` (`:366`)
  4. `SetRootComponent(SMC)` (`:371`)
  5. `SetWorldTransform(Xform)` (`:372`)
- **Engine behaviour:**
  - `UPrimitiveComponent::MoveComponentImpl` begins with
    `CheckStaticMobilityAndWarn`.
  - For a *registered, non-Movable* component, in a *game world*, whose
    owner `IsActorInitialized()` (true right after SpawnActor returns), it
    logs "Mobility of X has to be 'Movable' if you'd like to move" and
    **returns without moving**.
  - So the piece stays at its identity transform: world (0,0,0).
- **Why "needs confirm":** this rests on engine behaviour, not on code in
  this repo. The PIE Message Log should show the Mobility warning on every
  placement. The user can confirm in one placement.
- **Fix:** build the component fully *before* registering:
  1. `SetMobility(Static)`
  2. `SetStaticMesh`
  3. collision setup
  4. `Piece->SetRootComponent(SMC)`
  5. `SMC->SetWorldTransform(Xform)`, while still unregistered, so there is
     no mobility check
  6. `RegisterComponent()` last
  The same pattern is harmless for the ghost (Movable), which is untouched.
- **Size:** XS.

### S2-P2 [high] Wreck loot re-scatters on every reload, so the infinite-loot exploit is still open
- **Where:**
  - `QuietRiftEnigma/Private/QRCrashSiteActor.cpp:119-135`: the
    once-per-save guard checks `UQRLootedRegistry`.
  - `QuietRiftEnigma/Private/QRGameMode.cpp:244-296`: on resume
    `HandleLoadComplete` calls `EnsureWorldBootstrapped(Data.WorldSeed)`
    (`:285`), which runs `SpawnAll → PopulateLoot`.
  - The registry is only filled later, in `ApplyLoadedDataToPlayer`
    (`:355-358`, `ImportLootedIds`).
- **Consequences:**
  - At scatter time the registry is empty, so every wreck re-rolls its full
    haul on every load.
  - `ImportLootedIds` then `Reset()`s the set, which hides the problem in
    the next save.
  - Level-placed containers have the same timing problem.
    `UQRLootContainerComponent::BeginPlay` reads the registry at world
    BeginPlay, before the async load completes (see S2-P12).
- **Fix:**
  - Import `LootedContainerIds`, and the codex entries for consistency,
    inside `HandleLoadComplete` **before** `EnsureWorldBootstrapped`.
  - Make `ImportLootedIds` merge (Append) rather than Reset, or keep Reset
    and order it first. Opus prefers ordering it first and keeping Reset,
    so a mid-session QuickLoad still replaces state.
  - Remove the now-duplicate import from `ApplyLoadedDataToPlayer`.
- **Interaction with S2-G4:** once this is fixed, a wreck scatters once,
  and the items lying on the ground then vanish on reload because world
  items aren't saved. S2-G4 is the real completion.
- **Size:** XS for the ordering. G4 separate.

### S2-P3 [medium] The held item falls off its hotbar slot after every load
- **Where:** `QRGameMode.cpp:424-450` rebinds hotbar slots by scanning only
  `Player->Inventory->Items`.
- **Evidence:** `QRItems/Private/QRInventoryComponent.cpp:271-275`
  `TryEquipToHandSlot` *removes* the instance from `Items`. ApplyInventory
  has already equipped the saved Hand and Offhand entries by then.
- **Consequences:**
  - The held weapon (normally the active slot) is never found, so its slot
    stays null.
  - `SelectSlot(WantActive)` then selects an empty slot, and
    `ApplyActiveSlotToHand → ClearHandSlot` puts the weapon back in the
    grid.
- **Fix:** build the candidate list as `Items + HandSlot + OffhandSlot` (use
  `GetEquippedInstances` filtered to hand/offhand), and claim from that.
- **Size:** XS.

### S2-P4 [medium] On a resumed game, death respawns you at the level's original PlayerStart, and the colony dog is lost
- **Where:**
  - `QRGameMode.cpp:157-169`: `PlacePlayerAtSurfaceStart` moves the
    PlayerStart (the respawn anchor) to the surface ring, but it only runs
    on a *fresh* boot.
  - `HandleLoadComplete` (`:281-286`) skips it.
  - `HandlePlayerDied` (`:815-822`) respawns at `FindPlayerStart`.
- **Consequences:**
  - On a resumed save, death respawns at the authored PlayerStart. The
    code's own comment at `:262-264` calls that the origin and "the DEEPEST
    zone".
  - Also, the colony dog is spawned by `SpawnStarterVillageAtStart`
    (`:994-1007`). It is wildlife, so it isn't in `NPCActors` and isn't
    respawned on resume. It disappears after the first reload.
- **Fix:**
  - Split `PlacePlayerAtSurfaceStart` into `ComputeSurfaceStart()` plus
    "move anchor" and "move pawn". On resume, move only the anchor.
  - Save the colony dog: either a `bIsColonyDog` flag in the save, or
    respawn one near the village centroid on resume if none exists.
    Opus prefers the latter: no save bump.
- **Size:** S.

### S2-P5 [medium] Dropping the held item can remove a pack stack instead of the one in hand
- **Where:** `QuietRiftEnigma/Private/QRHotbarComponent.cpp:169` calls
  `Inv->TryRemoveItem(Held->Definition->ItemId, Qty)`. By design
  `TryRemoveItem` drains **grid stacks first** and held instances last
  (`QRInventoryComponent.cpp:194-245`).
- **Consequences:**
  - Hold 5 arrows with 20 in the pack and drop the held stack: the pack
    stack loses 5 and the held stack stays in hand.
  - With two identical rifles (one held), the pack rifle disappears and its
    durability is swapped.
- **Fix:** remove the *specific instance*. This is the same
  `UQRInventoryComponent::ConsumeInstance(Inst, Qty)` API proposed in slice
  1 P6, so build it once and use it in both places.
- **Size:** XS on top of slice-1 P6.

### S2-P6 [medium] Dropping and picking up an item resets its condition (repairs gear, un-rots food)
- **Where:**
  - `QuietRiftEnigma/Private/QRWorldItem.cpp`: the world item stores only
    `ItemId` + `Quantity`.
  - `TryPickup` (`:90-133`) goes through `TryAddByDefinition`, which calls
    `Initialize()` and so creates fresh durability, spoil 0 and default
    edibility.
  - `QRInventoryComponent.cpp:124-127`: `TryAddItem` new stacks copy spoil
    and edibility from the staging instance, but **not Durability**.
- **Exploits:** drop and re-pick a rotten ration and it is fresh. Drop and
  re-pick a worn weapon and it is repaired. A Researched edibility state is
  lost.
- **Fix:**
  - `AQRWorldItem` gains `Durability`, `SpoilProgress` and `EdibilityState`
    (default "unset" = −1 / Unknown).
  - `DropActiveItem` copies them from the held instance.
  - `TryPickup` builds a staging instance carrying that state and calls
    `TryAddItem`.
  - `TryAddItem` copies Durability for new stacks.
  - When merging into an existing stack, take the **max** SpoilProgress
    (conservative, so rot can't be laundered).
- **Size:** S.

### S2-P7 [low, latent] Container loot that doesn't fit in the inventory is deleted
- **Where:**
  - `QRItems/Private/QRLootLibrary.cpp:139-141`: the remainder from
    `TryAddByDefinition` is discarded.
  - `QuietRiftEnigma/Private/QRLootContainerComponent.cpp:63-71`: the
    container is marked looted anyway.
- **Consequence:** with a full bag, the loot is gone forever.
- **Fix:** return the overflow list from `RollAndDeposit`, and have the
  container spawn overflow as `AQRWorldItem`s at its location.
- **Latent:** today no actor in the world carries the component (see
  S2-G2), so this only matters once G2 lands.
- **Size:** XS.

### S2-P8 [medium] Shutdown saves are async, and the pause-menu quit buttons trigger two overlapping async writes to the same slot
- **Where:**
  - `QRSaveNet/Private/QRSaveGameSystem.cpp:38-50`: always
    `AsyncSaveGameToSlot`.
  - `QuietRiftEnigma/Private/QRPauseMenuWidget.cpp:139-160`: Quit to Menu
    and Quit to Desktop each call `QuickSave()`, then `OpenLevel` /
    `QuitGame`.
  - `AQRGameMode::EndPlay` (`QRGameMode.cpp:227-242`) then calls
    `QuickSave()` *again*.
- **Consequences:**
  - Two async tasks write the same `.sav` concurrently. On Windows the
    second open can fail or interleave.
  - On Quit to Desktop the process can exit before the async write lands.
- **Fix:**
  - Add `UQRSaveGameSystem::SaveGameSync(...)` using
    `UGameplayStatics::SaveGameToSlot`.
  - `AQRGameMode::QuickSave(bool bSync=false)`. EndPlay passes `true`.
  - Drop the redundant `QuickSave()` calls from the two quit handlers,
    because EndPlay covers both.
  - Add an in-flight latch to the async path: if a save is in flight, stash
    the newest data and write it when the first completes.
- **Size:** S.

### S2-P9 [low] The game mode loops over every actor in the world every frame
- **Where:** `QRGameMode.cpp:506-513`:
  `TActorIterator<AActor>` + `FindComponentByClass<UQRMountHusbandryComponent>`
  every tick, plus `TActorIterator`s over camps (`:496`) and farm plots
  (`:517`).
- **Consequence:** O(all actors) per frame, and actor counts grow with
  POIs, NPCs, fauna, drops and build pieces.
- **Fix:**
  - Accumulate game-hours and run these sims at 4 Hz.
  - Husbandry components self-register with a lightweight world subsystem
    list (or the game mode) in BeginPlay/EndPlay, so the iterator becomes a
    plain array walk.
- **Size:** S.

### S2-P10 [low] The save stores the world seed but not the map size or cell size
- **Where:**
  - `QRSaveNet/Public/QRSaveTypes.h` `FQRGameSaveData` has `WorldSeed`
    only.
  - `EnsureWorldBootstrapped` (`QRGameMode.cpp:830-861`) takes the size
    from a level-saved seed actor or `BootstrapMapSizeKm`.
  - Open item from the prior audit §G.
- **Consequence:** changing the bootstrap size, or loading in a level whose
  seed actor differs, regenerates a *different* world under the old save.
  Positions, POIs and wreck ids no longer line up.
- **Fix:**
  - Add `WorldMapSizeKm` and `CellSizeMeters` to `FQRGameSaveData`. Capture
    them from the worldgen subsystem and apply them to the seed actor
    before `Generate()` on resume.
  - Save version 4 (batched with S2-G4).
- **Size:** S.

### S2-P11 [low] Build mode only works if the character Blueprint has its build catalog set
- **Where:**
  - `QuietRiftEnigma/Public/QRBuildModeComponent.h:59` `PieceCatalog` has
    no C++ default.
  - Build entry (`QRCharacter.cpp:1201`) requires it.
  - `qr_dev_test_dressup.py:342-343` tells the human to set it in BP
    defaults.
  - `BP_QRCharacter.uasset` is LFS, so it can't be verified here.
- **Fix:** in the `UQRBuildModeComponent` constructor, `ConstructorHelpers`
  soft-load `/Game/QuietRift/Data/Build/DT_BuildCatalog` when unset. BP
  overrides still win. This follows the project's plays-without-BP rule.
- **Size:** XS.

### S2-P12 [low, latent] Containers only check the looted list at BeginPlay, which runs before the async load lands
- **Where:** `QRLootContainerComponent.cpp:31-41`.
- **Fix:** in `TryLoot`, also check `Registry->HasBeenLooted(UniqueId)`
  (lazy), set `bHasBeenLooted`, and refuse.
- **Size:** XS.

### S2-P13 [low] Food in hand never spoils
- **Where:** `QRInventoryComponent.cpp:567-584` `TickComponent` advances
  spoil only for `Items`. Held and offhand food is frozen.
- **Fix:** also advance `HandSlot` and `OffhandSlot`.
- **Size:** XS.

### S2-P14 [doc] CLAUDE.md priority #10 is stale
- **Where:** CLAUDE.md priority 10 says the codex `Entries` map doesn't
  persist.
- **Evidence:** it does. `FQRGameSaveData::CodexEntries` (v2) +
  `UQRCodexSubsystem::Export/ImportEntries` (`QRCodexSubsystem.cpp:83,102`),
  captured at `QRGameMode.cpp:723-726`.
- **Fix:** mark it ✅ in both CLAUDE.md and GDD §N.

---

## Part B: Gaps

### S2-G1 [high] The player can't open storage depots
- **Evidence:**
  - `AQRDepotActor` is referenced only by NPC colonists, haulers and the
    mission director.
  - `AQRCharacter::DoInteract` has no depot branch.
  - There is no transfer UI.
- **Consequence:** farm yields and colony stock are invisible and
  unreachable to the player.
- **Proposal:**
  - F on a depot opens a two-pane transfer widget (player grid ↔ depot
    `Storage` grid), built in C++ like the other widgets.
  - v1 can be simpler: "Deposit all loose items of category X / Withdraw
    by row", with a list view.
- **Size:** M. **Needs user call:** full grid transfer UI or simple list v1?

### S2-G2 [high] Loot containers don't exist in the world, and their item lookup can't work
- **Evidence:**
  - No C++ actor or script spawns anything carrying
    `UQRLootContainerComponent`. The dressup script mentions
    "AQRLootContainer", which doesn't exist.
  - `LootTable` and `ItemDefinitionTable` are never set.
  - `QRLootLibrary.cpp:10-25` `ResolveDefinition` expects a DataTable
    with a `Definition` object column. Item defs are data assets resolved
    via the asset registry (`FQRSaveSnapshot::ResolveItemDefinition`).
  - The same reflection pattern exists in
    `QRCraftingResearch/Private/QRCraftingComponent.cpp:52-61`. Flagging it
    for slice 6.
- **Proposal:**
  1. Move the asset-registry resolver into QRItems as
     `UQRItemDefinition::FindById(FName)`. QRSaveNet's version becomes a
     forwarder, so the dependency direction stays legal.
  2. The loot library and crafting fall back to it when no def table is
     set.
  3. Add an `AQRLootCrate` actor: mesh + component, defaulting to
     `/Game/QuietRift/Data/Loot/DT_LootTables`.
  4. The worldgen spawner places 1–3 per POI. Slice 5 owns the spawner.
- **Size:** M.

### S2-G3 [medium] Placed build pieces can't be removed
- **Evidence:** no demolish or deconstruct path exists anywhere.
- **Proposal:** in build mode, middle-mouse (or X) on a tagged piece within
  4 m destroys it and refunds 100% of non-reusable materials (or 50% after
  N minutes). Survival rules come under the mode question.
- **Size:** S.

### S2-G4 [medium] Items on the ground aren't saved
- **Evidence:** nothing captures `AQRWorldItem`. Lost on reload:
  - player drops
  - wreck scatter (with S2-P2 fixed, never re-scattered)
  - mission SiteContainer rewards
  - wildlife death loot
- **Proposal:**
  - `TArray<FQRWorldItemSaveData>` holding ItemId, Qty, Location, Rotation,
    Durability, Spoil and Edibility.
  - Capture every `AQRWorldItem`. On load, destroy the live ones and
    respawn them.
  - Save v4, together with S2-P10.
- **Size:** M.

### S2-G5 [medium] Farm plots, animal husbandry and faction camps aren't saved
- Prior audit item 24, still open.
- Also observed: no code or script ever *spawns* an `AQRFarmPlotActor`. The
  farmer AI only finds hand-placed ones. That belongs to slice 4, and is
  noted there.

### S2-G6 [low] Weapon ammo, fouling and jam state aren't saved
- Prior audit item 26. It folds into slice-1 G4, where `LoadedAmmo` on the
  item instance goes through the item save data.

### S2-G7 [low] Build pieces are creative-only
- Prior audit item 30: BLD_ items only come from the creative browser.
- Folds into slice-1 G9 (mode switch). In survival mode, build mode should
  select from the catalog and charge `MaterialCost` (which it already
  does), without needing a BLD_ item in hand.

---

## Cross-slice notes
- Slice 1 P6 (`ConsumeInstance`) is a prerequisite for S2-P5.
- Save v4 bundle: S2-P10 (map size) + S2-G4 (ground items), and maybe
  slice-1 G4 `LoadedAmmo`. One version bump and one migration step.

## Proposed implementation order (after agreement)
1. S2-P1 (one-line class of bug, huge impact)
2. S2-P2
3. S2-P3
4. S2-P12
5. S2-P4
6. S2-P5 / S2-P6 (with slice-1 P6)
7. S2-P8
8. S2-P13
9. S2-P11
10. S2-P9
11. S2-P14 docs
12. S2-P10 + S2-G4 (save v4)
13. S2-G3
14. S2-G2 (with slice 5)
15. S2-G1 (needs user call)
