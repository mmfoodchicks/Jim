# 12: The main questline

2026-12-22. Fable. Nothing here was compiled in Unreal or played. What was checked is in the last section.

## Summary

- The main story now runs from the wake to an ending. 25 of the 30 missions are in the playable chain; 5 are left out because the game has nothing to play them with (list below).
- One ending can be reached: **permanent settlement** (MQ_026 → 027 → 028 → 029). Rescue and escape are named at the council and say why they cannot be chosen.
- It needs **two lines from you in `QRGameMode.cpp`** to save fully. Without them the story still works and still survives a save, because finished missions are in `CompletedMissionIds`; only the day stamps, the council's choice and the written record are lost on load.
- No item is ever granted. A mission pays morale, a team's morale, or trust with survivors who have not joined. Nothing that works today was locked behind a mission.

## How it works

| Part | File |
|---|---|
| Rules and all words (engine-free): the 30 rows, the chain, objective lines, direction words, the outcome record | `Source/QuietRiftEnigma/Public/QRStoryRules.h` |
| Test: ids, act and title against `DT_MissionsMainQuestline.csv`; plays the chain to the ending; old-save join; world with no camps or sites; nobody alive | `Tools/Tests/story_rules.cpp` |
| Game side: reads the world into numbers once a second, pays, toasts, writes the record | `Public/QRStoryDirector.h`, `Private/QRStoryDirector.cpp` |
| Words for tracker and journal from the replicated board | `Private/QRStoryText.h` |
| Replicated story (`FQRStoryBoard`), council RPC `Server_CommitCourse` | `QRColonyBoardComponent.h`, `QRColonyBoard.cpp` |
| Tracker block "MAIN STORY" and the ending card | `QRMissionHUDWidget.h/.cpp` |
| Journal section **Story**, the council page, the record page | `QRCodexWidget.h/.cpp` |
| Save record `FQRStorySaveData`, field `FQRGameSaveData::Story` (v16, no bump) | `QRSaveTypes.h` |

- `UQRStoryDirector` is a component on the game mode, made by `UQRMissionDirector::GetStory()` on first use and looked at from `TickScoutCheck` (1 Hz, host). Survival only: creative shows no story.
- The current mission is the first playable one not finished. A mission whose lines are already true completes when it is reached, one per second, each with its own toast. So nothing has to be redone and no order is demanded.
- Objective lines are remembered once met (a fire that went out still counts). MQ_026 is the exception: all five must hold at the same moment.
- A line about people can never ask for more people than are alive in the world. A mission about camps or Remnant sites is skipped if the world has none.
- An old save (or any save without the story record) walks the chain once, silently, with no toasts and no pay, three seconds after the world is ready.
- MQ_000 waits for `UQRPrologueSubsystem`: input unlocked and no card. It has no toast.
- The clock: only `DayNumber` is used. No hour of day is computed.

### Events, not state (the two places the world keeps no record)

1. **Something finished at a Camp Workbench.** The director binds `UQRCraftingComponent::OnCompleted` on each Camp Workbench it sees and counts (`FQRStorySaveData::BenchCrafts`).
2. **A player reached a landmark.** The journal's Places section (`"POI"`) existed and nothing wrote to it. The director now records a wreck section, minor landmark or Remnant site at 60 m, and another camp at 250 m. Ids are `PLACE_<KIND>_<x>_<y>`. This is saved by the codex already.

## The 30 missions

"Starts" is always "when the one before is finished"; the sheet's triggers are not checked. State: **works** = as designed, **mapped** = the design names something the game lacks, **not yet** = left out of the chain.

| Id | Title | What completes it in code | Pays | State |
|---|---|---|---|---|
| MQ_000 | Cryo Wake | Host in the world, wake card gone, input unlocked | nothing, no toast | works |
| MQ_001 | The First Safe Pocket | `FIELD_SHELTER`, `FIELD_FIRE`, `FIELD_MEAL` | morale +5 | mapped: windbreak = shelter, marker = cookfire, ration cache = first cooked meal. No BaseClaimToken |
| MQ_002 | Voices in the Debris | 1 living colonist with `bRecruited` | people | works. Hint gives the nearest unrecruited survivor as "ahead and to your left, about 120 m" |
| MQ_003 | Water Before Fire | `FIELD_WATER`; a player carries an item with `LiquidML>0 && bLiquidSafe` | morale +3 | mapped. A new survival game starts with a safe canteen, so line 2 is done on arrival |
| MQ_004 | First Night Protocol | `FIELD_FIRE`; `DayNumber >= 2` | +10 rapport to survivors not yet recruited | works. Daily report and leader requests already run without it |
| MQ_005 | No Global Stockpile | In any depot: 4 logs (`MAT_*_LOG`), 4 `MAT_STONE_CHUNK`, 2 usable food, 2 `MAT_SCRAP_METAL` | morale +5 | mapped: one depot kind, not four |
| MQ_006 | A Place for Work | A Camp Workbench stands; one thing finished at one (event 1) | morale +2 | mapped: no repair kit recipe exists (`RCP_REPAIR_KIT` is named by `TN_BASIC_TOOLING` and has no row) |
| MQ_007 | Names on the Board | 3 different jobs among recruits; 1 department with a leader in an office | morale +3 | works. The old one-off `CompleteMission("MQ_007")` in `QRColonyBoard.cpp` is removed |
| MQ_008 | Safe Known, Unknown, Suspect | `FIELD_FIRST_SPECIES`; `TN_FOOD_BASICS` unlocked | nothing | mapped: no per-food classify action |
| MQ_009 | The Missing Tool Chain | `IsReferenceKnown(REF_TOOLMAKING_JIG)`; `TN_BASIC_TOOLING` unlocked | nothing (the recipes are the payoff) | mapped: the starter depot is stocked with a jig, so a wreck run cannot be demanded |
| MQ_010 | Smoke, Clay, and Metal | An Anvil Forge and a Kiln Furnace stand | Engineering team morale +5 | works |
| MQ_011 | The First Real Schedule | 4 departments with a leader in an office | morale +3 | mapped: priority trees = leader focus, which already runs |
| MQ_012 | Militia Without Magic Guns | A weapon rack; `CaptureStock() >= 1`; 1 Guard | Guard team morale +8 | mapped: no drill action. The starter rack counts |
| MQ_013 | The Cartography Board | 3 pages in the journal's Places (event 2) | nothing | mapped: no board to build; the journal is the board |
| MQ_014 | Micro Improvements | Finished studies in 3 different families (`MicroResearchStates`, `QRMicro::Find`) | nothing | works |
| MQ_015 | Grid in the Dark | A generator, solar array or wind spire; a battery bank; a bench with `PowerState == Powered` | morale +5 | works |
| MQ_016 | Not Alone | A `PLACE_CAMP_*` page (a player came within 250 m of an `AQRFactionCamp`) | nothing | mapped: no diplomacy, "without a fight" not checked. Skipped if the world has no camp |
| MQ_017 | Terms of Trust | | | **not yet** |
| MQ_018 | Occupied Signal | A Remnant site studied (`REM_*` codex page, or `LastStudyGameHour >= 0`) | nothing | mapped: sites have no garrison. Skipped if the world has no site |
| MQ_019 | Extraction, Not Victory | `IsReferenceKnown(REF_REMNANT_PRINTHEAD)` | nothing | mapped: first relic from an Active site; needs `TN_REMNANT_INTERFACE_T2` |
| MQ_020 | Warm Systems | `IsReferenceKnown(REF_ENCRYPTED_CORE_CAPSULE)` | nothing | mapped: second study of an awake site. No escalation event exists |
| MQ_021 | Capital Breadcrumbs | 3 `TEC_INTEL_FRAGMENT` in packs and depots | nothing | mapped: holding them. No region is revealed (no map, and I did not want to point at the capital) |
| MQ_022 | The Human Cost | | | **not yet** |
| MQ_023 | Capital Approach | | | **not yet** |
| MQ_024 | The Long Signal | | | **not yet** |
| MQ_025 | Escape Hardware | | | **not yet** |
| MQ_026 | Permanent Foothold | At once: `GetColonyFoodDays() >= 5`, a live power source or battery, a kit on a rack, `ColonyMorale >= 60`, 6 recruits (or all who live) | morale +5 | mapped: treaties left out |
| MQ_027 | The Last Council | Journal → Story → The Last Council → "Stay and settle" (`Server_CommitCourse`) | morale +5; `ColonyState->SetEndingPath(PermanentFoothold)` | mapped: no debate scene |
| MQ_028 | Hold Until Dawn | `DayNumber` greater than the day of the choice | nothing | **works since 23 December:** the first night after the choice brings a storm and a raid, see "The last night" below |
| MQ_029 | What We Built | The record is written the moment this mission opens | the record | works |

### What is missing for the five, and what I propose

| Mission | Missing | Proposal |
|---|---|---|
| MQ_017 | Nothing changes a camp's trust: `UQRFactionComponent::ModifyTrust` and `CompleteContract` have no caller. No trade, aid or prisoner action | One real action first: give medicine or food at a camp gate (talk menu on a camp NPC) → `ModifyTrust`. Then the line is "trust with one camp at Neutral or better" |
| MQ_022 | No refugee group, no custody, no camp collapse | Spawn 2–3 unrecruited colonists near the player camp when a camp's leader dies (`AQRFactionCamp::OnLeaderDied`). Accept = recruit, refuse = they leave. Needs a design call on consequences |
| MQ_023 | `AQRSatelliteOutpost` is never spawned by worldgen; `SetDestroyed` has no caller | Your module. Spawn outposts, give the player a way to disable one, then the line is "2 outposts down" |
| MQ_024 | No beacon piece, no startup event. `TN_COMMS_T3` unlocks nothing buildable | A power piece `PL_BEACON_ARRAY` (high load, behind `TN_COMMS_T3`) and "kept powered for one full day". This opens the rescue ending: `QRStory::EndingBlock(Rescue)` returns null and the council offers it |
| MQ_025 | No launch, guidance or cryopod reference in `DT_ReferenceComponents.csv` | Three `REF_` items in high-tier wreck loot; line is "all three understood". Opens the escape ending the same way |

To add an ending: make its mission playable in the table, make `EndingBlock` return null for it, and give `Commit` its sentence. The council page already lists all three.

## Lines for you

**1. Save (QRGameMode.cpp).** After the line

```cpp
	if (MissionDirector) FQRSaveSnapshot::CaptureDirectives(MissionDirector->DirectiveStates,Data);
```

add

```cpp
	if (MissionDirector) MissionDirector->CaptureStory(Data);
```

and after the line

```cpp
	if (MissionDirector) FQRSaveSnapshot::ApplyDirectives(MissionDirector->DirectiveStates,Data);
```

add

```cpp
	if (MissionDirector) MissionDirector->ApplyStory(Data);
```

Both are declared in `QRMissionDirector.h`, which the game mode already includes. This is a plain struct copy, not a `FQRSaveSnapshot` pair, because `QRSaveSnapshotLibrary` is not mine; move it there if you want the rule kept strictly.

**2. Nothing else is required.** Optional: `ActivateMission(FName("MQ_000"))` in `BeginPlay` is now harmless and can stay.

## What the player sees

- **Tracker:** a "MAIN STORY" block above the missions: title, each line with `[x]` or a count, and a hint. While the First Steps / First Night row is up the hint is hidden (that row already says how), except the survivor direction.
- **Toast:** `Title / Done / what it changed`, to every player, with the Good sound.
- **Journal (K):** a **Story** tab, first in the list, chapters in order. A finished chapter shows why, what it took, what it changed and the day. The current one shows live counts and the hint.
- **Council:** on the MQ_027 page. "Stay and settle" is a button; the other two are text with the reason.
- **Ending:** a centre-screen card "WHAT WE BUILT" for 60 seconds when the record arrives, and a page "The colony's record" under Story for good. Play goes on; nothing is locked or reset.
- **The record** has these sentences, from the live world: day and course; living survivors by name; the lost by name (`SurvivorRecords` not alive); leaders with their team; camps found and camps without a leader; species, places and Remnant records in the journal; research projects finished and reference parts understood; chapters done.

## PIE checks, in play order

1. New Survival. The wake card plays; no story toast during it. When it clears, the tracker shows MAIN STORY / The First Safe Pocket with three lines.
2. Build shelter, cookfire, eat a cooked meal: lines tick, then the toast, morale up by 5.
3. Voices in the Debris: the hint ends "Someone is calling: …, about N m". Turn around: the words change. Recruit one: toast.
4. Water Before Fire should complete within seconds if the starter canteen is safe and you have drunk.
5. Sleep to day 2: First Night Protocol toast. Check an unrecruited survivor's rapport rose by 10.
6. Put logs, stone, food and scrap in the depot: counts move, toast.
7. Queue any recipe at the Camp Workbench: MQ_006 completes when it finishes. **Check `OnCompleted` fires on the host for a bench job.**
8. Three jobs and one office leader: MQ_007.
9. K → Story: chapters in order, days shown.
10. Walk to three wrecks or landmarks: K → Places fills; MQ_013 counts them.
11. Save, quit, Continue: same mission, same lines, days still shown (needs lines 1).
12. Load a save from before today: no toasts; the tracker is at the right mission after about three seconds.
13. Co-op guest: sees the same block, toasts and journal Story; can press the council button.
14. With cheats, reach MQ_026: break one of the five (eat the food) and confirm it does not complete until all hold.
15. Council: press "Stay and settle"; answer shows; MQ_028 appears; at dusk a warning, then a storm, then raiders; sleeping is refused until late in the night; at dawn two toasts a second apart; the card shows; K → Story → The colony's record.
16. Creative: no story block.

## The last night (23 December)

The sheet asks for "raid, D wake, weather, supply strain" before the final dawn. Until now
it was a night like any other, and you could sleep through it. Now, on the first night
after the council chose to settle, wait for rescue or fly (`QRLastNightRules.h`, tested;
`QRLastNight.cpp`):

- **Dusk:** everybody hears who is coming. "Commonwealth camp in the north-east has sent people this way, and
  the sky is closing in."
- **An hour later** a storm that lasts most of the night: magnetic, so the lights go out;
  dust when the beacon has to stay on the air.
- **About three hours after dusk** the nearest camp that has a reason to raid you attacks.
  A colony that made its peace with everybody is told so, and has only the storm.
- Nobody sleeps before five hours after dusk are over.
- It happens once. If the dawn did not count (beacon silent, nobody at the craft), the next
  night is an ordinary one. What has come already is saved (`NightParts`).

Root Cause has its own last night (report 28). Not built: something waking at the Remnant
sites, and a strain on supplies beyond what storm and raid take.

## Not verified

- No Unreal compile, no PIE. The offline checker passes with 0 errors and 0 warnings on `QRStoryDirector.cpp`, `QRColonyBoard.cpp`, `QRMissionDirector.cpp`, `QRMissionHUDWidget.cpp`, `QRCodexWidget.cpp`, `QRLeaderDirectives.cpp`, `QRSettlementWidget.cpp`, `QRSaveSnapshotLibrary.cpp`. `QRGameMode.cpp` was not rechecked with lines 1 in.
- `story_rules.cpp` passes: "30 missions match the sheet, 25 playable, ending reached in 40 looks".
- That a new UCLASS (`UQRStoryDirector`) and a new replicated USTRUCT pass UHT.
- That `OnCompleted` broadcasts on the host for every bench job, and that the wake's `IsCardShowing` goes false on a loaded game.
- Tracker layout: the block adds height inside the Objectives region, which scales down to fit. Not seen on screen.
- That each mapped objective is reachable in a real game (kiln and office unlock gates, kits for the rack, a third micro-study family). Read from code, not played.

## Not done

- The five missions above.
- No voice, no art, no map marker of any kind.
- The sheet's triggers (dusk approaching, first hostile sighting…) are not used: missions follow one another.
- Pressure and failure lines: none implemented, none added.
- `ColonyState->ActiveEndingPath` is set at the council but I did not check that it is saved; the story record carries the choice.
- Without lines 1, a load in the same session is caught (finished missions disappearing) and the story rejoins silently; the days and a written record are lost.
- The journal does not refresh by itself while open when the story moves; reopen it.
- `CLAUDE.md` priorities and `GDD_IMPLEMENTATION_STATUS.md` are not updated; they are not on my list.
- The CSVs are untouched.
