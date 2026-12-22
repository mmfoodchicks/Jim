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
