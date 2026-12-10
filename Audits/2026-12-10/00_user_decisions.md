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
