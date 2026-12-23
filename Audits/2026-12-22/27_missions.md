# 27. Missions

Part one: the side quests. Part two: the repeatable missions. Part three: the contracts of the other camps.

Source: Mission and Leadership Bible 1.4.1, section 4 (`DT_MissionsSideQuests.csv`, 25 rows).
Type-checked offline and tested outside the engine. Never built or played.

## What a player notices

- After the first day people come with things of their own. "Ada would like a word with you." The
  talk panel of that person has a new button on top; it opens a sheet with their words and two to
  four answers, each with its price written under it. An answer that is not possible is greyed out
  and says why.
- Some quests begin where you stand: steam vents that beat, a lock you have no tool for, a gauge in
  the red, cryo pods in the grass with one green light, a wreck somebody emptied before you.
- Some begin because something happened: a storm uncovers crates, a camp you know has nothing left
  against its fever, a bed has turned, an animal lies hurt, the wilds have gone silent, a mount has
  broken out of its pen, somebody has cut into your own wall.
- Two of them bring a stranger to the fence. F talks. Take them along and they walk behind you, for
  kilometres if need be; F again and they wait. They can die on the way, and the camp will know.
- The tracker shows what to do next, how far it is and how many hours are left. "Your answer" stands
  where nothing is counted because somebody waits for you.
- What follows is about people: one person's mood (for good, up to 15 above the common rest), fear
  that is gone, practice in a trade, a new trade, the leader's experience, the trust of another
  camp, study points, a place on everybody's map, somebody new in the camp or somebody gone. Nobody
  pays with goods. Things only change hands where they physically lie.
- Never more than three at once, never two of one sort in a row, about one new one each seven
  hours, and nothing before hour 20 or while the first three field goals are open.
- Guests see the same tracker, talk to the same people and may answer. The first answer counts.

## Decisions

- **Everything about a quest stands in one table**, `QRMissionQuestRules.h`: words, answers, prices,
  goals, effects, pace. `Tools/Tests/quest_rules.cpp` reads the sheet and the item list and checks
  that all 25 rows are there, every clause parses, every item exists, and every answer of a moral
  quest costs something.
- **A quest only begins when what it speaks of is real.** `UQRMissionQuests::Stage` looks for the
  person, the place or the event. "Too Quiet" ends with the true reason (a raid on the march, a
  hostile camp, a storm within 20 hours, or hunters). "The Saboteur" really damages a wall, gate or
  door or empties a generator, and mending it puts it right. "Picked Clean" really moves the loot of
  that wreck to the shelf of the nearest scavengers, where it can be bought back.
- **"The Wreck That Moved" has a right answer.** What lies behind the locked rooms of that wreck
  decides whether "salvage" or "keep off" was right.
- **Chances are thrown when the quest begins** and saved. Loading again changes nothing.
- **Moral compass.** An answer moves the policy vector of the colony's leader and the trust of every
  camp we know that cares, by the table of the bible (section "Moral Compass Alignment"). The
  Security Junta of that table is the Concordat; nobody in the game is the Isolationists. Step .05
  and 1.5 trust per point are ours.
- **Clocks.** The sheet names none. Ours: 14 to 120 hours, and the clock starts again with the
  answer. A quest without a clock is let go after ten days so that it does not block the list.
- **People first in line.** Quests from somebody in the camp only come when at most one other is
  open and 14 hours have passed, so that places and events get their turn.
- **Lost people.** When the person a quest is about dies or leaves, it ends with one line. Whoever
  only tells it is replaced by somebody else after a few seconds.
- **Saves.** `FQRQuestSaveData` in save v16 (still open): the open quests with their readings, what
  has run before, places that had their quest, and the lasting moods.

## Stand-ins for the art list

| What | Size | What stands in |
|---|---|---|
| Keepsake (a watch, a harmonica, a photograph) | 0.16 m | `SM_LDR_PROOF_TOKEN` |
| Engineer's tool case | 0.55 m | `SM_Crate_01a` |
| Flight recorder | 0.4 m | `SM_TEC_DATA_CORE` |
| Reading instrument on a vent | 0.7 m | `SM_Device01` |
| Packed glass crate, half buried | 0.8 m | `SM_Crate_01a` |
| Cut cable or sawn plank ("clean cut") | 0.3 m | `SM_CON_FUSE_LINK` |
| Cryo pods, one green and one yellow lamp | 4.2 m | `SM_POI_CryoPodCluster`, no lamps of its own |
| Nest and three eggs at a vent | 1.5 m and 0.45 m | `SM_Jungle_Spore1` |
| Old tracks, sled track (better a decal) | 0.8 m and 1.1 m | `SM_Debris_Dry_Rocks1` |
| Fittings of a post (mast foot, racks) | 1.4 m | `SM_antenna_01` |
| Stack of wood that can be lit | 2.2 m | `SingleLog1` with the medium fire |
| Dray lying on one knee | a pose | the standing Dray without a will of its own |
| Voices for the lines | - | text only |


## Open

- A child or an old person for "One More Mouth": the game has grown-up bodies only.
- Nothing plays a sound of its own yet; the sheet uses the sounds of the other panels.
- A quest that needs an event cannot be forced by the console when the event is missing. Use the
  weather and raid commands first.

## Play test

`qr.Quest` in the console lists all 25 and says what each waits for. `qr.Quest SQ_SURV_001` begins
one without its pace, if its person, place or event is there. Survival world, field goals done.

1. `qr.Quest SQ_SURV_001`. A line says who wants a word. The tracker shows the way to them. Talk,
   press the top button, read the sheet. The bunk answer is greyed out when they sleep in a quiet
   corner already. Choose the wreck, find the small lit thing about 14 m from its middle, F, walk
   back. Within 4 m it is handed over. Their mood should rest above 50 from then on.
2. `qr.Quest SQ_MORAL_002` by day. Somebody walks up from about 70 m and stops at the fence. F opens
   the sheet. Feed them: six meals leave the stores first, then your pack, and a place appears on
   every player's map (or nothing, three times in ten).
3. `qr.Quest SQ_MORAL_005` with food for less than four days. Answer 2 (needs a camp on speaking
   terms within 6 km): they follow; F makes them wait; save and load on the way, they stand where
   they stood and wait. Within 80 m of the other camp it ends and they walk in.
4. `qr.Quest SQ_MORAL_003` with four people, one of them low. Look for the damage first, F on it,
   chat with two people. Then decide. "Let them put it right" must repair the wall or fill the
   generator again.
5. `qr.Quest SQ_FAUNA_005`. A Dray stands still 180 to 380 m out at 30 % health. Treat it with two
   doses, walk up to it: it should wake up, wander and take food. Shoot it instead without having
   answered: the quest must end with the text of the second answer.
6. `qr.Quest SQ_POI_003` within 60 m of a wreck (one in three has pods). Wake one or both; they
   follow you home and are in the settlement list.
7. `qr.Quest SQ_FAUNA_002`, go there: one Glassjaw Cluster watches the place. Burning the nest
   needs a lighter in the pack and does not use it up. Watching it for 40 seconds means crouching:
   the noise bar must not reach the 20 m.
8. `qr.Quest SQ_POI_004` from about 100 to 200 m of a wreck nobody has marked: its loose loot is
   gone, three tracks lead 90 m away, and the things are for sale at the camp the track points to.
9. Once the pens call `NoteBreakout`: starve a tame animal until it breaks out, wait until it is
   90 m away, `qr.Quest SQ_FAUNA_001`. Save and load while it is loose: it must be found again.
   It is home within 60 m of the middle of the camp or in any pen. "Let it go" must leave it wild,
   without a lead or a pen.
10. As a guest: open the same sheet, answer, and check that the host's tracker changes with it. Let
   both open one sheet: the second answer gets "That has been settled already."
11. Save and load in every step: nothing doubled, nothing gone, the same hours left.
12. Leave three open and wait: no fourth begins. Ignore one: its hours run out and a line says what
    that meant.

## For the next builder

- `QRMissionErrand.h` is made to be shared. `FQRErrand` holds the saved record and the people,
  animals, camps and things it is about. `QRMissionErrand::Advance` reads every clause of a goal once a
  second, keeps the best of each and gives done, target and met. `Look` gives the same for a
  screen, `ResetStep` clears it for the next step. Use them for the repeatable kinds and the
  contracts instead of new counters.
- Goals are written in the clause language of `QRDirectiveRules.h`. `Measures` are read by
  `QRMissionMeasure::Read` (the colony), `ErrandReads` by `QRMissionErrand::Read` (this errand).
  `Healed` and `Finished` are named there and still answer -1, which means "cannot be measured": give
  them their reading when you need them. A row whose clause answers -1 never begins.
- Places: `QRMissionErrand::Ground`, `Direction`, `The` ("the Whitebox Medbay"), `LabelOf`, `OnAnyMap`
  and `Draw` (a mark on every player's sheet; what somebody has rubbed out stays out).
- Prices: `QRQuest::ReadCost` and `UQRMissionQuests::Pay` (stores within 80 m first, then the pack,
  spoiled food does not count, `?ID=1` only has to be there). `Pay` is private; make it a function
  of `QRMissionErrand` when the contracts need it.
- What follows: `QRQuest::EachEffect` and `UQRMissionQuests::Do`, 27 words. `Compass`, `Trust`, `Aid`,
  `Points`, `Mark` are the ones a contract needs.
- The tracker and the sheet: `FQRBoardLine` and `FQRQuestNote` in `UQRColonyBoardComponent`. Orders of a
  guest come through `Server_Order`; 80 to 83 are the answers of a sheet.
- `AQRMissionSpot` puts a thing into the world that one looks at, takes or burns. `AQRMissionStranger` is
  somebody who asks, follows and waits.
- Console output is behind `[QRQuest]`.

## The 25 rows

A goal is written as the game reads it: `Level` holds now, `Peak` has been reached once, `Gain` counts
from the start, `Held Days` has held that long. Effects: see `Words` in `QRMissionQuestRules.h`.

| Id | Name | What brings it up | Tasks and answers (price) | What it does | How the row is read |
|---|---|---|---|---|---|
| SQ_SURV_001 | The Person Who Won't Sleep | somebody whose mood is below 65 | 1. Look for it at {Place} `Peak Used >= 1 and Peak Back >= 1`; 2. Move their bunk away from the noise `Level QuietBunk >= 1`; 3. Sit with them `Peak Evenings >= 3`; 96 h | 1. `Lift 8; Calm; Mood 6`; 2. `Lift 6; Calm; Mood 4`; 3. `Lift 5; Calm; Mood 4`; ignored: `Mood -6` | "MI low after raid/crash" = the person's mood. Bunk, wreck or evenings: three ways as in the sheet |
| SQ_SURV_002 | Tools From Home | somebody with a trade, engineers and builders first | 1. Fetch the case from {Place} `Peak Used >= 1 and Peak Back >= 1`; 2. Give them a tool of ours costs `TOL_WRENCH,TOL_SCREWDRIVER_SET,EQP_MULTI_TOOL,TOL_SOLDERING_IRON,TOL_KNIFE=1`; 96 h | 1. `XP 20; Mood 8; Lift 3`; 2. `XP 10; Mood 6`; ignored: `Mood -4` | the replacement is any sound hand tool of ours instead of a crafted one |
| SQ_SURV_003 | The Last Message | somebody in camp, a wreck within 4 km | first `Peak Used >= 1`; 1. Play it for {Name} alone; 2. Play it for everybody; 3. Say that it was blank `Level Hours >= 48`; 120 h | 1. `Lift 6; Calm; Compass Autonomy 1`; 2. `Morale 4; Mood -6; Leader 10; Compass Compassion 1`; 3. `Leader 2` or, 50 % of the time, `Mood -18; Morale -2`; ignored: `Mood -6` | the recorder lies at a wreck; there are no survivor pods as places |
| SQ_SURV_004 | Not Going Back Out There | somebody still shaken after a raid | 1. "Walk a little way with me" `Peak Out >= 150 and Level Home:60 >= 1`; 2. "There is work inside the fence" `Level CampWork >= 1`; 72 h | 1. `Calm; Lift 5; Mood 6`; 2. `Calm; Mood 8`; ignored: `Mood -8` | escort = the talk panel's own "follow me" |
| SQ_SURV_005 | A Better Job | somebody whose work is not their trade | 1. "Do the work you know" `Level Fits >= 1`; 2. "Stay. You'll learn it" `Gain Learned >= 12`; 96 h | 1. `XP 10; Mood 10`; 2. `Retrain; Lift 3; Mood 8`; ignored: `Mood -6` | as in the sheet |
| SQ_WORLD_001 | The Wreck That Moved | a wreck within 3.5 km that is on nobody's map | first `Peak Near:70 >= 1`; 1. Worth a crew: mark it for salvage; 2. Dangerous: tell people to keep off | 1. `Mark Wreck; XP 10; Leader 10; Compass Extraction 1` or, when that was wrong, `Mark Wreck; Morale -2`; 2. `Mark Danger; XP 10; Leader 10; Mood 4; Compass Security 1` or, when that was wrong, `Mark Danger; XP 4` | "tag it correctly" = what lies behind its locked rooms decides which answer was right |
| SQ_WORLD_002 | Lights Across the Shelf | night, clear sky, a standing post of the capital within 7.5 km that nobody has marked | first `Peak Quiet:250 >= 30`; 1. Mark it for everybody; 2. Tell {Camp}; 3. Say it was a star; 72 h | 1. `Mark Danger; Morale -2; Leader 10; Compass Security 1`; 2. `Mark Danger; Trust 8; Compass Autonomy 1`; 3. `Leader 2; Compass Isolation 1` | the powered relay is a post of the capital |
| SQ_WORLD_003 | The Hollow Under The Ridge | a cave mouth within 4 km that is on nobody's map | first `Peak Quiet:25 >= 45`;  | `Mark Cave; XP 10; Leader 10; Points Materials 10` | waking what sleeps = being heard while one looks |
| SQ_WORLD_004 | Steam Song | a player within 60 m of a thermal vent field | first `Peak Used >= 3`; 1. How to get power out of it; 2. How to cook and dry with it; 3. How it kills | 1. `Mark Landmark; Points Electronics 25; XP 6; Compass Infrastructure 1`; 2. `Mark Landmark; Points Food 25; XP 6; Compass Compassion 1`; 3. `Mark Danger; Points Medicine 25; XP 6; Compass Security 1` | three readings, then one thing they are worked through for |
| SQ_WORLD_005 | The Glass Drift | a dust storm has ended less than 3 hours ago | first `Peak Used >= 3`; ; 30 h | `Leader 10; Points Materials 5` | the drift lies 250 to 500 m from the camp; there is no glass dune place |
| SQ_MORAL_001 | The Other Camp's Sick | a camp on speaking terms has medicine for less than two days | 1. Send medicine costs `MED_ANTIBIOTIC,MED_ANTITOXIN,MED_PAINKILLERS,MED_NULLMINT,MED_ANTIPARASITIC,MED_BANDAGE=4`; 2. Send {What} for two days `Level Hours >= 48`; 3. "We can't help"; 48 h | 1. `Aid Medicine 40; Trust 12; Morale 2; Leader 15; Compass Compassion 2`; 2. `Return; Aid Medicine 25; Trust 16; Morale 1; Leader 15; Compass Compassion 2`; 3. `Trust -10; Morale -3; Compass Isolation 2`; ignored: `Trust -6; Morale -2` | research help = our medic is away for two days |
| SQ_MORAL_002 | Food For Names | by day, a real place that is on nobody's map | 1. Feed them, then listen costs `FOD_*=6`; 2. The name first, then food costs `FOD_*=3`; 3. Take them to {Camp} `Peak Arrived:80 >= 1`; 4. "We have nothing to give"; 20 h | 1. `Intel; Morale 2; Leader 10; Part; Compass Compassion 1` or, 30 % of the time, `Morale 2; Part; Compass Compassion 1`; 2. `Intel; Morale -1; Part; Compass Security 1` or, 30 % of the time, `Morale -1; Part`; 3. `Trust 6; Morale 3; Leader 15; Part; Compass Compassion 2`; 4. `Morale -4; Part; Compass Isolation 1`; ignored: `Morale -3; Part` | in 3 of 10 cases they know nothing, thrown when the quest begins |
| SQ_MORAL_003 | The Saboteur | somebody whose mood is below 45, four people or more | first `Peak Used >= 1 and Peak Asked >= 2`; 1. Punish {Name} in front of everybody; 2. Let {Name} put it right; 3. Send {Name} away; 72 h | 1. `Mood -20; Morale -2; Leader 10; Compass Security 2`; 2. `Mend; Mood 10; Morale 1; Leader 10; Compass Compassion 2` or, 25 % of the time, `Mood -4; Morale -3; Leave`; 3. `Leave; Morale -2; Leader 5; Compass Security 1; Compass Isolation 1`; ignored: `Morale -4` | something is really broken: a wall, gate or door, or the fuel of a generator is gone |
| SQ_MORAL_004 | Burn The Field | a bed has turned | 1. Burn it `Level Beds:Mutated <= 0`; 2. Study it `Held Days >= 2 and Level Beds:Mutated >= 1`; 3. Wall it in `Level Walls:8 >= 4`; 72 h | 1. `Morale 1; Leader 10; Compass Security 1`; 2. `Points Agriculture 30; XP 8; Leader 10; Compass Science 2`; 3. `Points Agriculture 12; Morale 1; Leader 10; Compass Infrastructure 1`; ignored: `Burn; Morale -2` | as in the sheet |
| SQ_MORAL_005 | One More Mouth | food for less than four days | 1. "Come in"; 2. Take them to {Camp} `Peak Arrived:80 >= 1`; 3. "No"; 16 h | 1. `Join; Morale 3; Leader 10; Compass Compassion 2`; 2. `Trust 4; Morale 2; Leader 15; Part; Compass Compassion 1`; 3. `Morale -6; Part; Compass Isolation 2`; ignored: `Morale -6; Part; Compass Isolation 1` | weak instead of child or elder: the game has only grown-up bodies |
| SQ_FAUNA_001 | Pen Break | a tame animal broke out of its pen less than 10 hours ago and is more than 90 m from the camp | 1. Bring it home `Level Home:60 >= 1`; 2. Let it go; 3. Put it down `Level Dead >= 1`; 24 h | 1. `Soothe; Morale 2; XP 8; Leader 10`; 2. `Free; Morale 1; Compass Autonomy 1`; 3. `Morale -3; Compass Extraction 1`; ignored: `Morale -3; Free` | waits for one line in the pens (see "Open"); everything behind it is written |
| SQ_FAUNA_002 | Eggs In The Vents | a cave or vent field within 3.5 km | 1. Watch the nest and learn `Peak Quiet:20 >= 40`; 2. Carry the eggs off the path `Peak Used >= 3`; 3. Burn the nest `Peak Used >= 1` costs `?TOL_LIGHTER=1`; 4. Go round it; 96 h | 1. `Points Ecology 25; XP 8; Leader 10; Compass Science 1`; 2. `Smell; Morale 2; Leader 10; Compass Compassion 1`; 3. `Smell; Smell; Morale 1; Compass Extraction 1`; 4. `Mark Danger; Leader 2; Compass Isolation 1`; ignored: `Mark Danger; Morale -2` | a Glassjaw Cluster watches the nest and is really there |
| SQ_FAUNA_003 | Too Quiet | a raid on the march, a hostile camp, a storm within 20 hours or predator pressure of 35 or more | first `Peak Used >= 2`; ; 14 h | `Leader 15; XP 10; Points Ecology 8`; ignored: `Morale -1` | the end says which of them it is, and it is true |
| SQ_FAUNA_004 | Waste Draws Teeth | predator pressure 35 or more and three spoiled rations | first `Level SpoiledFood <= 0 and Level Pressure <= 35`; ; 96 h | `Morale 3; XP 6; Leader 10`; ignored: `Morale -3` | spoiled food out and pressure down; the sanitation pit that comes with the pens helps, but is not asked for |
| SQ_FAUNA_005 | The Injured Dray | anywhere on open ground 180 to 380 m from the camp | 1. Treat it `Peak Near:5 >= 1` costs `MED_BANDAGE,MED_ANTIBIOTIC,MED_ANTITOXIN,MED_NULLMINT=2`; 2. End it and take the meat `Level Dead >= 1`; 3. Leave it; 18 h | 1. `Heal; Morale 2; XP 6; Leader 10; Compass Compassion 1`; 2. `Morale -2; Compass Extraction 1`; 3. `Perish; Morale -1; Compass Isolation 1`; ignored: `Morale -2; Perish` | a real Vaultback Dray at 30 % health; treated, it has one day of taming behind it |
| SQ_POI_001 | Sealed Locker | a player within 12 m of a locked room and without the tool for it | first `Level Opened >= 1`;  | `Leader 15; Points Materials 8` | as in the sheet |
| SQ_POI_002 | Bad Air Room | a player without a mask within 15 m of a room with bad air | first `Peak Mask >= 1 and Level Opened >= 1`;  | `Points Medicine 12; Leader 15` | as in the sheet |
| SQ_POI_003 | The Cryo Count | a player within 60 m of a wreck; one wreck in three has pods | 1. Open the green one; 2. Feed both costs `RAW_POWER_CELL,CON_BATTERY_CELL,RAW_BATTERY=2`; 3. Strip the pods; 24 h | 1. `Wake 1; Morale 1; Leader 10; Compass Security 1`; 2. `Wake 2; Morale 4; Leader 15; Compass Compassion 2`; 3. `Yield RAW_CIRCUIT_BOARD 3; Yield RAW_WIRE 4; Yield RAW_REGULATOR 1; Morale -6; Compass Extraction 2`; ignored: `Morale -4` | the pods lie beside a wreck; there is no pod field as a place |
| SQ_POI_004 | Picked Clean | a player 80 to 220 m from an unmarked wreck with loose loot, a scavenger or splinter camp on the map | first `Peak Used >= 3`; 1. Watch their road from now on; 2. Let them have it; 3. Tell the camp that we were too slow; 48 h | 1. `MarkCamp; Trust -4; Leader 15; Compass Security 1`; 2. `MarkCamp; Trust 6; Leader 5; Compass Autonomy 1`; 3. `MarkCamp; Morale -2; XP 10; Leader 10; Compass Extraction 1` | the loot really goes to their shelf and can be bought back |
| SQ_POI_005 | Claim, Strip, or Burn | a wrecked post of the capital or a fallen camp within 9 km | 1. Claim it `Level StoresNear:40 >= 1`; 2. Strip it `Peak Used >= 4`; 3. Burn it `Peak Used >= 1` costs `MAT_PITCH_JAR,MAT_RESIN_BLOCK,MAT_RESIN_NODULE,MAT_SMOKEBARK_RESIN,CMP_RESIN_POUCH=2`; 96 h | 1. `Mark Home; Morale 3; Leader 20; Compass Infrastructure 2`; 2. `Leader 10; Compass Extraction 1`; 3. `Morale 1; Smell; Leader 10; Compass Security 1; Compass Autonomy 1`; ignored: `Morale -2` | as in the sheet |

# Part two: the repeatable missions

Source: Mission and Leadership Bible 1.4.1, `DT_ProceduralMissionTemplates.csv`, 12 kinds.
Type-checked offline and tested outside the engine. Never built or played.

## What a player notices

- From hour 10 on the camp asks for what it lacks, in somebody's own words: "Not everybody here has a
  bunk. You can see in the morning who slept on the ground." Whoever does that work says it.
- Everything in it is real: the bench that stands still and the part it waits for, the wreck where
  the missing reference part lies, the animal that was seen and where, the camp whose people are on
  the march, the storm that is coming and in how many hours, the store that is too thin.
- What nobody has on a map yet is only told roughly: "about 2.5 km to the north-east", and the
  tracker shows no distance. Once a player has the place on the sheet, both are exact.
- Now and then there is smoke at a wreck. Somebody is alive there, weak and alone. Take them home,
  send them to another camp with medicine, or leave.
- Other camps have matters to settle: whose wreck it is, dirty water, people who walk through the
  yard, a thief, a short delivery. The one who tells it holds the sheet with three answers.
- A raid on the march asks for six things at once (a guard, two kits, a stocked shelter, whole walls,
  medicine, two lamps), a storm for three. Being ready when it comes pays most of all.
- A lamp and a bunk half way to a place make it a way: a mark on everybody's map, and our people
  walk faster along it for as long as both stand.
- Somebody who is shaken, a new head of department or one whose request nobody met gets better when
  you stay near and see them do good work. Heads need the order "field work" for that.
- Two of them at once and one new each four hours at most. A raid, a storm or somebody alone out
  there may come as a third and sooner. Never the same kind twice running, and nothing the last six
  were about.
- They stand on the mission board of a depot like before and can be dropped there. The tracker in the
  corner shows six lines, the urgent ones on top, and says how many more there are.

## Decisions

- **One runner.** A task is a row of the same make as a side quest (`QRMissionTaskRules.h`, 35 rows of
  12 kinds) and runs in `UQRMissionQuests`: same goals, answers, prices, effects, saves and screens.
  `QRMissionTasks.cpp` answers one question only: how bad is this lack now, 0 to 1, and with which
  names. Weight of the row, lack and how often it ran before make the score; the highest begins.
- **What the simple templates did is done better by these**, except what is about a living animal. Of
  the 13 rows of `DT_MissionTemplates.csv` the four hunts and the milk are still given out, one at a
  time and only while such an animal lives within 900 m of the camp. The other rows (fetch, scout,
  study) stay in the table: a save that has one of them running goes on with it until it is done or
  lapses, and no new one follows. The two scouting rows led to a random point in the wilds. In a survival
  game the timer of `QRGameMode.cpp` no longer hands out missions; it still does in creative mode, where
  nobody lacks anything (hunts and milk only).
- **What the tracker counts** is the first big number that is still missing ("12 / 30" pieces), and
  only then the hours it has to stay so. This holds for side quests as well.
- **No task for what cannot be done.** A piece to build is only asked for once it is unlocked, a part
  only when one lies in the world, a request of a head of department is not asked a second time.
- **A promise is kept.** Whether a reference part lies behind a locked door of a wreck is a matter of
  chance (60 to 85 %). Once the camp was told it is there, it is there.
- **Rewards** follow the law of the bible: what was built or carried home is the reward itself. On top
  come practice for whoever asked, the mood of the camp, the leader's experience and study points.
- **Heads learn.** `XP` for somebody with a desk also counts for the desk: a third of it when the
  mission was about them, a tenth otherwise. "New At The Desk" is just enough to be new no more.
- **Numbers of the camp** (kits, lamps, beds, stock) follow the head count; all of them are in the
  rules file and ours, the sheet names none.

## Stand-ins for the art list

| What | Size | What stands in |
|---|---|---|
| Name tag on a chain | 0.16 m | `SM_LDR_PROOF_TOKEN` |
| Smoke of a small fire, seen from far away | 30 m high | nothing: a line of text and the marker of the tracker |
| Small camp fire beside a survivor | 0.5 m | nothing |

## Open

- The survivor is found by text and marker, not by smoke.
- Flying scavengers cannot be the subject of "What Is That Thing".

## Play test

`qr.Quest tasks` lists all rows with the lack and the sentence each would say now;
`qr.Quest PT_BUILD_INFRA_BUNKS` begins one at once when its lack is there. Host only, survival game.

1. Wait until hour 10 with a few people and no bunks, or force the bunks. One sentence, a tracker
   line "Give everybody a crew bunk of their own". Build them: it ends with a line and better mood.
2. Queue something at a bench for which a part is missing in all stores. After a while "Held Up"
   names the bench, the part and how many. Put them in a depot: done. Instead clear the queue: called
   off after 45 seconds.
3. Research a node that waits for a reference part (`qr.Quest PT_COLLECT_RESEARCH_PART`). Before the
   wreck is on the map: rough direction, no distance. Open the wreck: the part is there.
4. `qr.Quest PT_RESCUE_SURVIVOR` (from day 3, one day in three). Walk to the marker. Somebody stands
   there. F, "Come with me", walk home within 60 m of the office. They are in the settlement list.
5. Let a hostile camp march. "They Are On Their Way" names the camp. Man a guard, hang two kits, and
   so on: the count rises. After the raid without loss it ends well, with a loss it lapses.
6. Two hours before a storm with a worn wall: "Doors Shut". Repair in time and wait for the end.
7. `qr.Quest PT_ROUTE_SAFE_HALFWAY` with a place 400 to 1600 m away on the map. Lamp and bunk within 40 m
   of the marker. Afterwards a shelter mark "Half way to ..." is on every sheet.
8. `qr.Quest PT_NEGOTIATE_WATER` with a known camp and water near. Talk to the one who asks; three
   answers. Charcoal comes from the stores within 80 m first.
9. As a guest: study the animal of "What Is That Thing" with V. The host sees it end.
10. Drop one at a depot's board. Save with two open, load: same names, same counts.
11. Load an older save with "Fiber Run" or "Eyes On the Enemy" running: it goes on, and once it is
    done no other of its kind comes.

## For the next builder

- A third table (contracts) goes into `QRTask::RowCount` and `RowAt`. Everything that has to know a row
  asks there: the runner, the things out there, the sheet, the tracker.
- New clauses for goals: `Seen`, `Tested`, `Supplied`, `Stalked`, `Gate:<m>`, `Beside`, `Ready`, `Passed`, and
  `Known` now has its reading. What each means stands beside its name in `QRDirectiveRules.h`.
- New effects: `Road` (a way with a light) and `Ease` (a weight off the head of a desk).
- `QRMissionPlaces.h` finds places by kind and distance, people at work and camps that talk to us.
- `{Item}` and `{N}` in a goal are filled by `QRTask::Put` before it is parsed. The filled goal of a
  running task is `UQRMissionQuests::GoalOf`; never parse `Rule.Goal` of a task as it stands.

# Part three: the contracts of the other camps

Source: Mission and Leadership Bible 1.4.1, section 5 (`DT_MissionsFactionContracts.csv`, 24 rows: three for each
of eight kinds of people). Type-checked offline and tested outside the engine. Never built or played.

## What a player notices

- From hour 30 on other camps ask for something, and always for a reason that is true: a camp whose water runs
  out in three days, an engineers' yard with nothing to eat, a post beside a Remnant site that is getting warm,
  raiders who are hungry, a wreck that nobody has on the map yet.
- It is offered where those people are. A camp that talks: whoever stands at its gate; their talk panel has a new
  button on top, `"Shared Water Ledger" - hear what they ask of you`. The Concordat sends a courier in dark kit to
  our fence. A starving raider walks up alone. A raiders' store lies under a tarp where one of ours saw it. Two
  are told by one of our own people.
- The sheet says what they want, two to four answers with what each one costs and brings, how many hours are
  left, and what happens if nobody does anything.
- They pay with what they have. The goods come off that camp's real shelf, the one the barter page shows, and
  are gone from it. If the shelf is bare they say so and owe you for it (trust 5). The Concordat has no shelf: its
  rounds come out of the stock it would have armed soldiers with.
- What happens to them really happens: a camp that nobody helped has fewer people and less water the next day, a
  raiders' camp whose store burned marches later and with fewer rifles, a camp that was cheated trusts less, and
  other camps of its kind hear of it.
- Four things stay for good: a treaty (their trust does not fade any more), the bell (when raiders are at our
  camp, two of them arrive half dead, once in three days), the border (no raid from that camp, and nobody of ours
  near it after dark), and a broken word (no camp of that kind signs anything again).
- Whoever asked is told when it is done, at the same place: the same sheet with one button, "It is done" or
  "Here it is". What they wanted goes over then, from the pack or a store of ours near that gate.
- **The map shows where to go.** Every step of a side quest, a task or a contract that has a place is a red diamond
  with its name on the map sheet, for guests too. A place nobody knows for sure is still only told in words.

## Decisions

- Every contract is a row of the same make as the side quests and runs on the same runner. New are when one is
  due (`UQRMissionQuests::StageContract`), what it pays with (`PayOut`), and what is agreed (`KeepPacts`), all in
  `QRMissionContracts.cpp`. Words and numbers: `QRContractRules.h`.
- Two contracts at most at a time, never two with one camp, eight hours from one to the next, and a camp rests 36
  hours after its last one. They do not take a place from side quests or tasks. What was never asked comes first.
- Two kinds of the sheet do not exist as camps. The "Isolationist Holdfast" is played by a camp that talks but does
  not trust us yet (trust -20 to 25) and is afraid of what we carry. The "Remnant-Touched Cell" is somebody who was with
  them, a garrison at a site, and the voice from a listening post. The "Security Junta" is the Concordat, so its three
  rows need the capital to be standing.
- "Kill the leader" uses the leader who walks along with every party of five or more; feeding the hungry ones behind the
  leader's back is the way without a shot and works in 55 of 100 cases.
- The hours of a row are for the work. The way comes on top: five game hours for each kilometre, there and back,
  measured when it is offered. Without that no contract could be done on the 64 km map.
- Distances that say "near" are shares of the map (raiders or a site within 45 % of the way from its middle to its
  edge), because the default map is 16 km and the design's is 64.
- Wrecks lie far from all camps, so the two scavenger contracts speak of a wreck near us.
- An untested sample is no matter of luck: if the plant is poisonous in this world, two people of theirs die.
- "Refugee Sponsorship" moves real people: they leave a camp that really is hungry, has lost its leader or has fallen.
  Whoever is not taken by this contract still comes to our own gate the way they did before.
- A contract that was accepted can be given up at a depot's board. That has the same end as letting it lapse.
- Killing whoever was sent to us costs 25 trust and the same in hostility.

## The 24 rows

All 24 run. The last column is what the design sheet asks for
and the game has no piece for.

| Id | Name | Who asks, and in which state | Answers (price) | What is not there |
|---|---|---|---|---|
| FQ_001 | Shared Water Ledger | Commonwealth, water for less than 4 days | 1. Clear three intakes near them, tell them: treaty, goods. 2. Hand over our filters (needs `TN_WATER_SAFETY`): treaty. 3. Sell the help: more goods, trust -18, others hear of it | a pipe or a water route |
| FQ_002 | Refugee Sponsorship | Commonwealth, while people leave another camp | 1. Find the one who fell behind and bring them there. 2. Bring them home. 3. Refuse | splitting a larger group |
| FQ_003 | Mutual Defense Bell | Commonwealth, hostile raiders near it | 1. Two signal masts half way: the bell. 2. Only warn each other: their camp on our map. 3. Refuse | soldiers of theirs who really come |
| FQ_004 | Proof of Discipline | Concordat, a listening post stands, at least 4 people here | 1. Twelve hours with 3 guards, 3 kits and no worn wall: rounds, drill, four quiet days. 2. Bribe (6 food or medicine): two quiet days. 3. Refuse | a patrol to rescue |
| FQ_005 | The Cache Ledger | Concordat, a hardpoint stands, raiders somewhere | 1. Count four crates, touch nothing: rounds. 2. Empty them: a raid of the Concordat. 3. Burn them: the raiders lose rifles | - |
| FQ_006 | Prisoner Transfer | Concordat, a forward post stands | 1. Pay 8 food: two people come. 2. Break the post: they come too, and the capital is angry. 3. Refuse: two more soldiers for it | a trial; a prisoner one can see |
| FQ_007 | Sample Exchange | Science, we have an untested wild food | 1. Test it, bring 3 pieces: medicine, notes. 2. Give it untested. 3. Refuse | - |
| FQ_008 | Unsafe Experiment | Science, an awake site near it or little medicine | 1. Shut down three devices round the camp: medicine, notes. 2. Steal the notes and get 120 m away. 3. Let it be: it goes wrong | - |
| FQ_009 | Remnant Reading Pact | Science, a site near it that we know | 1. Study it while it is calm, share: it settles, treaty. 2. Study it in secret: broken word. 3. Stay away | - |
| FQ_010 | Parts For Power | Engineers, food for less than 2.5 days | 1. Bring 12 food: everything you carry is mended, parts. 2. Walk with the one who has their sacks. 3. Refuse | a power piece as payment |
| FQ_011 | Bridge Crew | Engineers, 1.2 km or more away, no road yet | 1. 6 logs or planks, shore up three places, a lamp and a bunk: a road. 2. Pay 16 materials, lamp and bunk only. 3. Refuse | a bridge; canyons |
| FQ_012 | Grid Isolation | Engineers, an awake site near them | 1. Fit three isolators round the yard: parts, it settles. 2. Cut the feed in secret. 3. Let them: parts, it wakes | - |
| FQ_013 | Finders Keepers | Scavengers, a wreck with loot that nobody has on the map | 1. Half each. 2. Buy the map (8 parts, rounds or medicine). 3. Race for it. 4. Follow their tracks | seeing them run |
| FQ_014 | No Bosses | Scavengers at trust 25 or more, a known wreck with loot | 1. They work it: half comes to our stores after 18 h. 2. With a guard of ours: three quarters. 3. Refuse | - |
| FQ_015 | The Bad Deal | Scavengers, food for less than 4 days, raiders near | 1. Pay 10 food. 2. Take the debt over: the raiders march on us. 3. Give the raiders away. 4. Squeeze them | - |
| FQ_016 | Do Not Bring It Here | a wary camp, while we have sick people or turned beds | 1. A whole day without either, then tell them: food or medicine. 2. Say that the sick are kept outside. 3. Refuse | a Holdfast camp of its own |
| FQ_017 | Closed Gate Medicine | a wary camp with medicine, while we have sick or wounded | 1. 6 food on the stone. 2. Take it all: trust -60, three kinds of camps hear of it. 3. Get everybody well and show it | the same |
| FQ_018 | Border Lights | a wary camp, after somebody walked past it at night | 1. Four lights round it: the border. 2. Refuse | the same |
| FQ_019 | The Price of Hunger | raiders with food for less than 2 days | 1. Give 12 food. 2. Take them in: two more people. 3. Point them at the Concordat. 4. Send them away: they march | - |
| FQ_020 | Burn Their Teeth | raiders with 5 soldiers and hostility .35 | Find the store, then 1. burn it, 2. carry it home: they march, 3. leave an explosive arrow in it | - |
| FQ_021 | The Leader Is The Raid | raiders after two raids, their leader alive | 1. Kill the leader. 2. Feed the hungry ones (14 food). 3. Buy a week (30 rounds) | taking a leader prisoner |
| FQ_022 | The Bright Lie | somebody of the touched, any site that is not dead | 1. Study it. 2. Touch the lamp. 3. Let them sleep (2 medicine). 4. Send them away | a camp of the Cell |
| FQ_023 | Human Relay | somebody who got away from a held site | 1. Drive the garrison out. 2. Pay 10 food or medicine. 3. Refuse | the two people as bodies |
| FQ_024 | Cut The Signal | one of ours, a listening post stands and the Concordat is at hostility .30 | 1. Put the post out of action. 2. Stay unheard within 80 m of it for a minute | a tower of the Cell |

## Stand-ins for the art list

| What | Size | What stands in |
|---|---|---|
| Silted water intake | 1.6 m | `SM_Debris_Dry_Rocks1` |
| Signal mast with a bell; it lies on the ground until it is put up | 2.4 m | `SM_antenna_01` |
| Boundary light on a pole, the same | 1.6 m | `SM_antenna_01`, no lamp |
| Ammunition crate of the Concordat | 0.9 m | `SM_Crate_01a` |
| Raiders' crates and their store under a tarp | 1.0 m and 1.1 m | `SM_Crate_01a`, no tarp |
| Humming device, power feed box, bright lamp | 1.3 m, 0.9 m, 0.9 m | `SM_Device01` |
| Case of notes | 0.4 m | `SM_TEC_DATA_CORE` |
| Isolator | 0.5 m | `SM_CON_FUSE_LINK` |
| Shored-up slope | 2 m | `SingleLog1` |
| Courier of the Concordat | a person | the raiders' dark kit |
| A bell that rings, a knock at the gate | sounds | text only |

## Open

- What the bell does is felt, not seen: two raiders arrive wounded. Nobody of theirs walks to us.
- The road of "Bridge Crew" counts like the ways of part two: people of ours walk faster along it.
- A camp that falls or turns against us ends its contract with one line and nothing else.
- Nothing of this has been played: the pace (eight hours, two at a time) is a guess.

## Play test

`qr.Quest contracts` lists all rows with what each one waits for, and what is agreed. `qr.Quest FQ_001` begins one at
once with the nearest camp of the right kind, whatever state that camp is in; only what it speaks of has to be there
(a wreck, a site, a post, a food nobody has tested, enough people here). Host only, survival game.

1. `qr.Quest FQ_007` with a wild food nobody has tested in the pack. A line says which camp asks, and where its red diamond
   stands on the map. Walk there, F: the talk panel has the button with the name of the contract.
2. Read the sheet: their words, what happens if nobody comes, hours left. Take the first answer. The tracker
   says what to do; the red diamond on the map stands at the camp.
3. Test the food at a Research Bench, go back with three pieces. "Here it is" is greyed out with "Not yet" before the
   test and open after it. The three pieces are gone, medicine is in the pack and no longer on their barter page.
4. `qr.Quest FQ_001`: three heaps near that camp, "Clear" each, tell them. Afterwards `qr.Quest contracts` ends
   with "agreed with ...: Treaty", and their trust stands still for days.
5. `qr.Quest FQ_002`: go to the diamond, somebody waits there, F, walk them to
   the gate. They walk in. The other way: bring them home, they are in the settlement list.
6. `qr.Quest FQ_004`: a courier in dark kit walks up to the fence. Three guards, three kits, no worn wall, twelve hours.
   Rounds are in the pack, or at the fence if nobody is near.
7. `qr.Quest FQ_013`: take "Half each". The wreck is on the map, half of its loot is gone
   and stands on their barter page.
8. `qr.Quest FQ_019`: somebody thin walks up. Say "Go home": they march, the usual raid warning comes.
9. `qr.Quest FQ_020`: rough direction only, no distance. At 35 m the store is found; F opens the sheet; burn it.
10. `qr.Quest FQ_003`, put up both masts (they lie on the ground until F), tell them. Then let a raid come: "The bell at
    ... has answered", two raiders are wounded.
11. As a guest: F at the gate, take a contract, do it, tell them. The host sees the same lines and the same end.
12. Save with one contract open and one agreement, load: both are there, the diamond too.

## For the next builder

- A row that needs another kind of camp: give its `Side`, write the state in `StageContract`, and add the words that
  follow to `DoDeal`. `Tools/Tests/contract_rules.cpp` says what a row must have.
- `UQRMissionQuests::HasPact(CampId, Kind)` answers what is agreed. The kinds are in `QRContract::Pact`.
- New clauses for goals: `Headless`, `PostDown`, `Garrison`, `Studied`, `Wake`, `Larder:<store>`, `Shelf:<ids>`; `Back` is told to
  whoever asked. New effects: from `Pay` to `Crew` in `Words` of `QRMissionQuestRules.h`.
- A place on the map sheet for any step: set `FQRBoardLine::bHasLocation` and `Location`; the sheet draws it.
