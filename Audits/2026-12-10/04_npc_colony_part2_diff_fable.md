# Slice 4 Part 2: diff sign-off (Fable)

**Diff:** `04_part2_diff.patch` (commit `e77175f0`). Static read only; nothing compiled.
Paths relative to `QuietRiftEnigma/Source/QuietRiftEnigma/` unless a module is named.

**Verdict: 1 BLOCKER, then sign-off.** Every Part 2 row and the deferred N4 are implemented and match
the user's design. Save v6, the load paths and the raid accounting are clean. The one blocker is a
compile error in the Concordat garrison spawn.

## BLOCKERS

### B1. The garrison lookup iterates a weak-pointer array as raw pointers
`Private/QRWorldGenSpawner.cpp:449-451`

- **What happens.** `SpawnedActors` is `TArray<TWeakObjectPtr<AActor>>` (`Public/QRWorldGenSpawner.h:143`).
  `for (AActor* A : SpawnedActors)` needs an implicit `TWeakObjectPtr<AActor>` to `AActor*` conversion,
  which does not exist. The game module does not compile. The file's other two loops over this array
  (`:84`, `:255`) use `TWeakObjectPtr<AActor>&`.
- **Fix:**
  ```cpp
  for (const TWeakObjectPtr<AActor>& Weak : SpawnedActors)
  {
      if (AQRVanguardColony* V = Cast<AQRVanguardColony>(Weak.Get())) { Capital = V; break; }
  }
  ```

## NOTES

- **N1. At default morale one colonist in eight fights.** `Private/QRCivilianReactionComponent.cpp:74`, `:400-435`
  - Colony morale starts at 50 and the fight line is 65. Only a guard can get there (+20), and only with
    a temperament of -5 or better.
  - With the starter names (my re-computation of `FCrc::StrCrc32`, not run in-engine): Goran 70 fights,
    Bram 63 hides, everyone else is 46–57 and hides.
  - This matches "good = hide", but the first raid is one militia rifle. If more should fight at the
    start, raise the guard bonus to 25 or start colony morale at 60.
- **N2. Morale only goes down.** `QRColonyAI/Private/QRColonyStateComponent.cpp:109`, `Private/QRGameMode.cpp:1662`
  - Each colonist death is -15 to every record and a hungry day is up to -10. The only gain is +5 from a
    Morale-type mission reward.
  - Two deaths put the whole village under 35, so everyone flees from then on.
  - Add a slow drift back toward 50 in `UQRColonyStateComponent::AdvanceGameHours` (1–2 points per game day).
- **N3. Per-frame colony scans.** `Private/QRGameMode.cpp:789`
  - The header says "1 Hz from Tick", but `TickColonyLeader` runs every frame: three colonist iterations
    and a depot walk.
  - `TryDecideRaid` also runs per camp per frame. Once a camp passes its gates but waits on conditions,
    `AreConditionsFavorable` calls `GetColonyAnchor` every frame.
  - Cheap at 8 colonists. Put the food check and `TryDecideRaid` on a one-second accumulator.
- **N4. A raid on the march is cancelled by a save and load.** `Private/QRCampSimComponent.cpp:231`, `:247`
  - The soldiers return correctly, but `HoursSinceLastRaid` was zeroed at launch, so the camp also pays a
    full cooldown for a raid that never arrived.
  - A march lasts 50–200 real seconds, so quitting during one is plausible. Either save `MarchingRaids`
    or restore `HoursSinceLastRaid` to the cooldown when a march is dropped.
- **N5. Raiders have nothing to do at an empty depot.** `Private/QRRaidPartyAI.cpp:132`
  - They march to the depot, and with nobody within perception (15 m base) they turn round at once. They
    take no food and damage nothing.
  - Villagers that hid or fled are 75 m or more away, so a raid on a low-morale colony is a walk in and
    out. Works as agreed; a depot loot step would make raids cost something.
- **N6. Two hauler paths still strand cargo in the pack.** `Private/QRHaulerComponent.cpp:67`, `:257-260`
  - `ReturnCargo` with no depot left returns early, then `AbortRun` zeroes `CarriedQuantity`. The comment
    says the cargo "rides the next return", but nothing tracks it any more.
  - `TickDeliver` with a station that vanished on the arrival frame calls `SetState(Idle)`, not `AbortRun`.
  - The hauler pack is also not saved, so cargo carried at save time is lost on load.
  - Not reachable today: no station has a recipe queue, so haulers never leave Idle.
- **N7. A designer-placed Concordat is no longer found without the world bootstrap.** `Private/QRGameMode.cpp:1812`
  - `RefreshConcordat` is only called from `EnsureWorldBootstrapped`. With `bAutoBootstrapWorld=false`
    and a Concordat placed in the level, `VanguardConcordat` stays null; the old BeginPlay lookup found it.
  - Fix: also call `RefreshConcordat()` in `BeginPlay`.
- **N8. Garrison placement.** `Private/QRWorldGenSpawner.cpp:455`
  - The garrison sits 60 m from the capital's origin. If the capital mesh is wider than that, the camp
    is inside it. Check in the editor.
  - Its sim values are written after `SpawnAt`, so after BeginPlay. That is safe today (the sim has no
    BeginPlay), but will break if one is added.
- **N9. Rack reach.** `Private/QRCivilianReactionComponent.cpp:154`
  - The rack mesh blocks movement and the grab radius is 220 cm from its origin. If `SM_ST_ARMORY_BENCH`
    is deeper than about 2 m on any side, fighters hit it first, read Blocked for 4 s and hide.
  - Check in PIE. If it happens, set the grab radius from the mesh bounds plus 100 cm.
- **N10. Build-piece details.**
  - Starter and built depots, plots and racks have no `MaterialCost` in the seeded rows, so they are free
    to build. Costs are a hand edit after the reseed.
  - The reseed rebuilds the whole `DT_BuildCatalog` (three new ids), which resets hand-edited costs. The
    script warns.
  - The "Colony Stores" display name is set only on the fresh spawn; a restored depot has the class default.
  - The starter pieces are placed with a WorldStatic trace from above, so one can land on a rock or tree
    from the dressing pass.
- **N11. Docs.**
  - `GDD_IMPLEMENTATION_STATUS.md:208` says raids are "not weather-aware", but `AreConditionsFavorable`
    counts an active weather event.
  - `GDD_IMPLEMENTATION_STATUS.md:439` still says "Fight mode no-op flagged separately".
  - `CLAUDE.md:201` lists "raid AI" under `QRCombatThreat`; `UQRRaidPartyAI` is in the game module.

## LOGGED

- **Deleted `AQRRaidScheduler` class.** No C++ reference remains. A Blueprint child of it or of
  `IssueRaid` / `IssueDirectRaid` would fail to load; the assets are LFS pointers, so this cannot be checked here.
- **Raid staging with the player far away.** The party spawns 300 m from the colony whether or not that
  terrain has collision loaded. `GroundAt` then falls back to the target's height.
- **Raid alert wording.** The launch warning fires for any raid aimed within 500 m of the anchor; the
  arrival alert always says "the colony", including for inter-camp raids if a designer turns them on.
- **A fighter that gets hurt keeps fighting.** The flee-on-low-health check runs once, at the trigger.
- **Depot scope.** `GetColonyAnchor`, the food count and the rations use every `AQRDepotActor` in the
  world. Nothing else spawns depots today.
- **`UQRDepotComponent::DepositItem`** copies the item with `DuplicateObject`, so the stored part shares
  any per-instance id with the caller's leftover. The component is dormant.
- **Quest re-issue.** While food stays short, the leader force-resolves after 168 h and escalates again,
  so the FetchItem directive repeats about weekly. With no `MissionTemplateTable` it issues nothing.
- **Co-op.** Kit counts, toasts, the tick-interval switch and the registry are server-side or local only.

## Checked and clean

- **S4-P4.** `bAllowInterCampRaids=false`; the anchor order is depot, colonist centroid, build piece,
  start; the march timer runs in the sim; the target is re-resolved at arrival; the party spawns at the
  staging point and retreats to it. `OnRaidArrived` is bound in the camp's `BeginPlay`, so raids do spawn.
- **S4-P5.** 1 Hz `TActorIterator<AQRNPCActor>` scan for a live raider; `LastThreatLocation` refreshes on
  each check; raiders skip the reaction.
- **S4-P6.** Morale picks flee, hide or fight; a fighter runs to the rack, takes a kit, then engages; no
  rack or no kit falls back to Hide; the kit returns on stand-down, death and despawn. Per-colonist
  morale comes from the registry record, seeded from colony morale.
- **S4-G1 + P13 + P14.** Depot, six plots and rack spawn before the colonists and are tagged build
  pieces. One depot model. The hauler returns cargo on abort (bar N6). The depot clamp stores a new instance.
- **S4-G2 + G3 + P12.** `ColonyLeader` on the GameState with a runtime fallback; one food blocker and the
  game-hour delta; `BindColonyLeader`; registry fed on BeginPlay, death and despawn; leader and
  instability clocks in game hours.
- **S4-G4 + P15.** The garrison camp `Camp_Concordat` is spawned after the POI loop, so `Camp_NNN` ids do
  not shift. The scheduler is deleted with no dangling include. `QRForceRaid` drives the nearest camp sim.
  The Concordat lookup runs after worldgen (bar N7).
- **N4 from Part 1.** The hauler gives up after `BlockedGiveUpSeconds` and on a raid reaction.
- **Save v6.**
  - New fields default cleanly; the v5 to v6 step is a no-op by design.
  - v6 load: `RestoreFromSave` tears down every tagged piece and respawns from the save. Depot contents
    and crops come back through `ApplyPieceState`. Nothing is seeded a second time.
  - v5 load: the infrastructure is added once, colonists re-aim, and the next save carries the flag.
  - Mid-session load: the registry is cleared by the colonists' `EndPlay`, and marches are reset.
  - Leader state round-trips through the Capture/Apply pair in `FQRSaveSnapshot`.
- **Food loop.** 12 tubers cover three days for eight colonists; six plots at 4 per 72 h give 8 a day
  against 4 eaten. `FOD_LATTICE_TUBER` is a Food row in `DT_Items_Master.csv`. Farmers reach the plots
  and the depot within their claim range.
- **Compile read** (apart from B1). Module dependencies (`QRSaveNet` to `QRColonyAI`, game module to
  `QRUI`), includes, UHT specifiers, `TObjectPtr` and `TWeakObjectPtr` use, const-correctness, the HUD
  canvas calls, the collision query signatures and local-variable shadowing all read correctly.
- **Python seeder.** Syntax compiles; the CSV header and the three gameplay rows line up with
  `FQRBuildPieceRow`. The three mesh assets exist on disk.

---

## Opus: applied

| Item | Action |
|---|---|
| **B1** | Fixed: the garrison lookup iterates `const TWeakObjectPtr<AActor>&` and casts `.Get()`. |
| N1 | Guard morale bonus 20 → 25 (`QRCivilianReactionComponent.cpp`, header comment). Both starter guards now clear the fight line at colony morale 50. |
| N2 | `UQRColonyStateComponent::AdvanceGameHours` drifts every living record toward `RestingMorale` (50) at `MoraleRecoveryPerDay` (2/day), then recalculates. Both values are EditAnywhere. |
| N3 | Camp sims and `TickColonyLeader` run on a 1 Hz accumulator in `AQRGameMode::Tick` (`SlowSimHours` / `SlowSimSeconds`). A time-skip flushes immediately. |
| N4 | `CaptureStateForSave` stores `HoursSinceLastRaid ≥ RaidCooldownHours` while a march is in flight, so the cancelled raid costs no cooldown. |
| N7 | `BeginPlay` calls `RefreshConcordat()` (designer-placed Concordat); the post-bootstrap call stays. |
| N11 | Fixed `GDD_IMPLEMENTATION_STATUS.md` (raid weather row, civilian reaction row, and the stale hauler row too) and the `CLAUDE.md` module line. |
| N5, N6, N10 | Logged, not changed. Depot looting by raiders is a feature, not a fix. Hauler stranding is unreachable while haulers never leave Idle. Build costs are a data edit. |
| N8, N9 | Added to the PIE checklist: garrison clearance from the capital mesh; fighters reaching the rack. |

Balance check passed on every touched file. Nothing compiled.
