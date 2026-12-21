# 01 — Session spine and world build (Fable read-only audit, 2026-12-21)

Scope: main menu → world build / loading screen → play → save / load → death → quit → rejoin,
and what a co-op guest sees. Read only; nothing was compiled or run. Paths are under
`QuietRiftEnigma/Source/QuietRiftEnigma/` unless they start with `QRSaveNet/`.

**Result: 0 critical, 5 major, 7 minor.** All five majors are co-op guest problems. The solo
path (menu → build → play → save → continue → quit) held up under reading; see "Checked and fine".

Co-op can only be started from the console today (`open <ip>` / `?listen`; the status doc lists
the lobby UI as missing), so the majors bite the first time co-op is tested, not in a solo playtest.

Not read in this pass (no claims made about them): `SQRMoviePlayerLoadingScreen.cpp`,
`QRCollisionCheck.cpp`, `QRWreckAssembly.cpp` body, `QRWildlandDressing.h`, `QRClearingLayout.h`,
the clearing's Dress* functions (`QRCrashClearing.cpp` 288–512, 984–1117), `QRGameMode.cpp` 2330–2500.

---

## Major

### M1. A co-op guest spawns at the level PlayerStart, not at the crash site
- **Where:** no `ChoosePlayerStart` / `FindPlayerStart` / `RestartPlayer` override exists in the
  module (grep: only the respawn code at `Private/QRGameMode.cpp:1638` mentions `FindPlayerStart`).
  The two functions that move a pawn to the surface start act on the host only:
  `PlacePlayerAtSurfaceStart` (`QRGameMode.cpp:2004`) and `PlaceHostAtPlaySpot`
  (`QRGameModeWorldBuild.cpp:306`, via `GetHostCharacter`, `:290`). `PostLogin`
  (`QRGameMode.cpp:1548–1582`) does not place the new pawn.
- **What happens:** the guest's pawn is created by `Super::PostLogin` at the level's PlayerStart.
  The code's own comment (`QRGameMode.cpp:1643–1644`) says the PlayerStart "stays where the level
  put it -- the origin, the DEEPEST zone", while the host stands at `SurfaceStartLocation`. The
  guest starts far from the host and the starter village, possibly under or inside the procedural
  clearing terrain, and (see M4) with no gatherables around them.
- **Certainty:** certain that the guest uses the PlayerStart. How bad the spot is depends on the map.
- **Fix:** at the end of `PostLogin`, when `!bWorldBuildActive && bHasSurfaceStart` and the new
  controller is not the host, ground-trace near `SurfaceStartLocation` (offset a few metres) and
  `SetActorLocation` the new pawn there. Also do it in `FinishWorldBuild` for guests who joined mid-build.

### M2. A guest who dies gets no death screen, no ragdoll and keeps control; the server drops their collision
- **Where:** `Private/QRCharacter.cpp:3150–3172` (`OnDied_Implementation`),
  `Private/QRGameMode.cpp:1584–1603` (`HandlePlayerDied`), `QRSurvival/Private/QRSurvivalComponent.cpp:392–395`.
- **What happens:** `TriggerDeath` runs on the server and broadcasts `OnDeath` there only; `bIsDead`
  replicates but has no OnRep. So for a guest, everything in `OnDied` runs on the host machine:
  `PC->DisableInput` on the server-side controller (the guest's local input is untouched), mesh
  physics on the server copy, capsule `NoCollision` on the server. `HandlePlayerDied` then calls
  `CreateWidget<UQRDeathScreenWidget>(PC, …)` with the guest's (non-local) controller. The comment
  at 1590–1594 says this "routes" to the remote client; widgets do not replicate, and the engine
  refuses to create a widget for a non-local player controller. The guest sees nothing, keeps
  walking client-side while the server-side capsule has no collision, then is teleported to the
  start 3.5 s later with full vitals.
- **Certainty:** certain that no client-side code path exists. The `CreateWidget` refusal is engine
  behaviour I could not run (if it did not refuse, the widget would appear on the host's screen instead).
- **Fix:** add `UFUNCTION(Client, Reliable) Client_ShowDeathScreen(float Delay)` and
  `Client_HideDeathScreen()` on `AQRCharacter` (create/remove the widget and disable/enable input
  locally); call them from `HandlePlayerDied` and `Revive`. Do the ragdoll in a NetMulticast or an
  `OnRep` for `bIsDead`.

### M3. The guest's sun never moves (already logged, still open)
- **Where:** `Private/QRSkyManager.cpp:246–247` and `:576` — `GetAuthGameMode<AQRGameMode>()`, then
  `if (!GM) return;`.
- **What happens:** the day clock lives only on the GameMode, which does not exist on clients. The
  guest's sun, fog and starfield stay at the level default while the host's cycle; "night" (wildlife
  aggression, NPC sleep) runs on the server in what the guest sees as daylight, or the reverse.
- **Certainty:** certain. `GDD_IMPLEMENTATION_STATUS.md:320` already lists it; it is not fixed.
- **Fix:** replicate the clock on `AQRGameState` (e.g. `float DayProgress`, `int32 DayNumber`, set
  by the GameMode at its 1 Hz tick) and have the sky manager read the GameState on every machine.

### M4. Gatherables, ore, sticks, pebbles, water pools and harvestable trees exist only around the host (already logged, still open)
- **Where:** `Private/QRResourceStreamer.cpp:263` (`UGameplayStatics::GetPlayerPawn(this, 0)`), ring
  refresh at 287–292, forest-node refresh at 281–286.
- **What happens:** the streamer is server-only and keeps a 5×5 ring of 250 m tiles around player 0.
  A guest more than ~500 m from the host stands in a forest that draws (the clearing's trees are
  local, collision-free visuals) but has nothing to gather or chop, and nodes they are using are
  destroyed when the host walks away.
- **Certainty:** certain. `GDD_IMPLEMENTATION_STATUS.md:329` notes it; still open.
- **Fix:** build the wanted tile set as the union of rings around every player pawn
  (`GetPlayerControllerIterator`), and do the same for `RefreshForestNodes`.

### M5. With dressing streaming enabled, host and guest build different rocks and trees, and those have collision
- **Where:** `Private/QRDressingStreamer.cpp:38` (seed only taken from a generated subsystem), `:59`
  (player 0), `:204` (tile seed uses `WorldSeed`); `Private/QRProceduralScatterActor.cpp:305`
  (`QueryAndPhysics`); `Private/QRWorldGenSeedActor.cpp:18–41`.
- **What happens:** the session seed is rolled on the server (`RollNewGameSeed`) or read from the
  save and is not replicated (`AQRGameState` replicates only `bCreativeMode`,
  `Private/QRGameState.cpp:30`). On a client the level's seed actor sees no GameMode and runs a
  full one-shot `Generate()` with the level-authored seed (a hitch on join), so the guest's biome
  grid and scatter tiles differ from the server's. The server only has tiles around the host.
  Scatter instances block pawns, so the guest collides with rocks the server does not have and
  walks through ones it does: rubber-banding.
- **Certainty:** certain from code that the seed does not reach clients. Only applies to levels
  where `qr_world_dressing.enable_streaming()` was run.
- **Fix:** replicate `WorldSeed`, map size, cell size and worldgen version on `AQRGameState`;
  clients generate from those (OnRep) instead of the seed actor's defaults; make the server stream
  tiles around every player (as M4), or turn scatter collision off.

---

## Minor

### m1. Quitting while the death screen is up saves nothing
- **Where:** `Private/QRGameMode.cpp:1339–1340` — `BuildSaveData` refuses when the host
  `Survival->bIsDead`.
- **What happens:** Alt-F4, Quit to Desktop/Menu, or a guest leaving during the 3.5 s between death
  and revive skips every shutdown save. Progress since the last autosave (up to 5 minutes) is lost.
- **Certainty:** certain.
- **Fix:** on shutdown paths, save anyway with the player captured as alive at `SurfaceStartLocation`
  with revive vitals (what `Revive` would have produced).

### m2. The only save is overwritten in place, with no backup
- **Where:** `QRSaveNet/Private/QRSaveGameSystem.cpp:177–180` (`SaveDataToSlot`) and `:198` (`SaveGameToSlot`).
- **What happens:** if the process is killed or power is lost during the write, the single
  "QuickSave" file is left truncated. The next Continue fails the read, the session goes Protected
  (warning shown, saving off) on a fresh world, and the old game is gone.
- **Certainty:** depends on engine behaviour — the stock PC save system writes straight to the final
  file as far as I know; I could not check 5.7's source here. Small window, but it opens every
  5 minutes and on every quit.
- **Fix:** before each write, copy the current slot to `QuickSave_bak` (or write to a second slot
  and swap), and have the load fall back to the backup when the main read fails.

### m3. Every guest disconnect runs a blocking disk save on the host's game thread
- **Where:** `Private/QRGameMode.cpp:475–480` (`Logout` → `QuickSaveBlocking`).
- **What happens:** the host's game freezes for the length of a full capture + write whenever a
  guest leaves or drops. The comment says this protects the guest's progress, but the save holds
  only the host's character (see doc notes below).
- **Certainty:** certain; the size of the hitch depends on world size.
- **Fix:** use the async `QuickSave()` in `Logout` unless the engine is exiting
  (`IsEngineExitRequested()`) or the leaving controller is the host.

### m4. Guests never get the starter canteen
- **Where:** `Private/QRGameMode.cpp:432–433` — `bStarterKitPending` is cleared by the first pawn (the host).
- **What happens:** in a New Survival co-op game the guest starts with no canteen and no way to carry water.
- **Certainty:** certain.
- **Fix:** grant per player (a set of controllers already given the kit) instead of one flag.

### m5. `QR_Load` in a running game leaves live state behind (console only)
- **Where:** `Private/QRGameMode.cpp:1540–1546`, `:716–738`; `Private/QRMissionDirector.cpp:74`;
  `Private/QRCodexSubsystem.cpp:113–126`.
- **What happens:** missions that are already active keep their current progress
  (`StartMissionById` returns false when active, so the saved progress is never written); missions
  started after the save stay active; codex entries found after the save stay (import merges).
  Reached only through the `QR_Load` console command — no menu calls `QuickLoad`.
- **Certainty:** certain.
- **Fix:** clear `MissionDirector->ActiveMissions` (and codex entries) before applying when the load is a QuickLoad.

### m6. Wreck loot on old worlds (worldgen version < 3) re-rolls each run
- **Where:** `Private/QRWorldGenSpawner.cpp:600–602` — for versions below 3 the loot seed uses
  `GetTypeHash(FName)`.
- **What happens:** an `FName` hash follows the name table, which is not the same from run to run,
  so unlooted wrecks in a pre-v3 save can hold different loot after each load. v3 worlds use the string hash and are stable.
- **Certainty:** depends on engine behaviour (FName hashing); legacy saves only.
- **Fix:** none needed unless old saves matter; otherwise use the string hash for all versions (changes old loot once).

### m7. Streamed scatter tiles load meshes and classes synchronously during play
- **Where:** `Private/QRProceduralScatterActor.cpp:293` and `:328` (`LoadSynchronous` per palette entry).
- **What happens:** the first time a biome's mesh or actor class appears while walking, the game
  thread blocks on the load: a visible hitch at biome borders. Only with dressing streaming enabled.
- **Certainty:** certain that the load is synchronous; hitch length depends on the asset.
- **Fix:** async-preload every palette entry of the active biome profiles in the world build's
  Flora stage (same pattern as `BeginFaunaClassPreload`).

Also noted, not counted: the loading screen gives up 300 s after the click
(`QRLoadingScreenSubsystem.h:138`), the world build 240 s after BeginPlay (`QRGameMode.h:248`). If
the map load itself takes over 60 s, the screen can lift while the pawn is still held; it frees
itself when the build ends. Timing-dependent, not traced to a real case.

---

## Exists but can never be reached / does nothing

- `UQRSaveGameSystem::GetAllSaveSlots` (`QRSaveGameSystem.cpp:229`) — no callers.
- `UQRSaveGameSystem::DeleteSave` (`:216`) — no callers since New Game stopped deleting the slot.
- `AQRGameMode::GetStartingNPCCount` (`QRGameMode.cpp:1244`) and `MaxPlayers` — no callers; the
  starter village size does not use it.
- `AQRWorldGenSpawner::SpawnPOIsOnly / SpawnFaunaOnly / SpawnCavesOnly` (`:469–471`) — no C++
  callers (editor buttons at most).
- `AQRGameMode::QuickLoad` — only the `QR_Load` console command.
- Co-op itself: no host/join UI; reachable only by console.

## Doc and comment claims the code contradicts

- `GDD_IMPLEMENTATION_STATUS.md:148` and `Public/QRGameMode.h:349`: death flow ends in
  `RestartPlayer`. The code revives the same pawn in place (`QRGameMode.cpp:1627–1649`).
- `GDD_IMPLEMENTATION_STATUS.md:22`: starting NPC count by player count marked ✅; the function is never called.
- `GDD_IMPLEMENTATION_STATUS.md:272` / `SYSTEM_COHESION_AUDIT.md:166`: death screen "shipped, Local
  PC" — true for the host only (M2).
- `QRGameMode.cpp:1590–1594` comment: the death widget reaches remote clients "via the standard
  owning-PC replication" — there is no such mechanism.
- `QRGameMode.cpp:472–474` comment: saving on Logout keeps a leaving player's progress — the save
  holds only the host's character, so a guest rejoins with nothing (the status doc does mark co-op save as partial).
- `QRCharacter.cpp:3162–3164` comment: clients "receive the new pawn" on respawn — no new pawn is made.
- CLAUDE.md priority 13 says resource streaming is "always on"; true for the host only (M4).

## Checked and fine

- New Game keeps the old save until the first successful save; quitting mid-build leaves it intact.
- A failed, late or newer-version load puts the session in Protected: it never overwrites the slot, and the player is warned.
- Saves are refused during the world build and during travel; `QuickLoad` is refused in the same states.
- Save snapshot is applied to exactly one pawn, once (`SessionSave.AppliedToPlayer`); a guest's pawn cannot receive the host's save.
- Migration chain v1 → v15 is monotonic; every v15 field in `FQRGameSaveData` has a capture and an apply.
- Looted registry is imported before POIs spawn on both the staged and the direct path; wreck GUIDs come from a stable string hash.
- Ground items: wiped and restored once; nothing in the boot path spawns `AQRWorldItem` after the restore (no duplication on load).
- Build pieces and NPCs are destroyed before restore; colony infrastructure and starter workbench are guarded by saved flags.
- Chunk deltas are applied after the clock is restored.
- Quit to Menu: one blocking save, then travel; the second save in Logout/EndPlay is skipped because the pawn is already gone.
- Every world-build stage has a timeout and the 240 s watchdog flushes the rest; `DressNextLayer`, `BuildNextSector`, `StepForest`, fauna plan and cave loops all terminate.
- `EndPlay` clears the build, autosave, mission and boot timers; the spawner cancels its fauna timer; the respawn lambda uses weak pointers and a world timer.
- Fauna plan resumes the same RNG sequence across frames; X/Y draws are separate statements; no `FMath::Rand` in worldgen (only the loading tip and a decorative yaw at `QRGameMode.cpp:2156`).
- Forest/clearing terrain is a pure function of replicated `LayoutSeed` / pads / grove map; forest visuals have no collision; HISM instances are never removed one by one.
- `bSpawnOnBeginPlay` is off, so clients do not run `SpawnAll`.
- Menu URL options (`Mode=…?QRStart=…`) parse correctly in `InitGame`; PIE straight into a level starts creative with a fresh world.
- Settings write to GameUserSettings.ini and are re-read at character BeginPlay.
- `FQRBootScope` / `FQRBootStage` are not used in per-tick paths in this slice.
