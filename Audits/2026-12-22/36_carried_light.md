# 36. A light to carry

23 December 2026. Rules tested (`Tools/Tests/carry_light.cpp`), type-checked offline. Not
built in Unreal, not played.

There was nothing in the game to hold against the dark, neither at night nor in a cave.
The Visual World Bible lights both with headlamps; numbers are ours (`QRCarryLightRules.h`).

| | Resin Torch | Headlamp |
|---|---|---|
| From | by hand: stick, plant fiber, resin nodule (Firecraft) | Electronics Bench (Electronics Tier 1), or avionics and luggage wrecks |
| Works | while it is in the hand | from the pack, both hands free |
| Lasts | 8 hours (a night is 12), a third of that in heavy acid rain | 30 hours |
| Then | burnt out and gone | takes a Battery Cell from the pack by itself; fills beside a powered grid in 3 hours |
| Goes out | under water | in a magnetic storm |
| Light | about 9 candela all round, flickers, gutters at the end | 130 candela in a cone, 42 m |

**L** puts the torch in the hand out and lights it again; without a torch it switches the
headlamp. Without either it says so.

In the dark a light is seen: raiders and hunting animals notice its carrier from a quarter
to a third farther off. By day it makes no difference.

`UQRCarriedLightComponent` on every player: the host uses the items up (durability is burn
time and charge, so nothing extra is saved), every machine makes its own lights, so guests
see each other's.

## Check in the editor

1. Torch in the hand at night and in a cave: bright enough to walk by, not blinding? Is
   the flame on the end of the stick, not on the hand?
2. The own body's shadow must not cover the headlamp's cone, looking down included.
3. A guest's torch and headlamp seen from outside.
4. Burn one down (`Durability` 100 to 0), have the message and an empty hand after it.
5. Lamp empty with a Battery Cell in the pack, and without one.

## Open

Colonists carry none. No models: a club and a small sight stand in (ART_NEEDED.md).
