# Slice 1: Player & Combat (Opus pass)

**Reviewer:** Opus (first pass)
**Date:** 2026-12-10
**Branch:** `claude/unreal-cpp-blueprint-catchup-nGaRb` @ 2579502d
**Process:** Opus audits and writes this file. One Fable reviewer then writes
`01_player_combat_fable.md` with a verdict on every item. Only findings both
reviewers agree on get implemented. Disagreements get a joint fix before any
code changes.

**Scope read in full:**
- QRCharacter.h/.cpp
- QRSurvivalComponent.h/.cpp
- QRWeaponComponent.cpp
- QRFPViewComponent.cpp/.h
- QRVaultComponent.cpp/.h
- QRHotbarComponent.cpp
- QRInputDefaults.cpp
- QRCheatManager.cpp
- QRGameState.cpp
- QRPlayerAnimInstance.cpp
- QRReloadFinishNotify.cpp
- Config/DefaultInput.ini
- QRGameSettings.h
- Inventory: TryRemoveItem and broadcast paths
- Data: DT_ArmoryWeapons.csv, DT_Items_Master.csv

Paths are relative to `QuietRiftEnigma/Source/`.

**Severity scale:**
- **high**: breaks the core loop or is visibly broken every session.
- **medium**: wrong behaviour the player will hit.
- **low**: polish or latent.

**Co-op:** the user chose single-player first. Co-op-only consequences are
noted but not fixed.

---

## Part A: Defects (code does the wrong thing)

### P1 [high] First-person camera offsets accumulate every frame
- **Where:** `QuietRiftEnigma/Private/QRFPViewComponent.cpp:139-225`
- **Evidence:**
  - Eye Z interpolates from the camera's *current* relative Z (`:139`).
    Then `ADSCameraOffset.Z` (`:161`) and `BobZ` (`:179`) are added on top,
    and the result is written back (`:225`).
  - X/Y do the same thing. `CurOffset` is read back from the camera
    (`:146-147`) and interpolated toward the ADS target (`:151-152`). Lean
    `EffectiveLean*MaxLeanOffsetY` (`:210`), lean X (`:211`) and bob Y are
    then added and written back.
  - Next frame those additions are part of `CurOffset`, so they compound.
- **Math:** with k = dt·speed, the steady state of
  `y ← y + (T−y)·k + L` is `y = T + L/k`.
  - Full lean, ADS speed 12:
    - 60 fps (k=0.2): Y ≈ 22/0.2 = **110 cm**, not 22 cm.
    - 120 fps: **220 cm**.
  - Lean X (3 cm): −15 cm at 60 fps.
  - ADS Z (−2 cm), crouch speed 8: −15 cm at 60 fps, −30 cm at 120 fps.
  - Head-bob is amplified the same way. Its amplitude also becomes
    frame-rate dependent.
- **Consequences:**
  - The wall clamp trace only reaches `MaxLeanOffsetY+6 = 28 cm` (`:73`).
    The camera therefore leans ~1 m and clips through walls, which lets the
    player see through them.
  - Everything changes with frame rate.
- **Fix:**
  - Hold smoothed state in members: `CurrentEyeZ`, `CurrentADSOffset`
    (FVector) and the existing `CurrentLean`/`SmoothedLeanClamp`.
  - Rebuild every frame from the base, never reading the camera back:
    `RelLoc = Base(X,Y) + CurrentADSOffset + bob + lean`, with
    `Z = CurrentEyeZ + CurrentADSOffset.Z + bobZ`.
  - Seed `CurrentEyeZ` from `BaseCameraRelLocation.Z` in BeginPlay.
- **Size:** S, one function.

### P2 [high] Fatigue never recovers, so the player ends up permanently exhausted
- **Where:**
  - `QRSurvival/Private/QRSurvivalComponent.cpp:52-53` (drain only)
  - `:274-277` (`Rest()`)
- **Evidence:**
  - `Rest()` has **zero callers** in the repo (grep).
  - Fatigue only ever drains: 0.005/s, ×3 while sprinting.
- **Math:** `IsExhausted()` is `Fatigue <= 10`. 90 / 0.005 = 18,000 s
  (**5 h**) walking, or **1.67 h** sprinting.
- **Consequence:** after that the player can't sprint
  (`GetMovementSpeedMultiplier` / `CanSprint`), takes −0.05 HP/s forever,
  and wears the Exhausted tag. The only way out is death (Revive refills).
- **Fix:**
  - Passive recovery in `DrainNeeds`. When the owner is not sprinting and
    horizontal speed is below ~10 cm/s, regenerate `FatigueIdleRegenPerSecond`
    (UPROPERTY, ~0.05/s, so idle takes ~30 min from empty to full). Crouched
    idle doubles it.
  - Sleep/bed interaction calling `Rest(hours)` is deferred to slice 2,
    where build pieces live.
  - The owner speed query mirrors the existing `QueryOwnerIsSprinting()`
    reflection pattern. QRSurvival can't see AQRCharacter, so use
    `GetOwner()->GetVelocity()`.
- **Size:** S.

### P3 [medium] Starvation, thirst, suffocation and temperature damage are armour-mitigated, and the hit SFX plays every second
- **Where:**
  - `QRSurvivalComponent.cpp:82` calls `ApplyDamage(Dmg)`.
  - `ApplyDamage` multiplies by `(1-ArmourDamageReduction)` (`:159`) and
    broadcasts `OnHealthChanged` (`:161`).
  - `QRCharacter.cpp:1805-1812`: `HandleHealthChanged` plays
    `QRUISound::PlayHitImpact` on any drop.
- **Consequences:**
  - Body armour (up to 95%) makes the player nearly immune to starving or
    suffocating.
  - The hit-impact sound plays once a second while starving or suffocating.
- **Fix:**
  - Add `UQRSurvivalComponent::DrainHealth(float)`: no armour, broadcasts,
    death check. `ApplyNeedDamage` uses it.
  - Move the hit SFX from `HandleHealthChanged` to the real-hit path (see
    P3b): `AQRCharacter::TakeDamage`, plus the damage filter for direct
    callers.
- **Size:** S.

### P3b [medium] The raised shield only blocks damage that goes through `AQRCharacter::TakeDamage`. Most damage sources skip it.
- **Where:** shield logic is at `QRCharacter.cpp:1822-1840`. These callers
  hit `Survival->ApplyDamage` directly:
  - `QRCombatThreat/Private/QRWeaponComponent.cpp:336`, `:484`: player and
    NPC weapons
  - `QRColonyAI/.../QRRaidPartyAI.cpp:191`: raiders
  - `QuietRiftEnigma/Private/QRWildlifeActor.cpp:321`: legacy wildlife
  - `QRFlora_CinderThorn.cpp:26`
  - `QRWildlife_FogleechSwarm.cpp:34`
  - `QRRemnantSite.cpp:152`
  - `QRNPCActor.cpp:88`
- **Consequence:** a raised shield does nothing against raider gunfire, the
  main thing a shield is for.
- **Fix (two options):**
  - **(a)** Add an optional `AActor* DamageCauser = nullptr` param to
    `ApplyDamage` and a native `TFunction<float(float, AActor*)>
    PreDamageFilter` on the survival component. AQRCharacter installs its
    shield + hit-SFX logic there. Each call site above passes its causer.
    `TakeDamage` drops its own shield copy so damage isn't blocked twice.
  - **(b)** Route all of those callers through
    `UGameplayStatics::ApplyDamage` so they hit `TakeDamage`.
  - Opus prefers **(a)**. It is smaller, keeps the injury-type argument
    (TakeDamage hardcodes Bleeding), and doesn't touch every NPC's
    TakeDamage override.
- **Size:** M, about 8 call sites.

### P4 [medium] Injury and exhaustion slowdown is computed but never applied
- **Where:** `QRSurvivalComponent.cpp:351-369` `GetMovementSpeedMultiplier()`
  has **zero callers**.
- **Consequence:** a broken leg (0.55–0.75), severe bleeding (0.85),
  exhaustion (0.75) and suffocation (0.7) never slow the player.
- **Fix:** see P5.
- **Size:** S.

### P5 [low] Encumbrance tick overwrites the sprint speed, and a blocked sprint never ends
- **Where:**
  - `QRCharacter.cpp:446-454`: on an encumbrance *flip* it sets
    `MaxWalkSpeed = bOver ? Walk*0.5 : Walk`. A sprinting player drops to
    walk speed while `bIsSprinting` stays true.
  - `SetSprinting` (`:699-704`) is the only other writer.
  - Nothing cancels sprint when `CanSprint()` turns false mid-sprint.
- **Fix:**
  - One `RefreshMovementSpeed()`:
    `(bIsSprinting ? Sprint : Walk) × (bOver ? 0.5 : 1) × Survival->GetMovementSpeedMultiplier()`.
  - Call it from `SetSprinting`, the encumbrance flip, and a 0.25 s tick
    throttle so injury changes apply.
  - In that tick, `if (bIsSprinting && !CanSprint()) StopSprint();`.
  - Apply the crouch speed multiplier the same way.
- **Size:** S.

### P6 [medium] Eating leaves a zero-quantity "ghost" food item in the inventory
- **Where:**
  - `QRSurvivalComponent.cpp:191-232`: `ConsumeFood` does
    `--FoodItem->Quantity` and its comment says "caller is responsible for
    removing the instance when Quantity == 0".
  - `QRCharacter.cpp:1471-1474`: the caller doesn't remove it ("we trust the
    API"). Medicine uses `TryRemoveItem` (`:1479`).
- **Consequences:**
  - A qty-0 instance stays in HandSlot/Items: visible, still held, uneatable
    (`:194` guard), and it never broadcasts `OnInventoryChanged`.
  - It also counts toward weight and slot usage, and gets saved.
- **Fix:** a new `UQRInventoryComponent::ConsumeInstance(UQRItemInstance*,
  int32 Qty=1)`. It decrements the instance, removes it from
  Items/HandSlot/Offhand at ≤0, and broadcasts. `ConsumeFood` stops
  decrementing (it only applies stats). DoUseHeld calls
  `Inventory->ConsumeInstance(Held)`. Medicine uses the same call, so it
  removes the held instance, not "any instance with this id".
- **Size:** S.

### P7 [medium] Melee, bow, sling and shield attacks fire the gunshot sound, a muzzle flash and a tracer
- **Where:** `QRCombatThreat/Private/QRWeaponComponent.cpp:633-757`
  `Multicast_PlayFireFX_Implementation` ignores `WeaponType`. Melee and bows
  get:
  - the fallback flash sphere plus a 3000-intensity point light (`:681-704`)
  - a tracer mesh (`:706+`)
  - `Gunshot_7-1_Cue` (`:739-756`)
- **Fix:**
  - Branch on `WeaponType`:
    - Ranged: unchanged.
    - Bow: no flash or light, keep a faint tracer (arrow streak), play a
      bow cue if `FireSound` is set, otherwise a quiet whoosh fallback.
    - Melee/Shield: no flash, light or tracer, whoosh only. Keep the impact
      puff on hit.
  - Fallback cue: pick a non-gunshot cue from `Free_Sounds_Pack` if one
    exists (to verify), otherwise play nothing.
- **Size:** S.

### P8 [medium] Weapon stats drift from the data table, and magazine size and reload time are never set per weapon
- **Where:** `QRWeaponComponent.cpp:119-240` `ConfigureForWeaponId`
- **Evidence:** it never assigns `MagazineCapacity` (header default 10) or
  `ReloadTimeSeconds` (default 3), so every gun has a 10-round mag and a 3 s
  reload. It also disagrees with `Content/QuietRift/Data/DT_ArmoryWeapons.csv`:

  | Weapon | C++ RPM | CSV RPM | C++ dmg | CSV dmg | CSV mag | CSV reload |
  |---|---|---|---|---|---|---|
  | SMG | 900 | 750 | 28 | 28 | 30 | 2.1 |
  | Carbine | 500 | 650 | 44 | 44 | 30 | 2.4 |
  | Pump | 90 | 90 | 12×8 | 16×(pellets) | 6 | 0.8/shell |
  | Pistol | 360 | 360 | 38 | 38 | 15 | 1.7 |
  | DMR | 240 | 240 | 72 | 72 | 20 | 2.8 |
  | Bolt sniper | 40 | 40 | 120 | 120 | 5 | 3.2 |
  | Longrange | 35 | 35 | 150 | 150 | 5 | 3.4 |

- **Fix:**
  - Extend the `Apply` lambda with `Mag` and `ReloadS`, and use the CSV as
    canon for RPM, damage, magazine and reload.
  - Bows, slings and crossbows get Mag 1 and a reload equal to the draw
    (~0.6–1.2 s).
  - Melee and shields: Mag 0 / unlimited. Melee must never gate on ammo; see
    G4.
  - Reading the DataTable at runtime is deferred. It needs a row struct, and
    the CSV's column set has to be verified against the struct first.
- **Size:** S.

### P9 [low] Vault can't see low obstacles, and the launch can't clear tall ones
- **Where:**
  - `QuietRiftEnigma/Private/QRVaultComponent.cpp:73-79`: the forward trace
    starts at `ActorLoc` (capsule centre, ~88 cm above the feet).
  - `QRVaultComponent.h`: Min 35 / Max 140 / LaunchUp 480.
- **Consequences:**
  - Obstacles from **35–88 cm**, the classic vault height (crates,
    sandbags, low walls), are never hit, so vault never triggers on them.
  - The apex is `480²/(2·980) = 117.6 cm`, so 118–140 cm obstacles are
    accepted but can't be cleared.
- **Fix:**
  - Add a second forward trace at `FeetZ + VaultMinObstacleHeight + 5` and
    take the nearer hit.
  - Compute launch Vz per obstacle as `sqrt(2·g·(ObstacleHeight + 25))`,
    clamped to a max. Keep `VaultLaunchUp` as the floor so existing feel
    holds on mid-height objects.
- **Size:** S.

### P10 [low] The input mapping context is built twice under the same object name
- **Where:** `QuietRiftEnigma/Private/QRInputDefaults.cpp:57`
  `NewObject<UInputMappingContext>(Character, "IMC_QR_Runtime")`. `Apply`
  runs from `QRCharacter.cpp:216` (BeginPlay) and `:575`
  (SetupPlayerInputComponent).
- **Consequence:** the second `NewObject` with an identical outer and name
  takes UObject's in-place replace path while the subsystem still holds the
  first context, then adds it again. It works today, but it is fragile and
  logs noise.
- **Fix:**
  - `FindObject<UInputMappingContext>(Character, TEXT("IMC_QR_Runtime"))`
    and reuse it (clear its mappings, re-add).
  - Call `Subsystem->RemoveMappingContext(IMC)` before `AddMappingContext`.
- **Size:** XS.

### P11 [low] The worldgen biome poll never matches, so it reloads the profile every second forever
- **Where:**
  - `QRCharacter.cpp:546-557`: compares `GetBiomeAt()` (bare name, e.g.
    `BasaltShelf`) with `ActiveBiomeName`.
  - `ApplyBiomeProfile` (`:1917-1918`) sets that from
    `Profile->BiomeTag`. The seeder writes `Biome.BasaltShelf`.
- **Consequence:**
  - The names never compare equal, so `LoadObject` runs every second.
  - It is cheap after the first load, but it is a per-second asset-path
    lookup and a silent logic bug.
  - It also blocks any future "on biome changed" hook from working.
- **Fix:** keep a separate `LastPolledCellBiome` (FName). Only load or apply
  when the polled cell name changes. Reset it in `OnBiomeZoneExit`.
- **Size:** XS.

### P12 [low] Leaving a nested biome zone doesn't fall back to the next zone
- **Where:** `QRCharacter.cpp:1959-1976`. On exit, if other zones remain on
  the stack, nothing re-applies the best remaining one. The ambience of the
  zone just left keeps playing.
- **Fix:** factor the "pick highest priority and apply" loop from `Enter`
  into `ReapplyBestBiomeZone()` and call it from both.
- **Size:** XS.

### P13 [low] Cheat commands: `QRSetHealth 0` doesn't kill, and the documented smoke-test cheats don't exist
- **Where:**
  - `QuietRiftEnigma/Private/QRCheatManager.cpp:115-125` writes `Health`
    directly, with no death or broadcast.
  - `SYSTEM_COHESION_AUDIT.md` smoke test references `QR.Damage 50` and
    `QR.AdvanceTime`, which don't exist.
- **Fix:**
  - `QRSetHealth`: route ≤0 to `ApplyDamage(Health)` or a new
    `DrainHealth`, and broadcast.
  - Add `QRDamage <amt>` and `QRAdvanceTime <hours>` (game state
    time-of-day).
  - Update the doc's command names.
- **Size:** XS.

### P14 [low] The animation blueprint's movement Direction value is computed wrongly
- **Where:** `QuietRiftEnigma/Private/QRPlayerAnimInstance.cpp:42`
  `Direction = Clamp(Dot * Sign(Cross), -1, 1)`. Straight backward gives
  −1·sign, strafing gives 0. It isn't an angle, and it is discontinuous at
  ±90°.
- **Consequence:** this is latent, because the ABP state machine is empty
  and the third-person body is hidden from the owner. Fix it now so co-op
  doesn't inherit it.
- **Fix:** `Direction = UKismetAnimationLibrary::CalculateDirection(Velocity,
  Rotation)`, or atan2 in degrees.
- **Size:** XS.

### P15 [low] A worse injury of the same type keeps the milder injury's damage rate, and every hit causes bleeding
- **Where:**
  - `QRSurvivalComponent.cpp:279-289`: on a repeat injury only `Severity` is
    raised. `DamagePerSecond` and `RemainingHours` keep the Minor values, so
    a Severe bleed still ticks at 0.1/s.
  - Related: `QRCharacter.cpp:1844` tags *every* TakeDamage hit as Bleeding.
    Bleeding lasts 6 game-h = **300 real s** at the 1200 s day, so even a
    1-HP scratch costs another 30 HP. A >40 HP hit is Severe: 0.3/s ×
    300 = **90 HP**.
- **Fix:**
  - On a severity upgrade, recompute DPS and duration from the same switch.
    Factor it into `static void InitInjury(FQRInjury&)`.
  - Only tag Bleeding when the hit is ≥ a small threshold (e.g. 8 HP
    post-armour).
  - Medicine is the actual cure path; see G5.
- **Size:** XS.

### P16 [low] Project settings class `UQRGameSettings` is never read
- **Where:** `QRCore/Public/QRGameSettings.h` and `.cpp` exist with only a
  constructor. No `GetDefault<UQRGameSettings>()` anywhere.
- **Consequence:** a designer who edits it in Project Settings gets no
  effect.
- **Fix:** either delete it, or keep it as the home for the new
  survival/combat tunables from G9 (creative mode flag). Opus prefers
  folding it into G9.
- **Size:** XS.

---

## Part B: Gaps (features the loop needs that don't exist yet)

### G1 [high] The player has no way to drink, and dies of thirst in ~80 min
- **Evidence:**
  - `DrinkWater()` (`QRSurvivalComponent.cpp:263`) has **zero callers**.
  - `DT_Items_Master.csv` has no water or drink item. The only match is
    `EQP_WATER_FILTER`. Food rows' `WaterContentML` is the only thirst
    source.
- **Math:** thirst drains 0.015/s and dehydration starts at the threshold:
  ~78 min, then −0.4 HP/s, so death ~4 min later.
- **Proposal (needs user design call):**
  - Interact (F) at water surfaces (water body or ocean volume): drink
    250 ml unpurified, with the existing 25% infection roll.
  - Add water items mirrored into the recipe + tech tables:
    - `FOD_WATER_RAW` (canteen of untreated water)
    - `FOD_WATER_BOILED` (campfire recipe)
    - `FOD_WATER_FILTERED` (uses `EQP_WATER_FILTER`)
  - Use category Food with `WaterContentML` and 0 calories, so the existing
    `ConsumeFood` path handles them. The edibility/SafeKnown rule supplies
    the infection risk for raw water.
- **Size:** M.

### G2 [high] The oxygen system is inert: nothing ever drains it
- **Evidence:** `OxygenDrainPerSecond` has no writer and `RefillOxygen()` no
  caller. CLAUDE.md canon says the O₂ HUD shows in caves, underwater and
  hazard zones.
- **Proposal:**
  - The character sets the drain from:
    - `CharacterMovement->IsSwimming()` with the head under water
      (`PhysicsVolume->bWaterVolume` at the camera), and
    - a biome-profile `OxygenDrainPerSecond` field for hazard-belt biomes.
  - Refill at the normal rate otherwise.
  - Caves wait until cave volumes exist (slice 5).
- **Size:** S–M.

### G3 [medium] Core body temperature never changes
- **Evidence:** `CoreTemperature` is only read (cheat, dev overlay, save).
  Hypothermia and hyperthermia damage paths exist but can't trigger.
- **Proposal:**
  - Ambient temp = biome profile base ± day/night swing (game state
    time-of-day) ± weather (QRWeather, if exposed) + shelter/campfire
    proximity.
  - Core temp relaxes toward a comfort band, shifted by clothing insulation.
  - **Needs user call:** should temperature be gameplay-relevant now, or
    parked?
- **Size:** M.

### G4 [high] There's no ammo economy: unlimited ammo is forced on
- **Evidence:**
  - `QRCharacter.cpp:1590-1596` forces on every inventory change:
    - `bUnlimitedAmmo = true`, `CurrentAmmo = MagazineCapacity`
    - `bIsJammed = false`, `FoulingFactor = 0`
  - `EquippedAmmoItemId`, `ClearJam`, `Clean`, `OnWeaponJammed`,
    `WearPerShot`, `FireNoiseRadiusMeters`, `OnWeaponFired` and
    `ShieldMaxHP` have **zero external users**.
  - The ammo items do exist: `AMO_PISTOL/SMG/SUBSONIC_PISTOL/RIFLE/DMR/
    SHOTGUN/SNIPER`, plus `AMO_ARROW_*` from the crude arsenal seeder.
- **Proposal:**
  1. `ConfigureForWeaponId` sets `AmmoItemId` per weapon:
     - pistol → AMO_PISTOL (or SUBSONIC)
     - SMG → AMO_SMG
     - carbine → AMO_RIFLE
     - DMR → AMO_DMR
     - shotgun → AMO_SHOTGUN
     - snipers → AMO_SNIPER
     - bow/crossbow → AMO_ARROW_STANDARD
     - sling → stone, or none
  2. New `int32 LoadedAmmo` on `UQRItemInstance` (replicated + saved via
     snapshot) so each gun remembers its magazine across swaps.
  3. Reload pulls `min(Mag−Loaded, InvCount)` from inventory via
     `TryRemoveItem`. No ammo, no reload, plus a click SFX.
  4. Firing writes back `LoadedAmmo`.
  5. Jam: R while jammed calls `ClearJam()` (`MalfunctionClearSeconds`).
  6. `bUnlimitedAmmo` only when the G9 creative flag is on.
  7. Melee and shields are never ammo-gated.
- **Save:** a field added to the item-instance snapshot means a save
  version bump plus a migration (default `LoadedAmmo = MagazineCapacity` on
  load).
- **Size:** M–L. **Needs user call:** confirm survival-mode ammo scarcity is
  wanted now.

### G5 [medium] Medicine only heals +25 HP and can't treat injuries (fractures are permanent)
- **Evidence:**
  - `QRCharacter.cpp:1477-1483`.
  - `TreatInjury` is only called by `QRNPCColonist.cpp:209`, the medic NPC.
  - `DT_Items_Master.csv` has **no** Medicine-category items, so the branch
    is unreachable today.
- **Proposal:** add `MED_BANDAGE` (stops Bleeding), `MED_SPLINT` (Fracture),
  `MED_ANTIBIOTIC` (Infection) and `MED_ANTITOXIN` (Toxin), each also
  +10 HP. Recipes and tech nodes mirror in the same commit. A per-item
  "treats" field, or an id-suffix map like `ConfigureForWeaponId`, is the
  cheap version.
- **Size:** M. **Needs user call.**

### G6 [low] No fall damage
- **Proposal:** override `Landed()`. Above ~1000 cm/s impact speed, apply
  damage scaled by the excess. Above ~1600 cm/s, add a Fracture. Skip in
  creative mode.
- **Size:** S.

### G7 [low] The plasma shield's absorb pool isn't wired
- **Evidence:** `ShieldMaxHP=200` is set for plasma/energy shields
  (`QRWeaponComponent.cpp:236-240`), but nothing depletes or regenerates it.
- **Proposal:** `ShieldHP`, drained by blocked damage. When it is empty the
  shield stops blocking. It regenerates after 4 s without a hit. Lands
  inside the P3b filter.
- **Size:** S.

### G8 [L] Bows and crossbows are hitscan
- **Proposal:** a follow-up arrow projectile actor with gravity, plus a
  pickup of the arrow on miss. Parked unless the user wants it now.

### G9 [medium] There's no creative/survival mode switch
- **Evidence:** no mode flag exists anywhere. The Tab creative browser and
  unlimited ammo are always on.
- **Proposal:**
  - `bCreativeMode` on the game mode, or `UQRGameSettings` (P16), and a
    main-menu choice saved in the save header.
  - Creative: Tab browser, unlimited ammo, no fall damage, needs optional.
  - Survival: no browser, the G4 ammo economy, full needs.
  - Default: Survival for new games? **Needs user call.**
- **Size:** M.

---

## Dropped during Opus pass (checked, not a bug)
- *OnHealthChanged not broadcast from `TickInjuries`.* The vitals HUD polls
  `Health` in `NativeTick`, so the bar is correct. P3's `DrainHealth` will
  broadcast anyway.
- *`QRItem` primary asset type.* Correctly registered (`DefaultGame.ini:40`
  plus `GetPrimaryAssetId`).

## Open questions for the user (batched after Fable review)
1. Mode default: Survival or Creative for new games, and how it is toggled
   (G9, which gates G4 and G6).
2. Water: drink-from-water-surface plus water items (G1)? Opus proposal
   above.
3. Medicine: create the four MED_ items with recipes and tech nodes (G5)?
4. Temperature: wire now, or park (G3)?

## Proposed implementation order (after agreement)
1. P1 camera
2. P2 fatigue
3. P3/P3b damage routing + shield
4. P4/P5 movement speed
5. P6 consume
6. P7 FX by weapon type
7. P8 stats
8. P9 vault
9. P10–P16 small fixes
10. G2 oxygen
11. G6 fall damage
12. G7 shield pool
13. Then the user-gated gaps (G1, G3, G4, G5, G9), once the questions are
    answered.
