# User design decisions (2026-12-10)

Answers to the batched audit questions. These gate the "user-gated" gaps in the slice files.

| Question | Decision | Gates |
|---|---|---|
| Water / drinking | **Drink + canteen.** <br>• Press E at water to drink. <br>• Add a canteen you fill at water. <br>• Add a boil/purify recipe; raw water carries a small infection chance. <br>• Items, recipes and tech nodes follow the mirror rule. | Slice 1 G1 |
| Ammo | **Survival real, creative free.** <br>• Survival uses real magazines and reloads from AMO_ items in the inventory. <br>• Creative keeps unlimited ammo. <br>• Survival/creative is a mode flag saved per game. | Slice 1 G4, G9; Slice 2 G6 |
| Flora gathering | **Spawn + tools.** <br>• Worldgen places harvestable flora per biome. <br>• E gathers; some yields need the right held tool. <br>• Plants regrow over game hours. | Slice 3 G1 |
| Body temperature | **Later.** Logged as a gap, not in this pass. | Slice 1 G3 |

Still open, to ask later:
- Depot UI style (S2-G1)
- MED_SPLINT / MED_ANTITOXIN
- MED_ ids into the CSV tables
- Pump damage (12x8 kept)
- Food-value seeding into the CSV
- BLD_ pieces outside creative (S2-G7)

## Slice 4 answers (NPCs / colony / raids), 2026-12-10

- **Raid target: the colony.** Faction raiders march on the player's village or base, not on the player. They aim at a live colony anchor, not a stale position. Camps stop raiding each other.
- **Who fights: by morale.** When raiders arrive, each colonist reacts by morale: **great → fights**, **good → hides**, **bad → flees**. Fighters carry no gun: they must first **run to an armory station to collect one**, then engage. (This supersedes "Guards only".)
- **Plots and depots: both.** The starter village comes with a few farm plots and one depot, and both can also be built as build pieces.
- **Old raid system: Concordat = super-camp.** Fold the Vanguard Concordat into the working camp-sim raid system as one large late-game faction. Delete the dead raid-scheduler path.
- Not asked yet, Opus defaults: Q4, the colony leader, is a GameState-level leader (S4-G2 proposal). Q6, the dead `AQRNPCSurvivor` / `UQRNPCRoleComponent` stack, is left in place and logged, not deleted.

## Slice 6 (crafting / research), asked 2026-12-10
- **Research points:** both. A Research Bench where you spend supply items (per `DT_Research`), plus small passive points from crafting, harvesting and studying remnant sites.
- **Stations:** real stations. Each recipe needs its named station; the 12 stations become build pieces with mesh fallbacks, and the starter colony gets a Camp Workbench.

## Slice 5 (worldgen), asked 2026-12-10
- **World seed:** roll a new seed per New Game (logged and saved). Existing saves keep their world.
- **Harvestable vs decoration:** remove harvestable species from the decoration scatter; those plants appear only as real, gatherable nodes, spawned a bit denser.

## Standing instruction, 2026-12-10
- "For now on in the interest of time cause I'm working. Just do all recommended changes. Unless it's mega mega important, scour all the plans and MD's first." → Opus takes the recommended option on design questions without asking, after checking the plans and docs. It only asks on something critical.
