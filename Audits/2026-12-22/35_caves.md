# 35. Caves you can walk into

23 December 2026. Type-checked offline, the shape and the roof tested as pure rules
(`Tools/Tests/cave_rules.cpp`, `test_caves.py`). Not built in Unreal, not played.

The design names a place (CaveMouthDeepVein: ore, ambush, bad air) and cave-ins. It gives
no sizes and no numbers, so all of them are ours (`QRCaveRules.h`). Before this a cave was
a marker with a boulder on it.

## A. What a player gets

- **Eight caves in every new world**, from 620 m to 3.5 km from the start at the nearest,
  three sizes: two rooms, four, or five with a great room at the far end. Hollow rock
  standing on the ground, because the ground itself has no holes. They are on the map once
  seen and count as a roof in a storm.
- **It is dark in there.** Report 36: a torch or a headlamp.
- **Ore in the walls**, more and better the deeper: the veins grow back like others.
- **The roof.** Every piece of ore broken out strains the roof of that room by 10. From 50
  it creaks, from 75 stones fall, at 100 it comes down 2.4 seconds after the warning. The
  hall alone stands being emptied; the deep room does not. Left alone the rock settles by 4
  an hour. The study "Shoring Habit" makes every blow count up to half less.
- **Timber frames** (F, two logs and one Binding Rope, the place is marked by two sawn-off
  posts). Enough of them and the roof holds for good. Whoever stands by one that holds
  when the roof falls is spared.
- **A fall** costs up to 42 health and shuts the way. It can be dug away by hand, faster
  with a pick. Nobody can be shut in for good: the rubble can be dug from both sides.
- **Bad air** in the last small pocket of a large cave; what a survey crew left there, once;
  and something in the great room that looks like part of the floor until you are near.
  Killed, the room is empty for four days.
- **The miners' head** asks for three things now: two lights and six pieces of cave ore,
  two frames where a roof is strained, a fall dug away.

## B. How it is built

`AQRCave` (`QRCave.cpp` shape, skin, light and air; `QRCaveRoof.cpp` roof, rubble, frames,
crew's things, lurker). The host sends seed and size; every machine builds the same rock
from them. World generation version 5 places them; worlds made before keep their old
markers. Strain, frames, falls, the crew's things and the lurker are saved
(`FQRGameSaveData::Caves`, save v16). Trees, ore and animals are not put inside the rock.

Console: `qr.Cave` lists them, `qr.Cave 3` goes before the third, `qr.Cave fall` brings the
roof down over whoever stands in one.

## C. Check in the editor

1. `qr.Cave 1`: does the rock sit on the ground all round, no gap under the lower edge?
2. Inside by day: is it dark? Light must not leak through the skin; the fog and the
   automatic exposure must not turn it grey.
3. Walk every way without getting caught; crouch is not needed anywhere.
4. An animal and the dog follow you in (navigation inside a mesh made at run time).
5. Dig ten pieces in the deep room: creak, stones, warning, fall; dig yourself out.
6. Put up frames, dig on: the roof holds.
7. Save inside a cave and load: you are in it, not on top of it.
8. A guest sees the same rock and the same fall.

## D. Open

- Colonists do not go into caves; so nobody of theirs can be trapped (MINER_009 asks only
  for the fall to be dug away).
- The rock is made in code with the scanned rock material. Frame, rubble and sounds are
  stand-ins (ART_NEEDED.md).
