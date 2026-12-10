# Slice 3: Wildlife & Flora (Opus pass)

**Reviewer:** Opus (first pass)
**Date:** 2026-12-10

**Scope read:**
- QRWildlifeBase.cpp, entire file
- QRWildlifeAIController.cpp: Think, the FSM, scans, TryAttack
- Species `OnThreatDetected` overrides: AshbackBoar, RidgebackGrazer,
  HookjawStalker, ColonyDog, ShellmawAmbusher
- QRHarvestableBase.cpp
- Flora class headers
- QRWorldGenSpawner::SpawnFauna, the population part only
- QRCharacter::DoInteract dispatch
- QRWeaponComponent damage application (verified point damage reaches the
  crit zones)

Paths are relative to `QuietRiftEnigma/Source/QuietRiftEnigma/`.

Already fixed earlier this session and pushed: the AlertHerd ↔
OnThreatDetected stack overflow (99081833).

---

## Part A: Defects

### S3-P1 [high] Species-specific threat reactions almost never run, and pack alerts tell mates to hunt nothing
- **Where:**
  - `Private/QRWildlifeAIController.cpp:302-632` (Think). The controller
    never calls `WildlifePawn->OnThreatDetected()`. The only caller is
    `AQRWildlifeBase::AlertHerd` (`Private/QRWildlifeBase.cpp:549`), and
    only for *other* herd-mates.
  - `AlertHerd` itself is only reached from the prey Alert→Flee edge
    (`AIController.cpp:454-457`) and from species overrides.
- **Consequences:**
  1. The detecting animal never runs its own species reaction. All 14
     `OnThreatDetected_Implementation` overrides only ever run on
     herd-mates. Non-herd animals (`HerdGroupId == 0`) never run them at
     all. For example:
     - the Boar "charge above 50% HP" reaction
     - the Shellmaw emerge-and-snap
     - the Ironstag reaction
     - the SutureWisp reaction
  2. When they *do* run on a mate, the override only calls `SetAIState(...)`.
     The mate's controller has `CurrentTarget == nullptr`, so on the next
     think:
     - Stalking or Charging with no target → Wandering
       (`:521-524`, `:557-561`)
     - Fleeing with no target → blind wander-flee
     So the HookjawStalker pack alert recruits nobody, and herd-mate boars
     never charge.
- **Fix:**
  - Add `AQRWildlifeAIController::SetThreatTarget(AActor*)` (sets
    `CurrentTarget`, clears dwell).
  - Add `AQRWildlifeBase::NotifyThreat(AActor* Threat)` that:
    1. pushes the target into its controller, then
    2. calls `OnThreatDetected(Threat)`.
  - `AlertHerd` calls `Other->NotifyThreat` instead of
    `Other->OnThreatDetected`.
  - The controller calls `WildlifePawn->NotifyThreat(CurrentTarget)` once,
    on the Idle/Wandering → Alert/Stalking edge.
  - Remove the controller's own `AlertHerd` call at `:454-457`, because the
    species overrides that want a herd alert already make it. Herd species
    without an override (Glasshorn, etc.) keep a base default: the base
    `OnThreatDetected_Implementation` gets a default of `AlertHerd(Threat)`
    for Prey-role species.
- **Recursion:** the existing cooldown stamps still prevent the stack
  overflow. NotifyThreat → OnThreatDetected → AlertHerd → (mates are
  stamped before NotifyThreat) is a no-op on the return wave.
- **Size:** S.

### S3-P2 [medium] Shooting a healthy animal from out of its perception range gets no reaction
- **Where:** `Private/QRWildlifeBase.cpp:480-492` `TakeDamage_Wildlife`
  only changes state below 30% HP. It doesn't tell the controller who hit
  it.
- **Consequences:**
  - A grazer shot at 90% HP from 200 m keeps grazing.
  - A predator shot from range never retaliates.
- **Fix:** `TakeDamage_Wildlife` calls `NotifyThreat(DamageCauser)` from
  S3-P1, with a 1 s re-notify throttle. The species override then decides
  between charge and flee, and the controller has a real target to path
  to or away from.
- **Size:** XS on top of P1.

### S3-P3 [medium] Predators keep attacking dead players and NPCs
- **Where:** `Private/QRWildlifeAIController.cpp:315-333`. The
  dead-target drop only checks `AQRWildlifeBase::IsDead()`, even though
  its comment says "Works for wildlife prey and the player alike". A dead
  player or NPC (UQRSurvivalComponent `bIsDead`) stays `CurrentTarget`.
- **Consequences:**
  - The predator swings at the corpse.
  - It then sprints across the map after the revived player (respawn
    teleports, and the target is never cleared until 4× perception range).
- **Fix:** also drop the target when it has a `UQRSurvivalComponent` with
  `bIsDead`, or is pending kill. The QuietRiftEnigma module already sees
  QRSurvival.
- **Size:** XS.

### S3-P4 [medium] Every animal on the map runs full AI and builds navigation all the time, with no distance-based slowdown
- **Where:**
  - `Private/QRWildlifeBase.cpp:36-37`: every animal carries a
    `UNavigationInvokerComponent` (50/65 m radii).
  - `Private/QRWildlifeAIController.cpp:46-49`: think timer at 4 Hz.
  - `ScanForThreat`/`ScanForPrey` (`:120`, `:172`) iterate **all**
    wildlife on each think.
- **Scale:**
  - The bootstrap world is 8 km × 6 /km², about **384 animals** spread
    across the map.
  - So 384 live nav invokers generating tiles everywhere.
  - And about 384² × 4 ≈ 590k distance checks per second.
  - This lines up with the "freeze-storm" playtest logs.
- **Fix:** AI LOD. A cheap 1 Hz distance check per animal against the
  nearest player:
  - Beyond ~350 m: pause the think timer, unregister the nav invoker
    (`UNavigationSystemV1::UnregisterNavigationInvoker`), set
    `CharacterMovement` tick off, and hide FX.
  - Re-enable inside 300 m (hysteresis).
  - Scans also early-out by squared distance to the player bubble.
- **Size:** S.

### S3-P5 [low] Animal death drops float in mid-air
- **Where:** `Private/QRWildlifeBase.cpp:650-656`. Drops spawn at
  `GetActorLocation()` (capsule centre) +20 cm with no ground trace.
  `AQRWorldItem` has no physics.
- **Consequence:** loot floats at belly height. A 2 m animal's drops hang
  about 1.2 m up.
- **Fix:** ground-trace each drop location, the same way
  `QRHotbarComponent::DropActiveItem` does.
- **Size:** XS.

---

## Part B: Gaps

### S3-G1 [high] The player can't harvest plants, and no harvestable plant ever appears in the world
- **Evidence:**
  - `AQRHarvestableBase::Harvest()` (`Private/QRHarvestableBase.cpp:26`)
    has **zero callers**.
  - `AQRCharacter::DoInteract` (`Private/QRCharacter.cpp:998-1058`) handles
    dialogue, loot containers, world items and crash sites only.
  - None of the 17 `AQRFlora_*` classes is spawned by any C++ path or
    editor script. The scatter dressing uses Fab ISM instances, which are
    visual only.
- **Consequence:** in survival there is no way to gather wood, fibre,
  berries or resin. Raw materials only come from wildlife drops, wrecks and
  missions. The core gather → craft loop is missing its first step.
- **Proposal:**
  1. **Interact:** F on any `AQRHarvestableBase` calls
     `Harvest(ToolTag, Eff)`.
     - The tool tag comes from the held item. This needs a `ToolTag` on
       the item def, or an id-prefix map like `TOL_AXE` → `Tool.Axe`.
     - Yields go to the inventory, with overflow dropped as world items.
     - Show a HUD toast.
     - Depleted nodes hide their mesh until regrowth.
  2. **Population:** the worldgen spawner places harvestable flora per
     biome, deterministically per cell, within the streaming bubble. This
     touches slice 5. Alternatively, `AQRDressingStreamer` spawns a few
     real `AQRFlora_*` actors per tile alongside its ISM scatter, which is
     cheaper and already moves with the player.
  3. Harvested and regrowing state comes under the save: chunk deltas,
     still open as priority 13.
- **Size:** M–L.
- **Needs user call:** confirm flora should be the gather source, and
  whether trees need an axe.

### S3-G2 [medium] The colony dog doesn't follow or guard
- Already listed in CLAUDE.md priority 1, and still open.
- `AQRWildlife_ColonyDog::OnThreatDetected` just flees.
- **Proposal:**
  - Follow the player within 15 m when idle.
  - Attack wildlife or raiders that damage the player or colonists, using
    the S3-P1 NotifyThreat path.
- **Size:** S–M.

### S3-G3 [low] Herd routes and predator-pressure data aren't used yet
- CLAUDE.md priority 1 lists herd-route data driving and predator-pressure
  weighting as missing.
- Parked unless the user wants ecology depth now.

---

## Proposed implementation order
1. S3-P1 + S3-P2 (one change)
2. S3-P3
3. S3-P4
4. S3-P5
5. S3-G1 (after the user call; pairs with slice 5)
6. S3-G2
