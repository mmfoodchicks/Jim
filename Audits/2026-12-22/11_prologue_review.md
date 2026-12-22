# 11. Prologue review and the surface start

Date: 2026-12-22. Nothing here was compiled by Unreal or run in the editor.
Checks run: CompileCheck (`--jobs 2`) on every file touched, 0 errors, 0 warnings;
`prologue_rules.cpp`, the new `surface_wake.cpp`, `test_prologue_data.py`, and the
`--check` modes of `qr_seed_prologue_tables.py` and `qr_build_prologue_ship.py` all pass.

Paths below are under `QuietRiftEnigma/Source/QuietRiftEnigma/` unless they start with `Tools/`.

## 1. Can New Game hang, crash, soft-lock, lose input or start wrong?

Before these fixes, yes, in four ways (F1 to F4). After them I found no path that
holds the player for ever. The longest waits left are listed in section 5.

| Path | Result |
|---|---|
| Ship map never built (today) | The menu hides the prologue switch and sends `Mode=Survival?QRStart=New?Start=CrashPod`. Until your lines in section 3 are in, `Start=CrashPod` is ignored and the start is today's. |
| New Survival, prologue on | Ship, then the surface with `Start=CrashPod` and, when the med bay was finished, `Prologue=1`. |
| New Creative, Continue, Join | Never touch the ship. Unchanged. |
| Host with co-op on | The ship is not opened as a listen server, so nobody can join it. `?listen` is added at the hand-off. A guest who tries early gets the normal "could not connect". |
| Tables or a cue missing | The director hands off at once (F1 fixed the 20 s black wait this caused). A missing single cue plays as its subtitle with reading-speed timing. |
| Optional classes missing (NPC, stations, cradle, cinematic) | The director narrates, passes the assessment itself, uses the tagged stand-in cradle and plays the fall as sound over black. |
| Skip at any moment | Every state before Handoff has "Skip prologue" in the pause menu. Hold-to-skip covers the pod and the fall. |
| Death on the ship | Was a soft-lock (F2). Now the player is put back on their feet. |
| Quit to menu, New Game again, second PIE session | No statics hold world state. Settings are in the ini only. Timers are cleared in `Deinitialize`; the travel lambda holds a weak pointer. |

## 2. Findings

Status: **Fixed** = changed in this pass. **Open** = left, with the reason.

### Defects that could stop or spoil a New Game

| # | Where | What was wrong | Status |
|---|---|---|---|
| F1 | `Private/QRPrologueDirector.cpp:905` (`Travel`), `:883` (`TickHandoff`) | A hand-off asked for during the ship's own BeginPlay (tables missing, or `Jump=Handoff`) reached the loading screen while it was still in its LoadingMap state. `TravelToMap` logs "ignored" and does not call the failure delegate, so the player sat on a black, input-locked ship for 20 s until the retry. | **Fixed.** `Travel` waits while `IsTravelInProgress()`; `TickHandoff` asks again each tick and opens the surface directly after 20 s. |
| F2 | `Private/QRPrologueDirector.cpp:314` (`Tick`) | Death on the ship was permanent. `OnDied` disables input and asks `AQRGameMode` for the respawn; the ship's game mode is not one. The health floor only catches slow loss, not one hard hit or a fall. A body that fell out of the hull or was destroyed was also lost. | **Fixed.** A dead player is revived where they stand, or at the first standing spot after a fall of more than 30 m below it (walking states only). No pawn at all: `RestartPlayer`. |
| F3 | `Tools/EditorScripts/qr_build_prologue_ship.py:798`, `Private/QRMainMenuWidget.cpp:212` | The script builds and saves the map even when `QRPrologueGameMode` is not built yet, and then the game mode is not set. The menu only checks that the map exists, so New Survival would open the ship as a normal survival world and run worldgen on it. | **Fixed** in the menu: the ship options now carry `?game=/Script/QuietRiftEnigma.QRPrologueGameMode` (`QRPrologue::ShipGameMode`), which overrides the map's setting. Script unchanged. |
| F4 | `Private/QRPrologueDirector.cpp:638` (`TickPostAssessment`) | With a real cradle actor in the map the function returned before the time-out, so a cradle that never reported `PRO_PodEntered` held the player until they found "Skip prologue". | **Fixed.** The 7-minute auto-advance now runs either way. |
| F5 | `Private/QRPrologueDirector.cpp:612` | Stations in the map but an empty or missing station table: no objective and no way on except the pause menu. | **Fixed.** The assessment passes itself in that case too. |
| F6 | `Private/QRPrologueSubsystem.cpp:253` (`ApplyInputLockToController`) | The lock kept its own "applied" flags. `AQRCharacter` calls `ResetIgnoreInputFlags()` on possession and when the world-build hold ends, which wiped the controller's counts and left the lock believing it was still on. | **Fixed.** The lock compares with the controller and re-applies. New `RefreshInputLock()`, called by the director and the surface wake each tick. |
| F7 | `Private/QRPrologueGameMode.cpp:83` | The no-director fallback opened the surface as survival, solo, whatever was chosen. | **Fixed.** Uses `HandoffOptions(bWantCreative, false, bWantListen)`. |
| F8 | `Private/QRPrologueDirector.cpp:940` (`OpenSurfaceDirectly`) | The retry path dropped `Prologue=1` even after a full ship play. | **Fixed.** |
| F9 | `Private/QRPrologueDirector.cpp:135` | Beat and station rows are read with `reinterpret_cast`. A table saved with another row struct would crash. | **Fixed.** A table whose row struct does not match is treated as missing. |

### Smaller things

| # | Where | What | Status |
|---|---|---|---|
| F10 | `Private/QRPrologueWidgets.cpp:87,191`, `Private/QRSubtitleWidget.cpp:87` | Widgets tick under the pause menu. The title card, timed prompts and subtitles ran out while paused; the title card then left up to 8 s of plain black. | **Fixed.** They wait while the world is paused. |
| F11 | `Private/QRPrologueCuePlayer.cpp:213,230` | `StopBus` / `StopCue` at world teardown could call into a destroyed audio component. | **Fixed** (`IsValid`). |
| F12 | `Private/QRPrologueSubsystem.cpp` widget anchors | A timed prompt sits at 70% of screen height and subtitles grow upward from 84%. Two long subtitle lines at 160% size can overlap the prompt. | Open. Needs a look in PIE before moving anything. |
| F13 | `Private/QRPrologueDirector.cpp` (`HandleSkip`) | "Skip prologue" pressed after the fall has passed 92 s replays the last 7 s. | Open. Harmless. |
| F14 | `Private/QRPrologueDirector.cpp:916` | `PrologueSeen` is written even when the ship was left at once because the tables were missing. Nothing reads the key yet. | Open. |
| F15 | `Tools/EditorScripts/qr_import_prologue_audio.py:29` | Imports `unreal` at the top, so it has no offline `--check`. | Open. Not a runtime risk. |
| F16 | `Tools/EditorScripts/qr_seed_prologue_tables.py` | `--check` rewrites `DT_PrologueDialogue.json` each run (same bytes today). | Open. |

Checked and found sound: UObject pointers in the director, subsystem and cue player are all
`UPROPERTY` or weak; one named namespace per .cpp and no helper name is repeated across the
prologue files; `LOCTEXT_NAMESPACE` is closed in each file; looping cues stop with the world
(`Deinitialize` → `Shutdown`); every `{key:Name}` in the data matches a `<Name>Action` on
`AQRCharacter`; the comfort settings write and flush on change.

## 3. The surface start (Track D)

New files:
- `Public/Prologue/QRSurfaceWakeRules.h` — engine-free rules: when to wake, the beat times, standing spots, when the title shows.
- `Public/Prologue/QRSurfaceWake.h`, `Private/QRSurfaceWake.cpp` — `AQRSurfaceWake`.
- `Tools/Tests/surface_wake.cpp` — the rules test.

What it does, host only:
1. `Prologue=1`: records the six ship codex entries on the surface (design 8.4).
2. `Start=CrashPod`, survival, fresh world: finds cradle 614 on the crash clearing (`SM_QR_Cradle614`), tests five places beside it for flat ground and a clear capsule, and moves the player to the first good one, looking up along the cradle.
3. Holds black until the loading screen has lifted. Then: ringing; fade in from 1.5 s over 4 s; gasp and free look at 3 s; "Ground contact." 4 s; "Occupant: alive." 5.5 s; "Beacon active." 7.5 s; all controls at 8 s. Lines come from the cue table, or as plain subtitles when the table is not seeded.
4. A player who did not play the ship gets a 6 s Move / Look / Interact prompt.
5. Title `QUIET RIFT: ENIGMA`, once per profile (`TitleDropShown`), in daylight, at least 6 s after control returns, with `MUS_FirstLight`.

Fallback: if the cradle mesh is not imported, no spot is clear, or the subsystem is missing,
`Begin` returns null, logs one `[SurfaceWake]` line and changes nothing. The starter kit is
not touched. A death during the wake, or the actor ending, hands the lock and the fade back.

The menu now sends `?Start=CrashPod` on New Survival without the ship (`Private/QRMainMenuWidget.cpp:218`).

### Lines for you

`Public/QRGameMode.h`, beside `bool bCreativeMode = true;` (line 191):
```cpp
	// Travel options Start=CrashPod and Prologue=1 (PROLOGUE_DESIGN.md 8).
	bool bCrashPodStart = false;
	bool bProloguePlayed = false;
```

`Private/QRGameMode.cpp`, add `#include "Prologue/QRSurfaceWake.h"`. In `InitGame`, straight after the `Mode` if/else chain that ends at line 168:
```cpp
	bCrashPodStart = UGameplayStatics::ParseOption(Options, TEXT("Start")).Equals(TEXT("CrashPod"), ESearchCase::IgnoreCase);
	bProloguePlayed = UGameplayStatics::ParseOption(Options, TEXT("Prologue")) == TEXT("1");
```

`Private/QRGameModeWorldBuild.cpp`, add the same include. In `FinishWorldBuild`, between `HoldPlayersForWorldBuild(false);` (line 1217) and `WelcomeConnectedGuests();` (line 1221), so guests land beside the moved host:
```cpp
	AQRSurfaceWake::Begin(GetHostCharacter(), bCrashPodStart, bProloguePlayed, bCreativeMode, bWBResume);
```

`Private/QRGameMode.cpp`, one-shot boot, after the `BeginFreshWorld();` block at lines 312-316:
```cpp
	if (!bResume) AQRSurfaceWake::Begin(GetHostCharacter(), bCrashPodStart, bProloguePlayed, bCreativeMode, false);
```

Optional, your call (design 8.2, a 05:00 start so sunrise and the title come about 50 s in; today a new world starts at 00:00 and the title waits about 5 minutes for dawn). Where a fresh world is first set up, before the clock is synced to the game state:
```cpp
	if (QRSurfaceWake::ShouldWake(bCrashPodStart, bCreativeMode, false)) WorldTimeSeconds = DayLengthRealSeconds * 5.0f / 24.0f;
```
(needs `#include "Prologue/QRSurfaceWakeRules.h"`).

Nothing is needed in `QRCharacter*`: `AreControlsLocked()` already covers the wake.

### Meshes I would use if they existed

| Mesh | Size | Use |
|---|---|---|
| Cradle 614 with a hinged or separate fitted lid and a marked eye point | Same footprint as `SM_QR_Cradle614`; lid as its own mesh with the pivot on the hinge line | Wake lying inside with the lid shut, then the design's "pull the release" beat. Today the lid already lies on the ground, so the player wakes beside the cradle. |
| Release handle, yellow and black | About 12 x 4 x 4 cm, emissive strip | The interact target for that beat. |
| Emergency cord kit bag, orange, with a strobe lens | About 45 x 25 x 20 cm | The design's kit pickup (bandages, MRE, multi-tool). Not built: the brief keeps today's kit. |
| Signal flare body | About 25 cm long, 4 cm across | The beacon and answering flares after MQ_000. |
| Scorch decal or shallow crater ring | About 6 m across | Ground under the cradle. |

## 4. Other small jobs done in this pass

- `Private/QRDialogueWidget.cpp:107` — Esc calls `EndConversation()` when a talk is running; the ending closes the box.
- `Public/QRNPCColonist.h`, `Private/QRNPCColonist.cpp` — `CropContam` and `WashHoursLeft` replicate.
- The guest farm section needed no change: it is not authority-gated and its orders already go through the relay. It also reads `PlantedSeedId` and `GetPromptName()` on the bed, so those need to be right on a guest too.
- Study bonuses: `Private/QRNPCColonist.cpp:638` (crops), `:759` (medic), `Private/QRDepartment.cpp:318,331` (work rate).

## 5. PIE checks, in play order

1. Main menu with no ship map: no prologue switch. New Survival: after your lines, you wake beside cradle 614; log line `[SurfaceWake] the player wakes beside cradle 614`.
2. During the wake: black, fade, three Pod lines, look free at 3 s, move free at 8 s, then the key prompt. Jump, fire and the hotbar do nothing before 8 s.
3. Open and close the pause menu during the wake: it resumes where it stopped and the controls still unlock.
4. Canteen in the hotbar as before. Colonists and guests unaffected.
5. Play to daylight: the title shows once. Start another new game: it does not show again.
6. New Creative and Continue: no wake, no title.
7. With cradle art missing (`qr.CodexArt 0` before the map loads): normal start and one `[SurfaceWake]` warning.
8. Build the ship (`qr_build_prologue_ship.run()`), do not seed the tables, New Survival with the prologue on: straight to the surface within a second or two, not 20 s.
9. Seed the tables. Prologue on: title card (pause on it and resume: the card is still there), med bay, bandage, walk to the Well, assessment passes itself, cradle, pod, fall, surface with the wake and no key prompt. Codex shows the six ship entries.
10. On the ship: `damage` yourself to death or fall off a deck if you can find a gap. You are stood back up.
11. "Skip prologue" from the pause menu in each state; hold Jump in the pod and in the fall.
12. Host a co-op game with the prologue on: the surface opens as a listen server and a guest can join after landing.
13. Quit to menu from the ship, New Game again, then stop and start PIE.

## 6. Not done

- The design's full MQ_000: lid release, kit bag, bleeding and Okafor's echo, the daylight marker, flares, autosave hold, the mid-mission reload path. The brief asked for the wake, the title and today's kit only. `Prologue=1` therefore carries the codex entries and drops the key prompt, nothing else.
- The wake does not put the player inside the cradle (no lid-on mesh, and the cradle has blocking collision).
- No change to the three editor scripts or to anything in `Data/Prologue`.
- F12 to F16 above.
- Longest waits that remain by design: med bay 7 minutes if a scene stalls, the cradle 7 minutes after the last call, a sequence its length plus 12 s. All have a pause-menu skip.
