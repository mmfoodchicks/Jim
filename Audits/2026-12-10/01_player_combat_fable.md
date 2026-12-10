# Slice 1: Player & Combat (Fable second review)

**Reviewer:** Fable (second pass, independent check of `01_player_combat_opus.md`)
**Date:** 2026-12-10
**Method:** every cited file:line opened and traced; "zero callers" claims re-grepped
across `Source/`; math redone by hand. Static only (no compile, no editor; `.uasset`
files are LFS pointers and could not be opened).
Paths relative to `QuietRiftEnigma/Source/` unless noted.

Verdict key: AGREE / AGREE-WITH-CHANGE / DISAGREE / NEEDS-INFO.

---

## Part A: Defects

### P1: AGREE
Traced `QRFPViewComponent.cpp:137-225`. `FInterpTo(cur, T, dt, s)` = `cur + (T-cur)*clamp(dt*s,0,1)`.
- Z: `:139` reads the camera's current Z (which already holds last frame's ADS Z and bob),
  then `:161` and `:179` add again, `:225` writes back. Recurrence `z' = z + (T-z)k + A`,
  fixed point `T + A/k`. Confirmed.
- Y/X: `:146-147` read back, `:151-152` interp toward the ADS target only, `:210-211` and
  `:180` add lean/bob, written back. Same recurrence.
- Numbers check out with header defaults (`MaxLeanOffsetY` 22, `MaxLeanOffsetX` 3,
  `ADSInterpSpeed` 12, `CrouchInterpSpeed` 8, `ADSCameraOffset.Z` -2): 110 cm / 220 cm lean,
  -15 cm lean X, -15 / -30 cm ADS Z.
- One overstatement: bob is oscillating, so its gain is not the DC gain 1/k. At 60 fps and
  ~2.8 Hz I get roughly 3x with phase lag, not 7.5x. Still amplified and frame-rate dependent.
- Extra consequence Opus did not list: `QRCharacter.cpp:865` starts the fire trace at the
  camera's world location, so the runaway lean also moves the shot origin ~1 m sideways
  (shooting around or through cover).

Fix is right. Two details: seed `CurrentEyeZ` in `SetCameraTarget` (`:36-43`) as well as
`BeginPlay`; and keep the existing behaviour that standing Z targets `StandingEyeHeight` (64),
not the constructor's 60 (`QRCharacter.cpp:74`). No replication or save impact.

### P2: AGREE-WITH-CHANGE
`Rest(` has no caller outside its own definition and header (re-grepped). Fatigue starts at
100, `IsExhausted` is `<= 10`, drain 0.005/s, x3 sprinting: 5 h / 1.67 h. Confirmed.
NPCs are unaffected (`QRNPCActor.cpp:51-53` zeroes the drains).

Changes:
- Gate regen on horizontal speed only. `bIsSprinting` stays true while Shift is held and the
  player is standing still, so "not sprinting AND slow" would block regen for no reason. By
  the same logic, apply the x3 sprint drain only when actually moving.
- State explicitly that regen replaces the drain while idle (not regen minus drain).
- The component ticks at 1 Hz (`:14`), so the speed test is a 1 s sample. Fine, but say so.
- `GetOwner()->GetVelocity()` needs no new include and no module dependency. Good.

### P3: AGREE-WITH-CHANGE
Confirmed: `:82` goes through `ApplyDamage`, `:159` applies armour, `:161` broadcasts, and
`QRCharacter.cpp:202` binds `HandleHealthChanged`, which plays the hit SFX on any drop.

Changes:
- Per-frame damage sources already call `ApplyDamage(x * DeltaTime)`
  (`QRRemnantSite.cpp:152`, `Wildlife/QRWildlife_FogleechSwarm.cpp:34`). Today they fire the
  hit SFX every frame. Moving the SFX into the damage filter keeps that bug. Either route
  those sources through `DrainHealth` too, or rate-limit the SFX (about 0.4 s) in the filter.
- `DrainHealth` must early-out on `bIsDead` and call `TriggerDeath` exactly like
  `ApplyDamage`. Mark it `BlueprintAuthorityOnly` to match.
- After the move, `LastObservedHealth` is dead state. Remove it (also in `Revive`, `:1881`).

### P3b: AGREE-WITH-CHANGE, option (a)
Confirmed that the player's shield logic lives only in `TakeDamage` (`QRCharacter.cpp:1822-1840`)
and that weapons call `Survival->ApplyDamage` directly whenever the target has a survival
component (`QRWeaponComponent.cpp:334-336`, `:482-484`).

Corrections to the evidence list:
- `QRNPCActor.cpp:88` is the NPC's own `TakeDamage` override feeding its own survival
  component. It is not a damage source against the player and does not skip any shield.
- `QRRaidPartyAI.cpp` is in `QuietRiftEnigma/Private/`, not `QRColonyAI/`.
- Raiders attack in melee (`QRRaidPartyAI.cpp:175-193`), not gunfire. The consequence holds
  (a raised shield does nothing against raiders), the wording does not.
- Wildlife driven by `QRWildlifeAIController.cpp:297` and the three species using
  `UGameplayStatics::ApplyDamage` already reach `TakeDamage`, so the shield works there today.

Why (a) over (b):
- (b) loses the injury type. `AQRCharacter::TakeDamage` hardcodes Bleeding (`:1844`) and
  `AQRNPCActor::TakeDamage` passes none, so poison/cryo/EMP ammo from `ResolveAmmoEffect`
  would stop working on anything with a survival component.
- (b) changes NPC damage flow as a side effect; (a) is opt-in per owner.
- (a) respects the module direction: the `TFunction` lives in QRSurvival, the game module
  installs it. No upward include.

Required details for (a):
- `ApplyDamage` is a `BlueprintCallable` UFUNCTION (`QRSurvivalComponent.h:154-155`). An
  `AActor* DamageCauser = nullptr` default is accepted by UHT. Keep the `TFunction` a plain
  non-UPROPERTY member and capture a `TWeakObjectPtr` to the character, not raw `this`.
- Run the filter before armour, and only in `ApplyDamage`, never in `DrainHealth`.
- `TakeDamage` must pass `DamageCauser` through and drop its own shield block, or frontal
  hits get reduced twice.
- Do not pass a causer from ambient/DoT sources (remnant site, fogleech, cinder thorn). A
  frontal test against a zone centre is meaningless; with a null causer the current code
  treats the hit as frontal (`:1826`), so the filter should treat null causer as unblockable.
- The shield test reads `FPView->IsADS()`, which is local state. Fine for single-player;
  note it as a co-op follow-up.

### P4: AGREE
`GetMovementSpeedMultiplier` appears only in its header and definition. Fix belongs to P5.

### P5: AGREE-WITH-CHANGE
Confirmed `QRCharacter.cpp:446-454` writes walk speed on an encumbrance flip regardless of
`bIsSprinting`, and nothing re-checks `CanSprint()` after `StartSprint` (`:672-685`).

Change: "apply the crouch multiplier the same way" does nothing if it only touches
`MaxWalkSpeed`. The movement component uses `MaxWalkSpeedCrouched` while crouched
(`:144`, `:196`), so `RefreshMovementSpeed()` must set both. Also note the multiplier floor
(0.5) times encumbrance (0.5) gives 0.25x walk speed; confirm that is intended.
`StopSprint()` already sends the server RPC, so the tick check is co-op safe.

### P6: AGREE-WITH-CHANGE
Confirmed `QRSurvivalComponent.cpp:233` decrements and `QRCharacter.cpp:1471-1475` never
removes. `UQRItemInstance::IsValid()` requires `Quantity > 0` (`QRItemInstance.h:69`), so the
ghost is inert but still occupies its grid cells and hand slot.

Correction: it does not add weight. `GetCurrentWeightKg` multiplies by `Quantity`
(`QRInventoryComponent.cpp:388-407`).

Changes:
- `ConsumeInstance` lives in QRItems and cannot see the hotbar (game module). The caller
  must also clear the hotbar slot the way `DropActiveItem` does
  (`QRHotbarComponent.cpp:177-181`), or the slot keeps pointing at a removed instance.
- When the hand slot empties, set `HandsSlotState = Empty` as `TryRemoveItem` does (`:230`).
- Make `ConsumeFood` return bool so a rejected call (null definition) does not eat the item.
- `ConsumeFood` no longer decrementing is safe: its only caller is `QRCharacter.cpp:1472`.

### P7: AGREE
`Multicast_PlayFireFX_Implementation` (`:633-757`) never reads `WeaponType`, and melee and
shields do go through `TryFireFromTrace` (`:572`). `WeaponType` is replicated (`:94`), so the
multicast can branch on it. One correction: the fallback tracer only draws on a hit beyond
150 cm (`:706-712`), so melee rarely shows it; the flash, light and gunshot are the real
problem. See "Missed" for the unrooted static sound cache at `:739`.

### P8: AGREE-WITH-CHANGE
`ConfigureForWeaponId` never assigns `MagazineCapacity` or `ReloadTimeSeconds` (header
defaults 10 and 3.0). The table matches the CSV row for row. I also ran all 45 `WPN_` ids
found in data and scripts through the branch order; none is misclassified.

Changes:
- Pump shotgun: CSV `ReloadS` 0.8 is per shell. A plain `ReloadTimeSeconds = 0.8` gives a
  full 6-shell reload in 0.8 s. Use 0.8 x shells missing, or 4.8 s flat until per-shell
  reload exists.
- Pump damage: the CSV has no pellet column, so 16 may be per pellet or per shot. 16 x 8 =
  128 at point-blank would out-damage the bolt sniper (120). Keep 12 x 8 until the user
  confirms.
- Melee/shield "Mag 0" needs a `CanFire()` bypass for those weapon types in the same
  change. Otherwise `FinishReload` clamps ammo to 0 (`:417`) and the weapon reads Empty the
  moment unlimited ammo is turned off.
- The shield branch (`:230-246`) never calls `Apply`, so `FireMode`, `RecoilPitch` and
  `EffectiveRangeMeters` are inherited from the previously held weapon. Fix while here.

### P9: AGREE-WITH-CHANGE
Confirmed. The player capsule is the engine default (no `InitCapsuleSize` in
`QRCharacter.cpp`), so the trace at `ActorLoc` (`:74`) sits 88 cm above the feet. Apex is
480^2 / (2 x 980) = 117.6 cm with `DefaultGravityZ=-980`.

Corrections and changes:
- The dead band is effectively 55-88 cm, not 35-88: `MaxStepHeight` is 55
  (`QRCharacter.cpp:140`), so lower obstacles are simply walked up. Put the second trace just
  above step height, not at 40 cm, or Space next to a kerb vaults instead of jumping.
- Fixing the apex is not enough. Launch is 420 cm/s forward with XY override (`:47-48`) and
  the obstacle face is at most 56 cm ahead of the capsule surface, so the capsule reaches the
  face in about 0.13 s, when it has risen only about 55 cm. Taller obstacles are hit in the
  face first and the rest depends on air control. Scale the forward speed down with obstacle
  height (or delay it) so the rise completes first. Needs a playtest either way.
- `DetectVault` computes and validates `LandSpot` (`:113-129`), and `TryVault` throws it
  away (`:43-48`). Worth noting if the launch approach keeps misbehaving.

### P10: AGREE
`Apply` runs from `QRCharacter.cpp:216` and `:575`, and both `NewObject` calls use the same
outer and name (`QRInputDefaults.cpp:57`). The action objects are guarded by null checks, the
context is not. I could not confirm the "logs noise" part statically; the in-place
re-construction while the subsystem holds the pointer is real. Simplest safe form: if
`FindObject` returns an existing context, reuse it untouched and skip the rebuild.

### P11: AGREE
`GetBiomeAt` returns the bare `MacroBiome` name (`QRWorldGenSubsystem.cpp:466-469`); the
seeder writes `Biome.<Name>` (`Tools/EditorScripts/qr_seed_biome_profiles.py:88`, `:356`);
`ApplyBiomeProfile` stores that tag (`QRCharacter.cpp:1918`). They never compare equal.
It is slightly worse than stated: biomes with no `BP_<name>` asset (`HazardBelt`,
sub-biomes) retry a failing `LoadObject` every second, which logs a warning each time.
The fix covers that as long as `LastPolledCellBiome` is updated before the load attempt.

### P12: AGREE
Confirmed at `QRCharacter.cpp:1959-1976`. Straightforward refactor.

### P13: AGREE-WITH-CHANGE
Half the claim is wrong. `QRSetHealth 0` does kill: `TickInjuries` ends with an
unconditional `if (Health <= 0.0f && !bIsDead) TriggerDeath();`
(`QRSurvivalComponent.cpp:108`), and it runs every 1 s tick. Death is delayed by up to a
second, not missing. What is true: no `OnHealthChanged` broadcast, and
`LastObservedHealth` goes stale.
The doc half is right: `QR.Damage` and `QR.AdvanceTime` appear in
`SYSTEM_COHESION_AUDIT.md:223,225` and `MANUAL_EDITOR_TASKS.md:252` and exist nowhere in
`Source/`. Fix both docs, not only the first. Keep the fix, drop the "doesn't kill" wording.

### P14: AGREE-WITH-CHANGE
Math confirmed at `QRPlayerAnimInstance.cpp:42`. Do not use
`UKismetAnimationLibrary::CalculateDirection`: it lives in `AnimGraphRuntime`, which is not
in `QuietRiftEnigma.Build.cs`, so it would fail to link. Use inline atan2 in degrees. The
value range changes from [-1, 1] to [-180, 180]; nothing else in C++ reads `Direction`.

### P15: AGREE-WITH-CHANGE
Confirmed at `:279-289`. Durations check out: 24 h / 1200 s = 0.02 game-h per second, so
6 h = 300 s, giving 30 HP (Minor) and 90 HP (Severe).

Change: put the bleed threshold inside `UQRSurvivalComponent::ApplyDamage`, not only at
`QRCharacter.cpp:1844`. Weapons (`QRWeaponComponent.cpp:326`, `:442`) and raiders
(`QRRaidPartyAI.cpp:191`) also pass Bleeding on every hit, including each shotgun pellet.
`ActiveInjuries` is replicated and saved, so recomputing DPS in place needs no save bump.

### P16: AGREE-WITH-CHANGE
No reader of `UQRGameSettings` outside its own two files. But do not make it the home of
the creative-mode flag: that flag is per save (G9), and a `DefaultConfig` developer-settings
object is per project. `UQRCoreSettings` already exists and is read
(`QRSurvivalComponent.cpp:89`). Delete `UQRGameSettings` (it duplicates the survival
component's defaults and misleads designers), or wire its values; do not leave it half-used.

---

## Part B: Gaps

### G1: AGREE-WITH-CHANGE
`DrinkWater` has no caller, and no water item exists in data or scripts. Math holds:
(80 - 10) / 0.015 = 78 min, then 100 / 0.4 = about 4 min.
Changes:
- The proposal leans on `WaterContentML`, but no script or C++ ever sets `FoodStats` (see
  Missed M1). Water items need a seeder that writes those fields.
- Raw water carries a 25% Infection roll, and a Minor infection deals 0.05 x 2400 s =
  120 HP with no health regen in the game (see M2). G1 must not ship before G5.
- No water volume or swimming code exists anywhere in `Source/`, so "interact at water
  surfaces" needs a detection method decided first.
- The recipe + tech-node mirror rule applies to all three new ids in the same commit.

### G2: AGREE
`OxygenDrainPerSecond` has no writer and `RefillOxygen` no caller. Same caveat as G1 for
the underwater half; the biome-profile half can land alone.

### G3: AGREE (park pending user call)
`CoreTemperature` is only read and saved. Agree it needs a design decision.

### G4: AGREE-WITH-CHANGE
All eight "zero external users" re-grepped: zero each. The CSV `AmmoId` column matches the
proposed mapping.
Changes:
- "Default `LoadedAmmo = MagazineCapacity` on load" cannot work as written: the item
  instance does not know its capacity (that is set per id on equip). Use a sentinel
  (-1 = fill on first equip).
- Per the save extension rule, the field goes through `FQRSaveSnapshot` capture/apply with a
  version bump and migration step.
- `bUnlimitedAmmo` also defaults to true in the header (`QRWeaponComponent.h:124`); flip it
  with the character-side force.

### G5: AGREE-WITH-CHANGE
The evidence is wrong: medicine items exist and drop today. `qr_seed_drop_items.py:36,74-75`
seeds `MED_ANTIBIOTIC`, `MED_BANDAGE`, `MED_BLOOD_BAG`, `MED_NULLMINT`, `MED_SUTURE_KIT` as
Medicine, `QRWorldGenSpawner.cpp:124-128` puts them in loot, and `MED_PAINKILLERS` has a
recipe. So the `:1477` branch is reachable; every one of them heals a flat 25 HP.
Reuse those ids (bandage for Bleeding, antibiotic for Infection, suture kit for severe
bleeding), add only `MED_SPLINT` and `MED_ANTITOXIN`, and bring the existing ones into
`DT_Items_Master.csv` and the recipe/tech tables, where they are currently missing.

### G6: AGREE
No `Landed` override exists. 1000 cm/s is a 5.1 m drop; a vault launch tops out near
480-600 cm/s on landing, so vaulting will not trip it.

### G7: AGREE
Depends on P3b (a). `ShieldHP` needs replication next to `ShieldMaxHP` if the HUD shows it.

### G8: AGREE (park)

### G9: AGREE
With the P16 caveat: the flag lives in the save header and on the game state, not in
developer settings. Adding it to the header is a save version bump.

---

## Missed by Opus (within the cited files)

- **M1 [high, static evidence only]: food probably restores nothing.**
  `QRItems/Public/QRItemDefinition.h:16-22` defaults `CaloriesRaw`, `CaloriesCooked` and
  `WaterContentML` to 0, and nothing in `Tools/` or `Source/` ever sets `FoodStats`
  (grep for calor / food_stats / water_content finds no writer). The 15 food assets are LFS
  pointers whose sizes differ only by id length (2090-2140 bytes), consistent with no
  per-item data. If so, `ConsumeFood` (`QRSurvivalComponent.cpp:214-216`) adds zero hunger
  and zero thirst, and the player starves about 2.5 h in regardless of eating. Needs one
  look at any `FOD_` asset in the editor to confirm. This also undercuts G1's claim that food
  `WaterContentML` is the current thirst source.
- **M2 [medium]: Infection and Toxin are close to guaranteed deaths.**
  `QRSurvivalComponent.cpp:298-299`: Infection 0.05/s for 48 game-h = 2400 s = 120 HP;
  Toxin 0.2/s for 400 s = 80 HP. There is no passive health regen, and the only player
  heal is the flat +25 medicine. Spoiled food always infects (`:226-229`).
- **M3 [medium]: crouch camera pop.** `QRFPViewComponent.cpp:137-140` eases the camera's
  relative Z from 64 to 30, but the camera is attached to the capsule
  (`QRCharacter.cpp:73`), whose centre snaps down by the half-height change (88 to the
  engine default 40, i.e. 48 cm) on the frame crouch starts. Expect an instant 48 cm drop
  followed by the eased 34 cm. Fold a compensating offset into the P1 rewrite.
- **M4 [low]: unrooted static sound cache.** `QRWeaponComponent.cpp:739-751` keeps the
  fallback cue in a `static USoundBase*` with no GC root. After a level change or GC the
  pointer can dangle and `:753-755` plays through it. Use a `TWeakObjectPtr` or reload.
- **M5 [low]: shield inherits the previous weapon's fire mode, recoil and range.**
  `QRWeaponComponent.cpp:124-132` resets only some fields and the shield branch
  (`:230-246`) skips `Apply`. Swapping SMG to shield gives a full-auto bash with camera
  kick (`QRCharacter.cpp:890`). Listed under P8.
- **M6 [low]: vault ignores thin obstacles.** `QRVaultComponent.cpp:91-94` drops the top
  trace 38 cm (radius + 4) past the hit face. A wall or fence thinner than that is missed,
  the trace lands on the ground behind it, and the height test at `:109` rejects the vault.
- **M7 [low]: drop removes the wrong stack.** `QRHotbarComponent.cpp:175` drops the held
  item via `TryRemoveItem(id, qty)`, which drains loose grid stacks before the held one
  (`QRInventoryComponent.cpp:199-218`). With a second stack of the same id in the pack, the
  held instance survives and the pack stack shrinks. Use P6's `ConsumeInstance` here too.
- **M8 [low]: `ConsumeFood` hardcodes 2200 kcal** (`QRSurvivalComponent.cpp:215`) although
  `QRValidationSubsystem.cpp:80` says it normalises against `BaseDailyCalorieNeed`.

---

## Overall verdict

**AGREE AFTER FIXES.** No finding is rejected outright.

- Change requested before implementation: P2, P3, P3b (option a), P5, P6, P8, P9, P13,
  P14, P15, P16, G1, G4, G5.
- Agreed as written: P1, P4, P7, P10, P11, P12, G2, G3, G6, G7, G8, G9.
- Evidence corrections Opus should accept: P3b caller list (NPC actor entry, raid AI path,
  "gunfire"), P6 weight claim, P9 dead band, P13 "doesn't kill", G5 "no medicine items".
- Confirm M1 in the editor before ordering the work; if true it outranks everything except P1.
