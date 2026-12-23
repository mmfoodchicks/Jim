# 41. Camps with people in them, prisoners, camps that change

23 December 2026. Rules tested, type-checked offline. Not built in Unreal, not played.

## Camps with people in them (9.17)

**What a player sees.** While somebody is within 180 m, a camp has guards on their round, one
who leads it behind the camp, and by day a few people about. F on any of them gets a sentence.
Fewer guards at night. The capital has more, its garrison camp and the capital itself both, and
at the camp stands Director Imrie with two guards of his own.

| Camp | Fighters | At night | They shoot |
|---|---|---|---|
| Splinter camps, the Concordat | soldiers and a third or more of the others | about half on the round | at sight |
| All others | soldiers and some of the others | the same | only when at war with us, or for 6 hours after an attack on one of theirs |

**A fight.** The first shot, a shout or a body somebody sees raises the alarm: people without a
gun run inside, the rest come out one after another, every 13 s (22 s at night). A clean kill in
the dark that nobody sees stays quiet, and a suppressed shot carries less. Everybody killed is
gone from the camp's own numbers, so its raids get smaller; for a day after a loss it trains
nobody. Alone with early weapons this is hard: five to ten fighters against one, and one in two
or three has a rifle.

**It ends** when they have had enough (fewer fighters than their nerve allows, sooner without a
leader): they run, the camp is given up, and what they could not carry lies about. A raiders' camp
driven out: morale +4, trust +4 with the others. A camp that never raided us: morale -8, trust
-12 with everybody. The capital never gives up while Imrie stands; once he is gone and the
garrison beaten it stands down for good: no raids, no guard raid, its posts leave us alone.

**Imrie** speaks when somebody comes near, when the fight begins and when he is alone. Dead: the
Concordat raids badly from then on. The story's last pages say what became of him and on which
day. He never marches with a raid.

## Prisoners, commanders, people to bring home (9.18)

**Giving up.** Somebody who is badly hurt, with nobody of theirs within 25 m and a player within
22 m, may put the gun down: raw raiders below 55 % health (8 in 10), trained ones below 40 %
(6 in 10), veterans below 25 % (4 in 10), fanatics never. Whoever leads does it below 35 to 40 %;
Imrie always does. They drop what they carried, and F opens the talk sheet:

| Word | What comes of it |
|---|---|
| Go home | raiders' camp a little calmer; other camps trust us more; mercy counts in what the camp stands for |
| You are coming with us | they walk behind you; 40 m from the middle of our camp they are held. Four at most |
| Where do your orders come from? | once a day. The capital's people and leaders may give one of two leads to Obscura; the rest say how strong their camp is |
| You could stay | after some days at our table: a raider in about three, a commander in five to seven, a leader in about ten. A question a day makes it quicker. They join as guards; whoever commanded is already good at it |
| Call your people off (Imrie only) | he gives his word. The Concordat leaves us alone until we hurt one of them |

Held prisoners eat rations. A night with nobody on guard: 2 in 10 get away (3 in 10 if they led
people), with two guards almost nobody. Every one we hold makes a raiders' camp angrier, a leader
more. Imrie can be held, never won over. A leader who is let go or gets away leads again. Nobody
says a word for three minutes, or we walk off: they go home. Killing somebody who gave up: morale
-6, trust -10 with every camp we know.

**Commanders.** Every post of the capital and every held Remnant site has one: a step better than
the others, more health, a rifle. Dead or taken, nobody takes their place.

**Locked up.** Breaking open the holding pen of a Forward post lets one or two people out, and
one cleared site in three had somebody in it. They follow whoever tells them to, and join when
they reach home (morale +4). They wait a quarter of an hour, also if you lose them on the way.

## How it is wired

- `UQRCampPeople` on `AQRFactionCamp`: bodies (`AQRCampPerson`), alarm, giving up. Rules
  `QRCampHomeRules.h`, test `camp_home.cpp`. Fighters use `UQRPostGuardAI`, the posts' own.
- `UQRCaptiveDirector` on the game mode: the list of prisoners and people let out, their bodies
  (`AQRCaptive`) near players, days and nights. Rules `QRCaptiveRules.h`, test `captive_rules.cpp`.
  `UQRRaidPartyAI` asks it when somebody is badly hurt. The talk is a third page of
  `UQRParleyWidget`; answers go over `Server_Order` like everybody else's.
- Losses and leaders go through `UQRCampSimComponent::LoseAtHome` and
  `AQRFactionCamp::OnLeaderDied / OnLeaderTaken / OnLeaderBack / SettleVoss`. `OnTerms()` is asked by
  raids, posts, sites and the main session's `QRDaysPass::Voss`.
- Saved (v16): `FQRCampSaveData` TrainPause, Provoked, VossFate, VossDay, bStoodDown;
  `FQRCaptivesSaveData Captives`; `bBossGone` on posts and sites. Whoever had only just put the gun
  down is not in the save: they are back with their camp.

## Check in the editor

1. Walk to a raiders' camp by day and by night: people out, on the ground, not inside the mesh.
2. Shoot one from the dark with nobody near: quiet. Shoot one in front of others: alarm, reserves
   from the far side, others run inside.
3. A friendly camp: F gets a line; hit one of them and the gate shuts for six hours.
4. Beat a raider down to a third alone: hands up, F, take them home, sleep, ask again.
5. The capital: Imrie at the garrison camp, his three lines, giving up, each of the four endings;
   save and load after each.
6. A Forward post: the pen lets somebody out who walks home and joins.
7. A guest does 3, 4 and 6 while the host is far away.

## Open

- Nobody carries a visible gun (as before), no pose for raised hands or for a prisoner sitting.
- Prisoners stand where they are told; there is no cell to build and they do no work.
- Imrie has no face, voice or office of his own; he stands outside at the garrison camp.

## Decisions for the user

Paths are under `QuietRiftEnigma/Source/QuietRiftEnigma/`.

- The Director stands outside at the garrison camp with two guards. Other option: a room inside the capital, which needs a building. `Private/QRCampPeople.cpp`, `VossGuards` in `Public/QRCampHomeRules.h`.
- When he is killed or held the raids go on, badly planned; they stop only when the garrison is beaten too. Other option: his death ends them at once. `Decided` in `QRCampHomeRules.h`, `OnTerms` in `Private/QRFactionCamp.cpp`.
- He can be taken prisoner and can agree to leave us alone, and one of his people hurt breaks that. Other option: he only dies. `Offers` in `Public/QRCaptiveRules.h`, `BrokenWordAnger` in `QRCampHomeRules.h`.
- He never changes sides. Other option: after a long time he does. `WonAt` in `QRCaptiveRules.h`.
- His name in lines put together by code is one word to change. `Public/QRDirectorName.h`.
- Splinter camps and the Concordat shoot at sight, everybody else only when attacked. Other option: camps that dislike us shoot too. `ShootsAtSight` in `QRCampHomeRules.h`.
- An attacked friendly camp forgives after 6 hours. Other option: never, or a day. `ProvokedHours` in `QRCampHomeRules.h`.
- One fighter in two or three shoots, the rest come close. Fewer shots make a lone attack easier. `Rows` (ShootOneOf) in `QRCampHomeRules.h`.
- Reserves come out every 13 s, 22 s at night. `ReserveSeconds` in `QRCampHomeRules.h`.
- A camp trains nobody for a day after a death at home. `TrainPauseHours` in `QRCampHomeRules.h`.
- Driving out a raiders' camp: morale +4, trust +4. A camp that never raided us: morale -8, trust -12. `RaidersOutMorale` and the three below it in `QRCampHomeRules.h`.
- Four prisoners at most. `MostHeld` in `QRCaptiveRules.h`.
- Who gives up, and how badly hurt they must be. `Line` and `Chance` in `QRCaptiveRules.h`.
- Prisoners eat rations, do no work and have no cell. Other option: a cell to build and work details. Left out: needs a pose and a model.
- A night without a guard: 2 in 10 get away. `EscapeChance` in `QRCaptiveRules.h`.
- Days until a prisoner joins: about 3 for a raider, 5 to 7 for a commander, 10 for a leader. `PerDay`, `WonAt` in `QRCaptiveRules.h`.
- Killing somebody who gave up: morale -6, trust -10 with every camp. `KilledMorale`, `KilledTrust` in `QRCaptiveRules.h`.
- Prisoners can give two of the leads to Obscura. Other option: none, only papers and places. `MostLeads` in `QRCaptiveRules.h`, `Prisoners` in `Public/QRObscuraRules.h`.
- One cleared Remnant site in three has somebody locked up in it, a Forward post's pen one or two. `SiteHasOne`, `Penned` in `QRCaptiveRules.h`.
- Questions are words, not violence: there is no torture in the game. Other option: a harsh choice with a price in morale. `Private/QRCaptiveDirector.cpp`.
- No new person or place got a name. Prisoners take a first name from the pool that was there (`QRCamp::FirstNames`), commanders are "Commander of ...".
- No new item, no new key.
