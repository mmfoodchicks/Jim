# 04 — Fauna streaming and butchering (2026-12-22)

Nothing here ran in Unreal. Each claim says how it was checked:
**[check.py]** = type-checked by `Tools/CompileCheck/check.py`, **[test]** = a standalone
g++ test I ran, **[read]** = only read. No commits were made.

## 1. What a player notices

**Wildlife everywhere.** Walk anywhere on the map and herds are there, about 14 animals per
km² before the biome's own multiplier, instead of one per 2 km². The same valley holds the same
herd on every visit. Herds stand on wet ground around dawn and dusk and in cave country at
night where the territory has it. Hunters sit toward the nearest herd and are about twice as
common after dark. Kill three of a herd of five and two are there tomorrow; one returns every
36 game hours.

**Butchering.** A kill no longer spills loot. The body stays, the prompt reads
"Butcher: <species> carcass", and each tool stroke takes a cut:

| In hand | Result |
|---|---|
| Knife, stone flake, machete | everything: meat, hide, sinew, glands, bone |
| Axe, pick, sickle | meat and bone; that cut's hide, sinew and glands are wasted |
| Bare hands (F) | one scrap of raw meat (two from bodies of 120 kg and up), then "Needs a cutting edge. Knap a stone flake (B)." |

A 25 kg runner is 2 strokes, a 90 kg boar 4, the 900 kg hauler 12. Meat spoils by carcass stage
and scavengers eat it off the body. A stripped body goes after 40 s. Swarms and anything
under 8 kg still drop their table on the ground.

## 2. Fauna streaming

### Design decisions (made without asking, as instructed)

| Question | Choice | Why |
|---|---|---|
| Territory size | 3 worldgen cells a side (384 m at the default 128 m) | lines up with the biome grid, so a territory has one biome |
| Density | `FaunaPerKm2 = 14`, cap `MaxLive = 90` | about 16 animals in the 520 m ring of one player; four players fit under the cap |
| Time of day | prey is the same day and night; hunter chance x0.8 by day, x1.6 at night | "same valley, same herd" must hold; the rule data has no day/night field |
| Recovery | one animal per 36 game hours | GDD names no number; a herd of five wiped out is back in 7.5 days |
| Tamed animals | count as lost from their territory | stops the wild twin appearing next to a tamed mount after a load |
| Wounded animals | never despawned, with no time limit | brief says never; they still count against the cap |
| Routes | where the herd *appears* follows the clock; live herds do not migrate | cheap and deterministic; live migration needs controller work |

### How it works [check.py for the engine code, test for the rules]

- `Public/Wildlife/QRFaunaCells.h` (new, engine-free): slot roll from (seed, cell, slot), member
  offsets, day's round, hunting memory, appear and leave rules.
  `Tools/Tests/fauna_cells.cpp` **[test, passes]**: same roll every time over 19,200 slots, prey
  independent of the hour, 1.97 prey per territory over 90,000 territories, hunters under 5% by
  day and double at night, recovery clock (part hours carry over, a backwards clock changes
  nothing), appear and leave tables.
- `Public/QRFaunaStreamer.h`, `Private/QRFaunaStreamer.cpp` (new) **[check.py: 0 errors]**:
  - Every 0.25 s: for each player controller's pawn, territories within 520 m get their three
    slots rolled. A group is set up only if its anchor is over 120 m from every player and, inside
    260 m, behind someone's back or behind terrain (one line trace). Otherwise it is retried.
  - Each frame: 2 queued animals spawn (8 behind the loading screen). Each takes one ground
    trace; the first hit must be real ground that blocks pawns and is walkable for that species.
  - Every 1 s: its own member lists are walked. Dead or tamed members are written to the
    territory's memory. Beyond 720 m from everyone, calm, unhurt, wild members that are not in
    front of a player (or are over 1000 m away) are destroyed, 8 per sweep at most.
  - No all-actor scans. `TActorIterator` is used only by class for the streamer itself (save and
    first use) and once a second for the worldgen spawner until it is found.
  - Species meshes and clips start loading when a territory is first rolled.
  - `qr.FaunaStream` (default 1): 0 before starting a game gives the old one-shot fill; 0 during
    play removes the calm streamed animals. `qr.FaunaStream.Log 1` logs each herd set up or let go.
- `QRWorldGenSpawner` (fauna parts only) **[check.py]**: new public `FindFaunaRule(Biome)`;
  `BeginFaunaPlan` creates the streamer and leaves the plan empty in a game world, so
  `StepFaunaPlan` returns true at once and `IsFaunaSpawnPending()` is false. I read
  `QRGameModeWorldBuild.cpp` lines 693–835: both fauna steps fall through with zero planned
  **[read]**. Editor buttons keep the old fill. `SpawnStarterFaunaBurst` is untouched.

### Saved fields for you (v16 step)

```
// QRSaveTypes.h
USTRUCT() struct FQRFaunaCellSave {
    UPROPERTY() int32  X = 0;
    UPROPERTY() int32  Y = 0;
    UPROPERTY() uint8  Slot = 0;
    UPROPERTY() uint8  Lost = 0;
    UPROPERTY() double AtHour = 0.0;   // game hour (GetTotalGameHours) the recovery clock last moved
};
// FQRGameSaveData
UPROPERTY() TArray<FQRFaunaCellSave> FaunaCells;
```

- Capture (GameMode, with the other world capture): `TArray<FQRFaunaCellRecord> R; AQRFaunaStreamer::Capture(GetWorld(), R);` then copy field for field.
- Apply: copy back and call `AQRFaunaStreamer::Restore(GetWorld(), R);`. It may run before
  worldgen; it creates the streamer if needed. It must run **after** `WorldTimeSeconds` is
  restored, and before or after `RestoreTamed`, either order.
- Migration: older saves have no records, which means "nothing hunted". No conversion.
- Only slots that have lost animals are stored, so the array is small.

## 3. Butchering

- `Public/Wildlife/QRButcherRules.h` (new, engine-free): part kinds from the item id, cuts by
  mass, hand tears, share per cut. `Tools/Tests/butcher_rules.cpp` **[test, passes]**: shares
  always add up to the whole for 0–40 items over 1–12 cuts, hide first and bone last, and the
  weights below.
- `Public/QRCarcassBody.h`, `Private/QRCarcassBody.cpp` (new) **[check.py]**:
  `AQRCarcassBody : AQRHarvestableBase`. It has no mesh; its interact sphere sits on the toppled
  body. It rewrites `HarvestYields` after every cut through `OnHarvested`. No edit to
  `QRHarvestableBase`, `QRCharacter*` or `Source/QRItems`.
- `QRCarcassSite` **[check.py]**: `Attach(Body)`, `Stripped()`; meat on the body counts for
  `HasFood`, `Feed` and the stage spoilage, so scavengers and predators already drawn by
  `FindFood` now eat the body itself.
- `QRWildlifeBase` **[check.py]**: `OnDied` lays a carcass body instead of scattering when
  `MassKg >= ButcherMinMassKg` (8). The dead skeletal mesh now ignores the Visibility channel so
  a swing reaches the carcass.

### Yields against the 38 kg limit [test, weights from DT_ItemStats.csv]

| Animal (top of its table) | Strokes | Knife | Axe |
|---|---|---|---|
| Glasshorn runner, 25 kg | 2 | 4.2 kg | meat only |
| Ashback boar, 90 kg | 4 | 17.4 kg, one trip | 9.6 kg, no hide |
| Pillarback hauler, 900 kg | 12 | 72 kg, two loads | less the 20 kg of hide |

I did not change any death table or item number.

### Things that depend on engine behaviour I could not run

1. **Axes and picks match through the parent tag `Tool`.** `RequestGameplayTag("Tool", false)`
   should be valid because `Tool.Knife` is registered natively. If it is not, the code falls
   back to knife only, and an axe gets "Wrong tool. This needs a cutting edge."
   An explicit axe tag was not usable: `QRIsTreeNode` would treat the carcass as a tree and fell it.
2. **A pick takes two swings per cut** (`WorkPerYield`), by the existing swing code.
3. **Clients see the prompt but not the yields** (`HarvestYields` is not replicated). The client
   copy carries one placeholder entry so "Butcher (left click)" shows with any tool in hand.

## 4. Lines I need from you

None for butchering. For streaming only the save glue in §2. Optional, in `QRCharacter.cpp`
`UpdateInteractPrompt`: nothing needed, `GetInteractVerb()` is already virtual.

## 5. PIE checks

1. New Survival: loading screen finishes; log has `fauna: streaming around players`.
2. `qr.FaunaStream.Log 1`, walk 2 km in a line: herds logged ahead, "let go" behind, no hitch.
3. Console `stat unit` while sprinting or riding: no spike when a new species first appears.
4. Note a herd's place, walk 1.5 km away and back: same species, same count, same spot (by day).
5. Kill two of a herd, leave, return: two fewer. Sleep two days: back to full.
6. Wound an animal, leave 1.5 km, return: it is still there.
7. Tame a courser from a herd, save, load: one mount, and no wild twin beside the herd.
8. Co-op guest 2 km from the host: animals around the guest too.
9. Animals never appear on tree canopies, wreck roofs or inside the village.
10. `qr.FaunaStream 0` in play: calm animals vanish; restart with 0: the old fill runs.
11. Kill a boar with a flake in hand: body stays, 4 left clicks give meat, hide, sinew, tusk, bone.
12. Same with a stone axe: meat and bone, no hide. Confirms the `Tool` parent tag.
13. Bare hands, F on a body: one raw meat, then the flake hint.
14. Kill a hauler: 12 strokes, "Pack full" partway, second trip finds the rest unless it spoiled.
15. Leave a body 3 game hours: less meat on it; scavengers feed on it.
16. Swing at the body while standing on it: it butchers, it does not "hit" the corpse.

## 6. Still open

- Live herds do not walk their route; only the appearance point follows the clock.
- The starter burst (13 animals near the start) is outside the cap and the memory.
- Half-butchered bodies and their carcass sites are not saved (same as before for loot).
- A stripped body vanishes whole after 40 s; there is no skeleton mesh.
- Wounded animals persist with no limit and hold cap space.
- Animals are not placed by navmesh reachability, only by walkable ground.
- The legacy `AQRWildlifeActor` still scatters loot.
- From job 1, unchanged: dog for guests, rider reach on tall mounts.

## 7. Checks run

- `check.py --files` on QRFaunaStreamer, QRWorldGenSpawner, QRCarcassBody, QRCarcassSite, QRWildlifeBase,
  QRGameModeWorldBuild, QRScavengerFlight, QRCharacterFieldStudy: **0 errors, 0 warnings**.
- Whole tree once (359 files): **14 errors, none in the files above.** They are in
  `QRCraftingWidget.h/.cpp` (GENERATED_BODY at line 180, private members), `QRCollisionCheck.cpp:60,95`,
  and `QRLeaderDirectives.cpp:265` / `QRMissionDirector.cpp:538` (`AQRCharacter::NotifyHUD` is private).
- Tests, `g++ -std=c++20 -Wall -Wextra -Werror`: fauna_cells, butcher_rules, carrion, fauna_placement,
  wildlife_ecology, mount_rules, dog_follow all pass.
- Brace balance 0 on every new or touched file. `git diff` of QRWorldGenSpawner.cpp also shows another
  agent's loot-table rows; mine are `FindFaunaRule`, the include and the block in `BeginFaunaPlan`.
