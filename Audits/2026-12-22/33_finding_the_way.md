# 33 | Finding the way, and people in a storm (23 December 2026)

Two pieces that belong together: a colonist who can't find a door can't go under
a roof either. Type-checked and rule-tested offline. Never built or played.

## A. People find their way

Villagers, colonists and raiders walk in a straight line, step by step, without a
navigation mesh. Until now any wall ended the walk.

**What would have happened**

- A colonist with a bunk in a cabin never came out again: every step was lifted
  45 cm to climb kerbs, and the lintel at 2.2 m stopped a body lifted that far.
- In a camp with a palisade all jobs behind a wall stopped.
- At night people stood outside their own cabin. "On the way to bed" counted as
  asleep, and a door does not open for somebody asleep.
- People who ran to hide found the door shut: it asked for their speed, which
  always reads zero (a villager is not a pawn).

**What happens now**

- `QRNPCStep.h`: a step tries the 45 cm lift, then 10 cm. That is what gets
  through a doorway.
- `QRWayfinder`: when the straight way is blocked, a search on a grid round the
  walker. First 24 m around, squares of one metre; when that finds nothing,
  the whole camp, 96 m each way, squares of two. The work is cut into slices of 1 ms a frame for
  everybody together.
- Walls and gates the camp built are known before anybody walks into them
  (`AQRFramePiece::GroundPlan`). Doors and gates that open for the walker count
  as open.
- Doorways are known too. The squares lie along one house; where another stands at its own
  angle, its door falls anywhere between them. In 3,840 tries from one cabin into another,
  one in twenty found no way (with two-metre squares nearly one in two), and its owner
  would have stood outside. Two squares are now moved in front of and behind each doorway:
  none fails any more.
- Raiders do not use this for walls: they still go straight and hammer. It only
  leads them round rocks and trees.
- Nobody searches again for 10 s after "no way".
- `qr.Ways.Draw 1` draws the ways.

Rules: `QRWayRules.h`, `QRDetourRules.h`; tests `way_rules.cpp`, `detour_rules.cpp`
(a palisade, a camp with one gate, a walled-in walker, four whole camps).

## B. A storm and the people in it

- **Under a roof.** In dust, acid rain or vent ash of two fifths strength and up,
  colonists leave their work and go to the nearest finished roof, ceiling or
  field shelter within 80 m of them or of their home (then up to 400 m away), four to a
  tile, two to a shelter. Afterwards they go back. Guards on duty stay.
- **No roof.** Three points of mood each, and one line that says so, once a storm.
- **Seeing.** Raiders, guards, watch posts, villagers and the alarm see less in
  fog, dust, ash and rain (about 15 m of 50 in the thickest ice fog, never less
  than 12). In thick weather a floodlight helps nobody to aim.
- **Scouts** caught on the way wait it out: later home, a little more risk of
  coming home hurt, and a line in their report.

Rules: `QRWeatherRules.h`, `QRMapRules.h`; tests `weather_rules.cpp`, `map_rules.cpp`.

## Open

- Reviewed on 23 December; the findings are in report 34, part D. The doorway part came later and is only tested.
- No stairs exist, so the search knows one floor only.
- "Storm Schedule" (leader request LD_WOODCUT_009) can be built on this now.

## Check in the editor

1. `qr.Ways.Draw 1`. A cabin with a door and a bunk: does its owner come out in
   the morning, go in at night, and does the door open and shut for them?
2. A camp ringed by a palisade with one gate, the depot inside, a job outside.
   People should walk to the gate, not stand at the wall.
3. Wall somebody in completely: no stutter, no endless trying.
4. A raid on that camp: raiders hit the wall or gate, and walk round a boulder.
5. `QRSetWeather DustStorm 1 4`: people run to the roofs. Then without any roof:
   one line, mood down by three.
6. Raid in ice fog: you should be able to get closer unseen than on a clear day.
7. Send a scout, then start a storm: later home, with a line in the report.
8. Frame time with 20 colonists walking (`stat game`).
