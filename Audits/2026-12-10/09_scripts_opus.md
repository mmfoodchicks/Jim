# Slice 9 — Editor and Blender scripts (Opus audit)

**Scope:** `Tools/EditorScripts/*.py` (40), `Tools/BlenderScripts/*.py` (25)
and `regenerate_all_fbx.bat`, plus the one-button flows CLAUDE.md hands the
user: `everything()`, `run_full()`, `qr_spawn_starter_village.run()`,
`qr_seed_items.run()` and `qr_setup_sky.run()`.

**Method:**
- An `ast` parse of every script.
- A grep for known UE 5.7 Python API drift.
- A sibling-script resolution check.
- An asset-path check (shared with slice 8).
- A check that the scripts agree with the runtime changes this audit made.

## Findings

### S9-1 (M) Wrong asset paths in the dressing and biome scripts
This is the same finding as **D8-1** (see `08_data_opus.md`): four scripts,
21 paths. The fix lives there.

### S9-2 (L) `regenerate_all_fbx.bat` skips the crude-arsenal generator
- `qr_generate_crude_arsenal_assets.py` exports the spears, bows and
  crossbow FBXs (`Content/Meshes/weapons_assets/SM_WPN_*`). It is not in
  the bat's script list.
- A "regenerate all" run leaves those FBXs stale.
- **Fix:** add it to the list after `qr_generate_weapons_assets_assets.py`.

### S9-3 (L) Two POI-prop generators write the same folder
- `qr_generate_poi_props.py` is in the bat. `qr_generate_poi_props_assets.py`
  is not.
- Both export `SM_POI_*` to `Content/Meshes/poi_props`, and the runtime
  minor-POI landmarks load the imported copies from `/Game/Meshes/POIProps`.
- **Logged.** It is unclear which generator is canonical, and both
  outputs exist. Deleting a script is the user's call.

## Checked, no issue
- **Syntax:** every script parses. Five Blender scripts start with a UTF-8
  BOM, which Python accepts.
- **API drift:** no `set_dirty_flag` / `ANY_PACKAGE` use remains (only a
  comment).
- **Sibling scripts:** `qr_world_dressing._here()` resolves
  `<project>/Tools/EditorScripts` under the console's
  `exec(open(...).read())` path, so `everything()` finds the sky, nav,
  biome, terrain and village scripts.
- **Village doubling:** the editor village and the runtime village don't
  double. `AQRGameMode::SpawnStarterVillageAtStart` skips when colonists
  already stand within 3 km of the anchor; the depot, plots and rack
  self-guard.
- **Harvestables:** no script places `AQRHarvestableBase` or
  `AQRMineralNode` actors in levels, so the resource streamer (slice 5) is
  the only source of gatherables. Scatter palettes are filtered at runtime
  (`bSkipHarvestableSpecies`).
- **Bat script list:** all 17 scripts it names exist.
- **Item seeders:** all three (`qr_seed_items`, `qr_seed_master_items`,
  `qr_seed_drop_items`) write under the Asset Manager's scanned
  `/Game/QuietRift/Data/Items`.

## Recommended order
S9-2 (one line). S9-1 ships with D8-1.
