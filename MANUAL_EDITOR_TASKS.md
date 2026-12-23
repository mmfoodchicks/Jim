# Quiet Rift: Enigma — Manual Editor Tasks

## After every pull

1. **Pull** (and `git lfs pull` if Git LFS did not run by itself):
   ```
   git checkout claude/unreal-cpp-blueprint-catchup-nGaRb
   git pull origin claude/unreal-cpp-blueprint-catchup-nGaRb
   ```
2. **Build** `QuietRiftEnigmaEditor / Development Editor / Win64` in Visual Studio 2022, with Unreal closed. If it fails, paste the Error List.
3. **Open the editor.** `Window → Output Log`, switch the input box from `Cmd` to `Python`, and paste:
   ```python
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_update.py').read())
   run()
   ```
4. **Restart the editor** when the summary says so (it does whenever a step ran).
5. **Play.** Main Menu → New Survival Game, or Play straight into `L_DevTest` (creative).

`run()` is safe to run again: a step whose sources did not change prints "up to date, skipped". One failing step does not stop the others. The last lines are the summary: done, skipped, failed with the reason, waiting for files, and "Left for you".

Nothing here was run in Unreal by Claude. `python3 Tools/Tests/test_editor_scripts.py` checks the scripts and tables offline (it replaces every editor call with a recorder), so the first real `run()` is still a test: paste the summary and any `[update] FAILED` block if something goes wrong.

### What `run()` does, in order

| Step | Group | What | Script(s) |
|---|---|---|---|
| `tables` | data | `DT_Recipes`, `DT_ResearchGraph`, `DT_MissionTemplates`, `DT_TechNodes`, the three armory tables, from the CSVs. Prints the reachability check (expect 0 unreachable). | `qr_import_datatables.run(overwrite=True)` |
| `directives` | data | `DT_LeaderDirectives` from the design sheet and its bindings | `qr_import_leader_directives.run()` |
| `prologue` | data | the eight prologue tables | `qr_seed_prologue_tables.run()` |
| `items` | items | imports new `SM_*.fbx`, makes an item definition for every mesh, every `DT_Items_Master.csv` row, every drop, the crude arsenal and the crash-entry tools | `qr_seed_items`, `qr_seed_master_items`, `qr_seed_drop_items`, `qr_seed_crude_arsenal`, `qr_seed_entry_tools` |
| `build` | data | `DT_BuildCatalog` (wall pieces, depot, farm plot, armory rack, 13 stations); makes `DT_NPC_Greetings` / `DT_LootTables` if missing | `qr_seed_data_tables.run()` |
| `ground` | art | scan library, `M_QR_Ground` + `MI_QR_Ground_*`, the Wildlands detail material. Does not paint the open level. | `qr_import_scan_textures.run(paint_level=False)`, `qr_wildland_surface.run()` |
| `art` | art | Codex packs in `Art/` → `/Game/Meshes/{Flora,Rocks,POIProps,Handheld}/SM_QR_*` | `qr_import_art_packs.run(biomes=False)` |
| `wildlife` | art | creature skeletons, clips and the `DA_QR_<species>` motion sets | `qr_wildlife_setup.run(motion=False, surface=False, materials=False)` |
| `pbr` | art | every mesh in `QR_PBR_Manifest.json`: mesh, textures, `M_QR_PBR` instances | `qr_apply_pbr_manifest.run()` |
| `characters` | art | dyeable clothes and skin for villagers, raiders and players | `qr_setup_characters.run()` |
| `biomes` | world | the 14 biome palettes and the per-biome fauna rules | `qr_seed_biome_profiles.run()`, `qr_seed_fauna_rules.run()` |
| `audio` | audio | prologue sounds into `/Game/QuietRift/Audio/Prologue`, cue paths rewired | `qr_import_prologue_audio.run()` |
| `testmaps` | maps | creates `L_MainMenu` / `L_DevTest` only when one is missing | `qr_create_test_maps.run(only=...)` |
| `dressing` | maps | sky, terrain, ground paint, scatter, nav mesh, starter village **on the level that is open** | `qr_world_dressing.everything()` |
| `ship` | maps | builds `/Game/Maps/L_Prologue_Ship` and leaves it open | `qr_build_prologue_ship.run()` |

The three `maps` steps never run from a plain `run()`.

```python
run(maps=True)                    # everything, then the map steps (open L_DevTest first)
run(only=["items"])               # one step; a group name works too: only="data"
run(only=["dressing"], force=True)  # naming a map step is asking for it; force redoes it
run(force=True)                   # ignore the up-to-date record
run(dry=True)                     # say what would run, change nothing
steps()                           # list the steps
```

- The first `run()` on a checkout does everything and takes a while (hundreds of FBX and texture imports, shader compiles). Later runs only do what a pull changed.
- The up-to-date record is `Saved/QRUpdate/stamps.json` (content hashes of each step's scripts and sources). Delete it, or use `force=True`, to start over. A step also runs again when an asset it makes has gone missing.
- A step says **waiting** when the C++ is not built (a `/Script/...` type does not load), a Fab pack is missing, or its source files are missing or are Git LFS pointers. It tells you the command that makes them.
- Stop Play before running it. Save your own open work first: the importers save the assets they touch.
- `dressing` refuses `L_MainMenu`, `L_Prologue_Ship` and an untitled level. It is recorded as done after one run, so a later `run(maps=True)` leaves a level you have edited alone.

### First time on a machine

- [ ] **Generate project files**: right-click `QuietRiftEnigma.uproject` → `Generate Visual Studio project files`.
- [ ] **Plugins** (Edit → Plugins), then restart the editor: Python Editor Script Plugin, Editor Scripting Utilities, Niagara.
- [ ] Steps 2–5 above, with `run(maps=True)` and `L_DevTest` open if the maps are not dressed yet.

---

## What a person has to do by hand

### Outside the editor

- [ ] **Git LFS.** FBX, PNG, JPG, zips and `QR_PBR_Manifest.json` are LFS files. `run()` reports "Git LFS pointers" when they were not pulled: `git lfs pull`.
- [ ] **Prologue sound**, once and whenever the synth script changes. From `D:\QuietRiftEnigma\Jim\QuietRiftEnigma`, in a normal terminal: `python Tools\AudioScripts\qr_synth_prologue_sfx.py`. It writes `Saved\QRPrologueAudio`. Then `run(only=["audio"])`. Until then the prologue plays with text only.
- [ ] **Blender is not needed.** The repo ships the final FBX. Run `Tools\BlenderScripts\regenerate_all_fbx.bat` or a `qr_build_photoreal_*.py` builder only after changing a generator. Optional exception: the wildlife graze / drink / rest clips are baked by Blender from inside the editor, see `qr_wildlife_setup` in the reference.
- [ ] **CSV edits.** Edit `DT_Recipes.csv`, `DT_Research.csv`, `DT_TechNodes.csv`, `DT_Items_Master.csv` in `Content\QuietRift\Data`, then `run(only=["tables", "items"])`. The numbers (`DT_ItemStats.csv`) and the sentence on an item's card (`DT_ItemText.csv`) are read as text at startup: edit and restart, no import. Never hand-edit the `DT_Recipes` / `DT_ResearchGraph` assets: the next import replaces them. `DT_Items_Master.csv` and `DT_ItemStats.csv` are also read by the game directly as files, so they take effect on the next editor start even without an import. The `qr_append_*.py` scripts are history (their rows are already in the CSVs); re-running one changes nothing.

### In the editor, once, when it applies

- [ ] **New creature skeletons** (2026-12-10 rebuild). If a machine still has the old wildlife assets, a plain import merges into the old skeleton. Once:
  ```python
  exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_wildlife_rigged.py').read())
  run(fresh=True)        # deletes each /Game/Meshes/WildlifeRigged/<species> folder, reimports
  ```
  then `run(only=["wildlife", "pbr"], force=True)` with `qr_update` loaded again.
- [ ] **"Blueprint Compilation Errors: ABP_QRPlayer" on Play.** `qr_repair_player_anims.py` → `run()`, then restart the editor. It unhooks `BP_QRCharacter` from the AnimBP (the C++ single-node idle / walk / run drives the third-person body). `run(reset_abp=True)` also backs the old graph up to `_Old/ABP_QRPlayer_OldDraft*` and rebuilds a clean shell. `fix_dog()` (interactive) opens the German Shepherd mesh and each anim so UE asks for the skeleton: answer **No** to "create a new Skeleton", pick `SKEL_Dogs_type1`; **Yes** + `SKEL_Dogs_type1` for each anim; Save All. `qr_update` never runs this, because it would also unhook an AnimBP you wired on purpose.
- [ ] **'missing skeleton' spam from MPMECH anims on editor start.** `qr_fix_broken_anims.py` → `run(delete=True)` deletes the pack's corrupt `MM_*_ANIM` sequences. Then open `ABP_QRPlayer` once and Compile.
- [ ] **Walk-through wrecks** after an art import, with Play stopped. `report()` only reads; `run()` re-imports meshes whose UCX hulls were dropped and sets Complex As Simple on walk-in wrecks, then reports again:
  ```python
  exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_check_art_collision.py').read())
  report()
  run()
  ```
- [ ] **Translucent `M_DustSpots` / usage-flag spam at the crash clearing.** In a freshly opened editor, before Play, only this line. It checks instancing and Nanite usage on the three installed QR PBR masters and `MM_Rocks`, saves only masters missing flags (the tracked `MM_Rocks.uasset` may show a local change), and does no level save or forest reseed:
  ```python
  import runpy; runpy.run_path(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_apply_pbr_manifest.py')["repair_scene"]()
  ```
  Check the Output Log for `[QRScene]` slot warnings or missing masters. Wait for shaders, restart the editor, check a fresh PIE run at the crash clearing and nearby ores. If usage warnings remain, copy the complete text including the usage name.
- [ ] **Old build catalogue copy.** Before 2026-12-10 the seeder wrote `/Game/QuietRift/Data/DT_BuildCatalog`, which the game never loads. Delete it if the `build` step prints "is an old copy the game never loads".
- [ ] **Sky look.** `qr_setup_sky.py` → `run()`. Exposure is bounded auto; `run(exposure_ev=-1.0)` is one stop darker. This edits and saves the open level.
- [ ] **Full-world dressing or the moving dressing bubble**, instead of the dev bowl: `qr_world_dressing.py` → `run_full()` (5 km zone, 500 m tiles), `run_full(playable_radius_m=8000.0, tile_m=800)`, or `enable_streaming()`.
- [ ] **Nature preview without saving the level.** Open `/Game/Maps/L_DevTest`, stop Play:
  ```python
  import runpy
  nature = runpy.run_path(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_photoreal_nature.py')
  nature["preview_dev"]()        # changes the open level, does not save it
  nature["resume_assets"]()      # instead: retry the four nature meshes after a mesh or clear-coat failure
  ```
  `preview_dev` keeps the floor geometry; check the basalt on `Floor_DevTest`, press Play, look for `DressingStreamer first tile fill` and material errors, and stop Play before saving or using Undo. `resume_assets` ends with `[nature] Assets ready. Open level unchanged.`; a Default Lit warning means the extra clear coat was unavailable.

### Maps

`L_MainMenu`, `L_DevTest` and `L_ProcTest` are in the repo. `run(maps=True)` covers a missing test map, the dressing of the open level and the prologue ship. Still by hand:

**L_MainMenu** (already loads + shows the menu widget)
- [ ] Add a backdrop static mesh (a crashed ship hull, distant
      mountain) — visible behind the menu widget.
- [ ] Set ambient color + post-process volume for mood.
- [ ] Optional: looping ambient track (SoundCue from Free_Sounds_Pack
      `Ambient_Wind_Loop_1` works).

**L_DevTest** (already has floor + bench + NPC + wildlife)
- [ ] `NavMeshBoundsVolume` covering the floor — without it the NPC AI
      can't path. The `dressing` step adds one (`qr_dev_test_dressup`);
      add or resize it by hand on any other map.
- [ ] Press P to verify nav mesh covers the playable area (green
      overlay).
- [ ] Drop more `AQRWorldItem` actors via the creative-browser
      (open with `\`` in PIE, click items).
- [ ] Optional: add a directional light + skybox for outdoor feel.

### Project Settings sanity check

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

### AnimBP state machine (deferred)

The game is first-person and the third-person body runs C++ single-node clips, so this is only needed when co-op third-person animation is worked on. Do not hook the AnimBP into `BP_QRCharacter` until it compiles (see `qr_repair_player_anims` above).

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

### DataTable contents that are written by hand

- [ ] **DT_BuildCatalog** (`/Game/QuietRift/Data/Build/DT_BuildCatalog`): optional tuning of DisplayName / MaterialCost per row. A rebuild (`qr_seed_data_tables.run(overwrite=True)`, or new wall meshes appearing) resets hand-tuned costs and tech gates to the script's defaults; lasting changes belong in `qr_seed_data_tables.py`.

**DT_NPC_Greetings** (`/Game/QuietRift/Data/DT_NPC_Greetings`)

- [ ] Open the table. 3 sample row keys.
- [ ] For each row, add Lines array entries: `(Speaker, Text)`.
- [ ] Text supports tokens: `{name}`, `{he}/{she}/{they}`,
      `{is}/{are}`, `{has}/{have}` — the pronoun library substitutes
      based on initiating player's identity.
- [ ] Optional: `NextNodeId` for multi-node conversations.

**DT_LootTables** (`/Game/QuietRift/Data/DT_LootTables`)

- [ ] Open. 3 tier row keys (LOW / MEDIUM / HIGH).
- [ ] Per row, add ItemRolls with weights summing to 1.0.

### Procedural world generation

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

### Things Claude cannot do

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

Everything else either ships in C++ or runs from `qr_update.run()`.

---

## Checks in Play

Cross items off with `[x]`. These are the checks Claude cannot do; the newest batches are first.

### The first look at everything since December 18 (in this order)

The build comes first: paste the Error List if there is one. After it `qr_update.py` `run()`, a restart of the
editor, `run(maps=True)` with `L_DevTest` open. The prologue ship map and the starter village have to be made again
because people and actors in them have new names. Each report has its own list; this is the short way through.

1. **Main menu.** New Survival, choose a difficulty and a look. Change two keys in the settings and give one of them the
   key of the other: they change places. [44](Audits/2026-12-22/44_player_side.md)
2. **The ship.** Talk to Umeh, put the bandage on, do a few of the fourteen stations well and one badly,
   sign off. [45](Audits/2026-12-22/45_the_ships_people.md)
   **The pod.** You wake lying down, F opens the lid. Kit, bandage, daylight, three flares.
   Quit in the middle, Continue. [34](Audits/2026-12-22/34_the_pod.md)
3. **The first camp.** Talk to three people, bring one in. The depot screen says how much water is left.
   [39](Audits/2026-12-22/39_water_homes_health.md), [40](Audits/2026-12-22/40_people_and_values.md)
4. **A wreck** more than 350 m away: a locked room, something to read, perhaps somebody waiting.
   [22](Audits/2026-12-22/22_wreck_rooms.md), [37](Audits/2026-12-22/37_notes_and_hits.md)
5. **A cave** with a torch (L). Dig until the roof creaks, put up a frame. [35](Audits/2026-12-22/35_caves.md),
   [36](Audits/2026-12-22/36_carried_light.md)
6. **A gun.** Reload loose rounds, fill a magazine in the pack, reload again. Lie down with Z and shoot.
   [16](Audits/2026-12-22/16_aiming.md), [44](Audits/2026-12-22/44_player_side.md)
7. **Building.** Two floors with stairs, somebody's bed upstairs, a timber wall swapped for a stone one.
   [42](Audits/2026-12-22/42_building_and_upkeep.md)
8. **A night** with a raid. Shut the gate, read the report in the morning. A raider who gives up.
   [23](Audits/2026-12-22/23_base_defence.md), [41](Audits/2026-12-22/41_camps_with_people.md)
9. **Another camp.** Talk at the gate, trade, take a contract. Later one that shoots at sight.
   [17](Audits/2026-12-22/17_camps_trade_endings.md), [27](Audits/2026-12-22/27_missions.md)
10. **Two depots** and a supply run between them. Sow something you have never eaten. [43](Audits/2026-12-22/43_routes_crops_places.md)
11. **A second player.** Go down and be helped up, sleep together, trade an item back and forth.
    [29](Audits/2026-12-22/29_coop_and_saving.md)
12. **A controller,** once through the menus, the pack and the build menu.

### Electric power and colony studies (December 22)

Code is in, not compiled in Unreal and not played. After `run()` (it adds seven `PL_*` rows to the build table):

1. Research **Power Engineering Tier 2** (needs an Inverter Module from a wreck). The build menu then lists seven pieces under **Power**.
2. Place a **Fuel Generator** within 12 m of an Electronics or Chem Bench. Before fuel, the bench panel reads "Power: No power" and a queued recipe waits. Aim at the generator and press F with charcoal in the pack: the prompt reads "running", the panel reads "Powered", the recipe runs.
3. A Grinder, Machine Bench or Armory Bench in reach reads "Running 25 % faster on power" and still works with the generator off.
4. Put more benches to work than 3 kW covers: the panel reads "Brownout (N % ...)" and recipes slow down. A Floodlight Post goes dark under 60 %.
5. Add a **Battery Bank**: the generator charges it, and with the generator switched off (F with no fuel in the pack) the benches keep running until it is empty.
6. A **Power Relay** 25 m away carries the line to a second bench group.
7. A **Solar Array** makes power by day only; a **Wind Spire** day and night.
8. Save, quit, Continue: fuel, battery charge and switched-off pieces come back.
9. With a second player joined: the guest sees the same prompts and panel lines, and their F fuels and switches pieces.
10. Research Bench, **Studies** tab: pay for a level of Crafting Efficiency, watch the bar fill, and the same recipe takes 5 % less time afterwards. The guest sees the level too.

### VERA assistant (December 18)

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

### Hands, hotbar, harvest and wreck collision (December 18)

- [ ] Close Unreal, pull the shared branch, regenerate project files and build **QuietRiftEnigmaEditor / Development Editor / Win64**. If it fails, paste the Error List. This batch is uncompiled.
- [ ] Wreck collision: run the `qr_check_art_collision` step under "by hand" above first.
- [ ] In Play at the First Impact pods and torn hull, open the console (`) and run `qr.DiagnoseWrecks 60`. Copy any `[QRDiag] WALK-THROUGH` or slot lines from the Output Log. Walk into solid panels, through openings and up stairs. Check that doorways and loot stay reachable.
- [ ] Movement: run `qr.DebugLocomotion 1`. Green = velocity, blue = facing, red = mesh forward. Walk backward past animals, villagers and the dog; nobody should play a forward walk while backing up. Lure a predator into water, then step out of reach. It should log `[QRChase] ... stops chasing` and go back to wandering, not sway. Check that juveniles stay near the herd.
- [ ] Hotbar: open the inventory (I), hover an axe in the backpack and press 2. Close it and press 2: the pick lowers out of view, then the axe comes up, about 1 s in total. Scroll fast across several slots, re-press the slot in hand mid-swap, and fill the pack. Nothing should be lost or duplicated; a full pack shows "No room to stow". Scroll inside a menu: the held item must not change.
- [ ] Harvest: hold left click on a tree with an axe. "Chopping n / N", then "Timber!" and the trunk falls away from you once. Try a pick on rock, a miss, the wrong tool (jolt, "Wrong tool"), and F with bare hands (twigs, pebbles). Watch the wear bar on the slot drop with each contact.
- [ ] Rock and blade (fixed December 21): a pick on a rock chips stone and never says "Timber!". F on a rock gives stone, not twigs. A flake strips bark but leaves a tree's last charge for the axe, and doesn't reset "Chopping n / N".
- [ ] Chase (fixed December 21): stand on a wreck deck until a predator gives up. It should wander off, not flee. Drop down beside it and it should come for you again. Hit one and it may flee.
- [ ] Hold something that isn't on the quick bar: G drops it, and a gun shows its ammo.
- [ ] Co-op: a second player should see your item in hand, the swap dip and the swing arc. Test a client swinging and swapping.
- [ ] Co-op inventory (fixed December 21): as the guest, equip, take off, move, rotate, split, sort, destroy and drop from the grid. Each should stick, and the host should be able to pick up what the guest dropped.
- [ ] Codex's Field05 tools and litter, plus its Glassbark surface revision (Shelf02): both come in with the `art` step of `run()`.
- [ ] In Play: equip the stone pick and the flake. Check the hold, the size in hand and on the ground, and that the axe is still the old mesh. Walk through the litter patches; twigs and pebbles should still be visible. Swap tools and watch the gold line over the slot fill as the tool comes up.

### Art, villagers and nature (December 10–18)

- [ ] Hold a rifle, an axe, a canteen and a ration. Each should sit in the hand at real size, because the Grip socket drives the hold. Spawn wildlife and confirm the walk/run gait plays and the death collapse fires.
- [ ] Codex art: from the next new game it appears in the crash clearing (wreck, forest, First Impact cradle and cases, creek banks), the two hero wrecks, Ring B on Galley crash sites, Bore Eight beside the first Razorstone Ridge, Glassbark / Lattice Bulb / Rustcap bodies, stick and pebble pickups, and biome scatter. `qr.CodexArt 0` in the console (before starting a game) switches back to the older meshes for comparison.
- [ ] Wade past a creek bank and cross the ford; watch a grazer reach the water; walk Ring B and Bore Eight (nav, stairs, frame time); see whether pebbles are easy enough to spot.
- [ ] Villagers: each dressed person logs `[QRCast] <name> dressed as <uniform> ...`. Villagers dye by job, raiders wear black. Feminine survivors stay on the Quinn mannequin until a feminine kit is imported (see AI_HANDOFF.md). If `characters` is "waiting", the QuantumCharacter pack is missing and they wear the pack's own colours.
- [ ] Ground: it reads as dark basalt grit at every distance, with no visible repeat grid from a hill top. Hill flanks turn to rock. Grass leans one way (+X wind). Leaves glow when back-lit. Pressing F on any plant that looks like a species harvests it (saplings are dressing only).
- [ ] Check Ferric Bloom, Glassbark, the sapling and the basalt boulder in the mesh editor after shaders finish.

> The `LogStaticMesh: nearly zero tangents/normals` warnings on some
> meshes are **non-fatal** — UE recomputes tangents (MikkTSpace) on import.

### First Impact forest playtest (worldgen v2)

- [ ] Close Unreal. Back up any QuickSave you want to keep before testing New Game. A normal save or autosave in a new world can replace it. Pull the shared branch, regenerate project files and build **QuietRiftEnigmaEditor / Development Editor / Win64** with UE 5.7. The runtime procedural mesh plugin is enabled in the project. Leave the optional Landscape preview off.
- [ ] For an installation with the nature import already complete, go straight to **Main Menu → New Game → Survival**. No Python required. Direct PIE can resume the previous slot. Old v0/v1 worlds retain the original ground. No need to save the earlier unsaved nature preview for this feature.
- [ ] Look for `[QRClearing]` terrain, collision, canopy and understory lines, `close grazers` and any `[QRWreck]` warnings. Check the pods and smoke to the left of the initial view, grazing meadow ahead, working water source and bare-hand twigs. Verify the villagers keep moving after 90 seconds during daylight. Check for `fell for 30 s`.
- [ ] Walk up a ridge and back. Verify tree collisions near camp, nav paths, terrain seams, material quality, frame time, and that avoiding solid trees works. Check the ground at both major wrecks. The local patch alone cannot extend the 8 km floor to all worldgen markers.
- [ ] Save via the pause menu after harvesting a tree and moving onto a hill. Continue and compare seed, ground elevation, pod positions and harvest state. Test a pre-v2 backup separately. Also check the synchronous bootstrap, client joins and packaged asset inclusion before release.

### Smoke tests (after every change)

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

### Patch 0.12 verification after the December 13 changes

Use a disposable QuickSave or back up your saves before exercising overwrite paths.
Repeat the save checks with **Use World Build Pipeline** on and off.

- [ ] Start Survival with an existing save. During the staged build, stop PIE before reveal. Confirm the original slot is unchanged. Repeat with Creative.
- [ ] Start again, finish loading, save and Continue. Check mode, seed, pack, Field Notes, villager trust and harvested resources. For a pre-v10 pack, fiber should teach Cordage.
- [ ] Try a bad test slot. Verify the HUD warning, disabled saves and unchanged file after quit. Failed manual QR_Load should leave the current village in place.
- [ ] On a test menu, use a missing gameplay map. The overlay should close and the menu should accept another click. In a paused game, a failed return to menu should leave Resume and Esc usable.
- [ ] Check successful travel separately in PIE and standalone. Only standalone uses MoviePlayer. Inspect the eight QRBoot stages and confirm input, damage and vitals return after reveal.

---

## Script reference

Every `Tools/EditorScripts/qr_*.py`. Load one with the same `exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\<name>.py').read())` line, then call the function shown. Pasting `<full-path>` literally throws `OSError: [Errno 22] Invalid argument`.

Careful: most of these end with `if __name__ == "__main__": run()`, and the Python console runs them as `__main__`. So the `exec(...)` line alone already runs `run()` with defaults, and the `run()` typed after it runs it a second time. That is harmless for the scripts that skip what exists, and slow for the ones that reimport. `qr_create_test_maps.run()` deletes and remakes `L_MainMenu` and `L_DevTest`; since 2026-12-22 loading that file only makes a map that is missing, and remaking needs an explicit `run()`. `qr_update` loads each script under its own name, so nothing fires on load.

"In `run()`" = `qr_update.run()` calls it. "Level" = it changes the open level or a map.

### Current

| Script | Call | In `run()` | Level | What |
|---|---|---|---|---|
| `qr_update` | `run()` | — | only with `maps=True` | the one button (top of this file) |
| `qr_import_datatables` | `run(overwrite=True)` | tables | no | CSV → DataTables. Converted CSVs go to `Saved/QRDataTables` (was `Content/.../_generated`). `python3 qr_import_datatables.py --check` is the offline dry run. |
| `qr_import_leader_directives` | `run()` | directives | no | `DT_LeaderDirectives` + the coverage report in `Audits/2026-12-21/` |
| `qr_seed_prologue_tables` | `run()` | prologue | no | prologue tables; refills each from its file |
| `qr_seed_items` | `run()` | items | no | FBX import + item definitions. `run(rebuild_meshes=True)` reimports every static mesh the PBR manifest does not own. `run(with_icons=True)` renders icons with a temporary capture rig in the open level. |
| `qr_seed_master_items` | `run()` | items | no | a definition for every `DT_Items_Master.csv` row without one |
| `qr_seed_drop_items` | `run()` | items | no | definitions for drops, harvests and wreck loot. `run(overwrite=True)` once fixes categories made before the category fix. |
| `qr_seed_crude_arsenal` | `run()` | items | no | melee, bows, shields, metal blades, armour definitions |
| `qr_seed_entry_tools` | `run()` | items | no | the five crash-entry tools |
| `qr_seed_data_tables` | `run()` | build | no | `DT_BuildCatalog` and the two sample tables. `run(overwrite=True)` rebuilds the catalogue and **resets hand-tuned costs and tech gates**. |
| `qr_import_scan_textures` | `run(paint_level=False)` | ground | only with `paint_level=True` (its default) | scan library, `M_QR_Scan`, ground materials |
| `qr_ground_materials` | `run(paint_level=False)` | via ground | only with `paint_level=True` | `M_QR_Ground`, `MI_QR_Ground_*`, biome landscape materials |
| `qr_wildland_surface` | `run()` | ground | no | `M_QR_Wildlands_Detail`; keeps an existing one |
| `qr_import_art_packs` | `run()`, `run(packs=["Shelf01"])`, `run(biomes=False)` | art | no | Codex packs from `Art/`; unpacks to `Saved/QRArtPacks` |
| `qr_wildlife_setup` | `run()` | wildlife (without the Blender bake) | no | skeletons, clips, motion sets. `run()` with defaults also runs Blender in the background to bake graze / drink / pounce / rest / sleep / feed clips into `Saved/QRWildlifeMotion` (log: `Bake.log` there). |
| `qr_import_wildlife_rigged` | `run()`, `run(fresh=True)` | via wildlife | no | imports `SK_<species>.fbx`. `fresh=True` deletes each species folder first (needed once for the 2026-12-10 skeletons). Its class-default stamping lasts for the session only; the saved motion sets are what the game loads. |
| `qr_apply_pbr_manifest` | `run()`, `run(only='wildlife_rigged')`, `repair_scene()` | pbr | no | manifest meshes, textures, materials |
| `qr_setup_characters` | `run()`, `run(force=True)` | characters | no | writes only under `/Game/QuietRift/Characters/Materials` |
| `qr_seed_biome_profiles` | `run()`, `run(codex=False)` | biomes | no | 14 `BP_<Biome>` profiles; never deletes one |
| `qr_seed_fauna_rules` | `run()` | biomes | no | `FR_<Biome>` fauna rules |
| `qr_import_prologue_audio` | `run()` | audio | no | needs `Saved/QRPrologueAudio` |
| `qr_create_test_maps` | `run(only="menu")`, `run(only="dev")`, `run()` | testmaps, only for a missing map | **`run` deletes and remakes the map** | loading the file only makes a missing map |
| `qr_world_dressing` | `run()`, `run_full()`, `everything()`, `enable_streaming()` | dressing | yes, saves it | sky + nav + biomes + terrain + scatter; `everything()` adds the village |
| `qr_setup_sky` | `run()`, `run(exposure_ev=-1.0)` | via dressing | yes, saves it | sky, sun, exposure volume |
| `qr_terrain_devtest` | `run()` | via dressing | yes | rolling hills from half-buried spheres |
| `qr_dev_test_dressup` | `run()` | via dressing | yes | nav mesh volume, spawner, dev props |
| `qr_spawn_starter_village` | `run()`, `run(count=20)` | via dressing | yes | brain-driven colonists and the dog |
| `qr_assign_npc_appearance` | `run()` | via the village | no | mannequin mesh + clips on the NPC class defaults |
| `qr_build_prologue_ship` | `run()`, `run(rebuild=False)` | ship | makes and opens `L_Prologue_Ship` | `python3 qr_build_prologue_ship.py --check` checks the layout offline |
| `qr_photoreal_nature` | `run()`, `run(dress=False)`, `resume_assets()`, `preview_dev()` | no (its parts are) | `run()` dresses and saves; `dress=False` does not | the nature pass as one call |
| `qr_check_art_collision` | `report()`, `run()` | no | no | wreck collision report and repair |
| `qr_repair_player_anims` | `run()`, `run(reset_abp=True)`, `fix_dog()` | no | no | see "by hand" above |
| `qr_fix_player_start` | `run()` | no | yes | moves or adds the PlayerStart when you spawn under the floor |
| `qr_generate_heightmap` | `run_start()` via `runpy` (see its header) | no | no, unless `import_to_level=True` | Landscape import files from the worldgen seed |
| `qr_create_proc_world_map` | `run()` | no | makes `L_ProcTest` | procedural test map |
| `qr_setup_survival` | `run()` | no (covered by tables + items) | no | older one-button for the primitive tier. `run(replace_rows=True)` rewrites the primitive rows from the script. |
| `qr_audit_fabs`, `qr_catalog_fab_levels`, `qr_catalog_mannequin_anims` | `run()` | no | no | read-only listings |

### History: rows already in the CSVs

Run from a shell, not Unreal. Each is a no-op now; `Tools/Tests/test_editor_scripts.py` fails if one would change a row.

`qr_append_crude_arsenal_recipes`, `qr_append_entry_tool_recipes`, `qr_append_refine_recipes`, `qr_append_water_recipes`, `qr_append_primitive_survival`, `qr_append_medical_combat`, `qr_append_crop_mutation`, `qr_append_recipe_balance`.

### Old or risky: do not run without reading them first

| Script | Why |
|---|---|
| `qr_repoint_fab_packs` | Written for the pre-June layout (`/Game/Fabs/<Pack>` moved to `/Game/<Pack>`). Today `/Game/Fabs` holds only `LED_Generator` and `StampIt`, which belong there; this would move them. |
| `qr_wire_fab_packs` | Companion of the above; edits material slots **inside Fab packs**, which are now read-only. |
| `qr_assign_fab_materials` | Puts a Fab material on `/Game/Meshes` meshes with empty slots. With `force=True` it overwrites the photoreal materials from `pbr`. |
| `qr_route_fab_meshes` | Fills empty item meshes and build rows from Fab packs; superseded by the photoreal meshes. Only fills empty slots. |
| `qr_build_qr_materials` | The flat-colour material library from before the PBR pass. Skips manifest meshes; still usable for a mesh left grey. |
| `qr_crystalline_flora`, `qr_add_wind_sway` | Inject emissive / wind nodes into flora material graphs. The foliage master `M_QR_PBR_Foliage` already has wind; these only matter for older flora materials. |
| `qr_create_anim_blueprint`, `qr_wire_anim_blueprint`, `qr_create_player_blueprint` | The player body runs C++ single-node clips and `BP_QRCharacter` is in the repo. `qr_create_player_blueprint.run(with_anim_bp=True)` hooks the AnimBP back in: only once it compiles. |
| `qr_retarget_anims_to_mannequin`, `qr_unify_mannequin_anims` | One-time anim library preparation; only for a new anim pack. |
| `qr_fix_broken_anims` | `run(delete=True)` deletes assets (the corrupt MPMECH anims). |
| `qr_purge_broken_cues` | `run()` is a dry run; `run(dry_run=False)` deletes Fab sound cues whose wavs are missing. |
