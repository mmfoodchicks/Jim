# Slice 4 Part 1: diff sign-off (Fable)

**Diff:** `04_npc_colony_part1_diff.patch` (commit `dd7c9b9c`). Static read only; nothing compiled.
Paths relative to `QuietRiftEnigma/Source/QuietRiftEnigma/`.

**Verdict: 1 BLOCKER, then sign-off.** Every Part 1 row is implemented. Raid accounting, save v5 and
the compile-risk pass are clean. The one blocker is in the new movement helper.

## BLOCKERS

### B1. `StepToward` leaves the capsule in exact contact with the wall it hit
`Private/QRNPCMovement.cpp:86-106`

- **What happens.** `Reached = Hit.Location` (`:93`) and `SlideHit.Location` (`:104`) are exact contact
  positions, with no skin. The next step's sweep starts touching that wall. What the engine returns for a
  sweep that starts in contact is solver-dependent, and both outcomes are wrong:
  - `bStartPenetrating` set: the `:86` branch takes the full step **unswept**, so the NPC walks through
    the wall on the second frame of contact. For villagers this is a regression; their old move was swept.
  - a hit at time 0 instead: the slide sweep (`:103`) also starts in contact and returns its start, so
    there is no slide. Every oblique wall contact reads as Blocked: villagers give up after 2.5 s and
    raiders abandon the raid after 8 s.
- **Same branch, second case.** Under a ceiling lower than about 226 cm the lifted capsule starts inside the
  roof, so NPCs walk unswept through the walls of any low room.
- **Why the thinner shape does not help.** The 2 cm thinner capsule is the shape that produced the contact
  position.
- **Fix:**
  1. Back off every contact by a skin of about 1.5 cm.
     - Main hit: `Reached = Hit.Location + N * Skin`, using the flattened normal; if `N` is zero, use
       `Hit.Location - Dir * Skin`.
     - Slide hit: `Reached + SlideDir * FMath::Max(0, SlideHit.Distance - Skin)`.
  2. In the `bStartPenetrating` branch, do not take the step blind. Copy `QP`, call
     `AddIgnoredComponent(Hit.GetComponent())`, and re-run the same sweep and slide once. An NPC that is
     really embedded (or under a low roof) can leave that one component but still stops on every other wall.
     If the retry also starts penetrating, stay put (`End = Start`) and let the Blocked timers handle it.

## NOTES

- **N1. The Engage no-hit timer counts chase time.** `Private/QRRaidPartyAI.cpp:166`
  - The three timeouts (Marching 8 s, Retreat 12 s, Engage 15 s) are a sound deviation: every state now
    has an exit.
  - But `SecondsSinceHit` also runs while the raider is closing on a reachable target. The player outruns
    every tier (`EngageSpeed` 280–440), and Retreat never re-scans, so 15 s of jogging sends the whole
    party home for good. Before the diff they kept chasing.
  - Fix: add time only when `MoveToward` returned Blocked, or when the target is inside 2D attack range
    but outside the Z limit. Those are the M4 cases.
- **N2. Raiders that never spawn leak `DeployedMilitary`.** `Private/QRFactionCamp.cpp:67`, `:98`
  - The early return and the `continue` leave soldiers in `Deployed` for good.
  - Fix: call `Sim->ReturnUnreportedRaider()` once per raider not spawned (`Plan.PartySize` times on the
    early return).
- **N3. `ReportRaiderReturned` adds to `Mil` even when nothing is deployed.** `Private/QRCampSimComponent.cpp:96-97`
  - `ReturnUnreportedRaider` has the guard; this one does not.
  - Reachable through the legacy `ReportRaidSuccessful` wrapper, or a return that lands after a restore.
  - Fix: skip the `Mil += 1` when `Deployed <= 0`. The success credit can stay.
- **N4. The hauler has no blocked give-up.** `Private/QRHaulerComponent.cpp:203`
  - The agreed row lists the hauler among the callers that give up. A station mesh wider than
    `InteractRange` (150 cm) stalls it in MoveTo forever.
  - Not reachable today, because the haul chain is dead until Part 2. Do it with the S4-P13
    "return cargo on any abort" work: N seconds Blocked means abort.
- **N5. The hostile tint cannot be checked here.** `Private/QRNPCActor.cpp:131-144`
  - The mannequin materials are LFS pointers, so the four guessed parameter names (`Tint`, `BaseColor`,
    `Color`, `Paint Tint`) may all miss. Then raiders are the same grey as villagers and S4-P1's tell is
    not delivered.
  - Check in the editor. If none match, use a name plate or a flat-colour override material.
- **N6. Dead mesh path kept as the first fallback.** `Private/QRNPCActor.cpp:84`
  - `/Game/Characters/...` does not exist, so every NPC spawn does one failed package lookup. Delete the line.
- **N7. Docs.** The diff moves CLAUDE.md priorities #7 and #9 to 🟡, but `GDD_IMPLEMENTATION_STATUS.md`
  §N is untouched. The maintenance rule says both move in the same commit.

## LOGGED

- **Raid serial credit with overlapping raids.** `RaidSerial > LastCreditedSerial` means an older raid that
  returns after a newer one was credited gets no credit. Rare, harmless.
- **Raid target with a dead player.** The pawn is kept through respawn, so `FindRaidTargetLocation` still
  scores a dead player and M5 only stops the no-pawn case. The party arrives, finds nothing and returns
  uncredited. Part 2 replaces targeting.
- **`CampId` stability.** `Camp_NNN` comes from `SpawnedActors.Num()`. It is stable while the spawn order is
  deterministic (all spawns are `AlwaysSpawn`). If the POI table changes between versions, saved camp
  states land on different camps.
- **Cliffs.** The line-trace fallback drops an NPC up to 30 m in one step with no fall. With no ground at
  all it keeps its height.
- **Guard patrol.** `LastSeenBlockedLegs` also picks up legs blocked outside work hours, so the first work
  tick can skip one waypoint.
- **NPCs no longer collide with the player, wildlife or each other** when moving (Pawn ignored by design).
  The player's own movement still stops on live NPC capsules.
- **Low tick rates.** The raid FSM steps at 10 Hz and the reaction at 4 Hz. With 44–100 cm steps, slopes
  steeper than about 25–45° hit the lifted sweep and are taken as partial steps. Works, looks rough.
- **Co-op.** Tint, nav invoker off and reaction tick off are server-side only. `ScanForHostile` and the
  raid target only consider the first player controller.

## Checked and clean

- **Rows.** S4-P1+M1, P17 (invoker), M2, M3, M7, P9, P10, P8, P7+M6+M4, P2, P3, M5, G6, P11, GM-1 are all
  present and match the agreed text, apart from B1 and the notes above.
- **Movement queries.**
  - Pawn trace channel with Pawn and PhysicsBody responses ignored is correct. Overlap-only triggers and
    the camps' `AreaSphere` (ignores all but Visibility) are not blocking hits.
  - Landing height is right: the swept landing puts the real capsule 0.5 cm above ground, the line-trace
    fallback 2.5 cm.
  - On flat ground and gentle slopes progress equals the step length, so there is no false Blocked.
  - The step-up order is the one asked for: lifted sweep, then down-sweep.
- **Raid accounting.**
  - Launch moves Mil to Deployed and stamps a serial.
  - Death reports once. `HandleDied` calls `NotifyOwnerDied`; the tick backstop and `EndPlay` are both
    gated on `State == Dead` / `bReported`.
  - Return reports once, then `Destroy`; `EndPlay` sees `bReported`.
  - Load: `RestoreCamps` zeroes Deployed before the NPC wipe, so each wiped raider's
    `ReturnUnreportedRaider` is a no-op. With a v4 save (no camp data) the wipe returns them correctly.
- **Save v5.**
  - The mirror covers every `FQRCampState` field except Deployed, which is folded into Mil at capture.
  - Migration step and version bump are present.
  - On the load path `EnsureWorldBootstrapped` runs before `RestoreCamps`, so the camps exist when it runs.
  - `UQRSaveGame` stores the whole struct.
- **Compile read.** Includes, UHT rules, `TObjectPtr` conversions, const-correctness, the collision API
  signatures, `SpawnActorDeferred`, `CreateDynamicMaterialInstance` and the component `EndPlay` override
  all read correctly. The anonymous-namespace names in `QRNPCMovement.cpp` do not collide with anything
  else in the module.
- **Single-player flows.** Villagers, guards (M8 skip), medics, farmers, raiders leaving camp (source camp
  ignored, ring outside the mesh, home radius outside the ring) and restored haulers (GM-1) all read
  correctly once B1 is fixed.

## Opus: applied (follow-up commit)

- **B1** fixed as specified: 1.5 cm skin on both contacts (main hit backs off along the flattened
  normal, or `-Dir` when the normal is vertical; the slide stops `Distance - Skin` along its own
  direction). A start-penetrating sweep re-runs once with only that component ignored; a second
  start-penetrating result stays put. The landing sweep and line-trace fall use the same
  (possibly widened) query params, so a low roof doesn't block the landing either.
- **N1:** the Engage give-up timer only counts while the raider is in 2D reach but outside the Z
  limit, or while `MoveToward` reports Blocked. A clean chase never sends the party home.
- **N2:** raiders that never spawn (no `RaiderClass`, or a failed spawn) go straight back through
  `ReturnUnreportedRaider`.
- **N3:** `ReportRaiderReturned` only moves Deployed to Mil when something is deployed. The success
  credit is unchanged.
- **N4:** moved to Part 2, with S4-P13 (hauler abort returns its cargo).
- **N5:** `ApplyHostileTint` now logs a warning when none of the four parameter names exist on the
  mesh's materials, so the PIE check gives a clear answer.
- **N6:** the dead `/Game/Characters/...` path is removed.
- **N7:** `GDD_IMPLEMENTATION_STATUS.md` §N items 7 and 9 are now 🟡, matching CLAUDE.md.
