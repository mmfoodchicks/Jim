# 25 Living wilds (backlog 3.5 to 3.9)

Written in parts; each part is its own commit.

## A. Elite kinds (3.7)

Six animals and a plant have an elite kind. They live only deep in the map
(bible `B_depth`: 0 is the rim, 1 the middle). Where a kind begins, one group in
eight of its parent is elite; in the middle nearly one in three. The rolls have
their own dice, so every ordinary valley keeps the animals it had.

A territory's elite is a one-off. Kill or tame it and the ordinary herd has the
place back for good (`FCellMemory::Taken`, saved in `FQRFaunaCellSave`).

| Kind | From depth | What it does |
|---|---|---|
| Pillarback Titan | 0.75 | Takes no notice of you beyond 14 m. Closer, or hurt, it turns on you: 1415 health, a stamp that reaches 9.5 m, slower than your sprint |
| Suture Wisp Prime | 0.70 | Throws its filaments 9.5 m every 8 s, a hide that stops 14 %, sees you from farther off at night |
| Gale Pack (Vane Rippers) | 0.65 | Six to twelve that come from both sides and never from the front |
| Sapper (Trench Diggers) | 0.80 | Two or three; two thirds more damage to walls |
| Stormline (Ridge Courser) | 0.75 | Can be tamed (7 days). Runs 11.5 m/s in 15 s bursts, carries 140 kg, panics sooner |
| Bastion (Vaultback Dray) | 0.80 | Can be tamed (13 days). Carries 420 kg |
| Mawcap Bloom Prime (plant) | 0.70 | Stands in spore fog that never settles; hurts beds within 40 m |

Each may drop a Proof Token (14 % an encounter, shared by a pack). Killing one
also counts as one of its parent's kind for missions.

Numbers: the elite keeps the bible's ratio to its parent, because this game's
parents already differ from the bible's figures. What the bible does not give
(fight distances, the shares above, Stormline's tame days) is marked "ours" in
`QREliteRules.h` and `QRWildlife_Elites.cpp`.

### Found on the way: four things that were only comments

- The **Suture Wisp's bind** did 35 damage on every sighting and held nobody. It
  now throws filaments round your legs: a third of your pace, no sprint, no jump
  for 4 s, or until it dies (`AQRCharacter::Ensnare`). It holds animals too.
- The **Vane Rippers' flank bonus** was never read. Two in three now run round to
  a side before they close, and a bite from beside or behind does half as much
  again.
- The **Pillarback** stamped at everyone it saw with one number. Now it stamps
  only at a hunter or at whoever hurt it, less with distance, not through walls,
  and it drops the minerals from its back.
- The **Mawcap** never released a spore. Cut it, or walk close to it upright, and
  it coughs a cloud for 12 s. A respirator and a suit help; so does crouching past.

### Test

`Tools/Tests/elite_rules.cpp`, `fauna_cells.cpp`. In play: console
`QRSpawnAnimal PRD_VANE_RIPPERS_GALEPACK 8` puts any animal 20 m in front of you
(a wrong name lists them all).

1. `QRSpawnAnimal ANI_PILLARBACK_TITAN`: stands, says its line, turns when you go
   within 14 m, does not run.
2. `QRSpawnAnimal PRD_SUTURE_WISP`: within 7 m your legs are held and the message
   shows; kill it while held and you are free at once. The same as a guest.
3. `QRSpawnAnimal PRD_VANE_RIPPERS_GALEPACK 8`: they split left and right.
4. The colours show on the skinned bodies (they need `M_QR_PBR`'s `Tint`).
5. A Mawcap in a wet basin: walk up to it, then crouch past another.

## B. Hunters and the camp (3.5)

Encyclopedia 4.4: attacks by animals follow the local predator pressure, not the
raid scheduler. The pressure is one number from 0 to 100, kept by
`UQRPredatorDirector` with the rules in `Wildlife/QRPressureRules.h`.

**What raises it**, within 80 m of the camp's middle: shots (remembered for some
hours), running generators, benches at work; open fires and lamps at night; bodies
and loose raw meat; raw meat in open stores; food in the stores; tame animals. It
fades by itself, to a third in 30 hours. A camp of two people settles near 18, five
who eat well near 50, a yard with animals, machines and butchering above 90.

**What you notice.** From 30: a line in the morning, "Tracks round the camp this
morning, Silt Hounds by the look of them. What draws them is the raw meat in the
stores and the noise." From 50: a call at night. Nobody comes before the first
morning with tracks.

**Who comes.** The book's thresholds: Silt Hounds, Drift Stalkers, Vane Rippers and
Suture Wisps 55, Trench Diggers 75; ours: Hookjaw 35, Ironstag 65. Only packs that
really live around the camp come (1.2 to 3.2 km, further at high pressure); one that
does not dare is not rolled. Its animals leave their ground, step out of the dark
120 to 190 m away where nobody can see them, and go home the same way. Shoot one and
its territory is one short, as anywhere. With no hunters near, a stray Hookjaw may
pass through at ten more points.

**What they want.** Hounds and Hookjaws meat, then stores; Rippers, Wisps, Drift
Stalkers and Ironstags the tame animals; Trench Diggers the stores. One animal takes
1 to 6 kg, a pack about 10 kg in all. They hunt a tame animal the way they hunt a
wild one, and leave once it is dead. Half of them down or running and all turn back.
At most four minutes.

**What helps.**

- Lamps (16 m) and open fires (7 m): they do not go in, and every lamp makes a visit
  less likely.
- Doors and walls that close: ten seconds without headway and they try something else.
- The Sealed Food Crate and the Cold Store let no smell out and nothing in.
- Meat put down 80 to 220 m outside the camp draws nobody, but a pack on its way in
  takes it first and goes home (the book's decoy pits).
- Butchering and cooking away from the camp, fewer shots, bodies cleared.
- A visit driven off gives 44 quiet hours, one that was fed only 20.

**While you sleep or are away** it goes by the numbers: guards, lamps, a dog and a
roof over the goal each lower their chance. They can take food; a tame animal is hurt
down to 40 % at worst, never killed. The news waits for the first person back.

Saved (v16, `FQRPredatorSaveData`): pressure, noise, quiet hours, news. A visit under
way is not; its pack is home after a load.

**Later, when the colony and defence work is in:** guards who shoot at hunters and
people who take shelter; Trench Diggers that batter the wall in their way; a line in
the settlement screen (`Describe()` already words it); no visit during a raid; the
sanitation pit (part C) lowers the pressure through `Camp::Clean`.

### Test

`Tools/Tests/pressure_rules.cpp`, `test_predators.py`. In play:

1. Console `QRPredators`: shows the pressure and every driver. `QRPredators 60` sets it.
2. Put raw meat in a depot, stand in the camp, `QRPredatorVisit`: "Something moves in
   the dark beyond the camp", they walk in, eat for five seconds at the store, and a
   line says what is gone.
3. The same with two running floodlights beside the depot: they turn away from the
   light and leave with nothing.
4. The same with the depot behind closed doors.
5. The same with raw meat dropped 130 m outside on their side: they stop there.
6. A tame Courser beside the depot: Rippers or Wisps go for it.
7. Shoot half of them: the rest leave.
8. `QRPredators 90`, sleep a night: the morning line says what happened.
9. A guest near the camp gets the same lines.

## C. Livestock and mount gear (3.6, 6.6)

Encyclopedia 18486–18725 (husbandry). Rules: `Wildlife/QRPenRules.h`; the pieces:
`AQRPenPiece`; who lives where and the hours that pass for them: `UQRPenDirector`;
one animal's life, name, sickness and young: `QRMountPen.cpp`; lead, packs, gear and
whistle: `QRMountLead.cpp`; the farmers: `QRWorkFarming.cpp`.

**The way in.** Research Husbandry (`TN_HUSBANDRY_T1`), build a corral (12 x 12 m,
16 places), a feed trough and a waterer within 8 m of it, fill the trough and leave
the gate open. At first and last light a wild Drifter, Herdling, Courser, Tetherback
or Dray from up to 250 m away walks in, eats for an hour and goes again. Shut the gate
behind it and it is yours to win over. It runs from people who stand within 12 m,
unless they crouch and keep still. A chute gate beside the pen keeps it calmer. A
hobble kit takes a young one, or a grown one hurt below 40 %, on a rope instead.

**What they need.** Fodder (six kinds; a trough holds 40 meals), water (120 L; dew by
itself, a pool within 60 m fills it), a clean floor, calm. Trust grows by the book's
formula: pen, feed, water, the farmer's skill, the leader and their mood. Two hours
above 85 stress and one breaks out through the gate. Dirt and crowding make them
sick; a sanitation pit within 60 m and a farmer with a fork help, three medicines cure.
A quarantine pen (5 places) watches a fresh catch for 36 hours and keeps an illness in.

**What they give.** Milk, drifter eggs (new: porridge with eggs), young ones that grow
up, riding and carrying.

**Farmers** shut gates, mend them, treat, water, feed, milk, collect and muck out. They
take people's food for the trough only while there is more than three days of it.

**Gear** (Camp Workbench): pack frame (Courser 60 kg, Dray 160 kg), reins, calm band,
hobble kit; with `TN_HUSBANDRY_T2` saddle, harness, hoof pads. The Beast Respirator and
the Heavy Barding, which nothing could wear, now work: no harm in the hazard belt, dust
and vent gas; 40 % less damage.

**Whistle, key H.** The nearest free tame animal within 80 m comes, your own first.

**Hunters** ram a shut corral or quarantine gate and break it at the second try; a
stable holds. Hands off penned animals: hunter colonists, wild hunger, the old free feeding.

**Settlement screen** (F on a depot): "Animals" lists every pen with fodder, water,
dirt and gate, and every animal with what it needs, its trust, training and gear;
"Hunters" says how bold they are and why. Guests see the same.

Saved (v16): `FQRPenSaveData` per piece, 13 fields in `FQRMountSaveData`.

Ours, not the book's: seven build costs, two research nodes, all stress and dirt
numbers marked "ours" in the rules file.

**Left:** names you can change; a colonist who leads or
rides an animal; the leader's requests "Sick Pen" and "Predator-Proof Pens" and the
side quests about pens (they can read `UQRPenDirector` now).

**Review fixes (23 December).**

- Darkness alone no longer drives a fed, healthy animal over the edge: it stops at 70 of
  100. Before, whatever you caught at dusk without a lamp broke out around midnight.
- An animal at your trough stays there when its herd moves on, and a caught one stands
  and rests again (it kept walking on the spot with the herd's order in its head).
- A whistled animal that can't get to you stops after ten seconds and says so, and can be
  called again. Before, it walked against the wall for good.

### Test

`Tools/Tests/pen_rules.cpp`. In play:

1. Research both nodes (`QRUnlockTech` or creative), place each piece. A corral wants
   level ground and no trees in the fence; a trough may stand inside or beside it.
2. Put tubers or fibre in the trough (F), open the gate, spawn a wild Courser 100 m off
   (`QRSpawnAnimal RidgeCourser`), wait for dusk. It should walk through the gate and
   stand at the trough; a line says so. Shut the gate from outside.
3. Look for: animals walking through fences, or stuck in the gateway; the Dray (2.5 m
   wide) must fit through the corral gate.
4. Crouch + F on the caught one with fodder in hand: it eats. `QRAdvanceTime 24` a few
   times: trust grows, it becomes tame and gets a name.
5. F with a rope animal: it follows; F again lets go. F with the saddle in hand puts it
   on, crouch + F with an empty hand takes it off.
6. Pack frame on, crouch + F: load and unload. Kill it: the load lies on the ground.
7. Whistle with H from 50 m. From the other side of a fence it should not come.
8. A farmer with an empty trough and fodder in the depot: they carry it over.
9. `QRPredators 90`, `QRPredatorVisit` with a shut corral: a warning, then a broken gate.
10. Save, load: animals in their pens, gate as it was, gear on, fodder in the trough.
11. A guest: prompts, gear, whistle, list on the settlement screen.

## D. Herds on their round (3.8, first half)

Encyclopedia 17043–17045 (migration). Rules: `Wildlife/QRHerdRules.h`, free of the
engine; the herds in the world: `QRFaunaHerds.cpp` (part of `AQRFaunaStreamer`).

**What a player notices.**

- Shardback Grazers, Silt Striders, Pillarback Haulers, Basin Treaders and Ridge
  Coursers no longer stand in one place for ever. Each herd has a round of four
  pastures 450 to 650 m apart, stays two to seven days at each and then walks on,
  together, by day and by night.
- Get near one and a line tells you how long it will stay ("By the look of the ground
  they will move on in two days"). A walking herd says where it is heading. Meet one
  again at another pasture and you know it: "You know this herd: the Shardback Grazers
  from 650 m south-west."
- They go down to the water at first and last light and stand under cover at night.
- Hunters trail them, about six hours behind. Follow a herd and you meet its hunters.
- Bad weather that spoils the ground makes them move sooner; hunters who have become
  bold keep them where they are a little longer (the book's `1 + .15 S - .10 T`).
- No round leads through your camp: they pass at 250 m or more. They also keep off a
  Remnant site that is awake or lived in.
- A scout who comes home says which herds they saw, how far out and for how long.

**How.** Where a herd is follows from one saved number, the days the herds have walked,
so nothing is simulated far from players and a herd is in the same place for host, guest
and a loaded save. Near players the streamer moves every animal's home along with the
herd; the animals walk there by themselves in short legs. A group that slept while its
place moved on is let go and set up again where the herd is by now. A herd hunted out in
one pasture is hunted out everywhere: it is the same herd.

Saved (v16): `FQRHerdSaveData` (days, herds met, met again).

Ours, not the book's: the lengths of stay, the length of a leg, the six shapes of a
round, 250 m from the camp, the scout's sight of 300 m.

**Review fix (23 December).** After a long sleep a herd whose place had moved a whole leg
walked there in a straight line, through a camp if one lay in between. It is set up again
at the new place instead.

**Left:** the leader's request "The Far Migration" can read `GetHerdsTracked()`.

### Test

`Tools/Tests/herd_rules.cpp`. In play (host):

1. `qr.Herds` in the console lists the herds within 2.5 km: how many, where, walking or
   grazing, for how long, and the next pasture.
2. Go to a grazing one (120 m): the line about how long they stay.
3. `qr.Herds 1` until it says walking, then stand 200 m off and watch: they should walk
   together, not trickle, and not stop at every tuft. Look for animals stuck on rocks or
   turning back.
4. At the next pasture 120 m off: "You know this herd".
5. At dawn beside a pool within a territory: do they come down to drink?
6. Shoot one: they bolt, come together again near where they ended up, and go on later.
7. Send a scout out from the Map Board: the card names a herd if there was one on the way.
8. Save in the middle of a walk, load: the same herd in the same place, still walking.
9. `stat unit` beside three herds: the cost of moving them should not show.

## E. The dog (3.8, second half)

Rules: `Wildlife/QRDogFollow.h` (`QRDogFight`), free of the engine; the dog itself:
`Wildlife/QRWildlife_ColonyDog.cpp`. The books do not mention a dog: all of this is ours.

**What a player notices.**

- It has a name (one of twelve, by the world's seed) and goes with one person. Whoever
  whistles (H) or presses F on it last is that person, guests too.
- **F** tells it to guard the spot, or calls it to your side again. **Crouch and F**
  pets it. Hurt, it takes raw or cooked meat out of your hand, or a bandage.
- It goes for whoever comes for its person: first for the one who hurt them, then for
  raiders within 20 m, then for hunters that are after somebody. On guard also for any
  hunter that comes within 10 m of its spot. It holds a big animal back a little; from
  something the size of a Pillarback it keeps away.
- **H calls it off** for twenty seconds. The next H fetches it from its spot. Only then
  does H whistle for a mount, as before.
- Badly hurt it falls back to its person. **It is never killed**: it lies there, hunters
  and raiders leave it alone, and a bandage, or six hours, get it up again.
- The settlement screen has a line for it: at whose side, guarding where, how hurt.

**Numbers.** 110 health, a bite of 14 every 1.3 s, 32 m from its person at most, falls
back below 35 %, goes back in above 55 %, heals 4 an hour. Your own stray blow does 35 %.

**On the way.** Raiders can now hurt animals (their blows and shots ran past the animals'
own health). A dog that lies there does not count as a guard when a pack comes while
nobody is near. The person remembers for a moment who hurt them (`HurtLately`).

Saved (v16): `FQRDogSaveData` (name, health, down or on guard, and where).

**Left:** it eats nothing of the camp's food; strays in an editor-made village behave as
before; no clips for biting, lying down or being hurt (art list).

### Test

`Tools/Tests/dog_follow.cpp`. In play:

1. Look at the dog: "Tell NAME to guard this spot". Press F, walk 100 m off: it stays.
   Settlement screen: "on guard" and where. Whistle (H): it comes.
2. Crouch and press F: "Pet NAME".
3. `QRSpawnAnimal ANM_HookjawStalker 1` 25 m off and let it see you: the dog runs at it and
   bites, the hookjaw turns on the dog or on you. H in the middle: the dog comes back.
4. `QRSpawnAnimal PRD_IRONSTAG_STALKER 1`: the dog falls back badly hurt, later it lies on
   its side. The Ironstag must leave it alone then. F with a bandage in the pack: it gets up.
   Look at how it lies: the body is tipped over because there is no clip for it.
5. A raid (`QRForceRaid` or wait): does it go for raiders near you, and do they hit it?
6. Save with the dog on guard and with it lying down, load: the same place, the same state.
7. Guest: F and H from the guest's machine; the dog goes with the guest. When the guest
   leaves, it goes back to the host.

## F. Hunters, our people and our walls (what 3.5 had left)

Until now a hunter walked past a colonist as if nobody stood there, a guard with a rifle
watched it empty the store, and the Trench Diggers, the animals "that threaten base
walls", never touched one.

**What a player notices.**

- Hunters go for **somebody of the colony who is alone**, by the same rule as for you: near
  enough to notice a person who walks or sleeps. Two more people within 10 m and they look
  for something easier. They maul people and let go of them below 35 % health; only the
  bite of a big one can kill. "A Hookjaw is after Mara, on the north side!" tells you.
- **Guards go to meet them** (50 m by day or in lamplight, 25 m in the dark, farther from a
  watch post) and shoot. Everybody else acts when one is within 15 m, by the rule for
  raids: brave and armed they fight, brave without a gun they run to the rack, the others go
  to the safe room or the rally point. A hunter that is shot at turns on the shooter.
- **The watch post calls a pack out**: who comes, how many, from which side, and the alarm.
- **Trench Diggers go through walls.** Held up by one on the way to a store or to a person,
  up to two of them set about it with dust and noise: about 15 s for a timber wall, twice
  that for stone. They stop when they are hurt, and they do not work in lamplight. Then the
  others come through the gap as well.
- No pack comes while raiders are in the camp.
- The six elite animals have a field note of their own.

Rules: `QRPressure` (GoesFor, MindedCm, Dig…), test `pressure_rules.cpp`. Code:
`UQRPredatorDirector::NearestHunter`, `UQRCivilianReactionComponent::NearestBeast`,
`AQRWildlife_TrenchDiggers::DigTowards`. Nothing new is saved. The numbers are ours.

### Test

1. `QRSpawnAnimal ANM_HookjawStalker 1` 20 m from a colonist who works alone: it stalks,
   the line appears, they run. Then the same with three people round a fire: it leaves them.
2. With a guard who has a gun: the guard goes for it and shoots. Does the hookjaw turn on
   the guard? Does the guard break off when badly hurt?
3. `QRPredatorVisit` at night with somebody on the watch post: they call the pack out.
4. `QRSpawnAnimal PRD_TRENCH_DIGGERS 3` outside a closed hut you stand in, no lamp: after
   a few seconds two of them dig, the wall breaks, they come in. The same beside a lit
   floodlight: they leave the wall alone.
5. Study a Titan or a Sapper (V): the journal has a text about it.
