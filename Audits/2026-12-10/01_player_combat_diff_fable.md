# Slice 1 (Player & Combat) diff sign-off — Fable

Reviewed `01_player_combat_diff.patch` (all 1836 lines) against `01_player_combat_agreed.md`,
plus the touched files in the working tree. Static only; nothing compiled.

**Verdict: SIGN-OFF AFTER CHANGES — 1 blocker, 3 non-blocking.**

## Blocker

1. **Agreed P3 item dropped: the per-frame DoT sources still call `ApplyDamage`.**
   The agreed table says `DrainHealth` is "used by need damage and the DoT sources
   (remnant site, fogleech, cinder thorn)". Only need damage was moved
   (`QRSurvivalComponent.cpp:96`). None of the three DoT files is in the diff. Effect:
   standing in a hostile remnant site or a fogleech swarm runs `PreDamageFilter` every
   frame, so the hit cue plays every 0.4 s for as long as the player stays there (the
   original P3 symptom, now rate-limited rather than gone), and armour scales the DoT.
   Fix (one line each):
   - `QuietRiftEnigma/Private/QRRemnantSite.cpp:152`
     `Surv->ApplyDamage(HostileDamagePerSecond * DeltaTime);` -> `Surv->DrainHealth(HostileDamagePerSecond * DeltaTime);`
   - `QuietRiftEnigma/Private/Wildlife/QRWildlife_FogleechSwarm.cpp:34`
     `Survival->ApplyDamage(BleedDamagePerSecond * DeltaTime);` -> `Survival->DrainHealth(BleedDamagePerSecond * DeltaTime);`
   - `QuietRiftEnigma/Private/Flora/QRFlora_CinderThorn.cpp:26` is a single prick on
     harvest, not a per-frame drain. Either move it to `DrainHealth` as agreed, or keep
     `ApplyDamage` (one hit cue is reasonable there) and record the deviation in the
     agreed file. Opus's call; I accept either.

## Non-blocking (fix now or log as follow-up)

2. `QRCharacter.cpp` Tick, `if (bIsSprinting && !CanSprint()) StopSprint();` runs on
   every instance. On a simulated proxy `StopSprint` calls `Server_SetSprinting` from a
   non-owning client (dropped with a "no owning connection" warning). Co-op only. Fix:
   `if (bIsSprinting && !CanSprint() && (IsLocallyControlled() || HasAuthority())) StopSprint();`
3. `QRWildlifeActor.cpp:321` now passes `EQRInjuryType::Bleeding` where the legacy call
   passed none. Not in the agreed list. It only produces a bleed at >= 8 HP per hit
   (`BleedInjuryMinDamage`), so it is consistent with raiders; note it in the agreed
   file as an intended change, or pass `EQRInjuryType::None` to keep old behaviour.
4. `ApplyMedicine`: a suture only counts as used when a bleed exists (agreed text reads
   "any bleed + heal"). Behaviour is sensible (item is kept when there is nothing to
   treat); just make the agreed file match.

## Checked and fine

- **Nothing else dropped.** P1+M3, P2, P3 (filter SFX, `LastObservedHealth` gone), P3b
  option (a), P4+P5, P6+M7, M1, P7+M4, P8+M5, P9+M6, P10, P11+P12, P13 (both docs), P14,
  P15, P16, G2, G5, G6, G7 are all present.
- **Removed symbols.** `AQRCharacter::HandleHealthChanged` declaration, definition and
  binding are all gone (the remaining `HandleHealthChanged` hits are
  `UQRVitalsHUDWidget`'s own). `LastObservedHealth`: zero references. `QRGameSettings`:
  zero references in `Source/` or `Config/`.
- **UHT / compile.** `PreDamageFilter` is a plain non-UPROPERTY `TFunction` member
  (legal on a UCLASS). `ApplyDamage(..., AActor* DamageCauser = nullptr)` is a legal
  UFUNCTION default. `UsesAmmo()` inline `BlueprintPure const` is legal.
  `Landed(const FHitResult&)` matches `ACharacter`. `QRCheatManager.cpp` includes
  `QRGameMode.h`; `QRDamage`/`QRAdvanceTime` are declared `UFUNCTION(Exec)`.
  `DetectVault` declaration matches the definition. `AddInjury`, `DrainHealth`,
  `NotifyHUD`, `ForgetInstance`, `AdvanceWorldTime`, `PendingTimeSkipSeconds` and the
  FPView state members are all declared. All existing two-arg and one-arg `ApplyDamage`
  callers still compile.
- **PreDamageFilter.** Captures a `TWeakObjectPtr`, falls through to `Amount` when
  stale. The filter never calls back into `ApplyDamage` (it only adjusts `ShieldHP` and
  plays a cue), so no re-entrancy. Null causer is unblockable as agreed.
- **ConsumeInstance / ForgetInstance at 0.** Instance is removed from
  Items/HandSlot/OffhandSlot before the hotbar is cleared; `Held` stays a valid pointer
  for the `IsValid()` check; `ForgetInstance` re-syncs the hand when the active slot
  was cleared.
- **FPView.** State is no longer read back from the camera, so the `offset/k`
  accumulation is gone. The capsule half-height delta is folded into `CurrentEyeZ`, so
  crouch eases; first frame is guarded by `LastCapsuleHalfHeight = -1`.
- **Vault.** `Vz = sqrt(2g(h+25))` floored at `VaultLaunchUp`; forward speed is derived
  from rise time so the capsule clears the top before reaching the face. Worst-case
  fall-back speed (~590 cm/s at h = 150) is under `FallDamageMinSpeed`, so a failed
  vault cannot cause fall damage. Still needs the agreed playtest.
- **CanFire / UsesAmmo.** Melee and Shield bypass the ammo check only; cooldown and
  reload gates still apply.
- **AdvanceWorldTime.** Folded into one Tick step; the pending value is consumed once.
  Player vitals and spoilage do not jump, which is acceptable for a cheat.
- **IMC reuse.** `FindObject` on the character outer, re-adds the existing context and
  returns before any `NewObject`, so the same-name in-place reconstruct is gone.

Limits: not compiled; LFS assets not inspectable; vault and camera feel need a playtest.
