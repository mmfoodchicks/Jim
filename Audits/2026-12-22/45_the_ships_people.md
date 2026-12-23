# 45. The people on the ship, the fourteen stations, the lockers

23 December 2026. Track B of `PROLOGUE_DESIGN.md` 11.4 (backlog 8.4).

Until now the ship was empty and the assessment passed itself: the director looked for stations,
found none and went on. All three parts exist now.

## What a player meets

- **Eleven people** from `DT_ProloguePassengers`. F begins a talk, F again brings the next line. Walk off and
  they stop; come back and they take it up where you left. They turn to you while they speak. Nothing on
  the ship can hurt them.
- After the sign-off the crew go to their cradles while you aren't looking. One chair stays empty.
- **Fourteen stations** in the Well, from the pads and the sprint to the desk. Each says what it wants once you have
  stood in it for a moment and nobody else is speaking, gives a hint after 45 s and offers to let you off
  after 150 s; the pause menu then has "Skip this station", and the screen says so for eight seconds.
- The range drops its targets when they are hit. The gun, its rounds and the axe go back when you leave
  the lane. Run out of rounds and Matos puts eight more on the rack.
- The door panel takes three strikes. The locker gives you the ration and the canteen.

## How it is wired

- `Public/Prologue/QRAssessmentRules.h`: what counts as done at each station, whose turn it is where two share a
  floor, when help comes, what a locker hands out, how a talk is broken off. No engine types; test
  `Tools/Tests/assessment_rules.cpp`.
- `AQRPrologueNPC` is an `AQRNPCActor` with its look from the passenger's row. `HoldStill` and `StandAt` are for the
  scenes that place them.
- `AQRAssessmentStation` holds five boxes from the map (zone, start, finish, fail, cover) and reads its row of
  `DT_PrologueAssessment`. Prompts show the player's own keys.
- `AQRAssessmentTarget`, `AQRStrikePad` and `AQRIssueLocker`. A tool swing tells the pad through `QRCharacterTools.cpp`.
- `qr_build_prologue_ship.py` places all of it and checks the layout without the editor, new: that the three numbers of the
  lean station can be read from the yellow floor. They could not. A lean moves the eye 22 cm, so they now hang one above the
  other past the open end of the wall.

## Check in the editor

Build the prologue map again (`qr_update.run(maps=True)`), then a new survival game with the prologue.

1. Umeh at the bed, the bandage, her last line, the walk to the Well.
2. Each station once properly and once badly: walk the sprint, fall in the foam, stand still in front of the duct.
3. Stand in one station for two and a half minutes: the hint, then the offer, then "Skip this station" in the pause menu.
4. Leave the range with the pistol in your hand. Leave the axe station with the axe.
5. Break off a talk in the middle and come back.
6. After the sign-off, walk to the cradles: nobody may vanish while you look at them.
7. Change the keys for crouch and use, and read the prompts again.

## Open

No recorded voices, so all of it is subtitles. The parts named in `ART_NEEDED.md` are plain shapes. None of it has been built
in Unreal or played.
