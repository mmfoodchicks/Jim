# 28 — Remnant sites and endings

Four steps. Sections 1 to 5 are the first: **the sites become places.** Sections 6
to 11 are the second: **who holds a site**, and **the trail to the capital**.
Nothing here was built or played in Unreal. It passed the offline compile check
and the two rule tests.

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

- **Noise does not reach the sites yet.** One line in the animals' file is
  needed: in `AQRWildlifeAIController::ReportDisturbance`, after
  `UQRPredatorDirector::Heard(...)`, call
  `AQRRemnantSite::Heard(World, Source, Origin, Radius);`. Until then only hits
  on the site itself count as violence.
- Plants, rocks and ore can still be put down between the stones. The two
  streamers should skip what `AQRRemnantSite::Covers` answers yes to.
- The micro-research "Remnant Signal Suppression" works now (a site stirs a
  tenth slower per level), but it is still marked as not for sale in
  `QRMicroResearchRules.h`.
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
- Herds keep away from a site that is awake or lived in (needs one line from the
  main session, see below).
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
  is the parties here. Villagers cannot be posted at a relay yet.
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

- Lines handed over to other builders with this step, not in yet: noise that wakes a
  site (`QRWildlifeAIController.cpp`), herds that keep off (`QRFaunaStreamer.cpp`),
  villagers who would point straight at the capital (`QRMapDirector.cpp`, `Rumour`),
  plants and ore between the stones (`QRResourceStreamer.cpp`,
  `QRProceduralScatterActor.cpp`), the sign in the middle of the search area
  (`QRMapSheetView.cpp`), "Remnant Signal Suppression" for sale
  (`QRMicroResearchRules.h`).
- In the code backlog: 2.4 is covered by both steps together, 5.7 by half.
- Nobody of the camp can be posted at a relay. On the 64 km map a camp at the edge is
  too far away to defend one; that is meant to be a choice, but it is hard.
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

## 11. For the next builder: the last undertaking of Root Cause

- `UQRStoryDirector::HasFoundCapital()` and the story fact `F_Capital`: the first half
  is done. `Record.Trail` has the leads by kind (`QRObscura::EClue`).
- `AQRRemnantSite::TallyOf(World, ETally)`: what happened at all sites together, saved
  and never falling: studies while awake (**Understood**), overclocks (**Provoked**),
  words and stabilizers that calmed a site (**Quieted**), garrisons driven out, relays,
  burned hearts, papers. These are the three ways the design names for this ending.
- `AQRRemnantSite::All(World, Out)`, `GetHold()`, `GetWake()`, `WordsKnown(World)`,
  `BurnedElsewhere()`: the state of the sites now.
- `Stir`, `SetWakeState`, `SetHold`: wake, calm or end one. `Changed` tells everybody
  near it, and with a relay the whole colony.
- The three ways to the council are `MQ_024` to `MQ_026` in `QRStoryRules.h`
  (`FirstWay`, `LastWay`, `IsWay`); a fourth ending needs a value in `Ending`,
  `EQREndingPath` and a branch in `EndingBlock`, `EndingName`, `EndingPromise`,
  `EndingDecided`, `HoldHint` and `Report`.
- A new thing to do with F at a site: `EJob` and `SecondsFor` in the rules, offer it in
  `HoldOffer` or `OfferTo`, do it in `FinishHold` or `Finish`. Prompt, progress,
  breaking off and guests come with it. A new saved field: `FQRRemnantSaveData`,
  `Capture`, `Restore`.
- What the design leaves open and these texts keep open: who built the sites, why the
  capital holds them, what they are for. The pencil notes say only that the capital
  knows what wakes and what calms them.

Checked: the offline compile check for every file of this step and every file that
includes its headers (no errors), `remnant_rules`, `remnant_layout`,
`obscura_rules`, `story_rules`, `outpost_rules`, `test_progression`,
`test_item_stats`, `test_editor_scripts`.
