# Quiet Rift: Enigma — Claude session pointer

Read [AI_HANDOFF.md](AI_HANDOFF.md) first for current work, test results and outstanding checks.
Use [DESIGN_COVERAGE.md](DESIGN_COVERAGE.md) and Tools/audit_design.py under QuietRiftEnigma to check the source documents, including nested handoffs, before marking a design task complete.
UE 5.7 first-person survival sim. Solo/co-op, 64km finite world on a Jovian
moon (2057 crash). C++ heavy — Blueprints are subclassable but the project
plays without WBP authoring because every widget is built in C++.

**If you're a fresh session: read this file, then `SYSTEM_COHESION_AUDIT.md`
and `GDD_IMPLEMENTATION_STATUS.md` before touching code.** Don't make the
user re-explain the project.

**2026-12-10 two-model audit:** `Audits/2026-12-10/` — per slice, Opus
audits (`NN_<slice>_opus.md`), ONE Fable agent reviews (`_fable.md`),
the two reconcile (`_agreed.md`), Opus implements, Fable signs off the
diff (`_diff_fable.md`). User decisions: `00_user_decisions.md`.
**Agents (user, 2026-12-23 ~20:55 UTC, replaces every earlier rule):** the main
session and one Fable agent that only reviews. The user pays for every agent; no
fan-outs.
**The code is done (2026-12-23 ~21:20 UTC) and the work is PAUSED:** "Go ahead and
finish the code. Only, pause there." Open are build errors and what the user finds in
play. Art, terrain and ATLAS start only when the user says so; the art directive
below then gives the number of agents.

**Decisions (user, 2026-12-23 ~16:46 UTC):** "do all recommended changes but log
them for me to review them and then make the decision later". Make the recommended
change, don't stop to ask, and write a line in `DECISIONS_FOR_REVIEW.md`: what it
was, what it is now, where to change it back.

**Writing (user, 2026-12-23): anything a player reads, every name and every line
of dialogue follows `Docs/Writing/No_AI_Tells_Directive.md`.**
Read the No AI Tells directive before you write or edit anything. It overrides any
other style note it conflicts with. Before you show me a draft, run the revision
pass in section 9 and fix what it finds. Don't tell me a draft is clean unless you
ran the pass.
- `python3 Tools/TextAudit/read_text.py` (in QuietRiftEnigma) counts, `--find`
  lists, `--names` finds default names, `--against DIR` shows old beside new.
- No new named character without the user. Chosen by the user: Director Graeme
  Imrie (was Voss), the ship's crew in `PROLOGUE_DESIGN.md` 2, the moon Semele
  (was Tharsis IV). Name lists: starter village in `qr_spawn_starter_village.py` (eleven of
  them again in `QRGameMode.cpp`),
  later arrivals in `QRCampRules.h` (names both women and men have), the creator's
  in `QRLookRules.h`. No name is in two of them.
- The sentence on an item's card is in `DT_ItemText.csv` (read as text at startup).

**2026-12-22 core gameplay pass:** `Audits/2026-12-22/01` … `33`, one
report per area with what changed, what is open and a PIE check list.
**Direction (user, 2026-12-22, repeated 2026-12-23): code the whole game before
any more art. No models, no textures, no Blender, not even a check render: it
"absolutely kills our usage".**
**Art directive (user, 2026-12-23 ~16:08 UTC), for when ALL the code is done:** two
Opus, the main session included, make the models, photorealistic. First look for a
repo or free pack that has what is needed and works with the game (licence checked,
credited in `ART_CREDITS.md`), and edit it to fit; only if there is none, make it in
Blender or with whatever service it takes. One Fable agent is REVIEW ONLY: it looks
at the models and checks looks, physics and hit boxes, and edits nothing.
What is left to write is in `CODE_BACKLOG.md` (tick a line in the commit
that closes it); every missing model or sound goes into `ART_NEEDED.md`
with its stand-in. ATLAS is parked
too; the prologue, farming and leader missions stay in. Codex is offline:
art and code are both Claude's.

**2026-08-09 full-game deep audit:** `FULL_GAME_AUDIT_2026-08-09.md` —
16-slice static playthrough; five fix batches landed (audit A–E commits).
Read its §G for what's fixed and what's still open (four slices never
audited: worldgen/dressing, missions/logistics, data-table integrity,
editor-scripts/smoke — re-run those first when resuming audit work).

---

## World canon (set 2026-05-24, Tyson-defensible)

Player is on **Semele**, a **fictional larger Jovian moon** at roughly Callisto's
orbital distance (~1.88 million km from Jupiter). Earth-mass, breathable
N₂/O₂ atmosphere (geological replenishment + retention), **outside
Jupiter's main radiation belt** so long-term habitation is plausible.
This is what justifies:

- **Earth-like blue sky** (Rayleigh scattering of N₂/O₂ molecules works
  the same anywhere). Dimmer than Earth (~1/27 sunlight at 5.2 AU)
  but still blue.
- **Jupiter ~4° in sky** (8× our Moon) — dramatic but not a 12° giant
  like Europa's view. Cream-tan banded.
- **"Jovianlight"** at night when Jupiter reflects sunlight onto the
  surface (~500× brighter than our full moon).
- **Crystalline flora/fauna** — high mineral content, silicate-
  reinforced organic tissues. Leaves are prismatic cellulose with
  crystalline light-pipe veins (look like stained glass, function
  like normal leaves). Don't try to justify the chemistry too hard.
- **Sun ~2,800 lux peak** in QRSkyManager defaults (1/27 of Earth's
  ~75,000), bounded auto-exposure in the QR_Exposure PostProcessVolume
  handles the dynamic range.
- **O₂ HUD hides when full** — atmosphere is breathable so the meter
  only appears in caves, underwater, or hazard zones.

Other planets (Saturn, Uranus, etc) would render as bright/faint
stars in the sky from this distance, not as resolved disks — belongs
on the SkyAtmosphere's star field if added.

---

## Working branch

**`claude/unreal-cpp-blueprint-catchup-nGaRb`** — the long-running dev
branch since 2026-12-10 (it carries all of the old
`claude/unreal-cpp-blueprint-project-0F07i` history plus the 2026-12-10
audit). All work lands here by default. Do not push to `main`, do not open PRs, do
not switch branches without the user explicitly saying so.

The harness may put new sessions on a fresh `claude/*` branch — switch back
to the dev branch unless the user says otherwise.

### Pulling the latest work to your local machine

After Claude pushes commits, pull them into your local UE project with:

```
git checkout claude/unreal-cpp-blueprint-catchup-nGaRb
git pull origin claude/unreal-cpp-blueprint-catchup-nGaRb
```

If git refuses because of local editor-generated changes, `git stash`
before the pull and `git stash pop` after. The SessionStart hook prints
these same two lines at the top of every session.

---

## Local paths on the user's machine

Use these literal paths when handing the user commands — don't reach
for `<Project>` placeholders, the user has to substitute them by hand
and it gets old. Repo root:

```
D:\QuietRiftEnigma\Jim
```

Common subpaths:

- Editor Python scripts: `D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_*.py`
- Blender scripts:       `D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\BlenderScripts\qr_*.py`
- Regenerate-all .bat:   `D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\BlenderScripts\regenerate_all_fbx.bat`
- Blender install:       `C:\Program Files\Blender Foundation\Blender 5.1\blender.exe`

UE Python console one-liners the user reaches for often (paste verbatim):

**After every pull and build, one button for all data, items and art**
(skips what has not changed; restart the editor afterwards;
`run(maps=True)` also dresses the open `L_DevTest` and builds the
prologue ship map; `run(dry=True)` only says what it would do):

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_update.py').read())
run()
```

Single steps, when only one thing is wanted:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_items.py').read())
run(rebuild_meshes=True)
```

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_setup_sky.py').read())
run()
```

Exposure is BOUNDED AUTO (histogram, EV −2…14, matching the player
camera), so day and Jovianlight night both read. `exposure_ev` is a
bias in stops on top of it: 0 = neutral, + = brighter, − = darker:

```
run(exposure_ev=-1.0)   # one stop darker than neutral
```

Add rolling hills (half-buried engine spheres — no Fab dependency) to
the currently-open dev map so wildlife gravity / slope-conformance has
something to climb:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_terrain_devtest.py').read())
run()
```

**Dress the dev map with real Fab content** in one button — biomes,
landscape material, rock material on the hill domes, four scatter
actors that paint the playable bowl with ScifiJungle plants +
Rock_Collection_04 boulders:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_world_dressing.py').read())
run()
```

For a **full worldgen-tiled dressing** (uses UQRWorldGenSubsystem to
pick the right biome profile per cell across a configurable playable
radius — every tile knows which biome it sits in and scatters
accordingly):

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_world_dressing.py').read())
run_full()                                      # default 5km zone, 500m tiles
run_full(playable_radius_m=8000.0, tile_m=800)  # 16km zone, larger tiles
```

**Dyeable clothes for the photoreal villagers** (once; without it they
are still dressed, in the QuantumCharacter pack's own colours):

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_setup_characters.py').read())
run()
```

**Import Codex's art packs** (Art/Forest, Art/Crash) into /Game/Meshes and
re-seed the biome palettes with them; the clearing, creek banks, hero wrecks,
Ring B, Bore Eight, harvestable plants and ground pickups pick them up
(`qr.CodexArt 0` = old meshes):

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_art_packs.py').read())
run()
```

**Spawn a starter village** of brain-driven NPCs (wander / work /
sleep / socialize / flee on raid alarm):

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_spawn_starter_village.py').read())
run()             # 8 colonists in a 40 m ring around origin
run(count=20)     # bigger settlement
```

**Fresh-checkout one-button** — sky, nav, biomes, terrain, materials,
scatter, AND the starter village in one call:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_world_dressing.py').read())
everything()
```

---

## Read-first docs (project state lives in these, not in your head)

1. `SYSTEM_COHESION_AUDIT.md` — every system: file paths, integration
   points, data-flow diagrams, known gaps, input map. Source of truth for
   "does X exist and how is it wired?"
2. `GDD_IMPLEMENTATION_STATUS.md` — full GDD ↔ code cross-reference with
   ✅ / 🟡 / 🔧 / ❌ per system. §N lists the 10 biggest open gaps in
   priority order (worldgen pipeline, AI BTs, hauler logic, mission
   generator, codex aggregator, etc.).
3. `MANUAL_EDITOR_TASKS.md` — what humans must do in the editor that
   Claude cannot automate (AnimBP state machine, DataTable field content,
   NavMesh volume placement, plugin enable).
4. `PROCEDURAL_WORLD_PLAN.md` — worldgen pipeline + Fab pack roles.
5. `QuietRiftEnigma/GAME_OVERVIEW.md` — design vision + lore.
6. `GDD_Dictionaries/` — canonical .docx/.xlsx design docs (Master GDD
   v1.3 / v1.5, Visual World Bible, Mission & Leadership Bible, etc.).
   **Read-only — never modify.** Reference if a status doc is ambiguous.

When updating any of these docs, keep them current — they're how the next
session catches up.

---

## Module layout

```
Source/
  QRCore               — types, gameplay tags, math
  QRItems              — UQRItemDefinition, inventory, world items
  QRSurvival           — vitals, weather
  QRLogistics          — routes, stations
  QRCraftingResearch   — crafting, research, micro-research
  QRColonyAI           — NPCs, leaders, Vanguard colony
  QRCombatThreat       — weapons, Niagara FX, satellite outpost (raid party AI lives in the game module)
  QRSaveNet            — save game system + save types
  QRUI                 — (placeholder; widgets live in main module)
  QuietRiftEnigma      — game module, pulls from all others
```

Cross-module deps are one-directional (game module → other modules, never
the reverse). Keep it that way.

---

## Code conventions

- **Commit messages** use a short scope prefix:
  - `qr_game_mode: split ternary that confused TSubclassOf<APawn>`
  - `Add qr_audit_fabs.py — comprehensive Fab pack inventory`
  - `Fix held-mesh scale, creative hotbar wildlife equip, broken-cue purge API`
- **UE 5.7 Python has API drift** — `Package.set_dirty_flag` is gone,
  `TSoftClassPtr` setter wants a loaded Class not a SoftClassPath, bool
  UPROPERTYs drop the `b` prefix in Python. Check recent commits for the
  pattern when something errors.
- **Programmatic UMG**: every widget is constructed via `WidgetTree` in C++
  so the project plays without designer WBP authoring. Designer can
  subclass to swap in polished WBP_ later.
- **Save lifecycle**: `AQRGameMode` autosaves on BeginPlay (load),
  Logout, EndPlay, and every 3 min once it is calm: never in a fight, just
  after a blow or mid item move (`QRAutosaveRules.h`). Shutdown paths (EndPlay, Logout,
  Quit to Desktop / Menu) use the synchronous `QuickSaveBlocking`.
  Autosaves go in turn to `QuickSave_auto1` … `_auto8`; the pause menu's Save,
  leaving and quitting write `QuickSave` and its copy `QuickSave_bak`. Main menu
  Continue takes the newest whole file of them all (`UQRSaveGameSystem::LoadNewest`),
  "Older saves" loads any other. A label behind each file carries turn, day, hour,
  place and check sum (`QRSaveShelf.h`).
- **The day clock**: `GetDayProgress()` 0 = **sunrise**, .25 noon, .5
  sunset, .75 midnight. The day number turns at sunrise; night is
  progress > .5; a new world starts at sunrise of day 1. Hours come from
  `QRWorldClock::HourOfDay` (sunrise = 06:00). Never read progress as
  time since midnight. A game day is 1200 real seconds.
- **Item numbers (2026-12-22)**: weight, size, stack, durability, armour,
  food and pack sizes come from `Content/QuietRift/Data/DT_ItemStats.csv`,
  read as text at startup. It wins over every item asset. Edit the row,
  restart the game; no reimport. `Tools/Tests/test_item_stats.py` checks it.
- **Boot diagnostics (2026-12-11)**: every big one-shot boot step
  logs `[QRBoot] begin X` / `[QRBoot] X took N ms`, flushed to disk
  (`QRBootLog.h`, `FQRBootScope`). After an editor hang, the last
  `begin` with no `took` in the renamed `QuietRiftEnigma-backup-*.log`
  names the stuck step. Never put a scope in a per-tick path.
  Worldgen fauna is budgeted to the level's real ground (probe traces)
  and spawned 24/frame; wildlife nav invokers start off and wake near
  the player. The main menu travels by long path (`/Game/Maps/...`).
- **Save extension rule** (since save v2, 2026-06-11; v3 2026-08-09
  added colonist roles + hotbar; v4 2026-12-10 added ground items
  (`AQRWorldItem`) + world size; v5 2026-12-10 added faction camp sims;
  v6 2026-12-10 colony piece state + leader; v7 2026-12-10 worldgen
  version + remnant study cooldowns; v8 2026-12-10 research (known
  reference parts, paid supply), bench queues + research project,
  mission targets, starter-workbench flag; v9 2026-12-10 canteen water
  + loaded rounds per item instance, survival/creative flag (pre-v9 →
  creative); v10 2026-12-11 villager recruitment (bRecruited, Rapport,
  need) on `FQRNPCSaveData` (pre-v10 → recruited), v11 2026-12-15
  colonist specialty, leadership, trials, housing, instability, lamps and salvage
  (pre-v11 → take the saved job as the best available specialty), v12 2026-12-15
  work packs, delivery credit, per-job XP, office priorities and blockers,
  wall progress and condition (older walls are finished and sound),
  v13 2026-12-15 shared crew directives, reserve milestones, unique wall IDs and timed timber priority,
  v14 2026-12-18 NPC looks (`AppearancePreset/Seed/Body` on `FQRNPCSaveData`; pre-v14 → the look
  the name gives), v15 2026-12-18 hotbar slot instance GUIDs (`HotbarSlotGuids`; pre-v15 → match
  by item id), v16 2026-12-22, one batch, still open (add to its step, no
  v17 until it has shipped): colonist morale, mission ages, dead camp
  leaders, guest characters, a `_bak` file per slot, the hour and place shown in
  the list of saves, stock wishes, storm days and what anybody has studied
  (`FQRWorkOrders`), mounted guns, crop bed exposure and
  farmer hands, leader directives, tamed mounts, station fuel, bench roast
  spoilage, wildlife kill memory, fitted gun parts, rack kits, stored
  power, story record, everybody's map and scouts, sleds, pack loads,
  colonist wounds, the weather and what it took from each bed, the clock as
  a double, food knowledge, predators, defence and spoils, colonist
  tiredness, pens, herds and the dog, side quests, contracts of other camps
  (what was agreed, when each camp last asked), Remnant sites with holders,
  leads and the Root Cause ending, caves (roof, frames, falls), people who leave together, their camps and
  the end of a colony (`Legacy`), printer stabilizer and what a job has
  already taken (`CraftPaid`), difficulty, wrecks
  picked clean, the capital's patience, water and homes of the camp, camp
  fever, people found, studies on offer, strain of the heads (`CampLife`,
  `FQRColonistCareer`), casks (`FQRBuildableSaveData::Camp`), wear of
  machines, prisoners (`Captives`), routes (`Routes`), camps and posts that
  move (`CampMoves`), trial beds, strokes in half-chopped trees and half-butchered
  bodies, scouts' storm hours, the look and identity of host and guests, an
  end marker as the last field
  (a file without it was cut short: load the `_bak`) —
  hotbar, ground-item, camp, world, remnant, guest, fauna, mount, sled, map,
  weather, story, neighbour, predator, food-knowledge, defence, pen, herd, dog,
  quest, Remnant-site, cave, legacy, level-bench and carcass capture live in `AQRGameMode` as the documented
  module-boundary exception): all capture/apply
  logic lives in `FQRSaveSnapshot` (`QRSaveNet/QRSaveSnapshotLibrary`).
  A system persists iff it has a Capture/Apply pair there — never
  hand-copy fields in `QuickSave` again; that's how research, armour
  slots, injuries, and grid layout silently fell out of v1 saves. Bump
  `QRCurrentSaveVersion` + add a `MigrateToCurrentVersion` step when
  the structs change.

---

## Recipe + research mirror rule (HARD policy)

**Whenever an item is added or removed from the game, its crafting
recipe AND its tech-node research entry must move with it in the same
commit.** No floating items. Apply recursively — every input ingredient
the item references must itself already be a real id (or get added too).

Tables to update:
- `Content/QuietRift/Data/DT_Recipes.csv` — recipe rows
  (`RecipeId, Output, Inputs, Time, Station, Unlocked By, Source Section`)
- `Content/QuietRift/Data/DT_TechNodes.csv` — research nodes that
  unlock the recipe (`UnlockedRecipeIds` column is `+`-separated)
- If the item gives a status / consumes a buff, update
  `EQRInjuryType` (`QRTypes.h`) too

Working pattern: write a `qr_append_<feature>_recipes.py` script in
`Tools/EditorScripts/` that appends the rows idempotently and ships
alongside the item seeder. The crude arsenal pass
(`qr_append_crude_arsenal_recipes.py`) is the reference.

After running the appender, commit the CSVs; the user's next
`qr_update.run()` imports them. A new item also needs its row in
`DT_ItemStats.csv` (weight, size, stack) and in `DT_ItemText.csv` (the sentence
on its card), or a test fails.

When removing items: drop the recipe rows AND scrub every
`UnlockedRecipeIds` cell that listed them, so research nodes don't
reference dangling recipes.

---

## Don't touch

- **Fab pack layout (since 2026-06-11):** the full library lives at
  `Content/<PackName>/` (i.e. `/Game/<PackName>` in asset paths) — the
  user re-uploaded everything to content root. `Content/Fabs/` holds
  only `LED_Generator` + `StampIt` (no root copies). Don't recreate
  the old `Content/Fabs/<Pack>` layout; all qr_*.py scripts and
  QRUISound.cpp reference root paths (the C++ sound loader retries
  the legacy Fabs prefix as fallback). Pack *contents* are
  borrowed assets — reference them, don't edit them. 1,898 damaged pack
  files were put back to their May copies on 2026-12-24 with the user's
  yes (`qr_pack_files.tsv`, checked by `qr_check_packs.py`, AI_HANDOFF.md).
- `GDD_Dictionaries/*.docx`, `*.xlsx`, `*.pdf` — source-of-truth design
  artifacts owned by the human.
- `.gitignore`, `.gitattributes` — LFS config; don't reconfigure.

---

## Editor Python script pipeline

`Tools/EditorScripts/qr_*.py` — 11+ scripts that automate FBX import,
material assignment, anim retarget, DataTable seeding, map creation,
biome profile authoring, Fab wiring. **All idempotent** — safe to re-run.
Order documented in `MANUAL_EDITOR_TASKS.md` Phase 1.

**Photoreal mesh pipeline (2026-12-10).** The final meshes for guns,
melee, tools, ammo, attachments, items, food, clothing, rigs and
creatures come from `Tools/BlenderScripts/qr_build_photoreal_*.py`:
- `guns`, `melee`, `ammo_att` and `items` build the static meshes;
  `creatures` builds the rigged, skinned, animated bodies plus static
  fallbacks.
- Shared toolkit: `qr_pbr_pipeline.py`.
- Sources are CC0 Poly Haven scans and ambientCG materials, listed in
  `ART_CREDITS.md` and cached in `Saved/QRArtCache`.
- Each mesh is baked to `T_<Mesh>_{BC,N,ORM}` and recorded in
  `Content/Meshes/QR_PBR_Manifest.json`.
- UE side: `qr_import_wildlife_rigged.run(fresh=True)` once, then
  `qr_apply_pbr_manifest.run()`.
- The builders run headless with bpy. Set `QR_PREVIEW_ONLY=1` and
  `QR_PREVIEW_DIR` for fast look-dev renders without exporting; pass
  `-- <ID ...>` to build only those items or species.
- Real scale: SOCKET_Grip sits at the mesh origin and drives the
  in-hand hold.

---

## What I cannot verify (limits of static editing)

I edit code without Unreal. **Before every push run the offline check**
(clang against UE 5.7 stubs plus a small header tool; it finds missing
includes, wrong signatures, shadowing, undefined functions):

```
cd QuietRiftEnigma && python3 Tools/CompileCheck/check.py [--files A.cpp B.cpp] [--link]
```

and every test in `Tools/Tests` (each `.cpp` says how in its first line;
`test_*.py` run with python3). A clean run is not proof: a stub can be
wrong. I still cannot verify:
- `LoadObject<T>` paths resolve at runtime
- `FindFProperty` reflective lookups find their target
- Niagara user-parameter names exist in the actual systems
- The editor renders what I think it renders

If `Ctrl+B` errors after my changes, paste the errors — almost all are
missing-include or signature mismatches fixable in one edit each.

---

## Active priorities (reconciled 2026-07-08, updated 2026-12-22)

**Maintenance rule:** when a big gap closes, update this list AND
`GDD_IMPLEMENTATION_STATUS.md` §N in the same commit. The previous
priority list went stale by months because closed gaps stayed listed
as "missing", which wastes future-session time chasing ghosts. Both
docs must move together.

Genuinely-missing gaps, in priority order (see §N of
`GDD_IMPLEMENTATION_STATUS.md` for the full reconciled audit):

1. **AI behavior trees** — 🟡 mostly closed 2026-07-08. Wildlife:
   `AQRWildlifeAIController` code-only FSM (4Hz think, NavMesh pathing,
   role branching, herd alert, per-species sizing/gravity/two-way
   damage — 2026-06-05). **NPC job AI (2026-07-08):** colonists execute
   their roles — farmers harvest/replant `AQRFarmPlotActor` tiles,
   deposit yield to depots, feed husbandry animals (gated on
   `FeedIntervalHours`); guards patrol build-piece waypoint loops;
   medics triage + heal the most-wounded in claim range. Raiders: the
   villager brain yields movement to `UQRRaidPartyAI` (lazy re-probe —
   the FSM attaches post-spawn) while still painting anims; melee
   swings flash via `UQRNPCBrainComponent::FlashAttack`. Wildlife can
   carry skinned bodies + single-node anims (`DefaultBodyMesh` +
   Idle/Walk/Run/DeathAnim slots on `AQRWildlifeBase`); first user is
   `AQRWildlife_ColonyDog` — a fully skinned German Shepherd spawned
   with the starter village (`qr_spawn_starter_village.run()`).
   2026-12-22: herds stream around every player (`AQRFaunaStreamer`,
   `qr.FaunaStream.Log 1`), predators stalk and hunt more at night, the
   dog follows and warns.
   The bible's last twelve animals live in the world (report 14).
   2026-12-23: elites, herds that walk routes, hunters drawn to the camp and
   a dog that defends you (report 25); people walk round walls and through
   doors, go under a roof in a storm (`QRWayfinder`, `QRStormShelter`,
   report 33). Still missing: leader-level BTs.
2. **Mission generator + RewardSourceValidation** — ✅ closed 2026-06-11.
   `InstantiateMission` builds live instances with the
   `MissionLocationFallbackRule` cascade; `GrantRewards` enforces the
   No-Pocket-OP law per `EQRRewardSource` (Knowledge → codex,
   FactionStockpile → real depot withdrawal, SiteContainer →
   `AQRWorldItem` drops, NPCPersonal capped at 3, Morale/Infrastructure
   strip items). HUD `UQRMissionHUDWidget` surfaces active missions.
   2026-12-23: 25 side quests, 12 repeatable kinds, 24 contracts of other
   camps (`UQRMissionQuests`, report 27).
3. **Hauler de-hardcode** — ✅ v1 closed 2026-06-11
   (`GetCurrentDemandItem` drives demand; v2 = deficit weighting
   across multiple stalled stations).
4. **Long-range optics v8** — ✅ closed 2026-06-11. `WPN_LONGRANGE_SNIPER`
   already in `ConfigureForWeaponId`; `UQRFPViewComponent::ScopeZoomMultiplier`
   + name-based detection in `RefreshHeldItemMesh` give 8X/16X tier
   magnification.
5. **Cross-contamination farming mutation pipeline** — ✅ closed 2026-06-11.
   `AQRFarmPlotActor` runs `UQRMath::CrossContamExposure` per grow cycle,
   branches the yield to `MUT_<original>`, propagates SporeLoad to
   neighbors. 2026-12-22: its four inputs are real (biome soil, water in
   reach, neighbours, the farmer's hands), with liming, clean water and a
   burn order (`QRCrop` rules); beds show their crop growing (report 15).
6. **Mount husbandry loop** — ✅ closed 2026-06-11.
   `UQRMountHusbandryComponent` owns BaseTameDays, P_tameFailPerDay,
   CurrentStressPool, PanicThreshold; Courser + Dray subclassed.
   2026-12-22: a player can really feed, tame and ride one (F to get on
   and off), and tame animals are saved. The Tetherback walks on a lead
   and carries 180 kg. 2026-12-23: saddles, packs and barding that show,
   pens, breeding, milk, whistle on H (`UQRPenDirector`, report 25).
7. **Leader directive chains + Moral Compass vectors** — ✅ closed
   2026-12-10 (slice 4 part 2). The colony leader is a
   `UQRLeaderComponent` on `AQRGameState` (`ColonyLeader`), clocked in
   game hours by `AQRGameMode::TickColonyLeader`. Its one blocker is
   food: below `FoodBlockerDays` of depot food, `AdvanceIssueEscalation`
   runs; at QuestIssued, `OnQuestIssued` → the mission director's
   `IssueDirectiveMission` (bound via `BindColonyLeader`) issues a
   FetchItem for `FOD_LATTICE_TUBER`. Colonists eat 0.5 food/day from
   the depots at each day rollover. Leader state saves in
   `LeaderStates` (save v6). Moral Compass math is in
   `UpdateCampAlignment`. `UQRMissionDirector` offers 110 of the sheet's 124
   directives (`QRLeaderDirectives.cpp`, `DT_LeaderDirectiveBindings.csv`),
   and heads move idle hands between them (report 21).
8. **Faction raid leader experience bands** — ✅ closed 2026-06-11.
   `FQRRaidPlan::Experience` set by `DetermineRaidTier`; the raid AI
   restamps perception/speed/damage/retreat per tier.
9. **Civilian Fight mode** — ✅ closed 2026-12-10 (slice 4 part 2).
   Villagers react when a live raider comes within `TriggerRadiusCm`.
   Morale decides: ≥65 → run to the nearest `AQRArmoryRackActor`, take
   a kit, fight; 35–65 → hide; <35 or injured → flee. Morale is the
   colonist's registry record + a name-seeded temperament (±10) + 20
   for guards. Raids target the colony (anchor = depot / colonists /
   build pieces) and march in the abstract: launch = HUD warning, the
   party spawns ~300 m out when the march ends.
10. **Codex save persistence** — ✅ closed (verified 2026-12-10 audit):
    research-side codex states persist via `FQRSaveSnapshot`, and the
    `UQRCodexSubsystem::Entries` map via `ExportEntries`/`ImportEntries`
    (`FQRGameSaveData::CodexEntries`).
11. **Co-op transaction-ID safety net** — ✅ coded 2026-12-23 (report 29).
    Every guest request that changes an inventory carries a number: the
    guest calls `Ask()`, the host `Accept()` (`QRRequestRules.h`). New
    Server RPCs that move items must do the same.
12. **Programmatic Landscape import.** See PROCEDURAL_WORLD_PLAN §3c
    and AI_HANDOFF.md. QRTerrainEditor is a disabled-by-default geometry
    preview awaiting a UE build. Paint and World Partition remain open.
13. **World partition streaming + chunk delta saves** — 🟡 visual side
    closed 2026-07-08: `AQRDressingStreamer` maintains a moving
    scatter-tile bubble around the player (one tile per 0.25s,
    deterministic per-tile seeds), so the full 64km map reads dressed
    at ~9k live instances. Enable with
    `qr_world_dressing.enable_streaming()` (also fixes the worldgen
    tiles' empty-palette early-return that made `run_full` tiles spawn
    nothing). 2026-12-10: `AQRResourceStreamer` streams gatherable
    flora + ore nodes (always on, spawned by the GameMode) and saves
    harvest state in `FQRChunkDelta`. 2026-12-22: gatherables and fauna
    stream around every player, guests included. Actor streaming still open.

14. **Survival loop (water / ammo / modes)** — ✅ closed 2026-12-10
    (audit 07-10). Main menu: New Survival / New Creative
    (`AQRGameState::bCreativeMode`; PIE without the menu = creative).
    Survival reloads draw AMO_* rounds and each gun keeps its loaded
    rounds; creative is free ammo + item browser. Water pools stream in
    wet biomes (`AQRWaterSource`); canteen `EQP_CANTEEN` fills / drinks /
    boils / pellets; a survival start gives one with 500 mL safe.
    2026-12-22: stored canteens keep their water, a gun cleaning kit
    exists, fires burn fuel, only firearms jam. Still open: temperature
    (deferred by the user).

15. **Primitive survival + research-gated crafting + villager recruit** —
    ✅ closed 2026-12-11 (user playtest feedback). Sticks / pebbles lie
    on the ground (`AQRMineralNode` Sticks / Pebbles, streamed); bare
    hands on a tree give two twigs, bark / resin / fiber need a stone
    flake, logs an axe. B = hand crafting (`Station.Hand`,
    `RC_HAND_*`). Field Notes research: picking items up unlocks
    `TN_PRIM_*` (`RequiredDiscoveries`). Every bench lists only researched
    recipes. F on a villager = `UQRColonistTalkWidget`; in survival the
    starter village are survivors you recruit (trust + their need, GDD
    MQ_002). One-button data: `qr_setup_survival.run()`. Stick, flake
    and stone pick now have Codex meshes (ForkedStick; Field05 pick and
    flake via `FQRItemCatalog::PreferredMeshPath`, 2026-12-18).

16. **Loading screen + staged world build** — 🟡 code landed 2026-12-11,
    unreviewed and uncompiled by Claude. `UQRLoadingScreenSubsystem` +
    `UQRLoadingScreenWidget` show a progress bar with stage lines and tips;
    `AQRGameMode` builds the world in time-budgeted stages
    (`QRGameModeWorldBuild.cpp`, `[QRBoot] stage X took ...` logs) with the
    player held until reveal. Kill switch: `bUseWorldBuildPipeline` on the
    GameMode. Design: `LOADING_SCREEN_DESIGN.md`. Still open: a review
    pass and a co-op test.

17. **Photoreal villagers + saved looks** — 🟡 code landed 2026-12-18,
    uncompiled. QuantumCharacter pieces follow a hidden mannequin
    (`QRNPCAppearance.cpp`); look saved v14; uniform follows the job;
    raiders in black kit; dye via `qr_setup_characters.run()`. Still
    open: a feminine kit (Codex art request in AI_HANDOFF.md), more male
    heads, MetaHuman faces, first-person arms.

18. **Codex art packs wired** — 🟡 code landed 2026-12-18, uncompiled.
    `qr_import_art_packs.run()` imports Art/ and re-seeds biome palettes.
    `QRCodexArt` owns `qr.CodexArt`; harvestables pick Codex bodies
    (`AQRHarvestableBase::BodyVariants`, location-hashed); Ring B replaces
    the Galley fragment (SectionKind 3), Bore Eight sits by the first
    Razorstone Ridge (`QRWreckAssembly`); First Impact props and Shelf04
    creek banks dress the clearing. Still open: PIE checks of nav, wading
    and frame cost (AI_HANDOFF.md 2026-12-18 entry).

19. **Hands: quick-access hotbar, visible swap, physical harvesting,
    movement + wreck collision fixes** — 🟡 code landed 2026-12-18,
    Fable's sign-off findings fixed 2026-12-21, uncompiled. Hotbar slots hold real item
    instances (save v15); selecting lowers / swaps / raises over ~1 s
    (`QRHotbarLogic.h`, tested); left click swings a tool
    (`QRCharacterTools.cpp`), axes fell trees once (`AQRHarvestableBase::Fell`);
    gait from velocity vs facing (`QRLocomotion.h`, `QRMeshFacing`,
    `qr.DebugLocomotion 1`); stalled chases disengage; wreck hulls import
    (`qr_check_art_collision.run()`, `qr.DiagnoseWrecks 60`). Still open:
    PIE checks listed in AI_HANDOFF.md.

20. **VERA offline assistant (ATLAS)** — 🟡 code landed 2026-12-18,
    uncompiled. `UQRVeraSubsystem` (local-player subsystem, pure rules in
    `QRVeraLogic.h`, tested by `Tools/Tests/vera.cpp` and
    `test_vera_lines.py`): ten tones, frequency, subtitles, Flirtatious
    opt-in, saved per local player in GameUserSettings.ini; preview per
    tone; `OnLine` notification. Live: critical health, first study of a
    species, journal open. `qr.Vera` console command. UI contract for
    Codex: `Docs/UI/ATLAS/VERA_UI_CONTRACT.md`. Still open: Codex's
    subtitle widget and settings page, voice, the FinalClan reveal (no
    canonical event exists), oxygen/cave advice. **ATLAS is parked by the
    user (2026-12-22); do not resume it before the core gameplay is done.**

21. **Core gameplay pass** — 🟡 code landed 2026-12-22, type-checked
    offline, never built or played. Reports `Audits/2026-12-22/01`-`08`:
    survival and weapon balance, raider drops, gun parts, arrow types,
    butchering, fuel, recipes with mass, guests building and crafting.
    Player and inventory: breath and load (`QRSurvivalRules.h`), stacks,
    pack swaps, wear, use and fit from the item menu.

22. **Electric power + colony studies** — 🟡 landed 2026-12-22.
    `AQRPowerPiece` (`PL_*` pieces, `QRPowerRules.h`), Studies tab at the
    Research Bench (`QRMicroResearchRules.h`). Open: models for the seven
    pieces (stand-ins today, on the art list), cables, storms, colonists
    fuelling.

23. **Co-op guests** — 🟡 landed 2026-12-22. `UQRColonyBoardComponent`
    (replicated, read) + `UQRColonyRelayComponent::Server_Order` (write);
    guest characters are saved by name. 2026-12-23: numbered requests,
    sleeping together, woods round far guests, a creator for each guest
    (reports 29, 30). Open: online sessions.

24. **Main story** — 🟡 landed 2026-12-22, all 30 missions since 2026-12-23.
    `UQRStoryDirector` + `QRStoryRules.h`; endings: settle, rescue, escape
    craft, Root Cause (`QRRootCauseRules.h`, report 28), and a colony nobody
    lives in any more (`UQRLegacyDirector`, report 31).

25. **Prologue** — 🟡 ship scene reviewed; new survival worlds wake inside
    cradle 614: lid, kit bag, wound, daylight, flares (`AQRSurfaceWake`,
    report 34). 2026-12-23: the ship's people, fourteen stations, lockers
    (report 45); cradle and fall as a scene (report 46). Open: recorded
    voices, ship models (F).

26. **First-person hands** — parked with the other art (2026-12-22), about
    80 % done in `Tools/BlenderScripts/wip_fp_hands/`. Held items float in
    the air until then. Aiming itself works (`QRAimRules.h`, report 16).

27. **Built 2026-12-23, never played** — 🟡 other camps that talk and trade,
    refugees, posts, beacon, escape craft (17); map and scouts (18); food
    safety (20); colony at work (21); locked wreck rooms (22); base defence
    and raids that steal (23); weather (24); workshop, dismantling, rough and
    match rounds (26); character creator, Wash Stand, Map Eyepiece (30);
    world edge (32); the pod (34); caves with ore and a roof that falls (35);
    torch and headlamp on L (36); notes to find and the side a hit came
    from (37); water, homes, fever, traits, creed, people found (39, 40);
    camps with people, prisoners, Director Imrie, camps that move (41);
    stairs, better walls, wear of machines (42); supply runs, crops, plants
    that hurt, new places (43); difficulty, prone, downed, keys and pad,
    spare magazines (44). Numbers are reports in
    `Audits/2026-12-22/`. Next: the first Unreal build and play test, terrain.

Build-blockers (urgent — gameplay fails without these):
- NavMesh on `L_DevTest` (now scriptable via `qr_dev_test_dressup.py`).
- `ABP_QRPlayer` state machine empty (graph authoring is manual).
  **2026-12-10:** the player BP no longer uses it — the third-person
  body runs C++ single-node idle/walk/run on the ControlRig Manny.
  A user-drawn graph that pointed at skeleton-less MPMECH anims caused a
  "Blueprint Compilation Errors" dialog on every Play;
  `qr_repair_player_anims.run()` fixes it (then restart the editor;
  `run(reset_abp=True)` also rebuilds a clean shell, backing the old
  graph up to `_Old/ABP_QRPlayer_OldDraft*`). Only wire an AnimBP back in with
  `qr_create_player_blueprint.run(with_anim_bp=True)` once it compiles.
  **Deferred 2026-06-05:** game is first-person and the third-person
  body is hidden from the owning player (`OwnerNoSee=true`), so the
  player locomotion state machine is invisible in single-player.
  Revisit when co-op is being tested.
- ~~Buildable + looted-container save/load glue~~ — ✅ closed 2026-06-11
  via `UQRBuildModeComponent::RestoreFromSave` +
  `FQRGameSaveData::LootedContainerIds` wiring.
- 4 starter DataTables (now bulk-seeded by `qr_seed_starter_datatables.py`).

Already-built — DO NOT add these back to the priority list without
checking code first: Codex (subsystem + K-key widget), Mission director
(runtime), Remnant sites as places (`AQRRemnantSite`, report 28), Faction camps + camp sim (raids), Faction component,
Satellite outposts, Civilian reaction component, Hauler component.
