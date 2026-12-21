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
