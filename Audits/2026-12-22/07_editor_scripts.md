# 07 — Editor scripts, data tables and the one button (2026-12-22)

Scope: `QuietRiftEnigma/Tools/EditorScripts` (61 `qr_*.py` with the new one), the CSVs in `Content/QuietRift/Data`, `MANUAL_EDITOR_TASKS.md`. No file in `Source/` was edited. Nothing was committed.

**Nothing here ran in Unreal.** Each claim below says how it was checked. "Test" means `QuietRiftEnigma/Tools/Tests/test_editor_scripts.py`, which passes ("editor scripts ok", about 9 s). It replaces every editor call with a recorder, so it proves the control flow of `qr_update.py` and the shape of the data, not that a script works in the editor. The first real `run()` is the user's.

## 1. What was built

### `Tools/EditorScripts/qr_update.py`

```python
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_update.py').read())
run()
```

Fifteen steps in dependency order: `tables`, `directives`, `prologue`, `items`, `build`, `ground`, `art`, `wildlife`, `pbr`, `characters`, `biomes`, `audio`, then the three map steps `testmaps`, `dressing`, `ship`. The table of what each calls is at the top of `MANUAL_EDITOR_TASKS.md`.

| Requirement | How it is met | Checked by |
|---|---|---|
| Safe to run twice, skips what is up to date and says so | Content hash of each step's scripts and source files in `Saved/QRUpdate/stamps.json`; a step also re-runs when an asset it makes is missing or a step it follows ran in this call | Test: second run calls no step function and prints "up to date"; deleting `DT_Recipes` from the stand-in re-runs only `tables`; the content hash changes when a file's bytes change at the same size |
| One failing step never stops the others | Each step in its own try/except; failures are not recorded, so the next run retries | Test: `qr_seed_items.run` raises → `items` failed with the reason and traceback, every other step done; next run does `items` and `build` only |
| Scripts that print "FAILED" and return instead of raising are caught | A `False` return, or an expected asset still missing afterwards, is a failure | Test: both cases |
| Summary: done, skipped, failed, by hand | `_summary` | Test: asserts the sections, the restart line and the maps line |
| Never touches a map unless asked | Map steps only with `maps=True` or when named in `only=` | Test: a plain run calls no map script; test also scans every non-map step's scripts for level calls (`new_level`, `save_current_level`, `spawn_actor_from_class`) and allows three with the reason (`paint_level=False`, icon rig only with `with_icons=True`, `repair_scene` only) |
| `run(only=[...])`, `run(force=True)` | step keys or group names; also `run(dry=True)` and `steps()` | Test |
| Outside files are checked | Per step: glob, minimum count, first bytes (catches Git LFS pointers), and the command that makes them. Also: C++ types that must load, Fab pack folders | Test: absent, LFS pointer, real file; unbuilt struct → "waiting", no step function called |
| Works under `exec`, no `__file__` | paths come from `unreal.Paths`; each script is loaded into its own namespace with `__file__` set and its own `__name__` | Read; test loads it the same way |

Decisions worth knowing:

- **Not in `run()` on purpose:** the appenders (their rows are in the CSVs), `qr_repair_player_anims` (it would unhook an AnimBP wired by hand), `qr_import_wildlife_rigged.run(fresh=True)` (deletes folders), the Blender clip bake, `qr_purge_broken_cues`, `qr_fix_broken_anims`, every Fab-pack script. All are in the doc with when to use them.
- **`testmaps` only makes a missing map.** `qr_create_test_maps.run()` deletes an existing map first.
- **`dressing` acts on the open level**, refuses `L_MainMenu`, `L_Prologue_Ship` and an untitled level, and is recorded after one run so a later `run(maps=True)` leaves a hand-edited level alone.
- **First run is long**: it hashes about 1 GB of art sources (seconds) and then really imports everything.
- The `tables` step passes `overwrite=True`, which deletes and re-imports each table. The step first checks that the row structs load (see fix 3 below).

### `Tools/Tests/test_editor_scripts.py`

Six parts, listed in its header. Mutation-checked once: a wrong function name, a wrong keyword, a wrong build-catalogue column and an extra prologue column each produced a FAIL line; restored afterwards.

### `MANUAL_EDITOR_TASKS.md`

Rewritten: pull → build → `run()` → restart → play; what a person does by hand; checks in Play; a reference row for all 61 scripts. Kept from the old file: the VERA, hands, First Impact repair, forest playtest, smoke, survival and Patch 0.12 checklists, project settings, AnimBP, NPC greeting / loot table, map polish, procedural world and "cannot do" sections. Dropped: the ordered Phase 1 list (now `run()`), the "fill in DT_Recipes fields by hand" note (the table is generated), and "No DataTable reimport is needed for this batch". Checked by a script that every `qr_*.py` name appears in the doc; the kept sections were copied by line range from the old file.

## 2. Findings and what was done

### Fixed (all in files I own)

1. **`qr_append_crude_arsenal_recipes.py` still wrote log handles.** 40 of its 73 recipe rows differed from `DT_Recipes.csv` (33 handles, 7 armour / payload costs). Its research rows had 10 cells where the table has 11, and its `TN_METALWORK_T1` differed from the design sheet's node in family, reference part, points and unlocks. `--replace` would have undone the balance pass and damaged the research table. Now: `CURRENT_INPUTS` carries the table's inputs, research rows are padded and never replaced, `TN_METALWORK_T1` is no longer written, and a table that already agrees is not rewritten at all. Checked: diffed before, ran it plain and with `--replace` (both "already up to date", `git status` clean); the test compares every row and fails on a whole-log handle outside bows.
2. **Two more appenders would undo current rows with replace.** `qr_append_primitive_survival.py` had the 3-branch spear and a Cordage node without the bandage and splint recipes; `qr_setup_survival.run(replace_rows=True)` reaches it. `qr_append_entry_tool_recipes.py` wrote a 10-cell research row. Both corrected. Checked: the test runs every appender with `replace=True` on a copy of the tables and requires no row to change (8 appenders).
3. **Importing with the C++ not built deleted the table and could not remake it.** `qr_import_datatables._import_one` deleted the asset, then looked up the struct. Order swapped. Checked by reading; `qr_update` also refuses the step until the structs load (test).
4. **Armory tables import with an empty id field.** `DT_ArmoryAmmo/Weapons/Attachments.csv` start with their id column. UE's CSV import uses the first column as the row name and fills no property from it, so `AmmoId` / `WeaponId` / `AttachmentId` were `None` on every row. The importer now writes a copy with a leading `---` column. Checked: test compares the copy's header with the struct. The UE behaviour is from memory of the engine's importer, not from a run. No C++ reads these three tables today (grep: only the header that declares the structs).
5. **Generated CSVs were written into `Content/QuietRift/Data/_generated`**, which is not ignored, so every import dirtied `git status`. Both importers now write to `Saved/QRDataTables`. Checked by grep for the old path.
6. **New wall meshes never reached the build catalogue.** `qr_seed_items` imports `walls_structures/*.fbx` into `/Game/Meshes/Building`; `qr_seed_data_tables` only scanned `/Game/Meshes/walls_structures`. Both folders hold the 19 current meshes, so nothing is broken today; a new one would have been missed. The seeder now scans both (the old folder wins, so current rows keep their paths) and no longer relies on `ARFilter(class_names=...)`. Checked by reading and by listing both folders.
7. **Five appenders crashed under `exec`** (`__file__` without a fallback): crop mutation, crude arsenal, entry tools, refine, water. Guard added. Checked by grep; they still run from a shell (ran each, no table change).
8. **Loading `qr_create_test_maps.py` deleted both maps.** Its `__main__` block calls `run()`, and the console runs an `exec`'d file as `__main__`. Loading it now only makes a missing map. Checked by reading. That the console's `__name__` is `__main__` is not verified by me; the comment in `qr_seed_items.py` ("set any of these before exec()'ing this file") shows earlier sessions relied on it.

### Found, not changed

| Finding | Checked by | For whom |
|---|---|---|
| `DT_MissionTemplates.csv` has no column for `RewardItems`, `RollWeight`, `RewardSource`, `LocationRule`, `ScoutRadiusMeters`. Rows take the struct defaults. | Test (allowed list, with a guard that fails when a column appears) | Coordinator, if templates should differ in reward source or location rule |
| `DT_ArmoryAmmo.csv` `Batch` holds `20 / 12` for `AMO_DMR` (int32); `DT_ArmoryAttachments.csv` `Zoom` holds `1x`…`16x` (float). | Test (`KNOWN_ODD_CELLS`) | Coordinator: you have new `QRArmoryRules.h` work. If C++ starts reading these tables, say which value wins and I will clean the cells. |
| The game reads `DT_Items_Master.csv` and `DT_ItemStats.csv` as loose files from `Content/QuietRift/Data` (`QRItemCatalog.cpp` `LoadCsv`). `Config/DefaultGame.ini` has no staging rule, so a **packaged** build would not contain them. | grep of Source and Config | Coordinator: suggested line in section 3. Not checked in a packaged build. |
| Seven scripts use `ARFilter(class_names=[...])`, the pre-5.1 field: `qr_assign_fab_materials`, `qr_catalog_fab_levels`, `qr_catalog_mannequin_anims`, `qr_create_player_blueprint`, `qr_fix_broken_anims`, `qr_purge_broken_cues`, `qr_retarget_anims_to_mannequin`. Whether 5.7 still honours it could not be checked offline. None is on the `run()` path. | grep | Note only |
| Every level script uses `unreal.EditorLevelLibrary` (deprecated since 5.0, about 60 call sites). A comment in `qr_create_test_maps.py` says it works on 5.7. | grep | Note only |
| `qr_import_leader_directives.run()` rewrites the tracked report `Audits/2026-12-21/leader_directives_coverage.md` on every run. | Read | Note only; the stamp limits it to runs where the sheets changed |
| `qr_import_wildlife_rigged` stamps class defaults in memory only. The saved `DA_QR_<species>` sets from `qr_wildlife_setup` are what C++ loads (`/Game/Meshes/WildlifeRigged/%s/DA_QR_%s`). The old doc presented the stamping as the result. | Read both scripts and the C++ path | Doc corrected |
| No current or imported CSV has a missing or extra column other than the above: 7 imported tables, 7 prologue tables, the directive table, the build catalogue header. Int, float, bool and enum cells parse. | Test (structs and enums are read from `Source/`) | — |
| Known API drift: no `set_dirty_flag`, no `SoftClassPath(`, no `b`-prefixed property name in any script. | grep | — |
| Every project property name the `run()`-path scripts set (`item_id`, `biome_tag`, `species_id`, …) matches a `UPROPERTY` in `Source/` once snake-cased; the roughly 80 other names are engine properties, not checked. | One-off script, not in the test | — |
| Asset paths: every table path C++ loads (`DT_Recipes`, `DT_ResearchGraph`, `DT_MissionTemplates`, `DT_LeaderDirectives`, `Build/DT_BuildCatalog`, 8 prologue tables, `Biomes/BP_%s`, `FaunaRules/FR_%s`) is one a script creates. `/Game/Maps/L_Prologue_Ship` is not in the repo; the menu skips the prologue without it (`DoesPackageExist`), and only `run(maps=True)` builds it. | grep both sides | Summary line tells the user |
| `/Game/QuietRift/UI/T_BodySilhouette`, `/Game/QuietRift/Characters/Feminine/`, `/Game/QuietRift/Data/Worldgen/` are loaded by C++ and made by no script. | grep | Coordinator: expected (optional art / later work)? Not followed up. |

### Obsolete, or undoes another script's work (listed, not deleted)

- `qr_repoint_fab_packs`: for the old `/Game/Fabs/<Pack>` layout; today it would move `LED_Generator` and `StampIt`, which CLAUDE.md says stay there.
- `qr_wire_fab_packs`: edits material slots inside Fab packs (now read-only).
- `qr_assign_fab_materials` with `force=True`: overwrites the PBR pass's materials. Without `force` it only fills empty slots.
- `qr_route_fab_meshes`, `qr_build_qr_materials`, `qr_crystalline_flora`, `qr_add_wind_sway`: pre-photoreal material and mesh passes. `qr_build_qr_materials` skips manifest meshes; the other three do not know the manifest.
- `qr_create_anim_blueprint`, `qr_wire_anim_blueprint`, `qr_create_player_blueprint`: the player BP is in the repo and runs C++ clips; `with_anim_bp=True` re-creates the Play-time compile dialog unless the AnimBP compiles.
- `qr_setup_survival`: covered by `run(only=["tables", "items"])`.
- `qr_seed_data_tables.seed_recipes`: makes 5 sample `DT_Recipes` rows when the table is empty; the importer replaces them. Order in `run()` is importer first.
- `qr_create_test_maps.run()` after `dressing`: wipes the dressed `L_DevTest`.

Order dependencies encoded in `qr_update` (`after=`): `build` after `items`; `pbr` after `wildlife` (skinned bodies get their materials there); `biomes` after `ground`, `art`, `pbr` (palettes drop meshes that do not resolve yet); `audio` after `prologue`; `dressing` after `biomes`, `ground`, `art`, `pbr`; `ship` after `prologue`, `art`. Test: every `after` names an earlier step.

## 3. Lines for the coordinator

No `Source/` change is needed for any of the above. Suggested, outside what I own:

1. `QuietRiftEnigma/Config/DefaultGame.ini`, so the two loose CSVs ship in a packaged build (setting name from memory; not tested in a package):
   ```ini
   [/Script/UnrealEd.ProjectPackagingSettings]
   +DirectoriesToAlwaysStageAsNonUFS=(Path="QuietRift/Data")
   ```
2. `CLAUDE.md`, section "Local paths", add as the first one-liner:
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_update.py').read())
   run()            # after every pull; run(maps=True) for sky / dressing / nav / prologue ship
   ```
   and in "Recipe + research mirror rule", replace "the user reimports the data tables in UE (Window → DataTable → Reimport)" with "`qr_update.run()` re-imports them".
3. The SessionStart hook could print the two `qr_update` lines under the pull lines.

## 4. Not verified

- Any behaviour inside Unreal: imports, the `__main__` rule of the console, `EditorLevelLibrary` on 5.7, `ARFilter` without a class filter, the CSV importer's handling of the first column.
- That `Saved/QRDataTables` as the import source is fine for the editor's own Reimport button (it re-reads that path; `run()` rewrites the file each time).
- Timing of a first full `run()` on the user's machine.

## 5. Files

New: `QuietRiftEnigma/Tools/EditorScripts/qr_update.py`, `QuietRiftEnigma/Tools/Tests/test_editor_scripts.py`, this report.

Changed: `MANUAL_EDITOR_TASKS.md`; in `QuietRiftEnigma/Tools/EditorScripts`: `qr_append_crude_arsenal_recipes.py`, `qr_append_primitive_survival.py`, `qr_append_entry_tool_recipes.py`, `qr_append_crop_mutation.py`, `qr_append_refine_recipes.py`, `qr_append_water_recipes.py`, `qr_import_datatables.py`, `qr_import_leader_directives.py`, `qr_seed_data_tables.py`, `qr_create_test_maps.py`.

No CSV changed.

Also run after the changes: `test_progression.py` (progression ok), `test_first_night.py`, `test_prologue_data.py`, `test_item_stats.py` (all rc 0), `qr_import_datatables.py --check` (0 nodes, 0 recipes unreachable), `python3 -m py_compile` on every script.
