# Crops you can see, hauling, stance and noise (22 December 2026)

Type-checked offline and tested as rules (`Tools/Tests/crop_rules.cpp`,
`sled_rules.cpp`, `noise_rules.cpp`). Not yet built in Unreal or played.

## What a player notices

**Crops**

- **A sown bed shows its crop**: four rows of five plants. Sprouts, young plants,
  grown plants, and ripe ones with the crop lying at their foot. After the harvest
  the bed is bare again.
- **Trouble shows.** Contaminated: a third of the plants are missing, the rest
  droop and stay short. Mutated: crooked and overgrown, and a mutated potato is a
  different plant.
- Beds hold tubers and potatoes today. The potato has no model, so a leafy plant from
  the biome pack stands in and a tuber lies beside it. Reed, cap, cup and thorn crops
  have their plants ready for when something sows them.

**Hauling**

- **Travois and drag sled do something.** "Set down" in the item menu, or just
  dropping one, puts it on the ground in front of you.
- **F opens it** in the same panel as a depot: load, take, load everything loose
  within 4 m, unload everything into a depot within 8 m, pack it up when empty.
- **Crouch and F takes the rope, F lets go.** The figure on the HUD leans into it.
  While you pull, F still does what the prompt offers (a door, a stone, a bench); with
  no prompt on screen it lets go.
- It follows behind you, swings round in turns, tilts with the ground and slides
  along trees. It has no body for people, so it cannot push or trap you.
- No running, jumping or vaulting while you pull. The rope goes over the shoulder,
  so your hands stay free for a tool or a gun.

| | Holds | Pace empty / full | Made in the hands from |
|---|---|---|---|
| Travois | 80 kg, 32 stacks | 92 % / 50 % | 12 sticks, 1 raw hide, 3 rope |
| Drag sled | 130 kg, 48 stacks | 92 % / 50 % | 8 glassbark planks, 4 sticks, 2 rope |

Both come from one new field note, Hauling, right after Cordage. A heavy pack
slows you as well; the two together never go below 28 %.

**Stance and noise**

- Under the vitals: a small figure (standing, crouched, riding, hauling), a thin
  "Noise" bar and how far your steps carry in metres.
- On plain ground: 2 m standing still, 4 m crouched, 10 m walking, 24 m running.
  Gravel, wood and wreck metal are louder, sand and snow quieter. A full pack and
  a sled add noise. Storm and rain cover it.
- A shot or a tool blow makes the bar jump and fall back.
- **Animals hear by the same number.** Raiders notice a crouched person at half the
  distance and a runner from up to half as far again.

## Decisions

- The design gives the noise formula but no values, names both sleds without
  figures, and has no growth stages. Every number here is ours and sits in
  `QRCropRules.h`, `QRSledRules.h` and `QRNoiseRules.h`.
- The plain case of the noise rule equals what animals heard before, so hunting
  does not change on dirt with a light pack.
- One person per rope. Weight and stacks limit a load, not litres: it is an open bed.
- A sled is let go when the puller dies, mounts up or is suddenly far away.
- An older save with one of the two items on the ground gets the real thing.
- Sleds and their loads are saved (v16). Beds need nothing new: the rows are built
  from the state that was already saved and sent to guests.

## Where

`AQRFarmPlotActor::ShowCrop`; `AQRDragSled` and `UQRSledDrops` (`QRDragSled`);
`QRNoise`, `QRStanceArt.h`, `UQRVitalsHUDWidget::RefreshNoise`; data rows by
`qr_append_hauling_recipes.py`. These files hold a few lines that connect it:
`QRCharacter.cpp` and `QRHUD.h` (F, the shot), `QRCharacterUse.cpp` (Set down), `QRColonyBoard.cpp`
and `QRSettlementWidget.cpp` (the panel), `QRWildlifeAIController.cpp` with
`QRWildlifeEcology.h` (hearing), `QRRaidPartyAI.cpp` (raiders).

## Open

- Colonists do not pull sleds, and animals cannot be harnessed to one. Five leader
  requests in `DT_LeaderDirectiveBindings.csv` still say "no sled exists".
- How far a hunting animal picks a person out (`HuntNotice`) is still its own rule.
- A guest's meter jumps for shots, not for tool blows.
- No dragging sound. Logs, stone and planks on the bed are borrowed models.
- The documents also name prone; the game has no prone.

## Check in the editor

Run `qr_update.py` first (three tables changed) and restart.

1. New survival world: the camp has three tuber and three potato beds. A crop takes
   72 game hours; `QRAdvanceTime 12` in the console skips ahead. Look for sprouts,
   young, grown and ripe plants, standing on the soil and not in or above it. Harvest:
   bare at once.
2. Save and load with grown beds: the same rows stand there. When a bed is contaminated
   or has mutated (the prompt says so), it looks wrong from a few steps away.
3. Make both sleds by hand (or `QRGiveItem EQP_TRAVOIS`, `QRGiveItem EQP_DRAG_SLED`).
   Set each down on flat ground, on a slope and beside a wall: it lies on the ground,
   rope end towards you.
4. Load logs and stone, crouch, F, walk: it follows, turns, climbs, does not jitter
   and never pushes you. Try a doorway and a line of trees.
5. Compare the pace empty and full. Sprint, jump and vault are refused. F on a door
   opens it; F on open ground lets go.
6. Unload beside a depot, pack the sled up, then save and load with a loaded one.
7. As a guest: take the rope, walk 100 m, let go. The host sees the same path.
8. Watch the noise row while standing, crouching, walking, running, on wreck metal, in
   `QRSetWeather DustStorm 1` and when firing. At night, crouch past a sleeping animal
   at 6 m: it sleeps on. Walk past at the same distance: it wakes.

## Review (Fable) and what was fixed

- The sled's F box also stopped shots, vaults, dropped items and the build ghost. Only
  the F trace finds it now.
- A sled that slid under a raised floor stayed there. It comes up again when the person
  pulling it walks on that floor.
- Goods carried in the hands because the pack was full were not offered. Sleds, depots
  and the pack animal take them now (`UQRInventoryComponent::GetLooseGoods`).
