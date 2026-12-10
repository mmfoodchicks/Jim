# Slice 8 — Data tables and CSV integrity (Opus audit)

**Scope:** `Content/QuietRift/Data/*.csv` (31 files), the row structs they
import into, the item seeders, and every `/Game/...` asset path written in
`Tools/EditorScripts/*.py` and `Source/**`, checked against `Content/` on disk.
**Out of scope:** recipe, tech-node, research, micro-research and mission
CSVs. Those are in slice 6 (S6-6, S6-7, S6-10).

**Method:**
- An offline checker (`/Game/` path → `Content/<path>.uasset` or a
  directory, with the legacy `Fabs/` fallback allowed).
- A csv/regex cross-check of item ids.
- A header-vs-UPROPERTY comparison for every imported row struct.

## Findings

### D8-1 (M) Wrong asset paths in the dressing and biome scripts drop content silently
The scripts skip any asset that fails to load, so a wrong path never
errors; the biome just loses that content. Real paths, verified on disk:

| script | constant / line | wrong | real |
|---|---|---|---|
| `qr_seed_biome_profiles.py:44-46` | `ROCK_1..3` | `/Game/Rock_Collection_04/Meshes/SM_Rock01` | `/Game/Rock_Collection_04/Meshes/Rock_01/StaticMeshes/SM_Rock_01` (same for 02, 03) |
| `qr_seed_biome_profiles.py:47` | `POLAR_ICE_1` | `/Game/Polar/Meshes/SM_Polar_Ice_01` | (no ice mesh in the pack) → `/Game/Polar/Meshes/Props/SM_Ground_Glass` |
| `qr_seed_biome_profiles.py:48` | `POLAR_ROCK_1` | `/Game/Polar/Meshes/SM_Polar_Rock_01` | `/Game/Polar/Meshes/Props/SM_Ground_Rocks_01` |
| `qr_seed_biome_profiles.py:53-54` | `WRECKAGE_1/2` | `/Game/Ruined_Modern_Buildings/Meshes/SM_Destroyed_Skyscraper_0N` | `/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_0N` |
| `qr_seed_biome_profiles.py:68-70` | `OWD_Y_1`, `OWD_GR_1`, `OWD_GR_2` | `.../Plants/Meshes/SM_Plant_07_7_Y` etc. | `.../Plants/Meshes/Variation/SM_Plant_07_7_Y` etc. |
| `qr_seed_biome_profiles.py:75` | `LANDSCAPE_AUTO` | `/Game/MWLandscapeAutoMaterial/Materials/M_MWAM_Landscape` | `/Game/MWLandscapeAutoMaterial/Materials/Landscape/MTL_MWAM_Landscape_IslandExample` (the same fallback `qr_world_dressing.py` already uses) |
| `qr_world_dressing.py:46` | `ROCK_MTL` | `/Game/ScifiJungle/Materials/Nature/Rock/MI_Rock_Jungle_Large` | `.../Nature/Rocks/MI_Rock_Jungle_Large`: the "rock material on the hill domes" CLAUDE.md promises never applied |
| `qr_world_dressing.py:535-538` | `CRASH_WRECK_CHUNKS` | `/Game/Ruined_Modern_Buildings/Meshes/...` | `.../Assets/Meshes/Destroyed_Skyscrapers/...`: crash sites had no wreck chunks |
| `qr_route_fab_meshes.py:68-69` | sniper | `/Game/WeaponSniper/Meshes/SM_Weapon_Sniper_N` | `/Game/WeaponSniper/Mesh/StaticMesh/SM_Weapon_Sniper_N` |
| `qr_route_fab_meshes.py:162-164` | rocks | `SM_Rock01..03` | as `ROCK_1..3` above |
| `qr_route_fab_meshes.py:168` | ice | `SM_Polar_Ice_01` | `Props/SM_Ground_Glass` |
| `qr_create_proc_world_map.py:32-38` | `SCATTER_PALETTE` | rocks; `OWD_Plants_Pack/Plants/SM_Plant_01/02`; `ScifiJungle/Models/Trees/SM_Tree_Jungle_01` | rocks as above; `Plants/Meshes/SM_Plant_01_2_G`, `SM_Plant_02_2_G`; `ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_HollowTree1` (decor only: not a gatherable mesh) |

**Not bugs:**
- `/Game/MPMECH/Meshes` vs disk `MESHES`: UE package paths are
  case-insensitive.
- The mannequin and animation candidate lists in
  `qr_assign_npc_appearance.py` / `qr_create_player_blueprint.py` are probe
  lists; the first hit wins.
- `DT_MissionTemplates` is created by the importer.
- The other hits are comments.

**Fix:**
- Correct the paths above.
- Add `Tools/qr_check_asset_paths.py`, a standalone offline checker (no UE
  needed) that prints every `/Game/` path in scripts and source that has no
  asset on disk. Future sessions can run it after a Fab re-layout.
- After the fix, the user re-runs `qr_seed_biome_profiles.run()`, then
  `qr_world_dressing.everything()` on the dev map.

### D8-2 (L) The armory DataTables are imported but never read
- `DT_ArmoryWeapons/Ammo/Attachments` import cleanly. Their CSV headers
  match `FQRArmory*Row` exactly; no missing or extra columns.
- No C++ reads them: weapon stats are hard-coded in
  `UQRWeaponComponent::ConfigureForWeaponId`. They match the CSV today
  (Mag/ReloadS/damage/RPM checked for all 7 weapons).
- This is a drift risk only. **Logged.** Wire it up when the magazine and
  ammo system (task #9) needs `AmmoId` per weapon.

### D8-3 (L) Food nutrition values are not authored
- `DT_FoodNutritionStats.csv` has 15 rows with every stat column blank.
- Foods seeded by `qr_seed_drop_items.py` (berries, gel, grain, caps,
  meats, rations) carry zero `FoodStats`.
- `UQRSurvivalComponent::Eat` falls back to `FallbackFoodCalories`, so
  eating works; it is just flat.
- **Logged.** This is balancing data the user owns: per-item values go in
  the CSV, then the seeders read them.

### D8-4 (L) 16 of the 31 CSVs are GDD reference dumps, not importable tables
- Their first row is a sheet title (`Leader_Parameters,,,,`) or a
  free-form header. `qr_import_datatables.py` imports only the 6 it
  knows and says the rest are reference.
- `DT_Species_Flora` / `DT_Species_Wildlife` use the UE `---` format but
  have no row struct and no reader; species stats live in C++
  constructors.
- **No change.** This is documented in the `SYSTEM_COHESION_AUDIT.md` data
  row.

## Checked, no issue
- **Gather yield ids:** all 41 ids that C++ flora, mineral-node and
  wildlife code yields exist, either in `DT_Items_Master.csv` (277 rows)
  or in the `qr_seed_drop_items.py` list.
- **Armory ids:** all 7 weapon, 7 ammo and 9 attachment ids exist in the
  master list.
- **Food ids:** all 15 food ids in `DT_FoodNutritionStats` exist.
- **Asset Manager scan:** the `QRItem` scan path (`DefaultGame.ini:40`,
  `/Game/QuietRift/Data/Items`) matches the root all three item seeders
  write to, so the creative browser and the runtime resolver see every
  seeded item.
- **Footstep, UI and weapon sound cue paths** in `QRUISound.cpp` resolve
  on disk. (Their garbage-collection safety is UI-8 in slice 7.)

## Recommended order
D8-1 (path fixes + checker). The rest is logged.
