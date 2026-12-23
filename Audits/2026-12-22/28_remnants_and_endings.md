# 28 — Remnant sites and endings

Three steps so far. Sections 1 to 5: **the sites become places.** Sections 6 to 10:
**who holds a site**, and **the trail to the capital**. Sections 11 to 14: **the Root
Cause ending**, a last undertaking at the sites. Section 15 is a note for whoever
builds the next step. Nothing here was built or played in Unreal. It passed the
offline compile check and its rule tests.

## 1. What a player notices

- There are four sites a world, one of each kind: **The Still Choir**, **The
  Cinderjaw Engine**, The Slab Archive and The Coiled Chamber. Each is a place
  about 60 m across, laid out from the world's seed. In one world it is always
  the same; in the next it is not.
- From outside you see tall ribs or slabs, and before them a few low stones that
  carry a line of light even while the site sleeps. Inside 45 m its name comes
  up, with the state it is in, and it is noted in the journal.
- Three to five spots hold something, and the **heart** holds the best of it:

| Spot | What is in the way |
|---|---|
| High Shelf | a climb over blocks, about 6 m up |
| Cell | a small room with bad air (Choir), cold (Archive) or contamination (Chamber); 12 seconds of searching |
| Sealed Cell | a slab that wants a battery cell, or running power within 12 m |
| Glowing Pit | heat and radiation (Engine), radiation (Chamber) |
| Cache | opens only while the site is overclocked |
| Heart | opens when the site is awake; drawing it out needs the Remnant Interface Protocol |

- **It has a level from 0 to 100, and the level makes the state.** Coming deep
  (crouched counts less), noise, power near it, taking things, reading and
  damage raise it. Left alone it calms again.

| State | What changes |
|---|---|
| asleep | only the low outer stones glow; dangers are weak |
| warm | all seams glow, faster pulses, more danger |
| awake | the heart is open, vents blow (Engine), an eye above the middle looks for people and burns whoever stands in the open; studies give relics |
| overclocked | about a minute and a half: red light, everything open, the Cache too, dangers and eye at their worst |
| dead | dark and harmless, never comes back |

- A line tells everybody within 80 m when the state changes, and why ("It heard
  the noise."). With *Remnant Site Analysis* the prompt also shows how far it is
  stirred. With the *Interface Protocol* it stirs a quarter slower.
- **The eye** opens two seconds before it strikes. Anything solid is cover.
  300 damage while it is open blinds it for ten hours.
- **Heat** is new: it costs health and water. A Thermal Stabilizer in the pack
  takes three quarters of it away.
- **Studying** is done at the middle, eight seconds, once a day per site. A site
  that is awake gives the relics as before: Printhead, Core Capsule, Proof
  Token, then a token, a Data Core and a Voidfilament Strand each time.
- **Language fragments**: carry them to the middle and read them side by side.
  Three make it possible to *speak* to a site, which lowers its level by 30,
  every six hours. The fragments are not used up.
- Every spot gives its things once a world.

## 2. Decisions

- The rules are in `Public/QRRemnantRules.h`, the ground plans in
  `Private/QRRemnantLayout.h`. Both are free of the engine and have tests:
  `Tools/Tests/remnant_rules.cpp`, `Tools/Tests/remnant_layout.cpp`. Numbers the
  design documents do not give are ours, and the files say so.
- `AQRRemnantSite` is the only actor. `QRRemnantSite.cpp` is what it does,
  `QRRemnantSiteLook.cpp` how it is built and looks. Every machine puts up the
  same stones from the seed; the server only sends how high the ground is under
  each foot.
- Stones stand while a player is within 400 m and go beyond 500 m. Dangers, eye
  and lights run within 160 m. Farther out a site costs one look every two
  seconds.
- **Research no longer wakes the sites.** It did (each node set all four), and
  that would have run over the new states on every load. The two nodes have the
  uses named above instead.
- The old saved numbers stay. 1 "Stirring" and 4 "Subsiding" are both *warm*,
  3 "Hostile" is *overclocked*, 5 "Dead" is new.
- Saved in version 16: `FQRRemnantSaveData` per site (state, level, what was
  taken, which slab was fed, words, the eye, who holds it). Older saves: all
  sites asleep and whole.
- Reference parts are learned when they are handed over, as before, and nothing
  on a site uses one up.
- Several people can work at one site at the same time, each at another thing.
  A job breaks off when somebody walks away or takes a hard blow.
- Nothing shuts on anybody: a lid or slab stays up while a player is within
  4.5 m of what it covers.

### How long it takes

Standing in the middle until it wakes, seconds (crouched in brackets), from the
rules:

| Site | warm | awake | overclocked | falls asleep again after |
|---|---|---|---|---|
| Still Choir | 31 (78) | 68 (172) | 115 (287) | 4 min |
| Cinderjaw Engine | 25 (62) | 56 (140) | 90 (225) | 7 min |
| Slab Archive | 31 (78) | 68 (172) | 112 (281) | 5 min |
| Coiled Chamber | 14 (34) | 28 (69) | 47 (118) | 4 min |

Between the outer stones and the middle it is seven times slower. After an
overclock a site cannot run away again for 18 game hours. About one day in
eight a site is warm by itself.

### What lies there

| Site | Sure to be there | Often there |
|---|---|---|
| Still Choir | 3 language fragments, data core, Remnant module (heart) | data shard, intel, capacitors |
| Cinderjaw Engine | thermal stabilizer, heatsinks, capacitors, power core (heart) | black glass, language fragment, power cell |
| Slab Archive | intel, data shard, 3 data cores (2 in the heart), language fragment | circuit boards, language fragment |
| Coiled Chamber | voidfilament, data shard, power cell, Remnant module (heart) | language fragment, black glass, capacitors |

The Cache, open only in an overclock, adds a stabilizer, seals, tokens or cores.

## 3. Stand-ins (for the art list)

| What | Size | What stands in |
|---|---|---|
| Rib: a bowed Remnant rib with a seam of light | 7 to 12 m high, 1.5 to 2.3 m wide | 2 to 4 engine cubes, leaning further each time |
| Broken rib | about 4.5 m | the same, 2 cubes |
| Court slab | 0.7 x 5.4 x 6 to 8.4 m | one cube |
| Cover slab | 0.5 x 1.9 x 3.2 m | one cube |
| Climbing blocks and tower | blocks 1.76 m square, 0.8 m steps; tower 2.5 m square, 6.4 m high | cubes |
| Small room with doorway and ramp | inside 3.4 x 3 x 2.5 m, door 1.4 x 2.14 m | cubes |
| Door slab that rises | 0.28 x 1.48 x 2.2 m | one cube |
| Heart casket and its lid | 0.92 m square, 0.84 m high, lid 1.06 m square and 0.74 m high | cubes |
| Cache casket and lid | 1.1 x 2 x 0.78 m, lid 1.24 x 2.14 x 0.74 m | cubes |
| Glowing pit | 6.6 m across | three flat cubes and low blocks |
| Vent | 0.84 m square | two cubes and the Polar pack's `P_Steam` |
| Threshold stone with a lit line | 0.5 x 0.7 x 1 to 1.5 m | two cubes |
| The eye | 1.4 to 1.9 m across | engine sphere, dark or glowing |
| Mist in the cell and over the pit | room, 6.6 m | `P_Indoor_Myst_Blue`, `P_Indoor_Myst_Yellow`, `P_Steam` |
| Remnant Power Core, Thermal Stabilizer, Language Fragment | hand size | set in `QRItemCatalog.cpp` from the older relic meshes |

The stones wear the materials of the four `SM_REM_STR_*` meshes. Sounds are
`Free_Sounds_Pack` cues, lowered: pulse and eye `Magical_Interface_5-1`, change
of state `Magical_Interface_8-1`, overclock `Explosion_Medium_2-1`, lids
`Rock_Large_Debris_1-3`, vents `Fire_Whoosh_2-15`, strike `Sci-Fi_Gun_1-1`. Each
site wants a quiet drone of its own; there is none yet.

## 4. Open points

- The design documents name a country for each named site. Worldgen puts all
  four into the Remnant belt by distance only.
- `QRRemnantStructure.*` and `QRRemnantArtifact.*` are used by nothing and tell
  the old story (states from research). They can go.
- Guests: the stones of a site come from the seed, so a guest needs nothing but
  the actor. The one thing never tried is a guest standing on a lid that rises.

- Not built, not played: whether the stones look right in the light of the
  game, how loud the tones are, how hard the eye hits in practice, and whether
  the glowing seams glow (that depends on the imported `Glow*` materials).

Checked: the offline compile check for every file of this step (no errors in
them), `remnant_rules` and `remnant_layout` (40 worlds of each site: every spot
can be reached on foot, every jump is a plain jump, cover against the eye),
`story_rules`, `test_progression`, `test_item_stats`, `test_editor_scripts`.

## 5. Play-test

Console, in a survival world with cheats on:

1. `QRRemnantGo 1`. You stand before the Still Choir. *Expect:* within two
   seconds low stones with a line of light, tall ribs behind them, a slow deep
   tone, its name and state in a line, and a page in the journal.
2. Walk to the middle and wait. *Expect:* "stirs" after half a minute, "is
   awake" after a good minute, then the lid before the spire rises.
3. Wait for the eye above the middle to light up and step behind a slab.
   *Expect:* a flash, no harm behind cover, a burn in the open.
4. `QRUnlockTech TN_REMNANT_INTERFACE_T2`, then F at the open casket.
   *Expect:* a Remnant Module, and a site much closer to running away.
5. Climb the blocks to the High Shelf. *Expect:* every jump works; no gap to
   fall through.
6. Search the Cell without a mask, then with one. Then the Sealed Cell with a
   battery cell in the pack: F, eight seconds, the slab rises and stays up.
7. `QRRemnantWake 3`. *Expect:* red light, fast pulses, the Cache opens. Stand
   beside it when the time is up: it stays open until you walk away.
8. Read three language fragments at the middle, wake the site, crouch, F.
   *Expect:* you speak to it and it calms.
9. `QRRemnantGo 2`, the Engine. *Expect:* steam jets on every way to the middle,
   in turns; a glowing pit that costs health and water.
10. Save, quit, load. *Expect:* what was taken is gone, the slab you fed is up,
    the state is the one you left.
11. Walk 600 m away and back. *Expect:* no hitch, the same stones.
12. With a guest: both see the same stones, lids and state; each searches a
    different spot at the same time; both get the lines.
13. On a map with hills: no stone floats, every ramp can be walked.

## 6. Who holds a site

### What a player notices

- One of the four sites in every world has people on it from the start: the
  capital's flags and barricades at the way in, three to six guards who walk round
  the outside. By day one of them sits by a chest beside the middle. At night they
  all walk, and somebody who crouches is seen only from half as far. That is the
  time to get at the chest without a shot.
- The chest holds two Intel Fragments, bandages, rifle rounds, and a list that
  rings the other sites on your map.
- With the last guard down the site is **cleared**. Then there are three ways:
  search it and go; **claim** it; or **cut its heart out**.
- **Claim**: F at the thing in the middle with 6 scrap metal, a wire coil, a circuit
  board and 2 battery cells, once Remnant Site Analysis is known. A relay goes up
  beside the middle. It sends 12 Remnant research a day, puts one thing a day into
  a tray that holds three (what it is depends on the site: data shards, battery
  cells, Intel Fragments or capacitor banks), puts 600 m of ground on everybody's
  map, keeps the site calmer, and tells the whole colony when the site wakes.
- A **Remnant Power Core** set into the relay doubles what it gives, but keeps the
  site warm and draws people sooner. A **Thermal Stabilizer** means the site can
  never run away with itself. Both come out again: crouch and press F.
- Every five to nine days another camp wants the relay. It hears them coming, 12
  hours ahead or more: the further from your camp, the earlier (up to 48). Be
  there: they walk in from the side their camp lies on. If nobody of yours is within
  60 m for 45 seconds while they stand in the site, it is **reclaimed**, and the
  relay with what was in it is lost. They also give up after eight hours.
- A site they were driven out of is wanted back after three to five days, whether
  it was claimed or not. An overclock is seen for miles and brings people within one
  to two and a half days, also to a site nobody held.
- **Burning**: F at the middle with a Cutting Torch in hand, also while a garrison
  still lives. 60 Remnant research, then 90 seconds to get 26 m away. Everything
  near it is hurt, whoever it is. Nobody can use the site again, and each burned
  site keeps the others eight points nearer to waking.
- Every site somebody holds makes that camp's raids 15 % bigger. The people in a
  garrison are taken from their camp, so it is weaker at home and in the field. When
  it falls, its garrisons leave.
- Word gets round. Commonwealths, scientists and engineers like a garrison driven
  out and a relay; scavengers do not like the relay; scientists do not forgive a
  burned site. The capital minds all three.
- Herds keep away from a site that is awake or lived in.
- The map says who holds a site, on every sheet that has it. The journal has a page
  for each site somebody has been to: what it is, who holds it, what the relay
  gives, when they come, what is emptied and what is left. Guests have the same.

### Decisions

- Two layers: `EWake` (what the site does) and `EHold` (whose it is). All numbers in
  `QRRemnantRules.h`, tested by `remnant_rules.cpp`; what they do is in
  `QRRemnantHold.cpp`.
- Only camps nobody can talk to hold sites: seven times in ten the capital's people,
  otherwise raiders from within 5 km. The design says "mostly the main antagonist".
- `Camp_Concordat` is the capital's garrison camp. Its people are called "the
  Concordat", the place is Obscura (section 7).
- The relay needs no power line and no upkeep. The design asks for maintenance: that
  is the parties here. Villagers can be posted at a relay only in section 11.
- A garrison cannot be bargained with (MQ_019 names it as a fourth way). Papers,
  driving out and burning count for that chapter.
- Saved in `FQRRemnantSaveData` (still version 16): holder, guards, the clock, the
  party, relay parts, tray, chest, the cut heart, and a tally of what happened there.

## 7. The trail to Obscura

### What a player notices

- The first thing anybody learns about the capital makes a page in the journal,
  under Story: "Where is the capital?", and once somebody has read or heard the
  name "Where is Obscura?". It lists every lead in one plain sentence each, and what
  else would help, with counts.
- Eight kinds of lead, 19 in all: Intel Fragments (4), Data Cores (2), Language
  Fragments read at a site (2), sites studied (3), a garrison's papers (2), a relay of
  your own (1), camps that trust you (2), posts of the capital seen (3). No kind is
  enough alone. A lead never goes away again: fragments may be sold or used up.
- The third lead draws a **search area** on everybody's map: a dashed ring, on the 8
  km map 3.7 km across. Each further lead makes it smaller, ten rings down to 700 m
  across with twelve leads. The capital always lies inside and never in the middle,
  and the middle does not move in a straight line, so the spot stays unknown.
- From the first ring on the capital knows that somebody asks: one more guard at each
  of its posts.
- Whoever comes within 300 m of the capital with three leads has **found Obscura**:
  everybody is told, it is on every map by name, camp morale rises, the capital grows
  angrier. Without leads the game only says that raids come from here; the leads then
  name it later. A scout who has it on the sheet counts as well.
- After that the page ends with the open question what they want with the old sites.
  Nothing in it says who built them.
- The colony's record at the end names the day Obscura was found, the relays that run
  and the sites that were burned.

### Decisions

- Rules and all words: `QRObscuraRules.h` (test: `obscura_rules.cpp`, which walks the
  rings of 400 worlds in four sizes). Game side: `QRObscuraTrail.cpp`, part of
  `UQRStoryDirector`. Saved in the story record.
- There is no way to capture a leader, so the garrison's papers stand for the
  design's "LeaderCaptureClue".
- MQ_021 "Capital Breadcrumbs" counts these leads now and its end is the ring. MQ_018
  also asks for a look at a site somebody holds, MQ_019 for dealing with a garrison.
  Both lines are left out of worlds without one.
- The capital stands in the exact middle of every world (`UQRWorldGenSubsystem`).
  Whoever knows that needs no trail. Worldgen would have to move it.

## 8. Stand-ins of this part

| What is needed | Size | Stands in today |
|---|---|---|
| Relay: a box on legs with a tray | 105 cm long | `DeepWaterStation/Meshes/SM_Container02` |
| Relay: a screen beside it | 120 cm high | `DeepWaterStation/Meshes/SM_Terminal01` |
| Relay: a mast | 430 cm high | `ModularSciFiStation/.../Radar/SM_antenna_01` |
| Remnant Power Core in the relay | 44 cm | `Meshes/Remnant/SM_REM_ART_PowerCell` |
| Thermal Stabilizer in the relay | 38 cm | `Meshes/Handheld/SM_TEC_REMNANT_MODULE` |
| Something waiting in the tray | 26 cm | `Meshes/Remnant/SM_REM_ART_DataShard` |
| Garrison's paper chest | 78 cm | `Construction_VOL1/Meshes/SM_Crate_01a` |
| Garrison's flags and barricades at the way in | 320 / 220 cm | `Meshes/Vanguard/SM_VAN_PRP_Banner`, `SM_VAN_PRP_Barricade` |
| A burned-out site (split slabs, scorched ground) | whole site | the same stones, dark |
| Sounds: relay hum, a report coming in, the heart being cut | - | none; the end uses `Explosion_Medium_2-1` |

## 9. Open points of this part

- People of the camp can be posted at a relay only for the last undertaking (section
  11). Before that, on the 64 km map, a camp at the edge is too far away to defend one;
  that is meant to be a choice, but it is hard.
- The story is off in creative mode, and so is the trail. The sites and who holds
  them work in both.
- Not built, not played: whether three to six guards are the right fight, whether the
  round leaves gaps wide enough to slip through at night, and how the party walks
  over steep ground.

## 10. Play-test of this part

Survival world (creative has no story). Cheats: `QRRemnantGo 1`-`4`,
`QRRemnantHold 0`-`5` (nobody, garrison, cleared, relay, taken back, burned),
`QRRemnantParty`, `QRRemnantWake 0`-`4`, `QRObscura 0`-`12`.

1. `QRRemnantGo 3`, then `4`: one of the two has flags at the way in. Its guards
   walk round it. The greeting and the map name who holds it.
2. At night, crouched, wait for a gap, go to the chest beside the middle, hold F.
   The other sites are ringed on the map. The journal has the line about the papers.
3. Shoot the guards. "Driven out", morale, a line about what other camps think.
4. Set up a relay with the parts in the pack. Look at its light; wait a day; empty
   the tray. Fit a power core, crouch, take it out again.
5. `QRRemnantParty`: they come from one side, 200 m out. Stay: they lose. Do it
   again and go 100 m away: after 45 seconds the site is theirs, the relay is gone.
6. Cutting Torch in hand, F at the middle, run. At 26 m nothing happens to you.
   Afterwards the site is dark, dead, and burned on the map.
7. Save in the middle of 4, 5 and 6 and load: the relay, its tray, the party and the
   ninety seconds are all still there.
8. `QRObscura 3`: a ring on the map and a page under Story. `QRObscura 6`, `12`: it
   shrinks and always holds the capital (`QRRemnantGo` sites lie near it).
9. Walk to the capital with three leads: found. The ring is gone, the name is there.
10. As a guest: take the papers, set up a relay, burn a site, read both journal pages.

## 11. The Root Cause ending: All at Once

One game hour is 50 real seconds.

### What a player notices

- **A fourth way to the council, "Root Cause".** It opens when Obscura is found, one
  way in which the sites answer is known well enough, and a relay of yours runs at a
  site. The council then has a fourth card beside settling, rescue and the escape.
- **The choice does not end the story. It starts the last undertaking, All at Once.**
  One site alone only wakes or sleeps. The colony takes hold of up to three at once
  and keeps them in one state until the rest of the moon follows. A page in the
  journal (K, Story) has everything: the three ways, each site with who keeps it,
  and buttons to send people and call them home. The tracker says what is next.

| | Understand it | Provoke it | Quiet it |
|---|---|---|---|
| must be known | 4 studies of sites that were awake | 3 sites that ran away with themselves | 4 sites calmed with words or a stabilizer |
| in each relay | 1 Data Core | 2 Capacitor Banks | 2 Heatsink Blocks |
| the sites are held | awake | overclocked | asleep |
| for | 5 hours (4 min) | 3 hours (2.5 min) | 6 hours (5 min) |
| storm | magnetic storm | the vents break open | ice fog |
| people who suit it | researchers, engineers | engineers, miners, guards | medics, researchers |
| when it pushes back, F | read along | feed it a battery cell | talk it down |
| noise | loosens a little | helps | loosens a lot |
| people get hurt | seldom | often | hardly ever |
| afterwards | the eyes stay shut for your people, sites stir half as fast, relays send twice as much, 400 research | sites never sleep again, relays send half as much again, the garrisons leave, 120 research | nothing wakes the sites and what was shut in them stands open, nobody comes for them, the relays have nothing left to hear, the garrisons leave, 80 research |
| others think | scientists much better, the capital a little worse | the capital and most camps worse, scavengers better | the settlers much better, the capital calmer, scientists much worse |

**Getting ready**

- Three sites are needed, or as many as still answer. Somebody has to be able to stand
  at each, so a player alone needs one, and a camp of two people is enough for three.
- Each site needs your relay and the part for the way you chose: F at the relay. The
  way can be changed until it begins; a part that is replaced comes back into the pack.
- **People at the relays.** "Send somebody to keep it" picks whoever suits the work and
  can be spared. That person walks out of the camp and is missing from its work: 225 m
  an hour, up to three at one site. Tired, hurt and angry people do not go, and nobody
  goes in a storm or with raiders about. The page says how long they would hold the
  site by themselves. Go there and they stand beside the relay.
- From the first part in a relay on, camps raid twice as often. They can tell that
  something is going on.

**The hours that count**

- Stand in the middle of a ready site and hold F ten seconds. All ready sites are taken
  at once, each held 60 %. They can be anywhere: you are at one, your people at others.
- A site loses its hold by itself, more with every hour, in the storm and for every
  site a garrison still has. People and players beside it win it back. At 0 % it gets
  away; an hour later whoever is still there takes hold of it again.
- About once a minute the site you stand at **pushes back**: a tone, a flash, 25 seconds.
  F in the middle for five seconds answers it. Not answered, it costs 18 to 26 %.
- The storm breaks half an hour after the beginning. **Others come**: one party for the
  site you are at, and a second for one your people keep alone, if the capital still has
  posts or anybody still has a garrison at a site. With you there it is a real fight,
  and your people shoot back. Without you they hold the door as long as they can, then
  they give the site up and come home, some of them hurt. Nobody dies out of your sight.
- The hours need not be in one piece. There are twelve, and the page counts.

**When it goes wrong** (the twelve hours are over, or for an hour and a half too few
sites are left): the parts are burned out, morale falls by 8, the sites rest for a day
and a half. Relays and people stay. Each try makes the next one easier.

**When it is done**: the night until the next dawn is the last chapter, as with the
other endings. The record gets one of three closing pages and says how many tries it
took. The game goes on, with the changes in the table for good.

### Decisions

- The rules are in `Public/QRRootCauseRules.h`, tested by
  `Tools/Tests/root_cause_rules.cpp`. The design names the ending, the three ways and
  what the last hours are made of. Every number is ours.
- `Private/QRRootCause.cpp` is the undertaking itself (part of `UQRStoryDirector`, host
  only). `Private/QRRemnantRoot.cpp` is the site's side of it (part of
  `AQRRemnantSite`). Orders from the journal go through `Server_CommitCourse`, the F
  prompts through the site's own jobs, so guests do all of it. What everybody reads is
  `FQRStoryBoard::Root`.
- Two new chapters, `MQ_ROOT` and `MQ_ROOT_HOLD`. They are not in the mission sheet and
  not in `DT_MissionsMainQuestline.csv`. A world without a capital or without a living
  site does not show the first; the second shows only after the choice.
- **Older saves**: a story that is past the council, or over, stays where it is. The
  story test runs 4000 random colonies through all four courses and looks for one that
  jumps or sticks. If every site is burned after the choice, the chapter is left out,
  the page in the record says so, and the story ends with the next dawn.
- **How hard it is** (from the test): a player at one site who answers what comes, and
  two people at each of the other two, get it done, also with the parties. Nobody sent,
  or nobody answering, fails. While you read the sites, one that nobody keeps lasts 1.6
  hours, with one ordinary person 3.2, with two 7.8; with a party at the door 2.2, 2.9
  and, with three, 4 hours. Of 3000 random attempts 2370 worked.
- While it runs, the middle of a held site is only for answering it, and its level does
  not move by itself. The eye still opens over a site that is held awake or overclocked,
  so there is something to hide from while you wait for the next push.
- **What stays open.** The closing pages say what people saw: a count that all sites
  keep and that is older than the first ship, something in the ground that takes up the
  beat, a static that was not just static. They do not say who built the sites, what
  for, or whether something answered.
- Saved in `FQRStorySaveData::Root` and `FQRRemnantSaveData::RootPart`, version 16. The
  ending is `EQREndingPath::RootCause`, added at the end.

## 12. Stand-ins of this part

| What is needed | Size | Stands in today |
|---|---|---|
| Two Capacitor Banks fitted into the relay | 36 cm | `Meshes/Handheld/SM_TEC_DATA_CORE` |
| Two Heatsink Blocks fitted into the relay | 36 cm | the same |
| A site that is held: something between the relay and the middle that shows how firmly | whole site | only the look of its state (dark, lit, blazing) and the number in the prompt |
| A site after it was quieted for good | whole site | the same stones, dark and open |
| Sounds: a push, the answer, the beginning, the end of all sites at once | 1 to 6 s | the push uses `Magical_Interface_8-1`; the others have only the sound of a changed state |
| Somebody working at a relay | animation | they stand there |

## 13. Open points of this part

- Not built, not played. To watch: whether the keepers stand well on steep ground,
  whether a party walks straight up to them, how hard the eye is on somebody who
  answers pushes at an overclocked site.
- On the 64 km map a site can be hours away on foot (225 m an hour, never more than 30
  hours). Whoever is sent is away for that long, both ways.
- The keepers eat from the camp's depots as before, wherever they are.
- Whoever is sent has something to shoot with: no kit leaves the weapon rack for it and
  no rounds are counted. No gun is to be seen in their hands.
- The last day of the design has a raid on the camp at the same time. Here raids come
  twice as often while it is prepared and while it runs; none is forced.

## 14. Play-test of this part

Survival world. `QRRootCause 1`, `2` or `3` (understand, provoke, quiet) finishes the
story up to the council, chooses the way and puts relays and parts into the three
nearest sites. Given again while it runs, only a few minutes are left.

1. `QRRootCause 1`, then K, Story, All at Once: three ways, the chosen one marked, the
   sites with "Ready", the buttons.
2. "Send somebody to keep it" for two sites. Somebody walks out of the camp; the page
   says on the way and for how long; the settlement page shows them as away.
3. Follow one there (`QRRemnantGo 1`-`4`): that person stands beside the relay, not in a
   stone. Go 400 m away and come back.
4. In the middle of a site hold F. "It has begun". The page counts held sites and hours
   by itself, without jumping back to its top.
5. Wait for the tone, hold F five seconds. Let the next one pass: the hold drops.
6. The storm comes, then a party. Shoot; your people shoot too. Go away during the
   second one: a line says whether they gave the site up.
7. Save in the middle and load: the same hours, holds, people and storm.
8. Let it fail (send nobody, walk away): what was lost, a day and a half of rest, then
   it can begin again with new parts.
9. `QRRootCause 1` twice: it ends, the storm with it. Sleep to dawn: the closing page in
   the record. The eyes stay shut, the relay says 24 a day.
10. The same with `2` (the sites blaze and never sleep) and `3` (all dark and open, the
    relay has nothing to listen to, nobody comes).
11. As a guest: choose the way, send people, fit a part, begin, answer a push.
12. An older save whose story is over: nothing new begins. One that stands before the
    council: "Root Cause" is a fourth way, and nothing is finished by itself.

## 15. For the next builder: splinter groups and the Collapse ending

- An ending needs a value at the end of `EQREndingPath` and of `Ending`
  (`QRStoryRules.h`), and a branch in `EndingBlock`, `EndingName`, `EndingPromise`,
  `EndingDecided`, `HoldHint` and `Report`. Collapse is not a course of the council: it
  must not get a card, and it must be possible at any time without the story sticking.
  `story_rules.cpp` has the random colonies to try that on.
- People who go out of the world and come back: `AQRNPCColonist::SetOut` (walks off in
  sight), `HasLeftCamp`, `SetAway`. `TendCrew` in `QRRootCause.cpp` shows the whole way
  there and back, also with a player beside them and after a load.
- `UQRStoryDirector::RootPending()`: the undertaking is open. A group that splits off in
  that time takes keepers with it; `TendCrew` drops whoever is no longer one of ours.
- `AQRRemnantSite::SetHold`, `SendParty`, `Vacate`: a group that takes a site, comes for
  one or leaves one. `AQRRemnantSite::TallyOf` is what happened at all sites together.

Checked: the offline compile check for all 27 files that use the headers of this step
(no errors), `root_cause_rules`, `story_rules`, `remnant_rules`, `remnant_layout`,
`obscura_rules`, `test_progression`, `test_item_stats`, `test_editor_scripts`.
