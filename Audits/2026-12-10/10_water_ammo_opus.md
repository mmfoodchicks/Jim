# Feature 10 — Water (drink, canteen, purify, infection) + survival/creative ammo (Opus design)

User decisions (00_user_decisions):
- **Water:** "Drink + canteen + purify + infection".
- **Ammo:** "Survival real, creative free".

Slice 5 moved BrinePool here. Standing instruction: take the
recommended options.

## Why it is broken today

- **Thirst can't be restored.** `UQRSurvivalComponent::DrinkWater`
  exists but has no caller. Thirst only refills from food water content
  (or the generic fallback serving), so thirst kills in the long run.
- **No water sources.** There is no water-source actor, no canteen
  item, and no drink interaction.
- **Unreachable purifiers.** The filter recipes reference themselves,
  so the first one can never be crafted:
  - `RC_CON_FILTER_PELLETS_POUCH` takes a Filter Pellets Pouch as an
    input.
  - `RC_CON_FILTER_MEMBRANE` takes a Filter Membrane as an input.
- **Reload is free.** `UQRWeaponComponent::HandleReloadTimerElapsed`
  tops off the mag with no inventory check.
- **No creative/survival flag exists.** The creative item browser is
  open in every game.

## Design

### W1 Water sources: `AQRWaterSource : AQRHarvestableBase`
- **Reuses the harvestable plumbing:**
  - the walk-through interact sphere on the `QRInteract` channel;
  - the streamer slots;
  - deferred spawn.
- **Never depletes:** no yields, `CanBeHarvested()` is always true, so
  the streamer stores no memory for it.
- **Two kinds:**
  - `bBrine=false`: "Fresh Pool".
  - `bBrine=true`: "Brine Pool". Half hydration per drink, and never
    safe unless purified.
- **Body:** `ScifiJungle/Models/Nature/Terrain/SM_Water_Plane` sized to
  about 3.5 m, plus one or two `SM_Jungle_Waterlily1-4` on fresh pools.
- **Base-class change:** a plane has no Z extent, so the base gains
  `float TargetWidthCm = 0`. When it is above 0, `ApplyBodyMesh`
  normalises by the XY extent instead of the height, and the sphere sits
  at the surface (radius 90).
- **Streamer placement:**
  - Water slots in the rosters: WetBasins 45%, ShallowFens 45%,
    MeltlineEdges 30%, MossFields 20% (fresh); ThermalCracks 25%
    (brine). Max slope 10°.
  - One guaranteed fresh pool in the starter cluster (slot 1009, 40 m
    from the anchor).
  - One pool in each FloodedSinkhole (fresh) and IceTunnel (fresh
    meltwater) minor-POI cluster.
  - Stable slot ids as before. No save data is needed, because pools
    never deplete.

### W2 Canteen item: `EQP_CANTEEN`
- **New item:** Equipment, stack 1, mass 0.4.
- **New definition field:** `UQRItemDefinition::LiquidCapacityML`
  (canteen 1000 mL).
- **New instance fields:** `UQRItemInstance::LiquidML` and
  `bLiquidSafe`. Both are replicated and mirrored into `FQRItemSaveData`
  and the `FQRWorldItemSaveData` capture (dropped canteens keep their
  water).
- **Save v9** (slice 6 takes v8): the migration is a no-op, because the
  new fields default to empty and unsafe.
- **Recipe `RC_EQP_CANTEEN`:** RAW_HIDE ×2 + MAT_SMOKEBARK_RESIN ×1 +
  MAT_FIBER_BUNDLE ×2, 30 s at the Camp Workbench. It is unlocked by the
  tier-0 starter tech node (mirror rule). Appended idempotently by the
  new `qr_append_water_recipes.py`.
- **Asset:** created by `qr_seed_drop_items.py`, with the mesh falling
  back to `SM_CON_SOLVENT_BOTTLE`.
- **Starter canteen:** a survival New Game gives the player one canteen
  holding 500 mL of safe water (crash-survivor kit). No other starter
  items.

### W3 Interaction (F on a water source)
- **Holding a canteen that isn't full:** fill it to capacity.
  - **Safety:** the water is safe if the source is fresh AND the player
    carries an `EQP_WATER_FILTER` (wear: durability −1 per fill when the
    item tracks durability), OR one `CON_FILTER_PELLETS_POUCH` is
    consumed.
  - **Brine:** filling with brine is only safe with a filter or pellets.
  - **Mixing:** topping up safe water with unsafe water makes the whole
    canteen unsafe.
  - **Toasts:** "Canteen filled (filtered)" or "Canteen filled: unsafe,
    boil or filter it".
- **Otherwise:** drink straight from the source.
  `DrinkWater(250, false)`; brine gives 125. Each press is one drink.
- **Prompt:** "[F] Drink Fresh Pool", or "[F] Fill Canteen" when holding
  a canteen that isn't full.

### W4 Drink from the canteen (use-held)
- `DoUseHeld` gets a branch for `Def->LiquidCapacityML > 0`, checked
  before the category switch.
- It drinks `min(250, LiquidML)` with `DrinkWater(ml, bLiquidSafe)`.
- An empty canteen resets `bLiquidSafe=false` and toasts "Canteen is
  empty".

### W5 Purify
- **Boil:** F on a bench whose station is Campfire or Cook Station (the
  slice 6 station field), while holding a canteen of unsafe water. The
  water becomes safe, with the toast "Boiled the water". This lands
  after slice 6's station work.
- **Pellets:** using a `CON_FILTER_PELLETS_POUCH` (use-held) purifies the
  first unsafe canteen in the inventory and consumes one pouch.
- **Infection:** unchanged. `DrinkWater` already gives unsafe water a 25%
  chance of a minor infection that spreads to people nearby.

### W6 Repair the filter recipes
These rows are in the recipe CSV, so they **ship with slice 6's CSV
pass**:
- `RC_CON_FILTER_PELLETS_POUCH`: MAT_CLEAR_GRIT ×2 + MAT_SLAGROOT_CINDER
  ×1 + MAT_FIBER_BUNDLE ×1 (grit-and-char filter).
- `RC_CON_FILTER_MEMBRANE`: MAT_FIBER_BUNDLE ×2 + MAT_RESIN_BLOCK ×1.

### A1 Game mode flag
- **Field:** `AQRGameMode::bCreativeMode`, mirrored to a replicated
  `AQRGameState::bCreativeMode` that UI reads. Saved in
  `FQRGameSaveData::bCreativeMode` (v9).
- **New Game:** the mode comes from the travel option `?Mode=Creative`
  or `?Mode=Survival` (parsed in `InitGame`). The main menu gets "New
  Survival Game" and "New Creative Game"; both go through the UI-9
  overwrite confirm.
- **Continue:** the saved flag wins.
- **PIE straight into a map (no option):** creative, logged once. This
  keeps the dev workflow (free ammo, item browser) working without the
  menu.
- **Creative browser:** `OnCreativeBrowserPressed` refuses in survival
  with the toast "Creative mode only".

### A2 Real reload in survival
- **Ammo ids:** `UQRWeaponComponent` gains `FName AmmoItemId`, set in
  `ConfigureForWeaponId` from `DT_ArmoryWeapons.AmmoId`:

  | weapon | ammo |
  |---|---|
  | pistol | AMO_PISTOL |
  | SMG | AMO_SMG |
  | carbine | AMO_RIFLE |
  | DMR | AMO_DMR |
  | shotgun | AMO_SHOTGUN |
  | snipers | AMO_SNIPER |
  | bows | `EquippedAmmoItemId`, else AMO_ARROW_STANDARD |
  | crossbow | AMO_BOLT_STANDARD |
  | melee / shields | none |

- **Free-ammo flag:** `bool bFreeAmmo = true`. NPC weapons keep free
  ammo. `AQRCharacter` sets the flag from the game mode in BeginPlay.
- **Survival reload:**
  - `BeginReload` refuses (`OnReloadDenied` delegate → the toast "No
    <ammo name>") when the owner's inventory has no `AmmoItemId`.
  - `HandleReloadTimerElapsed` takes `min(Mag − Current, carried)` with
    `TryRemoveItem` and calls `FinishReload(Current + Taken)`.
  - Module dependency is fine: QRCombatThreat sits above QRItems.
- **Ammo HUD:** shows the reserve count of `AmmoItemId` only (this
  closes the slice 7 logged note), or "∞" when `bFreeAmmo`.

## Files
- **QRItems:**
  - `QRItemDefinition.h` (LiquidCapacityML);
  - `QRItemInstance.h/.cpp` (LiquidML, bLiquidSafe, replication).
- **QRSaveNet:**
  - `QRSaveTypes.h` (item fields, bCreativeMode, v9);
  - `QRSaveSnapshotLibrary.cpp` (capture/apply).
- **QRCombatThreat:** `QRWeaponComponent.h/.cpp`.
- **Game module:**
  - new `QRWaterSource.h/.cpp`;
  - `QRHarvestableBase` (TargetWidthCm);
  - `QRResourceStreamer` (water slots);
  - `QRMinorPOIActor` (cluster entries);
  - `QRCharacter` (interact, use-held, prompt, starter canteen, browser
    gate);
  - `QRGameMode` and `QRGameState` (flag, save, InitGame);
  - `QRMainMenuWidget` (two buttons);
  - `QRAmmoHUDWidget`.
- **Tools:**
  - new `qr_append_water_recipes.py`;
  - `qr_seed_drop_items.py` (EQP_CANTEEN).

## Order
1. A1 + A2 (mode flag, real reload, HUD, browser gate).
2. W1–W4.
3. W5 after slice 6's stations.
4. W6 rides with slice 6.
