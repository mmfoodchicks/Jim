# Slice 1: Player & Combat (agreed fix list)

Opus accepts every Fable correction in `01_player_combat_fable.md`. Nothing is
disputed, so this list is final.

## Implement now (agreed, no user decision needed)

| ID | Fix (with Fable's changes folded in) |
|---|---|
| P1 + M3 | **Camera.** Rebuild from member state: `CurrentEyeZ` (seeded in BeginPlay and SetCameraTarget) and `CurrentADSOffset`. Never read the camera back. Compensate the crouch half-height snap so there's no 48 cm pop. Standing eye height stays `StandingEyeHeight`. |
| P2 | **Fatigue.** Regen gated on horizontal speed only (< 10 cm/s). The ×3 sprint drain only applies while actually moving. Regen *replaces* the drain while idle. 1 Hz sample. |
| P3 | **Need damage.** `DrainHealth()`: no armour, broadcasts, death check, authority-only. Used by need damage and the DoT sources (remnant site, fogleech, cinder thorn). The hit SFX moves into the damage filter, rate-limited to 0.4 s. `LastObservedHealth` is removed. |
| P3b | **Shield.** Option (a): `ApplyDamage(Amount, Injury, AActor* Causer=nullptr)` plus a native `PreDamageFilter` TFunction that captures a weak ptr. A null causer is unblockable. The filter runs before armour, and only in ApplyDamage. `TakeDamage` passes the causer through and drops its own shield block. Weapons and raiders pass their causer. |
| P4 + P5 | **Movement speed.** `RefreshMovementSpeed()` sets both `MaxWalkSpeed` and `MaxWalkSpeedCrouched` from sprint × encumbrance × survival multiplier. Auto-stops sprint when `!CanSprint()`. Throttled to 0.25 s. |
| P6 + M7 (+ S2-P5) | **Consuming items.** `UQRInventoryComponent::ConsumeInstance(Inst, Qty)`: removes the instance from Items/Hand/Offhand at 0 and sets `HandsSlotState` Empty. Callers clear the hotbar slot. `ConsumeFood` returns bool and no longer decrements. Hotbar drop uses `ConsumeInstance`. |
| M1 | **Food values.** `ConsumeFood` falls back to sane defaults when a def's `FoodStats` are all zero (calories and water). Normalises against `UQRCoreSettings` daily need (M8). A seeder fix for real per-item values is a data follow-up. |
| P7 + M4 | **Fire FX.** Branch on `WeaponType`: no flash, light, gunshot or tracer for melee/shield/bow (bows get a faint streak). The fallback cue becomes a `TWeakObjectPtr` with reload. |
| P8 + M5 | **Weapon stats.** Mag and reload per the CSV. Pump: 6 shells, 4.8 s flat, keeps 12×8. Melee/shield bypass the ammo check in `CanFire`. The shield branch resets fire mode, recoil and range via `Apply`. |
| P9 + M6 | **Vault.** Second trace just above `MaxStepHeight`. Launch Vz from obstacle height. Forward speed scaled down for tall obstacles. Top-trace probe moved closer to the face so thin walls register. **Needs playtest.** |
| P10 | **Input.** `FindObject` the runtime IMC and reuse it, so it isn't rebuilt. |
| P11 + P12 | **Biome.** Track `LastPolledCellBiome`, updated before the load attempt. Add `ReapplyBestBiomeZone()` on zone exit. |
| P13 | **Cheats.** `QRSetHealth` broadcasts. New `QRDamage` and `QRAdvanceTime` cheats. Fix both docs (SYSTEM_COHESION_AUDIT, MANUAL_EDITOR_TASKS). |
| P14 | **Animation direction.** Inline atan2 in degrees. No AnimGraphRuntime dependency. |
| P15 | **Injuries.** `InitInjury()` recomputes on a severity upgrade. Bleed is only applied for hits of 8 HP or more post-armour, enforced inside `ApplyDamage`. |
| P16 | **Settings.** Delete `UQRGameSettings` if nothing references it. Otherwise leave it and note it. |
| G2 (biome half) | **Oxygen.** Biome profile `OxygenDrainPerSecond`. The character pushes it to survival, otherwise refills. |
| G5 (partial) + M2 | **Medicine.** Existing MED_ ids treat injuries: bandage → bleed, suture kit → any bleed + heal, antibiotic → infection, nullmint → toxin, blood bag → big heal, painkillers → small heal. Fracture waits on the user (splint). |
| G6 | **Fall damage.** `Landed()` override: above 1000 cm/s, damage from the excess. Above 1600 cm/s, add a fracture. |
| G7 | **Plasma shield.** `ShieldHP` pool inside the P3b filter. Regenerates after 4 s. |

## Gated on user decisions
- G1 water
- G3 temperature
- G4 ammo economy
- G9 creative/survival mode
- G5 fracture item (MED_SPLINT)
- Food-value seeding
- Bringing MED_ ids into the CSV + recipe/tech tables (mirror rule)
- G8 arrows (parked)

## Diff sign-off (Fable, `01_player_combat_diff_fable.md`): resolved

- **Blocker 1:** fixed. `QRRemnantSite.cpp:152` and `QRWildlife_FogleechSwarm.cpp:34` now use `DrainHealth`. **Deviation:** `QRFlora_CinderThorn.cpp:26` keeps `ApplyDamage`, because it's a single thorn prick on harvest, not a per-frame drain. One hit cue there is correct, and gloves or armour reducing it is fine.
- **Note 2:** fixed. The sprint auto-stop in Tick only runs on the locally controlled pawn or the authority.
- **Note 3:** intended change. The legacy `AQRWildlifeActor` bite now passes `Bleeding`, matching the raiders. It only opens a wound at ≥ 8 damage per hit (`BleedInjuryMinDamage`).
- **Note 4:** intended. A suture or bandage is consumed only when there is a bleed to treat; otherwise the item is kept and the HUD says "Nothing for that to treat."
