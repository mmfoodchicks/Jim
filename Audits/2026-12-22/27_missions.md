# 27. Missions

Part one: the side quests. Part two, at the end: the repeatable missions.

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

- **"Pen Break" waits for one line** in the pens, which were being written at the same time. It
  belongs where an animal gets out (`UQRMountHusbandryComponent::LiveInPen` answers `BrokeOut`),
  after the animal has left the pen:
  `if (UQRMissionQuests* Side = UQRMissionQuests::Get(this)) Side->NoteBreakout(Animal);`
  The animal then runs 200 to 340 m out and the quest follows within ten hours. Without that line
  it never begins; nothing else is affected.
- The depot's mission board (`QRSettlementWidget.cpp`) prints side quests as if a leader had asked.
  The lines for it are in the result of this job; `FQRBoardLine::bSideQuest` is there for them.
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

- Faster walking on a way with a light needs one line in `QRDepartment.cpp` (and the include
  `QRMissionQuests.h`). Until then a way is only a mark on the map:
  `C->TravelRate=FMath::Clamp(C->WorkRate*Mod.Travel*UQRMissionQuests::WayPace(C),.4f,1.8f);`
- The depot's mission board (`QRSettlementWidget.cpp`) prints side quests as if a leader had asked, and
  a task without the line that says what to do. `FQRBoardLine::Detail` has that line.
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
