# 02 — Colony slice, build pass (2026-12-21)

Follows `02_colony_fable.md`. Items 1–4 of the build order are done. **Items 5–8
are not started** (see "Where this stopped"). Nothing here has been compiled or
run in Unreal. The three engine-free rule headers have standalone tests that
pass (`g++ -std=c++20 -Wall -Wextra -Werror`). Not committed.

Paths are under `QuietRiftEnigma/Source/` unless they start with `Tools/`.

## 1. Audit findings A1–A5

**A1 — the leader's food directive.**
- `QuietRiftEnigma/Private/QRGameMode.cpp:2725-2800` (`TickColonyLeader`): the
  directive `LD_COLONY_FOOD` is now issued from the leader's *state*
  (`IssueState == QuestIssued` with the food blocker), checked every colony tick,
  not from the one-shot `OnQuestIssued` event. So it cannot be lost to a full
  board, and it survives a save with no new save field: the leader state is
  already saved (v6) and the directive is re-issued on the first tick after load.
- Progress is `CountDepotFood()` against the rations for `FoodBlockerDays + 1`
  days — the same count that clears the leader's blocker. Pickups do not advance
  it (`QRMissionDirector.cpp`, `HandleItemQuantityAdded` skips `bDirective`).
- It ends completed (+5 colony morale, alert) when the leader's blocker clears,
  or is withdrawn when the leader's `QuestIssued` timeout fires; it is asked
  again on the next escalation.
- Directives do not take a procedural slot: `GetProceduralMissionCount()` replaces
  `ActiveMissions.Num()` in the three cap checks (`QRMissionDirector.cpp:30, 76, 90`).
- New director API: `IssueColonyDirective`, `SetDirectiveProgress`, `EndDirective`
  (`QRMissionDirector.cpp:578-620`); `FQRActiveMission` gained `bDirective`,
  `Title`, `Detail`, `AgeHours` (`Public/QRMissionDirector.h`).
- Text: HUD row shows "Stock the depot with food  n / m  unspoiled food in the
  depot" (`QRMissionHUDWidget.cpp:424-428`); the issue alert says food in the pack
  does not count.
- `HandleLeaderQuestIssued` now only logs. `IssueDirectiveMission` (the template
  path) is kept for Blueprint but has no C++ caller.

**A2 — spoiled food.** `QRGameMode.cpp:2626` (`CountDepotFood`) and `:2657`
(`ConsumeDailyRations`) only count and eat `QRCampFood::Usable` stacks; rations
are removed by instance so a rotten stack of the same item is left alone.

**A3 — bench rate.** `QRDepartment.cpp:344`: `Clamp(Best, 1, 2)`. An operator can
speed a bench, never slow it below an empty one.

**A4 — per-colonist morale.** `FQRNPCSaveData::Morale` (`QRSaveTypes.h`, v16,
negative = not saved). Captured from the registry record
(`QRNPCColonist.cpp:137 GetRegistryMorale`, `QRColonyStateComponent.cpp
GetSurvivorBaseMorale`), applied through `AQRNPCColonist::SavedMorale` before
BeginPlay so `RegisterInColony` joins with it. Field morale overlay is not saved
(it is recomputed).

**A5 — mutated plot.** `QRFarmPlotActor.cpp:104-110`: a plot only switches to
`MUT_<id>` when that item exists. (The mutation inputs are still never fed —
that is item 5.)

**Save v16** (`QRSaveGameSystem.h:31`, migration `QRSaveGameSystem.cpp:136`):
colonist morale −1, mission ages reset, camp leaders alive.

## 2. Missions that can't be finished

- **Expiry.** `QRMissionRules.h` (new): Fetch/Kill 72 game hours, Scout 96,
  Escort 48, Research 120; half-done missions get half as long again; directives
  never lapse. `UQRMissionDirector::AdvanceGameHours` (`QRMissionDirector.cpp:508`)
  is driven from `TickColonyLeader`. A lapse sends a HUD line and fires
  `OnMissionWithdrawn`.
- **Abandon.** The depot's settlement panel now has a MISSION BOARD section
  (`QRSettlementWidget.cpp:243-264`): one button per procedural mission with its
  progress and hours left; two presses (arm, confirm) call
  `AbandonMission` (`:375-391`, `QRMissionDirector.cpp:498`). The buttons are the
  panel's normal `UButton` rows, so mouse, keyboard and gamepad focus work as they
  do for the rest of that panel. Directives are listed but have no button.
- **Persisted:** `FQRGameSaveData::DirectorMissionAgeHours` (v16).
- Test: `Tools/Tests/mission_rules.cpp`.

## 3. Dismantling depots, benches, cookfire, farm plots, armory racks

- Same flow as frame pieces: build mode, F on the station, F again within 4 s
  (`QRBuildModeComponent.cpp:1067 RequestRemoval`).
- Refund: stations placed from now on record half their cost as salvage, the
  frame-piece rule (`QRBuildModeComponent.cpp:779`).
- Rules in `QRRemovalRules.h` (new), read from the live actor by
  `namespace QRBuildRemoval` (`QRBuildModeComponent.cpp:44-140`):
  - Depot: refused while anything is in the stockpile.
  - Bench / cookfire: refused while a recipe runs, the queue is non-empty, or a
    research project is on it. Hauler-delivered supplies inside are dropped on
    the ground (the player has no way to take them out).
  - Rack: refused while kits are checked out.
  - Plot: never refused. A ripe crop is dropped as items; an unripe crop is lost
    and the first prompt says so with its percentage.
  - Workers heading to the station have their run released
    (`UQRHaulerComponent::ReleaseFrom`, `QRHaulerComponent.cpp:79`); farmers and
    bench crews re-resolve their post.
- Raid anchor: `GetColonyAnchor` skips destroyed actors and marches re-read the
  anchor on arrival, so it falls to the next depot, the colonists, or the nearest
  build piece without new code.
- Test: `Tools/Tests/removal_rules.cpp`.

## 4. Camp leader death and raid end

- **Raid end.** `UQRCampSimComponent` keeps a tally per fielded raid
  (`NoteRaidFielded`, `CloseRaidIfDone`, `QRCampSimComponent.cpp:232-257`). When
  the last raider is dead or home it calls `ReportRaidDefeated` or
  `ReportRaidSuccessful` once. Both were rewritten: they no longer repeat the
  per-raider bookkeeping (that was the double count); they add loot to
  `Resources` and fire the new `OnRaidEnded`. `AQRFactionCamp::HandleRaidEnded`
  (`QRFactionCamp.cpp:255`) tells the colony "wiped out" or "N made it back".
  Raiders pulled by a load close the tally silently.
  **Signature change:** both functions now take the raid serial first.
- **Leader death.** There was no leader pawn. Now, on a raid of at least
  `LeaderMarchPartySize` (default 5) with a living leader not already out, the
  first raider is the leader (`QRFactionCamp.cpp:188-197`, named "Leader of X").
  Their death calls `OnLeaderDied` (`QRRaidPartyAI.cpp:283-286`), which already
  zeroed leadership and cut hostility; it now also alerts the colony. Saved as
  `FQRCampSaveData::bLeaderDead` (v16), restored without re-applying the
  hostility cut (`RestoreLeaderDead`).
- Test: `Tools/Tests/raid_rules.cpp`.

## Left out on purpose

- **Loot.** `ReportRaidSuccessful` is passed 0: raiders do not steal anything in
  the game, and inventing a haul would be faking it.
- **Stations placed before this change** carry no salvage record, so they
  dismantle for "No salvage". I did not guess what was paid (creative builds paid
  nothing).
- **Dropped bench supplies** lose per-instance state (spoil, durability): they are
  re-created by item id through `AQRWorldItem::InitializeFrom`.
- **Depot stock is a refusal, not a spill** — a full depot would scatter hundreds
  of ground items. With gatherers running, the player may need to tell workers to
  wait while emptying it.
- **Abandon lives on the depot panel**, not the HUD: the mission HUD is
  hit-test-invisible and has no input mode of its own. Host only until item 7.
- **Withdrawn directive** (leader timeout) leaves the board without its own toast.
- **Docs** (`CLAUDE.md`, `GDD_IMPLEMENTATION_STATUS.md`, `AI_HANDOFF.md`) are not
  updated; they are outside my files. They need: save v16, priority 7 wording
  (directive from leader state, depot-measured), mission expiry/abandon, station
  removal, camp leader death.

## Where this stopped

Stopped after item 4, at a finished item, for lack of room. **Not started:**
5. Crop contamination sources, risk display and `MUT_` items (finding 5 is only
   guarded, B1 still stands).
6. The 124 leader directives loader and handlers. The lifecycle hooks it should
   use are in place (`IssueColonyDirective` / `SetDirectiveProgress` /
   `EndDirective`); `LD_WOODCUT_001` / `LD_MINER_001` are still on the old
   work-order path.
7. Guest server requests for settlement, depot, crafting and research (including
   the new Abandon button).
8. The per-world registry replacing the all-actor scans.

## Risks to look at when it first compiles

- `ReportRaidDefeated` / `ReportRaidSuccessful` changed signature; any Blueprint
  node using the old ones will need re-placing (no C++ callers existed).
- Shared files I edited: `QRGameMode.cpp` (colony tick, food, NPC and camp
  capture/restore, mission capture), `QRSaveTypes.h`, `QRSaveGameSystem.h/.cpp`.
  Other agents were editing `QRGameMode.cpp` at the same time; my edits were
  re-checked as present at the end, but a merge look is worth it.
- `QRSettlementWidget.cpp` uses C++20 designated-free code only; the tests use
  designated initializers (tests only).

## PIE checks

1. **Food directive.** Survival, recruit 2+ villagers, leave the depot with no
   food. Wait for "Colony food is low", then the leader's request. Expect a HUD
   row "Stock the depot with food 0 / N". Pick up food: the count must not move.
   Store it in the depot: it moves. Reach the target: row clears, morale toast.
2. **Full board.** Have three procedural missions active before step 1. The food
   row must still appear as a fourth row.
3. **Save.** Save and reload while the food row is showing. It must come back
   within a second or two with the right count.
4. **Spoiled food.** Put only spoiled food in the depot. "Food days" must read 0
   and colonists must not eat it at day rollover.
5. **Abandon.** F on the depot, scroll to MISSION BOARD, press a mission twice.
   It leaves the HUD and a new one rolls within two minutes. Try with keyboard
   arrows + Enter and with a gamepad.
6. **Expiry.** Leave a Fetch mission untouched for three game days: "Mission
   lapsed" appears and the slot frees.
7. **Dismantle.** In build mode, F on: a stocked depot (refused), an empty depot
   (prompt, then removed with half cost back), a bench mid-craft (refused), a
   cookfire, a planted plot (warning names the crop), a rack. Check workers walk
   off to another post and nothing errors in the log.
8. **Raid end.** `QRForceRaid`. Kill all raiders: "wiped out" toast once. Run it
   again and let them retreat: "N made it back" once. Camp numbers in the debug
   readout must match the old behaviour (no extra soldiers lost or gained).
9. **Leader.** Force a raid of 5+ from one camp, kill the raider named "Leader of
   …": toast, and later raids from that camp launch more rashly. Save, reload,
   confirm no second leader appears in that camp's next big raid.
10. **Morale save.** Lower one colonist's morale (a death nearby), save, reload:
    that colonist should still react differently in a raid from the others.
11. **Old save.** Load a v15 save: no errors, colonists at the colony average,
    missions present with a fresh expiry clock.

---

## Second build pass

Two features: crop contamination that can really happen, and leader directives
loaded from the design sheet. Nothing here has been compiled in Unreal. The
offline checker (`Tools/CompileCheck`) could not type-check these files yet
because its engine stubs are incomplete (`GameFramework/Character.h`,
`Blueprint/UserWidget.h` and others are missing); its reflection pass accepted
the changed headers. The rule headers are tested standalone and all five tests
pass: `crop_rules`, `directive_rules`, `leadership`, `workforce`, `mission_rules`.
Paths below are under `QuietRiftEnigma/`.

### 1. Crop contamination

**How it works now.** A bed answers to the mean pressure over its grow cycle,
not one roll: `ToxicSoil + InfectedWater + SporeLoad + FarmerCrossContamScore`
against the design threshold of 4.0. Half the threshold reads Contaminated
(reversible); the full threshold when the crop ripens makes it Mutated. Only a
crop with a mutant cultivar is vulnerable, which today means the Earth potato
(`FOD_POTATO_EARTH` → `FOD_POTATO_MUTATED`). Native crops never mutate.

| Term | Comes from | Player's remedy |
|---|---|---|
| Soil | The worldgen biome under the bed (thermal cracks 2.0, wet basins 1.5, fens / magnetic ridges / glass dunes 1.0, crater floors 0.5) | F on the bed holding a Wood Ash Bag, or "Lime" at the depot panel: −1.5 for 7 days |
| Water | The nearest water within 60 m (pool 1.0, brine 2.0), remembered when the source streams out | Research Water Safety (halves it), or F with a canteen of safe water (250 mL = 12 h clean, up to 72 h) |
| Spores | Mutated beds within 15 m (already existed) | Burn order |
| Farmer | Hands score 0..3: +1 harvesting a native row, +1.5 harvesting an at-risk row, halves every 24 h | "Scrub up" at the depot panel (1 Wood Ash Bag from stores, 48 h clean) |

- Rules: `Source/QuietRiftEnigma/Private/QRCropRules.h` (new), test `Tools/Tests/crop_rules.cpp` (new).
- Bed: `Private/QRFarmPlotActor.cpp:156` (dose per tick), `:226` (soil, water, research survey every quarter game hour), `:361` (the "why and what to do" report), `:430` (F on a bed), `:475`/`:493` (save). Header `Public/QRFarmPlotActor.h`.
- Farmers: `Private/QRNPCColonist.cpp:592` (a farmer tending a bed leaves their score on it), `:616` (score after a harvest); `Private/QRDepartment.cpp:190` (wears off). Fields `Public/QRNPCColonist.h:127-129`.
- Depot panel: `Private/QRSettlementWidget.cpp:287` adds "FARM BEDS / Contamination": each pressed bed with its reason, burn order (press twice), lime, scrub up, sow potato from stores.
- Save (v16, no bump): `QRSaveNet/Public/QRSaveTypes.h:370` (farmer hands), `:401` (`FQRPlotHygieneSaveData`), capture/apply `QRSaveNet/Private/QRSaveSnapshotLibrary.cpp:390`/`:395`, migration `QRSaveGameSystem.cpp:168`, game mode `Private/QRGameMode.cpp:794`, `:868`, `:1592`, `:1604`. Beds are matched by location because the build-piece capture is not mine to edit.
- Starter farm: the second starter row is planted with potatoes when the item resolves (`QRGameMode.cpp:2912`).
- Data: `Tools/EditorScripts/qr_append_crop_mutation.py` (new, idempotent, already run). Adds recipes `RC_FOD_POTATO_STEW` and `RC_FOD_MUTANT_POTATO_STEW`, tech nodes `TN_FARM_EARTH_CROPS` (free, by discovery of the potato) and `TN_FARM_MUTANT_CULTIVAR` (by discovery of a mutated potato). Both potato items were already in `DT_Items_Master.csv`; no item was added. Column counts verified by the script and by `qr_import_datatables.py --check` (0 unreachable nodes, 0 unreachable recipes).

### 2. Leader directives

**7 of 124 rows are offered.** The full list, with a reason for each of the
other 117, is `Audits/2026-12-21/leader_directives_coverage.md` (generated).

- Rules: `Private/QRDirectiveRules.h` (new): the clause grammar, the 12 measures the game really has, progress bars, board order, pressure. Test `Tools/Tests/directive_rules.cpp` (new).
- Bindings: `Content/QuietRift/Data/DT_LeaderDirectiveBindings.csv` (new), one row per design row: trigger / objective / requires clauses and rewards, or the reason it is not offered. The design sheet itself is untouched.
- Import: `Tools/EditorScripts/qr_import_leader_directives.py` (new). Skips the two title lines, validates every clause against the measure list read out of the C++ header and against the item and tech tables, writes the generated CSV, imports `/Game/QuietRift/Data/DT_LeaderDirectives`, writes the coverage report.
- Runtime: `Private/QRLeaderDirectives.cpp` (new). `EvaluateDepartment` (`:254`) runs once per department head on the slow colony tick; `Read` (`:106`) is the only place the world is measured. Row struct and API: `Public/QRMissionDirector.h:150`, `:346-366`. Table reference: `Private/QRMissionDirector.cpp:24`.
- Offered rows: `LD_WOODCUT_001`, `LD_MINER_001`, `LD_FARMER_003` (dirty hands), `LD_FARMER_008` (bed turning), `LD_ENGINEER_001` (walls needing repair), `LD_RESEARCH_003` (Water Safety), `LD_CIVIC_002` (colonists without a bunk).
- Lifecycle: the trigger must hold while the head is at the desk (same patience formula the timber order used). At most two requests out, one per desk, higher priority then lower tier first. The colony leader carries each one (`AddDirective`), its patience clock costs leader morale each time it runs out, and each time also costs that department morale and shakes its head for 12 h. After three it is withdrawn with a 48 h condition on the leader. Answered: `ResolveDirective`, then leadership XP for the head, department or colony morale, and for timber the 24 h timber priority. No items are granted.
- Leader component: `QRColonyAI/Public/QRLeaderComponent.h` gains `Escalations`, `ReescalateHours`, `RemoveDirective`, `FindDirective`; `Private/QRLeaderComponent.cpp:67`, `:115`, `:142`.
- The two hard-coded orders: `Private/QRWorkOrders.cpp` is now three forwarders. A save with a live timber or stone order is picked up with its logs, stone and counted walls (`QRLeaderDirectives.cpp` `SeedLegacy`), and `WorkOrders` is kept in step so haulers and the settlement panel read what they always did.
- Save (v16, no bump): `FQRDirectiveSaveData` (`QRSaveTypes.h:432`), capture/apply `QRSaveSnapshotLibrary.cpp:411`/`:416`, migration `QRSaveGameSystem.cpp:169`, game mode `QRGameMode.cpp:665`, `:1488`.
- HUD: directives appear as mission rows with per-part progress; the old rotating timber/stone line is removed (`Private/QRMissionHUDWidget.cpp:314`). Colonist profile and settlement panel show any desk's concern (`QRDepartment.cpp:112`, `QRSettlementWidget.cpp` crew status).
- Coordinator's extra fix: the dawn countdown reads the replicated clock (`QRMissionHUDWidget.cpp:122`).

### Left out, and why

- **The bed's own interaction prompt.** It needs four lines in `AQRCharacter::UpdateInteractPrompt`, which is off limits. `AQRFarmPlotActor::GetInteractVerb(Held)` and `GetPromptName()` are ready for it. F on a bed already works (the bed listens to `OnInteract`).
- **Co-op guests get no toast** from F on a bed or from a directive; the action still applies on the host. There is no client message path I own.
- **Old saves have no potatoes.** Only a new game's starter farm plants them; otherwise use "Sow Potato" with potatoes in the depot.
- **117 directive rows**, each for the reason in the coverage report. The largest groups: no logistics routes or caches, no predator or herd tracking, no power grid, no negotiation or trade, and acts (drills, audits, talks) the game keeps no record of.
- **`LD_RESEARCH_003` is the loosest reading**: "test water samples" is measured as the Water Safety node being unlocked. Remove it from the bindings if that is too generous.
- **A desk with no head** leaves its live request frozen (as the timber order always did); pressure that built up is applied when a head next looks.
- **The mission HUD still reads mission state from the game mode**, so a guest sees no mission rows. Only the clock was asked for.
- **Not updated:** `CLAUDE.md` priorities 5 and 7 ("AddDirective has no caller" is no longer true) and `GDD_IMPLEMENTATION_STATUS.md`. They are not my files.
- **One edit outside my files:** two lines in `Tools/EditorScripts/qr_import_datatables.py` (`EXTRA_WORLD_SOURCES`, lines 259-260) naming the potatoes as world sources, so its reachability check passes.

### Risks at first compile

1. `Public/QRMissionDirector.h` now includes `QRSaveTypes.h` and declares a `USTRUCT` row; if UHT objects, it will be to `FQRLeaderDirectiveRow`.
2. `QRLeaderDirectives.cpp`: `FTCHARToUTF8` into `std::string_view`, `UDataTable::GetRowStruct()`, `StaticEnum<EQRNPCRole>()->GetValueByNameString`, and `TArray<int32>` assigned from a braced list are the calls I could not check against the real engine.
3. `QRFarmPlotActor.cpp` binds `AQRCharacter::OnInteract` with `AddUniqueDynamic`; the handler is a `UFUNCTION(AActor*)` and must match that delegate's signature.
4. Until the directive table is imported, the editor log shows one "failed to find DT_LeaderDirectives" line at start. That is expected; timber and stone still work from built-in copies of their rows.
5. Shadowing: locals were named to avoid class members, but MSVC is the judge.

### Editor steps for the user

1. Compile, open the editor.
2. Python console, in this order:

```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_datatables.py').read())
run(overwrite=True)
```
```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_leader_directives.py').read())
run()
```
```
exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_master_items.py').read())
run()
```

3. Restart the editor once so the director picks up the new table.

`qr_append_crop_mutation.py` has already been run on the CSVs; running it again changes nothing.

### PIE checks

1. **Potato row.** New Survival game. The second starter farm row should be potatoes. F on one with empty hands: a toast names soil, water, spores and hands and says the bed is clean.
2. **Dirty hands.** Let the farmer harvest the tuber row, then tend the potatoes. F on a potato bed: hands are named as the cause. Depot panel → FARM BEDS → "Scrub up" with a Wood Ash Bag in stores: the cause clears on the next report.
3. **Water.** Build a bed within 60 m of a pool: the report names raw water. Pour a safe canteen (F while holding it): water drops to zero and the canteen is emptier. An unsafe canteen is refused.
4. **Mutation.** Leave a pressed potato bed to ripen (use the time skip): it turns Contaminated, then Mutated, and yields Mutated Potato. Picking one up unlocks the Mutant Cultivar node. "Burn" at the depot (press twice) clears the bed.
5. **Save.** Save with a part-grown pressed bed and a dirty farmer; reload: the bed's report and the farmer's state are the same.
6. **Timber order.** With a woodcutter lead at the desk and fewer than 8 logs in the depot near the office, wait about half a game day: "Empty Yard, Empty Walls" appears as a mission row with "Stock logs n/8 • Build or repair walls n/2". Fill it: leadership XP, timber priority for 24 h.
7. **Old save.** Load a save with the timber order half done: the row shows the same logs and walls as before.
8. **Pressure.** Ignore a request for 3 game days: a toast, the department's morale drops, the lead shows "Shaken". After the third time it is withdrawn.
9. **Two at once.** Trigger three desks: only two requests are out; the third appears when one closes.
10. **Farmer directive.** With a Farmer lead and a contaminated bed, "The Mutated Row" is issued; burning or curing the bed completes it.
