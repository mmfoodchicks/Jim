# Slice 4: NPCs, Colony, Factions, Raids, Logistics (Opus pass)

**Reviewer:** Opus (first pass)
**Date:** 2026-12-10

**Scope read (all of each file):**
- `QRColonyAI/`: QRNPCRoleComponent, QRColonyStateComponent,
  QRLeaderComponent (+ Build.cs)
- `QRLogistics/`: QRDepotComponent, QRStationBase (+ Build.cs)
- `QRCombatThreat/`: QRFactionComponent, QRRaidScheduler,
  QRSatelliteOutpost, QRVanguardColony (+ Build.cs)
- `QuietRiftEnigma/`: QRCampSimComponent, QRCivilianReactionComponent,
  QRDepotActor, QRFactionCamp, QRFarmPlotActor, QRHaulerComponent,
  QRNPCActor, QRNPCBrainComponent, QRNPCColonist, QRNPCSurvivor,
  QRRaidPartyAI (cpp + Public headers)

**Followed outward only to confirm bugs (no findings filed against them):**
QRGameMode.cpp (BeginPlay order, Tick at 1 Hz, starter village, NPC
save-restore), QRWorldGenSpawner/Subsystem (camp + Concordat placement),
QRMissionDirector (leader binding, stockpile withdraw), QRCraftingComponent
(depot calls), QRBuildModeComponent (piece collision), QRSkyManager (day
convention), QRSurvivalComponent (ApplyHealing), QRGameState,
qr_assign_npc_appearance.py.

Paths are relative to `QuietRiftEnigma/Source/`.

**Limit:** `Content/` maps and BPs are LFS pointers in this checkout. A
hand-placed actor in a level (raid scheduler, depot, farm plot) can't be
ruled out. "Never spawned" below means no C++ path and no editor script
spawns it, and the procedural world places none.

**Verified OK (so the reviewer can skip them):**
- No module-direction violations. QRColonyAI, QRLogistics and
  QRCombatThreat include nothing from the game module. The raid scheduler
  reads `DayLengthRealSeconds` by reflection for that reason.
- Raids always end. A raider either dies (`AQRNPCActor::HandleDied`
  reports once, then the FSM tick is off) or reaches the target, retreats,
  and `Destroy()`s at home.
- Spawning raiders inside GameMode's `TActorIterator<AQRFactionCamp>` loop
  is safe. The iterator snapshots, and the spawned class isn't a camp.
- `UQRCivilianReactionComponent` adds and removes its camp bindings in a
  balanced way (BeginPlay/EndPlay). Camps exist before villagers on both
  the fresh-boot and the load path.

---

## Part A: Defects

### S4-P1 [high] Raiders spawn with no body, and so do save-restored colonists
- **Where:**
  - `QuietRiftEnigma/Private/QRFactionCamp.cpp:47` sets
    `RaiderClass = AQRNPCActor::StaticClass()`. Raiders spawn at `:82`
    with a plain `SpawnActor` and no mesh stamp.
  - `QuietRiftEnigma/Private/QRNPCActor.cpp:66-72`: a body loads only
    when `DefaultSkeletalMesh` is set. It is `None` on the C++ CDO
    (`Public/QRNPCActor.h:84`).
  - The only path that stamps a mesh is the starter village
    (`QuietRiftEnigma/Private/QRGameMode.cpp:1263-1311`). Its own comment
    says runtime colonists "spawn invisible" without the stamp.
  - The NPC save-restore (`QRGameMode.cpp:432`) also uses a plain
    `SpawnActor` with no stamp. Logged here because the root cause is in
    AQRNPCActor.
  - `qr_assign_npc_appearance.py` stamps the *native* CDOs of
    AQRNPCActor/AQRNPCColonist. That edit lives in memory only and is gone
    after an editor restart (and in standalone).
- **Consequences:**
  1. Unless the appearance script ran in this editor session, every raider
     is an invisible capsule. It still bleeds the player and villagers
     (`QRRaidPartyAI.cpp:191`). Its corpse is invisible too.
  2. After any save/load, the whole village is invisible.
  3. Brain anim slots (`IdleAnim`, `WalkAnim`, `AttackAnim`, `DeathAnim`)
     are empty on the CDO as well, so even stamped colonists slide in the
     reference pose.
  4. `AQRNPCSpawner` NPCs have the same problem unless a BP class is set.
- **Fix:**
  - Move the Mannequin fallback path list out of
    `SpawnStarterVillageAtStart` into `AQRNPCActor::BeginPlay`. When
    `MeshComp` has no mesh and `DefaultSkeletalMesh` is null, try the same
    four paths.
  - Do the same for the brain's Idle/Walk/Death anims (a short candidate
    list in `UQRNPCBrainComponent::BeginPlay`).
  - This one change fixes raiders, restored colonists and spawner NPCs.
- **Size:** S.

### S4-P2 [medium] Each returning raider counts as a separate successful raid
- **Where:**
  - `QuietRiftEnigma/Private/QRRaidPartyAI.cpp:203-224`: every raider
    that gets home calls `ReportRaidSuccessful(1, 0)` (`:217`). That
    includes raiders that met nobody (target reached → Retreat at `:142`)
    and wounded raiders that fled.
  - `QuietRiftEnigma/Private/QRCampSimComponent.cpp:91-102`: each call does
    `SuccessfulRaids++` (`:99`), hostility +0.05 (`:101`), and
    `HoursSinceLastRaid = 0` (`:98`).
- **Consequences:**
  1. The tier ladder jumps. A party of 3 that walks to an empty spot and
     back adds 3, so the camp is Competent (≥2) after one raid and
     Veteran (≥6) after two.
  2. Hostility rises +0.05 per returner, so a failed raid makes the camp
     more aggressive.
  3. Defeat cooldown is erased. A dead raider sets
     `HoursSinceLastRaid = -48` (`:82`); any later returner resets it to 0.
     The next raid comes after 36 h instead of 84 h.
- **Fix:**
  - Add `int32 RaidSerial` to `FQRRaidPlan`, stamped from a counter in the
    camp sim.
  - `UQRRaidPartyAI` carries the serial plus `bDealtDamage` (set at `:191`).
  - Replace the call at `:217` with `ReportRaiderReturned(Serial, bDealtDamage)`:
    - always `MilitaryStrength += 1`;
    - bump `SuccessfulRaids` and hostility only for the first returner of a
      serial that dealt damage;
    - never touch `HoursSinceLastRaid` (the launch already zeroed it).
- **Size:** S.

### S4-P3 [medium] Killing raiders never weakens a camp, and deployed raiders get recruited twice
- **Where:** `QuietRiftEnigma/Private/QRCampSimComponent.cpp`
  - `:53` spare civilians = `Population - MilitaryStrength`.
  - `:156` launch subtracts the party from `MilitaryStrength` only.
  - `:76-88` `ReportRaidDefeated` never lowers `Population`.
- **Consequences:**
  1. While a party is out, its members count as spare civilians. Example:
     Pop 10, Mil 6, party 3 → Mil 3, spare 7. The camp can recruit back up
     to Mil 10, then the 3 return and Mil is 13 with Pop 10.
  2. Dead raiders stay in `Population` forever. Wiping raids never shrinks
     a camp; it refills at resource rate.
- **Fix:** add `int32 DeployedMilitary` to `FQRCampState`.
  - Launch: `Mil -= Party; Deployed += Party`.
  - Spare = `Pop - Mil - Deployed`.
  - Raider death: `Deployed -= 1; Population = Max(0, Population - 1)`.
  - Raider return: `Deployed -= 1; Mil += 1`.
- **Size:** XS.

### S4-P4 [medium] Camps mostly raid each other (which does nothing), and player raids aim at a stale spot
- **Where:** `QuietRiftEnigma/Private/QRCampSimComponent.cpp:174-237`
  (`FindRaidTargetLocation`), called at `:162` after the party was
  subtracted at `:156`.
- **Geometry (8 km bootstrap map):**
  - Worldgen puts up to 8 camps in the Deep band, 0.6–1.6 km from the
    centre, ≥1 km apart (`QuietRiftEnigma/Private/QRWorldGenSubsystem.cpp:215-216`,
    `:349-364`).
  - The player starts in the Surface band, ≥2.8 km from the centre.
- **Why neighbours win the score (`:190-198`):**
  - Weakness uses the post-launch remainder. Example: Mil 6, party 3,
    remainder 3.
    - Player stand-in military is 5 → weakness `1 - 5/3` clamps to 0.
    - A neighbour with Mil 2 → 0.33 × 0.30 = 0.10.
  - Distance: neighbour at 1.5 km → 0.94 × 0.35 = 0.33. Player at 3.5 km →
    0.86 × 0.35 = 0.30.
  - The hostility term is the same for both. So the neighbour wins
    (0.43 vs 0.30), and usually wins on distance alone.
  - Camps are only skipped when the *raiding* camp's own hostility is
    below 0.55 (`:227`; the comment says "both"). Any camp with
    leadership ≥5 has a launch gate of 0.55 × scalar ≥ 0.55, so it always
    considers neighbours.
- **Consequences:**
  1. Inter-camp raid: raiders march to the other camp's actor. They only
     see the player and villagers (`QRRaidPartyAI.cpp:279-304`), and camps
     have no NPCs. So they arrive, find no one, walk home, and report
     success (feeding S4-P2). The target camp's sim is never touched.
  2. Player raid: `TargetLocation` is the pawn position at launch
     (`:202-208`). The march is 1.2–5+ km at 1.8–3.0 m/s, about 7–46 real
     minutes. The player has moved, so raiders reach an empty spot and go
     home. The colony is only hit if the player happened to stand in it at
     launch.
  3. `AreConditionsFavorable` counts "player >8 km from camp" as an
     undefended base (`:287-295`), but the raid then chases the player,
     not the base. On the 8 km map that branch almost never fires anyway.
- **Fix:**
  1. Gate camp-vs-camp targets behind `bAllowInterCampRaids = false` until
     inter-camp combat has an outcome.
  2. Target the colony anchor (centroid of `AQRNPCColonist`, or the
     GameMode start anchor). Or keep the player as target but re-read the
     pawn's location every few seconds while Marching.
- **Needs user call:** do raids attack the colony or chase the player?
- **Size:** S.

### S4-P5 [medium] Villagers react only at raid launch, and the reaction ends long before raiders arrive
- **Where:** `QuietRiftEnigma/Private/QRCivilianReactionComponent.cpp`
  - `:65-92` `HandleRaidLaunched` is the only entry. It fires at launch and
    only if the villager is within 50 m of the launch-time `TargetLocation`
    (`:71`).
  - Timeouts: Flee 30 s (`:126`), Hide 60 s (`:141`), Fight 20 s with no
    target (`:167`).
- **Consequences:**
  1. The march takes 7–46 min (S4-P4). Villagers hide for a minute, then
     go back to Normal.
  2. When raiders actually arrive, nothing re-triggers. Villagers keep
     wandering and working while raiders hit them.
  3. Villagers more than 50 m from the stale target never react, even if
     raiders walk right through them.
- **Fix:**
  - While `Mode == Normal`, check about once a second for a live raider
    (`UQRRaidPartyAI`, `State != Dead`) within `TriggerRadiusCm`.
  - If found, run the same Flee/Fight/Hide choice with that raider's
    location as the threat.
  - Keep the launch event as an early warning only.
- **Size:** S.

### S4-P6 [medium] No NPC can ever fight back, and morale never drives flight
- **Where:**
  - `QuietRiftEnigma/Private/QRCivilianReactionComponent.cpp:239-262`:
    `IsArmed` needs a `UQRInventoryComponent` on the owner.
  - `:265-274`: `GetMorale` needs a `UQRLeaderComponent`, else returns 50.
  - `AQRNPCActor` creates neither (`QuietRiftEnigma/Private/QRNPCActor.cpp:26-46`).
    `AQRNPCColonist` only adds a hauler component.
- **Consequences:**
  1. The Fight branch (`:82`, `:144-169`) is unreachable for every NPC
     that gets spawned. CLAUDE.md priority #9 lists Civilian Fight mode as
     closed.
  2. Guards hide like everyone else.
  3. Morale is a constant 50 (above the 35 flee threshold), so the
     morale-flee branch never fires. Only the injured-flee branch works.
- **Fix:**
  - Add a virtual `IsCombatant()` on `AQRNPCActor`. `AQRNPCColonist`
    returns true for Guard. `IsArmed()` checks it first.
  - Or give colonists a small `UQRInventoryComponent` with a starter
    weapon.
  - Morale: fall back to `UQRColonyStateComponent::ColonyMorale` on the
    GameState when there is no leader component.
- **Needs user call:** which roles fight, and do colonists carry weapons?
- **Size:** S.

### S4-P7 [medium] Raiders walk through walls and climb anything up to ~3.9 m
- **Where:** `QuietRiftEnigma/Private/QRRaidPartyAI.cpp:232-266` (`MoveToward`)
  - `:260` `SetActorLocation(NewLoc)` with no sweep.
  - `:252-257` the ground trace starts 300 cm above the capsule centre on
    `ECC_Visibility`. Z snaps to whatever it hits first.
  - Build pieces are static meshes with the default block-all responses
    (`QuietRiftEnigma/Private/QRBuildModeComponent.cpp:397-404`), so a wall
    top counts as "ground".
  - The camp's 8 m `AreaSphere` blocks Visibility
    (`QuietRiftEnigma/Private/QRFactionCamp.cpp:21-24`). So does the
    depot's 1.5 m `InteractSphere` (`QuietRiftEnigma/Private/QRDepotActor.cpp:15-18`).
- **Consequences:**
  1. Player walls and gates don't stop raiders. A raider steps onto the
     wall top and drops down inside. Base defence does nothing.
  2. Raiders heading home climb an invisible 8 m dome over their own camp.
  3. Villagers, by contrast, do respect walls (the brain sweeps), so
     raiders can reach villagers that can't escape.
- **Fix:**
  - Sweep the capsule: `SetActorLocation(NewLoc, true)`.
  - Accept a ground hit only within a step height (~50 cm) of the current
    foot Z.
  - When blocked, side-step, or attack the blocking build piece.
  - Trace on `ECC_WorldStatic` (or a ground channel), not Visibility, so
    interact spheres are ignored.
- **Size:** S.

### S4-P8 [medium] Villager movement has no ground follow
- **Where:**
  - `QuietRiftEnigma/Private/QRNPCBrainComponent.cpp:272-273`: Z is locked
    and the move sweeps.
  - `QuietRiftEnigma/Private/QRCivilianReactionComponent.cpp:123`, `:139`:
    Z is locked and there is no sweep.
  - `QuietRiftEnigma/Private/QRHaulerComponent.cpp:202-203`: Z is locked
    and there is no sweep.
  - Raiders already got a ground-follow fix (`QRRaidPartyAI.cpp:244-258`).
    Villagers did not.
- **Consequences:**
  1. Village NPCs spawn at ground +95 cm with a 90 cm half-height, so any
     rise over ~5 cm blocks the sweep. `SetActorLocation` doesn't slide;
     the NPC stops.
  2. Work and Sleep targets are fixed, so a blocked NPC stands there for
     the whole period. Going downhill, NPCs hover.
  3. Flee (120 m) and Hide (96 m) move in a straight line at fixed Z with
     no sweep. Villagers pass through walls and end up inside hillsides or
     floating over valleys. The brain then sweeps from inside the terrain.
- **Fix:** one shared helper, for example a static
  `QRNPCMove::StepOnGround(AActor*, FVector Dir, float Dist)`:
  - sweep horizontally,
  - trace down,
  - snap to ground +90 with a step limit.
  Use it in the brain, the reaction component and the hauler. It can share
  code with the S4-P7 raider fix.
- **Size:** S.

### S4-P9 [medium] Medics heal raiders and stand over corpses; raiders keep hitting the dead
- **Where:**
  - `QuietRiftEnigma/Private/QRNPCColonist.cpp:175-207`: medic triage picks
    the lowest health fraction among *all* actors with a
    `UQRSurvivalComponent`. There is no dead check and no faction check.
  - `QRSurvival/Private/QRSurvivalComponent.cpp:204`: `ApplyHealing`
    returns early on `bIsDead`.
  - `QuietRiftEnigma/Private/QRRaidPartyAI.cpp:148-201`: Engage never
    checks whether the target died. `:279-284` returns the player pawn
    without a `bIsDead` check.
  - `QuietRiftEnigma/Private/QRNPCBrainComponent.cpp:326-337`: the social
    partner can be a raider or a corpse.
- **Consequences:**
  1. Raiders are `AQRNPCActor`s with Survival, so during a raid a medic
     walks into the fight to heal a wounded raider.
  2. A dead villager (health 0) is always "most wounded". The medic stands
     over the corpse healing nothing for `CorpseDespawnSeconds` (30 s)
     while live patients wait.
  3. A raider that kills a villager keeps swinging at the corpse for 30 s
     instead of moving to the next target. During the player's respawn
     delay, raiders stay locked on the dead player.
- **Fix:**
  - Medic triage: skip `S->bIsDead` and actors with `UQRRaidPartyAI`.
  - Engage: if the target's survival is dead, clear `CurrentTarget` and
    rescan.
  - `ScanForHostile`: skip a dead player.
  - `FindSocialPartner`: skip dead NPCs and raiders.
- **Size:** XS.

### S4-P10 [low] Raiders also run the civilian reaction and fight their own FSM
- **Where:**
  - Every `AQRNPCActor` creates a Reaction component
    (`QuietRiftEnigma/Private/QRNPCActor.cpp:40`), and raiders are
    `AQRNPCActor`s.
  - The reaction subscribes to every camp
    (`QRCivilianReactionComponent.cpp:32-41`) and never checks for
    `UQRRaidPartyAI`. Only the brain yields (`QRNPCBrainComponent.cpp:196-200`).
- **Consequence:** when another camp launches a raid whose target is within
  50 m of a raider (two camps raiding the player, say), that raider enters
  Hide (unarmed, morale 50). The reaction then pulls it backwards at
  160 cm/s for 60 s while the raid FSM pushes it forward. The raider
  jitters and drifts.
- **Fix:** in `HandleRaidLaunched` and `TickComponent`, return early if the
  owner has `UQRRaidPartyAI`.
- **Size:** XS.

### S4-P11 [low] The work schedule uses the wrong day convention
- **Where:**
  - `QuietRiftEnigma/Public/QRNPCBrainComponent.h:71`, `:75`: work runs
    0.30→0.70, which assumes 0 = midnight.
  - The game uses 0 = sunrise, 0.25 = noon, 0.5 = sunset
    (`QuietRiftEnigma/Private/QRSkyManager.cpp:209-213`), and night is
    progress >0.5 (`QRGameMode.cpp:701`).
  - The brain checks night first (`QRNPCBrainComponent.cpp:222`).
- **Consequences:**
  - Work actually runs 13:12→18:00, about 4.8 game hours.
  - `WorkEndFrac` does nothing.
  - The whole morning is wander time.
  - Farm, guard and medic duties only run in that window.
- **Fix:** `WorkStartFrac = 0.05` (~07:12) and `WorkEndFrac = 0.45`
  (~16:48). Document the convention on the property.
- **Size:** XS.

### S4-P12 [low] Leader and colony timers count real seconds as game seconds
- **Where:**
  - `QRColonyAI/Private/QRLeaderComponent.cpp:57`, `:75`:
    `DeltaTime / 3600`, with a 60 real-second tick (`:8`).
  - One game hour is 50 real seconds (1200 s day).
  - `QRColonyAI/Private/QRColonyStateComponent.cpp:7`, `:30-33`: the
    comment says "5 pts per game-minute". The real rate is 5 pts per
    1.2 game hours.
- **Consequences:**
  - A 48 h directive escalates after 48 *real* hours (~144 game days).
  - A 24 h condition lasts 24 real hours.
  - The directive path is dead today (S4-G2), but each camp's leader
    component runs this tick.
- **Fix:** QRColonyAI can't see the game module. Add
  `AdvanceGameHours(float)` to both components, have `AQRGameMode::Tick`
  drive them (as it does camp sims), and turn their own ticks off.
- **Size:** XS.

### S4-P13 [low, latent] Hauler transfers lose items and fight the brain for the body
- **Where:** `QuietRiftEnigma/Private/QRHaulerComponent.cpp`
  - `:139-148`: removes from the depot, then adds to self, ignoring
    `Remainder`.
  - `:172-178`: removes `ActiveQuantity` from self (fails if the pickup was
    partial), and ignores `Remainder` on the station add.
  - `:203`: moves the actor while the brain also moves it
    (`QRNPCBrainComponent.cpp:273`).
  - `QuietRiftEnigma/Private/QRNPCColonist.cpp:35-40` attaches the hauler
    only in BeginPlay. The save-restore sets `ColonistRole` after
    BeginPlay (`QRGameMode.cpp:432`, `:449`), so a loaded hauler never
    gets the component.
  - Latent today: colonists have no inventory, so `TickPickUp` aborts at
    `:108-113` (see S4-G1).
- **Consequences once logistics is wired:**
  1. A full pack deletes the overflow from the depot.
  2. A partial pickup strands items on the hauler forever, because the
     Deliver remove fails.
  3. Station overflow is deleted.
  4. Hauler and brain velocities add together.
- **Fix:**
  - Put `Remainder` back into the source on pickup, and set
    `ActiveQuantity = ToMove - Remainder`.
  - On deliver, add any `Remainder` back to the hauler.
  - The brain yields while the hauler isn't Idle (same pattern as
    `bYieldToRaidAI`).
  - Attach the hauler lazily in `AQRNPCColonist::Tick` when the role is
    Hauler.
- **Size:** S.

### S4-P14 [low, latent] `UQRDepotComponent::DepositItem` can dupe and overfill
- **Where:** `QRLogistics/Private/QRDepotComponent.cpp:24-58`
  - The merge loop (`:40`) adds into existing stacks without a capacity
    check.
  - If the remainder then fails the capacity test (`:49`), `:57` restores
    the caller's full quantity, but the merged units stay in the depot.
  - The only caller (`QRCraftingResearch/Private/QRCraftingComponent.cpp:317-323`)
    then retries the next depot with a fresh full-quantity instance.
  - `:51` adds the whole remainder even when it overflows capacity.
- **Example:** MaxCapacity 200. The depot holds 195, including a 45/50
  wood stack. Deposit 20 wood: 5 merge, the total hits 200, the add is
  refused, and the caller keeps 20. That's +5 wood from nothing.
- Latent: no `AQRStationBase` subclass exists (S4-G1).
- **Fix:** compute `Free = MaxCapacity - total` before merging, and clamp
  both the merges and the add to it. On a partial deposit, return true and
  leave the leftover in `Item->Quantity` for the caller.
- **Size:** XS.

### S4-P15 [low, latent] Outpost tiers are one band too hard
- **Where:** `QRCombatThreat/Private/QRSatelliteOutpost.cpp:46-53`, with the
  thresholds in `QRCombatThreat/Public/QRSatelliteOutpost.h:48-57`.
- **Problem:** the fields are named `XxxMaxDistM`, but the code uses them as
  minimums.
  - 5–8 km gives ForwardPost. By name, ListeningPost covers up to 8 km.
  - ≤1 km gives Concordat.
  - So every outpost is one tier harder, and ListeningPost only exists
    beyond 8 km.
- Latent: no outposts are spawned (S4-G4).
- **Fix:**
  ```cpp
  if (D <= InnerSanctumMaxDistM) return InnerSanctum;
  if (D <= HardpointMaxDistM)    return Hardpoint;
  if (D <= ForwardPostMaxDistM)  return ForwardPost;
  return ListeningPost;
  ```
  Concordat is for the colony actor itself.
- **Size:** XS. Confirm the intent first.

### S4-P16 [low, latent] `ModifyTrust` on a new faction ignores the stance and fires no events
- **Where:** `QRCombatThreat/Private/QRFactionComponent.cpp:27-33`.
  `InitRelation(Neutral, Delta)` can store trust -80 with stance Neutral,
  and it broadcasts neither `OnTrustChanged` nor `OnStanceChanged`.
- Latent: there are no callers (S4-G5).
- **Fix:** `InitRelation(Neutral, 0)`, then fall through to the normal
  update path.
- **Size:** XS.

### S4-P17 [low] Repeated whole-world scans (performance)
- **Where:**
  - Medic, farmer and guard: `TActorIterator<AActor>` + `FindComponentByClass`
    every 5 s per colonist (`QuietRiftEnigma/Private/QRNPCColonist.cpp:117`,
    `:145`, `:175`, `:256`).
  - Hauler: demand scan every 3 s while idle (`QRHaulerComponent.cpp:224`).
  - Reaction: fight-target scan at 4 Hz (`QRCivilianReactionComponent.cpp:185`).
  - Raiders: hostile scan at 10 Hz over all NPCs, with
    `FindComponentByClass` per NPC, plus a 10 Hz ground trace
    (`QRRaidPartyAI.cpp:291-295`).
  - Stations: `FindNearbyDepots` (`QRLogistics/Private/QRStationBase.cpp:76`).
  - Every `AQRNPCActor`, raiders included, carries a 50/65 m nav invoker
    (`QRNPCActor.cpp:46-47`), but no NPC uses the navmesh. A raider
    marching several km builds nav tiles along the whole route.
- **Consequence:** with ~384 animals plus scatter actors, each `AActor`
  scan touches thousands of actors. Minor today, but it grows with the
  village.
- **Fix:**
  - Use class-filtered iterators (`TActorIterator<AQRNPCActor>`) or cached
    lists.
  - Drop the nav invoker from raiders. Raiders get the raid AI at runtime,
    so unregister it in `HandleRaidLaunched`.
- **Size:** S.

---

## Part B: Gaps

### S4-G1 [high] Colony logistics has no world objects (the farm-plot lead is confirmed)
- **Evidence:**
  - No C++ path and no editor script spawns `AQRFarmPlotActor`,
    `AQRDepotActor`, or any `AQRStationBase` subclass. None exists;
    `AQRStationBase` is Abstract.
  - The only references are:
    - the GameMode Tick loop (`QRGameMode.cpp:691`),
    - colonist jobs (`QRNPCColonist.cpp:93`, `:223`),
    - the hauler,
    - the mission stockpile withdraw (`QRMissionDirector.cpp:440`).
  - The test-map script places one `AQRCraftingBench` and nothing else.
- **Consequences:**
  1. Farmers (2 of 8 starter colonists) stand at their spawn point.
     CLAUDE.md priority #5 (the crop mutation pipeline) never runs.
  2. Any harvest would vanish, because `DepositToNearestDepot` no-ops with
     no depot (`QRNPCColonist.cpp:234`). Mutated yields (`MUT_<id>`) have
     no item definitions either.
  3. The hauler (1 of 8) never finds demand. Colonists have no
     `UQRInventoryComponent`, so it couldn't carry anyway.
  4. FactionStockpile mission rewards always withdraw 0.
- **Two depot systems that don't talk to each other:**
  - `UQRDepotComponent` (QRLogistics) is read by `AQRStationBase` and
    crafting.
  - `AQRDepotActor` (`Storage` = `UQRInventoryComponent`) is read by
    colonists, the hauler and missions.
  - `AQRDepotActor` has no `UQRDepotComponent`.
  - Crafting calls `FindNearbyDepots(FGameplayTag())`
    (`QRCraftingResearch/Private/QRCraftingComponent.cpp:188`, `:242`,
    `:317`), which only matches depots with an empty `AcceptedCategory`.
- **Proposal:**
  1. The starter village spawns one `AQRDepotActor` and a 2×2 farm-plot
     cluster next to the farmers, before the colonists resolve their work
     posts.
  2. Pick one depot model. Make `AQRDepotActor` the only depot, or give it
     a `UQRDepotComponent` adapter.
  3. Give `AQRNPCColonist` a small inventory.
  4. Then fix S4-P13 and S4-P14 in the same batch.
  5. Plot and depot persistence belongs to the save slice.
- **Size:** M.
- **Needs user call:** do plots and depots come with the village, as build
  pieces, or both?

### S4-G2 [high] The leader directive chain can't run (CLAUDE.md #7 says it's closed)
- **Evidence:**
  - `UQRLeaderComponent::AdvanceIssueEscalation`
    (`QRColonyAI/Private/QRLeaderComponent.cpp:234`) has zero callers.
    So does `AddDirective` (`:107`). `OnQuestIssued` (`:262`) can never
    fire.
  - The mission director binds `OnQuestIssued` in its own BeginPlay
    (`QRMissionDirector.cpp:541-546`). That runs inside the GameMode's
    `Super::BeginPlay`, before worldgen spawns any camp. A live FSM on a
    camp leader still wouldn't reach it.
  - Mission XP goes to `GS->FindComponentByClass<UQRLeaderComponent>()`
    (`QRMissionDirector.cpp:306`). `AQRGameState` has no leader component
    (`QRGameState.cpp:8-10`), so leader XP is never gained.
  - The only colony-side leader host is `AQRNPCSurvivor`, which nothing
    spawns (S4-G8).
  - Camp leaders are *enemy* leaders. They shouldn't issue player quests.
- **Proposal:**
  1. Add a `UQRLeaderComponent` to `AQRGameState`.
  2. GameMode Tick computes one blocker (for example, food days < 2) and
     calls `AdvanceIssueEscalation(sev, GameHoursElapsed)`.
  3. The director binds that one component.
  4. Mark CLAUDE.md #7 as 🟡.
- **Size:** M.
- **Needs user call:** who is the colony leader (a promoted colonist, or a
  GameState-level leader), and what counts as a blocker?

### S4-G3 [medium] The colony state registry is never fed
- **Evidence:** `RegisterSurvivor`, `UpdateSurvivorRecord`,
  `MarkSurvivorDead` and `ApplyColonyMoraleEvent` have zero outside
  callers. The only caller of `ApplyLeadershipChurn` is the dead
  `AQRNPCSurvivor`.
- **Consequences:**
  - `PopulationCount` and `WorkerCount` stay 0.
  - `ColonyMorale` only changes through save load and the cheat.
  - A villager killed by raiders has no colony effect.
  - `OnColonyReportReady` fires every 60 s for an empty list.
- **Proposal:**
  - `AQRNPCColonist::BeginPlay` registers itself.
  - `AQRNPCActor::HandleDied` calls `MarkSurvivorDead`.
  - A stable `SurvivorId` must persist (save slice).
- **Size:** S. No design call needed beyond the morale weights.

### S4-G4 [medium] The second raid system (scheduler, Concordat, outposts) is dead
- **Evidence:**
  - Nothing spawns `AQRRaidScheduler`. The `QRForceRaid` cheat needs one
    already placed (`QRCheatManager.cpp:86-90`).
  - `UpdateThreatScore` has no caller, so the score stays 0, under the 60
    trigger (`QRCombatThreat/Private/QRRaidScheduler.cpp:63`).
  - The auto-trigger passes an empty FactionTag (`:66-68`).
  - `SpawnRaidWave` is an empty native event (`QRRaidScheduler.h:99`). A
    cheat-forced raid holds `bRaidInProgress` for 600 s with no attackers.
  - `AQRSatelliteOutpost` is never spawned. `IssueRaid` and
    `IssueDirectRaid` have no callers.
  - Worldgen spawns `AQRVanguardColony` at the map centre
    (`QRWorldGenSpawner.cpp:39`, `QRWorldGenSubsystem.cpp:326`). But
    GameMode looks it up at `QRGameMode.cpp:134`, before
    `EnsureWorldBootstrapped` at `:171`. So `VanguardConcordat` is null
    and `AdvanceTime` never runs. That's GameMode-side; logged for slice 2.
  - Even if it ran:
    - `AdvanceTime` only decays hostility, and that plateaus at 75
      (`QRCombatThreat/Private/QRVanguardColony.cpp:84-88`). It never
      issues the raid its comment promises.
    - `IssueDirectRaid` zeroes the cooldown (`:74`) before `TriggerRaid`,
      which silently refuses while another raid runs (`:76`).
- **Consequence:** the only live raid system is `UQRCampSimComponent`.
  CLAUDE.md lists "Raid scheduler, Satellite outposts" as already built.
  They are built, but not wired.
- **Size:** M.
- **Needs user call:**
  - Delete the scheduler path?
  - Or make the Concordat a super-camp: give it a `UQRCampSimComponent`
    and spawn its raids the same way `AQRFactionCamp::HandleRaidLaunched`
    does?

### S4-G5 [medium] The faction layer does nothing
- **Evidence:**
  - Camps never set `Faction->FactionTag`. Worldgen only stamps CampId and
    leadership (`QRWorldGenSpawner.cpp:343-352`, `:386-399`).
  - Raiders never get a faction tag (`QRFactionCamp.cpp:82-93`). So
    `HandleDied` reports `ReportSpeciesKilled(NAME_None)`
    (`QRNPCActor.cpp:117-122`).
  - `ModifyTrust`, `CompleteContract`, `IsHostileTo` and `HasTradeAccess`
    have zero callers.
  - The save field `FactionTrustScores` has nothing that writes it.
- **Consequence:** hostility toward the player lives only in
  `FQRCampState::Hostility`.
- **Size:** S–M.
- **Needs user call:** does faction reputation exist in v1?

### S4-G6 [medium] Camp sims reset on every load (logged for the save slice)
- **Evidence:**
  - `FQRCampState` isn't in the save data (`QRSaveNet/Public/QRSaveTypes.h`
    has no camp fields).
  - Raiders are skipped on capture (`QRGameMode.cpp:910`).
- **Consequence:** every load resets every camp to Pop 5, Mil 2,
  Hostility 0.4.
- **Rough timing to a camp's first raid:**
  - Leadership 5: it needs 4 more soldiers (32 resources) at 2–3 per day.
    That's ~12 game days, about 4 real hours.
  - Leadership 0: 1 soldier, ~4 days, about 80 minutes.
  - So with typical session lengths, only low-leadership camps ever raid.
- **Proposal:** a Capture/Apply pair for camp states, keyed by CampId.
- **Size:** S. No design call.

### S4-G7 [low] Camp leaders exist only as numbers
- **Evidence:**
  - `AQRFactionCamp::OnLeaderDied` (`QRFactionCamp.cpp:97`) has no caller.
  - Camps have no leader NPC to kill.
  - The camp's `UQRLeaderComponent` ticks every 60 s only to decay morale.
  - Inter-camp raids have no outcome (S4-P4).
  - The split, merge and collapse mentioned in header comments don't exist.
- **Needs user call:** is this in scope for v1?

### S4-G8 [low] A dead parallel NPC stack
- **Evidence:**
  - `AQRNPCSurvivor` (an `ACharacter` with inventory, survival, role,
    leader and a behaviour tree) is never spawned.
  - `UQRNPCRoleComponent` only lives there, so task selection, skill XP
    and mentor inheritance are unused.
  - `OnSurvivalDeath` is empty (`QRNPCSurvivor.cpp:187-190`).
  - `DetermineRaidResponse` and `RespondToRaid` are never called.
  - The live colonist class is `AQRNPCColonist` (an `AActor`).
- **Proposal:** delete it, or fold the useful parts (role skill, leader
  promotion) into `AQRNPCColonist`.
- **Needs user call.**

---

## Part C: Co-op-only issues (logged, not ranked)

- **C1.** `AQRNPCActor` replicates, but not movement. There's no
  `SetReplicateMovement(true)` (`QRNPCActor.cpp:24`). Brain and reaction
  also tick on clients with no authority gate
  (`QRNPCBrainComponent.cpp:59-99`, `QRCivilianReactionComponent.cpp:103`).
  Each client runs its own wander sim, and positions drift apart.
- **C2.** Raid perception, camp targeting and "favourable conditions" all
  use `GetFirstPlayerController` (`QRRaidPartyAI.cpp:279`,
  `QRCampSimComponent.cpp:202`, `:287`). Only the host is ever seen or
  targeted.
- **C3.** `UQRRaidPartyAI` and `UQRHaulerComponent` are added at runtime
  with `NewObject` and aren't replicated. Their FSM state is server-only.
  That's fine once movement replicates.
- **C4.** `FQRCampState` and farm-plot state aren't replicated.
  `AQRFarmPlotActor` doesn't set `bReplicates`.
- **C5.** `AQRSatelliteOutpost::BeginPlay` sets FactionTag and calls
  `InitRelation` on clients too (`QRSatelliteOutpost.cpp:27-31`), writing a
  replicated array on the client.
- **C6.** The raider melee gate `T->HasAuthority()`
  (`QRRaidPartyAI.cpp:187`) is always true on the server. It's harmless,
  but it doesn't protect anything.

---

## Part D: Suggested fix order

1. **S4-P1** — raider and restored-NPC bodies. Biggest visible fix, small
   change.
2. **S4-P9** — dead and hostile target filters. XS.
3. **S4-P2 + S4-P3** — camp raid accounting, as one change.
4. **S4-P5 + S4-P6** — proximity trigger and who fights. P6 needs the user
   call.
5. **S4-P7 + S4-P8** — one shared ground-step helper for raiders,
   villagers and the hauler.
6. **S4-P4** — raid targeting, after the user call (colony vs player).
7. **S4-P10, S4-P11, S4-P12** — XS each.
8. **S4-G1** — logistics objects (user call). Fix S4-P13 and S4-P14 in the
   same batch, since G1 makes them live.
9. **S4-G2 + S4-G3** — colony leader and registry (user call on the leader).
10. **S4-G6** — camp save (save slice). Then the S4-G4 / G5 / G7 / G8
    keep-or-delete decisions.
11. **S4-P15, S4-P16, S4-P17** — when convenient.

**Questions for the user:**
- **Q1.** Do raids attack the colony, or chase the player?
- **Q2.** Which NPCs fight back (Guards only? anyone with a weapon?), and do
  colonists carry inventories?
- **Q3.** Do farm plots and depots come with the starter village, as build
  pieces, or both?
- **Q4.** Who is the colony leader that issues directive quests?
- **Q5.** Keep or delete the raid scheduler / Concordat / outpost path?
  Should camps raid each other?
- **Q6.** Keep or delete `AQRNPCSurvivor` and `UQRNPCRoleComponent`?
