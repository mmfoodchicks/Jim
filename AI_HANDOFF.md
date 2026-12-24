# Quiet Rift Enigma | Shared development log

Use only `claude/unreal-cpp-blueprint-catchup-nGaRb`. Check the remote tip and local changes before editing. Keep work and notes on this branch.

## Standing art direction for wildlife

Brodey confirmed on 2026-12-14 that the final animals should look photorealistic and move like living creatures. Keep the alien anatomy and species cues in the Visual World Bible and PLANET_MATERIALS_SCIENCE.md. The simplified December rig reel demonstrates motion only. For final art, judge close-up surface detail, weight transfer, breathing, ground contact and reactions to the environment in Unreal under actual gameplay lighting. Check performance at herd scale too.

## 2026-12-24 | Claude | First Unreal build and first `qr_update.run()`; damaged Fab pack files restored

The C++ builds in Unreal 5.7.4. `run()` finished in 582 s: 11 steps done, `audio` waits for `qr_synth_prologue_sfx.py`. Read from the user's full log; nothing has been played yet.

- **False alarm, fixed:** 261 lines "the FBX has N UCX hulls but the mesh has no simple collision". The scripts counted boxes, spheres and capsules only; hulls are counted by `get_convex_collision_count`. Fixed in `qr_apply_pbr_manifest.py` (also used by `qr_check_art_collision.py`) and `qr_terrain_devtest.py`. The next `run()` imports art and meshes again because the script changed; that run is the proof that the hulls are there.
- **Harmless:** "unknown CSV category" for 11 items (the game builds an item without an asset from its row in `DT_Items_Master.csv`); one engine ensure in `BodySetup.cpp` while a mesh was imported over itself; the audio timeouts while the editor was busy.
- **Pack files restored (the user said yes, 2026-12-24):** 1,898 files in 25 Fab packs went back to their copies from before 11 June (`71cd2add^`, under `Content/Fabs/<Pack>`; same files as 13 and 14 May). In May the packs lay under `/Game/Fabs/<Pack>` while their files pointed at `/Game/<Pack>`; Unreal could not follow the links and saved the files without them. Then `qr_wire_fab_packs.py` gave empty mesh slots the first material of the pack. Lost that way: textures of materials, parents, slots, skeletons of clips, waves of sound cues, 6,485 links in all. The restored copies point at `/Game/<Pack>`, where the packs are now, so they need no redirects. (315 other files from May, most of them in Vefects and FreeAnimsMixPack, point at `/Game/Fabs/…`; those were not damaged and stayed as they are.)
  - List with sizes and hashes: `Tools/EditorScripts/qr_pack_files.tsv`. `qr_check_packs.run()` (first step of `qr_update.run()`, read only) says whether the files were downloaded and whether seven sample links work. Confirmed in the user's Unreal on 2026-12-24: 1,898 of 1,898 there, 7 of 7 links right. Nobody has looked at them in the game yet.
  - `qr_wire_fab_packs.py` no longer guesses and only previews by default.
  - **Not restored:** 141 meshes of over 5 MB in ScifiJungle and Ruined_Modern_Buildings, 6.6 GB together, that no code, table or script names. They keep their wrong materials. The way to get them back is in `DECISIONS_FOR_REVIEW.md`, D1.
  - Three links in the old copies lead to files that are not in the repo (`SKM_Manny` in MPMECH, `HLOD_Foliage` twice in ScifiJungle). The game uses none of the three.
  - Reviewed by Fable before the push: method, 23 files read by hand, all 1,898 compared by name table, no clash with our maps or scripts. Its findings are fixed.
  - **Look at these in the first play test, they work for the first time:** the skinned dog and its clips, about 30 sounds from Free_Sounds_Pack, the pack footsteps.
- **Four decisions changed with the user (2026-12-24), need a build:** strangers come one at a time, 10 % a day at best, up to 16 heads (C16); raiders take the stairs to a store upstairs and rob nothing through a wall (B5: `UQRRaidPartyAI::AtStore`, `OnItsFloor`, `StairsTo`; `QRStairs::Street` finds the floor with the doors); three mission titles (N9); the rover note (W5). What to build after the first play test is `CODE_BACKLOG.md` part 10. Rule tests and compile check pass; no second model has reviewed it.
- **`qr_seed_fauna_rules.py` deleted each rule before making it again;** with `L_DevTest` open the delete failed and Unreal asked "Overwrite the existing object?" for each. It now writes into the rule that is there.
- **Blender on the user's PC** is connected to Claude there (user, 2026-12-24), for the art phase. A cloud session cannot reach it. No models before the user says so.
- **Village names, needs a build:** the user's list had reached `qr_spawn_starter_village.py` only. The village the game itself spawns (`SpawnStarterColonist`, `SpawnFieldVeterans` in `QRGameMode.cpp`) still said Asha, Bram, Cyra and so on. Both use one list now; `test_pack_files.py` compares them. Colonists in older saves keep their names. No one is called Bram any more, so the FuturisticWarrior trial body (`TryGuardAppearance`) shows up in older saves only.

## 2026-12-22 | Claude | Core gameplay pass, co-op, power, main story (save v16)

First commit `4a068968`; everything on the branch after `0099a3c3` (the last build known to compile in Visual Studio) belongs to it. Type-checked offline, 0 errors; all rule tests in `Tools/Tests` pass. **Not built in Unreal and not played.** Every system below needs its first PIE run; the check lists are in the reports.

**After pulling:** build, open the editor, run `qr_update.py` (`run()`), restart the editor. `run(maps=True)` with `L_DevTest` open for sky, dressing, nav, village and the prologue ship. Details: [MANUAL_EDITOR_TASKS.md](MANUAL_EDITOR_TASKS.md).

**Direction from the user (2026-12-22):** code the whole game before any more art ([CODE_BACKLOG.md](CODE_BACKLOG.md), [ART_NEEDED.md](ART_NEEDED.md)). ATLAS is parked. The prologue, farming and leader missions stay in. Codex is offline, so art and code are both Claude's. Four agents in all (user, 2026-12-23): the main session, two builders and one Fable agent that only reviews.

| Area | What it does now | Report |
|---|---|---|
| Combat, survival | Food lasts about 3 game days, water 1.5, rest 2.5. Fed players heal. Headshots, jams on firearms only, cleaning kit, melee harvests, raiders hunt the nearest living player, drops, nine gun parts in real slots, arrow types, racks with real militia kits | [01](Audits/2026-12-22/01_combat_survival.md), [08](Audits/2026-12-22/08_combat_leftovers.md) |
| Wildlife | Herds streamed around every player (9 to 20 per km² by biome, cap 90), kills remembered, tame and ride the Courser and Dray, stalking predators, butchering stroke by stroke, meat spoils | [02](Audits/2026-12-22/02_wildlife.md), [04](Audits/2026-12-22/04_fauna_butchering.md) |
| Missing animals | All twelve live in their biomes, each with one habit; herdling milk and porridge, a pack animal on a lead with a saved load, five missions | [14](Audits/2026-12-22/14_missing_animals.md) |
| Crops, hauling, noise | Beds show their crop. Travois (80 kg) and drag sled (130 kg) on a rope. Stance figure and noise bar; animals and raiders hear by the same number | [15](Audits/2026-12-22/15_crops_hauling_noise.md) |
| Aiming | The gun comes to the eye and its own sights mark the shot; each gun keeps its jam and magazine | [16](Audits/2026-12-22/16_aiming.md) |
| Map | Your own sheet on M, pins, a Map Board, scouts who go out and report | [18](Audits/2026-12-22/18_map_and_scouts.md) |
| Crafting, building | Fires and forges burn fuel, no recipe creates mass, all 278 recipes and 68 projects reachable, guests can build, craft and research, costs draw from depots | [03](Audits/2026-12-22/03_crafting_building.md), [05](Audits/2026-12-22/05_recipes_fuel.md) |
| Electric power, studies | Generator, solar, wind, battery, relay, floodlight, heater; brownout and breaker. Studies tab at the Research Bench; each study changes a number in the game | [09](Audits/2026-12-22/09_power_micro_research.md) |
| Colony | Crops answer to soil, water, spores and hands. Guests run settlement, depot, missions and recruiting through `UQRColonyRelayComponent` and read `UQRColonyBoardComponent` | [06](Audits/2026-12-22/06_review_crafting_colony.md), [10](Audits/2026-12-22/10_ui_guest_colony.md) |
| Colony at work | People tire, sleep and slip up; cook, researcher, engineer and hunter do real work; depots by kind with porters who sort; low morale brings refusals, notice and leaving; heads move idle hands; stock wishes, drills, a change of guard, medicine fetched; 110 of 124 leader requests | [21](Audits/2026-12-22/21_colony_work.md) |
| Food safety | Each world decides which plants and animals are poisonous and how; doses add up; taste, test, study; four sicknesses with a cure each; drying rack, sealed crate, cold store; the colony eats what it knows | [20](Audits/2026-12-22/20_food_safety.md) |
| Defence, raids | Watch post, safe room, rally point, ammunition locker, gate; raiders come for something, break in, fill a sack and run; walls break and mend; a report in the journal; a gun nest and a sentry turret with rounds, wear and power | [23](Audits/2026-12-22/23_base_defence.md) |
| Player, inventory | Item numbers in one table (`DT_ItemStats.csv`). Stacks merge, packs swap with contents, clothes and armour wear, use and fit from the item menu. Breath, load, footsteps, crouch, vault, clear refusals. Reviewed by Fable | [13](Audits/2026-12-22/13_player_inventory_review.md) |
| Prologue | Reviewed and hardened. A new survival world wakes inside cradle 614: lid, kit bag, wound, daylight, flares (`AQRSurfaceWake`) | [11](Audits/2026-12-22/11_prologue_review.md), [34](Audits/2026-12-22/34_the_pod.md) |
| Main story | All 30 missions playable, five ways it can end: settle, rescue by beacon, escape craft, Root Cause at the Remnant sites, or a colony nobody lives in any more. Story section in the journal (`UQRStoryDirector`, `QRStoryRules.h`, `QRRootCauseRules.h`, `UQRLegacyDirector`) | [12](Audits/2026-12-22/12_main_questline.md), [17](Audits/2026-12-22/17_camps_trade_endings.md), [28](Audits/2026-12-22/28_remnants_and_endings.md), [31](Audits/2026-12-22/31_breakaway_and_collapse.md) |
| Other camps | An envoy at the gate who talks and barters by value, trust in words, refugees, the capital's posts that stand and fall, the beacon | [17](Audits/2026-12-22/17_camps_trade_endings.md) |
| Missions | 25 side quests with choices that cost something, 12 kinds of repeatable work the camp really needs, 24 contracts of other camps, answers for guests too (`UQRMissionQuests`) | [27](Audits/2026-12-22/27_missions.md) |
| Remnant sites | Four places a world with dangers, spots, a heart and a level from asleep to overclocked; garrisons, relays, burning a site; the trail of leads to the capital | [28](Audits/2026-12-22/28_remnants_and_endings.md) |
| Locked rooms | 20 rooms in nine wrecks: pry, cut, power, climb; bad air, contamination, cold, radiation; the sealed suit | [22](Audits/2026-12-22/22_wreck_rooms.md) |
| Weather | Storms with signs before them, harm in the open, any roof helps; guns, sight, beds, walls and the grid feel it | [24](Audits/2026-12-22/24_weather.md) |
| Living wilds | Elite animals, hunters drawn to a loud and bright camp, pens and livestock, gear for mounts that shows, herds on their round, a dog that defends you | [25](Audits/2026-12-22/25_living_wilds.md) |
| Workshop | Polymer Vat, Remnant Printer, taking things apart, smoke / EMP / cryo arrows, a use for every animal part, rough / good / match rounds, a grid that runs while you sleep | [26](Audits/2026-12-22/26_workshop.md) |
| Co-op, saving | Every guest request has a number and is done once; sleeping together; reaching into a pack takes time near danger; autosave waits for a calm moment | [29](Audits/2026-12-22/29_coop_and_saving.md) |
| Character, small map | Creator before a new game, Wash Stand later; the Map Eyepiece | [30](Audits/2026-12-22/30_character_and_hud_map.md) |
| People leaving together | A group that says so days ahead, their own camp, coming home; the end of a colony | [31](Audits/2026-12-22/31_breakaway_and_collapse.md) |
| World's edge, half-done work | Dust and wind at the rim, a net under the ground, half-chopped trees and half-butchered bodies saved | [32](Audits/2026-12-22/32_world_leftovers.md) |
| Finding the way, storms | People walk round walls and rocks and through doors; they go under a roof in a storm and see less in it | [33](Audits/2026-12-22/33_finding_the_way.md) |
| Caves, carried light | Eight hollow rocks a world with rooms, ore, a roof that falls, timber frames; a resin torch and a headlamp on L | [35](Audits/2026-12-22/35_caves.md), [36](Audits/2026-12-22/36_carried_light.md) |
| Notes, hit direction | 32 notes, logs and orders at wrecks, caves, posts and sites, readable in the journal; an arc on the side a blow came from | [37](Audits/2026-12-22/37_notes_and_hits.md) |
| Player's side of the last sweep | Difficulty, lying flat, getting a hurt friend up, keys and controller, the Director's guard, dangerous country, wrecks picked clean, spare magazines | [44](Audits/2026-12-22/44_player_side.md) |
| Camp life | Water, homes in four grades, camp fever, sickbed; traits, former trades, what the camp stands for, survivors to find, studies to choose from | [39](Audits/2026-12-22/39_water_homes_health.md), [40](Audits/2026-12-22/40_people_and_values.md) |
| Camps, building | Other camps have people in them, Director Imrie, prisoners; stairs, ladder, better walls in place, wear of machines | [41](Audits/2026-12-22/41_camps_with_people.md), [42](Audits/2026-12-22/42_building_and_upkeep.md) |
| Routes, crops, places | Supply runs between two depots, animals in harness, a hand cart; eight crops and trial beds, plants that hurt; rover bay, comms relay, pod bank, old camps; empty posts manned, lost ones retaken, camps that join, flee and split | [43](Audits/2026-12-22/43_routes_crops_places.md), [41](Audits/2026-12-22/41_camps_with_people.md) |
| The ship before the crash | Eleven people who talk, fourteen stations that check what you do, lockers | [45](Audits/2026-12-22/45_the_ships_people.md) |
| Your cradle and the fall | The last three minutes before the crash can be seen: cradle 614, the stone, the window, the way down | [46](Audits/2026-12-22/46_the_cradle_and_the_fall.md) |
| Eight more requests, the Seed Vault | Heads ask for service, spare parts, prisoners, supply runs, more crops; a store nobody eats from; five review findings | [47](Audits/2026-12-22/47_requests_and_review_fixes.md) |
| Words | Every line and name gone through under [No_AI_Tells_Directive.md](Docs/Writing/No_AI_Tells_Directive.md); old beside new in `Docs/Writing/TEXT_CHANGES_2026-12-23.md` | `Tools/TextAudit/read_text.py` |
| Editor scripts | One button, `qr_update.py`; stale scripts listed as such | [07](Audits/2026-12-22/07_editor_scripts.md) |

**Rules to keep:**

- `Tools/CompileCheck/check.py` before every push (`--link` too when functions were added). It has caught two breaks that would have reached Visual Studio.
- The day clock: progress 0 is sunrise, .25 noon, .5 sunset, .75 midnight; the day number turns at sunrise. Use `QRWorldClock::HourOfDay`. Never read progress as "hours since midnight".
- `DT_ItemStats.csv` is read as text at startup and is the source of truth for weight, size, stack, durability, food and armour. Edit it by hand and restart; no reimport. `DT_ItemText.csv` beside it holds the sentence on each item's card.
- Recommended changes are made and logged in [DECISIONS_FOR_REVIEW.md](DECISIONS_FOR_REVIEW.md) for the user to keep or change.
- The whole batch is save v16. Until it ships, new fields go into the same v15 → v16 step.

**Open, biggest first** (the ordered list is [CODE_BACKLOG.md](CODE_BACKLOG.md)): the first Unreal build and play test of all of this, terrain. No art until all code is done, then ask the user for a directive (2026-12-23); the list is [ART_NEEDED.md](ART_NEEDED.md): first-person hands, power models, prologue ship and sound.

## 2026-12-21 | Claude | Fable sign-off on hands, chase and VERA: 11 findings fixed

Review: [13_hands_chase_vera_diff_fable.md](Audits/2026-12-10/13_hands_chase_vera_diff_fable.md). `e2095725` does not compile; pull this instead. Uncompiled in Unreal. All 30 C++ tests in `Tools/Tests` and `test_vera_lines.py` pass.

- **Build break.** `QRCharacterTools.cpp`: `SurfaceCreature` was used without its namespace.
- **Rocks were trees.** The tree test searched the tag text for "Axe", and "Pickaxe" matched. Picks said "Timber!" and emptied a rock in one go. `QRIsAxeTag` in `QRHarvestRules.h` now compares the tags. Heavy-axe trees also say "Chop" now.
- **Blade on a tree.** One stroke of bark no longer resets the axe's progress. A blade can't take the last charge, so stripping a tree can't cost you the logs.
- **Swing target.** Standing inside one plant's interact sphere no longer steals a swing aimed at another plant or an animal.
- **Chase.** `AQRWildlifeAIController`:
  - Only an animal that was hurt flees when it gives up (`NoteHurtBy`, 15 s). Others go back to wandering.
  - The "can't reach it" memory is retested every think. It clears when the target moves more than 2 m in 3D, or is in reach with a clear line.
- **Co-op inventory.** Equip, take off, move, split, sort, destroy and drop in the grid used to change only the guest's own screen. They now go through `UQRInventoryComponent::Request` and `UQRHotbarComponent::RequestDrop`, and the server checks the item is really carried. Replicated moves and counts redraw the guest's grid (`UQRItemInstance::NotifyCarrier`).
- **Drop key and ammo readout** read the hand, not the quick bar, so an item you hold that isn't on the bar works.
- **`qr load` mid-session** clears the bar first, so it can't put a stowed item in your hand.
- **Measured mesh yaw** survives client smoothing (`CacheInitialMeshOffset`).
- **VERA.** A preview started from an `OnLineEnded` listener is no longer overwritten by the queued line.
- **`Tools/CompileCheck`.** A clang type-check of `Source` against hand-written engine stubs, so a break like this one is caught before a push. Finished on 2026-12-22.

## 2026-12-18 | Claude | VERA offline dialogue service and player preferences

First task from [Claude_ATLAS.txt](Docs/UI/ATLAS/Claude_ATLAS.txt). Uncompiled. No art, widget, menu layout or ATLAS animation touched. Codex binds the UI from [VERA_UI_CONTRACT.md](Docs/UI/ATLAS/VERA_UI_CONTRACT.md).

- **Service.** `UQRVeraSubsystem` (`Public/QRVeraSubsystem.h`), a `ULocalPlayerSubsystem`, so split-screen players are independent.
  - Pure rules live in `Public/QRVeraLogic.h`; the 40 localized lines live in `Private/QRVeraLines.cpp` (namespace `QRVera`, key = line id).
  - Authored lines only: no network, microphone, TTS or model.
- **Preferences.** Tone (10, Professional default), commentary frequency (Silent / Urgent only / Normal / Frequent) and subtitles, plus the Flirtatious opt-in.
  - Saved on every change to `GameUserSettings.ini` `[/Script/QuietRiftEnigma.VeraSettings]`, keys `Tone.<local player index>` etc. This is the same file and pattern as `QRSettingsWidget`.
  - Names are stored, not numbers. Unknown values fall back to defaults. Flirtatious without the opt-in reads back as Professional.
- **Preview.** `PreviewTone(Tone, OutLine)` plays the Bible's completed-study line through the normal path at Requested priority, even when Silent. A newer preview replaces the last. No world, codex, greeting or warning state is touched.
- **Notification.** `OnLine(FQRVeraLine)`: event id, line id, priority, localized `FText`, tone, display seconds, subtitle flag, preview and interrupt flags. Also `OnLineEnded(LineId, bInterrupted)` and `OnPreferencesChanged`. With nothing bound, lines fall back to the HUD toast.
- **Live events.** All three reuse existing systems and grant nothing. K and hold V are unchanged.
  - Critical health: polled at 0.1 s, so bleed ticks count too. Fires at 20 %, the vitals HUD's "Critical health" line, once per crossing. Re-arms at 35 %. Never while dead; death cuts unprompted lines.
  - First study of a species: `AQRCharacter::LogFieldStudy`, only when the codex hadn't marked it Known. The codex is the memory, so an old save's Known species don't re-announce.
  - Journal open: `AQRCharacter::OnCodexPressed`. First open of an expedition, then at most every 10 min (Frequent: 90 s).
- **Delivery.** One line at a time: urgent > requested > discovery > ambient. A higher priority cuts the current line and it isn't replayed. Lower lines wait briefly (3–10 s) and expire. The same event never queues twice. Going quieter cuts what the new setting forbids.
- **No leaks.** Lines never name a subject, count records or mention story threads (the line test enforces it).
- **No save change.** VERA keeps no save data; greeting and warning memory reset with each world. Old saves load unchanged.
- **FinalClan: not wired.** I searched again: every GDD .docx/.xlsx (text extracted), PROLOGUE_DESIGN.md, all docs and all source. "Clan" appears only in Codex's notes and in "clang/clank" sound cues. There is no canonical reveal, so there is no trigger. The Remnant tab is unaffected.
- **Console.** `qr.Vera status | preview <Tone> | tone <Tone> | frequency <F> | subtitles 0/1 | flirt 0/1 | reset [local player]`.
- **Tested here:**
  - `Tools/Tests/vera.cpp` (`g++ -std=c++17 -Wall -Wextra -Wshadow`, clean): 47 checks pass. The sim mirrors the subsystem's deliver/pump/purge flow and covers settings reload, two local users, repeated events, silence, urgent interruption, preview isolation, old saves and timing.
  - `python3 -I Tools/Tests/test_vera_lines.py`: 10 checks pass, including all tones for every line, unique keys, study lines matching the Bible table word for word, urgent lines leading with the fact, no story names, and length.
  - Braces and parentheses balance in all touched C++.
- **Pending (needs a build and PIE):**
  - Compile: UHT on the new header, `GetLocalPlayerIndex`, `FTSTicker`.
  - The checklist in MANUAL_EDITOR_TASKS.md "VERA assistant".
  - Split-screen with a second local player.
  - Two PIE clients.
  - Codex's subtitle widget and settings page.
  - The journal greeting is covered by the journal while only the toast fallback exists.
- **Not done (later passes):** voice or audio, preferred address, profanity, emergency override, oxygen and cave advice, expedition milestone memory, ATLAS device integration.

## 2026-12-18 | Codex | ATLAS hardware and VERA direction

[Design Bible](Docs/UI/ATLAS/ATLAS_VERA.md) and [Claude handoff](Docs/UI/ATLAS/Claude_ATLAS.txt). Blender 4.3 exports verified for standalone tablet and motion. No Unreal runtime changes. Claude owns offline preferences and event service. Keep existing journal until display and hand rig are tested.

## 2026-12-18 | Claude | Codex follow-ups: Field05 tools and litter, hotbar draw indicator

Picked up what Codex's 2026-12-18 commits asked of Claude. Uncompiled. `Tools/Tests/hotbar.cpp` now has 42 checks, including the draw indicator, and passes. The stubbed palette test confirms weights are conserved in all 14 biomes.

- **Field05 tools in hand and on the ground.** The stone pick and flake use Codex's `SM_QR_FieldPick` and `SM_QR_FieldFlake` (`/Game/Meshes/Handheld`), set as `MeshPath` in the item catalog. New `FQRItemCatalog::PreferredMeshPath`. A seeded item asset with an empty `WorldMesh` falls back to it in `AQRCharacter::RefreshHeldItemMesh` and `AQRWorldItem::InitializeFrom`. The stone axe keeps `SM_WPN_STONE_AXE`, as Codex asked; `SM_QR_FieldCelt` stays an alternate to compare. The sockets import as `Grip` and `BusinessEnd`; the third-person hold already reads `Grip`.
- **Field05 litter on the palettes** (`qr_seed_biome_profiles.CODEX_ALTERNATES`). Each patch takes a share of an existing mesh's weight, so density is unchanged:
  - OpalFall: with forest litter in the canopy biomes.
  - RindScrolls: with litter where Glassbark grows (Basalt Shelf, Meltline Edges).
  - MossFans: with teal moss in the damp biomes.
  - SporePins: beside the amber fungus.
  - No hulls, so pawns walk through them. The scatter's size-scaled cull drops them early.
  - `qr_import_art_packs.run()` now re-seeds the palettes after a Field pack as well as a Shelf pack.
- **Hotbar draw indicator** (Codex: "connect a future draw indicator to the actual equip transition"). New `UQRHotbarComponent::GetSwapProgress()`: 0–1 over the real lower and raise, or −1 when no swap is showing (`QRHotbarLogic::SwapProgress`). `UQRHotbarHUDWidget::UpdateDrawIndicator` fills the gold rule over the slot being drawn, left to right, and it is full when the item is up.
- **Not done: the Final Clan journal reveal.** Codex's journal has the tab ready and the `Record(TEXT("STORY_FinalClan_Contact"), ...)` call, but nothing in code or the GDD text names a Final Clan encounter. No trigger was invented. The user decides what the reveal is.
- **Needs PIE:**
  - Pick and flake hold angle and size in hand.
  - Whether the litter patches hide ground pickups.
  - The indicator at 720p.
  - Codex's own checklists: `Docs/UI/FieldKit/REVIEW.md`, `Docs/UI/SurvivalHUD/REVIEW.md`, `Docs/UI/FieldJournal/Journal.md`.

## 2026-12-18 | Claude | Movement, wreck collision, quick-access hotbar, visible tool swap, physical harvesting

All five parts of the playtest request are in code. **Uncompiled.** Standalone tests pass: `Tools/Tests/locomotion.cpp` and `Tools/Tests/hotbar.cpp` (38 swap checks), both built with `g++ -std=c++17 -Wall -Wextra -Wshadow`. Braces balance in all 35 touched C++ files. The single Fable diff review could not run because Fable hit its usage limit (resets Dec 23). Claude reviewed the diff instead and fixed three member-shadowing build errors (`Tags`, `Mesh`, and `Slot` in the grid widget). **Run the Fable sign-off on this diff when the limit resets.**

- **Movement and pursuit.** New `QRLocomotion.h` (pure, tested): `PickGait` picks idle / walk / run from velocity against facing, with hysteresis. `ClipRate` plays the walk reversed when backing up and never runs backward. `ChaseStalled` flags a chase that gains no ground.
  - Wildlife (`AQRWildlifeBase`), villagers (`UQRNPCBrainComponent`, smoothed velocity) and the player's third-person body use it.
  - New `QRMeshFacing` measures each skeletal mesh's forward axis from its bones and turns the mesh to face +X. `qr.DebugLocomotion 1` draws velocity (green), actor facing (blue) and mesh forward (red) for every animal and villager.
  - `AQRWildlifeAIController`:
    - A blocked path picks one detour side per stall episode. Flipping sides on every retry caused the left-right sway.
    - A chase with no ground gained (target in deep water, up a ledge, behind a wall), or 8 failed paths, ends in `DisengageTarget`. That clears every steering field and returns the animal to wander, or to flee if the target hurt it. The target is remembered for 25 s at that spot, so the animal doesn't re-acquire it at once. Log: `[QRChase] X stops chasing Y (why), N cm away`.
    - Attack ↔ charge has hysteresis, so a target at the edge of reach no longer jitters the state.
  - Juveniles still follow the herd lead: after a disengage they return to wander, which keeps its parent pull.
  - Dog: the fallback step stops inside 2.6 m of the player.
- **Walk-through wrecks.** Root cause: UE 5.5+ imports FBX through Interchange, which drops UCX hulls unless "import collision" is on. The art importer had it off.
  - `qr_apply_pbr_manifest.py` now turns import collision on for meshes whose FBX has UCX hulls. Walk-in wrecks (`poi_props`, 5 m or larger, with hulls) get Complex As Simple, so doorways stay open and stairs walk.
  - New `qr_check_art_collision.py`: `report()` is read-only; `run()` re-imports and repairs. It flags missing hulls, extra material slots (hull geometry merged into the visible mesh draws untextured and stretched), WorldGridMaterial checkerboards, missing UVs and Nanite / instancing usage.
  - New `QRCollisionCheck`: `GuardPawnCollision` on clearing and wreck pieces, plus the console command `qr.DiagnoseWrecks [m]`, which logs `[QRDiag] WALK-THROUGH` and per-slot material problems near the player.
- **Quick-access hotbar.** Slots hold the actual `UQRItemInstance`, so weight, durability and stack count are the item's own. Each item can sit on only one slot.
  - Bind items from pockets, rig or backpack: hover in the inventory and press 1–9, or right-click → Quick slot N / Off quick slot.
  - Worn gear and raw materials can't be bound (`UQRHotbarComponent::IsQuickUsable`).
  - Hand and offhand slots stay. Moving an item from offhand to hand (or back) is now a move, not a copy; that was a duplication bug.
  - When a stack is eaten, used up or crafted away, the slot refills from another stack of the same item. A dropped item just leaves the bar.
  - The wheel skips empty slots. Any open menu, or a visible cursor, blocks 1–9 and the wheel (`AQRCharacter::IsMenuBlockingHotbar`), so menu scrolling never switches items.
  - Save v15 adds `HotbarSlotGuids`, so slots restore to the exact instance; older saves match by item id.
- **Visible swap (~1 s).** The server lowers the held item for 0.45 s, swaps hands at the midpoint (out of view), then raises the new item for 0.55 s.
  - `SwapPhase` and `SwapTargetSlot` replicate; every machine runs the same lower/raise clock.
  - Rapid scrolling retargets the single swap. Picking the item already in hand while it lowers turns it straight back up. A repeat press of the slot coming up is ignored.
  - If the target is dropped mid-swap, you keep what you hold. With full storage, the stowed item waits under Needs space, with a notice.
  - Fire, reload, use and tool swings are blocked during a swap. The rules live in `QRHotbarLogic.h`.
  - New `HeldItemMeshTP` shows the held item in the third-person hand (`hand_r`) for other players. It tips away and back with the swap and arcs with swings.
- **Physical harvesting.** Left click with a Tool swings it (`QRCharacterTools.cpp`): 0.8 s cycle, contact at 0.3 s, 2.3 m reach.
  - At contact, the server sweeps a 9 cm sphere on Visibility and the interact channel; the nearer hit wins.
  - Wrong tool, depleted node or a wall: a jolt and a quarter of the wear.
  - Axe on a tree: work builds up to `GetWorkToFell` (4–9 hits by height; heavy axe 2 per hit). Then `Fell` yields every remaining charge once and replicates a topple: the trunk falls away from you, lands with a crack, rests and sinks.
  - Pick on rock: one chunk per `WorkPerYield` (2) hits. Blades and sickles cut one piece per stroke.
  - Each contact costs `ToolWearPerHit` durability (Codex's wear bar on the slot shows it). A broken tool says so and stops yielding.
  - Animals take `ToolHitDamage`.
  - F stays bare hands: twigs from trees, pebbles and fiber. With the right tool in hand, the prompt reads "Chop (left click)".
- **Needs PIE.** Most of this can only be confirmed in Play: the third-person hold angle on Manny's `hand_r`, the swap pose feel, felling time, topple direction on slopes, the shoreline disengage, and `[QRChase]` frequency. Test co-op too: a client swinging, swapping, and a remote player's view.
- **Known limits.**
  - Melee weapons (Weapon category) don't harvest.
  - Half-chopped work isn't saved.
  - No whoosh sound on a miss.
  - Tools damage only animals, not raiders.
## 2026-12-18 | Codex | Journal tabs and expedition menus

Discovery-filtered journal, local survival guides and menu presentation. Claude, connect the FinalClan record at the intended reveal. [Journal.md](Docs/UI/FieldJournal/Journal.md) includes the exact call and PIE checks.

## 2026-12-18 | Codex | Equipment, hotbar and survival HUD

Inventory art, stack badges, gear hints, tool wear and contextual vital warnings. Gameplay remains with Claude. Rebuild Editor before testing. [Changes, rationale and PIE checklist](Docs/UI/SurvivalHUD/REVIEW.md).

## 2026-12-18 | Codex | Mission, crafting and item presentation

[Claude review and test plan](Docs/UI/FieldKit/REVIEW.md). Brodey approved presentation code. Reconcile QRMissionHUDWidget and QRCraftingWidget .cpp/.h, QRItemPresentation.cpp and QRFieldCaptures.inl before touching these files. The new tracker shows count progress before hints. Crafting groups ingredient details, separates timing and moves queue controls. Seven exact item captures precede category fallback. No gameplay or input edits. Rebuild editor, no Python for UI. Standalone icon and source checks passed. Unreal build and PIE remain unverified.

## 2026-12-18 | Field tools and litter source art

[Field05](Art/Forest/Field05/Field05.md) supplies a stone pick, flake and alternate axe for the hotbar work. Keep the existing axe available. Check Grip and BusinessEnd sockets on import. Four decorative patches add leaf fall, curled bark, moss and amber spore stalks. Seven Blender FBX readbacks passed. Claude owns item bindings, animation, contact logic and scatter adoption. No code or tables changed.

## 2026-12-18 | Glassbark surface revision and playtest

[Shelf02](Art/Forest/Shelf02/Shelf02.md) revises five maps for the pale Glassbark canopy. Geometry, alpha masks and Lattice assets unchanged. Selective import with qr_import_art_packs run(packs=["Shelf02"], biomes=False) for existing installs. Check the actual tree path, shader, exposure and masked foliage in PIE. The playtest also showed walk-through wrecks, checkerboard hulls, reversed gait and swaying after pursuit. Claude owns runtime fixes, quick bindings and visible tool switches. Keep both equipment slots and juvenile following.

## 2026-12-18 | Codex | Nadir Power Cradle source art

[Nadir04](Art/Crash/Nadir04/Nadir04.md) adds seven shared-origin meshes for Thermal Cracks. The shield and folded radiator wings distinguish the power site from Bore Eight. Claude's art importer can discover the archive. Runtime placement, cold and power access, salvage and UE collision checks remain for Claude. Static source only. No gameplay or map changes.

## 2026-12-18 | Claude | Codex art packs: everything under Art/ is wired

Code: new QRCodexArt.h/.cpp (owns `qr.CodexArt`), new QRWreckAssembly.h/.cpp, QRCrashClearing, QRCrashSiteActor + QRWreckSection, QRMinorPOIActor, QRWorldGenSpawner, QRHarvestableBase + Glassbark / Lattice Bulb / Rustcap, QRMineralNode, QRResourceStreamer, QRProceduralScatterActor, QRForestForage.h, QRWildlandDressing.h. Scripts: qr_seed_biome_profiles.py, qr_import_art_packs.py. Uncompiled. Standalone tests pass: forest_forage, wildland_dressing (now with creek banks), wildland_terrain, and a stubbed-unreal palette test.

- **Regression fix from the previous batch.** The Codex forest swaps had renamed meshes the gather classifier keys on, so clearing logs, gravel, branches, plate fungi, broadleaf and saplings stopped being gatherable. `QRForestForage::Classify` now knows AmberShelf (fungi), CanalRosette and GlassbarkWhip (fiber), NurseLog and Deadfall (branch) and ShoreGravel (gravel). `SM_NAT_DEADFALL_*` stays decor (the match is case-sensitive).
- **Harvestable plants get Codex bodies.** `AQRHarvestableBase::BodyVariants`: one imported body per plant. The host picks it from the plant's ground position on a 1 m grid, so a re-streamed slot keeps its look, and replicates the pick (`BodyPick`, initial only), so clients match. Bodies that block pawns but ship without UCX get a trunk capsule (`TrunkCollision`, sized from `TrunkRadiusCm` or the mesh width).
  - Glassbark: Mature 8 m (×2), Young 6 m, Fork 12 m (×0.5, the occasional old giant). The Whip is never a harvest tree.
  - Lattice Bulb: Stand, Low and Sprout patches.
  - Rustcap: Stump, Log and Cave. Toxicity is still its own roll.
  - Ground forage (`AQRMineralNode`): Sticks → ForkedStick. Pebbles → BasaltChip, ShelfCobble and VesicleChip, near real size. The interact sphere is unchanged, so pick-up traces behave as before.
- **Biome dressing.** `qr_seed_biome_profiles.run()` mixes Codex alternates into the palettes. A share of each catalog mesh's weight moves to its Codex twin, so densities are unchanged.
  - 22 Codex meshes across the 14 biomes, 3–11 per biome: moss, Amber Cups, snags and falls, leaf drift, wind tufts, pebbles, saplings, the basalt boulders and blocks, the oxide and glass boulders, Sinter Ledge (Thermal Cracks only), Flow Beds, Rift Shelf and Rim Cliff.
  - Extras: Canal Rosette in Meltline and Wet Basins, Nurse Log in Wet Basins and Moss Fields, Pebble Pair in Glass Dunes.
  - Harvest species looks stay off the palettes (catalog rule: what looks gatherable must be gatherable).
  - `qr_import_art_packs.run()` re-seeds the profiles after a Shelf pack imports. `qr.CodexArt 0` makes scatter tiles skip Codex entries.
- **First Impact (clearing).**
  - Cradle 614 with its lid and torpor kit sits beside the pod. The broken console and two passenger cases are scattered along the wreck trail.
  - The background cryo cluster uses CryoFan.
  - Log: `[QRClearing] First Impact props: N Codex pieces`.
- **Creek banks.** Shelf04 CreekBar, plus DryCutbank higher up, along both banks of the clearing creek: 17–29 pieces per seed, about 15 m apart, with the ford and its approaches left open.
  - The wet edge is local +Y after FBX import (Blender −Y), turned toward the water. The test checks that direction.
  - The hulls block pawns, so server and clients build the same set.
  - Log: `[QRClearing] Creek banks: N CreekBar, M DryCutbank`.
- **Ring B wreck (POI_GALLEY_RIB_03).** Replaces the MinorCrash_Galley fragment when the B3/B4 pieces are imported and a 5×3 ground probe finds the pad flat. `SectionKind` 3 is replicated and builds on every machine.
  - Every piece goes in at one transform and scale 1, bypassing the 18 m fitter. Two Flow Beds rock beds hold up the raised ends.
  - Loot rings move out to the assembly's radius.
  - Name: "Galley Rib Three". Log: `[QRWreck] Galley Rib Three: Ring B set`.
  - If the probe fails, the Galley keeps its old fragment and logs a warning.
- **Bore Eight (POI_ENGINEERING_BORE).** Beside the first Razorstone Ridge in the POI plan (`bBoreEightHost` set by the spawner), in a flat-probed spot past the landmark.
  - The replicated `AssemblySet` builds it on clients too, undoing the landmark's fit scale.
  - Name: "Bore Eight Engineering Bay". Log: `[QRWreck] Bore Eight: ...`.
- No worldgen RNG or save changes. Seeds and saves are unaffected.
- Known caveats:
  - Ring B's support beds are sized from the ring formula, not measured.
  - The torpor kit's axis conversion is unverified.
  - The decorative clearing canopy now looks like the harvestable Glassbark.
  - Navigation and frame cost of the ~300k-triangle Ring B are unchecked.
  - The pebbles are small. If they are hard to spot, raise their heights in `AQRMineralNode::GetKindBodyVariants`.
  - In co-op, keep `qr.CodexArt` the same on host and clients. Wreck sets and harvestable bodies follow the host. The clearing props, creek banks and hero wreck hulls are chosen per machine.
- Test:
  1. Run `qr_import_art_packs.run()`.
  2. Start a New Survival game and grep the log for `[QRClearing]` and `[QRWreck]`.
  3. Walk the creek: wade in past a bank, cross at the ford, and check that wildlife still reaches the water.
  4. Gather a stick, a pebble, a Lattice patch, a Rustcap and a Glassbark.
  5. Visit a Galley crash and the first Razorstone Ridge.
  6. Compare against `qr.CodexArt 0`.
- First user build (2026-12-18) failed on four errors, all in older code: `const auto*` from a `TObjectPtr` in QRResourceForest.cpp, a local `Side` shadowing `QRClearing::Side` in DressImpact, and a local `Tags` shadowing `AActor::Tags` in the harvestable's tool check. The new .cpp files had reshuffled the unity batches. All fixed. Shadowing is an error in this project, so avoid local names that match `QRClearing::` constants (`Side`, `Half`, `Pitch`, `Extent`, `Pad`) inside `using namespace QRClearing`, and AActor members (`Tags`, `Owner`, `Instigator`, `Children`).
- Review notes (one Fable pass: no blockers, six minor findings, all applied):
  - Harvestable bodies are picked on the host and replicated. Before, clients re-hashed a rounded spawn location, so about 1 in 1,000 plants could differ.
  - Ring B and Bore Eight build from the host's replicated choice even when a client's `qr.CodexArt` is 0. `IsAvailable` (host only) still honours the cvar.
  - The Bore Eight host ridge mirrors its Razorstone cluster angles away from the bay (`AQRMinorPOIActor::AngleClearOfBoreEight`). The RNG draws are unchanged. The spawner and streamer now share `IsBoreEightHost` and `PlacementYaw`.
  - The Ring B search hint no longer mentions lit bays.
  - The wreck-assembly helper names (`FWreckPiece`, `SetPieces`, `LoadSet`) avoid a unity-build clash with QRNPCAppearance.cpp.

## 2026-12-18 | Claude | Codex art packs: one-button import + first runtime hookup

Code: QRCrashClearing.cpp, QRCrashSiteActor.cpp. Script: Tools/EditorScripts/qr_import_art_packs.py. Uncompiled; the extraction and manifest reading were tested outside Unreal (7 packs, 77 meshes, no missing sources, no name or texture clashes with QR_PBR_Manifest.json).

- `qr_import_art_packs.run()` handles every pack under Art/ (Shelf01–04, Impact01, Rib02, Bore03).
  - It unzips each pack into `Saved/QRArtPacks/Meshes`. Saved is git-ignored, so the checkout stays clean for the next pull. Re-runs skip files already there, and unsafe zip paths are refused.
  - It then feeds only that pack's records to `qr_apply_pbr_manifest.run`, giving `/Game/Meshes/{Flora,Rocks,POIProps}/SM_QR_*` with UCX collision and M_QR_PBR instances.
  - The canonical manifest and Content/Meshes are untouched. `list_packs()`, `run(packs=["Shelf01"])` and `run(extract_only=True)` are available too.
- Runtime, behind console variable `qr.CodexArt` (1 by default, 0 = the older meshes). Every swap falls back to the old mesh when the Codex one isn't imported.
  - **Crash clearing wreck:** the Impact01 table, applied as-is. CryoFan, SpineBreach, TallfallRelay and LuggageSpill replace the old POI props at the same fit sizes and sinks.
  - **Forest tiles:** decorative, no collision.
    - GlassbarkMature/Young/Whip replace the placeholder pines and sapling.
    - OpalFern and TideFern replace the two fern bushes. ShelfBoulder replaces the boulder.
    - NurseLog → log, AmberShelf → plate fungi, CanalRosette → broadleaf, ShoreGravel → gravel, Deadfall → branches.
    - Kind 2 stays `SM_FLR_GLASSBARK`, the harvestable tree's own mesh, so stands still match the trees you can cut.
    - The log says `[QRClearing] forest tiles use N of 11 Codex art meshes`.
  - **Clearing canopy and understory batches:** the same Glassbark, fern and boulder swaps.
  - **Hero wrecks:** BridgeProw for MajorCrash_CommandBridge and CoreManifold for MajorCrash_EngineeringCore, fitted to 18 m and centred by the existing section code.
- Not wired yet (all wired since, see the entry above):
  - Shelf03 fungi, moss, tufts and snags, the Lattice Bulb patches and Shelf04 landforms. These need biome placement in worldgen dressing.
  - Cradle 614, lid and torpor kit for the prologue.
  - Rib02 and Bore03 set pieces (shared transform, bypass the 18 m fitter, Razorstone Ridge placement).
  - BasaltChip and ForkedStick as pickup meshes.
- Test: run the importer, start a game, and compare the clearing under sun, shade and Jovianlight. Check the wreck burial (low relay, luggage), both hero wreck approaches and interiors, and frame time in the forest ring (the Glassbark trees are about 25k triangles). If anything looks wrong, enter `qr.CodexArt 0` in the console before starting a game to compare.

## 2026-12-18 | Claude | Photoreal villagers and raiders, saved looks (save v14)

Code: QRNPCAppearance.h/.cpp, QRNPCActor, QRNPCColonist, QRFactionCamp, QRGameMode NPC save, QRSaveNet v14. Script: Tools/EditorScripts/qr_setup_characters.py. Uncompiled; Unreal is unavailable here.

- Every villager and raider keeps the ControlRig mannequin on `MeshComp` as a **hidden animation leader**. The brain plays MM_Idle/Walk/Run on it exactly as before. The visible body is the QuantumCharacter pack (SKM_Head, SKM_Arms, SKM_Shirt_RolledUp_Blue, SKM_Jeans, plus vest, pouches, holster, patch and cap by job), added at runtime as `SetLeaderPoseComponent` followers. Raiders wear the whole SKM_QuantumCharacter kit, dyed black. The QC skeleton's body bones match SK_Mannequin by name and bind position (0.0 cm apart, checked from the assets), so the clips don't stretch it. Its extra bones are finger and toe helpers only.
- The look is persistent: `FQRNPCAppearance` (preset, seed, body type, uniform) is picked on the server from the name, replicated and saved (`FQRNPCSaveData.Appearance*`, Capture/ApplyAppearance). Older saves get the look their names give. The uniform is not saved. It follows the job: strangers Civilian, members by role (Guard vest + holster, Medic pale shirt, Scout pouches + cap, labour roles pouches), department heads Veteran.
- Bram's FuturisticWarrior pilot and any Blueprint or designer body count as **authored** and are never dressed. Any stock mannequin copy or the raw QC mesh counts as a stand-in.
- Body types: Asha, Cyra, Enna and Iona are feminine, the other starter and veteran names masculine, and unknown names follow a hash. **There is no photoreal feminine kit yet**, so feminine bodies stay on the Quinn mannequin. Log: `[QRCast] no photoreal feminine kit yet`.
- **Codex art request:** a feminine kit at `/Game/QuietRift/Characters/Feminine/SKM_QRF_{Head,Arms,Shirt,Pants}`, skinned to the UE5 mannequin skeleton in Quinn's bind pose. Name shirt materials `M_Shirt*` and trouser materials `M_Jea*` so they dye. Two or three alternative male heads, on the same skeleton, would also stop every man sharing one face.
- Colours: run `qr_setup_characters.run()` once. It builds `M_QRChar_<PackMaterial>` and `MI_QRChar_<PackMaterial>` under /Game/QuietRift/Characters/Materials. The dye divides texture brightness by its 1×1-mip mean and multiplies by Tint, so the scan's weave and wear stay. Without the script, people are dressed in the pack's beige and blue. Pack assets are untouched.
- Test: build, run the script, then start a New Survival game. Expect one `[QRCast] <name> dressed as ...` line per masculine villager. Check:
  - walk, run and idle have no seams at the neck or wrists;
  - the cap sits on the head, or `[QRCast] SM_Cap_Bege is centred at Z=...` says why it was skipped;
  - recruiting someone or cycling their job re-dresses them;
  - save and reload keeps the same colours;
  - raiders arrive in black kit;
  - corpses stay dressed;
  - frame cost with about 12 dressed people.
  `bUseModularAppearance=false` on an NPC restores the mannequin.
- Review notes (one Fable pass, fixes applied):
  - A mannequin is swapped only for one on the same skeleton.
  - The body is settled before the brain's first idle.
  - The level spawner and oversized villages no longer make identical twins.
  - Known cost: dressed NPCs animate even off-screen. That is fine for a village plus one raid; revisit at larger counts.
  - Three of the eight starters (Asha, Cyra, Enna) stay grey until the feminine kit exists.
- Still open: MetaHuman faces, first-person arms, skin-tone variation, a feminine kit.

## 2026-12-16 | Bore Eight engineering source art

[Bore Eight](Art/Crash/Bore03/Bore03.md) gives the Razorstone Ridge workshop an overhead crane, twin machine beds and a 4.2 m maintenance crossing. Keep Nadir separate at Thermal Cracks per master GDD v1.5. Use all eight meshes at one shared transform, full scale. FBX readback and sampled UCX checks passed in Blender. Claude owns UE import, access gates, salvage, placement, traversal and performance review. No changes to runtime code or game content.

## 2026-12-16 | Ring B multi-deck source art

[Galley Three to Whitebox](Art/Crash/Rib02/Rib02.md) spans two full ribs to give the wreck a recognizable civilian interior and a 56 m curved silhouette. All 15 FBXs share a pivot. Preserve their common transform and bypass the 18 m fitter. Seven empty pod stations include 614. The 3.4 m crew and service levels are proposed art. Blender reimport and UCX corridor and ramp sampling passed. Claude still needs to check import, player and NPC traversal, collision, materials, placement and performance in Unreal. No maps, code or existing game assets changed.

## 2026-12-16 | Brodey’s ship scale direction

Read [Meridian ship and wreck art direction](Art/Crash/Meridian.md) before building more wreckage. The 18 m assets are fragments of a 480 m vessel. Build full curved ribs and multiple decks with civilian, military and engineering spaces. Use the 2042 non-fusion technology baseline. The propulsion details are proposed and the prologue dates remain unchanged. This entry changes art direction only.

## 2026-12-16 | Codex | First Impact wreck art

[Impact 01](Art/Crash/Impact01/Impact01.md) adds 11 static source meshes and 51 UCX hulls. Keep cradle 614 unique to B4. The starter debris matches four clearing fit targets. Use cyan BridgeProw and amber CoreManifold per landmark so the sites read differently at a distance. Blender FBX checks passed. Claude owns selective UE import, sink and collision checks, kit placement and runtime hookup. No changes to gameplay, maps or existing meshes. See the pack for previews, placement dimensions and remaining effects.

## 2026-12-15 | Codex | Geology and creek margins

[Basalt Shelf 04](Art/Forest/Shelf04/Shelf04.md) contains 14 source meshes and 21 UCX hulls. Rock pivots already account for burial. The bank low side faces local negative Y. Keep grouped gravel decorative. Blender reimport checked, including convexity. Claude owns UE import, collision verification, resource assignment and placement. No runtime code, map or existing asset changes.

## 2026-12-15 | Codex | Forest floor, fungi and weathered wood

[Basalt Shelf 03](Art/Forest/Shelf03/Shelf03.md) adds eleven source meshes at catalog scale with three render previews. The Rustcap models share their appearance across toxicity states. Keep grass bent toward local wind and separate pebble-mimic succulents from loose pickups. Blender reimport and archive checks passed. Claude owns Unreal import, placement, collision and performance checks. No gameplay, maps or existing assets changed.

## 2026-12-15 | Codex | Glassbark ages and Lattice Bulb patches

[Basalt Shelf 02](Art/Forest/Shelf02/Shelf02.md) adds six source models and three Blender previews. Prefer these 8 m, 6 m and 2.4 m trees to the earlier oversized GlassbarkFork. UE integration is pending. Claude should check the masked leaf material, trunk collision, pickup alignment and LOD cost before assigning runtime paths. No changes to gameplay code or existing content.

## 2026-12-15 | Codex | Basalt Shelf forest art 01

Art only. [Source package and UE import steps](Art/Forest/Shelf01/Shelf01.md) cover 12 FBXs, shared PBR maps and packed Blender source. These are candidates for the canopy, white fern replacements, pickups and forest floor. Blender round-trip checked. No UE test or live mesh swaps. Claude owns runtime hookup after import. Preserve the existing resource slots and fallbacks.

## 2026-12-15 | Codex | First authored work orders and visible deliveries

Follow-up to 98e8590. See QRWorkOrders.cpp, QRDepartment.cpp and the first Woodcutter and Miner rows in DT_MissionsLeaderDirectives.csv. Two of the 124 data IDs now have explicit crew handlers. The generic recovery row is a separate service request. It grants no item or authored completion.

- In Survival, appoint a Gatherer and Miner at separate offices. Low stocks start a complaint visible in dialogue and the office. Each shortage escalates using on-duty time, a 6-hour delay, severity 12, awareness from aptitude and the canonical threshold 100. Expect more than one work shift. The HUD preserves onboarding and rotates simultaneous requests in one row every nine seconds afterward.
- Empty Yard, Empty Walls (LD_WOODCUT_001) needs a reserve of eight MAT_*_LOG units and two different wall GUIDs built or repaired after activation. Award +1 leadership XP, +4 team morale and 24 game hours of timber emphasis. A manual secondary priority still wins. Stone Before Ambition (LD_MINER_001) needs a reserve of twelve stone chunks or scrap combined. Award +4 team morale and unlock 25% longer mine search range.
- Deliberate first-pass interpretation of the data templates uses peak stock in regular depots within 80 m of the office. A stack already there counts once. You can use it after the next stock check. Cycling it or repairing one wall twice cannot inflate the totals. This allows pre-existing or traded material. Dedicated yards and extraction provenance remain open. Mission progress belongs to the colony, stays through replacement and pauses without a department head. Save v13 wraps the v12 work state. Always back up before saving.
- Office detail updates the roster and pack contents once per second. A shoulder log or field satchel follows the upper spine when present, with a root attachment fallback. Both are existing assets. Check fit on Bram and mannequins. Promotion waits for unloading. Player repairs can clear matching service reports.
- Verified the branch source audit, 27 standalone C++17 programs under UBSan with warnings as errors and 42 Python tests. Unreal itself is unavailable here. Rebuild Development Editor Win64, then run `Automation RunTests QuietRift.Colony.WorkSave` in the Unreal **command** console. It exercises migration and an in-memory archive, without writing player slots. No UE Python step. In PIE, check partial supply, follow during return, the HUD at low resolution, a save with seven logs and one wall, interrupted duty, and one-time payouts. Please resolve build or PIE failures here before expanding the remaining 122 directive rows.

## 2026-12-15 | Codex | Physical crew routes and repairs

Read DESIGN_COVERAGE.md before relying on older status tables. The audit includes the nested v1.4 archive and production roadmap. Crops used to jump into storage, haulers rebuilt fresh items, and the active villager stack lacked extraction jobs. The live actor is AQRNPCColonist. Keep the older survivor stack separate.

- QRHaulerComponent now handles workers on duty with one site claim per crew member. It scores nearby sources by shortage, distance and matching department focus. Gatherers and miners borrow real tools, take one ordinary unit per trip, spend durability and return to a local depot. Targets start at 16 for Glassbark logs or stone and 8 for secondary materials. No personal research for crew extraction. Pebble spawns stay available to players.
- Farmers carry their harvest. Haulers and idle construction crew can stage partial supply for real queued benches. Check demand again on arrival. Interrupted workers carry their actual remaining items back next shift. Death drops items on site. Claims and routes are transient. Work packs, outstanding delivery credit, trade XP and department guidance survive v12 saves. Pre-v12 walls start complete and healthy.
- Shift + click while placing a solid, window or half wall pays once and reserves that site. Normal click still finishes immediately. Builders or engineers work on location. F helps in four increments after exiting placement. Pending walls cannot support a roof. Survival upkeep starts after 48 in-game hours, requests service at 75% and bottoms at 50% without collapse. One Glassbark log or stone chunk repairs a wall. Workers require a stocked depot in pull range.
- Matching office heads can bias primary vs secondary tasks. Missing tools, storage, routes, bench inputs and repair supplies appear on profiles. Persistent problems use the merge patch escalation score with an initial 6 hour delay, severity 12 and aptitude-scaled awareness. HUD exposes one recovery at a time after onboarding. Successful service gives group morale. Rule tuning needs a playtest.
- Test a copy of a v11 save and a new Survival world in Development Editor Win64. Assign via F and release follow orders. Store an axe and pick, interrupt a loaded worker with follow, save, reload and check stock, durability and XP. Test two workers on one node, a canceled bench queue, full depot, raid, blocked route, half-built wall reload and a repair after five days. No editor Python import. Unreal is unavailable here. Motion still uses the existing NPC clips and swept local movement. Test narrow approaches. Long-range pathfinding, specialized depots, full work animation and the complete directive catalog remain open.

## 2026-12-15 | Codex | Settlement interiors and department leaders

Based on the colony notes, Leadership Bible v1.4, master design v1.5, JIM leadership addendum and Brodey's clarification about penalties. Keep the existing GameState colony leader for mission and food logic. Department offices handle team supervision separately. See QRDepartment.cpp, QRTeamRules.h, QRSettlementWidget.cpp and the v11 snapshot changes.

- Each villager keeps their original specialty when changing jobs. Older saves infer it from the saved role. Eleven jobs feed ten departments with Builder and Engineer sharing Engineering. F conversation shows fit and lets you set the role before promotion. Fixed missing Miner and Engineer choices and haulers continuing after a job change.
- One leader per department and one per physical office. New local leaders start at zero XP. They earn XP at their work post with working subordinates. Newly generated settlements try to place three experienced strangers on suitable ground outside camp. Existing worlds keep their residents. Death can shake a leader. Changing leadership costs morale and stability except when directly appointing a veteran replacement.
- Initial tuning to playtest includes +15% personal output in specialty, division by 1.15 in the adjacent job or 1.35 for unrelated jobs. A mismatched head suppresses all three buffs and penalizes the whole team including the head even at max level, per Brodey. Field work or escort trades office effects for a temporary +12 team morale. Recall removes the overlay. Escort follows the host using existing threat reactions.
- Each leader keeps Doctrine, Technique and Logistics. Field School offers a value roll within tier or a full reroll of one slot. Requires a second available leader. Both teams lose office effects during the course. A lost instructor pauses training pending a substitute. Confirm twice to spend tokens, usable food, medicine and scrap from loose inventory and nearby depots. Creative waives supplies. Costs scale with tier, prior trials and population. Recovery lasts 14 days. Repeat study at active Remnant sites supplies Proof Tokens since the old one-off reward could not fund a trial.
- B > Build > Cabin adds office, Field School, bunk and switchable lamp on a roofed deck. Exit placement and use F. Bunks supply the sleep target. Depot F moves stacks, preserving spoilage and instance state. In placement mode use F twice within four seconds to dismantle eligible pieces. Remove dependents and release assignments first. Return half the recorded paid materials rounded down per type. Older pieces and free builds have no refundable bill. Placement has a short settling motion.
- Back up saves before writing v11. No new editor Python import required for this batch. Management is host-only. Buffs have two shared choices per slot so far. Department-specific pools, full directive and condition coverage, dedicated field combat behavior and full construction character animation remain open.

Verification here passed 26 standalone C++17 executables with warnings as errors and undefined-behavior sanitizer, including 53,240 leadership combinations, plus 42 Python tests. No Unreal installation here. Rebuild Development Editor Win64 and test both a new Survival game and a copy of a v10 save. Check matched and mismatched staff at a working bench, XP while supervising, escort and recall twice without stacking morale, a trial saved halfway through, bunk routing after reload, lamp and storage persistence, and blocked removal of an occupied office or supporting deck. Verify the material bill and refund once in Survival.

## 2026-12-15 | Codex | Cabins and shelter

Started from e7db2126 on the shared branch. Brodey wanted a substantial building pass. The first goal is a walkable shelter that works with First Night. No map, config, asset or data table rebuild required for this change. Leave the earlier environment and wildlife setup steps below in place.

- B > Build > Cabin. Select a plan, aim, LMB place, R rotate or flip, B return to the same tab, G exit. The HUD shows the reason placement is blocked, available supplies and key hints. The selector consumes leftover wheel input. Creative skips costs and tech. Placement is host-only. Verify the native HUD at a small PIE size, custom ghost material parameters, menu focus, and remote door interaction in Unreal.
- QRFramePiece and QRFrameRules give 13 existing plans a common bottom-centre pivot, 4 m square grid and matching preview. The generator uses both bottom corners and centres. A 3 by 3 ground sample rejects steep, floating or wet foundations. Aim at a foundation edge for another foundation or wall. Full walls, window walls and doorway frames count toward a span. Half walls do not. Two opposite supports carry a roof or upper floor. This is placement validation only. Stairs, ramps, pillars, triangular pieces and ridge caps still use the old placement path. No demolition, collapse simulation or automatic migration of legacy meshes.
- F operates a door fitted to a doorway. Separate side and header boxes leave a 120 by 220 cm opening. Door state and the new anchor flag live in FQRBuildableSaveData. Old saves default to raw pivots. Keep those paths separate. Verify save, reload, duplicate prevention, player clearance and navigation. Pitched roof ends are closed by runtime triangles. The roof collision is a conservative box. Check imported roof axis and end material on the actual UE meshes.
- Cover now counts toward exposure and FIELD_SHELTER. Place a woven bedroll beneath a roof for three fibre bundles and one binding rope after cordage research. Rest uses the existing F confirmation and safety checks. The original field shelter remains available. Existing nonempty catalog costs and research gates take precedence over defaults. Fixed the seeder classifying WALL_DOORWAY as a door. An existing authored doorway may still cost two logs. Do not overwrite a customized table for this.
- Test in Creative first on level ground near the clearing. Try a slope and creek bank, extend a second foundation, fit a doorway plus an opposing window wall, add a roof and a door, then lay a bedroll inside. Try blocking the door and saving it open. Check a pre-change save and repeat with limited supplies in Survival. Watch for terrain collision channel differences and foliage interfering with footing traces. Run Tools/Tests/construction.cpp with C++17, test_cabin_plans.py with unittest and verify_cabin_meshes.py with a disposable headless Blender. Source geometry passed for all 13 meshes. The Blender assembly preview used sample grain and studio lighting. Unreal compilation, cooked content, replication and PIE remain unverified.

## 2026-12-15 | Codex | First Impact, forest floor and creek banks

Started at e0dc35e8. Brodey chose the environmental realism pass. This is runtime dressing for the fitted v4 L_DevTest wilderness. Kept seeded terrain heights, water mesh, two major wrecks, loot, collision, resource slots, map, config and save format intact. No binary assets added.

- The single straight silt ribbon at First Impact became a 35 m long tapered skid with twin cuts, low displaced lips, a debris fan, two small fires and a pulsing pod beacon. The relief sits above the existing floor and is cosmetic. There is no new hazard, pod egress sequence or quest site. The old trail remains on earlier terrain.
- The clearing and streamed canopy favor stands of Glassbark. The inner fringe avoids reserved trees, the village and forward sight lines. Three additional grass variants form short, slope-aligned groups. The existing nine nearby ground cover tiles own these batches and cull the extra grass by 62 m. In the editor console before loading the map, compare qr.GrassDensity 1 (default), 0.5 or 0 for the new tufts only. Already loaded tiles retain their instances. Verify frame time when crossing a tile boundary and check for white foliage on Brodey's actual assets.
- Shore gravel and reeds follow zero-depth segments of the clipped creek triangles. The sampler checks dry ground and skips the ford. They use the existing forest gathering logic. Verify F on either bank and in the water. Check [QRWild] creek shore counts, missing materials, actor pivots and whether grass hides pebbles. No fog cards.
- SkyManager reuses a height fog actor or creates one when absent. Dawn and dusk have more haze. Weather fades in and out for ice fog, dust and acid rain. Daylight attenuates during storms, retaining the noon setting and Jovian light. Disable Wildland Haze in SkyManager defaults before Play to leave map fog alone. Check overexposure, night visibility, the horizon and Jupiter. The existing sky tick requires auth GameMode and a sun. Remote client lighting and harvesting remain separate tests.
- The optional Detail shader uses the same 15 scan textures. Two large-scale soil reads vary tiling and break up layer boundaries. Existing M_QR_Wildlands stays intact as fallback. Close UE, pull, rebuild Development Editor Win64, then run once in the UE Python console with Play stopped.

```python
import runpy, unreal
runpy.run_path(unreal.Paths.project_dir() + "Tools/EditorScripts/qr_wildland_surface.py")["run"]()
```

If the wildlife setup is still pending, running qr_wildlife_setup.py with surface=True also does this. Wait for shaders and look for M_QR_Wildlands_Detail in [QRClearing]. Check cooking of the dynamic paths before packaging.

All 24 standalone C++ programs passed under GCC with warnings as errors and UBSan. All 41 Python tests passed. Offline checks cover 128 seeds, 383–476 dry shoreline candidates per seed before slope and landmark rejection, ford clearance, relief, tree spacing, grass scaling and weather bounds. Verified referenced content paths against Git and evaluated the graph math at 50,000 points with the 15 source JPGs. No Unreal Editor, shader compiler or gameplay run available here. Performance, appearance and interactions still need PIE verification.

## 2026-12-15 | Codex | Wildlife routines and family movement

Started from e8f2fb31 on the shared branch. Brodey asked to make the animals feel alive and reported runners standing still after fleeing. This extends the existing herd, creek, carcass and field study systems. No new save version, binary art, map, config or input changes.

- Starter groups now use nearby ground-tested placements. The third Ridgeback is an extra calf with its own random stream. The third accepted placement in a Ridgeback, Glasshorn or Shardback herd is juvenile. It uses a replicated 72% body scale and faster animation cadence. The lead stays awake near its calf, cues water trips, and takes a shorter escape leg beside it. These are scaled existing rigs, with adult species stats and loot. No persistent age simulation or new juvenile anatomy yet.
- Walking, crouching, sprinting and line of sight affect detection. Nearby harvesting and deaths trigger local reactions. Disturbances send hunters to a location without assigning a live target. Herd alarms stay local to the same species. Gliders postpone dives near a living player or predator. Ground feeding uses the existing shared meat pool and cooldown.
- A completed MoveToActor request could still leave a hunter outside contact. Pursuit now uses explicit point tolerance, capsule reach, visibility and the last sighting. Detours check body clearance and ground, including ways out behind the animal. Fleeing can end once the memory expires and the threat is out of sensory range. Watch for [QRRoam] retries. Treat the reported freeze as pending PIE confirmation.
- Added optional 6 s rest takes for 12 walkers, 12 s night sleep for nine foragers and 4 s feeding for five carrion eaters. Blender solves each rig's existing leg chains. Missing clips fall back to idle. Hold V within 35 m for a live activity readout. The Codex retains adult measurements. [QRCheck] reports movement, young, sleep, rest and feeding counts near the player at the two existing DevTest snapshots.

Validation here used Blender 4.3.2 with 16 rigs regenerated from the project's creature plans and neutral materials because local LFS binaries were absent. All 51 extra takes baked and passed FBX reimport, duration, bind pose, loop and applicable foot checks. All 23 C++ standalone programs passed under GCC with warnings as errors and UBSan. All 40 Python tests passed. No Unreal build or PIE here.

On Windows close Unreal, pull and rebuild Development Editor Win64. With Play stopped and the Git LFS rig sources present, run once in UE Python with Blender installed. This updates motion sets only. For a first-time full art import use the same call without the two flags.

```python
import runpy, unreal
runpy.run_path(unreal.Paths.project_dir() + "Tools/EditorScripts/qr_wildlife_setup.py")["run"](materials=False, surface=False)
```

Verify a new Survival start via the main menu. Approach the Ridgebacks quietly, hold V, sprint toward the adults, then withdraw and watch for regrouping and renewed grazing. Check sleep after dark and a noisy wake-up. Check the creek bank, a tree-lined chase, loss of sight around rock, and a guarded then abandoned carcass. Inspect for shoulder clipping, leg contact on slopes, controller stalls and frame time. Keep the full photoreal anatomy and texture pass open.

## 2026-12-15 | Codex | First Night and crafting wheel input

Started at d4e1edd1 on the shared branch. Brodey chose survival progression and reported that spinning the wheel at either end of crafting also changed the hotbar. No new editor script, config edits, map changes, binary assets or save format changes.

- Crafting uses GameAndUI. A scroll box at its limit can pass input to gameplay. The crafting widget now handles leftover wheel events after both child panes, and the character's wheel handlers check GetTopOpenModal before selection or audio. Number keys are unchanged. Check B, F at a bench, the queue, an empty filtered list and blank panel space. Scroll both ways at both ends, then close and check the belt cycles again.
- Four starting pockets were too tight for the tool ingredients. Gather four fiber and use B to weave a 3 by 3 Fiber Sling. It equips in an empty backpack slot and uses the existing field satchel mesh as a stand-in. No replacement of existing gear. A full pack now drops excess hand crafts nearby. Gathering adds amber focus corners, a brief first-person reach, material audio, named quantities and a separate overflow notice. The reach is a pose offset, still needs animation and audio review.
- First Steps leads from sling to pick and timber. First Night then uses live build costs and existing saved mission IDs. Milestones count out of order. Firecraft unlocks Cookfire, six stones and four sticks. Cordage unlocks Field Shelter, six sticks, four fiber and a rope. B opens crafting, Build... opens the picker. R turns the preview, LMB places and G cancels. The native plans cover old or missing build rows. Test slopes, water, overlapping pieces, save and reload. Shelter uses existing cloth, logs and bedding with a query-only rest volume. Check the preview, final scale, lighting and collision in PIE.
- F at a cookfire cooks 15 meat IDs plus ripe lantern berries or lattice tubers. Four extra forage candidates around the pod use new stable slots 1038 through 1041. Rustcap variants still share an item ID, so keep them out of safe roasts until toxicity survives picking. Six-second camp recipes check freshness on the actual consumed stack. Use I, right-click the meal, Equip, close inventory, then RMB. Held use follows the hand slot. Check the condition in Inspect. Fresh and spoiled stacks stay separate. Check a partial stack, a full pack and cancellation. The transient freshness of an in-flight roast refund is not serialized across a save/load.
- A safe sip from the starter canteen counts, as does filtering or purifying water. Test topping up at the creek and F with the unsafe canteen at a fire. Open fires warm within 4.5 m and stay lit without a fuel bill in this pass. Night and weather now affect core temperature. Cover reduces exposure. Watch the vitals in cold and hot weather.
- F at the shelter previews costs. F again within five seconds takes a daytime nap of up to two game hours or sleeps to dawn at night. Solo only. Check low supplies, low oxygen, bleeding, living predators within 12 m, fatigue, food and water costs, stored food aging and day rollover. The existing time skip advances world systems and now loaded inventories, but does not simulate every missed AI, injury or crafting tick. Staying awake through dawn counts too. Procedural missions resume on their timer once the opening objectives are complete.
- Local checks passed with g++ C++17, warnings as errors and UBSan on 22 portable programs, plus 39 Python tests. First Night covers all 32 milestone combinations, every minute of the day, rest costs, exposure, freshness and ingredient coverage. A separate temporary harness compiled the actual three wheel handler bodies with stub UI state. It blocked 200 wheel events and both clicks while open, then allowed both directions after close. No Unreal installation here. Rebuild Development Editor Win64 and test Main Menu to Survival plus Continue before assuming any engine behavior is verified. Multiplayer camp placement is host-only. Remote interaction and replication need their own pass.

## 2026-12-14 | Codex | Creek, forest gathering and stalled wildlife

Started from 27b67a20 after Brodey's playtest. Screenshots show Hardware Sweep, so verify First Steps on the new build as well. No new editor script, config, map or binary changes. No UE build or live playtest available here.

- Three upright fog cards at the ford match the three rectangles. Removed those cards only. The separate log explicitly identifies SingleLayerWater on SM_Jungle_Waterlily1 through 4. Pool and lily components select the non-Nanite mesh path before assignment. The procedural creek binds MI_Water_Jungle directly and skips placing hidden lilies at the pod. Check the crossing from both sides and the water shader after compilation. A checkerboard surface may still require a material repair in UE.
- The large fern and gravel batches were collisionless visuals. QRResourceForest now gives nearby instances standard interaction targets using the existing hand yields, prompts, game-hour regrowth and save memory. Negative slots are assigned by position and resource kind. Spawn within 8 m and retire after 12.5 m. An emptied instance shrinks in place without reordering the batch. Covers ferns, broad leaves, brush, reeds, ferric blooms, plate fungi, branches, gravel and basalt. Plain grass and most canopy remain decorative. Targets follow the host's loaded batches. Dedicated server and remote forest harvesting need separate coverage. The non-Nanite fallback for understory leaves needs a visual check on the white fronds.
- The added ring proposes six loose stone piles, two sticks and two fiber plants 3.6 or 5.8 m out. Those close pebbles supply a shard for knapping. Additional stones use one jittered candidate per 12 m square with dry-ground, slope and landmark exclusions. Existing slot numbers remain intact. Interact range now reaches 3.25 m for ground resources only. F refreshes focus before dispatch. Test in Survival, repeat after walking out of range and after a save and reload.
- The controller used to repeatedly request the same 35 m escape destination and ignored failed moves. Escape legs now cover up to 11 m while keeping the safe distance. A failed path or 1.75 seconds without progress during wandering or flight tries short grounded movement around obstacles. A repeated failure logs [QRRoam]. Re-test a grazer near a ridge, follow until it resumes roaming and approach again. Verify no lingering frozen animals, flee loops or performance regressions. The exact in-editor cause is still unconfirmed.
- Passed 21 standalone C++ executables with UBSan and 37 Python tests. The new test exercises mesh classification, negative save keys and 56,448 placements across 128 seeds before terrain exclusions. An isolated harness of SyncMemory checked partial, depleted, revisited and regrown states. HISM interaction, water rendering and navigation still need UE 5.7 testing.

## 2026-12-14 | Codex | Carrion and evidence

Started at 4d087553. Brodey wants remains to lose food value, bring in flying and ground scavengers, and tell a story when several animals have died together. This supersedes the temporary 90-second timer.

- AQRCarcassSite uses the game clock including time skips and each native animal's CarcassDespawnHours. Eight hours on the default twenty-minute day gives 400 seconds. Fresh yield drops in quarters at 60, 120, 180 and 240 seconds, rounded up. The body remains studyable until 400. Stage tint uses the existing Tint parameter where available. No skeletal decomposition asset. Stopped the hidden hitbox and nav invoker on death and grounded rolled static bodies from their bounds.
- One death roll. Only actual uncollected FOD_*_MEAT* drops lose quantity. Hides, other nearby loot and the player's inventory are untouched. The pickup catalog handles unseeded cuts. Nearby awake scavengers and predators can path to food, interrupt for danger and eat one portion after four seconds in reach. There is a 12-second site cooldown. No extra ground predators spawn. A group of three bodies within 45 m raises the predator attraction radius from 42 to 110 m.
- Hold V for condition and portions. K records the last examination per species including cause where available, how many share it, species count and matching herd IDs. Same-species remains without matching herd data get a possible herd loss note. Lack of a recognized killer stays undetermined. Live observations keep the last report.
- One feeding flight per eligible exposed site, limited to six active globally with nearby spacing. Used existing Pale Rafter for singles and Carrion Choir for clusters. Targetable, fall under gravity, can be studied and yield one raw meat on landing. Their remains cannot summon another flight. Small moving Ironmantle beetles are collisionless local instances within 17 m. Existing static meshes follow procedural motion. Future art pass needs real rigged flight, landings and feeding poses. Test canopy clearance, silhouettes, placement and performance in a large herd.
- Passed 20 standalone C++ executables under UBSan including 993,288 decay combinations and 37 Python tests. Checked 20 journal IDs, 18 meat drop rows, 3 mesh paths and replication field registration. No Unreal build or PIE here. Rebuild Development Editor Win64. No new Python, config or asset changes. Check an open kill, then three overlapping sites, partial pickup, feeding, time skip and cleanup. Journal entries and mission flags use existing saves. Active sites and visitors are session-only. Validate multiplayer separately, especially remote legacy death poses and journal ownership.

## 2026-12-14 | Codex | Field journal and First Steps

Started at 76116fcb. Brodey asked for practical Survival objectives and an observation loop for living and dead animals. The next pass will link remains to decay and scavengers.

- Hold V for 1.2 seconds within 35 m, release or change targets to reset. The first visibility hit clips selection of collisionless remains. K opens the latest Fauna entry. Notes cover all 18 current native species, with generic legacy support. Codex save data holds descriptions and encounter counts. Reobserving a known target can progress a later matching research task without duplicating a discovery event. The director retries binding after late possession.
- First Steps uses current pack counts, hand recipe data, research and queue status. Gather sticks, stone, sparkstone and fiber, twist cordage, craft the stone pick, then obtain an axe and a log. FIELD_STONE_PICK requires hand craft completion. FIELD_FIRST_LOG accepts any of five log types even if collected early. Both use existing mission save IDs. Random rolls wait until both finish. FIELD_FIRST_SPECIES is optional. Existing missions remain intact. Creative bypasses the guide.
- Passed 19 standalone C++ tests with UBSan and 37 Python tests. All 18 species IDs match journal entries. No Unreal build here. Rebuild Development Editor Win64, no new Python. In solo PIE test cancel, occlusion, repeat observations, collecting out of order, spending materials, saving and reloading. Uses the existing host GameMode and world Codex. Remote client journal persistence and shared progress need separate co-op work.

## 2026-12-14 | Codex | First Impact material warnings

Started from 4686a9b2. Brodey's screenshots show a playable forest, HUD and First Impact. They do not confirm the exact build revision, all UI flows or wildlife behavior. The repeated Nanite line explicitly names translucent M_DustSpots on SM_Mineral1. An earlier log names SM_Cave_Hexa4 as well. The five Map Check lines show parent and instance names but the ends of the usage messages are cropped. Verify in a fresh session.

- Magnet and Sunwire share SM_Mineral1. The harvestable mesh path now checks component overrides and mesh slots before assigning the streamed mesh. Only the named translucent dust layer requests the component's non-Nanite fallback. No global renderer change, material replacement or source mesh resave. This covers newly bound harvestables, not a manually placed copy of an ore mesh.
- The existing PBR importer checks instanced and Nanite usage once per parent during nature imports, including graph cache hits. For this already-imported installation use only repair_scene() in MANUAL_EDITOR_TASKS.md. It can resave M_QR_PBR, M_QR_PBR_Coat, M_QR_PBR_Foliage and MM_Rocks if flags are missing. MM_Rocks is a tracked Fab asset. Preserve local edits. No asset binaries, maps or config changes in this commit. Do not rerun the full import or the old map dressing for this issue.
- The slot audit prints [QRScene] lines for ten meshes including both pine variants and the four crash props. It detects absent slots, the default grid and missing or neutral QR albedo. It cannot establish shader correctness. Glassbark's pale bark is deliberate per PLANET_MATERIALS_SCIENCE.md and qr_flora_catalog.py. The dark starter wrecks use the POIProps path. No evidence yet that their darkness comes from these flags. Inspect slots, actual lighting and physical ground contact before changing art.
- Passed 18 standalone C++ executables under UBSan and 37 Python tests including five new editor substitutes. A separate local C++ harness checked 50 slot/override combinations against the new binding logic. No Unreal build or actual editor asset repair here. Check [QRScene], wait for shader compilation, restart and run PIE again. Confirm both ores remain visible and harvestable, check Map Check and capture the full new warning lines if any persist.

## 2026-12-14 | Codex | UI Phase 6, journal, catalog, settings and recovery

Started at 0f2b0941, the standalone repair for Brodey's Visual Studio report below. Both commits need a Windows UE 5.7 build. Keep the repair as a separate checkpoint. The changes here address cramped screens, unclear inventory actions and feedback during respawn. No new setup scripts, config files, assets, save fields or input bindings.

- K opens the Codex on All entries. Filter by category, name or stage. Unidentified entries withhold names and item details. Sampled items show art and physical stats. Known and Mastered records count toward the filtered research total and show descriptions when available. The record count is the number of Record calls, not unique encounters. Stage changes refresh the journal. Repeat observations without a stage change show on reselect.
- Creative Tab lists 18 results per page from the existing QRItem scan. Only the selected definition requests art. Search and page changes clear selection to prevent accidental assignment. The nine shortcuts show the current items. A replacement keeps the old item in inventory. The existing assignment path is authority-only and has no server RPC. Remote clients can browse but cannot create local-only items through this menu. A future co-op change needs server validation. The initial scan still loads the definition list synchronously.
- Settings shows units, Defaults and Undo changes for all five options. Live changes still reach the pawn, view, interface and audio. Flush on widget teardown to avoid disk writes throughout slider drags. The title menu explicitly focuses Settings. Esc keeps current values like Done.
- Death uses a fitted, non-interactive card with a progress line and the world clock so pause also pauses the countdown. GameMode still owns the timer, removal and revival. Remote death overlay delivery has not been verified.
- Ran 18 standalone C++ executables under UBSan and 32 Python tests. New field_panels.cpp covers page bounds including 0 and INT_MAX, invalid settings and countdown edges. Checked widget declarations, callback bindings and the earlier diagnostic sites. No Unreal Editor, UHT or UMG rendering here.

## 2026-12-14 | Codex | UE 5.7 Windows compile repairs

Brodey's Visual Studio report matches 44ad0689. Keep this repair separate so it can be built on its own. Four sites account for all nine C++ error lines. MSB3073 is the failed build command. The 18 CS8981 entries point into engine third-party Build.cs files. Leave engine names and warning policy alone.

- Removed a malformed duplicate Colors declaration and restored the missing UV reserve in the sector mesh. The replication macros now have the OutLifetimeProps argument they reference for LayoutSeed, Pads and GroveMap. No layout or replication data changed.
- Shared buttons use a uniform four-unit Slate outline radius. The hotbar lambda uses CellInset to avoid shadowing UUserWidget padding. Nine widget constructors now call SetIsFocusable and the HUD image uses SetDesiredSizeOverride.
- Renamed the Blueprint-callable death overlay method to StartCountdown and updated GameMode, its only tracked caller, to avoid hiding UUserWidget initialization. Reconnect any local custom Blueprint node using the old countdown name.
- Cross-checked all reported project sites, ran 17 standalone C++ programs under UBSan and 32 Python tests. No Unreal toolchain here. Close UE and rebuild QuietRiftEnigmaEditor Development Win64 before testing the menus and terrain. No config, asset or editor script changes.

## 2026-12-14 | Codex | UI Phase 5, research, conversations and construction

Started at 297c698 on the shared branch. Brodey is away from the desktop. The new UI passes have no Windows playtest yet. Keep the same branch and preserve local map, config and Blender changes. No new Python, content assets, maps, save fields, input bindings or gameplay balance changes for this pass.

- Research Bench has separate project and detail panes. Search within Open, Locked, Learned or All by technology, family, recipe or station. Click a prerequisite or Leads to link to switch to All and jump there. Inspecting never starts or pays. The separate project button uses the existing bench path. Supplies are spent once. Study parts remains colony-wide and keeps the items. Pure Field Notes require pickups. A completed project leaving its filter does not automatically put a different payment under the pointer.
- Construction sorts stocked pieces ahead of shortages and locks. Search or use All, Stocked, Stations and Locked. Only research locks block selection. Shortages still allow ghost preview. Live counts use the same player inventory as placement. Selecting or closing returns control, G exits build mode outside text entry. Escape clears search then closes in both pickers.
- The cookfire has conflicting source data. qr_seed_data_tables.py names RS_COOKING_T0, native station specs and the research import use TN_PRIM_FIRE for construction. Both screens now use the placement component's RequiredResearchFor, respecting the installed catalog row first and native fallback second. This preserves gameplay. The separate cooked recipe gate still belongs to Cooking. Verify the installed row before changing progression or reseeding.
- Villager conversations display the actual trust threshold, current need, order and role. The pinned reply scrolls separately from actions. Goodbye remains visible and Esc closes. Existing RPCs, gift effects, role cycle, trust checks and 8 m leave distance remain unchanged. Scripted dialogue has a bottom panel with scrollable lines and a fixed Continue. The preview uses illustrative inventory, scene, values and timing.
- Ran all 17 standalone C++ executables under UBSan and 32 Python tests. New field_menus.cpp checks 1,152 project combinations, eight build states and 10,100 trust samples. These cannot validate Unreal Header Tool, UMG input or the actual installed data.

### Combined Windows check for Brodey and Claude

1. Close Unreal, pull this branch with --ff-only, rebuild Development Editor Win64. Back up QuickSave before testing a new game. No Python import for the UI. The earlier wildlife setup is separate.
2. Start at Main Menu, check the orbital image through Continue or New Game and verify controls after reveal. Try a small docked viewport and fullscreen, at 80% and 135% UI scale. Check the active canteen, mission distances, low vitals, I → List view, dragging to a gear slot, B search and Escape, pause → Settings → Resume. Verify map travel in a packaged development build too.
3. At a research bench, use All → Hafting → Knapping and inspect the missing discovery. Test a paid project, Stop and Resume without charging twice. Check that Study parts keeps items. Check a station against Construction, especially Cookfire. Search for a material, inspect a locked piece, preview one that is short, rotate with R and leave with G. Check typing G in search and clicking empty panel space.
4. F on a survivor. Check a long need, trust before and after chat or a gift, joining, Follow, Wait, Back to routine, Change job and Goodbye. Verify movement after Esc, a conversation ending naturally and walking away. Host/client status still depends on existing replication.
5. K → All entries. Check search, unknown names, a sampled item, research totals and a long entry. Esc clears search before closing. In Creative, Tab → search → page → select → replace an occupied slot. Verify inventory, rejected actions and Tab to close. Verify Survival still blocks the browser.
6. Test Settings from the title and pause menus. Change all five options, try Defaults → Undo changes, then change one and reopen after Done. Verify keyboard focus, cursor, 80% and 135% layout. Test death and revival, including pausing mid-countdown, then confirm one pawn and working hotbar.

## 2026-12-14 | Codex | UI Phase 4, HUD, equipment and pause

Started at 1663c911 on the shared branch. Kept the existing HUD regions, interface scale and seven equipment targets. Brodey wants the field UI to feel consistent with Jovian Dawn while leaving more of the game visible and fitting a docked PIE window.

- The vitals use five original mask icons, explicit labels and a numeric exclamation mark at or below 20%. This is a visual warning only. Oxygen still appears below 95%. The nine hotbar keys have their own corners, separate from the icon and amount or liquid safety. Gold marks the active slot and caption. The right readout shares the palette. Mission titles wrap separately from their progress and scout distances. The one-second update reuses existing rows.
- Press I and click List view to read full names and condition, then Suit view to return. It starts in Suit each time inventory opens. The same click, hover, context and drop handlers serve both layouts. The armour summary sums the existing three contributions and mirrors the survival cap. Durability bars only appear for items with a positive maximum. The second hand indicates when it is occupied by the main item. Both removal paths now report a refused container removal. No change to item ownership, stats, authority, saves or input mappings.
- Pause uses the title menu's action style and a generated gradient over the current scene. The mode comes from game state, day and lighting from game mode when present. Network sessions say Menu to avoid claiming the simulation stopped. Keep existing save completion, travel and settings flows intact. The offline MP4 illustrates layout with sample data and scenery. The landscape in it is purely a demo backdrop.
- Passed 16 standalone C++ programs under UBSan and 32 Python tests. field_console.cpp checks both gear layouts and belt fit across 5,040 scaled slot cases, durability boundaries, warning thresholds and mask pixels. These tests do not render UMG. No local Unreal build. No new Python, asset import, map or config changes.
- Windows follow-up with UE closed, pull and rebuild Development Editor Win64. Test small docked PIE and fullscreen at 80% and 135%. Check low stats, oxygen recovery, selection and inactive canteen safety, long missions, switching views with a selected item, dragging to both layouts, right-click inspect, armour totals and removing a loaded then emptied pack. Check Esc, Settings and return, confirmed save feedback, failed travel recovery and Resume. Also verify the preceding orbital pass in a packaged build.

## 2026-12-14 | Codex | UI Phase 3, Jovian dawn

Started at 0e97c8e9. Brodey wanted the loading screen to feel like looking down at the moon from orbit. The main menu, live viewport and synchronous travel now share the same sunrise and typography so the scene stays coherent through OpenLevel. See LOADING_SCREEN_DESIGN.md section 11. No changes to saves, world generation, gameplay, maps or project settings.

- The original generated JPEG is in normal Git at QuietRiftEnigma/Resources/UI/JovianDawn.jpg. Build.cs stages it as UFS. No LFS, Python or editor import needed for this UI pass. Keep text separate from the picture. Retain the dark fallback and game-thread resource creation if changing art.
- Each view has its own Slate instance. The MoviePlayer receives the last real percentage and a throbber while the game thread is blocked. The live widget resumes the usual stages, tips and fade. The menu uses a shaded left edge and translucent buttons. Its scenery must never intercept clicks.
- Verified 15 standalone C++ tests with UBSan and 32 Python tests. The new orbit_layout test covers 4,949 framing samples from 9:16 through 32:9. An initial portrait crop lost the sunrise, so the horizontal anchor is now 66%. The offline preview uses sample timing and approximate fonts. It cannot verify Slate rendering.
- Outstanding on Windows with UE closed, rebuild Development Editor Win64. Check Main Menu, both new game modes, Continue, Settings, overwrite warning and return to menu in PIE. Check narrow windows, input after reveal and repeat travel. Test a packaged development build separately because PIE skips MoviePlayer. Look for `[QROrbit] Jovian dawn 1672x941 ready`, the same framing during the travel handoff and no jump to 100% before loading finishes. Check that the picture returns on the second trip.

## 2026-12-14 | Codex | Wildlife Phase 2, special movement

Started at ac5ef7b. Checked the 37 rig entries, native classes, biome rules, PLANET_MATERIALS_SCIENCE and the actual custom skeletons first. This covers the five remaining native species from the rig importer. The 20 CSV-only species still lack gameplay classes. The dog stays separate. The existing spawn tables and starter population stay intact. Look in the biome rules or place one of each actor in a temporary test level to see these.

- The Nestweaver now skims between glides using the graze slot, outside the ground herd and water logic. The grounded Suture Wisp lashes its ribbon with four legs planted. The legless Trench Digger counter-rotates its two collars and changes tempo during its existing tunneling flag. Forty Fogleeches surge together with staggered wingbeats. These are motion cues. No new status effects, digging simulation or free-flight pathfinding.
- Shellmaw already had a trapdoor snap authored as A_Run. The saved set now uses this at contact and A_Walk for movement. The buried animal waits in place and is concealed from routine wildlife scans. The old player threshold of 36 cm was inside its collision radius. The buried scan uses the existing 180 cm radius and checks visibility. A snap consumes the opening swing. Surfaced movement respects injury, pursuit and the existing 20 s rebury cooldown. Predators consider the closest eligible player if no wildlife prey is available. Test the existing 90 damage snap for fairness at the basin, including a wall between actors, retreat, a second player and a companion. Do not increase starter predators before testing.
- After a full Windows editor rebuild, run the SAME qr_wildlife_setup.py command below with PIE stopped, even if Phase 1 ran already. Blender and hydrated source FBXs required for the four new takes. The helper fills missing clips under Saved/QRWildlifeMotion and imports them into the appropriate species folder. Animation-only FBX stack names now explicitly match their tokens. No maps, LFS assets, project settings or save changes committed.
- Ran 14 standalone C++ executables with UBSan and 32 Python tests. Blender 4.3.2 reimported the 25 additional clips using locally rebuilt geometry with simplified materials. Optional regression test from the project directory in a separate process after setup is `blender -b --factory-startup --disable-autoexec --python-exit-code 1 --python Tools/Tests/verify_wildlife_clips.py`. Checks include loop closure, bind transforms, fixed feet, moving collars and swarm spacing. A first pass found bind offsets on the swarm and drifter. Neutral endpoints fixed them. Preview used those reconstructed rigs plus the original Shellmaw take, with presentation timing and substitute colors. Original LFS files, Windows UE compile, imports, PIE, replication and final materials remain unverified.

## 2026-12-14 | Codex | UI Phase 2, inventory and crafting

Started at d01204c on the existing shared branch. No changes to maps, binary art, the input map or DefaultEngine.ini. UI Phase 2 only needs an editor rebuild. No new UI Python command. The separate wildlife / ground setup in the previous entry still applies once after rebuilding if it has not been run.

- I opens storage. Click to select or drag from a bag to a grid or gear. R turns the pending footprint. Esc cancels. Preview snaps the top-left to the cell under the pointer using the actual scrolled and scaled geometry. Invalid releases do not commit. Click equipped items to remove them. Needs Space keeps items with no grid address accessible. Sort storage packs each grid separately by area and category without changing the inventory array, hotbar identities or worn slots. A failed plan leaves the old layout alone.
- Right-click loose stacks to split one or half. A new stack needs a real slot and free rectangle, gets a fresh GUID, copies instance condition and never fires pickup progress. Splits reject liquid or loaded state. Split and sort are authority-only, intended for solo or host play. No new online RPCs. Existing save version stays the same. The old restore retried swaps twice, which could never move two items occupying each other's cells. It now clears temporary addresses before restoring valid saved rectangles and auto-places leftovers.
- Inspect has colored comparisons against the matching slot. Actual armour contributions are shared with RefreshArmour. Tooltips use existing master CSV tier and rarity when provided. Seven-slot 2D suit diagram with separate layers for each equipped slot. This is schematic, not an outfit mesh viewer. Existing designer silhouettes and rendered icons win. The 23 reusable fallback illustrations cover missing textures, including transient definitions. No new binary art to import. The optional qr_seed_items.generate_icons capture path isolates the subject and saves a new texture before updating any reference. A failed replacement can leave an unreferenced generated texture. Avoid forced refresh unless explicitly needed.
- B or a bench opens search, category, Craftable and Favorites filters. Pin stores recipe IDs in local GameUserSettings, shared across expeditions. Craftable calls the same component check that reads reachable ingredients. Filters do not bypass research. Settings → Interface size adjusts the shared menus and HUD from 80–135% within the existing viewport limits.
- Verification here included 14 standalone C++ programs with UBSan and 31 Python tests, including 3,000 packing layouts, 128 distinct equipment masks, icon save failure mocks and drag math. Temporary C++ harnesses with engine stand-ins exercised all 24 full-pocket permutations, split conservation / authority, rollback and all 281 catalog IDs with CSV category stand-ins. The illustration sheet was inspected outside UE. No Unreal compile or PIE available. Windows checks should include scaled drag/drop in a scrolled pack, invalid drops, rotating, removing, split food and spoil state, sorted save/Continue, hotbar, toggling a pin across restart, depot ingredient changes, long gear names, controller focus and the small PIE window. Check the underlying v4 terrain and wildlife build in the notes below before expanding the roster.

## 2026-12-14 | Codex | HUD fit and inventory handling

After 4e327fb. Brodey wants UI fit and usability kept high priority throughout the overhaul. A fixed 738-unit hotbar could overlap the independently anchored vitals. QRFieldGeometry now gives those elements, the lower-right readout and objectives separate viewport regions. QRFieldUI fits each to its own region. The active item has a full caption including liquid amount and safety, and inactive canteens still show Safe / Unsafe / Empty. Main, pause and settings panels can scroll if a message grows. Crafting Escape clears a populated search, then closes. Recipe outputs and worn gear use existing icon references where available.

Inventory now has separate weight and volume bars. The sprint warning reads IsSprintBlocked. Selecting an item lights legal top-left grid cells using the existing IsRectFree and the pending orientation. R updates the hints without moving anything, a failed drop keeps the selection, and missing items clear it. No inventory capacity, recipe unlock, stats, save format or input map changes. 12 C++ executables and 27 Python tests passed. Geometry coverage includes 224 combinations of width, height and DPI plus 756 popup cases. These are bounds checks, not rendered screenshots.

Next checkpoint for Brodey and Claude on Windows. Back up Saved/SaveGames/QuickSave.sav before testing New Survival Game. Close UE, pull this branch with --ff-only and build Development Editor Win64. With PIE stopped run the one command below (same entry as the wildlife notes). Verify [QRsurface] and [QRmotion], then start a new Survival game. Old saves keep their generation version. Check the Main Menu, Escape, settings, B, I, large bags, rotation, gear swaps, active canteen, mission text and lower HUD together in a narrow docked PIE window and fullscreen. Check the [QRCheck] snapshots at 2 and 80 seconds. No engine build or PIE was possible here. Preserve local map and DefaultEngine.ini edits.

    import runpy, unreal
    runpy.run_path(unreal.Paths.project_dir() + "Tools/EditorScripts/qr_wildlife_setup.py")["run"]()

## 2026-12-14 | Codex | Forest floor, waterline and survivor camp

After 7508d83. Scope is the fitted v4 map. QRHabitat now carries the macro-biome as an index in the same 40×40 replicated field. The original canopy weights and harvest slot RNG are preserved. Rebuild host and clients together. Both procedural terrain meshes get world-space RGBA masks for moss, silt, frost and basalt over hardpan. Slopes expose rock, creek margins get silt, the worn pod clearing blends back into the seeded biome. No Landscape, map, config, save schema or major crash site changes. More detailed local foliage uses the existing 9 near tiles with the same culling distances. Added bankside reeds, fungus clusters, short fallen trunks with root and branch pieces and gravel. The campsite, second damaged cradle, sparks, low mist cards, moving reeds and nearby wildlife calls are cosmetic only. Existing profile ambience takes priority over the forest loop.

Same one-time qr_wildlife_setup.run() below now also calls qr_wildland_surface. It only imports missing maps (up to 15 existing scan files), builds /Game/QuietRift/Materials/Ground/M_QR_Wildlands if absent and leaves existing materials alone. Pass surface=False to skip. Missing material uses the existing ground fallback. If [QRsurface] reports a graph error, do not save an incomplete generated material. Check [QRClearing] for the selected material and make sure the new shader compiled. Include this material in packaged cooking. Check [QRCheck] at 2 and 80 seconds on a new Survival start. Verify pods and bedrolls at the start, unobstructed view toward the grazing area, mist opacity, audio levels, creek, frame time and shader transitions. Asset orientation, proximity, streaming cost and the real shader still need an Unreal playtest.

12 standalone C++ executables passed under UBSan including bank and biome blending, 27 Python tests passed including mocked material links, preservation and failure handling. New prop, sound and effect asset paths verified against tracked filenames. No local Unreal installation. All passes from 22e679d8 onward still need the Windows editor build and PIE.

## 2026-12-14 | Codex | Herd movement, water visits and motion import

After 75bdd6d. The 37 existing source rigs and the 17 native species from qr_import_wildlife_rigged were the starting point. Existing threat, pack, injured flee, BT and dog behavior remain. Nine terrestrial species now graze between wander legs and move back toward nearby herd mates with spacing. They periodically try reachable fresh pools or the creek, with a path timeout and a distance / elevation check before Drinking. Threats interrupt. The bank solve uses the clipped mesh triangle diagonal after testing found the continuous curve missed some bends. Hunters need sight for acquisition and contact, stop after 3.5 s lost sight or a long chase, rest briefly, and skip the designated dog in prey scans. These are behavior cues, not new survival meters. Drinking was appended to preserve existing enum ordinals.

After rebuilding the editor, with PIE stopped, run once from UE Python. Keep the rig FBXs, textures and QR_PBR_Manifest.json hydrated via LFS. Use the new helper instead of fresh=True or a full art rebuild.

    import runpy, unreal
    runpy.run_path(unreal.Paths.project_dir() + "Tools/EditorScripts/qr_wildlife_setup.py")["run"]()

The helper finds installed Blender on PATH or under Program Files/Blender Foundation (or pass blender=r"..." to run). It uses only local FBXs, writes animation-only takes under Saved/QRWildlifeMotion, imports missing assets, and saves DA_QR_<species> beside the rig. It also applies the existing PBR manifest for successful species. No Blender means base takes only. Re-run with Blender to fill missing clips. Original rigged FBXs are untouched. No class-default stamping required. References are validated at runtime, designer overrides and dog assets win. Ensure /Game/Meshes/WildlifeRigged is included when cooking a packaged build. Check [QRmotion] and Saved/QRWildlifeMotion/Bake.log. Do not commit generated assets without checking their size and LFS rules.

Offline Blender 4.3.2 exported and reimported 21 looping takes on 12 locally rebuilt rigs (9 graze/drink, 3 pounce). The ankle-pinning solve works on tripod, four and six-limb chains. Checked bind matrices, head travel and evaluated ankle positions. Local test geometry substituted neutral materials, original LFS binaries and Unreal imports remain unverified. A broader material-generation run stopped during an external texture fetch. The motion tool is independent of that pipeline. 18,176 bank checks passed, plus four roster and mocked persistence tests. In PIE check skin, mouth clearance, transitions, route selection, threats during drinking and Continue after an editor restart. [QRCheck] motionSets counts nearby loaded sets. Zero animals in a particular state at a sample is normal.

## 2026-12-14 | Codex | Field UI, storage and crafting

Started at f59fd32. Brodey specifically prioritised modern menus that fit smaller screens during Phase 1. Checked the 61 Markdown files for constraints, including the UI audit, loading design §11, equipment and prologue. Keep the grid and body slots. QRFieldUI applies a common dark Jovian palette, button states, typography and a two-axis fit inside a 3.2% / 4% inset after DPI scaling. Main menu reuses the real loading sky in scenery-only mode. Keep the overwrite confirmation and travel failure handling. Pause, settings, research, codex, creative, building and villager dialogue use the same panel treatment. No maps or WBPs changed.

Inventory fixes a negative backpack X and a canvas-slot cast that could never succeed in a vertical box. Gear stays still while storage scrolls. Highlights, weight and volume, tooltips, stack count, icon fallback, measured popup limits and scrollable inspection. Invalid placement can no longer fall through to unequip a worn item. Crafting now has name / ingredient search, a separate queue and notes pane, a five-entry preview and Craft / Queue / Locked cues. Existing research and station gates still apply.

10 standalone C++ and 20 Python tests passed, including the equipment bounds and 756 popup-axis cases. These tests do not render UMG. In PIE test tiny docked viewport, 720p, 1080p, ultrawide, Windows DPI, long names, large packs, grid moves / rotation, invalid equips, all four corner menus, inspect, search focus and Escape, settings and overwrite cancellation. Test native widgets and any configured Blueprint overrides. Remaining work in this pass includes wildlife motion, ecology, atmosphere and site dressing.

## 2026-12-14 | Codex | Bram appearance trial and forest fallbacks

After 0da5136, tried one non-mannequin survivor using the existing FuturisticWarrior body and its own idle, walk and run. The server picks native Bram by saved display name on fitted v4 terrain and replicates the choice on spawn. A job change leaves it alone. The mesh and three clips must all load with one skeleton and nonzero durations before any slots change. The existing mannequin fallback runs on failure. Custom Blueprints and assigned meshes or animations keep their settings. Future character work should use persistent appearance IDs before renaming survivors or extending this beyond one. No MetaHumans added. The outer forest now uses existing ScifiJungle bush and rock meshes when the optional sapling and basalt imports are absent.

No UE build or PIE here. All 9 standalone C++ tests and 20 Python tests passed. A temporary harness checked the appearance function against 15 mock cases including missing clips, skeleton mismatch, zero duration and authored overrides. All four character paths exist in git. Actual LFS contents, animation facing, scale and package cooking still need verification. Look for [QRCast] on spawn, then talk, change job, walk, save and Continue. If the mesh looks wrong, disable Use Bram Appearance in the GameMode defaults. Verify the look on a joining client too.

Next Windows check for this whole pass (fc14d98 onward) — close UE, protect QuickSave.sav, pull this branch and build Development Editor Win64. No new Python commands or ini/map changes. Main Menu → New Game → Survival should report [QRCheck] v4 8.0 km on the fitted dev plate. Check at 2 and 80 seconds for movement, wildlife, terrain=100%, creeks=1, forestBatches approaching 58/58, grounded wrecks and section=1 for each major. Old saves retain their world generation version. Capture errors and [QRCheck], [QRWild], [QRWreck] and [QRCast] before the next content pass.

## 2026-12-14 | Codex | Two major wreck interiors

After 70b680a, extended the built-in Command Bridge with a lit navigation deck and tall radar mast. Engineering has a machine hall with paired heat exchangers. Each 20 × 12 m deck has four entrances, a broken roof and distinct lighting. Both still use the existing worldgen position, yaw, GUID, gate and loot roll. The bridge moves its existing Survival Manual and Data Core to the lit bays, Engineering moves the Toolmaking Jig and Forge Die Set. The Medbay Override Key stays in the exterior debris ring. New scatter excludes the deck. No extra items or mission edits. The v4 reservation now includes the grid diagonal under the deck.

Only the fitted v4 terrain, default crash actor and standard hulls opt in. Authored class/mesh overrides, previous versions, failed flatness checks and missing floor/wall kits retain the ordinary wreck. Components are built from existing assets locally on each machine. A simple slab and box blockers supply collision independently of the meshes. [QRCheck] prints section=1 for a built section. These are accessible modular sections, not a complete ark interior.

All 15 kit paths exist in git. Both plans passed the standalone approach, clearance, loot access and perimeter checks. UE has not loaded or rendered them here. In PIE check orientation of the individual modules, collision around the openings, overhead light cost, both pickups, unchanged exterior key, save/return and client appearance. Treat [QRWreck] skips as diagnostics.

## 2026-12-14 | Codex | Streamed woodland and harvestable groves

After 7e6e14e, extended the forest in v4 using the existing terrain actor. The crash clearing retains its detailed inner canopy. A 128 m grid streams beyond it. A coarse field sampled from the seeded worldgen biomes softens the change from woodland into scrub and open ground. The player's machine draws at most 49 canopy and 9 understory tile batches. One step generates one batch. The staged load fills only the inner 3×3 for each layer. Distant work follows the local player after reveal, independent of server resource streaming. [QRCheck] reports terrain completion, creek count and loaded forest work at 2 and 80 seconds.

The canopy, ferns and grass are decorative, without collision or interaction. A separate fraction of lattice positions are reserved for real harvestable Glassbarks in QRResourceStreamer. Neither the canopy nor the understory owns their depletion. Their slots start at 200000, use signed world cells converted to stable positive IDs, and use the normal save and regrowth paths. No change to the old slots. The server resource ring still follows the first player, so distant co-op players may see fewer harvestables. Optional existing editor scatter remains independent.

Standalone woodland checks cover 128 seeds, stable tree spacing, four resource tile sizes, negative coordinates, boundary ownership, the 58-batch limit and landmark/creek exclusions. In PIE head through the meadow toward the creek and out past 400 m. Check tree silhouettes, slope contact, shadow cost, frame pacing on tile transitions and save/return after harvesting. Inspect [QRCheck] after 80 s. Healthy stationary runs should reach terrain=100%, creeks=1 and forestBatches=58/58. No Python setup changes or Unreal build here.

## 2026-12-14 | Codex | Rolling terrain and Meltwater Creek

Started at fc14d98. Brodey approved continuing the environment pass while away. The previous canopy stopped at 218 m and the old test plate outside the pod terrain was flat. New worldgen **v4** on the fitted L_DevTest plate adds 64 procedural 1 km terrain sectors with a 20 m grid. This is a runtime dev pass. The full Landscape / World Partition import remains separate. No map, binary, project settings or UE Python changes. The original floor stays under the new hills as a fallback. The land tapers below it at the outer edge, the pod perimeter and around worldgen landmarks. Check for a second nav layer beneath raised areas. Both boot paths finish collision before world population. The staged path obeys the Landmarks budget per sector. The synchronous path and joining clients build them in one pass. Measure those hitches and Recast build time in Unreal.

The inner 4 m grid now has a shallow winding creek with a pond off the forward (+X) meadow, about 110–140 m east of the pod. The one water actor uses a clipped mesh on QRInteract with existing drinking, filtering and filling rules. Its pivot has no interaction sphere. No swimming or fluid simulation. The original starter pool remains. v0–v3 saves keep the previous heights. New terrain retains v3 placement rules and seed draws.

Offline water checks cover 128 seeds including bed continuity, the starter area, seam heights, winding, shoreline depth and sampled slopes. No UE here. In PIE use New Game on a backed-up save, check [QRWild] sector and creek lines, F at the shoreline, walk across a sector seam, test Continue on a hill and watch for floating scenery or collision failures. The earlier QRCheck list now expects v4 for fresh games.

## 2026-12-14 | Codex | Automatic dev playtest report

After 027065a I added a short, read-only [QRCheck] report to auto-bootstrapped L_DevTest outside Shipping. Brodey is away, so there has been no Unreal build or playtest since the forest changes. When he's back, close the editor, back up Saved/SaveGames/QuickSave.sav before New Game, fast-forward the shared branch, regenerate project files for ProceduralMeshComponent if needed, rebuild Development Editor Win64 and use Main Menu → New Game → Survival. No new UE Python commands. Do not overwrite modified maps or DefaultEngine.ini.

* Filter the Output Log for QRCheck. At 2 s expect v3, 8 km, clearing=1, navAtHost=1, major=2, minor=6, grounded=8, gated=6, key(world/mesh+floor/host)=1/1/0 before pickup, companions=1. A ground check only probes near the actor origin. A visible mesh flag cannot detect occlusion. Old saves, stored keys and travel can give other counts.
* Play for 80 seconds unpaused. The second sample includes displacement of living villagers between 65 and 80 s to help investigate the earlier stall. Idle villagers can be legitimate. Also compare awake wildlife and dog distance. Check [QRNav], [QRDog], [QRWreck], [QRClearing] and [QRBoot] if anything looks off. The report has no recurring timer.
* Additional local validation used a temporary C++ harness extracting the placement code through the wreck pass from 02a1666 and current source with stand-ins for engine types, RNG and noisy biome grids. All 1,024 v1/v2 comparisons matched positions, gates and RNG state. All 512 v3 trials placed eight wrecks with repeatable positions. This is a regression check on that code, not UE runtime evidence.

## 2026-12-14 | Codex | Colony dog companion

After 31cd307, picked up the remaining colony dog task. Both village paths and Continue select one living, non-BT German Shepherd for the host. Extra village dogs retain ambient AI. A new dog tries a clear position 3.6 m ahead and to one side. Restore waits for the saved player position. No new assets or seeder. Dog health and death are still not persisted, as with other wildlife.

The existing server AI timer now asks the assigned dog to trail the host. It settles within 2.85 m, follows again past 4.5 m, runs past 7.5 m, and yields to the short flee response. It prefers a projected trailing point, then a path toward the host, then a short checked step if local tiles are missing. Over 90 m away or stopped for 10 s at least 35 m away it can rejoin on checked ground near a grounded host. [QRDog] reports selection, spawn failure or recovery.

Six standalone C++ checks including dog thresholds and recovery passed with UBSan. 20 Python tests passed. Confirm UE builds, exactly one dog follows after loading, walks and runs with the correct animation, stops outside the player, regroups after travel, and does not duplicate on Continue. Check doors, slopes and multiplayer host selection. The dog uses the existing pack, so a missing mesh or skeleton warning is a separate asset issue.

## 2026-12-14 | Codex | Local navigation and loading

After 3496522, addressed the earlier Paths timeout with 28 tasks remaining. The old dev dressup script scaled a 200 cm brush to 500 m across, leaving most of the plate outside navigation. New brush defaults cover the plate and raised terrain. A v3 game on the 8 km test map recognizes the exact old transform, measures the brush, scales it up in the play world only and notifies navigation. Other transforms and source maps are untouched. No need to run the dressup script. Missing volume or idle without a center tile logs [QRNav]. The existing dynamic invoker configuration is important here.

Paths now permits background work after two good projections a quarter second apart, with the center and at least three of four probes 10 m away. It retains the one second minimum, global idle exit and 20 s timeout. This checks local tiles, not connected paths. Check [QRBoot] stage Paths timing and [QRNav] in PIE, plus P near start and after travel. No speedup measured yet. Five standalone C++ checks including nav readiness and scale tests passed under UBSan, as did all 20 Python tests and parsing the changed editor script. UE build still pending.

## 2026-12-14 | Codex | Dev floor and wreck progression

Starting at 02a1666e, checked why two seeded story wrecks could be unreachable. The test-map script creates an 8 km plate, but the generator imposed a 16 km minimum. The game moved the player inward while still scattering wrecks on the distant Surface ring.

* Worldgen v3 uses 8 km and at most 128 m cells for a fresh auto-bootstrapped L_DevTest with a measured centered 8 km blocking plate. The seeded start radius is 3.12 km. A 580 m exclusion around the planned start clears even the corners of the 768 m square. After 400 failed draws, scan eligible cells without consuming more RNG. No change to the design of two majors and six gated minors. Existing saves retain their sizes and old placement algorithm. No repair of already captured off-map or buried drops. Save format remains 10.
* Both POI spawn paths now honor gates, custom hulls and the guaranteed Command Bridge key. New loot scatters on walkable-looking static hits outside mesh bounds. Failed key placement rolls back the batch and permits F to retry. Continue and QuickLoad restore lock state from the registry. Pickups share the item catalog with spawning and saves. Unmeshed base pickups show a pouch, with a cube as last resort. The Medbay Override Key has a catalog definition matching the seeder.
* Standalone C++ tests with UBSan passed, including 4,096 synthetic surface layouts and forced misses. 20 Python tests passed. No Unreal build available here. In UE, test Menu → New Game → Survival, look for the fitted size and [QRWreck] warnings, confirm both majors and all six minors in the world, collect the key, save before and after opening Medbay, Continue and QuickLoad. Check that loot is reachable, the key is reusable and the ground inventory never duplicates. The previous forest and villager changes still need PIE too.

## 2026-12-13 | Codex | First Impact Cryo Fan and runtime forest

After `6bf3c5c`, Brodey confirmed only the people stopped, and he had yet to spot an animal. He requested real terrain, a forest and a crash site. He asked whether the two major wrecks should move. My recommendation is the existing policy of seeded positions per New Game, stable through Continue. This is advice, not a new design lock. The Command Bridge supplies the Med Key. The new [QRWreck] warning identifies a major wreck whose static ground trace missed. No main wreck positions, loot, quest flags, map files or engine .ini files changed. A trace hit alone does not prove reachability. Check both wrecks before claiming the dev floor supports the campaign.

The prologue names the starting pod debris First Impact Cryo Fan. AQRCrashClearing assembles that smaller visual site, with a cracked pod cluster, torn ship sections, silt track, cargo and Niagara smoke. It does not implement the pod egress sequence. This runs in L_DevTest for **new worldgen v2** and its saves. v0/v1 keep the old surface to avoid burying buildings, drops or the player. The save format stays at 10. The project enables UE's ProceduralMeshComponent plugin. The optional Landscape editor plugin and Python preview are independent. Do not rebuild the map or repeat the scan import.

* Both boot paths select the start before population, with an extra 384 m margin on the thin dev plate. The actor builds a 193 × 193 collision grid synchronously. A start trace must hit it, otherwise the original floor remains. The 768 m square blends into the old plate at its edges. No change to world-scale Landscape or World Partition work. Avoid moving the anchor after creation.
* The staged Flora pass adds the wreck, outer canopy and understory separately. Glassbark slots 1200–1560 in QRResourceStreamer use stable lattice indices, local tile ownership, normal depletion and regrowth. The far canopy, saplings and understory use decorative instances with no collision. Only the procedural root counts as harvest ground. Keep the water spot and 40 m village ring open. Foliage cost, Fab materials, dynamic shadows and packaged asset cooking need a real engine pass.
* 128 seeds tested with the actual layout header under UBSan. Peaks 36.6–58.6 m, max sampled slope 43.81°, 50–92 nearby tree candidates before runtime collision rejection. Save and fauna tests also passed, plus 20 Python tests. Verified 12 tracked and 7 importer-generated asset paths. UE 5.7 build, visual, nav, save round trip and multiplayer checks pending. See MANUAL_EDITOR_TASKS. No dedicated UE install here.

## 2026-12-13 | Codex | Village schedule and grazer placement

Brodey's PIE screenshots show textured ground, scattered plants and a villager in L_DevTest. The player could move, but the people stopped and no animals were obvious. Two Ridgebacks hit the 30-second falling guard. A screenshot cannot identify the exact mesh, confirm a streamer ran or establish why each animal fell.

The starter strangers have no jobs. At 5% of the default day (60 seconds), the brain still sent them to their job posts, usually home, until 45% (540 seconds). The work check now reads live recruitment. Sleep, reactions and player orders retain priority. Tested the actual work/night methods over all 1,200 seconds with stand-ins for a stranger, a recruit and a generic NPC.

Worldgen previously traced only a herd anchor and placed pawn centers at floor height. Now each final XY needs ground. Wildlife characters additionally need a walkable surface blocking pawns, with clearance for both spawn and BeginPlay capsule sizes. Crowded members retry with a separate seeded stream. A persistent fall now logs herd, home, position and vertical speed. Two existing starter Ridgebacks try the opening view at ~51–56 m instead of 150–500 m on fresh starts. No extra loot, predators, or starter burst on Continue.

Both standalone C++ tests passed under UBSan and 20 Python tests passed. No Unreal build here. In a fresh Survival game check the “close grazers” count, watch the log past 30 seconds, watch strangers past 90 seconds, then verify Wait, Follow, recruitment and sleep. A direct PIE run can resume a slot. Brodey also wants a forested crash clearing with actual terrain, next on this branch.

## 2026-12-13 | Codex | Nature retry succeeded, preview next

Brodey's second editor log includes the original failed run. The **later** resume after `a1b0cba` reused 16 ground instances, imported Ferric Bloom, Glassbark, Glassbark sapling and the basalt boulder (4/4 meshes, 6 material slots), and saved all 14 profiles. No further Python error or new QR master compile failure appears after resume. The open level was unchanged. Do not repeat the import just to see the plants.

The last 12 missing package warnings reference `/Game/Fabs/Rock_Collection_04/`. Every target is tracked under `/Game/Rock_Collection_04/`. Added scoped package redirects in DefaultEngine.ini without moving or resaving borrowed content. Polar, ScifiJungle, German Shepherd, IndustryPropsPack6 and WoodenProps have similar material or skeleton failures and the same historical folder move. Their missing paths are inferred. Check a **fresh editor startup** to see which warnings persist, especially the dog's missing skeleton and the Polar master. These redirects cannot fix Nanite using incompatible materials.

Use `nature["preview_dev"]()` per MANUAL_EDITOR_TASKS. On this run the 6.2 km seeded start missed the 8 km floor, so the game used a point 4.4 km from the origin. Four static preview zones near zero would be invisible there. The preview sets a basalt override on the dev floor and existing hill domes and connects the biome map to one player-following dressing streamer. New streamers use 200 m tiles, ring 2 and the existing 350 placements per tile. Existing settings are kept. No new seed actor, 64 km size override, terrain generation, static scatter cleanup or automatic save. Verify visually and check the new Flora stage timing. Preview tests use stand-ins, not UE.

## 2026-12-13 | Codex | Gameplay confirmed and nature import retry

Brodey confirmed villager dialogue and the B menu. The L_DevTest PIE log shows eight colonists and a successful reveal. Crafting an item, recruiting and save/restore still need separate checks.

The assets-only import configured 170 scan textures and built 16 ground instances, then stopped on the first mesh (Ferric Bloom). UE 5.7 Python does not expose MP_CUSTOM_DATA0 or MP_CUSTOM_DATA1. The PBR builder now discovers clear coat inputs on MakeMaterialAttributes and uses the public material-attributes output. Missing or rejected coat pins fall back to Default Lit with a warning. Textures precede sampler selection, and profile seeding leaves legacy assets intact. Reload the script and use `nature["resume_assets"]()` per MANUAL_EDITOR_TASKS. It verifies the ground assets and skips the scan pass, which had already updated 65 meshes. Only the Python path has been tested with engine stand-ins. Check the actual shaders and all four meshes in UE before dressing the level.

Other observations from the same log, separate from the traceback:

- Paths used 20.01 s of a 24.7 s world build, timing out with 28 tasks left. Check local walkability before making the player wait for all distant tiles.
- Twelve wildlife actors were removed after 30 s falling. Inspect herd offsets and capsule placement at the dev floor edges. The log does not establish the cause.
- The host character was unavailable for both shutdown save attempts. Verify Pause → Save Game while possessed and Continue independently. Keep the existing slot protection.
- ScifiJungle foliage/trunk shader failures and Nanite warnings for waterlilies and SM_Cave_Hexa4 predate the Python command. Check M_QR_Scan after its rebuild, as the normal sampler warnings occurred before the rebuild completion message. Fiber, stone and sparkstone used fallback definitions.

## 2026-12-13 | Player check after the villager UI fix

Brodey reports that the game loads and the loading screen is visible after the fix in `56b6d23`. Still confirm that the overlay clears, movement returns, B opens hand crafting and F opens a nearby villager's dialogue. The survival table import and the optional terrain plugin have not been confirmed. Next, stop PIE and use `qr_photoreal_nature.py` with `dress=False` to test the scan and mesh imports before changing the level.

## 2026-12-13 | Codex | First Windows build report

The UE 5.7 editor build reported three C2664 errors in QRColonistTalkWidget.cpp at lines 109, 110 and 114. The private AddOption helper now takes a pointer to the actual TObjectPtr<UTextBlock> storage for NeedLabel, JoinLabel and RoleLabel. No casts, menu changes or asset updates. MSB3073 was the failed build result. The other entries were warnings.

A temporary C++ harness with UMG stand-ins reproduced the three failures from bdc9d28. With the fix, all nine calls compiled and the three stored labels matched their buttons. Rebuild QuietRiftEnigmaEditor on Windows to confirm. Then check that needs, recruitment and job labels update when talking to a villager.

## 2026-12-13 | Codex | Ready for editor checks

Starting at `788c176e` after Claude's survival, flora and staged loading commits. Brodey has not built that revision yet. No Unreal installation here.

* Protect QuickSave during failed travel, bad loads and incomplete world builds. Check Field Notes after a restore.
* Check the flora import and terrain scripts against the actual assets and the worldgen coordinate system.
* Keep the December 10 seed decision. Each new game rolls a seed and Continue uses the saved one. An editor bake must not silently replace that behavior.

### Save protection and Field Notes

Both boot paths now share FQRSessionSave. A confirmed New Game skips the old file through travel and boot. Its first normal save replaces the slot. Failed or incompatible startup reads keep the fallback world read-only. A failed QR_Load leaves the current world in place and protects the slot. Saving needs a live host and an applied snapshot. The save format stays at v10. Restoring research before inventory prevents item-add events from losing Field Notes.

Ran the standalone C++ test in `QuietRiftEnigma/Tools/Tests/session_save.cpp`. In UE, use a disposable slot and test interrupted New Game, valid Continue, a failed read, delayed possession and Field Notes with both boot settings. This does not provide a backup against a disk failure during the write itself.

### Loading screen and menus

Save changes landed in `9a05d52`. Travel now carries a weak failure callback. A failed open, cancellation or null LoadMap result should restore the initiating menu, including paused pawn input. Arrival and shutdown discard the callback. The old path removed the overlay but left the controls disabled.

Exercised the actual cancellation, preload, failure and post-load method bodies in a temporary C++ harness with engine stand-ins. Successful arrival, foreign world, cancellation, late preload and failure paths passed. This cannot exercise Slate, UMG, MoviePlayer or PIE lifetimes. See the December 13 checklist in MANUAL_EDITOR_TASKS.md.

### Nature import and dressing

Menu recovery landed in `5dd2b92`. The December 11 art pass includes four new FBX sources, not the entire 45-mesh catalog. A single imported boulder used to replace eight biomes' entire palettes. Missing entries now share their weight across each biome's existing decorative cover. Mature harvestables stay separate. Fixed the dev scatter seed across Python sessions.

The nature entry point no longer executes on console load. It checks for missing files and LFS pointers before import, stops on incomplete steps, keeps scan materials in place and defers the level save until dressing succeeds. Use the variants in MANUAL_EDITOR_TASKS.md. Run assets-only before visual checks. This is not a transaction across editor assets.

Verified all 17 C++ species and fallback paths, all 14 profiles and decoded the 85 new JPEGs. Five Python tests pass using repository paths, simulated imports and sample LFS pointers. LFS downloads for the manifest and FBXs were unavailable here. Verify actual import, shader compilation, harvest interaction and scatter density in UE 5.7.

### Terrain export

Nature fixes landed in `92e1f30`. The old bake sampled height noise in pixel space and painted from cell corners. Changing resolution moved hills, and a biome boundary could move half a cell. Both now use world metres and cell centers. The seed actor exposes its generated grid to editor Python. `run_start()` generates a preview with an 8.064 km window, the nine scan families plus Hazard and a level 110 m radius around the game's start. The 350 m transition is a design choice to test in game. The old full-grid export remains available. See PROCEDURAL_WORLD_PLAN §3c for placement and testing.

Ten tests passed with `python -B -m unittest discover QuietRiftEnigma/Tools/Tests -v` and the standalone C++ save test passed with UBSan. Separately baked 505, 1009 and 2017 files on a simulated 125×125 grid. Every common elevation and paint sample matched, each pixel summed to 255 and every 16-bit PNG matched the little-endian raw file. A tiny negative rounding error at biome edges found during the first bake is covered by the file test. This is not a UE build or a runtime terrain system.

### Landscape preview and next session

Export landed in `e81c9a1`. The follow-up adds the **Quiet Rift Terrain Preview** editor plugin under `QuietRiftEnigma/Plugins/QRTerrainEditor`. It is opt-in to isolate the uncompiled Landscape API from the normal game target. The Python call with `import_to_level=True` uses the lower corner and centimetre scale in Landscape.json. The bridge checks the input, refuses loaded Landscapes, PIE and partitioned maps, imports height only and leaves the level unsaved. No production level, startup map, seed policy or project plugin settings changed.

1. Build QuietRiftEnigmaEditor 5.7 normally first. Test both loading paths and the survival setup in MANUAL_EDITOR_TASKS. Check the LFS assets before the nature pass.
2. Enable the preview plugin locally, rebuild and test PROCEDURAL_WORLD_PLAN §3c in a disposable map. Check the Import overload, component count, Undo, orientation against the minimap, floor collision, 40/60 m rings and navigation. The two new Python tests use a simulated bridge. None of the Unreal-dependent C++ has been compiled here.
3. Keep item 12 open. Next work is the actual scanned layer blend, paint import, partition proxies and a plan for matching runtime terrain to each New Game seed and Continue. A fixed bake in a random-seed map can put terrain and gameplay in different places. Avoid replacing the dev map with it.

Final checks in this pass: all 12 Python tests passed and 48 editor scripts parsed. The standalone save test and the raw R16 decoding loop extracted from the importer ran under UBSan. Decoded samples matched all three exports byte-for-byte on this little-endian host. Layout math matched 16, 64 and 256 components. Actor creation, collision and actual component counts still require Unreal.
