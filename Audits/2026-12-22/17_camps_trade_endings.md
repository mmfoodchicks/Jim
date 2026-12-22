# Other camps, trade and the three endings (22 December 2026)

Type-checked offline, rules tested on their own. Not yet built in Unreal or
played. Design: Master GDD chapters 13 and 17, the story sheet (MQ_013 to MQ_029),
item addendum 3.2 for prices.

## What a player notices

- **Camps that talk.** Commonwealth, Science Directorate, Engineer Compact and Free
  Scavengers keep somebody at the edge of their camp (F). The page says who they are,
  how they stand to you and what they are short of. Raiders and the capital never talk.
- **Trust, in words.** Food, water or medicine a camp is short of wins it, at most 10 a
  day. Hurting somebody at the gate costs 15, killing costs 40 and the gate stays empty
  for three days. A camp on good terms does not raid you.
- **Barter.** Goods against goods. A camp's shelf changes once a day with its stores.
- **People who leave a failing camp** come to yours, one small group at a time, and ask
  to stay. They wait 36 hours. Taking them in lifts morale, sending them away lowers it.
- **Posts round the capital.** Up to eight, in four rings, with two to five guards and a
  job of 20 to 40 seconds at each. Every post out of action makes the capital's raids
  rarer or smaller.
- **Signal for rescue.** The Beacon Array wants 8 kW for 24 hours on the air. Camps that
  raid come twice as soon while it sends. Then the council can choose rescue.
- **Build a way off** (new). Three ship parts lie in locked rooms: the Launch Drive in the
  Engineering Core, the Guidance Core in the Command Bridge, the Cryo Cradle in the MedBay.
  They weigh 34, 14 and 26 kg: one at a time in a pack, all three on a sled. Study them at
  the Research Bench, research Flight Engineering Tier 3, build the Escape Craft in the
  yard and bolt the parts in with F. It then opens the escape at the council.
- **Ship parts draw raiders.** While one lies in the camp or the craft stands unfinished,
  camps that raid wait half as long. Everybody is told once when that starts.
- **"The Cartography Board"** now asks for a Map Board with three reports pinned to it.
- **The capital chapter cannot stick.** It asks for three leads: Intel Fragments you hold,
  posts you have seen, camps that trust you, in any mix.
- **Guests** find the Places in their journal too.
- **Power.** A nearly empty battery no longer makes the grid blink: after a cut it comes
  back once the bank holds half an hour of what is missing. A relay that is switched off
  really cuts the line.

## Decisions

- The craft is paid for in two steps: the frame when it is placed (scrap, plate, fasteners,
  polymer, wire, circuit boards, capacitor banks, sunwire), then one part after another.
  A part takes two game hours beside it. Up to two engineers in camp make it faster. If
  you walk away, what is done stays done.
- An empty frame can be taken apart for half its material. With a part in it, it stays.
- One cradle, so one sleeper. Nobody is named. The rest stay and the colony goes on, as
  with the other two endings.
- After the choice one night has to be held. Settle: just get through it. Rescue: the beacon
  is on the air at sunrise. Escape: somebody alive is within 60 m of the craft at sunrise,
  and raiders come more often that night. A missed dawn is tried again.
- Beacon and ship parts speed up raids once, not twice.
- Ship parts are not for sale in any camp and have no recipe.
- With nobody in camp to feed, any food in the depots counts as enough.
- A save that already stood at the council is not sent back to newer chapters.
- The GDD gives behaviour, hardly any values: nearly all numbers are ours. They stand in
  the headers below, each with a test.

## Review of the first part

Six findings, all six right. Five are fixed: old saves at the council, a raid that arrives
after the camp made friends (it now turns back), free fighters for raiders from groups the
story made up, a worn water filter counted as new, blame for a death long after a scratch.
The sixth, in the map's file, is fixed too: guards at a post no longer keep scouts at home.

## Stand-ins for the art list

| What | Size | Today |
|---|---|---|
| Escape Craft, three looks: empty frame, with parts, finished | 4.2 x 4.2 m on the ground, 5.2 m high, 6.4 m with its antenna | Polar tank as hull, engine sphere as nose, station trusses and pillars, planks and logs as work stage |
| Launch Drive | about 45 x 33 x 33 cm (48 L) | a Polar generator on the ground, engine cone in the craft |
| Guidance Core | about 34 x 28 x 19 cm (18 L) | a DeepWater device, the same one in the craft |
| Cryo Cradle | about 80 x 35 x 20 cm folded (56 L) | an oxygen cylinder, the same one in the craft |
| Beacon Array | 3 x 3 m, 5 to 12 m high | pillar with an antenna and two radar dishes |
| Relay, holding pen, armory, power tap at the posts | 180, 220, 200, 300 cm | electronics bench, barricade, armory bench, Remnant power core |

Missing sounds: bolting a part in, the craft being fuelled, the voice that answers.

## Open

- Nothing lifts off and no ship lands. An ending is the page the colony writes.
- The parts lie in wrecks only. The sheet also names a Remnant Manufacturing Cell, which
  does not exist, and calls the parts fragile: nothing breaks them.
- Raiders come for the parts but do not carry them off yet.
- Hours skipped by sleeping do not run the power grid: no fuel is burned, no battery
  drains and the beacon's hours do not grow. So a slept night holds the beacon for free.
- No search region for the capital is drawn on the map.
- A party already fighting at the camp does not stop when its camp makes friends.

## Where

| What | File |
|---|---|
| Camps, trust, aid, newcomers | `QRCampRules.h`, `QRFactionCamp`, `QRCampEnvoy`, `QRNeighbourDirector`, `QRRefugee` |
| Barter | `QRTradeRules.h`, `QRCampTrade.cpp`, `QRParleyWidget`, `QRParleyTrade.cpp` |
| The capital's posts | `QROutpostRules.h`, `QRCapitalOutpost` |
| Beacon and grid | `QRPowerRules.h`, `QRPowerPiece` |
| Escape craft | `QREscapeRules.h`, `QREscapeCraft`, `Tools/EditorScripts/qr_append_escape_parts.py` |
| Chapters and endings | `QRStoryRules.h`, `QRStoryDirector`, `QRCodexWidget.cpp` |
| Tests | `camp_rules`, `trade_rules`, `outpost_rules`, `power_rules`, `escape_rules`, `story_rules` in `Tools/Tests` |

## Check in the editor

After pulling and building, run `qr_update.run()` once and restart the editor. Start a new
survival world. `QRGiveItem`, `QRUnlockTech` and `QRAdvanceTime` work in the console.

1. Walk to a camp that talks, press F, give something it is short of. Trust goes up.
   Trade one thing, save, load: shelf and trust are the same.
2. Kill the person at the gate, save, load the save from before: they stand there again.
3. Take in a group of newcomers, then turn one away. Morale moves both ways.
4. Clear a listening post and do the job at the relay. The message comes once, the post
   stays out of action after a load.
5. Put a relay between generator and bench, switch it off: the bench loses power at once.
6. `QRGiveItem REF_LAUNCH_DRIVE`: 34 kg, and it lies on the ground when dropped. Put it into
   a depot: the warning about raiders comes within ten seconds, once.
7. `QRUnlockTech TN_FLIGHT_T3`, place the Escape Craft. Under a roof and on a slope it must
   refuse, in the open it must stand on its feet.
8. Fit one part, walk off half way, come back, go on. Save and load in between. Try to take
   the craft apart: refused. Fit the other two from a sled and from the ground.
9. As a guest: open the journal, Places is filled. Fit a part; host and guest see the same
   percent.
10. With a save at the council: choose escape, spend the night away from the craft (the dawn
   does not count), then the next one beside it. The colony's record names the craft.
