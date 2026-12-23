# 39. Water, homes and health of the crew

23 December 2026. Rules tested, type-checked offline. Not built in Unreal, not played.
The design has a "Water routine" and a medical head, but gives no numbers for either; the
numbers here are ours.

All of it goes through one place, `UQRCampLife` (`QRCampLife.cpp` and a file for each worry):
it knows the pieces, lets the hours pass, takes one step at the turn of the day after the
meals, and writes the lines under **THE CAMP** on the depot screen, worries first. The host
writes, guests read. The pieces are one actor, `AQRCampPiece`.

## Water (9.9)

| | |
|---|---|
| Need | 3 L a head and day, drunk at sunrise together with the meals |
| Water Cask | 160 L. 8 Glassbark planks, 2 rope |
| Rain Catcher | 60 L. 14 L a day of clean dew under open sky; acid rain fills it in some hours, but that has to be boiled |
| The wreck's tank | four days for everybody (at least for eight), clean |

**An old save**: the tank counts as found full the first time the colony is looked at, so
nobody is dry before the fifth morning. When two days are left and there is neither cask nor
catcher, everybody is told.

**Who fetches.** Porters, two buckets (20 L) a trip, from a creek or fresh pool within 200 m,
up to four days in the casks; below a day and a half before anything else. Without a porter a
gatherer goes, without one the cook. A trip that takes longer than 150 s is given up. A pool
that was seen once is remembered, also when nobody is near enough to load it.

**Who boils.** A cook with an empty pack puts raw water on before cooking: 5 L a go for 12 s
of burning, and lights the fire from the stores if it is out. A pouch of filter pellets in the
hand makes 40 L safe with F.

**What happens otherwise.** Clean first, then the tank, then raw, then straight from the pool.
Raw water makes one in twelve of those who drank it queasy. Nothing at all: the crew works at
85 %, from the second day at 70 %, loses 8 morale and later 10 health a day, down to 35 and
never further. Being thirsty is a reason to leave (`QRMorale::Thirsty`, second after hunger).
One day with enough to drink ends it. Creative worlds need no water.

**Players**: F at a cask drinks or fills the canteen, crouch + F pours it in.

Rules: `QRWellRules.h`, test `well_rules.cpp` (thirty days of thirst kill nobody; a camp of 4
to 24 people with one porter's trips and a cook is never short after the third day).

## Homes (9.14)

A bed has a grade, seen on its F screen together with what would make it better:

| Points | | Grade | Rest | Healing in bed | Mood |
|---|---|---|---|---|---|
| bunk 1, proper bed 2 | under a roof +1 | Rough: no roof, or crammed | 90 % | 80 % | -2 |
| fire or heater close by +1 | a lamp or fire +1 | Plain: 2 or 3 points | 100 % | 100 % | 0 |
| no other bed in the room +1 | four beds or more in it -1 | Good: 4 or 5 | 110 % | 120 % | +2 |
| | | Fine: all 6 | 120 % | 140 % | +4 |

A bunk under a roof is exactly what it was before. Only a room that is walled off counts as
one's own (a line between two beds has to meet a wall).

**Proper bed** (`BLD_PROPER_BED`, Woodwork): 4 Glassbark logs, 4 fiber bundles, 6 cloth
patches. **Mess Table** (Woodwork): eight seats. In the free hours, morning and evening,
people walk to their own place at it. With a seat for everybody a day on hot meals gives 2
morale instead of 1, and everybody is up to 2 points happier (a share of it with too few seats).

`QRHomeRules.h`, `QRCampHomes.cpp`, test `home_rules.cpp`; saved: `Career.HomeGrade`. The
player's own rest does not know the grade yet; players sleep in shelters and bedrolls.

## Health (9.13)

**Camp fever** is a new illness beside the three from food. It lasts 60 hours, 72 if somebody
who has it catches it again: thirsty, tired, work at 75 % (55 %). Nobody dies of it. Water
and rest shorten it, and an antibiotic ends it. The medic treats it like the others.

**It starts** at the turn of the day, one person at a time, with this chance:

| | |
|---|---|
| Nobody | up to four people, in a creative world, in the first three days after a camp is first looked at (an old save included), or within three days of the last case |
| No latrine | 1.2 % for each person, less with a latrine for every eight |
| Spoiled food in the stores, carcasses within 60 m | 3 % each, up to three of either |
| Rough homes, people without a bed | 0.4 % each |
| A wash stand in the camp / a medic | half / four fifths of it all |

Eight people without a latrine: about one day in ten. With a latrine and clean stores: never.

**It travels** to whoever is within 6 m with no wall between, players included: 1 % an hour
under a roof, 0.4 % outside, 0.6 of that with a wash stand. After it a person is safe for ten
days. Sixty days simulated 400 times for a camp of eight that does nothing: 11 % of all days
lost to illness. The same camp with rooms for two: 4 %. With two sickbeds: 1.4 %. With latrine,
wash stand, medic and one sickbed: 0.1 %.

**Somebody with fever coughs.** Animals hear it 9 m away, and raiders find them from twice as
far as others who hide.

**Sickbed** (`BLD_SICKBED`): whoever is ill, or below 35 % health, goes there by themselves,
fever first, and stays until well (70 % health). There an illness passes two and a half times
as fast, wounds heal one and a half times as fast as in a plain bed, the medic comes there
first, and the fever stays with them. **Latrine** (`BLD_LATRINE`): enough for eight. Within
5 m of a bed, a table or a fire nobody uses it, and its sign says so.

The HEALTH line on the depot screen counts the ill, and names the risk with its causes. The
camp is told about the first case and once a day when three or more have it.

Wired: `EQRInjuryType::Fever`, `QRSick::EKind::Fever`, `QRFeverRules.h`, `QRCampHealth.cpp`,
`QRMedicRules.h`, tests `fever_rules.cpp`, `sickness_rules.cpp`, `medic_rules.cpp`,
`food_rules.cpp`. Saved: `Career.FeverSafeHour`, `CampLife.FeverQuiet`; the illness itself
goes with the other injuries. Two requests of the medic use it: LD_MEDICAL_004 and 011.

## Check in the editor

1. Load an old save: the WATER line counts four days, HEALTH says nobody is ill, nobody is thirsty.
2. Build a cask away from a pool. A porter walks with two buckets, the cask fills, a cook boils.
3. Let the casks run dry: people work slower on the second day, one of them speaks about leaving.
4. F on a bunk without a roof, then with roof, lamp and fire: the grade climbs.
5. In the free hours people stand at their own place round the table, not inside it.
6. A latrine beside a fire: the sign says nobody uses it.
7. Give a colonist camp fever (leave spoiled food about, no latrine): they walk to the sickbed, lie
   there by day too, their row says "In the sickbed", and nobody near them catches it.
8. Save with somebody in the sickbed, load: they go back to it.
9. A guest sees the signs, the camp lines and the thirst like the host.

## Open

- Stand-ins for all pieces (ART_NEEDED.md). Nobody has a lying pose: they stand at the bed as at a bunk.
- Players cannot lie down in a sickbed; bedroll and shelter do that for them.
- Tools and food of the ill are not kept apart, though the design's quarantine asks for it.

## Decisions for the user

| Decided | The other way | Where |
|---|---|---|
| 3 L a head and day; cask 160 L, catcher 60 L | the design gives no numbers | `QRWellRules.h`: `PerHead`, `CaskLitres`, `CatcherLitres` |
| Four days of water in the wreck's tank, also for old saves | thirst from the first day | `GraceDays` |
| Thirst never kills: health stops at 35, pace at 70 % | let people die of it | `HealthFloor`, `Pace` |
| Raw water makes 8 % of the drinkers queasy | no risk, or a higher one | `RawSickChance` |
| Clean dew 14 L a day, acid rain has to be boiled | rain that is safe to drink | `DewPerHour`, `RainPerHour` |
| Creative worlds need no water | the same need everywhere | `UQRCampLife::WaterDay` |
| New pieces: Water Cask, Rain Catcher, Latrine, Sickbed, Mess Table, Proper Bed | | `QRCampPiece.cpp`, `QRFramePiece.cpp`, costs also in `qr_seed_data_tables.py` |
| Four grades of a home, rest 90 to 120 %, mood -2 to +4 | bunks all alike | `QRHomeRules.h` |
| New illness: camp fever. Chance a day 35 % at the very worst, none in a camp of four | wound infection and food poisoning alone | `QRFeverRules.h`: `MostADay`, `SmallCamp` |
| Ten days safe after it, three days between outbreaks | | `SafeHours`, `QuietHours` |
| Quarantine is the sickbed; tools and food are not kept apart | build that too | report 39, Open |
| Players carry it and can catch it, cured with rest, water or antibiotic | colonists alone | `QRSicknessRules.h`, `EKind::Fever` |

**Names**: no person or place was named. No new item, no new key.
