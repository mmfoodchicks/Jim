# The character creator and the map on the HUD (23 December 2026)

Type-checked offline and tested as rules (`Tools/Tests/look_rules.cpp`,
`Tools/Tests/eyepiece_rules.cpp`). Not yet built in Unreal or played.

## What a player notices

**Who you are**

- **A new game asks who you are.** New Survival and New Creative open a screen with a
  person who turns slowly on a small stage: name, how people speak of you, build,
  height, skin, eyes, shirt, trousers, cap, belt pouches, holster, patch and the colour
  of the gear. *Surprise me* rolls everything. *Start* begins the game.
- **Keys work as well as the mouse:** up and down pick a line, left and right change it,
  R rolls, Q and E turn the person, the wheel goes closer, Enter is done, Esc goes back.
- **Other players see it.** The host sees every guest as they made themselves and the
  other way round. Before this everybody was the same grey mannequin.
- **A guest is asked on the first visit to a world**, after the loading screen. Later is
  allowed: until then others see the look that guest chose last.
- **A Wash Stand** (new build piece, 3 glassbark planks, 1 scrap metal, 1 rope, Basic
  Tooling) has a mirror: F opens the same screen, without the name.
- The look is saved with the world, for the host and for every guest.

**The map on the HUD**

- **The Map Eyepiece** (new item): your own map, small, in the upper left corner, while
  both hands are free. North is up, it goes along with you and shows which way you look.
- It shows only what is on your paper map: ground you walked, and what you copied from the
  Map Board. No names, no other people, no animals.
- **What it takes:** research (*Map Eyepiece*, after Cartography and Electronics, 200
  points), making it at the Electronics Bench, an **engineer** in camp who fits an Optic
  Lens (F on the engineer, "Fit a lens in my map eyepiece"), and **power**.
- **A charge lasts a game day.** It fills in 3 game hours while you are within 15 m of
  anything on a grid that has power, or at once with a Battery Cell (*Repair* in the pack).
  Run dry, the map is gone from the HUD; the paper map on M still works.
- Without an eyepiece the HUD is as it was. With one it can be switched off in the
  settings (one line for the settings screen, see Open).

## The numbers

Everything here is ours unless it says otherwise: the documents have nothing on making a
person, and give no numbers for the HUD map (Encyclopedia 4.3 and 5 say what it needs).

| What | Value | Where |
|---|---|---|
| Lists | 9 shirts, 5 trousers, 3 gear colours, 8 skins, 6 eyes, 8 hair colours, height 160 to 195 cm in steps of 5 | `Public/QRLookRules.h` |
| Longest name | 20 letters | same |
| Eyepiece | 2 circuit boards, 1 capacitor bank, 1 bracket set, 1 screw set; 240 s | `qr_append_eyepiece_items.py` |
| Lens | 1 Optic Lens, fitted by an engineer | `Public/QREyepieceRules.h` |
| Charge | 24 game hours of showing; full again in 3 beside a grid | same |
| Sheet | 236 by 168 units, about 520 by 370 m of ground | same |

## Where

| What | File |
|---|---|
| Lists, limits, random, what is offered | `Public/QRLookRules.h`, test `look_rules.cpp` |
| Dressing a body, villagers and players alike | `QRNPCAppearance.cpp` (`Wear`, `WearLook`) |
| The look on a player, network and last choice | `QRPlayerLook` (`UQRLookComponent`, `UQRLookMemory`) |
| The stage with the turning person | `QRLookStage` |
| The screen | `QRCreatorWidget` |
| The mirror | `QRWashStand`, piece `BLD_WASH_STAND` |
| Eyepiece: rules, test | `Public/QREyepieceRules.h`, `eyepiece_rules.cpp` |
| Eyepiece: charge, lens, when it shows | `QREyepieceComponent` |
| The small sheet | `QRMapCornerWidget`, corner mode in `QRMapSheetView.cpp` |
| Saved | `FQRGameSaveData::PlayerAppearance`, `bPlayerLookChosen`; `FQRGuestSaveData::Look`, `Identity`, `bLookChosen` (v16) |

## Decisions

- **Only what the packs can show.** A line appears when there are at least two answers to
  it. The masculine kit has one head, one hair and no beards, so those lines are absent
  today. They appear by themselves when files named `SKM_QRM_Head_02`, `SKM_QRM_Hair_01`,
  `SKM_QRM_Beard_01` and so on are in `/Game/QuietRift/Characters/Masculine`.
- **There is no feminine kit.** The build can be chosen, wears the plain mannequin and the
  screen says so. It is used as soon as `SKM_QRF_Head`, `_Arms`, `_Shirt` and `_Pants` are
  in `/Game/QuietRift/Characters/Feminine`.
- **The vest is not offered.** It is armour in this game and would promise protection.
- **Nothing blocks a start.** A missing pack, picture or screen leaves a mannequin, or
  starts the game at once.
- **A name is given once.** Tame animals keep it as their keeper's, and the host files a
  guest's things under the name used to join, which therefore never changes.
- **You do not see your own body**, so it is not dressed on your own machine; it costs
  nothing there.
- An older save has no look. It takes the last one chosen on that computer.
- **The lens is the engineer's part.** It is a fitted part of the item, like a sight on a
  rifle, and the charge is the item's durability. So both travel, are saved and are seen
  by a guest without anything new. Creative needs neither lens nor power.
- The small sheet is painted by the same painter as the big one, on a background thread,
  from the blocks of ground in view only, at most once a second while you walk.

## Stand-ins

| What is missing | Size | What stands in |
|---|---|---|
| Feminine kit: head, arms, shirt, trousers | 169 cm body | plain mannequin (Quinn) |
| More heads, hair and beards for the masculine kit | 181 cm body | one head, one hair, no beard; those lines are hidden |
| Wash stand with bowl and mirror | 88 x 50 x 184 cm | logs, planks, a grey bowl and a grey-blue plate |
| Map eyepiece | 6 cm | the red dot sight |

## Check in the editor (12 steps)

1. Run `qr_setup_characters.run()` once and restart. Without it skin, shirt, trousers and
   gear colours cannot show, and their lines are missing.
2. Main menu, New Survival. Is the person well lit, sharp and turning? `qr.LookLight 1.5`
   makes it brighter, 0.7 darker. This picture is the part most likely to need work.
3. Go through every line with the keyboard alone, then with the mouse. R a few times. Esc
   goes back to the menu, Start begins the world.
4. Leave, Continue, build a Wash Stand, press F on it: the look is the one you chose.
   "As it was" changes nothing.
5. Second player joins: the creator opens after the loading screen. The host sees the
   change at once. The guest leaves and comes back: same look, no question.
6. Guest on a second machine sees the host dressed, walking and crouching without gaps.
7. Choose the feminine build: a mannequin with a note, no crash.
8. Creative: take a Map Eyepiece from the item list. The small sheet comes within a second.
   Walk: it follows, new ground appears, the tick points where you look.
9. Survival: research and make one. It says it needs a lens. F on an engineer with no lens
   in the pack, then with one.
10. Walk off: after a game day it runs dry and says so. Stand by a running generator:
    "Filling 5%" and the map is back.
11. Settings: switch the small map off and on. It also stops using power.
12. Watch the frame time with the sheet on while running for a minute.

## Open

- **Three things wait for lines in files of others** (they are in the result of this job
  and were compiled on a copy): the switch in `QRSettingsWidget`, the eyepiece's row in
  `QRDismantleRules.h` (`test_dismantle.py` asks for it) and the wash stand's name under
  its project in `QRResearchWidget.cpp`. Until then the switch is the key `HudMap` in
  `GameUserSettings.ini`.
- Hair, heads and beards need art (above). Hair colour works on whatever hair there is.
- Taking an eyepiece apart does not give the lens back.
- Height is saved and offered but scales the whole body a little; a real difference in
  build needs its own meshes.
- Tier 3 and 4 of the Encyclopedia's HUD (relay in the camp, markers) are not made.

## The five findings on the missions code

All five were real or possible and are fixed:

1. *Time to walk a person to another camp* did not count the distance: 5 game hours for
   every km are now added to the limit.
2. *A dead animal was blamed on the player* wherever it died: now only when the last hit
   is theirs and they are near.
3. *The keepsake could lie on top of the hull after a load*: it is put at the wreck's side
   when a wreck is within 5 m.
4. *A runaway was sent off before its quest existed*: now after.
5. *The death of a stranger on the road was not recorded*: it is, and so is every other end.
