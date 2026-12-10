# Slice 3 (Wildlife & Flora) diff sign-off — Fable

Reviewed `03_wildlife_flora_diff.patch` (all 786 lines) against `03_wildlife_flora_agreed.md`,
plus the touched files in the working tree. Static only; nothing compiled.

**Verdict: SIGN-OFF AFTER CHANGES — 1 blocker, 3 non-blocking.**

## Blocker

1. **Pushed target + Fleeing stand-down: an animal shot from beyond 35 m does not run.**
   `QRWildlifeAIController.cpp`, `case Fleeing / Fleeing_Injured`, the block starting
   `// Reached safe distance? Stand down.`
   `SetThreatTarget` now gives a damaged animal a `CurrentTarget` (the shooter). The
   stand-down tests only `Dist(CurrentTarget) > SafeFleeDistance` (3500 cm default), so
   with the shooter at 40 m+: Alert 0.5 s -> Fleeing -> stand-down on the very next
   think -> Wandering. Each later hit repeats the same quarter-second "flee". This also
   regresses the existing blind-flee fix: a below-30% animal used to enter
   `Fleeing_Injured` with no target and run for `BlindFleeSeconds`; it now has a far
   target and stands down at once. The same applies to herd-mates alerted about a
   threat more than 35 m from them. This defeats the purpose of S3-P2 for any ranged
   weapon.
   Fix: do not stand down on distance while the pushed-target memory is live.
   ```cpp
   // Reached safe distance? Stand down. A pushed threat (damage / herd
   // alert) keeps the animal running for its memory window even when the
   // source is already beyond SafeFleeDistance (a long-range shot).
   const bool bPushedLive = Now < PushedTargetUntilSec;
   if (!CurrentTarget ||
       (!bPushedLive &&
        FVector::DistSquared(CurrentTarget->GetActorLocation(),
                             WildlifePawn->GetActorLocation()) >
        SafeFleeDistance * SafeFleeDistance))
   ```
   The rest of the block is unchanged. `PickFleeTarget` already runs away from the
   target, so the animal bolts directly away from the shooter for 8 s, then the normal
   distance rule applies.

## Non-blocking (fix now or log)

2. `QRWildlifeBase.cpp`, `OnThreatDetected_Implementation`, `case Predator:` sets
   `Stalking` unconditionally. A herd alert reaching a predator that is in
   `Fleeing_Injured` (or fleeing a bigger predator) cancels its flee, and nothing
   restores it (the 30% re-check only runs on damage). Fix: wrap it in the same guard as
   the prey case:
   `if (AIState != EQRWildlifeAIState::Fleeing && AIState != EQRWildlifeAIState::Fleeing_Injured) SetAIState(EQRWildlifeAIState::Stalking);`
3. Same root cause as 1 on the predator side: a predator shot from beyond
   `4 x PerceptionRadius` (60 m) goes Stalking and drops the target on the next think
   (`DistSq > PerceptionRadius^2 * 16`). Optional fix: add `&& Now >= PushedTargetUntilSec`
   to that give-up test in `Stalking` and `Charging`. Otherwise record it as accepted.
4. `QRCharacter.cpp` harvest branch, final message: on a node with one untooled and one
   tooled yield, a failed untooled roll shows "Needs tool: X" although a charge was
   spent. Cosmetic; no current flora class has that mix. Also the header comment on
   `UpdateDormancy` ("True when every player...") describes a bool but the function is
   `void`.

## Checked and fine

- **Agreed items.** S3-P1+M2 (NotifyThreat, target push only in target-bearing states,
  AlertHerd through NotifyThreat, 0.5 s clamp in code, detection-edge call after
  SetState, 8 s memory), M1, S3-P2 (death check, stamp before dispatch, guard, null /
  self / same-herd skipped, 30% flee last), S3-P3+M3, S3-P4 (350 m / 300 m, grounded
  only, invoker off, dormant mates skipped), S3-P5, M4, M5, M6 and the S3-G1 harvest
  branch are all present. Nothing dropped.
- **Recursion.** Stamp-before-notify is kept in `AlertHerd`. Herd wave depth is 2
  (sender -> mate; the mate's own AlertHerd is gated). Damage chain: the victim is
  stamped (`LastDamageNotifyTime`) before `NotifyThreat`, and an animal already inside
  `NotifyThreat` (`bInThreatDispatch`) takes the damage but does not notify again, so
  SutureWisp <-> Shellmaw cannot ping-pong. `NotifyThreat` returns after the override
  if the animal died. Bounded.
- **Death inside the controller's own Think.** `OnUnPossess` nulls `WildlifePawn`, but
  every `NotifyThreat` call in `Think` is followed directly by `break`, and `TryAttack`
  touches nothing after the damage call, so there is no null dereference.
  `SetLifeSpan(0.5f)` rather than `Destroy()` is the right call for that reason.
- **Compile risks.** `TGuardValue` (CoreMinimal). `FConstPlayerControllerIterator` with
  `It->Get()`. `UNavigationInvokerComponent::Activate/Deactivate` are real overrides and
  the header is included. `OnThreatDetected_Implementation` moved out of line: the 14
  overrides are unaffected (still `virtual ... override`). `FGameplayTag(FNativeGameplayTag)`
  goes through the native tag's conversion operator; all six `Tool_*` tags are declared.
  `OverlapMultiByObjectType` argument order is correct and `Engine/OverlapResult.h` is
  included. `TObjectPtr<const UQRItemDefinition>::Get()` returns `const T*`, matching
  the local. The two new file-static helpers in `QRCharacter.cpp` have no name clash
  elsewhere in the module (unity build safe). `QRWildlifeAIController.h` and
  `QRSurvivalComponent.h` includes are in place.
- **Dormancy.** No species uses a flying movement mode, so the grounded-only rule only
  delays sleep while falling (retried each second). Wake on damage happens before
  `NotifyThreat`, and `SetThreatTarget` pushes the next LOD check past the memory
  window so the animal is not put straight back to sleep. Hazard and BT-driven pawns
  return before the LOD check and never sleep (no regression).
- **Predators and the player.** Predators no longer flee the player; the 20%-radius
  contact clause in `ScanForPrey` is now reachable, and a damaged predator gets the
  player as a pushed target and retaliates. The colony dog is `Ambient`, so it is
  unaffected by the M1 change.
- **Harvest.** Tool choice matches what `Harvest()` tests (`T.MatchesTag(Required)`);
  a heavy axe carries both `Tool.HeavyAxe` and `Tool.Axe`, so it works on Slagroot and
  on ordinary trees. Wrong tool spends no charge. Overflow drops as a world item at the
  feet. `OnHarvest` (cinder-thorn prick) only fires on a non-empty yield.
  `TryAddByDefinition` sets the remainder on its failure paths.

Limits: not compiled; flee and dormancy distances need a playtest.
