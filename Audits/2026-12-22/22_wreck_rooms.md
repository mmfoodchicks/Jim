# 22 | Locked rooms in the wrecks (22 December 2026)

GDD 5 gives every wreck "a primary loot identity, a small amount of general
salvage, and 0-3 gated compartments that reward better tiers", each with 0-3
access tags. Until now a wreck asked for one tool and that was it. The rooms
exist now: 20 of them in nine wrecks. Nothing here has been built or played yet.

## What the player gets

- A steel door on the hull, or free-standing where a hull has no good wall. F
  works on it, F again stops. What is done stays done, also in the save.
- Each lock is one step of work with its own tool, time and noise:

| Lock | Needs | Seconds | Heard at |
|---|---|---|---|
| Jammed shut | pry bar | 6 | 14 m |
| Welded shut | cutting torch | 14 | 26 m |
| Lock is dead | power coupler and one battery cell, or a live power piece within 12 m | 8 | 6 m |
| Out of reach | rope reel | 5 | 5 m |
| Sealed | nothing | 3 | 3 m |
| Open | clearing it out: 3 s, 12 s where it is dangerous | | 4 m |

- The best things need two locks. Two locks lift the best find by 1.4 tiers on
  average. Deeper wrecks hold better things (GDD depth bands).
- Behind some doors it is dangerous. The danger comes out when the door opens
  and stays until 20 s after the room is empty, so waiting outside is no way
  round it. Clearing out can be done in two goes.

| Danger | Without gear | Gear |
|---|---|---|
| No air | a full breath lasts 15 s, a room takes 12 | Filter Respirator, face |
| Contaminated | poisoned after about 11 s; it fades slowly, so a second trip counts on top | Sealed Suit and respirator together keep all of it off, one of them about half |
| Freezing | 1.6 health a second | Thermal Underlayer, legs; a fire or heater close by |
| Radiation | 3 health a second | Sealed Suit, chest, takes three quarters of it |

- The respirator's filter now wears out, about ten minutes of bad air each. The
  same counts in the hazard belt.
- New: **Sealed Suit** (Chem Bench, Tailoring T2). The **Thermal Underlayer**
  can now be worn.
- Certain finds: the flight recorder of the Command Bridge and the sensor
  cabinet of the Avionics Mast hold ship records (MQ_021). One part of the
  escape craft lies in each of the Engineering Core, the Command Bridge and the
  Whitebox Medbay (MQ_025).
- Wrecks have the encyclopedia's names on the map and in the prompt: Meridian
  Hull Scar, Galley Rib Three, Whitebox Medbay, Tallfall Avionics Mast, Nadir
  Power Cradle, Blackglass Armory.

## How it is built

- `QRWreckRules.h`: rooms, steps, loot, all numbers. `QRHazardRules.h`: what the
  dangers do. Both tested without the engine (`wreck_rules.cpp`,
  `hazard_rules.cpp`, `test_wreck_loot.py`).
- `AQRWreckHatch`: one room. Works on the server, everybody sees the door, the
  percent and the danger. Done steps are ids in the looted list, so no new save
  field. `QRWreckRooms`: finds the place. In the two walk-in wrecks the places
  are fixed; elsewhere it looks for a wall in 72 directions. Run against the
  real hull models on flat ground: 574 of 600 doors on a wall, the rest in the
  open.
- `UQRExposureComponent` on the player: what bad air, contamination, cold and
  radiation do. One door for all of them: `Feel(What)`. Weather uses it next.
- A thing that names its key in the middle of its prompt no longer shows it
  twice (power pieces).

## Map review (report 18), closed

A second reader went through the map. Fixed: everybody standing at a Map Board
now sees pins, ground and rubbed-out marks as they change, not only the player
who pressed F. An animal you fed once and gave up on goes back to the wild
instead of standing there for the rest of the session. Two other points were
already in the code. Left: one idle timer per other player on a guest's
machine; stopping it could break a guest whose body arrives late.

## Open

- The door, its frame and the ladder are plain blocks with one Fab door
  (`ART_NEEDED.md`). No hand animations.
- Tools do not wear: TOL_ things have no durability anywhere.
- An old save rolls the rooms fresh; that is right, they were never opened.

## Check in the editor

1. New survival world, `qr.DiagnoseWrecks 60` near a wreck: does a door stand
   there, straight, on the ground, with room in front of it?
2. F without the tool: the line says what is missing, no key shown. With a pry
   bar: percent runs, sound, walking off stops it, coming back goes on.
3. Cutting torch: sparks, animals within 26 m react, the noise bar jumps.
4. Isolation Ward: yellow mist when it opens. Without gear the breath bar runs
   and poisoning follows. With respirator and suit: nothing.
5. Loot lies in rows in front of the door and can be picked up.
6. Save in the middle of a two-lock door, load: the first lock stays open.
   Clear a room, load: it stays empty.
7. A guest works on a door: the host sees the percent, both see it swing open.
8. Bore Eight and the two walk-in wrecks: doors on the inner walls.
