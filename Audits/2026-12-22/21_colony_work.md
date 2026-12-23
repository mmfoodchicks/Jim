# 21 | The colony works (22 and 23 December 2026)

People who tire and make mistakes, jobs that do something, depots by kind and a wish
for what they hold, people who refuse and leave, heads of department who act by
themselves, and 96 of the design's 124 requests.
Nothing here has been built in Unreal or played yet.

## What the player notices

### Work

- **People get tired.** Every person has a strength line in their profile and on
  the crew list: "Tired / Strength 54 %". Tired hands work slower, down to about
  a third. At 90 of 100 they drop their work, go to bed in broad daylight and
  come back when they are down to 60.
- **Where they sleep matters.** A bunk always brings them back fit. A roof or a
  fire is nearly as good. On bare ground a miner wears down over two to five
  days, a cook hardly at all.
- **Things go wrong, and you can see it and put it right:**

| Mistake | Who | What to do |
|---|---|---|
| Spoiled batch: the craft starts over and takes one more unit | anybody at a bench | nothing, or stock more |
| Knocked tool: 12 % of its condition gone | miner, gatherer, builder | an engineer mends it in the stores |
| Trodden bed: 12 hours of growth lost | farmer | wait |
| Dropped load lies on the ground | hauler | pick it up |
| Cut or fall: 6 to 15 health | everybody | a medic |
| An hour of clearing up | researcher, medic | wait |

  It stands in that person's profile for two days ("Last mishap, Day 4, 14:20").
  Spoiled batches, trodden beds and wounds are also announced on the screen.
- **When it goes wrong.** A calm, skilled person in their own craft, by a fire,
  under a good head: less than one slip in twelve days. A tired, miserable
  stranger to the job, in the dark or in a storm: about every second day.
- **The cook cooks.** When fewer than two days of dishes lie in the stores, the
  cook picks a dish from what is there (first what is about to turn), makes up
  to three, carries them to a depot and starts again. Food that people know to
  be harmful even when cooked is left alone.
- **Cooked food feeds more.** People eat dishes first. A roast counts for two
  rations, a stew for three, raw food for one. A day fed mostly on dishes lifts
  everybody's morale by one.
- **The researcher moves the project forward.** The bench still gives its own
  point a second. A person adds 0.6 and more, depending on skill, rest, light and
  head. Reference parts in the stores are read without being asked. With no
  project chosen the crew list says so.
- **The engineer goes round:** damaged walls as before, and new: fires, forges and
  running generators that burn low, and worn tools and weapons in the stores
  (when the repair part lies beside them).
- **The hunter** is a new job, after Engineer in the list of jobs. Takes a bow, crossbow,
  gun or spear and its rounds from a depot in the morning. Is there a grazing or
  running animal within 140 m of the camp, you can watch the hunt: follow, shoot,
  cut up, carry home. Is there none, the hunter walks out of the camp and is back
  after three to five hours with meat, hide, bone and sinew, or with nothing,
  sometimes hurt. Rounds are used up, the weapon wears.
- **Medics have work, and use what is in the stores.** People no longer win back a full
  bar of health in one day by themselves. The medic picks the worst case, fetches what fits
  (bandage, suture kit, antibiotic, antitoxin, antiparasitic) and treats the
  person where they are. Without it they do it by hand: slower, half the good, and the crew list
  says what is missing. The ill are treated the same way.
- **Hunters and scouts take a dressing along** when the stores have one. It halves a wound on
  the way.
- **Guards change over on the ladder.** The night watch comes up a little before dusk, the day
  watch before dawn, and nobody goes down before the other one stands there.
- **Porters hang up food that would go off** when a drying rack stands in reach, and take
  down what is dry. A meal for everybody stays in the stores, and nobody hangs food in the rain.
- **Shots of guards and militia are heard** by animals and hunters as yours are.

### Depots by kind

- **F on a depot, "What this depot is for / Change".** Ten kinds: General Store,
  Log Yard, Fiber Rack, Stone Pile, Scrap Heap, Ore Bins, Pantry, Armory Locker,
  Medical Store, Research Store. The depot takes the name.
- **The crew carries each thing to the nearest store made for it,** else to a general one,
  else to any with room. What stands in the wrong store is carried over when a
  porter has nothing more pressing. Axes, picks and knives stay where the load goes.
- **The panel says how much is there and how much is wanted** ("9 in stores of this kind,
  19 wanted / Short"), and how many pieces belong elsewhere.
- **What is shortest comes first:** benches get what they lack in that order, gatherers and
  miners bring that first.
- **Food keeps twice as long in a Pantry.** The food crate and the cold store of
  report 20 count as pantries and are filled the same way.
- **"What we keep in stock"** on the same panel: pick timber, fiber, stone, scrap, ore, meat, hides
  or meals, then an amount from "Bring no more" to 200. Woodcutters, miners, hunters, cooks and
  porters work towards it. What nobody named goes as before.
- Benches and builders draw from every depot in reach, whatever its kind, as before.

### When morale collapses

| Morale | Trips: scouting, hunting, walking out with you | Work far from the stores, or outside in a storm |
|---|---|---|
| 80 and more | goes | goes |
| 50 to 79 | says no one day in ten; never under a head of their own | goes |
| 20 to 49 | no on three days in ten | no one day in ten |
| under 20 | no on nine days in ten | no on six days in ten |

- Under a head of their own department people refuse half as often. Pace and
  mistakes follow the same four bands.
- **Below 20 somebody packs.** Everybody reads who and why: "Mara is packing and will leave
  tomorrow night: 'there is no bed for me.'" The line stays on the HUD with what would
  help, and stands in the profile. They go at 21:00, at the earliest a full day later.
- **Three ways to keep them:** put the named thing right (food, a wound, rest, a bunk,
  peace in the offices), lift their morale to 25, or F, "Please stay with us". That is one try
  a day. It depends on trust and on how much is wrong, and buys three days.
- **Who leaves takes their clothes and one ration.** Tools and goods of the camp stay.
  Everybody else loses two points of morale. One at a time, so never two in a night, and the
  last person always stays.

### Heads of department act

- **A head at the desk who has no request out sends idle people to work that is short:**
  "Hauler lead: Mara stood idle and now works as Miner. We have 3 stone and want 16."
  Said once, to everybody. One move every two hours, for the whole camp.
- They move their own people and those without a head. Nobody is made guard, scout or
  hunter, that is your word. After half a day people go back to their own trade when it
  needs them.
- **A job you gave stays.** In the talk panel: "Keep this job / Let the heads decide".
  In older saves every job counts as given by you.
- **What a head's focus does now** for every craft: the cook takes what is about to turn or the
  biggest dishes, the researcher starts the next project or colony study the stores can pay for,
  the hunter goes for meat or for hides.
- **96 of the 124 requests of the design are offered.** They ask for things
  the game can check: a sled when porters are worn out, a store of its own for ore, tests for
  unknown food, a safe room with supplies, mended tools, sound walls after a raid; and since
  the 23rd ten logs between the storms with nobody hurt, trees out of the view of a watch
  post, two days without felling, a pen that hunters leave alone, a relay with its own
  depot and power, danger marked on the map, a herd watched without scaring it, five loads
  with you beside the crew. Ten
  reviews for experienced heads retire one of the leader's conditions.
- **A drill.** At a leader office: "Call a drill". Everybody but the watch runs to
  the safe room or rally point they would use in a raid. After it one line says how many got there,
  how long it took and who has nowhere to go. Every twelve hours at most.
- **What a mission pays goes to the player who handed it in,** brought the last piece, made the
  last study or stood at the place, not to the host. What finds no room in the pack lies at their feet.
- Two requests at a time for the whole camp. Hunger, wounds and illness may come as a third,
  and the head asks after nine hours at the desk instead of sixteen.

## Decisions

- **Healing.** The game gave every villager 1/12 health a second, a full bar in
  one day. Now 8 a day, 20 in a bunk. A medic does the same in about a minute.
  Nobody dies of a slip: a mistake or a hunt stops at 25 health and never bleeds.
- **No factor counts twice.** Leader, morale, craft, technique and trade level
  were already in the work rate (`QRDepartment.cpp`, `QRWorkRules.h`). New in it
  are only tiredness and the place. A worn pick slows gathering on top.
- **From the design:** output 1 - F/140 (never under 0.35), gain divided by
  1 + 0.15 x stamina, 12 and 8 an hour of sleep, 6 % fewer mistakes a skill
  level, 15 % and 50 % more next to and outside one's craft, the four morale bands,
  the odds of finding and hitting game, the kinds of depots, and
  shortage = wanted / there, held between 0.5 and 3.
- **A storm request** (`LD_WOODCUT_009`): "hurt" is an accident at work or on a hunt during acid rain,
  a dust storm or a vent eruption. The crew goes under a roof by itself, so the player's part is to have
  roofs. Scouts on the road do not count.
- **A ban on felling** is the wish "Timber: bring no more". It is a rule for the crew, not for
  the player.
- **Hanging food:** it waits until a third of its life is gone, for the cook may want it fresh.
  What would go off before it is dry stays down, and so does what lies in a cold store.
- **Ours as well:** the amounts to keep, the two shots of a clean kill, a load counts as escorted 60 m out
  with a player within 40 m, 20 seconds beside a calm herd, nine in ten for a good drill, trees
  within 20 m of a watch post.
- **Ours, because the design has no figure:** the hourly tiredness (its 0.035 a
  second would fill the bar in one game hour), how hard each job is, sleep on the
  ground (3 an hour), the base chance of a mistake (0.02 a real minute), the place
  factors, 230 kcal a ration, the refuel lines, the ranges and pauses of a hunt; how much
  of each kind is wanted (16 logs and one a head, 6 food and two a head, and so on), the
  pantry's half speed; every share and hour of refusing and leaving; when a hand counts
  as idle and how often a head moves one. They are in `QRWorkdayRules.h`, `QRHuntRules.h`,
  `QRDepotRules.h`, `QRMoraleRules.h`, `QRHeadRules.h` and marked "ours".
- **The kind of a depot steers deliveries only.** A rule for benches as well would
  have stopped crafts that work today. Goods leave a general store only when no
  bench loses its reach by it. A camp with one depot loses nothing: it takes everything.
- **Refusing goes by the day,** drawn from the name and the date. Nobody changes
  their mind every second, and a save needs no new field for it.
- **Heads of department do not refuse,** but they can leave. Their office is free then
  and the camp is unsettled.
- **Creative games** know no refusal, no leaving and no idle moves.
- **How a request is read** stands in the last column of
  `Audits/2026-12-21/leader_directives_coverage.md`, with the reason for each of the 57
  that stay out. An audit or a rehearsal is read as its result, for example a rack with
  two kits on it.
- **Stamina, perception and dexterity** are read from the name (3 to 8). The
  game does not roll them, so the same person always has the same and no save
  has to carry them.
- **Hunters belong to the scouts' head** ("Hunter / Scout Leader" in the
  Leadership Bible) and wear the scouts' clothes.
- **The bench stays with one point a second when nobody is there,** so research
  does not stop for a player without colonists.
- **A guest sees everything:** tiredness, mishaps and notice are part of the career record,
  which is sent to all players; so is the kind of a depot. Shots are sent to all as well.
  A guest gives a depot its kind and talks somebody round through the server.
- **Sleeping through the night** counts by the clock: work, evening and sleep
  each for their own hours.
- **Saves,** all inside version 16: fields at the end of `FQRColonistCareer`, the kind at the
  end of `FQRBuildableSaveData`. Older saves start rested, with general stores. Somebody
  out hunting when the game is saved is still out after loading; somebody on the way
  out for good is gone.

## How it is built

| File | What |
|---|---|
| `QRWorkdayRules.h`, `workday.cpp` | all numbers of a working day, tested without the engine |
| `QRHuntRules.h`, `hunt_rules.cpp` | weapons, odds, the trip nobody watches, tested |
| `QRDepotRules.h`, `depot_rules.cpp` | kinds, what belongs where, how much is wanted, tested with every item |
| `QRMoraleRules.h`, `morale_rules.cpp` | refusing, notice, staying, tested |
| `QRHeadRules.h`, `head_rules.cpp` | idle hands and need, tested |
| `QRDirectiveRules.h`, `directive_rules.cpp` | the words a request is written in, tested |
| `QRWorkShift.cpp` | tiredness, the place, healing, mistakes, the strength line |
| `QRWorkJobs.cpp`, `QRWorkHunting.cpp` | cook and researcher; hunter |
| `QRMorale.cpp`, `QRHeads.cpp` | refusing and leaving; what heads do between requests |
| `QRStockRules.h`, `stock_rules.cpp` | the goods and amounts one can ask for, tested |
| `QRMedicRules.h`, `medic_rules.cpp`, `QRWorkMedicine.cpp` | which medicine for what, the medic's round, the dressing |
| `QRMissionCamp.cpp` | what a request reads beyond the camp (hunters, pens, sites, camps, maps, woods) and the acts written down for it |
| `QRCampCount.cpp` | what a head can count in the camp, for both |
| `QRDepotActor`, `QRHaulerComponent.cpp` | the kind, `StoreFor`, sorting, the engineer's round |
| `QRLeaderDirectives.cpp` | reads every clause of a request |
| `QRDepartment.cpp` | who runs which bench, work rate, reasons for a stop |
| `QRCraftingBench` | `LabRate`: what the researcher adds |
| `QRGameMode.cpp` | rations counted and eaten by what a dish is worth |
| `qr_append_leader_directives.py` | the 89 later requests and the reasons for the other 28, for `DT_LeaderDirectiveBindings.csv` |

## Stand-ins for the art list (no art was made)

| Missing | Size | Today |
|---|---|---|
| Nine looks for a depot: Log Yard, Fiber Rack, Stone Pile, Scrap Heap, Ore Bins, Pantry, Armory Locker, Medical Store, Research Store | as the depot, about 2.4 m | `SM_ST_DEPOT` for all, told apart by the name only |
| Weapon in a villager's hand | as the player's weapons | nothing in the hands; the satchel shows that something is carried |
| Aim and draw pose for bow, crossbow and rifle | animation, about 1 s | the melee swing |
| Game carried home over the shoulder | about 0.8 x 0.4 x 0.3 m | the satchel |
| Hunter's clothes | full outfit | the scout's |
| Pack on the back of somebody who leaves | about 0.5 x 0.35 x 0.6 m | the satchel |
| Bow and crossbow release | sound, 0.3 s | silent (guns use the pack's shot) |
| Bell for a drill | sound, about 1 s | the raid alarm |
| Medic's bag and hands at work | 0.3 x 0.2 x 0.2 m, looping animation about 3 s | nothing in the hands, the standing pose |
| Cutting up a kill, stirring a pot, mending at a bench | looping animations | the ordinary standing pose at the post |

## Open

- 28 requests stay out, each with its reason in `Audits/2026-12-21/leader_directives_coverage.md`. What
  they lack: traps, a quarantine bed, rations that can be set, a seed vault, a memorial, mines
  with light and cave-ins, power that is switched off in an order, convoys, prisoners.
- What a request reads as is written beside each of the 96. Four read only half of what the
  sheet says: `MILITARY_009` (no scouts to mislead), `CIVIC_009` (trade, not a treaty),
  `RESEARCH_016` (no materials), `HUNTER_009` (night is not checked).
- A kill for a mission does not say yet who made it: the player nearest to the place is paid.
  The missions take the name already (`ReportSpeciesKilled(..., Killer)`, or an
  `FQRMissionDoer` around the damage); the animals and people do not pass it on.
- Dropped loads are picked up by the player only. Haulers do not collect from the
  ground, and nobody but the player pulls a sled.
- A spent person sits out the day in bed even when a raid is on; the alarm wakes
  them like everybody else, they are only slow.
- The cook uses recipes that are researched and nothing else.
- The hunter only uses the standard arrow, bolt or round of a weapon.
- Nobody cooks, studies or hunts near the camp during hours slept through; only
  trips, tiredness, healing and leaving go on.

## Play-test

Console helpers: `QRSetMorale 10`, `QRAdvanceTime 24`, `QRGiveItem <id> <count>`.

1. **Cook and hunter.** Three people, a depot with 6 raw meat, 6 tubers, 4 branches, a shortbow
   and 10 standard arrows, a Cookfire. Cook: "At the fire / ...", later "Bringing the meals to the
   stores". Hunter: with game near the camp follow and watch; meat, bow and arrows end in the
   depot. Without: gone after a minute, back in the afternoon. Save meanwhile and load.
2. **Researcher and engineer.** Choose a project: about 1.5 points a second. Leave a fire under four
   minutes of fuel with logs in the depot: "Bringing fuel". A worn pick and its repair
   part in the depot: "Mending the ...".
3. **Medic.** Shoot a villager a little. With bandages in a depot: the medic fetches one, walks to
   the person, the bandage is gone and health climbs. Without: slower, and the crew list
   asks for medicine. A hunter who sets out carries one dressing.
4. **Depots and wishes.** Two depots 20 m apart, logs and food mixed. Make one a Pantry, the
   other a Log Yard: they change places in a few minutes, tools stay. Then "What we keep in stock",
   Timber, 50: woodcutters go on to 50 and stop. "Bring no more": they leave the trees alone.
5. **Drying rack.** A rack and a porter, 8 raw meat in the depot (`QRAdvanceTime` until it is a third
   gone), other food beside it. "Hanging food up to dry"; when dry it lands in the pantry. In
   acid rain without a roof nobody hangs anything.
6. **Watch.** Two watch posts, four guards. Stand below at dusk and at dawn: no post is
   empty for a moment. Let a guard shoot at a raider: grazing animals near run.
7. **Heads.** Make somebody a head and wait until they are at the desk. Keep stone short. In the talk
   panel of an idle gatherer: "Let the heads decide". After one and a half working hours one
   line says who does what now. Give that person a job yourself: no head touches it again.
8. **Leaving and refusing.** `QRSetMorale 10`: one person gives notice; hunters and scouts say
   why they stay. "Please stay with us": yes or no, once a day. Let it be: at 21:00 the next
   day they walk out with one ration, and nobody else goes that night.
9. **Requests.** Two worn axes in the depot, a woodcutter's head at the desk: after about sixteen
   hours there "Edge Debt". Mend them: answered. After a storm: "Storm Schedule"; ten logs and the
   next storm with everybody under a roof answer it.
10. **Drill.** A safe room for four, five people. Office, "Call a drill": they run, the watch stays,
    the line names whoever has no place, all go back to work. Again at once: refused. With a
    raider in view it breaks off.
11. **Pay.** Two players, a mission that pays into the pack: the guest hands in the last piece
    and gets the pay. With a full pack it lies at the guest's feet.
12. **As a guest:** change a depot's kind and a wish, read the crew list and a profile, call a drill.
    Save, quit, load: kinds, wishes, notice, jobs and requests as before. Log lines
    start with `[QR Colony]`.

## For whoever builds on this

- **Time for one person:** `AQRNPCColonist::PassHours(Hours, Seconds, Morale,
  LeadPace)` runs for every recruited person about once a second, and once with
  many hours after a skip (`Seconds > 2`). Put daily things about a person there.
- **State:** `Career.Tiredness` (0 to 100), `Career.bSpent`, `Career.LastMishap`,
  `IsSpent()`, `IsBusy()` (really doing something), `bAtTask`, `IsHunting()`,
  `GaveNotice()`, `CurrentMood()`, `RefusesTrip()`, `RefusesRoughWork()`.
- **Telling people:** `NoteMishap(What, bTellCamp)` writes "Day 4, 14:20 ..."
  into the profile and, if wanted, on the screen; `UQRMissionDirector::TellAll` tells
  every player.
- **Somebody leaves for good:** `WalkAway()`. It brings a hunter home first and frees
  bunk and office.
- **A job by a player's word:** the talk panel sets `Career.bJobFixed`. Code that gives
  somebody a job uses `SetJob` and leaves people with `bJobFixed` alone.
- **Reasons for a stop:** set `WorkBlocker` and use `Guidance(Issue)`. A head of department
  picks a long one up by itself and turns it into "Restore service".
- **Where does it go:** `AQRDepotActor::StoreFor(Depots, Def, From)`; what belongs where is
  a list of name parts in `QRDepotRules.h`. A new item is sorted by that list and by its
  category; `depot_rules.cpp` prints how many it knows.
- **A new request:** a row in `qr_append_leader_directives.py`, then
  `qr_import_leader_directives.py --check`. A new thing to read: a name in
  `QRDirective::Measures` and its branch in `QRMissionMeasure::Read` or `ReadCamp`. A new act:
  also in `QRDirective::Events`, and `UQRMissionDirector::Note(this, "Name")` where it happens.
- **Who gets the pay:** `const FQRMissionDoer Credit(Player);` on the stack around whatever can
  finish a mission (`ReportProgress`, a codex entry, a kill).
- **What the player wants kept:** `QRCampCount::Wish(World, QRStock::Good::Timber)`, -1 = nothing asked.
- **Trade experience:** `CreditTask(Role, Product)` per piece of real work.
- **Head's focus:** `TeamFocus` 1 (new work, main product) and 2 (upkeep, second
  product) steer gatherers, miners, builders, engineers, cooks, researchers and hunters.
