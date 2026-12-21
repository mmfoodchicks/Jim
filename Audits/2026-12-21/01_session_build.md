# 01 — Session and co-op build, stage 1 (2026-12-21)

Fixes for `01_session_world_fable.md` (M1–M5, m1–m7), guest saves, and host/join from the main menu.
**Nothing here was compiled or run in Unreal.** Checked: brace/paren balance on every touched file, and
four new engine-free rule tests (all pass, `-Wall -Wextra -Werror`). Not committed.

Paths are under `QuietRiftEnigma/Source/QuietRiftEnigma/` unless they start with `QRSaveNet/`.

## New rule headers and tests

| Header (Public/) | Test (Tools/Tests/) | Rules |
|---|---|---|
| `QRWorldClock.h` | `world_clock.cpp` | clock from a start point + rate; when the server must resend |
| `QRTileRings.h` | `tile_rings.cpp` | union of rings, one-tile hysteresis, four-ring budget |
| `QRGuestRoster.h` | `guest_roster.cpp` | guest key, apply-once-per-visit, spawn ring offsets |
| `QRJoinAddress.h` | `join_address.cpp` | address / port / name checks, failure lines |

Run from `QuietRiftEnigma`: `c++ -std=c++20 Tools/Tests/<name>.cpp -o /tmp/t && /tmp/t`.

## What changed, per item

**M3 — shared clock.** `AQRGameState` replicates `FQRClockSync` (start point, rate, day length) and
advances it locally from the synced server time (`Private/QRGameState.cpp:76–115`, `Public/QRGameState.h`).
The GameMode pushes a new start point only on drift over 2.5 s — a load, a sleep skip, a cheat
(`QRGameMode.cpp` Tick after `WorldTimeSeconds += SimDelta`, and `PublishSessionToClients`, `:1307`).
Readers moved to the GameState: sky, fog, stars (`QRSkyManager.cpp:202–266, 593`), pause menu day line
(`QRPauseMenuWidget.cpp:56`). A client with no level-placed sky manager spawns its own
(`QRGameState.cpp:31`). The sky finds the clearing by iterator, not through the game mode.

**M1 — guest lands beside the host.** `WelcomeGuest` / `PlaceBesideHost` (`QRGameMode.cpp:1808, 1832`):
ring offset round the host (or the surface start if the host is dead or absent), ground-traced. Called
from `PostLogin`, and from `FinishWorldBuild` for guests who joined behind the loading screen.

**M2 — guest death.** `AQRCharacter::Client_ShowDeathScreen` / `Client_HideDeathScreen` /
`Multicast_SetDeathPose` (`QRCharacter.cpp:3217–3268`, `QRCharacter.h` after `Revive`). `HandlePlayerDied`
(`QRGameMode.cpp:1686`) calls the client RPC instead of building a widget on the server; `Revive`
undoes it. The host goes through the same path (a client RPC on a locally owned pawn runs locally).

**M4 — gatherables round every player.** `AQRResourceStreamer` builds the union of rings round all
player pawns (`QRResourceStreamer.cpp:262–298, 335, 369`); forage nodes live while any player is near
(`QRResourceForest.cpp:32`).

**M5 — matching dressing.** The server publishes seed / size / cell / version on the GameState
(`PublishSessionToClients`); clients regenerate the same biome grid (`QRGameState.cpp:124`). The level
seed actor no longer generates on clients (`QRWorldGenSeedActor.cpp:25`). The dressing streamer serves
every player on the server, the local player on a client, waits for the server's seed on a client, and
now has the one-tile hysteresis (`QRDressingStreamer.cpp:95–140, 181`).

**m1** — a dead host (or guest) is saved as the pending revive would leave them
(`CaptureDeadAsRevived`, `QRGameMode.cpp:1746`; the `bIsDead` refusal in `BuildSaveData` is gone).
**m2** — every save writes `<slot>_bak` first, then the slot; load falls back to the backup when the
slot is missing or unreadable; the menu's Continue counts the backup
(`QRSaveNet/Private/QRSaveGameSystem.cpp:5–26`, `LoadGame`, `OnLoadFromSlotComplete`).
**m3** — a guest leaving triggers the async save; blocking only for the host or engine exit (`QRGameMode.cpp:478`).
**m4** — every new guest gets the starter kit (`GiveStarterKit`, `:439`).
**m5** — `QR_Load` clears non-directive active missions before restoring (`:736`).
**m7** — the dressing streamer async-preloads every palette mesh and class (`QRDressingStreamer.cpp:36`).

**Guest saves (save v16).** `FQRGuestSaveData` + `FQRGameSaveData::GuestPlayers`
(`QRSaveNet/Public/QRSaveTypes.h:380, 552`); v15→v16 migration clears the list (old saves had no guests).
Record = key, vitals + injuries, position, full inventory (armour, hand, offhand, loaded rounds ride in
it as for the host), hotbar ids / GUIDs / active slot. Captured at every save for connected guests and
when a guest's pawn is destroyed on leaving (`HandleGuestPawnEndPlay`, `QRGameMode.cpp:1883` — at
`Logout` the pawn is already gone). Applied once per visit in `WelcomeGuest`. The host's own record is unchanged.
`RestoreHotbar` now forwards to `RestoreHotbarFrom`, shared with guests.

**Host / join from the menu.** `QRMainMenuWidget`: "Host co-op: ON/OFF" switch (adds `?listen` to New
Survival, New Creative and Continue; remembered) and "Join game" (address + name fields, remembered;
Connect, Cancel; Enter connects; focus moves for keyboard and gamepad). `UQRLoadingScreenSubsystem::
JoinSession / CancelJoin / ConsumeSessionNotice` (`QRLoadingScreenSubsystem.cpp:406–490`): the menu
stays up while connecting so Cancel works; the loading screen appears when the host's map starts
loading and stays until the host's world build has finished (`AQRGameState::bWorldReady`) and the
guest has a pawn. A failed or refused join, and a host leaving mid-game, put a plain line on the
main menu (the engine returns a dropped client to the default map, which is the menu).

**No online service.** Direct IP only, UDP 7777. Steam / EOS would still need: an online subsystem
plugin and config, session create / find / join (a server list or invites), NAT traversal or relay,
and real account ids (the guest key already prefers one when present). Until then a guest is filed
under the name they type; two guests with the same name share a record.

**Comments corrected:** death flow in `QRGameMode.h`, `QRGameMode.cpp` (HandlePlayerDied, Logout),
`QRCharacter.cpp` (OnDied), `QRSkyManager.h`.

## Left out, and why

- **m6** (old-world wreck loot re-rolling): any fix re-rolls loot in existing pre-v3 saves once. Left as is.
- **Trees for a guest far from the host.** The clearing's forest is built round one viewer
  (`AQRCrashClearing::StepForest`, player 0). The server therefore has no tree instances near a distant
  guest to attach harvest nodes to. Flora, ore, sticks, pebbles and water do follow every player; tree
  chopping works for a guest only within the host's forest radius. Needs the clearing's tile set made
  multi-viewer on the server.
- **`QRMissionHUDWidget.cpp:295`** still reads the game mode for its clock (file is outside my area):
  on a guest that line gets no day/time. It should use `AQRGameState::GetDayNumber()/GetDayProgress()`.
- **VERA**: I found no clock read to move; not edited.
- **Weather on clients**: the sky now reads `AQRGameState::Weather`, but I did not check that the
  weather component's fields replicate.
- **Guest codex / research**: these are world-level and shared; nothing per guest.
- **Dedicated server**: saves still need a local host character.
- Status docs (CLAUDE.md priorities, GDD status §co-op rows) not updated — left for integration.

## Things I could not verify (engine behaviour)

- `UEngine::CancelPending(UWorld*)` is the call used to cancel a connection attempt.
- `CreateWidget` inside a Client RPC on the listen host's own pawn, and the multicast ragdoll on clients.
- The inventory and hotbar components replicate a server-side restore to the owning guest.
- `AActor::OnEndPlay` fires for the guest's pawn with reason Destroyed while its components are still intact.
- A client's `Generate()` of the biome grid on join is a one-off stall (behind the loading screen).

## PIE checks

**Solo (regression):**
1. Main menu → New Survival. World builds, you stand at the crash site, sun moves as before.
2. Pause → Save Game. In `Saved/SaveGames` there are now `QuickSave.sav` and `QuickSave_bak.sav`.
3. Quit to menu → Continue. Position, inventory, hotbar as saved.
4. Close the editor, delete `QuickSave.sav` (keep the `_bak`), reopen: Continue is enabled and loads.
5. `QRDamage 500` → death screen counts down, you revive at the start, screen goes away, input works.
6. Die again and press Alt+F4 / stop PIE during the countdown. Continue: you are alive at the start with your items.

**Two players in PIE:**
1. Editor Preferences → Play → Multiplayer Options: Number of Players 2, Net Mode "Play As Listen Server",
   untick "Run Under One Process" if the second window misbehaves. Open `L_DevTest`, Play.
   (This skips the menu: it tests the game, not Host/Join.)
2. Guest window: you stand a few metres from the host, not at the map origin.
3. Both windows: the sun is in the same place and moves in both. Pause menu day line matches.
4. Walk the guest about 1 km from the host: sticks, pebbles, plants and ore are still there to pick up.
5. Guest: `QRDamage 500`. The guest sees the death screen and countdown, cannot move, revives at the start. The host sees nothing on their screen.
6. Guest picks up items and binds one to the hotbar. Host: Pause → Save Game. Stop PIE. Play again
   (Continue path: start from the menu map with 2 players, or use standalone below). The guest has their items, hotbar and position back; a second join in the same run does not duplicate them.
7. New guest in a survival game: has a canteen.

**Host / Join from the menu (two standalone games):**
1. Right-click the `.uproject` → Launch Game, twice (or two packaged copies).
2. Game A: main menu → click "Host co-op" so it reads ON → New Survival (or Continue).
3. Game B: Join game → address `127.0.0.1`, a name → Connect. Loading screen, then you stand beside the host.
4. Game B: Join with a wrong address (`10.255.255.1`): "Connecting…" with Cancel; Cancel returns the menu to normal. Left alone it ends with a "Could not reach the host" line.
5. Game B: type `abc?x`: refused at once with a line under the buttons.
6. While B is in the game, quit A: B returns to the main menu with "Lost the connection to the host…".
7. Game B joins again with the same name: character as it was when the host last saved or B last left.
