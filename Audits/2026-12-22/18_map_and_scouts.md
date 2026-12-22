# The map, the map board and scouts (22 December 2026)

Type-checked offline and tested as rules (`Tools/Tests/map_rules.cpp`). Not yet
built in Unreal or played. Design: Master GDD chapters 4 and 15, Encyclopedia 18.6
to 18.10: a paper map, nothing drawn that nobody walked, no minimap, no live dots.

## What changed

- **M unfolds your own map.** The world keeps going around it. It draws only the
  ground you walked, 30 m to each side. The rest is blank paper.
- **Places write themselves down when you come close**: wrecks, camps (from 250 m),
  remnants, landmarks, caves, water, your camp and your cradle.
- **Pins** by hand: shelter, danger, water, dig and so on. Pick one, click the map,
  right click rubs it out. 40 per sheet.
- **Drag to move, wheel to zoom**, a list of what is closest with distance and
  direction, "Where I am", "Our camp", and a switch between walked and scouted ground.
- **The Map Board** (`TN_CARTOGRAPHY_T1`; 4 glassbark planks, 1 cloth bolt, 2 rope).
  F at the board joins your sheet with everybody's. A long walk also becomes a
  report card that somebody can pin to the map.
- **Scouts go out.** A colonist with the scout's job leaves in the morning, walks
  one way out and another way home, and draws what they saw once they are back.
  Short trips take 10 game hours (900 m), then 24 (1.8 km) and 48 (3.6 km) with
  practice. They can be sent to a pin or to blank ground, or told to stay in camp.
  4 to 12 % of trips end with a broken bone, fewer with practice, never a death.
- **People tell you about places.** Survivors you helped, and now and then a
  colonist, describe one nearby place. Once map making is known it goes on your
  sheet as a dashed ring with a question mark, not as an exact spot.
- **Co-op:** every player has their own sheet; the board brings them together.
- **Saved** (v16): all sheets, the board, report cards and scouts who are out.
- **Fixed on the way:** taking down a power piece gives half its materials back. It
  gave nothing before.

## Where

| What | File |
|---|---|
| Rules: ground, joining, packing, marks, trips | `Public/QRMapRules.h` |
| The painter, away from the game thread | `Private/QRMapPaint.h` |
| Every sentence | `Private/QRMapWords.h` |
| The keeper on the host | `QRMapDirector` (world subsystem, twice a second) |
| The line to a guest | `QRMapComponent` (ground in parts, marks replicated) |
| The screen | `QRMapWidget.h`, `QRMapSheetView.cpp`, `QRMapWidget.cpp` |
| The board | `QRCartographyBoard`, piece `PLACE_CARTOGRAPHY_BOARD` |
| Save records | `QRSaveNet/Public/QRMapSave.h`, `FQRGameSaveData::Map` |

North on the sheet is world +Y, east is world -X, so the sun rises at the right
edge and sets at the left.

## Check in the editor

1. Press M in a new survival world: one 60 m wide patch, your cradle, a ring
   where you stand. Walk 200 m with the map open: the patch grows.
2. Drag and zoom quickly. The picture must follow the hand without stutter and
   sharpen within a moment. This is the part most likely to need work: it paints
   on a background thread and replaces one texture again and again.
3. Set a pin, rub it out with the right button, set 40.
4. Research Cartography, build the board (it is shown before that with the
   research named), press F on it. Walk away with the map open: it goes back to
   your own map.
5. Give somebody the scout's job. After dawn they walk off, vanish at the edge of
   camp and return with a card. Pin it.
6. Save while a scout is out, load: they are still out, and come back on time.
7. A raid starts while a scout is at the gate: they stay.
8. With a guest: their M shows their walk, not yours. Both at the board see the
   same map.
9. On the prologue ship M says there is nothing to draw.

## Open

- The wall of the board shows blank sheets, not the real map (art list).
- The late-game HUD map (needs research, an engineer and power) is on the backlog.
