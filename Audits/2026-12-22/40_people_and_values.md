# 40. People and what they stand for

23 December 2026. Rules tested, type-checked offline. Not built in Unreal, not played.

## Traits and former trades (9.10)

Everybody has one or two of the 25 traits of the Final Encyclopedia (chapter 13) and a trade
from before the crash. Both come from the name, so the people of an old save have them too
and nothing is saved. Two that contradict each other (Loyal and Greedy, Night Owl and Early
Riser) never meet in one person.

They stand on the crew list and in the talk screen, there with what each means; also for
somebody who has not joined yet, so there is a reason to pick this one.

| What a trait can change | Where it is read |
|---|---|
| pace, morning and evening, good mood, with or without a head | `AQRNPCColonist::AdvanceTeams` |
| walking pace, load a trip | the same; `UQRHaulerComponent::Plan` |
| tiring, resting, mistakes | `AQRNPCColonist::PassHours` |
| harvest, medic's hand | `TickFarmerJob`, `TickMedicJob` |
| how far a watch sees | `UQRDefenceDirector` (posts with somebody on them) |
| courage in a raid | `UQRCivilianReactionComponent::GetMorale` |
| food a day, how easily they fall ill | `ConsumeDailyRations`, `UQRCampLife` |
| own mood, the others' mood (at most 5 points) | `UQRCampLife::MoodOf`, on top of the saved morale |
| staying when asked | `AskToStay` |

Over many names the average pace is 1.01 and food 0.99: the camp as a whole is as strong as
before. Where the book names a number the colony does not have (sprint stamina, melee damage,
clue yield) the nearest one it does have stands in.

**The former trade** is one of three for each craft ("Once a vet"). It names a second craft in
which they count as next to their own: 1/1.15 of the pace instead of 1/1.35, and fewer slips.
The list says "Knows it from before" when they work in it.

Rules: `QRTraitRules.h`, `QRPeople.h`; test `trait_rules.cpp`.

## What weighs on the heads, and the dead (9.12)

One state, "shaken, -10 %", became nine. Each has a cause that already happens in the game,
an effect, and something a player can do about it. The card of the person and the depot
screen (ON THEIR MINDS) say all three.

| State | From | Effect on the team | What helps | Hours at most |
|---|---|---|---|---|
| Overwhelmed | a request left too long | pace 90 % | answer one of that head's requests | 24 |
| Overprotective | a death in the team | looks for work at 75 % of the distance, nobody goes hunting or scouting | service, good drill, beaten raid | 48 |
| Vengeful | the same, during a raid | courage +8, pace 94 % | beaten raid, service | 48 |
| Grieving | the same, for somebody of little composure, and for the two others who stood closest | own pace 88 %, own mood -8 | service | 72 |
| Panicky (guard lead) | a raid that stole or killed | courage -12 | good drill, beaten raid, service | 36 |
| Hesitant | own health below 45 % | pace 92 %, courage -6 | health above 85 % | 36 |
| Burnt out | worked until worn out | pace 88 % | a night off in a bed | 48 |
| Tunnel vision | 14 hours at a desk over the same shortage | walks at 85 % | clear the shortage, answer a request | 36 |
| Shaken | older saves | pace 90 % | answer a request, beaten raid, service | 24 |

Experience shortens them by up to half, and whoever got over one with help gets over the next
in two thirds of the time ("Crisis Proven" on the design's sheet). A second one replaces the
first when it would last longer. Not as states: "Authority Gap" is the word Inexperienced a new
head always had; "Ideological Friction" is what people believe in (9.11); "Favoritism" needs
disputes between two people, which the game does not have.

Requests a head has given up on (`GetTotalDebuff`, called by nobody until now) take 5 % each
from that team's pace for two days, 15 % at most. The card says so.

**Memorial** (`BLD_MEMORIAL`, 8 stone, 1 plank, 2 branches): shows the names of the dead. F by
day calls everybody but the guards for 35 seconds. When it is over the camp gains 2 to 6
morale, by how many came, and grief ends. Once for the same dead; a storm or a raid stops it.
The civic request LD_CIVIC_010 asks for it.

`QRStrainRules.h`, `QRCampHeads.cpp`, test `strain_rules.cpp`; saved: `Career.StrainKind`,
`StrainAbout`, `bProven`, `CampLife.Served`. The names come from `FQRLegacySaveData::Dead`.

## What the camp is known for (9.11)

The eight axes of the design (`CampPolicyVector`, order of `QRQuest::Axis`) already moved with
quest answers and were saved, and nothing read them. Now:

**Everybody has opinions.** Two axes they care about and one they are against, from the name,
so an old save has them as well. The talk screen says it: "Cares about a strong guard and
building for years. Against using Remnant machines."

**Deeds move the camp**, in steps of 0.05 on a scale from -1 to 1:

| Deed | Points |
|---|---|
| Newcomers taken in / sent away | Compassion +2 / -2, Isolation -1 / +1 |
| Killed somebody who came to talk, at our gate or theirs | Compassion -4 |
| A trade that won trust | Isolation -0.5 |
| Raid beaten without a loss | Security +1 |
| Remnant site: garrison driven out | Security +1, Autonomy +1 |
| Remnant site claimed / burned | Remnant +2, Extraction +1 / Remnant -2, Science -1 |
| Research finished | Science +0.5 |
| Wall section built by the crew | Infrastructure +0.15 |
| Quests, captives | as before |

A step of two points or more is talked about: one line to everybody, "Taking people in: (names)
like it. (name) doesn't", and 2 morale up or down for those who care. 1.5 % a day is forgotten.

**What it does.** The fit between a person and the camp runs from -1 to 1. Mood: +8 to -10.
At -0.5 it is a reason to leave ("I don't agree with what this camp does"). Asked to stay:
up to 15 points more or less. Of three people who could stand at the gate, the one the camp
suits best comes. The leader's `CampAlignmentScore` is the average.

**On the depot screen**: KNOWN FOR, the two strongest sides, how many like that, and who is
against it (a worry when it is more than a third).

Two months simulated over 6000 names: an ordinary colony that takes people in, trades and
beats raids has 67 % who like it and 8 % against. One that turns people away and shoots at the
gate: 24 % and 35 %. A camp that takes no side changes nobody's mood.

`QRCreedRules.h`, `QRCampCreed.cpp`, test `creed_rules.cpp`. No new save field: the vector was
in the save already.

## People at far wrecks, people who hear of the camp (9.15)

**At the wrecks.** Two wrecks in five that lie 350 m or more from the start have somebody at
them, five in one world at most. They are there when a player comes within 180 m, with half
their health, and the player is told at 35 m. They have a first name from the pool the game
already had, and the craft of the wreck (medbay: medic, armory: guard, galley: cook, avionics:
researcher, power and engine: engineer, else any). F talks to them like to everybody else, with
their trust and their one need. When they join they walk along; within 40 m of the middle of
the camp they stay, ask for a bed and a job, and the camp is told.

**Those who hear of it.** Three days after the last group a camp that does well may draw two
people who belong to no other camp. They wait at the gate like any newcomers.

| What draws them | Share |
|---|---|
| a burning fire, food for three days, a crew above 55 morale | 20 each |
| a cook, a guard | 15 each |
| water for two days | 10 |
| each raid of the last five days, three at most | -10 |

Above 50 it is 0.4 % a day for each point: 20 % with everything there. From 12 heads on it gets
less and at 24 it ends. A camp of eight where all is well for sixty days has 20 people at the end
(2000 runs). The depot screen has the line NEWCOMERS with what is missing.

**Several players.** 8 survivors at the start for one player, one less for each guest, five at
least. The village is built before the guests are in, so at the first sunrise those leave whom
nobody has talked to, who are in no quest and have no player within 60 m.

`QRFindRules.h`, `QRCampFinds.cpp`, `UQRNeighbourDirector::DrawnHere`, `QRCamp::Why::Word`,
test `find_rules.cpp`; saved: `CampLife.FoundAt`. The people themselves are saved like everybody.

## Small studies: a choice of three (9.16)

The Research Bench proposes three studies at a time: one for what the camp lacks now, one that
fits what is built and who works there, one of all the rest. Each card says which it is. They
stay until one is paid for, so there is time to collect what it costs, then three new ones
come. **Show three other studies** changes them once a day. A study that a leader or a task asked
for is always there. What is paid can be resumed; the search still finds the finished ones.
Colonists at the bench choose from the same three. Creative worlds keep the whole list.

Which reading speaks for which study is a table (`QRStudy::Fits`), in the words the leaders'
requests use: `SpoiledFood >= 1` for Food Preservation, `Raids:Any >= 1` for the guard's
studies, `Roster:Miner >= 1` for the stone.

Five studies more, 21 now, each with a number in the game:

| Study | A level | Levels | Costs |
|---|---|---|---|
| Load Balancing | +8 % goods a colonist carries at a time | 5 | 2 Fiber Bundle, 1 Binding Rope |
| Runner Orders | +5 % walking pace of colonists at work | 5 | 2 Scrap Metal, 1 Binding Rope |
| Field Dressing | +8 % meat from each animal | 5 | 2 Fiber Bundle, 2 Flux Pebble |
| Hide-Safe Cuts | +8 % hides from each animal | 5 | 1 Charcoal Chunk, 2 Clear Grit |
| Better Shortlists | a second change of the list a day | 1 | 2 Scrap Metal, 2 Flux Pebble |

Names, costs and what they change come from the design's catalogue, the size of a step is ours.
Its other families stay out for now: they change something the game does not have, or numbers of
the player.

`QRStudyRules.h`, `QRCampStudies.cpp`, `DT_MicroResearch.csv`, tests `study_rules.cpp`,
`micro_research.cpp`; saved: `ResearchData.StudyOffers`, `StudyWhy`, `StudyOthersLeft`.

**Medics** no longer walk through every actor of the world: they look at the crew and the
players, and treat nobody of another camp.

## Check in the editor

1. The crew list and the talk screen show one or two traits, a former trade and two opinions.
   The same people after a reload have the same ones.
2. Let somebody die: two of the crew are "Grieving" on the depot screen. Build a Memorial, press
   F by day: people walk there, stand for half a minute, the grief is gone.
3. Turn a group away at the gate, then take one in: KNOWN FOR changes, one line names who likes it.
4. Walk to a wreck beyond 350 m. After a few tries somebody stands beside it, on the ground and
   outside the hull. Talk, recruit, walk home: near the depot they stop following and stay.
5. Save before the way home and load: they are still there, once.
6. A camp with fire, food, water, cook and guard: within about ten days a stranger comes.
   The NEWCOMERS line has nothing under "Missing".
7. Two players, first night: seven survivors are left. Alone: eight.
8. Studies tab: three cards with a reason, "Show three other studies" works once, then says
   "Again tomorrow". Pay for one: it stays at the top as paid, three new ones come.
9. A guest sees the same three and can change them.
10. LD_RESEARCH_004 (Improved Wood Harvest) on the board: the study is on the list, "SOMEBODY ASKED FOR IT".

## Open

- People at wrecks stand; there is no sitting or lying pose. Nobody guards them, no radio call leads to them.
- Disputes between two people, and with them the state "Favoritism".
- The design's tiers of a study (5, 7, 10, 12, 15 %) are one step per study here.

## Decisions for the user

| Decided | The other way | Where |
|---|---|---|
| Traits and opinions come from the name, nothing is saved | roll them once and save them | `QRTraitRules.h`, `QRPeople.h` |
| Traits whose number the colony does not have use the nearest one it has | leave those traits out | `QRTrait::Rows` |
| The former trades ("vet", "baker") are ours | the book has none | `QRTraitRules.h`, table of trades |
| Knowing a second craft from before: pace 1/1.15 | 1/1.35, as any other craft | `QRTraitRules.h` |
| Effects and hours of the nine states of heads are ours; "Authority Gap" is the old "Inexperienced", "Favoritism" is left out | build disputes between two people first | `QRStrain::Rows` |
| Unanswered requests: 5 % pace each, 15 % at most, two days | no effect, as before | `QRStrainRules.h` |
| New build piece Memorial, a service of 35 s by day, +2 to +6 morale once for the same dead | a grave for each person | `QRCampPiece.cpp`, `QRStrainRules.h` |
| Eight axes, points for each deed, 1.5 % a day forgotten | change them by quests alone | `QRCreed` table of deeds |
| Opinions move mood by +8 to -10 and are a reason to leave from -0.5 on | mood alone | `QRCreedRules.h` |
| 40 % of the wrecks beyond 350 m, five people in a world | more, or none | `QRFind::Somebody`, `FarCm`, `AtMost` |
| Strangers one at a time, 10 % a day at best, none from 16 heads on (user, 2026-12-24; was twos, 20 %, 24) | off: set the .2f to 0 | `QRFind::PerDay`, `Full`, `Together` |
| Starters 8, 7, 6, 5 by number of players. The design scales them but the code had 3 to 0, used nowhere | 8 for everybody | `QRFind::Starters` |
| Surplus survivors leave at the first sunrise | ask the host for the number of players before the world is made | `UQRCampLife::PartWays` |
| Three studies that stay until one is paid, one change a day | three new ones every day | `QRStudy::OthersADay`, `UQRCampLife::StudyHours` |
| 5 more of the design's 40 study families; those that change nothing in the game, or numbers of the player, left out | add them when their numbers exist | `QRMicroResearchRules.h` |
| Load Balancing counts for colonists, not for players | also for players' packs | `QRHaulerComponent.cpp` |
| New lines of leaders: LD_MEDICAL_004, LD_MEDICAL_011, LD_CIVIC_010 | leave the three out | `qr_append_leader_directives.py` |

**Names**: no person, place or camp was named. People at wrecks take a first name from
`QRCamp::FirstNames`. The strangers' line mentions "a man with a sled" who has no name.
