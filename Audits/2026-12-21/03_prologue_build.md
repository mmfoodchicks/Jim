# Prologue build: tracks A0, E and A

Date: 2026-12-22. Design: `PROLOGUE_DESIGN.md`. Nothing is committed; everything below is in the working tree.

Tracks A0 (contract), E (data, scripts) and A (flow, UI, menus) are written. Tracks B (ship interactables, NPCs, stations), C (cradle, cinematic) and D (surface wake) are not started. No Unreal build was run: none of the C++ has been compiled by the engine.

The prologue is built so that A + E alone reach the surface: every part B and C will supply has a stand-in in the director, and every wait has a time limit that ends in the normal surface start.

## 1. Changes to the contract (§11.2)

Read these before writing B, C or D. All are additive except the first.

| Change | Where | Why |
|---|---|---|
| `QRPrologue::ShipMapPackage` is `/Game/Maps/L_Prologue_Ship`, not `/Game/QuietRift/Maps/...` | `Public/Prologue/QRPrologueTypes.h:23` | Every map in the project is in `/Game/Maps`, and travel uses long paths |
| Added `DefaultSurfaceMap`, `Tag_Station` (`PRO_Station`), `Tag_PlayerCradle` (`PRO_Cradle_614`), `Beat_PodEntered` | `QRPrologueTypes.h:24-31` | The director's stand-ins look for these |
| Subsystem additions: `ShowSubtitle`, `HideCard`, `IsCardShowing`, `StopCue`, `StopAllCues`, `HasCue`, `IsVoicePlaying`, `GetSkipOfferStation`, `IsInputLocked`, `IsLookAllowedWhileLocked`, `GetShipLights`, `GetKeysForAction`, `GetSpeakerDisplayName`, `ShowSkipPrompt`, `HideSkipPrompt`, `SetClockText`, `SetTaggedText` | `Public/Prologue/QRPrologueSubsystem.h` | Needed by the director, the pause menu and the later tracks |
| Speech request beat: the director reports `PRO_Say_<NodeId>` when it wants a dialogue node spoken | `QRPrologueDirector.cpp:345` | An NPC that owns the node starts it and reports `<Node>_L1`. If no `<Node>_…` beat arrives in 2.5 s the director shows the node as subtitles itself |
| Line beats `<Node>_L<n>` are reported when the line **starts**; `<Node>_End` after the last line | `QRPrologueDirector.cpp:363` | The hooks (`OKA_MB_02_L1` bleed, `LIN_02_L1` song) need the start |
| Hand-off options are `Mode=…?QRStart=New?Start=CrashPod[?Prologue=1][?listen]` | `QRPrologueRules.h` `HandoffOptions` | `QRStart=New` is what `AQRGameMode` already needs for a new game. `Prologue=1` only when the med bay was finished |
| Hand-off goes through the loading screen (`TravelToMap`), with `OpenLevel` as the fall-back | `QRPrologueDirector.cpp:862` | The design carried black and tinnitus across the load; the loading screen is what the surface world build expects |
| The menu passes `?Coop=1` to the ship, never `?listen`; the ship adds `?listen` at hand-off | `QRMainMenuWidget.cpp:210`, `QRPrologueGameMode.cpp` `InitGame` | The ship is solo (§9.8) |
| PA cues queue instead of overlapping; a looping cue asked for twice plays once | `QRPrologueCuePlayer.cpp:77`, `:98` | Two announcements at once were unreadable |
| "Play prologue" is a toggle button, not a check box; the skip "ring" is a bar | menu, `QRPrologueWidgets.cpp` | Matches the Host co-op switch and the field UI kit |
| `ORA_HIT_02` is at fall 1.2 s and `ORA_FALL_01` at 2.6 s | `DT_PrologueBeats.csv` | The design times made them overlap |
| Extra cues: `SFX_EngineRumble`, `SFX_EntryRoar`, `SFX_RetroRoar`, `SFX_WindHowl`, captions `CAP_SILENCE`, `CAP_MUFFLED` | `DT_PrologueCues.csv` | Beats needed them |
| `Art/Crash/Meridian.md` wins on the ship's look (480 m, two counter-rotating rings, chemical stages, no fusion drive) | data and layout comments | Decision from the brief |

Beat row parameters (what Track C must read from `DT_PrologueBeats`): PlayCue `Param`=cue, `Target`=source tag. StopBus `Param`=bus name or `Cue:<id>`, `A`=fade. LowPass `Param`=bus, `A`=Hz. SetLights `Param`. Fade `A`=alpha, `B`=seconds. Blink `A/B/C`=close/black/open. Blur, Vignette, Chromatic `A`=target, `B`=seconds. FovPulse `A`=deg, `B`=Hz, `C`=seconds. Shake `A`=scale, `B`=seconds. Flash `A`=seconds, `C`=reduced-flash seconds. TimeDilation `A`=rate, `B`=seconds. BackdropSpin `A`=rate, `B`=seconds. LookAssist `A`=yaw, `B`=seconds. WindowState `Param`=Intact/Cracked/Gone. WindowOverlay `Param`=text, `A`=1/0. ClockText `Param`, `Target`=`PRO_LidHUD` or none for the wall clocks. SpawnDebris `Param`=group. Stage `Param`=Space/NightSide/Descent/Black. Mark rows are reported as beats by row name (`POD_Impact`, `POD_End`, `FALL_Bridge`, `FALL_End`, …).

## 2. What each track built

Paths are under `QuietRiftEnigma/`. Source paths are under `Source/QuietRiftEnigma/`.

### A0: contract

| File | Content |
|---|---|
| `Public/QRInteractable.h` | `IQRInteractable` exactly as §11.2 |
| `Public/Prologue/QRPrologueTypes.h` | Enums, the seven row structs, `FQRPrologueSettings`, paths and tags |
| `Public/Prologue/QRPrologueSubsystem.h` | The hub every track talks to |
| `Public/Prologue/QRPrologueRules.h` | Engine-free rules: state transitions, skip resolution, timeline cursor, cue length, ducking, subtitle stack, typewriter, hold-to-skip, station plan, PA scheduler, reminders, hand-off options, key tokens |
| `Tools/Tests/prologue_rules.cpp` | Tests all of the rules |

### E: data and scripts

| File | Content |
|---|---|
| `Content/QuietRift/Data/Prologue/DT_Prologue{Cues,Beats,Assessment,Passengers,Shots,CameraKeys,Debris}.csv` | 133 cues, 173 beats, 14 stations, 11 passengers, 12 shots, 25 camera keys, 41 debris rows |
| `…/DT_PrologueDialogue_Authoring.csv` and `DT_PrologueDialogue.json` | 40 nodes, 69 lines. The CSV is the source; the seeder folds it into the JSON |
| `Tools/Tests/test_prologue_data.py` | Checks columns, enums, cue references, design times, voice overlap, stations, dialogue chains, shots, debris budget, assets on disk |
| `Tools/EditorScripts/qr_seed_prologue_tables.py` | Creates and fills the eight DataTables; checks row counts. `--check` works offline |
| `Tools/EditorScripts/qr_build_prologue_ship.py` | Builds `/Game/Maps/L_Prologue_Ship`. `--check` validates the layout offline against §3.2 and the tables |
| `Tools/EditorScripts/qr_import_prologue_audio.py` | Imports the synthesised WAVs, sets loops, re-points moved Fab sounds, lists text-only cues |
| `Tools/AudioScripts/qr_synth_prologue_sfx.py` | Synthesises 25 effects, ambiences and music beds to `Saved/QRPrologueAudio`. No speech |

The ship builder makes the structure (floors, walls, ceilings, stairs, station hardware) from engine cubes, so the map has sound collision and plays with no Fab pack and no prologue art. Fab meshes and `Content/Meshes/Prologue` art are dressing: each is measured before placing and left out with a log line when missing. Track B and C classes are spawned when they exist (`QRPrologueNPC`, `QRAssessmentStation`, `QRIssueLocker`, `QRAssessmentTarget`, `QRStrikePad`, `QRCryoPodActor`, `QRSpaceBackdrop`, `QRPrologueCinematic`); otherwise a tagged stand-in keeps the place.

### A: flow and UI

| File | Lines | Content |
|---|---|---|
| `Private/QRPrologueTypes.cpp` | 49 | Settings helpers |
| `Private/QRPrologueSubsystem.cpp` | 442 | State (`:77`), reports (`:98`), lights with alarm blink (`:176`), clocks (`:230`), input lock (`:244`), key lookup (`:271`), key tokens (`:305`), widgets (`:333`), subtitles (`:392`) |
| `Private/QRPrologueCuePlayer.cpp`, `Public/Prologue/QRPrologueCuePlayer.h` | 268 | Take choice (`:60`), PA queue (`:77`), play (`:98`), upkeep: finished sounds, ducking, queue (`:165`) |
| `Private/QRSubtitleWidget.cpp`, `Public/Prologue/QRSubtitleWidget.h` | 117 | Two-row subtitles. Self-contained: `ShowLine(SpeakerName, Line, Seconds)`, `ClearLines`, `SetTextScale`, `SetShowSpeakerNames` |
| `Private/QRPrologueWidgets.cpp` and three headers | 217 | Objective + prompt, hold-to-skip bar, text card |
| `Private/QRPrologueGameMode.cpp`, header | 122 | Options, creative off, remote joins refused, director spawn, loading screen reveal, `QRPro_*` console commands |
| `Private/QRPrologueDirector.cpp`, header | 901 | Start and fail-safe (`:123`), states (`:217`), speech (`:363`), beat hooks (`:418`), bleed lesson (`:461`), stations (`:529`, `:553`, `:567`), cradle (`:592`), sequence runner (`:628`, `:661`, `:705`), skips (`:780`), hand-off (`:825`, `:862`) |
| `Private/QRPrologueData.h` | 17 | Loads a table only if its package exists |
| `QRMainMenuWidget` | edit | Toggle built at `.cpp:74`, travel at `:204-217`, handlers at `:220`, `:230` |
| `QRPauseMenuWidget` | edit | Ship detection and skip buttons at `.cpp:80-103`, handlers at `:182-213` |
| `QRSettingsWidget` | edit | Section at `.cpp:106-122`, logic at `:177-235` |

**The place left for the VERA panel:** `Private/QRSettingsWidget.cpp:124`, the comment block headed `ASSISTANT (VERA)`, inside `RebuildWidget`, right after the Player voice button. Add the panel with `Column->AddChildToVerticalBox(Panel)`; it scrolls with the rest. Hook its reset into `HandleDefaults` and `HandleUndo`, where `ApplyComfort` is already called.

## 3. What the next builder must know

### For all tracks

- Talk to `UQRPrologueSubsystem::Get(this)`. Only the director calls `SetState`.
- When the state becomes `Handoff`, stop: no more cues, beats or camera work. The director owns the screen from there.
- The director decides whether a real actor exists by **class name**: `QRCryoPodActor` and `QRPrologueCinematic` (any subclass counts). Keep those names.
- Lines without a recording still take their time (`FallbackSeconds`, or reading speed), and show as subtitles. `PlayCue` returns that time.
- `SetInputLock` already stops movement and look on the controller. Jump, fire, interact and the hotbar are **not** blocked: `AQRCharacter` does not read `OnInputLockChanged` yet. Track B should make it obey (QRCharacter was not edited in this pass).

### Track B (ship)

- Tag every station actor `PRO_Station` and `PRO_Station_<Id>`. With no `PRO_Station` actor in the map, the director passes the whole assessment a few seconds after Reyes's briefing.
- A station reports `Entered`, `Passed`, `Failed`, `Hinted`, `SkipOffered`, `Exited`. On hearing `Skipped` for itself (from the director) it must stand down and not report `Passed`.
- The station plays its own `IntroCue`, `PassCue`, `FailCue`, `HintCue` and prompt. The director plays `REY_S00_01..03` on first entry to the Well (X ≥ 56 m), `REY_S14_02` after the last pass, `REY_SKIP`, the PA lines and the `ORA_POST` calls. Lockers play `REY_S10_RESUP`, `REY_S10_STRIP`, `REY_S11_STRIP`.
- An NPC listens on `OnBeat` for `PRO_Say_<NodeId>` for its own nodes, and must report `<Node>_L1` within 2.5 s or the director narrates over it.
- The builder sets these properties by their Python names: station `station_id`, `zone_box`, `start_box`, `finish_box`, `fail_box`, `cover_box` (UBoxComponents); locker `grant_spec` (string like `WPN_SERVICE_PISTOL:1:slot4:rounds4;AMO_PISTOL:12`), `strip_station_id`, `prompt_text`; NPC `passenger_id`; cradle `cradle_id`, `is_player_cradle`. Name the C++ properties to match (`StationId`, `ZoneBox`, `GrantSpec`, `bIsPlayerCradle`, …) or change `qr_build_prologue_ship.py`.
- Layout numbers (station boxes, lamp, target and placard positions) are the `STATIONS` and `S0x_*` tables at the top of `qr_build_prologue_ship.py`.
- The item ids in the locker specs (`WPN_SERVICE_PISTOL`, `AMO_PISTOL`, `EQP_HATCHET_T1`, `FOD_FIELD_RATION`) were not checked against `DT_Items_Master`. Check them.

### Track C (cradle and cinematic)

- The cradle reports the beat `PRO_PodEntered`; the director then enters `PodSequence`. End each sequence with `ReportSequenceFinished`. If none arrives 12 s after the sequence length, the director moves on.
- Hold-to-skip is the director's: it polls the Jump action, shows the bar and calls `RequestSkip(Cinematic)`. On that request the director moves to `FallCinematic` if still in the pod. The cinematic must jump to 92 s (`QRPrologueRules::BridgeStartSeconds`) when it hears `OnSkipRequested(Cinematic)`, or start there if it begins after the request.
- "Skip prologue" from the pause menu: the director stops all cues, goes to `Handoff` and plays fall beats 92–99 itself over black.
- Without the cinematic actor the director plays the beat table as sound, lights and subtitles only, and the fall is over black.

### Track D (surface)

- `AQRGameMode` does not read `Start=CrashPod` or `Prologue=1` yet. Both are ignored today, which gives the normal surface start and starter kit. That is the fail-safe; keep it as the default path.
- New Survival with the prologue off still sends `Mode=Survival?QRStart=New`, unchanged. The design's `?Start=CrashPod` for that path was left for Track D to add with the wake pod.
- `PrologueSeen` is written at hand-off. `TitleDropShown` is not used yet.
- The subsystem exists in the surface world too: `PlayCue`, `ShowSubtitle`, `ShowCard(GameTitle)` and `SetInputLock` work there.

## 4. Left out, and why

| Left out | Why |
|---|---|
| Tracks B, C, D | Scope of this pass |
| Speech audio, `qr_tts_prologue_vo.py` | Not allowed in this pass. Every line is a subtitle with a fall-back time |
| `AQRCharacter` edits (`DoInteract` hook, obeying the input lock) | Track B's edit list; the director polls keys for its stand-ins |
| Speaker colour in subtitles | Names are shown in capitals instead; colour needs rich text styles |
| Per-bus volume sliders | Only Master volume exists; cue volume comes from the row |
| `ReduceCameraShake`, `ReduceGraphicContent` effects | The settings are stored and shown; the camera and debris that obey them are Track C's |
| `Night` lights in `PostAssessment` | Light tags are ship-wide, so `Night` would darken every room. The pod sequence's own `SetLights` beat does it |
| The Python scripts were not run inside Unreal | No editor here |

## 5. Risks at first compile

Checked here: brace balance on every new and edited file; every declared function has a body; `git diff` of the three edited widgets shows only the intended lines replaced. `Tools/CompileCheck/check.py` (the work-in-progress stub check) passes `QRPrologueTypes.cpp`, `QRPrologueCuePlayer.cpp`, `QRPrologueGameMode.cpp` and `QRPrologueDirector.cpp` with 0 errors. It cannot check the subsystem or the widget files: its stubs lack `Engine/Engine.h`, EnhancedInput and most of UMG.

Most likely trouble, in order:

1. `QRPrologueSubsystem.cpp`: never type-checked. Watch `QueryKeysMappedToAction` on a const subsystem pointer (`:299`), the private template `EnsureWidget` (`:333`), and `TInlineComponentArray<ULightComponentBase*>` (`:43`).
2. Widget files: `USizeBox::SetMaxDesiredWidth`, `UTextBlock::SetJustification`, `UProgressBar::SetFillColorAndOpacity`, `FText::ToUpper`.
3. `QRPrologueCuePlayer.cpp`: `UAudioComponent::bIsPaused` and `bAutoDestroy` are read and written directly (`:173`, `:214`, `:230`).
4. `QRPauseMenuWidget.h` forward-declares `enum class EQRPrologueSkip : uint8;`. If UHT objects, include `Prologue/QRPrologueTypes.h` instead.
5. `QRPrologueRules.h` brings `<string>` and `<algorithm>` into engine code; `std::basic_string<TCHAR>` is used for key tokens.
6. `TEXT("…\u00B7…")` (the middle dot in the clock text) in `QRPrologueSubsystem.cpp:233` and the title card.
7. Runtime, not compile: `AQRHUD` and `BP_QRCharacter` run for the first time under a game mode that is not `AQRGameMode`. Anything in them that assumes `AQRGameMode` without a null check will show here.

## 6. Editor steps, in order

Build the C++ first (Ctrl+B). The row structs and the game mode must exist before the scripts run.

1. Outside the editor, make the sounds (about 30 s):
   ```
   python D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\AudioScripts\qr_synth_prologue_sfx.py
   ```
2. Tables:
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_prologue_tables.py').read())
   run()
   ```
3. Sound import (after step 2; it refills the cue table):
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_prologue_audio.py').read())
   run()
   ```
4. The ship map:
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_build_prologue_ship.py').read())
   run()
   ```
   Coloured greybox needs `qr_build_qr_materials.run()` to have been run once; without it the map is grey and still plays. Re-run step 4 after Tracks B and C compile, so their actors replace the stand-ins.

All four are safe to re-run. The bandage lesson needs `MED_BANDAGE` in the item table (`qr_seed_items`); without it the scene skips the lesson.

## 7. PIE checks

Start from `L_MainMenu` unless a step says otherwise.

1. **Menu.** "Play prologue: ON (about 15 minutes…)" sits under New Survival Game. Click it: it reads OFF. Restart the editor: it is still OFF. Turn it back ON.
2. **No map.** Rename `L_Prologue_Ship.umap` away. The toggle is gone and New Survival opens the world as before. Put the map back.
3. **Start.** New Survival Game. Expect the loading screen, then a black card that types four lines. Press Space after two seconds: the card goes and the med bay fades in.
4. **Med bay.** After about three seconds Okafor's lines appear as subtitles, two rows at most. You can look but not walk until her first three lines end. On "Hold still" two bandages are in hotbar slot 1 and you are bleeding. A prompt names the real keys. Apply a bandage: the prompt clears and her last three lines play. Then the objective reads "Report to Sergeant Reyes…".
5. **Fail-safe wait.** Repeat step 4 and do nothing for 150 s: the bleed is treated for you and the scene goes on.
6. **Ship.** Walk the length of Main Street into the Well. You should not fall through anything or get stuck in a pressure vestibule. Reyes's three lines play one after another. With no stations built, the assessment passes itself about four seconds after she stops, and ORA calls you to cradle 614. The wall clocks read 20:40.
7. **PA.** Before entering the Well, wait 150 s: one ORA announcement plays. It never talks over another voice.
8. **Cradle.** Walk to cradle 614 in Cryo Bay C (front row, one in from the end nearest the lounge; its number is amber). A prompt appears within about 2.6 m. Press Interact. The pod and fall play as sound and subtitles; the fall is black. Hold Jump: a bar fills in the bottom right and the sequence jumps to its last seconds.
9. **Landing.** After the fall the loading screen appears and the surface loads as a normal new survival game with the canteen.
10. **Pause.** On the ship press Esc at any point, including the title card: the menu opens. There is no Save button; the line reads "The ship keeps its own log." "Skip assessment" shows only between the med bay and the end of the assessment. Click "Skip prologue" once: it turns red and asks again. Click again: a few seconds of black and sound, then the surface.
11. **Settings.** Open Settings from the pause menu. Under "SUBTITLES AND COMFORT": turn Subtitles off and no line shows; set Subtitle size to 160% and the next line is larger; turn "Show who is speaking" off and the name prefix goes. Defaults and Undo restore them. Tab and a gamepad reach every control.
12. **Console.** On the ship: `QRPro_Jump ShipOpen`, `QRPro_PassAll`, `QRPro_Lights Alarm` (red lights blink at 1 Hz; steady with Reduce flashing on), `QRPro_Cue SFX_Alarm`, `QRPro_Handoff`.
13. **Missing tables.** Delete `DT_PrologueCues` and start New Survival with the prologue on: the log says the tables are not seeded and the surface loads.
14. **Co-op.** Host co-op ON, prologue ON, New Survival. A second client connecting during the ship is refused with "The host is in the prologue. Join after landing." After landing the same client can join.
15. **Unchanged paths.** New Creative Game and Continue behave as before.

## 8. Results of the checks run here

| Check | Result |
|---|---|
| `g++ -std=c++20 -Wall -Wextra -Werror Tools/Tests/prologue_rules.cpp` | Pass |
| `python3 Tools/Tests/test_prologue_data.py` | OK |
| `python3 Tools/EditorScripts/qr_seed_prologue_tables.py --check` | 8 tables counted, JSON written |
| `python3 Tools/EditorScripts/qr_build_prologue_ship.py --check` | Layout OK: 7 rooms, 24 cradles, 11 posts, 14 stations, 3 lockers |
| `python3 Tools/AudioScripts/qr_synth_prologue_sfx.py --check` | 25 files, 0 problems |
| `py_compile` on all five scripts | Pass |
| `Tools/CompileCheck/check.py` on four prologue files | 0 errors; the other files could not be checked (missing stubs) |
| Unreal build, editor scripts in the editor, PIE | Not run |
