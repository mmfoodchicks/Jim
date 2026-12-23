# Quiet Rift: Enigma | Patch 0.8, so far (23 December 2026)

Everything since the last build you made in Unreal (`0099a3c3`, 18 December), up to
commit `e7c7124c` and one door fix after it.

**Read this first:** all of it passes the offline compile check (483 files, 0 errors)
and 107 rule tests. None of it has been built in Unreal or played yet. "Fixed" means
fixed in the code.

Contents: [1. What was fixed](#1-what-was-fixed-and-what-it-would-have-done) ·
[2. What was added](#2-what-was-added) · [3. Still broken](#3-found-but-not-fixed-yet) ·
[4. Being built now](#4-being-built-now)

---

# 1. What was fixed, and what it would have done

## Would have cost you a save or a whole playthrough

| What was wrong | What you would have seen |
|---|---|
| The world clock lost precision as it grew | On game day 109 (about 36 hours of play at 144 fps) the sun stops for good. No nights, no new days, no meals. The stopped clock is saved, so that save stays frozen |
| There was one save file, written over in place | A crash or power cut during a save and the save is gone. There is a backup now, and a file that was cut short is recognised instead of loading as half a world |
| Death did not take your controls away | Press Space while dead and your body drops out of the world. No respawn, ever |
| Quitting on the death screen saved nothing | Everything since the last autosave is lost |
| Raiders could steal the Escape Craft's parts | Each part exists once per world. One raid could close the Escape ending for good |
| A wreck on steep ground could come up without its locked room | A ship part missing from that world, so again no Escape ending |
| An elite animal you fed once counted as taken | You walk away, and it is gone from that world for ever |
| Death on the prologue ship had no respawn | A fall in the first ten minutes and you are stuck there |

## What you reported yourself

| What was wrong | What you kept seeing |
|---|---|
| The walk came from speed alone, not from where the body faces | Animals, villagers and the dog walk forwards while they move backwards |
| A chase that gained no ground never ended | A predator follows you into the water, and sways on the spot once you are away |
| The wreck models came in without their collision hulls | You walk through the pods and the torn hull. This one also needs `qr_update.py` in the editor |

## Did not work at all in the build you have

| What was wrong | What you would have seen |
|---|---|
| Health never came back | Every scratch is permanent until you find medicine |
| Broken bones never healed and no cure could be made | One bad landing slows you for the rest of the game |
| Food lasted 8 days and water 5 | No pressure to eat or drink. It is about 3 and 1.5 now |
| Dying refilled food and water | A starving player is better off dead |
| No key reached taming or riding, and a Courser noticed you long before you were close | Mounts exist and nobody can ever have one |
| A late feeding rolled the daily chance of failure every frame | Feed an animal a few hours late and all taming progress is gone within seconds |
| The big map had one animal per 2 km² | You walk for kilometres and meet nothing |
| Hunters noticed you only at 3 to 5 m | Predators are no danger |
| Every weapon could jam, bows and clubs too, and a jammed or empty gun said nothing | You click and nothing happens, with no reason given |
| Swords, clubs and spears fired like guns. Tools passed through raiders | An instant hit with no swing. An axe does nothing to a raider |
| Building took materials from your pack only | A wall is three logs and a log fills three cells, so most pieces cannot be built. Depots pay now |
| Loading a game rearranged your pack | Things sit in other cells, and in a full pack some land in "needs space", which blocks picking anything up |
| Armour or a pack held in your hands could not be put on | You drop it and pick it up again with free pockets, or never wear it |
| A click beside an open menu reached the game | You close a menu and find the gun fired or the food eaten |
| Things on a cabin floor were loaded before the cabin | After Continue they lie under the floor, out of reach |
| The leader's cry for food was dropped while three missions ran | The camp starves and nobody tells you |
| Each colonist's morale was lost on every load | Load a save and everybody feels the same again |
| Colony studies could not be bought and did nothing | A whole page of research with no effect |
| The scope's lines were never hidden | A green cross in the middle of the screen all game |

## Co-op: what a guest would have had

| What was wrong | What the guest would have seen |
|---|---|
| Building, crafting and research ran on the host's machine only | "Only the host can build." and buttons that do nothing |
| Guests started at the map's default point | Alone, far from the crash site |
| A guest's death never reached the guest | Dead for everybody else, still walking around on their own screen |
| The clock was not sent to guests | A sun that never moves |
| Trees, ore and water appeared around the host only | Walk away from the host and there is nothing to gather |
| The world seed was not sent to guests | Other rocks and trees than the host has, and those block the way |
| Moves in the inventory changed the guest's own screen only | Things jump back, or are not where they were put |
| An animal's death was not shown to guests | It freezes upright and still blocks the way |
| Notices went to the host only | No message for a reload, a refused pickup, food or medicine |
| Raiders looked for the host only | Stand in the middle of a raid and nobody touches you |
| Two players at one bench shared one payer | Whoever opened it last pays for everything and gets everything |

## Caught in the new code before it reached you

| What was wrong | What you would have seen |
|---|---|
| A roast forgot what it was made of | One campfire switches off the whole poison system |
| Poison and parasites were not saved, and sleep cured them | Eat anything, quit to the menu or take a nap, and you are healthy |
| Half the camp was served the same unknown meat at dawn | A strong poison takes them all down to 10 health on the same morning. One person tastes it first now |
| Raiders at a wall turned to anybody behind it | Stand two metres behind any wall and no raid ever gets in |
| A save during a raid forgot the raiders' sacks | Food and kits gone, with no raiders and no report |
| Goods a camp stole never reached its shelf | The report says "it is at their camp now", and it can never be bought back |
| Taking a militia kit and hanging it back filled an empty one | 15 free rounds each time, for ever |
| Weapon racks came up empty in saves from before this patch | Load the save you have now, and at the next raid nobody finds a weapon |
| Doors opened for people asleep beside them, and stayed open while anybody stood near | The cabin door stands open all night, and in a raid the raiders walk in |
| Safe rooms kept their spoiled food | After some weeks there is no room for fresh food, and people hide in there with nothing to eat |
| The cook planned three meals and could pay for one | Two cooks stand at their fires for ever |
| A head sent an idle miner to gather, then straight back | The same two messages to everybody every few hours, and no work done |
| A camp you made friends with did not call its raiders back | You hand over food, they say thanks, and attack you a few hours later |
| Guards at the capital's posts counted as a raid on your camp | While one player looks at a post, no scout at home will leave |
| Strangers who found nobody to talk to joined the raiders | Two or three free fighters for them every half hour while that story chapter waits |
| Holding up a sword stopped bullets | 40 % less damage from guns up close |
| Putting a jammed gun away while clearing it | You shoot with empty hands, and the gun loses no rounds |
| A herd's milk was rolled again when you came back | Walk round the hill and four in ten can be milked again |
| An animal fed once and left was never put to sleep | It stands there for the rest of the session. The more you give up on, the slower the game |
| A pack animal's load forgot wear, water and rounds | A worn axe comes back new, a full canteen comes back empty |
| Night hunters looked for a camp that did not exist | Attacked at the crash site on the second or third night, with nothing built |
| Picks counted as axes ("Pickaxe" contains "axe") | "Timber!" on a boulder, and the rock is empty in one go |
| Two players at one Map Board had different maps | You both look at it and see other places |

---

# 2. What was added

**You and your gear**
- Quick-access bar that holds your real items, a visible swap of about a second, and tools
  you swing at the tree, the rock or the raider.
- Aiming down the gun's own sights, with weight, sway and scopes. Blades and shields guard.
- Nine gun parts that change how a gun handles. Eleven kinds of arrow, among them fire,
  poison, smoke, EMP and frost.
- Breath and load, vaulting, footsteps by ground, a stance figure and a noise bar.
- Every item's weight, size and stack in one table you can edit.

**Survival**
- Each world decides which plants and animals are poisonous, and how. Taste, study or test
  them. Four sicknesses, each with its own cure. A drying rack, sealed crate and cold store.
- Six kinds of storm with signs two game hours before. Any roof helps.
- Animals are butchered stroke by stroke, and every part has a use.

**The world**
- Twelve new animals, six elite animals and an elite plant deep in the map, and five kinds
  of herd that walk from pasture to pasture.
- Pens, stables, feeding, breeding, milk and eggs. Mounts with saddle, packs and armour.
  Whistle on H.
- Hunters that come to a loud, bright camp at night.
- 20 locked rooms in nine wrecks: pry, cut, power or climb, with bad air, cold or
  radiation behind some of the doors.
- Four Remnant sites in every world that sleep, wake and fight back, and a trail of leads
  to the capital.
- A paper map on M that shows only where you have been. A Map Board, and scouts you send out.

**The camp**
- People who tire, make mistakes, refuse, and leave if it goes badly for long. Cooks,
  hunters, engineers and researchers who do real work.
- Watch post, safe room, rally point, ammunition locker and gate. Raiders come for
  something, break in, steal it and run, and you get a report.
- Electric power: generator, solar, wind, batteries, lamps, heaters, and what happens when
  it is not enough.
- Fires and forges burn fuel. Crops show how they grow and what is wrong with them.
- Two new stations, and four benches where you can take things apart.

**Other people and the story**
- Camps with somebody at the gate to talk and barter with, and trust you win or lose.
- People from failing camps who ask to stay. Posts around the capital that you can knock out.
- 25 side quests where the answer costs something, and 12 kinds of work the camp really needs.
- All 30 story missions, with three endings: stay, rescue by beacon, or leave in a craft you
  build.

**Co-op and tools**
- Host and join by IP from the main menu. Each guest's character is saved.
- One button in the editor (`qr_update.py`) for all data, items and art.
- An offline check that type-checks the whole game without Unreal. It has already stopped two
  breaks you would have met in Visual Studio.

The full numbers and a play-test list for each part are in `Audits/2026-12-22`.

---

# 3. Found, but not fixed yet

| What is wrong | What you would see |
|---|---|
| An EMP arrow that did nothing still counts as a hit | Waste one on a spot that is still immune and the next one there may fail as well |
| What a craft was really paid with is not saved | Pay with a stand-in material, save, load, cancel, and you get the usual material back instead |

---

# 4. Being built now

- Ammunition quality, and power that runs on while you sleep.
- 24 contracts of other camps.
- The fourth ending, Root Cause, and after it groups that break away and what remains when a
  camp dies.
- Co-op safety: nothing doubled or lost on a bad connection, sleeping together, no autosave in
  the middle of a fight.
- A character creator, and a small map on the screen late in the game.
- A dog that defends you, and an edge to the world.
- Reviews of the missions, Remnant sites, pens and herds.

After that: the full escape-pod scene and real terrain, then the art.
