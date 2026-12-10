# Slice 3: agreed fix list (Opus + Fable)

Opus accepts every Fable change and all six misses (M1–M6). There are no open disagreements.

## Implement now

| Id | Fix |
|---|---|
| S3-P1 + M2 | **`AQRWildlifeBase::NotifyThreat(Threat)`**: <br>• Calls `OnThreatDetected`. <br>• Pushes the threat to the controller (`SetThreatTarget`) only if the override left the animal in a target-bearing state, so a buried Shellmaw stays buried. <br>• Then calls `AlertHerd`, which is cooldown-gated and a no-op for overrides that already alerted. This keeps today's flee-edge herd alert for Glasshorn, Pillarback and Boar. <br>**`AlertHerd`**: calls `NotifyThreat` on each mate, keeping stamp-before-notify. `HerdAlertCooldownSeconds` is clamped to at least 0.5 in code. <br>**Controller**: calls `NotifyThreat` on the detection edge *after* its own `SetState`. The perception scan keeps a pushed target for a memory window (8 s) instead of overwriting it with null. |
| M1 | Predators exclude the player from `ScanForThreat`, so they no longer flee the player and the 3 m prey clause becomes reachable. Fixed in the same change as S3-P1. |
| S3-P2 | `TakeDamage_Wildlife` runs the death check, then `NotifyThreat(causer)`, then the below-30% flee. The 1 s throttle is stamped *before* dispatch, and a `bInThreatDispatch` re-entrancy flag is added. Null, self and same-herd causers are skipped. |
| S3-P3 + M3 | The dead-target test also covers `UQRSurvivalComponent::bIsDead`, in the controller and in `ScanForThreat` / `ScanForPrey`. |
| S3-P4 | AI LOD: beyond 350 m from every player, the animal goes dormant: think off, movement off (grounded only), NavInvoker off. It wakes at 300 m (hysteresis). `AlertHerd` skips dormant mates. |
| S3-P5 | Death drops are ground-traced. |
| M4 | A harvest with the wrong tool doesn't consume a charge. |
| M5 | Ironstag area attacks use an overlap query, not `GetAllActorsOfClass`, and skip same-herd mates and the colony dog. |
| M6 | Destroy the AI controller on death. |
| S3-G1 (part) | `DoInteract` gets a harvest branch for `AQRHarvestableBase`. It's cheap and correct either way. Spawning flora is a worldgen task (slice 5) and is gated on the user's gather-source answer. |

## Deferred

- **S3-G1 (spawn)**: flora spawning. Slice 5, plus the user question.
- **S3-G2**: dog follow/guard (feature; needs its own role branch).
- **S3-G3**: herd routes (parked).

## Diff sign-off (Fable, `03_wildlife_flora_diff_fable.md`): resolved

- **Blocker 1:** fixed. The Fleeing stand-down is skipped while the pushed-target memory is live, so a long-range shot makes the animal run for 8 s.
- **Note 2:** fixed. The base predator default doesn't cancel a Fleeing or Fleeing_Injured state.
- **Note 3:** fixed. The Stalking and Charging give-up honours the memory window, so a predator shot from beyond 60 m comes for the shooter.
- **Note 4:** fixed. The "Needs tool" message is shown only when the node has no bare-hand yield. The `UpdateDormancy` comment is corrected.
