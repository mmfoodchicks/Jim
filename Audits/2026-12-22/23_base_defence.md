# Defending the camp, and raids that want something (22 December 2026)

Mounted guns were added on 23 December and are worked into every section below.

Type-checked offline, rules tested on their own. Not yet built in Unreal or played.
Design: Master GDD (raids, colony defence), Field Manual (defend, hide, flee; armory; safe
rooms and rally points; the raid report), Dev Data Appendix (how each raid experience plans,
loots and retreats).

## What a player notices

**Seven new things to build** (B, then Build...). People use all of them by themselves.

| Piece | Research | What it does |
|---|---|---|
| Watch post | Woodwork | A guard climbs it for their shift. From up there raiders are seen at 130 m by day or beside a lamp, at 80 m in the dark (50 m without a post). The guard rings the alarm, says how many come, from where and what they are after, and shoots half as far again and better. |
| Safe room | Metalwork | Room for six. People who hide go in and are out of reach until it is over. Keeps medicine, food and water. |
| Rally point | none | A flag. People who run away gather here, use what lies in the two boxes and come back when it is quiet. |
| Ammunition locker | Armory | 150 rounds near the walls. Fighters fetch their rounds here first, then from a depot. |
| Timber gate | Woodwork | Four metres wide. Opens for your people, stays shut for raiders. They have to break it. |
| Gun nest | Firearms (tier 2) | Sandbags and a rifle on a mount. A guard on shift holds it and fires three rounds a second at raiders up to 45 m away, but only to the front (80 degrees to each side). |
| Sentry turret | Sentry Guns (tier 4) | Fires by itself, two rounds a second, 35 m all round. Needs 0.4 kW, rifle rounds and care. |

- F on a safe room, rally point or locker: puts in what you hold, takes rounds for the gun
  in your hand, or fills it from depots within 60 m. Crouch + F takes something out. People
  who pass by keep them filled too.
- **Fighters use real rounds.** A militia kit holds 15. An empty fighter runs for more, and
  without any fights with the butt of the gun. The rack shows "4/6, 60 rounds loaded".
- **A mounted gun needs looking after.** It holds 120 rounds (nest) or 90 (turret), which is
  less than a minute of firing. It fetches more from a locker within 10 m, even in a fight.
  Between fights people fill it from lockers and depots within 60 m. Dirt and weather wear it: a turret wants
  a gun cleaning kit about once in nine days, sooner after a fight, twice as soon with rough rounds.
  Below 20 % it stops. People do the care themselves at 50 % if a depot within 60 m has a kit.
- **F on a gun** puts in the rifle rounds you hold, mends it if your pack has the part,
  switches a turret on or off, or fills a nest. Crouch + F takes rounds out. The prompt says
  how many rounds are in it, its condition and why it does not fire: off, no power, out of
  rounds, too dirty, wrecked, nobody at the gun.
- **The turret shoots at raiders and at nothing else.** Players, your people, tame animals,
  the dog and guests at the gate are safe, and it holds its fire while one of yours or a
  wall is in the way. It does not shoot at wild hunters either.
- **Raiders go for a turret that fires** and beat it down: 9 blows by veterans, 20 by
  competent raiders, 36 by beginners. A wrecked one stays standing and takes a plate panel to
  mend. Night, fog, dust and smoke shorten its reach as they do for people; a lamp helps
  against the night.
- If a gun has raiders in reach and cannot fire, everybody is told once, with the reason, and
  the report says what to do about it. The report also counts the rounds the guns fired.
- **Guards share day and night.** With two or more, every second guard has the night: a
  post, or the rounds of the walls, and sleep in the morning. One guard alone keeps the day.
- **Raiders come for something:** food, medicine, rounds, weapons or remnant parts. They
  walk past people who keep their distance, look for an open door or the weakest wall near the
  store, hack through it, fill a sack and run. A raider killed with a full sack drops it.
- **Walls, doors and gates can be broken.** A broken wall is a stump, a broken door hangs
  open. Mending either takes two loads of material.
- **What gets home is really gone.** Food, water and medicine go into that camp's own
  stores, the rest onto its shelf. A camp that trades with you will sell it back.
- **Raids are drawn or put off by how the camp looks:** guards on duty and lights make them
  rarer; full stores, open doorways, worn walls, storms and failing power make them come sooner.
- **The report.** One line on everybody's screen when it is over, the whole story in the
  journal (K, section Raids): how many came, from where and for what, what was stolen, what was
  broken and on which side, who was hurt or died, morale before and after, and one or two
  things to do before the next one. The last twelve are kept, saved, and shown to guests.

## How a raid plays, by experience

| | Beginners | Competent | Veterans | Fanatics |
|---|---|---|---|---|
| Goes for | the nearest shelf they can see | the best store for its weakest wall | the same, reads power and weather too | the same |
| Side show | none | one flank or one decoy, from four raiders up | cover fire, a decoy and a flank | cover fire |
| Takes at most | 20 % of it, 8 kg each | 30 %, 14 kg | 40 %, 20 kg, or one big part | 30 %, 14 kg |
| Runs after losing | a fifth, or its leader | 35 % (half when hungry), or its leader | half | never |

## Decisions

- Raiders are bad shots (9 damage, 12 to 35 % hits, 60 % of that on a post). Only those who
  cover the others shoot, and anybody whose target stands on a post.
- A raid ends after nine minutes at the latest; whoever is not home four minutes later is
  taken off the field and leaves the sack behind. It also ends when nobody is left to carry
  anything, or when its camp makes friends with you in the meantime.
- With nothing worth taking within 250 m of the middle they come to fight and go home after.
- Safe rooms are never broken into. What lies in them and at the rally point cannot be
  stolen. Lockers and racks can be robbed.
- Without a safe room or rally point people still hide and run as before, but it costs them
  4 morale. A shelter with something on its shelf gives 3 and treats one wound.
- Creative counts no rounds.
- **Mounted guns come late and do not replace people.** A nest does a good three times
  what a guard with a rack pistol does and costs one guard; a turret does twice a guard and costs power, 90 rounds a box and a kit every nine days. About 16 to 19 rounds a raider.
- The turret is the encyclopedia's own example of a tier 4 machine, seven different parts.
  Its research asks for Firearms 2 and Communications 3 (so also Power) and one encrypted
  core capsule. The price in parts and points is ours.
- Posts are manned in the order watch post, nest, watch post, nest: eyes before guns.
- Dirt alone never wrecks a gun, only blows do. Only the turret can be wrecked; whoever wants
  a nest silent goes for the guard in it.
- A burst is one roll of the server once a second, not single bullets in the world. In
  creative the guns still wear and need power.
- No traps: nothing else was asked for, and people of the camp would walk into them.
- The warning from a camp's lookouts when a raid sets out stays. The old "raiders closing"
  line is gone: the next warning comes from your own watch.
- The design documents give the behaviour and the strength of walls (650), frames (600) and
  doors (450). All other numbers are ours.

## Where it lives

- `QRDefenceRules.h`: every number and decision, tested by `Tools/Tests/defence_rules.cpp`.
- `UQRDefenceDirector`: one look round the camp a second for everybody (no raider or
  villager searches the world), shifts, alarm, the raid's plan, the report.
- `AQRDefencePiece`: the four places, the nest and the turret (`WorkGun`, once a second). The gate is a frame piece (`AQRFramePiece`).
- `UQRPowerGridSubsystem::PlugFor` and `Feeds`: the one rule for things that are no bench and
  hang on the grid (cold store, turret). The turret is in the power overview.
- `Tools/EditorScripts/qr_append_defence_nodes.py`: the research row for the turret.
- `UQRRaidPartyAI`: marching, breaking in, looting, going home with a sack.
- `UQRCivilianReactionComponent`: fight, hide, flee, now with a place and real rounds.
- Save: `FQRGameSaveData::Defence` (reports), stock and rack rounds with the build pieces, a
  gun's condition and switch in the piece's `Health` and `bPowerOff`, all in the open version 16. Raiders in the field are not saved; a load sends them home.

Review of report 17 (camps, trade, endings): all six findings are right, five were fixed
already. The last one is open: guards at the capital's posts count as "raiders about" for the
map (`QRMapDirector.cpp`) and for hunters (`QRWorkHunting.cpp`). The main session has the lines.

## Stand-ins for the art list

- Watch post (deck 3 x 3 m at 2.4 m, stairs 2.6 m long, 3.5 m high): wooden floor, four
  pillars, three half walls, stairs. **The stairs may face the wrong way.**
- Safe room (3.7 x 3.2 x 2.5 m): four stone walls, flat roof, reinforced door.
- Rally point (flag 3.4 m, two boxes): roadblock flag and packing boxes from the packs.
- Ammunition locker (0.7 x 1.2 x 0.85 m): a construction crate.
- Timber gate (4 x 3 m): the planked door, stretched.
- Broken wall: the same wall, squashed to a stump.
- Gun nest (2.8 x 2.9 x 1 m): the pack's sandbag barricades stretched, a pillar as mount, the
  marksman rifle enlarged to 1.9 m.
- Sentry turret (0.9 x 0.9 x 1.6 m): floor plate, pillar, a construction crate as body, the
  marksman rifle at 1.5 m, a wall camera as eye. A wrecked one looks like a whole one.
- Mounted guns have no muzzle flash, tracer, motor or burst sound; one ordinary shot is heard
  for each burst.
- Raider's sack: nothing to see on their back, they only walk slower. No gun in the hands of
  raiders who shoot, no muzzle flash or tracer for shots by people.
- Sounds: alarm = a knock on metal, blows = chopping, breach = slowed wood. The gate is silent.

## Open

- Raiders do not climb, burn or use explosives.
- The turret's blows need four lines in `QRRaidPartyAI.cpp` (main session has them). Without
  them raiders stand at the turret and swing at it for nothing.
- A nest or turret cannot be aimed or fired by a player.
- Nobody carries a cleaning kit to a gun on foot: it is taken out of the depot when somebody
  who fills up passes by.
- Nobody carries dropped loot back to the depot by themselves.
- Guards go up one to a post. Dusk and dawn (about two hours each) are nobody's watch.
- The dog does not take part.
- F on a worn door mends it and opens it in one go; the prompt says both.

## Play test

`QRForceRaid` in the console sends the nearest camp at once, without the march. Steps 11 to 22
are for the mounted guns.

1. Build all five pieces. Does the watch post's stair face away from the rail, and can you
   walk up it? Does the gate open for your people and shut behind them?
2. Make two people guards. In the morning one takes a kit from the rack and climbs the post;
   after sunset the other one does.
3. Put food in a depot inside a cabin, shut the door, `QRForceRaid`. Do they go to the weak
   spot, break in and come out with a sack?
4. Shoot one who carries. The goods lie on the ground.
5. Let one get away. The line at the end and the journal (K, Raids) name what is gone.
6. Watch people with low morale: into the safe room, or to the flag, and back after it is over.
7. Empty the locker and the depots of pistol rounds. Fighters run dry and club; the report
   says so.
8. Raid by night, with and without a lamp by the post: how early does the alarm come?
9. Save during a raid and load. No raiders are left, the reports and all stock are there.
10. As a guest: the alarm, the line at the end and the journal page.
11. Build a nest facing the way raiders come. Do the sandbags sit on the ground, is the rifle
    at chest height and does it point forward, not backward?
12. Make somebody a guard. Do they walk in from the back and stand behind the gun?
13. `QRForceRaid`. Does the gun swing to the raiders, is a shot heard, do they fall? Walk in
    front of it: it must stop firing.
14. Build a turret with no power near. The prompt says "no power". Put a generator within
    reach of it: it says "ready", and the power overview lists it with 0.4 kW.
15. F on the turret switches it off and on. The load on the grid changes with it.
16. Raid with a turret, a player, a dog, a tame mount and a trader at the gate close by.
    Only raiders are hit.
17. Let raiders reach the turret. Do they beat it, does the prompt say "wrecked", does a
    plate panel bring it back?
18. Take all rifle rounds away, raid again: one line says it does not fire and why, and the
    report tells you what to do.
19. Put a locker with rifle rounds within 10 m: the gun does not run dry until the locker does.
20. Raid at night with and without a lamp, and in fog: how far off does it open fire?
21. Save with the turret off and half worn, load: still off, same condition, same rounds.
22. As a guest: see the gun turn, read the prompt, switch it, fill it and mend it.
