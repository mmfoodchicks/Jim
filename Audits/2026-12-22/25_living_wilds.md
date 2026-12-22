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
