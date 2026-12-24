# 42. Stairs, better walls, and machines that wear

23 December 2026. Rules tested, type-checked offline. Not built in Unreal, not played.

## Up to the second floor (9.19)

**Stairs** take one 4 x 4 m tile: the flight on one half, a landing level with the floor above on
the other. Five logs, no research. Aim at a floor tile with nothing above it; R turns them by 90
degrees. Walls stand on the edges of the landing and a roof goes over it, as with any upper floor.

**A ladder** leans on the outside of a wall. Six branches and two ropes, after Cordage. F climbs up
or down, over a railing, onto an upper floor or a flat roof. Players only: villagers and raiders
do not climb, and nobody climbs while pulling a sled.

**Villagers and raiders** take the stairs when their goal is on the other floor: beds, benches and
stores upstairs work. Upstairs people walk round the hole and the walls up there, downstairs round
those below. Raiders without a rifle leave somebody alone who stands on a floor with no stairs.

## A better wall where the old one stands (9.19)

Pick the better piece in the build menu and aim at the weaker one: it snaps into the same slot, the
readout says what it replaces, and half of the old material comes back. The roof, the door and
whatever stands on a floor stay. A window wall may replace a full wall of any material, and back.

| Material | Strength of a wall | Cost of a wall | Research | Mended with |
|---|---|---|---|---|
| Timber | 650 | 3 logs | none | log |
| Reinforced (door only) | x 1.6 | 2 plates, 2 rivet sets | none | scrap metal |
| Stone | 1105 | 3 stone blocks | none | stone |
| Steel | 1625 | 4 plates, 3 rivet sets | Metalwork Tier 1 | scrap metal |
| Composite | 2210 | 3 plates, 4 rivet sets, 4 ceramic plates, 3 polymer sheets | Metalwork Tier 2 | scrap metal |

New pieces: stairs, ladder, steel wall, steel window wall, steel door, steel gate, composite wall,
stone half wall. Weather eats steel half as fast and composite a fifth as fast as timber.

## How it is wired (9.19)

- `Kind::Stairs`, `Kind::Ladder` in `Private/QRFrameRules.h`, prices in `BetterOf`
  (`Private/QRFramePiece.cpp`) and `GATE_PIECES` of `qr_seed_data_tables.py`; `test_progression.py`
  compares the two.
- `Public/QRStairRules.h` holds the shape and the next step of somebody on stairs, test
  `stair_rules.cpp` (22 364 walks up and down round every arrangement of walls). `Private/QRStairs.cpp`
  is asked by `FQRNPCMovement::StepToward`.
- `AQRFramePiece::Replaced` finds what a piece may take the place of; the swap happens in
  `UQRBuildModeComponent::PlaceSolved`, so a guest's request goes the same way as a new piece.
  The id of the wall stays.
- Saving needs no new field: a piece is saved by its id, place and condition.

## Check in the editor (9.19)

1. Build a room of 2 x 2 tiles, an upper floor on three of them, stairs in the fourth. Walk up and
   down, also with a wall at the foot and one at the top. Do the steps rise towards the landing's
   far end? If the model runs the other way, `Fit` in `QRFramePiece.cpp` needs a half turn.
2. Put a bunk upstairs, assign somebody, wait for night. Watch them go up, sleep, come down.
3. Lean a ladder outside, climb over a half wall, climb back. Try it under a ceiling.
4. Swap a timber wall under a roof for stone, then steel. Swap a door that is open.
5. Do 3 and 4 as a guest.
6. A raid while everybody is upstairs, once with stairs and once with a ladder.
7. A raid on a depot upstairs, once with stairs (they come up, fill the sack, go down the same way
   and leave) and once with a ladder (they look for another store). Then a depot against the inside
   of a wall: from outside they have to break in first.

## Machines wear and stop (9.20)

Everything on the power grid and every bench that can run on power wears, 0 to 100 %. From 25 % on
it can break down. What a player sees:

- A line when it happens: "Broken down: Grinder. It needs 2 x Fastener Set." Hours slept through
  are told in the morning.
- A broken generator, panel, bank or light gives and takes nothing. A broken relay parts the line.
  A broken bench keeps its job and its parts and waits.
- F with the parts in the pack repairs it. A worn machine is serviced with the part in the hands.
- An Engineer does both from the stores: broken machines first, worn ones from 40 % on. Missing
  parts show at the office: "Stock fastener sets and fuse links, a machine needs work".
- The grid overview (crouch and F) lists what is broken and what it needs.

| | Wear a day at full work |
|---|---|
| Fuel Generator, Machine Bench, Grinder | 5 |
| Wind Spire | 3, in dust or acid 9 |
| Solar Array | 2, in dust or acid 6 |
| Battery, Floodlight / Heater / Relay | 2 / 2.5 / 1 |
| Beacon Array | 6 |
| Chem Bench, Polymer Vat | 4 |
| Electronics Bench, Armory Bench | 3 |
| Remnant Printer | 11.7 |

At rest a fifth of that, switched off nothing. Chance to stop in a day: (wear - 25) / 250, so 10 %
at half worn and 30 % at the end. A generator that always runs and is never looked after stops after
13 days on average; one an Engineer looks after, once in about 90 days. A worn generator, panel or
spire gives less from 50 % on, down to half. One part takes off 80 % of the wear; a broken machine
wants 2, the printer and the beacon 3. Fastener Set for what turns, Fuse Link Pack for the rest, both
from the Anvil Forge. Nothing wears in creative.

### How it is wired

- Rules `QRLogistics/Public/QRUpkeepRules.h`, test `upkeep_rules.cpp`. State `FQRUpkeep`
  (`QRUpkeep.h`) on `AQRPowerPiece` and `UQRCraftingComponent`, replicated.
- `UQRPowerGridSubsystem::Wear` ages everything in the grid's own step of two seconds and in the
  steps of a slept night. `Private/QRMending.*` knows the parts and does the repair, for the player
  and for `UQRHaulerComponent` (`EJob::Service`).
- Saved in v16 as `MachineWear` and `bBrokenDown` on `FQRBuildableSaveData`; older files load as new.

### Check in the editor

1. Set `Harmless` to -200 for a moment: a machine stops at once. Read the message, the prompt, the
   bench panel and the overview.
2. Repair one with the parts in the pack, one as a guest, one by an Engineer from a depot.
3. Break a relay with lamps behind it. They go out and come back with the repair.
4. Save with a broken bench that has a job in it, load, repair: the job goes on.

## Open

- Builders do not swap walls by themselves; there is no work order for it.
- Hand benches, fires, kilns, pumps and pens do not wear.
- The leader directives that ask for calibrated benches or a serviced grid are still left out
  (`leader_directives_coverage.md`); they could count repairs now.

## Decisions for the user

| Decided | The other way | Where |
|---|---|---|
| Climbing a ladder is one key press that puts you at the other end | an animated climb | `AQRCharacter::DoInteract`, `AQRFramePiece::LadderEnd` |
| Villagers and raiders cannot use ladders | let them | `Private/QRStairs.cpp` |
| Stairs need no research, a ladder needs Cordage | gate both | `BetterOf` in `QRFramePiece.cpp`, `GATE_PIECES` |
| One flight fills a 4 x 4 m tile and has no rail | a steeper flight in half a tile | `Public/QRStairRules.h` |
| A swap costs the full price and gives back half of the old wall | pay only the difference, as the design says | `GiveBack` in `QRBuildModeComponent.cpp` |
| The design's six wall grades are four here (timber, stone, steel, composite); its strengths are used as ratios | palisade and Remnant barrier as well | `Grade`, `Times` in `Public/QRDefenceRules.h` |
| Raiders take the stairs to a store upstairs and reach none through a wall (user, 2026-12-24; was from below) | from below | `UQRRaidPartyAI::AtStore`, `QRStairs::SameFloor`, `QRStairs::Street` |
| Every machine has its own wear; the design keeps one debt for the whole base | one number for the base | `Public/QRUpkeepRules.h` in QRLogistics |
| Wear a day, 25 % harmless, 80 % off per repair, 2 or 3 parts | softer or harder | the constants at the top of the same file |
| Machines wear at every difficulty, never in creative | a switch of its own | `UQRPowerGridSubsystem::Wear` |
| Fastener Sets and Fuse Link Packs are the spare parts | an own "spare parts" item | `PieceWants`, `BenchWants` |

New pieces: Stairs, Ladder, Steel Wall, Steel Window Wall, Steel Door, Steel Gate, Composite Wall,
Stone Half Wall. No new items, no new keys, no names of people or places.
