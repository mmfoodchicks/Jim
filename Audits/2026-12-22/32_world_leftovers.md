# 32. The edge of the world, and what the land remembers

Backlog 2.5, 2.6 and 1.7. Written 23 December 2026, type-checked offline, not built or
played. Reviewed by nobody but the author.

## A. The edge of the world (2.5)

Encyclopedia 19059–19085: a belt of wind and dust that gets worse the further out you
go, takes the map away, and ends in a wall nobody passes. Rules, free of the engine:
`Public/QREdgeRules.h`. In the world: `QRWorldEdge.*`.

**What was wrong before.** The belt took your breath and that was all. Behind it the
ground simply ended: walk on and you fell for minutes, then the engine deleted your
character, pack and all.

**What a player notices.**

- 60 m before the belt the first gusts, and a line: "Dust ahead, to the north. The wind
  only gets stronger out there, and nobody can breathe that air."
- The dust thickens step by step (the dust storm's looks, sound and fog, whatever the
  weather does elsewhere).
- The wind pushes back. Out at nine tenths of the belt it takes 70 % of every step
  outward; at the wall, 40 m before the ground ends, all of it. Along the rim and back
  in cost nothing. A mount leans into it like a person.
- The air gets worse with it: from 0.6 to 1.8 times what the belt took before. A
  respirator still helps, and its filter wears that much faster.
- Guns foul as in a dust storm.
- The map stays open, but no longer says where you are: "You are somewhere in the dust
  to the north." The Map Eyepiece loses your mark too.
- Whoever gets past the wall anyway (a jump, a shove) is set down in front of it.

On the 8 km test map the belt begins at 3,400 m, the wall stands at 3,960 m. On the
64 km map: 27.2 km and 31.96 km.

**No ground under the feet.** Anywhere: whoever falls 30 m below the place they last
stood with no ground for two kilometres underneath is put back there, with a line. The
engine no longer deletes a player who falls out of the world. A canyon with a floor
still hurts.

Console (host): `qr.Edge` says where the edge is, `qr.Edge 300` puts you 300 m in front
of the wall.

**Left:** a wall one can see from afar is on the art list.

## B. Half-done work is still there tomorrow (1.7)

- A tree remembers the axe strokes in it and a boulder the pick's, when you walk away
  and when you save. It heals after its usual time to grow back.
- A dead animal you were cutting up is there again after a load: the same body in the
  same place, with the cuts it had left, as spoiled as it was. Before, it was gone, meat
  and all. The handful that falls out of a small animal was saved already.

Saved (v16): `Work` on `FQRHarvestNodeSaveData`; `FQRCarcassSaveData` per body.

A guest who joins late now sees a dead animal lying there; it used to fall over again.

## C. A way on foot to everything (2.6)

Master GDD 4: "Validate traversal connectivity from PlayerStart to each depth band and
at least one key biome instance." When a new world is made, `QRWayCheck` looks for a way
from the start to every depth and every kind of land, walking the real ground (50 degrees
at most). The answer is one line in the log, `[QRWays]`, with a warning for each place
that can't be reached. It takes a quarter of a second at most, behind the loading screen.
`qr.Ways` repeats it with the length of each way.

It only tells. The ground comes with the level, so a map that fails is mended in the
editor.

Measured on the side: in 2,000 made-up worlds of 8 km and 60 of 64 km no kind of land was
ever missing. Ridge Shadows can get small on the 8 km map (under 0.25 km² in 6 of 100).

## Test

`Tools/Tests/edge_rules.cpp`, `way_rules.cpp`. In play (host unless it says so):

1. Log after a new game: `[QRWays] 18 of 18 depths and kinds of land …`.
2. `qr.Edge 600`, then walk outward: the line about the dust, thicker air and fog, a
   slower pace, the second line, the wall. The picture must not jump or stutter.
3. The same on a mount, and as a guest: no rubber-banding against the wind.
4. In the belt with and without a respirator: how long the breath lasts.
5. `ghost`, sink through the ground, `walk`: after 30 m of falling you stand where you
   last stood, alive.
6. Three axe strokes into a tree, save, load, go on: "Chopping 4 / 7", not 1.
7. Kill a boar, make one cut, save, load: it lies there, still; the rest comes off it.
   Look at how it lies: on its side, not standing and not falling over again.
