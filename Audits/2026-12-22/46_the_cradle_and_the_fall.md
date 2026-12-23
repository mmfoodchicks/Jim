# 46. Your cradle on the ship, and the fall

23 December 2026. Track C of `PROLOGUE_DESIGN.md` 11.5 (backlog 8.5).

Until now the last three minutes of the prologue were sound and subtitles over black. Both parts can be seen now.
Every shape in them is made of boxes, pipes and balls in memory, or is something the project already has. No model
or texture was made for it.

## What a player sees

- **Cradle 614** stands open in Bay C with its number on it. F after the sign-off: "Climb into cradle 614". Before
  that it says "Your cradle. The assessment comes first." The other cradles do nothing. Those of people who are up
  stand open, the rest are shut and frosted.
- **The pod, 60 s.** You lie at 30 degrees behind the long window and can turn your head 50 degrees to each side,
  20 up and 30 down. Umeh leans over the rail and walks off. The lid closes, with a clock on the glass. The ring
  stops turning, and the stars with it. Lina's capybara floats up in 613, on your left. Sleep, then red light. A
  point of light with a bracket round it grows for 25 s; its last second is a tumbling rock. The window cracks, then
  goes, and the bay's air takes everything loose with it.
- **The fall, 99 s.** The forward half of the ship drifts off. Panels, people and Abreu's seed tote pass, the
  potatoes come out of it. The engine lights the bay from behind. Down a dark tube, out, and other pods round you. A
  shot from outside with the moon's edge. Fire up both sides of the glass, a sky that goes from black to blue with
  Jupiter in it, a small chute, a streak and a far flash, cloud, trees, black.
- Hold Jump still skips to the black. The last seven seconds are only heard, as before.

| Setting | What it changes |
|---|---|
| ReduceCameraShake | a quarter of the shake, the view does not pulse, nobody turns your head to Lina |
| ReduceFlashing | flashes reach 60 % white and come up softly; the alarm light was steady already |
| ReduceGraphicContent | the bodies in the debris stay away |

## How it is wired

- **One place plays the beats.** `AQRPrologueDirector` keeps the clock and goes through `DT_PrologueBeats` once: sound,
  lights, words and fades itself, everything seen through `AQRPrologueCinematic::Beat`. The second runner it had, and
  the watch for an actor that never reports its end, are gone with their reason.
- `AQRPrologueCinematic` reads the shot, key and debris tables. The director spawns it if the map has none, and it
  spawns what is missing: backdrop, screen effects, and cradle 614 where the stand-in is, in a map built before today.
- `AQRCryoPodActor` holds the eyes. `Occupy` takes body, view and HUD; `Release` gives them back and is called on every
  way out, `EndPlay` of all three included.
- `AQRSpaceBackdrop`: stars, moon, Jupiter, sun and the ship ahead, then sky, ground and clouds. Its pictures are
  worked out in memory, 3 ms a frame at most, while you walk about the ship.
- `AQRScreenFX`: blur, dark edges, colour fringe, eyelids, flash, field of view, shake, exposure, the bracket.
- `Public/Prologue/QRPrologueSceneRules.h` has the sums (keys, look limits, the stone, sky, shake), without engine types.
  Test: `Tools/Tests/prologue_scene.cpp`, which also reads the tables.
- If there is no cradle or no table, `Begin` says no and it plays as sound and words over black. Every time limit of
  the director stands as it was.

In the bay the pod stays where it is and the outside turns. From the release on (32.2 s) the outside stands still and
the pod flies along its keys. The cut is under the black of the launch tube.

### The bay had to change

With 1.25 m from cradle to cradle both rows were closed walls: 55 to 60 cm at the ends, and nobody could walk to the front
of 614. In `qr_build_prologue_ship.py` they now stand 1.15 m apart and a way of more than 1.2 m is free at the +X end. The front
row counts back again, so Lina (613) is on your left and 612 is behind you, as Umeh says. 613 is turned towards
you. The long window is 15 m wide instead of 12. `--check` measures all of it. If the real cradle class is there, the
script no longer hangs a second number over it.

The same script gave its angles to `unreal.Rotator` in C++ order (pitch, yaw, roll). In Python the order is roll, pitch, yaw, so
every yaw in the ship map was a pitch. It names them now, and so do seven older scripts. In `qr_terrain_devtest.py` it
could be seen: the big rocks of the test map were tipped over instead of turned. A test
(`Tools/Tests/test_editor_scripts.py`) refuses angles without names from now on.

### Rows changed in the tables

| Row | Was | Is | Why |
|---|---|---|---|
| `POD_UmehBack`, `POD_LidDown` | none | marks at 3.0 and 5.0 s | the lid and Umeh move on them |
| `K_F05_Wide_a`, `_b` | 19 km from the pods | 1.9 km | they were smaller than a pixel |
| `K_F08_Wide_a`, `_b` | about 21 km above the pod | 108 m from the pod | it is the shot of the pod under its chute |
| `K_POD_F09_a` | Cut | Linear | the pod stood still until the next key |
| `F02_Field_25`, `_26` | tote 6 s, potatoes from another place | tote 12 s, potatoes start where it is | they come out of it |
| `F04_Pods_03` | beside the window, out of view | drops past the glass | it is Lina's pod |
| `F08_Streak_01` | behind the camera | across the picture | it is the forward half coming down |

## Check in the editor

Build the prologue map again (`qr_update.run(maps=True)`), then a new survival game with the prologue. For the parts alone:
`QRPro_Jump PodSequence` and `QRPro_Jump FallCinematic`.

1. Stars, moon and Jupiter outside the galley and the lounge before the talk with Umeh: too bright, too dark, or a grey pane?
   `qr.Prologue.Glow` scales everything that glows. If all of it is black or white, look at `Glow` in
   `Private/QRSceneShapes.cpp` first: it uses the engine's material for widgets in the world.
2. Walk round the +X end of the rows to 614. F works from the aisle behind it and from the window side, before and after
   the sign-off. Umeh waits on the step in front of 612, across the aisle.
3. In the cradle: can you see window, Umeh and Lina? Does the glass or its frame hide anything? Can you read the clock?
4. The stars stop between 14 and 20 s, and the capybara goes up.
5. The stone from 31 s to the hit, once looking at it and once looking away.
6. The window: cracks, then teeth in the frame, and pieces flying outward.
7. 26 to 33 s of the fall: no jump to be seen between the bay, the tube and outside.
8. The two shots from outside at 34 and 64 s. `qr.Prologue.ExteriorShots 0` keeps you in the pod.
9. Fire, clouds and ground: does one sheet flicker through another?
10. Skip in the pod, in the fall and in the last seven seconds. Then the surface: mouse, keys, HUD and body all there.
11. All three settings above, one after the other.
12. Frame time while the ring turns: the sun's shadow moves over the bay all the time.

## Review

Fable read the whole scene. No way out of it was found that leaves you without body, view, HUD, mouse or
keys, and no crash. What was found is fixed:

| Found | Now |
|---|---|
| The launch tube was 3.4 m long and the pod drops 200 m in it: after a second you were outside it, under the bay | The piece of tube goes with the pod and its lamps run up past the glass, slower with Reduce Flashing on |
| "Skip the prologue" left the red bracket or the grey cloud lying over the black screen | The screen is cleared |
| An open pack or journal stayed over the scene, and the keys for them still worked | Lying down closes what is open. Pack, journal, map, crafting and item list wait until you are up; Esc still opens the pause menu |
| "Hold Jump to skip" was offered in the last seven seconds and did nothing | It is not offered there |
| The sky on the way down was painted again about 80 times | About 50 times. Whether you feel it at all has not been measured |
| `QRPro_Jump` at the start of a map came before the cradle was ready (development only) | It waits one frame |

## Left out

- The cold on your hands at 8 s, and your own body in the cradle: nothing in the project can lie there and look right.
- Straps, and the big canopy. Only the small chute is there.
- `FocalLengthMM` and `Aperture` of the shot table. The keys' field of view is used, so no camera module was added.
- Blue-green skin on the bodies in space. They wear what the mannequin wears.
- Sharing code with `QRSurfaceWake`: its cradle is a wreck with a lid you pull and a room built round it. Only the
  measures are the same, and those agree.
- In the editor window a cradle is only its box. It is built when the game starts.

## Open

Real models (`ART_NEEDED.md`), recorded voices. The rules are tested and the code is type-checked offline. None of it has been
built in Unreal, and nobody has seen it: light, sizes and exposure above all are first guesses.
