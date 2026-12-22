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

## Direction and team, 2026-12-21 and 2026-12-22
- **2026-12-21:** Codex (the art model) has gone dark: "if you can do this whole thing without Astra, go for it". Art and code are both Claude's. At the end, list only what Claude truly cannot make.
- **2026-12-21:** two more Fable agents allowed; "When they are not reviewing they are building". This replaces "one Fable at a time, review only" from 2026-12-10.
- **2026-12-22:** "I mean you can keep 4 agents": at most four at once. Keep each one tightly scoped.
- **2026-12-22:** "why are we focusing so hard on atlas ... id rather focus on the core gameplay and everything". ATLAS is parked. Player, inventory, weapons, survival and wildlife come first. "No thats fine id rather do all that": the prologue, farming and leader missions stay in.
- **2026-12-22 (replaces the two agent rules above):** "Don't use so many agents, bring it back to 4 3 opus, including you, and a fable reviewer". Four in all: the main session and two Opus agents build, one Fable agent reviews and does not build.
- **2026-12-22, 12:03 UTC:** "I would rather code the whole game than work on art, mark down all the art needed as you go then we circle back". No art work until the code is written. The code list is `CODE_BACKLOG.md`, the art list `ART_NEEDED.md`.
- **2026-12-22, 12:19 UTC (replaces the agent rules above):** "Add 1 more opus agent and 1 more fable now that we are doing strictly coding". Six in all: four Opus (the main session and three builders) and two Fable agents that only review. It holds while the work is code.
- Not answered yet: who the Final Clan is and when the journal first records them; depot UI style; BLD_ pieces outside creative.
