# Combat and survival audit, 2026-12-22

One pass: walked the slice as a solo player and as a co-op guest by reading the code, then fixed what was certain.
Nothing here has been compiled in Unreal or played. Balance numbers are first guesses.

Paths are under `QuietRiftEnigma/Source/`. Line numbers are as of this pass.

## What was checked

| Check | Result |
|---|---|
| `Tools/Tests/survival_rules.cpp`, `combat_rules.cpp` (g++ -std=c++20 -Wall -Wextra -Werror) | pass |
| CompileCheck `--module QRSurvival` | 3 files, 0 errors |
| CompileCheck `--module QRCombatThreat` | 12 files, 0 errors |
| CompileCheck `--module QRCraftingResearch` | 2 errors, both `incomplete type UWorld` at lines 359 and 770 (stub gap, not my lines) |
| CompileCheck on the game-module files I edited | **not checked**: stops at `AIController.h file not found` and `FTableRowBase` in the stubs before reaching the code. `QRCharacter.cpp`, `QRCharacterTools.cpp`, `QRRaidPartyAI.cpp`, `QRAmmoHUDWidget.cpp`, `QRVitalsHUDWidget.cpp` were reviewed by hand only |
| `qr_append_medical_combat.py` | ran twice; second run adds nothing |

## Findings

Severity: **A** breaks the loop, **B** plainly wrong to a player, **C** rough edge.

### Vitals and food

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 1 | A | `QRSurvival/Public/QRSurvivalComponent.h` drain defaults | Hunger, thirst and fatigue took about 8, 5 and 16 game days to empty. Three days on berries and creek water needed no berries and no water | Fixed: full to empty in about 3 days (food), 1.5 days (water), 2.5 days (rest). `QRSurvivalRules.h` |
| 2 | A | `QRSurvivalComponent.cpp` (no regen anywhere) | Health never came back except through medicine. Any scratch was permanent | Fixed: `TickRegen` (line 126) heals about 100 HP per day while food and water are above 35% and you are not bleeding, infected or poisoned. Sleep heals 4 HP per hour (`Rest`, 350) |
| 3 | A | `InitInjury` (381) | A fracture never ended and no item cured it. One raw drink (25% chance) meant an infection worth 120 HP with no craftable cure; a 15% raw-food roll cost 80 HP | Fixed: injury damage and length come from `QRSurvivalRules::InjuryRule`; a moderate infection now costs about 60 HP over 36 h; fractures heal in 2 to 4 days or with a splint. Cures are craftable (see data) |
| 4 | B | `Revive` (221) | Dying refilled food and water to 80%: starving players were better off dying | Fixed: needs are kept, with a 30% floor |
| 5 | B | `TickInjuries` | Bleed and poison damage did not redraw the health bar until something else changed it | Fixed: broadcasts `OnHealthChanged` |
| 6 | B | `ConsumeFood` (237) | Only four foods had values. Every other food fed 120 kcal / 220 cooked with a 30% illness roll, or 450 kcal with no risk: a berry equalled a roast, raw meat was safe | Fixed as a fallback: authored FoodStats win; a blank or generic definition takes `QRSurvivalRules::FoodFor(id)`. Coordinator's `DT_ItemStats.csv` overrides this the moment it fills FoodStats |
| 7 | C | `QRCharacter.cpp` `DoUseHeld` (2682) | Eating while full destroyed the food. No message when food or water made you ill | Fixed: "You're full."; a line names the illness and its cure |
| 8 | C | `ApplyDamage` (178) | A 21 HP hit caused a Severe wound | Fixed: Severe above 40, Moderate above 20 |
| 9 | C | `QRVitalsHUDWidget.cpp` (195) | Status line read "Injuries 2" | Fixed: names the worst injury and what treats it |
| 10 | C | `ConsumeFood` spoiled branch | Spoiled food cannot be eaten at all (`DoUseHeld` refuses it), so the "spoiled food infects" branch never runs | Not changed: design call |
| 11 | C | `TN_WATER_SAFETY` | Its text promises safer drinking. Only farm plots read it | Not changed |

### Weapons

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 12 | A | `QRWeaponComponent.cpp` `GetJamChance` (348) | Every survival shot had a flat 2% jam, bows and clubs included; fouling was reset each time the gun was drawn, so wear never mattered | Fixed: only firearms jam. A clean gun jams 0.3% of shots; fouling is the gun's own durability (saved and replicated already) and climbs to 15% when worn out. `BindItemInstance` (353) |
| 13 | A | `QRCharacter.cpp` `TryFireWeapon` (1301) | An empty or jammed gun did nothing at all when fired | Fixed: deny click plus "Empty. Press R to reload." or "Jammed. Press R to clear it."; the ammo readout shows JAM in red and "fouled" |
| 14 | A | `QRWeaponComponent.h` replication | Guest's ammo count, jam state and reload did not redraw (values replicated with no notify) | Fixed: `OnRep_AmmoState` (368) broadcasts `OnAmmoChanged` |
| 15 | B | No cleaning kit | Fouling had been switched off for lack of one | Fixed: `CON_GUN_CLEANING_KIT` (use it in hand: cleans the most fouled gun in the off hand or pack). `UseCleaningKit` (2593). Fouling switched back on |
| 16 | B | `ConfigureForWeaponId` (216) | Pump shotgun did 12 per pellet; `DT_ArmoryWeapons.csv` says 16 | Fixed: 16 x 8 pellets |
| 17 | B | `ApplyPelletDamage` (658) | No headshots on people | Fixed: a bullet or arrow in the top 14% of a person's capsule does double damage (animals keep their own crit zones) |
| 18 | B | `Server_Fire_Implementation` (1416) | The server trusted the muzzle position a client sent: a modified client could shoot from anywhere | Fixed: more than 3 m from the pawn's eye and the server uses the eye |
| 19 | B | `FireNoiseRadiusMeters` unused | Herds grazed through gunfire | Fixed: `ReportGunNoise` (1434) startles wildlife within the weapon's radius, 30% with a suppressor |
| 20 | C | Reload | Silent | Fixed: a metal clack for firearms, heard by everyone nearby |
| 21 | C | `MalfunctionClearSeconds` | Clearing a jam is instant, and swapping away also clears it | Not changed |
| 22 | C | Server messages | `NotifyHUD` on the server reached no guest. Reload, water, food and medicine lines were lost in co-op | Covered in my functions by `TellOwner` (1444). The coordinator is fixing `NotifyHUD` itself |

### Melee and tools

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 23 | A | `QRCharacterTools.cpp` `WantsToolSwing` (285) | A sword, club or spear attacked like a gun: an instant hit, no swing, no wear, and it could not cut anything | Fixed: melee weapons use the tool swing. They harvest what their edge suits (an axe-named weapon fells, a blade strips), wear, and other players see the arc |
| 24 | A | `ResolveToolSwing` (353) | A tool hurt animals for a flat 14 and passed through raiders | Fixed: raiders take damage and a bleed, and learn who hit them. Axe 32, pick 26, knife 18, other tools 14; a melee weapon uses its own damage and reach. Villagers and other players get the thud and no damage |
| 25 | B | `Multicast_ToolSwingImpact` (618) | A missed swing was silent | Fixed: whoosh, heard by nearby players |
| 26 | C | `BeginToolSwing` (337) | Swinging cost nothing | Fixed: 0.25 fatigue per swing |
| 27 | C | Same | Hitting a creature with a broken tool still hurt it without saying the tool was broken | Fixed: no damage, "The X is broken." |

### Raid

| # | Sev | Where | What the player saw | Status |
|---|---|---|---|---|
| 28 | A | `QRRaidPartyAI.cpp` `ScanForHostile` (363) | Raiders only ever looked at the host. A guest could stand in a raid untouched | Fixed: nearest living player |
| 29 | A | `QRRaidPartyAI.cpp` | A raider shot from beyond its sight kept marching and died without reacting | Fixed: `NoteHurtBy` (310) turns it on the attacker for 20 s |
| 30 | B | `AQRNPCActor::HandleDied` | Raiders drop nothing | Not built: new feature, needs a design call |

### Storage water (diagnosis only)

"Canteen water in depot or bench storage is not saved" does not reproduce by reading.
`UQRBuildModeComponent::CapturePieceState` (QRBuildModeComponent.cpp 921 to 935) saves depot and bench storage through `FQRSaveSnapshot::CaptureInventory`, which uses `CaptureOne` (QRSaveSnapshotLibrary.cpp 22), and that writes `LiquidML`, `bLiquidSafe` and `LoadedRounds`. Apply goes through `ApplyInstanceFields` (47). Moves into storage use `TransferStackTo`, which copies the state. The note in CLAUDE.md item 14 looks stale. No save change needed.

## What changed

New
- `QRSurvival/Public/QRSurvivalRules.h`, `QRCombatThreat/Public/QRCombatRules.h`: engine-free rules.
- `Tools/Tests/survival_rules.cpp`, `Tools/Tests/combat_rules.cpp`.
- `Tools/EditorScripts/qr_append_medical_combat.py` (already run: 9 item rows, 7 recipes, 3 tech nodes gained recipes).

Edited
- `QRSurvival`: `QRSurvivalComponent.h/.cpp`.
- `QRCombatThreat`: `QRWeaponComponent.h/.cpp`.
- Game module: `QRCharacter.h/.cpp` (fire, reload, water, eat, medicine, cleaning kit only), `QRCharacterTools.cpp` (swing only), `QRRaidPartyAI.h/.cpp`, `QRAmmoHUDWidget.cpp`, `QRVitalsHUDWidget.cpp`.
- **Outside my list**: `QRCraftingResearch/Private/QRCraftingComponent.cpp` (two built-in hand recipes: bandage, splint) and `QRResearchComponent.cpp` (the same two added to the built-in Cordage node). Data rows only, so the bandage and splint work before a table re-import. Revert if unwanted.

Data added
| Item | Recipe | Station | Research |
|---|---|---|---|
| MED_BANDAGE | 2 fiber | Hand | TN_PRIM_CORDAGE |
| MED_SPLINT | 2 sticks, 1 binding rope | Hand | TN_PRIM_CORDAGE |
| MED_ANTITOXIN | 2 nullmint, 1 bitter crystal | Cookfire | TN_MEDICINE_T1 |
| MED_ANTIBIOTIC | 2 mawcap cap, 1 bitter crystal | Cookfire | TN_MEDICINE_T1 |
| MED_PAINKILLERS x2 | 1 nullmint, 1 fiber | Cookfire | TN_MEDICINE_T1 |
| MED_SUTURE_KIT | 2 fiber, 1 scrap metal | Camp Workbench | TN_MEDICINE_T1 |
| CON_GUN_CLEANING_KIT | 2 cloth patch, 1 smokebark resin, 1 stick | Camp Workbench | TN_BASIC_TOOLING |
| MED_NULLMINT, MED_BLOOD_BAG | none (harvested, found) | | |

## Needed from the coordinator

1. **Guest pack view of water, rounds and wear** (`QRItems`, not mine). In `QRItems/Public/QRItemInstance.h`, make `LiquidML`, `bLiquidSafe` and `LoadedRounds` `ReplicatedUsing = OnRep_Durability` (or a new OnRep), and in `QRItems/Private/QRItemInstance.cpp` line 105 change `void UQRItemInstance::OnRep_Durability() {}` to call `NotifyCarrier();`. Without it a guest's canteen and gun condition readouts stay stale until something else redraws the pack.
2. **Game-module type-check**: CompileCheck stubs lack `AIController.h` and `FTableRowBase`, so none of my game-module edits were machine-checked.
3. **Re-import** the three data tables after pulling (`qr_import_datatables.run(overwrite=True)`).
4. **Numbers I chose**, for `DT_ItemStats.csv` or to overrule:

| Thing | Value |
|---|---|
| Bandage / suture kit | cure bleeding, +10 / +25 HP |
| Antibiotic | cures infection, +10 HP |
| Antitoxin / nullmint | cure poison, +25 / +10 HP |
| Splint | cures fracture, +5 HP |
| Painkillers / blood bag | +15 / +60 HP |
| Fallback food kcal (raw/cooked, water mL, raw risk) | berry 80/80, 60, 3%; raw meat 300/300, 0, 35%; large meat 450; cooked meat 600; camp roast 650; jerky 350; tuber stew 700 + 250 mL; porridge 500 + 200 mL; MRE 1200; field ration 700; ration bar 400; lattice tuber 90/200, 10%; potato 70/160, 10%; reed grain 60/180, 5%; caps 50/110, 20%; mutated 80/180, 25%; meltpod 40 + 150 mL |
| Daily need | 2200 kcal, 2500 mL (unchanged) |
| Gun wear | 0.1% of durability per shot (x5 dirty ammo, x1.5 suppressed); about 1000 shots clean to worn out |

5. Firearms should stay out of the repair system: cleaning restores their durability.
6. `TellOwner` left as it is; it works with or without the `NotifyHUD` change.
7. CLAUDE.md item 14 and 19: "canteen water in storage isn't saved", "no cleaning kit" and "melee weapons don't harvest" can come off the open lists once this is compiled.

## Left open

- Raider loot (30), `TN_WATER_SAFETY` (11), timed jam clearing (21).
- Old saves with a fracture keep it until splinted (saved as endless).
- Blueprint or map overrides of the old drain rates would still apply; none found in source.
- Not audited this pass: attachments, thrown weapons, special arrow types, campfire boiling, armour maths, the armory rack, civilian reactions. Sleeping is still solo only (`RestAtShelter` refuses in co-op).
- Body temperature: deferred, untouched.

## PIE checks

1. New Survival. Wait one game day (20 min) without eating: food bar near two thirds, water bar near one third. Health should not fall until a bar is empty.
2. Take damage from an animal, eat and drink above a third: health creeps back. Bleed: it does not, and the status line says "Bleeding: bandage it".
3. Press B: Bandage and Splint are listed once fiber has been picked up. Make a bandage, use it, bleeding stops, a line says so.
4. Drink from a creek until "That water has made you sick" appears; status reads "Infected: antibiotics".
5. Eat while full: "You're full." and the food stays.
6. Give yourself a pistol and ammo in survival. Fire it empty: click and "Empty. Press R to reload." Reload: clack.
7. Fire several hundred rounds (or lower the gun's durability): jams become common, readout shows JAM and "fouled". Put the gun in the pack, hold a Gun Cleaning Kit, use it: "Cleaned the ..." and jams stop.
8. Shoot a raider in the head and the body: head kills in about half the shots.
9. Shoot a raider from 100 m: it turns and comes for you.
10. Hold a club or sword, click on air: whoosh and a visible swing. Hit a raider: it bleeds. Hit a villager: thud, no damage.
11. Hold an axe-named weapon and hit a tree: it chops.
12. Hit a boar with a stone axe: it dies in fewer hits than with a pick or a stick.
13. Co-op guest: fire and reload (count changes), drink and eat (lines appear), stand near a raid (raiders attack you).
14. Die hungry: you return with the same low food bar (at least 30%).
