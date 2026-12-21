# Quiet Rift: Enigma — Manual Editor Tasks

Step-by-step list of things that **must** be done inside the UE editor
(can't be automated via C++ or Python). Cross items off with `[x]` as
you complete them.

> Anything not on this list is either already shipped in C++ or runs
> automatically via the editor Python scripts under `Tools/EditorScripts/`.

---

## VERA assistant (December 18)

Rebuild with the editor closed (new C++ files). No Python step. In Play, open the console:

- [ ] `qr.Vera status` prints tone Professional, frequency Normal, subtitles on.
- [ ] `qr.Vera preview Sarcastic` shows the line as a HUD toast (until Codex's subtitle widget binds) and logs `[VERA] VERA.Preview StudyComplete.Sarcastic: ...`.
- [ ] `qr.Vera preview Flirtatious` is refused; after `qr.Vera flirt 1` it plays.
- [ ] `qr.Vera tone Military`, stop Play, start again: `qr.Vera status` still says Military.
- [ ] Hold V on an animal never studied: one study line. Study it again: nothing.
- [ ] Take damage to 20 % health: one urgent line. Hover around 20–30 %: no repeat. Heal past 35 %, drop again: one more.
- [ ] Press K: one greeting. K, K, K quickly: no more greetings. Greeting text sits behind the journal until Codex's widget lands.
- [ ] `qr.Vera frequency Silent`: no study or health lines; `qr.Vera preview Minimalist` still plays.
- [ ] Two PIE clients: each one's lines appear only on its own screen.

## Hands, hotbar, harvest and wreck collision (December 18)

- [ ] Close Unreal, pull the shared branch, regenerate project files and build **QuietRiftEnigmaEditor / Development Editor / Win64**. If it fails, paste the Error List. This batch is uncompiled.
- [ ] Wreck collision, with Play stopped. Paste into the Python console. `report()` only reads; `run()` re-imports meshes whose UCX hulls were dropped and sets Complex As Simple on walk-in wrecks, then reports again:

```python
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_check_art_collision.py').read())
report()
run()
```

- [ ] In Play at the First Impact pods and torn hull, open the console (`) and run `qr.DiagnoseWrecks 60`. Copy any `[QRDiag] WALK-THROUGH` or slot lines from the Output Log. Walk into solid panels, through openings and up stairs. Check that doorways and loot stay reachable.
- [ ] Movement: run `qr.DebugLocomotion 1`. Green = velocity, blue = facing, red = mesh forward. Walk backward past animals, villagers and the dog; nobody should play a forward walk while backing up. Lure a predator into water, then step out of reach. It should log `[QRChase] ... stops chasing` and go back to wandering, not sway. Check that juveniles stay near the herd.
- [ ] Hotbar: open the inventory (I), hover an axe in the backpack and press 2. Close it and press 2: the pick lowers out of view, then the axe comes up, about 1 s in total. Scroll fast across several slots, re-press the slot in hand mid-swap, and fill the pack. Nothing should be lost or duplicated; a full pack shows "No room to stow". Scroll inside a menu: the held item must not change.
- [ ] Harvest: hold left click on a tree with an axe. "Chopping n / N", then "Timber!" and the trunk falls away from you once. Try a pick on rock, a miss, the wrong tool (jolt, "Wrong tool"), and F with bare hands (twigs, pebbles). Watch the wear bar on the slot drop with each contact.
- [ ] Rock and blade (fixed December 21): a pick on a rock chips stone and never says "Timber!". F on a rock gives stone, not twigs. A flake strips bark but leaves a tree's last charge for the axe, and doesn't reset "Chopping n / N".
- [ ] Chase (fixed December 21): stand on a wreck deck until a predator gives up. It should wander off, not flee. Drop down beside it and it should come for you again. Hit one and it may flee.
- [ ] Hold something that isn't on the quick bar: G drops it, and a gun shows its ammo.
- [ ] Co-op: a second player should see your item in hand, the swap dip and the swing arc. Test a client swinging and swapping.
- [ ] Co-op inventory (fixed December 21): as the guest, equip, take off, move, rotate, split, sort, destroy and drop from the grid. Each should stick, and the host should be able to pick up what the guest dropped.
- [ ] No DataTable reimport is needed for this batch.
- [ ] Codex's Field05 tools and litter, plus its Glassbark surface revision (Shelf02). Play stopped, save first. The Field05 run also re-seeds the biome palettes:

```python
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_art_packs.py').read())
run(packs=["Field05"])
run(packs=["Shelf02"], biomes=False)
```

- [ ] In Play: equip the stone pick and the flake. Check the hold, the size in hand and on the ground, and that the axe is still the old mesh. Walk through the litter patches; twigs and pebbles should still be visible. Swap tools and watch the gold line over the slot fill as the tool comes up.

## First Impact material repair after the December 14 playtest

- [ ] Close Unreal and pull the shared branch. Rebuild QuietRiftEnigmaEditor Development Win64 for the streamed ore fix. In the freshly opened editor, before Play, run only this line in the Python console.

```python
import runpy; runpy.run_path(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_apply_pbr_manifest.py')["repair_scene"]()
```

- [ ] This checks instancing and Nanite usage on the three installed QR PBR masters and MM_Rocks. It saves only masters missing flags, so the tracked MM_Rocks.uasset may show a local change. If any target has unsaved edits, review those first. Do not run the full importer. There is no level save or forest reseed.
- [ ] Check the Output Log for [QRScene] slot warnings or missing masters. Wait for shaders, restart the editor and check a fresh PIE run. Visit the crash clearing and nearby ores. Check that the translucent M_DustSpots spam has stopped on SM_Mineral1 and SM_Cave_Hexa4. If any usage warnings remain, copy the complete text including the usage name. The initial screenshot cuts it off.

## First Impact forest playtest (worldgen v2)

- [ ] Close Unreal. Back up any QuickSave you want to keep before testing New Game. A normal save or autosave in a new world can replace it. Pull the shared branch, regenerate project files and build **QuietRiftEnigmaEditor / Development Editor / Win64** with UE 5.7. The runtime procedural mesh plugin is enabled in the project. Leave the optional Landscape preview off.
- [ ] For an installation with the nature import already complete, go straight to **Main Menu → New Game → Survival**. No Python required. Direct PIE can resume the previous slot. Old v0/v1 worlds retain the original ground. No need to save the earlier unsaved nature preview for this feature.
- [ ] Look for `[QRClearing]` terrain, collision, canopy and understory lines, `close grazers` and any `[QRWreck]` warnings. Check the pods and smoke to the left of the initial view, grazing meadow ahead, working water source and bare-hand twigs. Verify the villagers keep moving after 90 seconds during daylight. Check for `fell for 30 s`.
- [ ] Walk up a ridge and back. Verify tree collisions near camp, nav paths, terrain seams, material quality, frame time, and that avoiding solid trees works. Check the ground at both major wrecks. The local patch alone cannot extend the 8 km floor to all worldgen markers.
- [ ] Save via the pause menu after harvesting a tree and moving onto a hill. Continue and compare seed, ground elevation, pod positions and harvest state. Test a pre-v2 backup separately. Also check the synchronous bootstrap, client joins and packaged asset inclusion before release.

## Phase 0 — One-time project bootstrap

Do these once, the first time you open the project after pulling.

- [ ] **Generate project files**. Right-click `QuietRiftEnigma.uproject`
      in your file manager → `Generate Visual Studio project files` (or
      run `UnrealEditor.exe -Generate` on Mac/Linux).
- [ ] **Compile C++** (`Ctrl+B` in your IDE, or click `Compile` in the
      UE toolbar). Wait for "Compile complete!" in the Output Log.
      If you see errors, paste them to me — they're almost always
      missing-module or header-include issues I can fix.
- [ ] **Enable required plugins** (Edit → Plugins):
  - [ ] Python Editor Script Plugin (required for every Python script
        in this checklist).
  - [ ] Editor Scripting Utilities (required by some Python APIs).
  - [ ] Niagara (already a dependency of QRCombatThreat but make sure
        the plugin checkbox is on).
- [ ] **Restart the editor** after enabling plugins.

---

## Phase 1 — Run the Python scripts (in order)

Open `Window → Output Log`, switch the input dropdown from `Cmd` to
`Python`, and run each in turn. All scripts are idempotent — re-running
them is safe.

- [ ] `qr_seed_items.py` — bulk-imports every SM_*.fbx under
      `Content/Meshes/` and creates a `UQRItemDefinition` per mesh.
      _(may take 5-10 minutes on a fresh project — 200+ FBX imports)_
      Since 2026-12-10 it also makes items that borrow another mesh
      (`BORROWED_MESH_ITEMS`): the canteen `EQP_CANTEEN` (1 L) on the
      solvent-bottle mesh. Re-run `run()` once to create it.
- [ ] `qr_seed_master_items.py` → `run()` (2026-12-10) — creates a
      `UQRItemDefinition` for every `DT_Items_Master.csv` row that has
      none (145 rows: MAT_ / CMP_ / REF_ / FOD_ / buildables). Without it
      the new gatherable plants and ore nodes yield nothing. Then
      `qr_seed_drop_items.py` → `run(overwrite=True)` once, to fix the
      categories of drop items made before the category fix.
- [ ] `qr_assign_fab_materials.py` — walks all `SM_*` meshes and
      assigns a fitting Fab material per category prefix. Greybox →
      textured in one pass.
- [ ] `qr_seed_data_tables.py` — creates `DT_BuildCatalog`,
      `DT_Recipes`, `DT_NPC_Greetings`, `DT_LootTables` with starter
      row keys. You still have to open each and fill in field values
      (see Phase 4).
- [ ] `qr_create_test_maps.py` — creates `/Game/Maps/L_MainMenu` and
      `/Game/Maps/L_DevTest`. L_DevTest has a floor + lights +
      pre-placed crafting bench + NPC spawner + wildlife actor.
- [ ] `qr_create_anim_blueprint.py` — creates `ABP_QRPlayer.uasset`
      with `UQRPlayerAnimInstance` parent + Mannequin skeleton bound.
      AnimGraph is empty — see Phase 3.
- [ ] `qr_retarget_anims_to_mannequin.py` — duplicates FuturisticWarrior
      anims onto the Mannequin skeleton (only needed if you want the
      FW anims; the Mannequin-rigged Fab anims work as-is).
- [ ] `qr_catalog_fab_levels.py` — _optional_, prints which Fab demo
      maps are worth copying into your Maps folder.
- [ ] `qr_catalog_mannequin_anims.py` — _optional_, prints AnimBP slot
      recommendations from your current anim pack inventory.

### Content-pass additions (2026-07-09) — photoreal overhaul

**Do NOT run `regenerate_all_fbx.bat` anymore unless you change a
generator** — the repo now SHIPS the final FBX (baked PBR textures
embedded), generated and QA-rendered in Claude's cloud container.
Running the .bat locally just recreates the same files. Pull, then in
UE's Python console, in order:

- [ ] `qr_seed_items.py` → `run(rebuild_meshes=True)` — reimports every
      static FBX. Materials+textures now import WITH the mesh (baked
      atlases are embedded), so assets arrive textured.
- [ ] `qr_import_wildlife_rigged.py` → `run()` — imports the 37
      skeletal wildlife (anims + baked hide atlases) and stamps every
      `AQRWildlife_*` class default (body mesh + 4 anim slots).
- [ ] `qr_import_scan_textures.py` → `run()` — imports the CC0
      photo-scan library (Content/QuietRift/ScanTextures — ambientCG,
      public domain), builds the tiling M_QR_Scan master + one MI per
      surface, and re-dresses walls/rocks/tree-bark with REAL scanned
      surfaces. Also points every biome profile's landscape material
      at photo ground. **(Fixed 2026-07-11: the master now seeds its
      texture params with default scans so it actually compiles — the
      first version failed to compile and everything fell back to the
      checkerboard. The script force-rebuilds the master + instances,
      so just re-run it.)** Since 2026-12-11 it also builds the
      world-aligned scanned ground (`M_QR_Ground`,
      `MI_QR_Ground_<Family>`), sets every biome's landscape material
      from the flora catalog, and paints the open level's floor with
      `MI_QR_Ground_Basalt` (see "photoreal ground + flora" below).
- [ ] **`qr_repair_player_anims.py` → `run()` (2026-12-10) — fixes the
      "Blueprint Compilation Errors: ABP_QRPlayer" dialog on Play.** The
      AnimBP's sequence players pointed at MPMECH `MM_*_ANIM` anims whose
      skeleton (`/Game/MPMECH/MESHES/SK_MPMECH_LOD0`) isn't in the
      project. The script unhooks BP_QRCharacter from the AnimBP (the C++
      single-node idle/walk/run drives the third-person body, saved into
      the BP on the ControlRig Manny). **Restart the editor afterwards**
      (the broken AnimBP is already loaded that session).
      `run(reset_abp=True)` also backs the old graph up to
      `_Old/ABP_QRPlayer_OldDraft*` and rebuilds ABP_QRPlayer as a clean
      ControlRig-skeleton shell (never deletes without a saved backup).
      `fix_dog()` (optional, interactive) opens the German Shepherd mesh +
      each anim so UE prompts for the missing skeleton — answer **No** to
      "create a new Skeleton", pick `SKEL_Dogs_type1`; **Yes** +
      `SKEL_Dogs_type1` for each anim; then Save All.
- [ ] `qr_fix_broken_anims.py` → `run(delete=True)` — deletes the
      MPMECH pack's corrupt `MM_*_ANIM` sequences (skeleton == None)
      that spam `ABP_QRPlayer` with 'missing skeleton' compile errors
      on every editor start. The ABP is otherwise unused (the game
      animates via single-node), so this just silences the noise. Then
      open ABP_QRPlayer once and Compile — it should be clean.
- [ ] `qr_seed_data_tables.py` — re-run so `DT_BuildCatalog` picks up
      the four new `SM_BLD_*` placeables as build rows.
- [ ] `qr_seed_data_tables.py` — re-run `run()` once more (2026-12-10) so
      `DT_BuildCatalog` gets the three gameplay pieces with an
      `ActorClass`: `BLD_STORAGE_DEPOT`, `BLD_FARM_PLOT`,
      `PLACE_EMERGENCY_WEAPON_RACK`. The starter village places them
      without the rows; the rows make them buildable from Build mode.
- [ ] `qr_create_test_maps.py` — re-run; the dev floor now prefers the
      scanned forest-floor material (no more checkerboard).
- [ ] Optional cleanup: `qr_build_qr_materials.py` `run()` still works
      for anything that slipped through with a grey slot.

> The `LogStaticMesh: nearly zero tangents/normals` warnings on some
> meshes are **non-fatal** — UE recomputes tangents (MikkTSpace) on
> import, so they render correctly. The Blender pipeline now runs a
> degenerate-geometry cleanup (`clean_mesh` in `qr_blender_photoreal`)
> so regenerated meshes stop emitting them.

### Content-pass additions (2026-12-10) — scanned + modelled PBR meshes

Guns, melee, tools, ammo, attachments, handheld items, food, clothing,
rigs/packs and all 37 creatures were rebuilt at real size with CC0
photo-scans (Poly Haven) or modelled meshes dressed in scanned
ambientCG materials. Each mesh has its own baked `T_<Mesh>_{BC,N,ORM}`
set. Sources are listed in `ART_CREDITS.md`, and the per-mesh record is
`Content/Meshes/QR_PBR_Manifest.json`. The creatures have **new
skeletons** (spine, neck, jaw, 3-bone tail and legs) and new
Idle/Walk/Run/Death takes. After pulling, run these in UE's Python
console, in this order:

- [ ] `qr_import_wildlife_rigged.py` → `run(fresh=True)`. It deletes each
      `/Game/Meshes/WildlifeRigged/<species>` folder and imports the new
      skeletal FBX. `fresh` is needed once, because a plain reimport would
      merge into the old skeleton. It re-stamps every `AQRWildlife_*`
      class default (body mesh + 4 anim slots).
- [ ] `qr_apply_pbr_manifest.py` → `run()`. It imports every manifest
      static FBX (bucketed under `/Game/Meshes/<Bucket>`) and its textures,
      builds `M_QR_PBR` plus one MI per texture set, and assigns them by
      slot, including the skinned creatures imported in the step above.
      `run(only='wildlife_rigged')` redoes just the creatures.
- [ ] PIE spot-check: equip a rifle, an axe, a canteen and a ration.
      Each should sit in the hand at real size, because the Grip socket
      drives the hold. Spawn wildlife and confirm the walk/run gait
      plays and the death collapse fires.

`qr_seed_items.run(rebuild_meshes=True)` skips manifest-owned meshes,
so it will not clobber these.

### Content-pass additions (2026-12-18) — Codex art packs

Codex's forest, rock and wreck packs (repo folder `Art/`) import in one
call. Sources unpack to `Saved/QRArtPacks` (git-ignored); meshes land in
`/Game/Meshes/{Flora,Rocks,POIProps}/SM_QR_*`. Save your work first: the
importer saves assets.

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_art_packs.py').read())
run()                      # or run(packs=["Shelf01"]) for one pack
```

After a Shelf pack imports, `run()` also re-runs
`qr_seed_biome_profiles.run()`, so the biome palettes pick up Codex's
moss, tufts, snags, boulders and landforms (`run(biomes=False)` skips it).

From the next game they appear in: the crash clearing (wreck, forest,
First Impact cradle and cases, creek banks), the two hero wrecks, Ring B
on Galley crash sites, Bore Eight beside the first Razorstone Ridge,
Glassbark / Lattice Bulb / Rustcap bodies, stick and pebble pickups, and
biome scatter. `qr.CodexArt 0` in the console (before starting a game)
switches back to the older meshes for comparison.

PIE checks Claude cannot do: wade past a creek bank and cross the ford;
watch a grazer reach the water; walk Ring B and Bore Eight (nav, stairs,
frame time); see whether pebbles are easy enough to spot.

### Content-pass additions (2026-12-18) — photoreal villagers

Villagers and raiders now wear the QuantumCharacter pack (head, forearms,
shirt, jeans, vest, pouches, holster, cap) over a hidden mannequin that
plays the usual MM_ clips. One button gives the clothes per-person colours:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_setup_characters.py').read())
run()            # run(force=True) rebuilds the graphs
```

It writes only under `/Game/QuietRift/Characters/Materials` (the pack is
untouched). Then Play: each dressed person logs
`[QRCast] <name> dressed as <uniform> ...`. Feminine survivors stay on the
Quinn mannequin until a feminine kit is imported (see AI_HANDOFF.md).

### Content-pass additions (2026-12-11) — photoreal ground + flora

The December 13 importer checks the manifest, nature FBXs, textures and ground scans before editing. If the log reports LFS pointers, finish the Git LFS pull first. Loading the script defines its functions. Choose **one** run variant. The assets-only option leaves the open level alone. A failed asset step stops before dressing, though already imported assets can remain.

**Retry after a mesh or clear-coat failure.** If the log already showed
`[scan] Scanned ground materials built.`, stop PIE and reload the script
after pulling the fix. Use the Python console.

```python
import runpy
nature = runpy.run_path(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_photoreal_nature.py')
nature["resume_assets"]()
```

This checks for the ground assets, retries the four meshes and materials,
and updates the biome profiles. It leaves level dressing and level saving
off. Look for `[nature] Assets ready. Open level unchanged.` If required
ground assets are missing, use `nature["run"](dress=False)` instead.
Check Ferric Bloom, Glassbark, the sapling and the basalt boulder in the
mesh editor after shaders finish. A Default Lit warning means the extra
clear coat was unavailable. Keep the regular surface maps for inspection.

**Preview after Assets ready.** Restart UE after pulling the package
redirects. Open `/Game/Maps/L_DevTest`, stop Play and load the script again.

```python
import runpy
nature = runpy.run_path(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_photoreal_nature.py')
nature["preview_dev"]()
```

This changes the current editor level without saving it or reimporting
assets. Check the basalt on Floor_DevTest. Press Play and look around the
spawn for biome-dependent cover, including saplings or basalt boulders
where applicable. Check the log for `DressingStreamer first tile fill`
and any material errors. Stop Play before saving the level or using Undo.
This keeps the existing floor geometry. The full setup below is a separate
workflow that rebuilds and saves level dressing.

The dev floor was one Earth forest photo stretched over an 8 km cube,
and the plants were stylized ScifiJungle meshes. The nature pass
replaces both with CC0 scans (credits: `ART_CREDITS.md`, "Nature pass").
Its source of truth is `Tools/BlenderScripts/qr_flora_catalog.py`:
- **Ground:** `M_QR_Ground` takes its UVs from world position, so every
  texture repeats at its real size. It blends a soil scan, a second
  soil, and a triplanar rock layer on slopes over 28-42 deg. It breaks
  up the repeat with a rotated low-frequency sample and adds macro
  brightness and hue variation. There is one `MI_QR_Ground_<Family>`
  per biome ground family. The dev floor and the hill domes use
  `MI_QR_Ground_Basalt`.
- **Plants.** The 17 harvestable species have fallback meshes. This revision ships FBX sources for Glassbark, its sapling, Ferric Bloom and one basalt boulder. Until more arrive, missing catalog entries share their weight across the biome's existing decorative cover and rocks. Leaf cards use the new
  `M_QR_PBR_Foliage` (two-sided foliage, wind).

With the dev map open, paste this one button into UE's Python console.
It imports the ground scans and builds the ground MIs, then imports the
plants and rocks, reseeds the biome palettes, and dresses the level
(scanned landforms included) and saves it:
```python
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_photoreal_nature.py').read())
run()
```
Variants: `run(dress=False)` (assets only, open level untouched),
`run(landforms='only')` (scanned landforms instead of the sphere domes),
`run(streaming=True)` (also sets up the moving dressing bubble).

The steps one at a time, if one needs redoing:
```python
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_scan_textures.py').read())
run()                                   # scan library + M_QR_Ground + MI_QR_Ground_* + paints the open level
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_apply_pbr_manifest.py').read())
run(only=['Flora', 'nature_rocks'])     # SM_FLR_* / SM_NAT_* meshes + foliage master
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_biome_profiles.py').read())
run()                                   # catalog palettes + scanned grounds on the 14 profiles
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_world_dressing.py').read())
run(landforms=True)                     # paint floor + domes, landforms, scatter zones, save
```
- [ ] **Rebuild C++ (Ctrl+B).** The harvestable plants point at the new
      `SM_FLR_*` meshes and keep their old mesh as `FallbackMesh` until
      the import step has run. Cinder Thorn is now 55 cm and Nullmint
      is scaled by width (1 m mat). Ferric Blooms in a tile share one
      field-aligned yaw. Scatter cull distances now scale with mesh
      size.
- [ ] PIE spot-check: the ground reads as dark basalt grit at every
      distance, with no visible repeat grid from a hill top. Hill flanks
      turn to rock. Grass leans one way (+X wind). Leaves glow when
      back-lit. Pressing F on any plant that looks like a species
      harvests it (saplings are dressing only).

The ground scans already ship in `Content/QuietRift/ScanTextures/`.
To re-fetch them (maintainers only, plain Python, not UE):
`python3 -I QuietRiftEnigma/Tools/BlenderScripts/qr_fetch_ground_scans.py`.

How to run each (paste verbatim — the path is literal, swap only the
script name; passing `<full-path>` literally throws
`OSError: [Errno 22] Invalid argument`):
```python
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_items.py').read())
run()
```

---

## Phase 2 — Project Settings sanity check

Edit → Project Settings.

- [ ] **Maps & Modes**:
  - [ ] Editor Startup Map = `L_MainMenu`
  - [ ] Game Default Map   = `L_MainMenu`
  - [ ] Server Default Map = `L_DevTest`
  - [ ] Default GameMode   = `AQRGameMode` (BP_QRGameMode_C if you
        subclass in BP later)
  - These should already be set by the INI edit, but verify.
- [ ] **Physics → Physical Surfaces** — verify the 10 entries
      (SurfaceType1=Concrete through SurfaceType10=Wood) are present.
      Also set by INI edit, but check.
- [ ] **Engine → General Settings → Frame Rate**:
  - [ ] Smooth Frame Rate ✓
  - [ ] Use Fixed Frame Rate ✗
- [ ] **Engine → Rendering**:
  - [ ] Forward Shading: leave OFF (deferred is fine for now).
  - [ ] Lumen / Nanite: on if your GPU can handle it; otherwise
        switch global illumination to "Screen Space".

---

## Phase 3 — AnimBP state machine (the big one)

The Python script created `/Game/QuietRift/Animations/ABP_QRPlayer` and
bound it to the right skeleton + parent C++ class. The state machine
itself you build manually.

Open `ABP_QRPlayer`.

- [ ] **Event Graph** is fine empty — `UQRPlayerAnimInstance::Native
      UpdateAnimation` writes all the variables.
- [ ] **AnimGraph** — replace the empty Output Pose with a State
      Machine:
  - [ ] Right-click → **Add New State Machine**, call it `Locomotion`.
  - [ ] Plug `Locomotion` into Output Pose.
  - [ ] Open it. Inside:
    - [ ] Add states: `Idle`, `Walk`, `Run`, `Jump`, `Fall`, `Death`.
    - [ ] Each state's body plays an AnimSequence. Use the Mannequin-
          rigged anims from `FreeAnimsMixPack` / `RamsterZ` for
          combat / death; use FuturisticWarrior retargeted output
          (`/Game/QuietRift/Animations/Retargeted/A_QR_*`) for the
          locomotion set.
    - [ ] Transitions read the AnimInstance variables:
      - Idle → Walk : `Speed > 10`
      - Walk → Run  : `Speed > 250 && bIsSprinting`
      - Any  → Jump : `bIsFalling` (and not bIsDead)
      - Jump → Fall : Time > 0.2s
      - Fall → Idle : `!bIsFalling`
      - Any  → Death: `bIsDead`
- [ ] **Save + compile** the AnimBP.

Tip: if you want a quicker MVP, plug a single Idle AnimSequence
directly into Output Pose, skip the state machine, and iterate
once the game is playable.

---

## Phase 4 — DataTable contents

The Python seeder created the assets and row keys; you fill in fields.

### DT_BuildCatalog (`/Game/QuietRift/Data/Build/DT_BuildCatalog`)
- [ ] Seeded by `qr_seed_data_tables` `run(overwrite=True)` (also run by
      `qr_dev_test_dressup` / `everything()`): one row per `SM_BLD_*`
      mesh with a default cost (wood → Glassbark Log, stone → Cut Stone
      Block, reinforced → Plate Panel + Rivet Set), the depot / farm
      plot / armory rack, and the 13 crafting stations.
- [ ] Before 2026-12-10 the seeder wrote `/Game/QuietRift/Data/DT_BuildCatalog`,
      which the game never loads — delete that old copy after re-seeding.
- [ ] Optional: tune DisplayName / MaterialCost per row.

### DT_Recipes + DT_ResearchGraph (generated — don't hand-edit)
- [ ] Since slice 6 (2026-12-10) both come from the design CSVs:
      `exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_datatables.py').read())`
      then `run(overwrite=True)`. It writes `_generated/*_struct.csv`,
      imports them, and prints the reachability check (expect 0
      unreachable nodes / recipes). Edit `DT_Recipes.csv`,
      `DT_Research.csv`, `DT_TechNodes.csv` and re-run.
- [ ] Then `qr_seed_data_tables` `run(overwrite=True)` so
      DT_BuildCatalog gains the 13 station rows (costs + research gates).
- [ ] The `qr_append_*_recipes.py` appenders run from a shell, not UE
      (they edit the CSVs, already committed): crude arsenal, entry
      tools, refine, and `qr_append_water_recipes.py` (2026-12-10:
      canteen item row, `RC_EQP_CANTEEN`, Camp research lists it).
      Re-running them is a no-op; then re-run the importer above.
- [ ] **Survival crafting data, one button (2026-12-11).** Runs the
      primitive appender (`qr_append_primitive_survival.py`: Stick,
      Stone Flake, Stone Pick, the `RC_HAND_*` hand recipes, the
      `TN_PRIM_*` Field Notes nodes and the `RequiredDiscoveries`
      column), then `qr_seed_items.run()`, then the importer above with
      `overwrite=True`. It fixes the log's "DT_ResearchGraph missing"
      and "no item def" lines, and makes every bench list only
      researched recipes:
      ```python
      exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_setup_survival.py').read())
      run()
      ```
      `run(seed_items=False)` skips the item seeder. The primitive tier
      also works before this runs (C++ fallbacks); the script makes the
      imported tables match. In game: B = craft by hand, F on a
      villager = talk / recruit.

### DT_NPC_Greetings (`/Game/QuietRift/Data/DT_NPC_Greetings`)
- [ ] Open the table. 3 sample row keys.
- [ ] For each row, add Lines array entries: `(Speaker, Text)`.
- [ ] Text supports tokens: `{name}`, `{he}/{she}/{they}`,
      `{is}/{are}`, `{has}/{have}` — the pronoun library substitutes
      based on initiating player's identity.
- [ ] Optional: `NextNodeId` for multi-node conversations.

### DT_LootTables (`/Game/QuietRift/Data/DT_LootTables`)
- [ ] Open. 3 tier row keys (LOW / MEDIUM / HIGH).
- [ ] Per row, add ItemRolls with weights summing to 1.0.

---

## Phase 5 — Map polish

L_MainMenu and L_DevTest are functional but plain.

### L_MainMenu (already loads + shows menu widget)
- [ ] Add a backdrop static mesh (a crashed ship hull, distant
      mountain) — visible behind the menu widget.
- [ ] Set ambient color + post-process volume for mood.
- [ ] Optional: looping ambient track (SoundCue from Free_Sounds_Pack
      `Ambient_Wind_Loop_1` works).

### L_DevTest (already has floor + bench + NPC + wildlife)
- [ ] Add `NavMeshBoundsVolume` covering the floor — without it the
      NPC AI can't path.
- [ ] Press P to verify nav mesh covers the playable area (green
      overlay).
- [ ] Drop more `AQRWorldItem` actors via the creative-browser
      (open with `\`` in PIE, click items).
- [ ] Optional: add a directional light + skybox for outdoor feel.

---

## Phase 6 — Smoke tests (after every change)

- [ ] Press Play in editor. Verify:
  - [ ] Hotbar visible bottom-center.
  - [ ] Vitals visible bottom-left (5 bars).
  - [ ] HP / Stamina / Hunger / Thirst / Oxygen all draining or
        regenerating sensibly.
  - [ ] `WASD` moves, `Space` jumps, `Shift` sprints, `C` crouches.
  - [ ] `\`` opens creative browser, can drag items to hotbar slots
        (creative games only: PIE straight into a map is creative; a
        New Survival Game refuses with "Creative mode only.").
  - [ ] `1..9` selects hotbar slot, held item appears in hand.
  - [ ] `G` drops held item (or enters build mode if a BLD_ item).
  - [ ] `LMB` fires when a weapon is held.
  - [ ] `RMB` aims down sights (weapons) / consumes (food / medicine).
  - [ ] `F` interacts with bench (opens crafting widget) and NPC
        (opens dialogue widget).
  - [ ] `I` toggles the inventory grid.
  - [ ] `Esc` toggles pause menu.
  - [ ] Walking plays footstep sounds (surface defaults to concrete
        if no PhysMat is on the floor mesh).
- [ ] Damage yourself in console: `QRDamage 50` — verify HP bar
      drops and hit SFX plays.
- [ ] Damage to zero — verify death screen + respawn after 3.5s.
- [ ] Save + quit + relaunch — verify QuickLoad on level restart.
- [ ] Survival (2026-12-10): main menu → New Survival Game. Verify:
  - [ ] Hotbar slot holds a Canteen labelled "500 mL, safe".
  - [ ] A Fresh Pool ~30 m from the start; `F` with the canteen held
        reads "[F] Fill Canteen" and fills to 1000 mL, unsafe.
  - [ ] `RMB` with the canteen drinks 250 mL; empty says "Canteen is
        empty".
  - [ ] `F` at a Cookfire with unsafe water reads "[F] Boil water".
  - [ ] A gun reloads only from carried AMO_* rounds ("No ..." when
        out); the ammo HUD shows the pack count, not ∞.

---

## Phase 7 — Procedural world generation

Detailed setup lives in [`PROCEDURAL_WORLD_PLAN.md`](PROCEDURAL_WORLD_PLAN.md).
The worldgen pipeline is C++-driven; the steps below are the editor
glue. Quick checklist:

- [ ] Run `qr_seed_biome_profiles.py` — creates all 14 canonical
      `UQRBiomeProfile` assets under `/Game/QuietRift/Data/Biomes/`
      (BasaltShelf, WindPlains, … RidgeShadows).
- [ ] Drop an `AQRWorldGenSeedActor` into your level. Set WorldSeed +
      WorldMapSizeKm (64) → click **Generate** in the Details panel.
      This builds the biome cell grid + POI plan in memory.
- [ ] _(optional)_ Click **ExportMinimap** on the seed actor to dump a
      biome-colored PNG to `Saved/QRWorldGen/` for a sanity check.
- [ ] For a **fixed-seed terrain preview**, use a separate test level and
      follow [the Landscape steps](PROCEDURAL_WORLD_PLAN.md#3c-generate-the-landscape-from-the-worldgen-seed).
      The new crash-site export is a crop. Do not populate the entire world
      on that crop or replace the shipping New Game map with a single bake.
      The following full-world steps assume ground across the whole grid.
- [ ] Drop an `AQRWorldGenSpawner` into the level → click **SpawnAll**
      to place remnant sites / wrecks / caves / wildlife from the POI
      plan. Assign its actor-class fields first (RemnantSiteClass etc.).
- [ ] Drop one `AQRProceduralScatterActor` covering the map. Tick
      **bUseWorldGenSubsystem**, and fill **BiomeProfileMap** with the
      14 biome FName → profile pairs (keys are the bare biome names:
      `BasaltShelf`, not `Biome.BasaltShelf`). Click **Generate** to
      scatter flora per biome.
- [ ] _(optional)_ Drop ScifiJungle's `BP_PCG_Manager` for dense
      forest layers alongside the scatter actor.

---

## Things I cannot do

These genuinely need human judgment:

- **Aesthetic level design** — where mountains / trees / NPCs sit for
  a specific gameplay beat.
- **Recipe balance** — how many planks for a wall, how long to craft.
- **Story content** — NPC dialogue lines, mission text, codex entries.
- **AnimBP state machine layout** — the design decision _is_ which
  states exist and how they transition.
- **Material node graphs** for custom shaders (we're using Fab MIs
  so this isn't needed).
- **Sound design** — choosing which weapon sound matches which gun.

Everything else either ships in C++ or runs from the Python scripts
above.

## Patch 0.12 verification after the December 13 changes

Use a disposable QuickSave or back up your saves before exercising overwrite paths.
Repeat the save checks with **Use World Build Pipeline** on and off.

- [ ] Start Survival with an existing save. During the staged build, stop PIE before reveal. Confirm the original slot is unchanged. Repeat with Creative.
- [ ] Start again, finish loading, save and Continue. Check mode, seed, pack, Field Notes, villager trust and harvested resources. For a pre-v10 pack, fiber should teach Cordage.
- [ ] Try a bad test slot. Verify the HUD warning, disabled saves and unchanged file after quit. Failed manual QR_Load should leave the current village in place.
- [ ] On a test menu, use a missing gameplay map. The overlay should close and the menu should accept another click. In a paused game, a failed return to menu should leave Resume and Esc usable.
- [ ] Check successful travel separately in PIE and standalone. Only standalone uses MoviePlayer. Inspect the eight QRBoot stages and confirm input, damage and vitals return after reveal.
