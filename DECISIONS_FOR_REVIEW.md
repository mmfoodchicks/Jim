# Decisions for you to review

You asked on 23 December 2026 to make all recommended changes and log them, so that
you can decide later. Every row has a number. Tell me "change P3" or "P3: make it
30 seconds" and I do it. A row you say nothing about stays as it is.

"Where" names the file for each number, under `QuietRiftEnigma/Source/QuietRiftEnigma/`
unless another path is given. The code has been built in Unreal, but nobody has played it
yet, so the numbers in particular are first guesses. Rows marked **Decided** are settled.

## N. Names and words

The four marked "you chose" are your own answers from 23 December, listed so that
everything is in one place.

| No. | Before | Now | Where |
|---|---|---|---|
| N1 | Director Harlan Voss | Director Graeme Imrie, Scottish, about 64 (you chose) | `Public/QRDirectorName.h` and the texts |
| N2 | Ship's crew: Dr. Adaeze Okafor, SFC Marisol Reyes, Lt. Priya Raman, Callum Hollis, Ezra Lindqvist, Dorian Kessler, Dr. Hana Sato and a name in the notes | Dr. Ngozi Umeh, SFC Ivelisse Matos, Lt. Sahana Bhat, Callum Docherty, Isak Forsgren, Olivier Claes, Dr. Tomoko Onodera, N. Sayegh (you chose) | `PROLOGUE_DESIGN.md` 2 |
| N3 | The moon Tharsis IV | Semele (you chose) | texts everywhere |
| N4 | Two lists of villagers' names | both replaced (you chose). Twenty people for the starter village, 24 first names for later arrivals that women and men both have. The game had a third list with the old names, Asha to Hale and three veterans; since 24 December it takes eleven of your twenty | `Tools/EditorScripts/qr_spawn_starter_village.py`, `Public/QRCampRules.h`, `SpawnStarterColonist` and `SpawnFieldVeterans` in `Private/QRGameMode.cpp` |
| N5 | Names for dogs, penned animals and the character creator from the usual lists | 12 dog names, 36 for pen animals, 20 for the creator, chosen the same way | `Public/Wildlife/QRDogFollow.h`, `Private/QRMountPen.cpp`, `QRLookRules.h` |
| N6 | Dialogue, notes, missions, camp talk in one voice | rewritten under your No AI Tells directive. Every line old beside new: `Docs/Writing/TEXT_CHANGES_2026-12-23.md` | the files named there |
| N7 | Item cards showed "(auto-seeded)" or a developer's note, cut at 55 characters | one or two plain sentences for each of the 512 items | `Content/QuietRift/Data/DT_ItemText.csv` |
| N8 | 22 research projects showed recipe codes | plain descriptions | `Content/QuietRift/Data/DT_TechNodes.csv`, column Notes |
| N9 | **Decided 24 December.** Three mission titles changed: Extraction, Not Victory is now The Printhead; The Human Cost is People at the Edge of Camp; The Last Council is The Council. No Global Stockpile, Micro Improvements and Capital Breadcrumbs stay as in your design sheet | the titles of the sheet | `QRStoryRules.h`, `DT_MissionsMainQuestline.csv`, `DT_MainQuests.csv` |
| N10 | Everybody in the camp asked for things in the same voice | each trade has its own: guards give short orders, the cook complains, the engineer says a number and stops, the scout counts metres, the researcher doesn't finish sentences. About half the results are now one plain sentence | `Private/QRMissionTaskRules.h` |
| N11 | A walk between two of your depots was called a round | supply run | `Private/QRRouteDirector.cpp`, `Private/QRSettlementWidget.cpp` |
| N12 | Somebody who leaves over how the camp is run: "I don't agree with what this camp does" | they name it, for instance "here it's always sending people away, and I've had enough of it", and the screen says what would keep them | `Quarrel`, `Amends` in `Private/QRCampCreed.cpp` |
| N13 | Bhat's rule about lights that don't move, with its name | one sentence shorter, so that she no longer explains the crash before it happens | `DT_PrologueDialogue_Authoring.csv`, `RAM_03` |

## P. The player (report 44)

| No. | Before | Now | Other way | Where |
|---|---|---|---|---|
| P1 | One difficulty | Easy, Normal, Hard: 0.85, 1 and 1.15 times the danger (your Math Bible's numbers) | a wider spread | `Private/QRDifficultyRules.h` |
| P2 | Difficulty fixed | the host can change it in the pause menu | only at the start | `QRPauseMenuWidget.cpp` |
| P3 | No lying down | Z, down in 0.9 s, crawling at 0.9 m/s | faster | `Public/QRProneRules.h` |
| P4 | Co-op: back at the start after 3.5 s | lying hurt for 180 s, helped up in 12 s; Easy 225 s, Hard 135 s | shorter | `Private/QRDownedRules.h` |
| P5 | Dying cost nothing | when nobody is up: Easy 1, Normal 1.5, Hard 2 days pass, the camp lives on 55 %, spirits fall by 8 a day. Without a camp 12 hours. Creative costs nothing | no lost days alone | `WipeHours`, same file |
| P6 | Fixed keys | every key can be changed, a taken key changes places | refuse a taken key | `Source/QRUI/Public/QRKeyRules.h` |
| P7 | No controller | layout of an Xbox pad, the stick moves a pointer in menus | menus you step through | same file, column Pad |
| P8 | The capital's anger did nothing | at 40 Imrie warns, at 75 he says it again, 10 hours later 4 to 9 guards come and don't turn back | milder, or no guard | `Private/QRImrieRules.h` |
| P9 | Vents, ice and iron ground were only scenery | steam blasts for 17 health a second, cold round Ice Tunnels, bad air in sinkholes, a map and red dot that wander over iron | only a warning | `Private/QRLandRules.h` |
| P10 | Wrecks waited for you for ever | half of what lies open is gone after 20 days, after 8 near salvagers. Keys, locked rooms, story parts stay | slower, or off (`PerDay` = 0) | `Private/QRScavengedRules.h` |
| P11 | Loose rounds went in at the gun's full speed | 0.15 s for each loose round on top (30 rounds: 6.9 s instead of 2.4 s); a filled spare magazine 1.2 to 2 s | old speed for loose rounds | `Source/QRItems/Public/QRMagazineRules.h` |
| P12 | Magazines were a word | four new items; colonists and creative do without them | colonists too | same file |
| P13 | A pad button with two meanings acted when pressed | it acts when let go, so that holding it can mean the second thing | act at once and give up the second meaning | `Private/QRPadInput.cpp` |
| P14 | The start wreck lost days like any other after a wipe | your starting place, your camp and every depot are left alone while days pass | only the camp | `Private/QRDaysPass.cpp` |

## C. The camp and its people (reports 39 and 40)

| No. | Decided | Other way | Where |
|---|---|---|---|
| C1 | Everybody in the camp needs 3 L of water a day. Cask 160 L, rain catcher 60 L | other amounts; the design gives none | `Private/QRWellRules.h` |
| C2 | Four days of water in the wreck's tank, for old saves too | thirst from the first day | `GraceDays` |
| C3 | Thirst never kills a colonist: health stops at 35, pace at 70 % | they can die of it | `HealthFloor`, `Pace` |
| C4 | Raw water makes 8 % of those who drink it queasy. Dew gives 14 L of clean water a day, acid rain must be boiled | no risk | `RawSickChance`, `DewPerHour` |
| C5 | Creative worlds need no water | the same need everywhere | `UQRCampLife::WaterDay` |
| C6 | New pieces: Water Cask, Rain Catcher, Latrine, Sickbed, Mess Table, Proper Bed, Memorial | | `QRCampPiece.cpp`, `QRFramePiece.cpp` |
| C7 | Homes have four grades: rest 90 to 120 %, mood -2 to +4 | all alike | `Private/QRHomeRules.h` |
| C8 | Camp fever: 35 % a day at the very worst, none in a camp of four, ten safe days after it. Players can catch and carry it | wounds and bad food only | `Public/QRFeverRules.h` |
| C9 | Quarantine is the sickbed. Tools and food are not kept apart | build that as well | report 39 |
| C10 | A person's traits, opinions and former trade follow from the name | rolled once and saved | `Private/QRTraitRules.h` |
| C11 | Nine bad states of the heads of the camp, with our own effects and hours. "Favoritism" is left out | build quarrels between two people first | `Private/QRStrainRules.h` |
| C12 | An unanswered request costs that person 5 % pace, 15 % at most, for two days | no effect | same file |
| C13 | A memorial gives +2 to +6 morale once for each group of dead | a grave for each | same file |
| C14 | What the camp stands for: eight scales that move with what you do, 1.5 % forgotten a day. A person who disagrees is in a worse mood (+8 to -10) and may leave | mood only | `Private/QRCreedRules.h` |
| C15 | Survivors to find at 40 % of the wrecks farther than 350 m, five in a world | more, or none | `Private/QRFindRules.h` |
| C16 | **Decided 24 December.** Strangers come to a camp that does well: one at a time, 10 % a day at best, none once 16 people live there (was: two at a time, 20 %, 24 people) | off | same file |
| C17 | People at the start: 8, 7, 6 or 5 for 1, 2, 3 or 4 players. Those too many whom nobody has talked to leave in the first night | always 8 | `QRFind::Starters` |
| C18 | Small studies: three to choose from, one changes each day | three new ones a day | `Private/QRStudyRules.h` |

## A. Other camps, prisoners (report 41)

| No. | Decided | Other way | Where |
|---|---|---|---|
| A1 | Imrie stands at the garrison camp with two guards | a room in the capital, which needs a building | `Public/QRCampHomeRules.h` |
| A2 | If he is killed or held the raids go on, badly planned, until the garrison is beaten | his end is the end of the raids | `Decided`, same file |
| A3 | He can be taken prisoner and can agree to leave us alone. Hurting one of his people breaks that. He never joins us | he can only die; or he does join after a long time | `Public/QRCaptiveRules.h` |
| A4 | Splinter camps and the Concordat shoot at sight, others only when attacked, and forgive after 6 hours | camps that dislike us shoot as well | `ShootsAtSight`, `ProvokedHours` |
| A5 | Driving out a raiders' camp: morale +4, trust +4. A camp that never raided us: -8 and -12 | no price | `RaidersOutMorale` and below |
| A6 | Four prisoners at most. They eat, don't work and have no cell. Without a guard 2 in 10 get away in a night | cells and work, which need models and a pose | `QRCaptiveRules.h` |
| A7 | A raider joins after about 3 days, a commander after 5 to 7, a leader after 10 | slower | `PerDay`, `WonAt` |
| A8 | Killing somebody who gave up: morale -6, trust -10 with every camp | a higher price | `KilledMorale`, `KilledTrust` |
| A9 | Prisoners are asked questions. There is no torture in the game | a harsh choice with a price in morale | `Private/QRCaptiveDirector.cpp` |
| A10 | Prisoners can give two of the leads to Obscura | none | `MostLeads` |
| A11 | Half of the capital's posts are empty on the first day, one of each ring is always held. An empty one is manned every 4 to 7 days | all held from the start, as before | `EmptyAtFirst`, `WakeDays` in `Source/QRCombatThreat/Public/QROutpostRules.h` |
| A12 | A post you beat comes back after 10 to 14 days, unless you burn it out with a cutting torch (45 s) | it stays lost, as before | `BackAfterHours`, `BurnSeconds`, same file |
| A13 | Hungry camps move in with a neighbour within 10 km after two days, beaten raiders move away once, a camp of 15 splits, five times in a world at most | camps stay where they are | `Private/QRCampMoveRules.h` |
| A14 | A camp that moves is a new camp: agreements from finished contracts don't go with it | they do | `Private/QRCampMoves.cpp` |
| A15 | He only says that his guard is getting ready when there are people to send | he always says it | `Private/QRImrieRules.h` |

## B. Building and upkeep (report 42)

| No. | Decided | Other way | Where |
|---|---|---|---|
| B1 | A ladder takes you to its other end with one press. Villagers and raiders can't use one | an animated climb, for everybody | `QRFramePiece.cpp`, `Private/QRStairs.cpp` |
| B2 | Stairs need no research, a ladder needs Cordage | research for both | `BetterOf` |
| B3 | Building a better wall in place costs its full price and gives back half of the old one | pay the difference, as the design says | `GiveBack` in `QRBuildModeComponent.cpp` |
| B4 | Four grades of wall: timber, stone, steel, composite | the design's six | `Public/QRDefenceRules.h` |
| B5 | **Decided 24 December.** Raiders reach a store on an upper floor by the stairs only, and no store through a wall. With only a ladder up there they give up and try another store; your own people cannot get up there either | from below, as before | `QRRaidPartyAI.cpp` (`AtStore`) |
| B6 | Each machine wears by itself. The first 25 % cost nothing, a repair takes off 80 % and needs 2 or 3 parts | one number for the whole base, as in the design | `Source/QRLogistics/Public/QRUpkeepRules.h` |
| B7 | Fastener Sets and Fuse Link Packs are the spare parts | an item of its own | `PieceWants`, `BenchWants` |

## R. Rules I work by

| No. | How I read it |
|---|---|
| R1 | Three Opus (I am one of them) and the one Fable while it is code. When the models start: two Opus, I am one, and the Fable only reviews |
| R2 | No models, textures or Blender before all code is done. What is missing is in `ART_NEEDED.md` |
| R3 | A new named character only with your word. People the game makes up take a first name from the lists of N4 |

## W. Routes, crops, plants, new places (report 43)

| No. | Decided | Other way | Where |
|---|---|---|---|
| W1 | Rounds go between two depots within 3 km, six at once | further, more | the constants in `Public/QRRouteRules.h` |
| W2 | Robbers strike only out of sight and never within 200 m of a player; they hurt a porter to 60 % and never kill | an ambush one can walk into, deaths | same file |
| W3 | Out of sight the way is a straight clock, also across water | real walking all the time | `Private/QRRouteDirector.cpp` |
| W4 | Half of the food and medicine always stays in the store a round loads from | take all | `MayTake` in `Public/QRRouteRules.h` |
| W5 | The third sled kind is a Hand Cart (Metalwork 1, Camp Workbench). The design goes on to an engine cart and a rover: both are on the list for later (`CODE_BACKLOG.md`, part 10). An earlier version of this row said that you had ruled out a rover; you never did | an engine cart | `Private/QRSledRules.h` |
| W6 | Animals pull 180, 280 and 400 kg | lighter, heavier | `PullsKg` in the same file |
| W7 | Growing times, yields and the effect of water are ours | the design gives none | `Crops` in `Private/QRCropRules.h` |
| W8 | Trial bed: one piece, dust over 15 m, and a poison no fire takes out is not sown again | a separate quarantine plot | `TrialSpores` there, `SettleTrial` in `Private/QRFarmPlotActor.cpp` |
| W9 | Players may pick a ripe bed by hand | farmers only | `AQRFarmPlotActor::Interact` |
| W10 | How rare the five new plants are | more, fewer | `Stands` in `Private/QRPlantRules.h` |
| W11 | Work Gloves work from anywhere in the pack, 120 uses | a slot for hands | `Private/QRPlantTouch.cpp` |
| W12 | Damage to bare hands 4 to 15, 6 for running through knifeleaf | softer | `QRPlantRules.h` |
| W13 | Meltpod open 16:48 to 20:24, 1.8 times the yield; resin chimney 6 s in 24 | other times | `QRPlantRules.h` |
| W14 | Animals and villagers are not hurt by plants | they are | `QRPlantTouch.cpp` |
| W15 | Ember Lace also makes painkillers; what each new plant gives | medicine only | `Tools/EditorScripts/qr_append_routes_crops_items.py` |
| W16 | One rover bay, one relay, one pod bank and up to six old camps in a world | several, by map size | part 7 of `PlacePOIs` in `Private/QRWorldGenSubsystem.cpp` |
| W17 | The relay shows 2 km of map to everybody | only to the one who opened it, or further | `SurveyM` in `Private/QRWreckRules.h` |
| W18 | Old worlds do not get the new places | add them on load; they could land on a base | `CurrentWorldGenVersion` in `Public/QRWorldGenSubsystem.h` |
| W19 | Left out: frost haze, name tags and gas at the pods, papers and survivors in the new places | later, with the art | here |

## L. Requests of the heads of the camp (report 47)

| No. | Decided | Other way | Where |
|---|---|---|---|
| L1 | Eight more requests can be asked, 110 of 124 in all. The 14 that stay out need things the game does not have: set rations, traps, masks for miners, thieves among your own people | build those too | `DT_LeaderDirectiveBindings.csv`, written by `Tools/EditorScripts/qr_append_leader_directives.py` |
| L2 | A **Seed Vault** to build: a chest only players open. Nobody eats from it, raiders pass it by, seed keeps for months | the pantry with a rule that some food may not be eaten | `Private/QRFoodStore.cpp`, numbers in `Public/QRFoodStoreRules.h` |
| L3 | Four pieces of a crop count as enough to start again | one, since one is a seed | `VaultStart`, same file |
| L4 | A leg of a supply run counts as escorted from 200 m on, with a player within 200 m for 60 % of the time | the whole way | `Escorted` in `Public/QRRouteRules.h`; the request is asked only when such a run exists |
| L5 | The story asks for two of the capital's posts to be put out of action, and only posts with people in them count now. With fewer than two it asks for fewer | let empty posts count when somebody burns them down | `Private/QRStoryDirector.cpp` |

## S. The ship before the crash (report 45)

| No. | Decided | Other way | Where |
|---|---|---|---|
| S1 | The people on the ship speak in subtitles while you stand or walk; F brings the next line | the talk window with answers to choose, as in the camp | `Private/QRPrologueNPC.cpp` |
| S2 | Walk off and they stop; come back and they go on from there | they begin again | `Private/QRPrologueNPC.cpp`, the prologue rules in `Public/Prologue/QRAssessmentRules.h` |
| S3 | The sprint clock starts when you leave the line | when you step on it, as the design had it | `FSprint`, same file |
| S4 | The jump over the foam counts in both directions | only from the near side | `FGap`, same file |
| S5 | The three numbers of the lean station hang one above the other past the wall: from their old place no lean could show them | a longer lean | `S06_PLACARDS` in `Tools/EditorScripts/qr_build_prologue_ship.py` |
| S6 | Lockers stay shut until it is their station's turn, and the gun and the axe can be put back by hand | open from the start | `Private/QRIssueLocker.cpp` |
| S7 | Nobody can be hurt on the ship | a price for shooting at people | `Private/QRPrologueNPC.cpp` |

## F. Your cradle and the fall (report 46)

| No. | Before | Now | Other way | Where |
|---|---|---|---|---|
| F1 | Two plans for who plays a beat: the director or the actor | the director plays all of them, the picture comes from one other class | the actor runs its own scene | `Private/QRPrologueDirector.cpp` |
| F2 | Cradles 1.25 m apart, both rows closed, no way to the front of 614 | 1.15 m apart, a way round the +X end | a gap in the middle of the rows | `CRADLE_X0`, `CRADLE_PITCH` in `Tools/EditorScripts/qr_build_prologue_ship.py` |
| F3 | 613 on your right, as the numbers ran | the front row counts the other way: Lina on your left, as the scene says, and turned towards you | change the scene instead | `CRADLE_ROWS`, `CRADLE_LINA`, same file |
| F4 | Long window of Bay C 12 m wide | 15 m, so that 614 looks out through the middle of it | 12 m | `WINDOWS`, same file |
| F5 | Two shots from outside only once models exist | shown now, with stand-in shapes | stay in the pod: `qr.Prologue.ExteriorShots 0` | `Private/QRPrologueCinematic.cpp` |
| F6 | Some rows of the camera and debris tables showed nothing | nearer and retimed, listed in report 46 | the old numbers | `Content/QuietRift/Data/Prologue/` |
| F7 | The stone at its true speed is a dot until the last instant | true until 3.7 s before the hit, then slower, so that you see it is a rock | true to the end | `StoneDrawnM` in `Public/Prologue/QRPrologueSceneRules.h` |
| F8 | You lie flat or stand | 30 degrees back, eyes 2.1 m up, head turns 50 degrees each way | steeper | `Private/QRCryoPodActor.cpp`, limits in `QRPrologueSceneRules.h` |
| F9 | Reduce Camera Shake says nothing about being turned | it also stops the scene from turning your head to Lina | turn it anyway | `Beat` in `Private/QRPrologueCinematic.cpp` |
| F10 | Reduce Flashing: no number | flashes reach 60 % and rise softly | none at all | `ReducedWhite` in `QRPrologueSceneRules.h` |
| F11 | Reduce Graphic Content: open | no bodies in space | bodies far away only | `Private/QRWreckage.cpp` |
| F12 | Brightness of space not said | sunlit white is 80 nits, sun 300 lux, and the exposure is set to it | real sunlight, far brighter than any lamp on the ship | `Private/QRSceneShapes.h` |
| F13 | Pack, journal, map, crafting and item list opened over the scene | they stay shut while you lie in the cradle; Esc still opens the pause menu | leave them open | `IsWatchingScene` in `Private/QRCharacterMotion.cpp` |
| F14 | The launch tube stood still and the pod fell out of it | it goes with the pod, and its lamps pass at 9 m a second, 1.2 with Reduce Flashing on | the pod's real speed, which would flicker | `TickFall` in `Private/QRPrologueCinematic.cpp` |

## D. Your downloaded packs (2026-12-24)

| No. | Before | Now | Other way | Where |
|---|---|---|---|---|
| D1 | 141 large meshes with the wrong material: big cave rocks, cliffs, whole ruined buildings. No part of the game's code or data names them | still so. Getting them back means another 6.6 GB for you to download | restore them too: tell me, it is one step | `ScifiJungle` and `Ruined_Modern_Buildings` under `QuietRiftEnigma/Content/` |
| D2 | 1,898 pack files without their textures, materials, skeletons or sounds | the copies from May, which still have them | the June files: undo the commit "Restore 1,898 damaged Fab pack files" | list in `QuietRiftEnigma/Tools/EditorScripts/qr_pack_files.tsv` |
| D3 | `qr_wire_fab_packs.py` gave a mesh without a material the first one in the pack | it leaves the mesh alone and only shows what it would do | | `QuietRiftEnigma/Tools/EditorScripts/qr_wire_fab_packs.py` |
