# Slice 3: Wildlife & Flora (Fable second review)

**Reviewer:** Fable (second pass on `03_wildlife_flora_opus.md`)
**Date:** 2026-12-10
**Method:** cited lines opened and traced; callers re-grepped; all 14 species overrides read.
Static only. Paths relative to `QuietRiftEnigma/Source/QuietRiftEnigma/`.

---

## Part A: Defects

### S3-P1: AGREE-WITH-CHANGE (the finding is right, the fix is incomplete)

**Who calls `OnThreatDetected`.** One call site in the whole tree:
`Other->OnThreatDetected(Threat);` inside `AQRWildlifeBase::AlertHerd`
(`Private/QRWildlifeBase.cpp:549`). The controller never calls it. `AlertHerd` is reached from
the controller's Alert→Flee edge (`if (WildlifePawn->HerdGroupId > 0) WildlifePawn->AlertHerd(CurrentTarget);`)
and from six overrides (SiltStrider, RidgebackGrazer, ShardbackGrazer, ThornhideDray,
HookjawStalker when `bPackHunter`, plus none of the others). 14 overrides counted. Both
consequences confirmed: the detecting animal never runs its own override, and a mate that
does gets a state with `CurrentTarget == nullptr`.

**Recursion check against 99081833.** The stack recursion stays closed under the proposal:
- `AlertHerd` stamps itself, then stamps each mate *before* notifying it. The mate's own
  `OnThreatDetected → AlertHerd` hits `Now - LastHerdAlertTime < HerdAlertCooldownSeconds`
  and returns. Depth is 2. Swapping `OnThreatDetected` for `NotifyThreat` at that call site
  does not change this, and a base default of `AlertHerd` for prey goes through the same gate.
- The controller-edge call fires at most once per Idle/Wandering→Alert/Stalking transition,
  and the think interval (0.25 s) is well inside the 3 s cooldown, so it cannot restart a wave.
- Two conditions must be kept: the stamp-before-notify line stays exactly where it is, and
  `HerdAlertCooldownSeconds` stays above zero (at 0 the gate `0 < 0` is false and the
  recursion is back; the 0.5 minimum is editor metadata only, so clamp it in code).

What is not safe is the damage path that S3-P2 adds; see there.

**Changes needed for the fix to work at all:**
1. *Pushed targets are overwritten on the next think.* For non-predators the perception step
   runs `CurrentTarget = ScanForThreat();` whenever the state is not Fleeing. A herd-mate
   boar (Scavenger) set to Charging with a pushed target loses it 0.25 s later unless the
   threat is inside its own 15 m perception, and drops to Wandering, which is the bug being
   fixed. Predators in Idle/Wandering get `CurrentTarget = ScanForPrey();` the same way. The
   scan must not replace a live pushed target with null (keep it for a memory window).
2. *Predators run from the player.* See M1. Until that is fixed, a Hookjaw pack given the
   player as target will stalk in, cross the 15 m line, and flee, repeatedly.
3. *Removing the controller's `AlertHerd` call changes behaviour.* Opus names Glasshorn as a
   species without an override; it has one (`// Extreme flee response — no alert, purely
   evasion`). Today the controller still alerts a Glasshorn, Pillarback or Boar herd on the
   flee edge. After the change those herds stop alerting, because their overrides do not
   call `AlertHerd` and the base default never runs. That may be the intended design for
   Glasshorn, but it is a change and should be a stated decision. Species that really have
   no override (VaultbackDray, NestweaverDrifter, RidgeCourser, TrenchDiggers) get the base
   default.
4. *Call order on the edge.* The controller must call `NotifyThreat` after its own
   `SetState(Alert/Stalking)`, or it overwrites what the override chose. Note the override
   then skips the 0.5 s Alert beat for flee species; the flee move still starts, via the
   Fleeing branch's `GetMoveStatus() == Idle` re-kick.
5. *Push the target only if the override accepted it.* A buried Shellmaw outside snap range
   returns early on purpose; pushing a target into its controller anyway makes it stalk
   while buried.

### S3-P2: AGREE-WITH-CHANGE
Confirmed: `TakeDamage_Wildlife` changes state only below 30% HP, and the blind-flee window
in the controller only applies once the state is already Fleeing.

Changes:
- **Re-entrancy.** Two overrides deal damage synchronously: SutureWisp
  (`TriggerFilamentBind` → `UGameplayStatics::ApplyDamage`) and ShellmawAmbusher
  (`TriggerMawSnap`). With `NotifyThreat` called from `TakeDamage_Wildlife`, damage → notify
  → override → damage → notify is a direct mutual recursion between two such animals. The
  SutureWisp comment says this "herd-alert → damage → alert feedback loop" was part of the
  2026-08-13 crash. The 1 s throttle only prevents it if the timestamp is written *before*
  `OnThreatDetected` is dispatched. Add an explicit in-progress flag as well.
- Skip the notify when the causer is null, is the animal itself, or shares its
  `HerdGroupId` (Ironstag's swipe damages every actor in radius, mates included).
- Order inside `TakeDamage_Wildlife`: death check, then notify, then the below-30% flee, so
  an override that sets Attacking (Ironstag, VaneRippers, Fogleech) cannot cancel
  `Fleeing_Injured`.
- Predator attacks on wildlife call `TakeDamage_Wildlife` directly (`TryAttack`), so the
  hook is in the right function.

### S3-P3: AGREE-WITH-CHANGE
Confirmed: the dead-target test is `Cast<AQRWildlifeBase>(CurrentTarget)` only.
Corrections and additions:
- NPCs are never targeted (`ScanForPrey` and `ScanForThreat` consider wildlife and the
  first player only), so this is a player-only defect.
- Today it is mostly masked by M1 (predators flee the player). It becomes live as soon as M1
  is fixed, so fix them together.
- The scans need the same test: a dead player still counts as a threat, so prey keep fleeing
  from the corpse.
- "Sprints across the map" is overstated: Stalking and Charging drop the target beyond 4x
  perception (60 m).

### S3-P4: AGREE
Radii (5000/6500 cm), 4 Hz think and whole-world scans confirmed. `BootstrapMapSizeKm = 8`
and `BootstrapFaunaPerKm2 = 6` give 384; the 590k figure follows. I cannot verify the link
to the freeze logs. Fix notes: only put an animal to sleep while it is on the ground
(turning off movement mid-fall hangs it in the air); toggling the invoker component is
simpler than calling the navigation system directly; `AlertHerd` is a fourth whole-world
iterator and should skip sleeping mates or wake them deliberately.

### S3-P5: AGREE
Drop location is `GetActorLocation() + FVector(±40, ±40, 20)` with no trace.

---

## Part B: Gaps

- **S3-G1: AGREE.** `AQRHarvestableBase::Harvest` has no caller (the only `Harvest(` calls are
  the wildlife drop roll and the NPC farm plot). No C++ or script references any
  `AQRFlora_*` class outside its own file. See M4 before wiring the interact.
- **S3-G2: AGREE.** The dog is `Ambient`, so the controller ignores every target for it; the
  follow/guard work needs a role change or a dedicated branch, not only `NotifyThreat`.
- **S3-G3: AGREE (park).**

---

## Missed by Opus (cited files only)

- **M1 [high]: no predator can attack the player.** `ScanForThreat` adds the player for every
  role (`// The player counts as a threat too (closest wins).`, no role test). In `Think` the
  predator branch runs it first: `if (AActor* Hunter = ScanForThreat()) { CurrentTarget = Hunter; bFleeingBiggerFish = true; }`
  and then returns after starting a flee. So any predator with the player inside 15 m runs
  away, every think. The player clause in `ScanForPrey` (20% of perception, 3 m) can never be
  reached because the same player is already a "threat" at that range. Predators are
  harmless to the player, and S3-P1/P2/P3 cannot deliver retaliation until this is fixed.
  For predators, drop the player from `ScanForThreat` (or gate it on low health).
- **M2 [medium]: perception overwrites any externally set target.** `Think`, perception step.
  Described under S3-P1 change 1.
- **M3 [medium]: dead player still scanned as threat and prey.** `ScanForThreat` and
  `ScanForPrey` player blocks have no alive check. Described under S3-P3.
- **M4 [low]: wrong tool still burns a harvest charge.** `Private/QRHarvestableBase.cpp`:
  `--RemainingCharges;` runs even when every yield was skipped by the `RequiredToolTag`
  test, so punching a tree depletes it for nothing.
- **M5 [low]: Ironstag area attacks hit everything.** `Private/Wildlife/QRWildlife_IronstagStalker.cpp`
  swipe and discharge use `GetAllActorsOfClass(AActor)` and `ApplyDamage` on every actor in
  radius: herd-mates, build pieces, the player's dog. Also a whole-world actor scan per use.
- **M6 [low]: dead animals keep their AI controller.** `OnDied_Implementation` calls
  `AIC->UnPossess()` and never destroys the controller actor; one orphan per kill.

---

## Overall verdict

**AGREE AFTER FIXES.**
- Change requested: S3-P1 (target memory, call order, stated herd-alert decision, cooldown
  clamp), S3-P2 (re-entrancy guard, causer filter, ordering), S3-P3 (scans too, with M1).
- Agreed as written: S3-P4, S3-P5, S3-G1, S3-G2, S3-G3.
- M1 should be fixed in the same change as S3-P1; without it the new threat path makes
  predators oscillate instead of hunt.
