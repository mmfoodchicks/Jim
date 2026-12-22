# 09: Micro-research made real, electric power built

2026-12-22. Fable, job 4. Nothing here was compiled in Unreal or played. What was checked and how is in the last section.

## Summary

- **Micro-research.** Before this job no player could buy it, the queue could not advance and nothing read the result. It is now sold at the Research Bench (a new **Studies** tab), worked like a project, saved, replicated, and read through one call, `UQRResearchComponent::ColonyBonus`. Of the 14 studies, 6 are wired by me, 7 need one line each from you (below), and 1 cannot be wired and is not sold.
- **Electric power.** Seven build pieces (GDD ids), a host-side grid stepped every 2 s, benches that need or like power, a bench panel line, save and replication. The first generator needs no powered bench, and `test_progression.py` now fails if that ever changes.
- **For you to do:** the 7 micro-research lines, 1 heater line, and a check that your F key calls `Interact` on the host.

## Part 1: micro-research

### What was wrong

| Finding | Evidence |
|---|---|
| No player could buy a study | `MicroResearchDefinitions` was never filled, and no widget or relay called `QueueMicroResearch` |
| A bought study would never finish | the component's `ResearchPointsPerSecond` was never written |
| Nothing read the result | `GetMicroResearchMultiplier` had no callers |
| `DT_MicroResearch.csv` was imported by nothing | not in the importer's tables, no row struct |
| 4 of 14 costs named items that do not exist | `MAT_FLINT`, `CMP_REPAIR_KIT_BASIC`, `MAT_WIRE` (twice) |
| Levels and queue did save and replicate | `QRSaveSnapshotLibrary.cpp` capture and apply; `DOREPLIFETIME` on both |

### What was built

- **Rules:** `Source/QRCraftingResearch/Public/QRMicroResearchRules.h` (engine-free). The 14 rows live in code, so a guest and a packaged build have them without an import. `Tools/Tests/micro_research.cpp` checks the maths and that the table equals `DT_MicroResearch.csv` row for row.
- **Entry point:** `static float UQRResearchComponent::ColonyBonus(const UObject* WorldContext, FName AffectedStatName)`. It returns the number to multiply the base value by: 1.0 when nothing is studied, above 1 for a bonus, below 1 for a stat named `...Reduction`. No actor search and no allocation: the component registers itself per world in `BeginPlay`. It works on host and guests.
- **Buying:** Research Bench, **Studies** tab, "Pay & study next level". It goes through the existing `CmdResearchStart` relay with an `MR_` id, so the host decides and a guest's request pays from the guest's pack, the bench and depots in reach. One payment buys one level. A paid level that is stopped resumes free.
- **Working:** the bench works a paid level as its project (`AQRCraftingBench::Tick` → `AddPointsToMicro`), at the same crew rate as a research project.
- **Panel:** each study shows its level, its cost with have and need, and the effect in words, for example "+16 % wood from each tree (level 3 of 5). Next level: +22 %."
- **Costs fixed in the CSV** (4 cells): `MAT_FLINT:2` → `MAT_SPARKSTONE_SHARD:2`; `CMP_REPAIR_KIT_BASIC:1` → `CMP_RIVET_SET:1`; `MAT_WIRE` → `CMP_WIRE_COIL` (two rows). `test_progression.py` now fails on a study whose cost cannot be obtained.

### The 14 studies

| Study | Stat | State |
|---|---|---|
| Crafting Efficiency | `CraftTimeReduction` | Wired: `QRCraftingComponent.cpp`, where a recipe's time is set |
| Research Throughput | `ResearchPointsPerSecond` | Wired: `QRCraftingBench.cpp` `Tick` |
| Tanning Efficiency | `HarvestYield_Leather` | Wired: `QRCraftingComponent.cpp`, output of `MAT_LEATHER_SHEET`, fraction carried to the next craft |
| Water Filter Efficiency | `WaterFilterRate` | Wired: same place, output of filter pellets, membrane and insert. No rate-based filter exists, so "throughput" became yield |
| Generator Fuel Efficiency | `FuelConsumptionReduction` | Wired: `QRPowerPiece.cpp`, generator burn |
| Raid Early Warning | `RaidDetectionLeadTime` | Wired: `QRCampSimComponent.cpp` `ComputeMarchHours`. The warning goes out at launch, so a longer march is the lead time. This file is on neither of your lists and was clean in git; I changed one line and one include |
| Improved Wood Harvest | `HarvestYield_Wood` | Line 1 below |
| Improved Stone Harvest | `HarvestYield_Stone` | Line 1 below |
| Food Preservation | `FoodSpoilRateReduction` | Line 2 below |
| Medicine Potency | `MedicineEffectivenessBonus` | Line 3 below |
| Labor Optimization | `NPCWorkRateBonus` | Line 4 below |
| Crop Mutation Study | `CropYieldBonus` | Line 5 below |
| Guard Pattern Optimization | `PatrolDetectionRadius` | Line 6 below |
| Remnant Signal Suppression | `RemnantWakeChanceReduction` | **Impossible.** No wake chance exists: sites change state from research progression (`QRWorldGenSpawner.cpp`), never from a roll. Marked `Live = false`, hidden from the tab and refused by the bench, so nobody pays for nothing |

Until lines 1 to 6 are in, those seven studies can be bought and do nothing. If you would sooner not ship them yet, set `false` as the last field of their rows in `QRMicroResearchRules.h` and they are not sold.

### Lines for you

Anchors are the code text, because your files are moving. Each file needs `#include "QRResearchComponent.h"`; lines 1 and 5 also need `#include "QRMicroResearchRules.h"`.

**1. Wood and stone.** `QRHarvestableBase.cpp`, `AQRHarvestableBase::Harvest`. Replace

```cpp
Result.MinQuantity = FMath::RoundToInt(BaseQty * EfficiencyMultiplier);
```

with

```cpp
int32 Granted = FMath::RoundToInt(BaseQty * EfficiencyMultiplier);
const FString YieldId = Yield.ItemId.ToString();
const bool bWood = YieldId.EndsWith(TEXT("_LOG")) || YieldId == TEXT("MAT_BRANCH");
if (bWood || IsA<AQRMineralNode>())
{
	Granted = QRMicro::ScaleCount(Granted, UQRResearchComponent::ColonyBonus(this,
		FName(bWood ? TEXT("HarvestYield_Wood") : TEXT("HarvestYield_Stone"))), StudyCarry);
}
Result.MinQuantity = Granted;
```

and add `float StudyCarry = 0.0f;` to `AQRHarvestableBase` (plain member, not saved). The carry makes +5 % of one log one extra log every twentieth harvest instead of never.

**2. Food spoil.** QRItems sits below QRCraftingResearch, so it needs a hook.
- `QRInventoryComponent.h`, public: `static float (*SpoilScaleFor)(const UObject* WorldContext);`
- `QRInventoryComponent.cpp`, file scope: `float (*UQRInventoryComponent::SpoilScaleFor)(const UObject*) = nullptr;`
- Same file, replace `AdvanceFoodByHours(DeltaTime * SpoilGameHoursPerRealSecond);` with
  `AdvanceFoodByHours(DeltaTime * SpoilGameHoursPerRealSecond * (SpoilScaleFor ? SpoilScaleFor(this) : 1.0f));`
- Tell me when it is in and I set it from `QRCraftingResearchModule.cpp` `StartupModule`, or set it yourself anywhere in the game module:
  `UQRInventoryComponent::SpoilScaleFor = [](const UObject* W) { return UQRResearchComponent::ColonyBonus(W, FName(TEXT("FoodSpoilRateReduction"))); };`

**3. Medicine.** `QRCharacter.cpp` (or where the medicine use went), the two lambdas `auto Treat = [&](EQRInjuryType Type, float Heal)` and `auto Heal = [&](float Amount)`. Add before them

```cpp
const float Potency = UQRResearchComponent::ColonyBonus(this, FName(TEXT("MedicineEffectivenessBonus")));
```

and use `Survival->TreatInjury(Type, Heal * Potency)` and `Survival->ApplyHealing(Amount * Potency)`. For the medic colonist, `QRNPCColonist.cpp`: `Worst->ApplyHealing(MedicHealPerTick*SkillRate);` → `...*SkillRate*UQRResearchComponent::ColonyBonus(this, FName(TEXT("MedicineEffectivenessBonus"))));`

**4. Colonist work speed.** `QRDepartment.cpp`: `C->WorkRate=Personal*Mod.Pace*Stability*(.50f+.007f*Mood)/.85f;` → append `*Labor` with, once before the crew loop,
`const float Labor=UQRResearchComponent::ColonyBonus(World, FName(TEXT("NPCWorkRateBonus")));`

**5. Crops.** `QRNPCColonist.cpp`: `const float Total=CropFraction+HarvestYieldPerPlot*WorkRate*SkillRate;` → append `*UQRResearchComponent::ColonyBonus(this, FName(TEXT("CropYieldBonus")))`. `CropFraction` already carries the remainder.

**6. Guard detection.** `QRCivilianReactionComponent.cpp`: `FindNearestLiveRaider(bCalm ? TriggerRadiusCm : TriggerRadiusCm * 2.0f)` → multiply the argument by `UQRResearchComponent::ColonyBonus(this, FName(TEXT("PatrolDetectionRadius")))`. That applies to every colonist. For guards only, gate it on the role there.

**7. Heater warmth.** `QRCharacterCamp.cpp`, after the loop over `AQRCraftingBench` that sets `bFire`:

```cpp
if (!bFire && AQRPowerPiece::HeaterNear(this, Here)) bFire = true;
```

with `#include "QRPowerPiece.h"`. It walks the grid's own list of pieces, not the actors. Without it the heater draws power and warms nobody.

**8. F key.** `AQRPowerPiece::Interact_Implementation` acts only with authority, so the call has to reach the host: from `DoInteract` as `Server_Interact` runs it. The prompt (`GetInteractPrompt`) is safe to call on a guest every frame: it reads replicated fields only.

## Part 2: electric power

### Rules

`Source/QRLogistics/Public/QRPowerRules.h`, tested by `Tools/Tests/power_rules.cpp`.

| Supply against load | State | What happens |
|---|---|---|
| 100 % or more | Powered | Benches that need power run at full speed. Grinder, Machine Bench and Armory run 25 % faster. Spare supply charges batteries |
| 25 % to 100 % | Brownout | Benches that need power run at 35 % to 100 % speed (the GDD throttle). The others lose their bonus. Floodlights and heaters go out under 60 % |
| Under 25 % | No power | The breaker opens. Nothing runs, the batteries are not drained, sun and wind still charge them |
| No power piece within 12 m | Not connected | As no power |

- Supply order: sun and wind, then the generator, then the batteries.
- The generator burns fuel in proportion to what it delivers, never under a quarter while it runs, and stops when nothing wants it.
- A bench that needs power and has none keeps its job and its inputs and waits. It does not fail.
- **Reach:** power pieces join within 12 m, or 30 m when one of them is a relay. A bench, lamp or heater plugs into the nearest power piece within 12 m.

### Station canon as coded

| Need | Stations |
|---|---|
| None | Camp Workbench, Sawbench, Research Bench, Cookfire, Anvil Forge, both kilns |
| Faster with power | Grinder, Machine Bench, Armory Bench |
| Needs power | Electronics Bench, Chem Bench, Remnant Lathe |

A Polymer bench and a Remnant Printer have no build piece yet. The rules already name their tags as "needs power". The Remnant Lathe stands in for the printer. There is no Stabilizer item, so "power plus a Stabilizer" is power only.

### Pieces

All seven are gated by `TN_POWER_T2` (Power Engineering Tier 2, reference part: Inverter Module). Half of each cost of two or more comes back as salvage, as for every other piece.

| Piece id | Does | Cost |
|---|---|---|
| `PL_FUEL_GEN_T1` | 3.0 kW on fuel | 8 scrap metal, 2 magnet ingot, 2 sunwire ingot, 4 fastener set |
| `PL_POWER_RELAY_T0` | joins at 30 m, draws 0.02 kW | 2 glassbark plank, 1 sunwire ingot |
| `PL_FLOODLIGHT_POST_T1` | light, 0.10 kW | 2 plank, 2 scrap metal, 1 glass sheet, 1 sunwire ingot |
| `PL_WIND_SPIRE_T1` | 0.3 to 1.0 kW | 4 glassbark log, 6 scrap metal, 2 magnet ingot, 2 sunwire ingot |
| `PL_SOLAR_ARRAY_T1` | up to 1.2 kW by day | 4 glass sheet, 4 sunwire ingot, 4 scrap metal, 1 capacitor bank |
| `PL_BATTERY_BANK_T1` | 8 kWh | 4 battery cell, 4 scrap metal, 2 sunwire ingot |
| `PL_HEATER_MODULE_T1` | warmth, 0.25 kW | 4 scrap metal, 2 sunwire ingot, 1 fuse pack |

The first four use forge, kiln and sawbench parts only. Solar, battery and heater take Electronics Bench parts, so they come after the first generator or wind spire. No new item was added, so there are no new recipe, research or `DT_ItemStats.csv` rows.

### Code

- `Source/QuietRiftEnigma/Public/QRPowerPiece.h`, `Private/QRPowerPiece.cpp`: `AQRPowerPiece` (replicated, `IQRInteractable`) and `UQRPowerGridSubsystem`.
  - The grid runs on the host on a 2 s timer. Pieces and powered benches register themselves; it links again only when something was placed, removed or destroyed.
  - F on a generator adds one piece of the best fuel from the pack, or switches it when the player carries none. F on any other piece switches it. The prompt gives state, grid supply against load, and what F will do.
  - A dry generator takes fuel from depots in reach, in the same order as a forge.
- `QRCraftingComponent`: `PowerNeed`, `PowerLoadKW` (set by the bench on every machine), replicated `PowerState` and `PowerPercent`, `GetPowerRate`, `GetPowerLine`. A waiting bench uses the same blocker path as an empty firebox.
- `QRCraftingWidget`: a "Power: ..." line with the state and what to do about it.
- `QRBuildModeComponent`: native plans (a build-table row wins), class resolution, save and restore, removal with a warning about lost fuel or charge. Your weapon-rack lines are untouched.
- `QRBuildPieceSelectorWidget`: category "Power" and a one-line guide per piece. `QRResearchWidget`: the pieces show under UNLOCKS for their project.
- `qr_seed_data_tables.py`: `POWER_PIECES`, written into `DT_BuildCatalog` with costs, gate and class. `test_progression.py` fails if it differs from `AQRPowerPiece::Plans`.
- **Save:** still v16. `FQRBuildableSaveData` gained `StoredKWh` and `bPowerOff`; a generator's fuel uses the existing `FuelSeconds`. Defaults are right for older saves, so there is no migration step.
- `EQRPowerQuality` and `AQRStationBase::bIsPowered` are still unused. Nothing in the game spawns an `AQRStationBase`; benches are `AQRCraftingBench`.

### Numbers chosen and why

| Number | Value | Source |
|---|---|---|
| Generator, solar, wind output | 3.0, 1.2, 1.0 kW | GDD Buildables 8.3. Chapter 17 says 2.5 kW for the generator; 8.3 is the catalogue, so 3.0 |
| Battery | 8 kWh, no self-drain | GDD 8.3 |
| Relay, floodlight, heater load | 0.02, 0.10, 0.25 kW | GDD 8.3 and 8.4 |
| Throttle | `Clamp(0.35 + 0.65 * supply / load)` | GDD chapter 17 |
| Lights out | under 60 % | GDD chapter 17, "sensors off" |
| Breaker opens | under 25 % | Mine. Without it a dusk solar panel runs a workshop at 35 % |
| Bench loads | Armory 0.4, Electronics 0.5, Grinder and Chem 0.6, Machine 1.0, Lathe 2.0 kW; idle is a tenth | Mine. The GDD gives none. One generator runs three or four benches |
| Bonus for optional benches | 25 % faster | Mine |
| Reach | 12 m, relay 30 m | Mine. 12 m is a workshop; 30 m is a sensible pole spacing |
| Battery rates | 2 kW in, 4 kW out per bank | Mine. One generator fills a bank in four game hours |
| Generator fuel | forge worth: charcoal 240 s, wood half; a second of fuel per second at full load | Your brief. One charcoal is 4.8 game hours at 3 kW |
| Solar curve | sine from dawn to sunset; dust and ice fog 25 %, acid rain 60 % | Mine, on `GetDayProgress` and the weather event |
| Wind | 30 % to 100 % over a seven game hour wave; dust storm 100 %, ice fog 15 %, heat wave half | Mine. The game has no wind value, only weather events |

### Meshes

Stand-ins in use today, all present in Content:

| Piece | Stand-in | Scale |
|---|---|---|
| Generator | `/Game/Meshes/stations/SM_ST_KILN_OVEN` | 1 |
| Solar array | `/Game/Meshes/Building/SM_BLD_ROOF_PITCHED` | 1 |
| Wind spire | `/Game/Meshes/Building/SM_BLD_PILLAR` | 1, 1, 2 |
| Battery bank | `/Game/Meshes/stations/SM_ST_DEPOT` | 0.6 |
| Relay | `/Game/Meshes/Building/SM_BLD_PILLAR` | 0.5, 0.5, 1 |
| Floodlight | `/Game/DeepWaterStation/Meshes/SM_Lamp01` | 1 |
| Heater | `/Game/Meshes/stations/SM_ST_GRINDER` | 0.7 |

Wanted. The code loads `/Game/Meshes/Power/<name>` first and falls back to the stand-in, at scale 1 for the real mesh. Origin at ground centre, +X is the front, one collision hull each.

| Mesh | Size (W × D × H) | Notes |
|---|---|---|
| `SM_PWR_FUEL_GEN` | 1.4 × 0.9 × 1.1 m | Firebox door on +X at 0.5 m, flue to 1.6 m, skid base. Fuel goes in at the door |
| `SM_PWR_SOLAR_ARRAY` | 2.4 × 1.6 × 1.8 m | Panel tilted 30° facing +X on an A-frame, sunwire grid under glass |
| `SM_PWR_WIND_SPIRE` | 1.2 × 1.2 × 6.0 m | Vertical-axis rotor in the top 2 m, guyed log mast. Rotor as a separate part if it should spin |
| `SM_PWR_BATTERY_BANK` | 1.2 × 0.6 × 1.0 m | Rack of four cells, charge gauge on +X at eye level |
| `SM_PWR_RELAY` | 0.3 × 0.3 × 3.5 m | Pole with two insulators and a cross-arm at 3.2 m, for a later cable |
| `SM_PWR_FLOODLIGHT_POST` | 0.4 × 0.4 × 3.4 m | Lamp head at 3.2 m angled 30° down toward +X. The light sits at 3.2 m in code |
| `SM_PWR_HEATER` | 0.8 × 0.4 × 0.7 m | Grille on +X, carry handles. Indoor piece |

No snap sockets are needed: all seven place freely on the ground, as depots do.

## Not done

- **Seven studies wait on your lines**, and the heater warms nobody until line 7.
- **Outdoor-only and indoor-only placement** (GDD) is not enforced. A solar array under a roof still makes power.
- **Magnetic Storm** ("electronics disabled" in the weather enum) does nothing to the grid.
- **No cables** are drawn between pieces, and there is no grid overview panel. The prompt on any piece is the readout.
- **Thermal tap, hand-crank generator and remnant core** from the GDD are not built.
- **A removed generator loses its fuel** and a removed battery its charge. The first press says so.
- **Colonists do not fuel generators** by hand. A depot in reach does it.
- **Micro-research offers** ("three random options after each study", GDD) are not built. Every live study is always on sale.
- **`DT_MicroResearchCatalog.csv` and `DT_MicroResearchFamilies.csv`** remain unused design sheets with a different, larger list.
- **The whole-tree compile check reports 2 errors, both in `QRCharacter.cpp`** (`TellOwner` and `NotifyHUD` do not match a declaration). That file is yours and mid-change. Everything else in the 371 files is clean.

## Checked, and how

- `g++ -std=c++20 -Wall -Wextra -Werror`: `Tools/Tests/micro_research.cpp` (14 rows match the CSV), `power_rules.cpp`, `fuel_rules.cpp`. All pass.
- `python3 Tools/Tests/test_progression.py`: passes with 7 of 7 power pieces reachable. Mutation: with the generator and the wind spire both costing a fuse pack, it fails with 212 problems, the power loop among them. Restored after.
- `test_editor_scripts.py`, `test_first_night.py`, `test_prologue_data.py`, `test_item_stats.py`, `test_cabin_plans.py`, `qr_import_datatables.py --check`: all pass.
- CompileCheck, `--files` on my nine .cpp files: 0 errors, 0 warnings. Whole tree: the 2 `QRCharacter.cpp` errors above and nothing else.
- Not checked: anything in the editor. Mesh paths were confirmed as files on disk, not loaded.

## Checks in Play

The ten steps are in `MANUAL_EDITOR_TASKS.md`, "Electric power and colony studies (December 22)". The ones most likely to show a fault:

1. A guest presses F on a generator with charcoal in the pack: fuel is taken and the prompt changes on both screens.
2. An Electronics Bench with a queued recipe and no power waits, then resumes with its inputs intact once the generator is fuelled.
3. Save with a half-full battery and a switched-off floodlight, then Continue: both come back as they were.
4. Research Bench, Studies: a guest pays for a level and the host's panel shows it paid; the level finishes and a 60 s recipe then takes 57 s.
5. After `run()`, the build menu shows the seven pieces under Power with the costs above.
