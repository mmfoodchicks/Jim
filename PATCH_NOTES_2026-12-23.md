# Quiet Rift: Enigma | Patch 0.9 (23 December 2026, third list)

Everything since the last build you made in Unreal (`0099a3c3`, 18 December).

**Read this first:** nothing here has been built in Unreal or played yet. "Fixed" means fixed
in the code. All of it passes the offline compile check (586 files, 0 errors, also in the
shipping configuration) and 155 tests of the rules and tables. A second model has read it in
turns; what it found is fixed, or named in the reports as left. The offline check knows only the
parts of Unreal I described to it, so your first build may still turn up errors.

Contents: [New since the second list](#new-since-the-second-list) ·
[New since the first list](#new-since-the-first-list) ·
[1. What was fixed](#1-what-was-fixed-and-what-it-would-have-done) ·
[2. What was added](#2-what-was-added) · [3. What is left](#3-what-is-left)

---

# New since the second list

## Added

**The start and the story**
- **You wake inside the pod.** Pull the release, the lid flies off, you climb out. Open the
  kit, bandage the cut, find daylight. Then three flares go up: yours, the survivors', and one
  from the nearest camp. If you quit halfway you go on where you were.
- **The last night.** After the council has decided, a storm and a raid come together, and
  nobody sleeps through it.
- **32 notes, logs and orders to find** at wrecks, caves, posts and Remnant sites. Read them
  again in the journal.
- **New names and a full text edit.** Director Graeme Imrie, a new crew, the moon Semele. Every
  item has a description of its own now. All old lines beside the new ones:
  `Docs/Writing/TEXT_CHANGES_2026-12-23.md`.
- **The ship before the crash.** Eleven people to talk to, and fourteen stations that check what
  you do: sprint, jump, climb, crouch, lean, shoot, break a door. Until now the test passed itself.
- **You see the crash.** Climb into cradle 614 and the lid closes. A stone comes at the window, the
  ship breaks in two, and you fall for 99 seconds down to the trees. It was sound over a black
  screen before. The shapes are stand-ins. Hold Jump to skip it.

**You**
- **Easy, Normal, Hard,** chosen before a new game, changed in the pause menu.
- **Lie down with Z.** Crawl, be harder to see, shoot steadier.
- **Down in co-op.** A friend has three minutes to get you up (more on Easy, less on Hard). If everybody is down you wake a
  day or two later and the camp has paid for it.
- **Change any key, play with an Xbox controller.**
- **Spare magazines.** Fill them in the pack and a reload takes about 70 % of the time.
  Loading loose rounds takes longer than before.
- **A red arc** shows the side you were hit from.
- **A resin torch and a headlamp,** L to switch. Others see the light too.

**The land**
- **Eight caves you can walk into,** with ore, bad air and a roof that comes down if you dig too
  much. Timber frames hold it.
- **Country that is dangerous in good weather:** steam vents, ice, sinkholes with bad air, and
  iron ground where your map wanders.
- **Others get to the wrecks before you.** What lies open gets less as days pass. Locked rooms,
  keys and story parts stay.
- **Four new kinds of place:** a rover bay, a fallen comms relay, a pod bank and old camps
  somebody left. Open the relay and the land for 2 km around it is on everybody's map.
- **Plants that hurt and plants worth waiting for.** Thorns, knife-edged leaves, spores
  where you step, a pod that opens at sunset. Work gloves help.

**The camp**
- **Water.** Everybody needs three litres a day. Casks, rain catchers, porters with buckets, a
  cook who boils it.
- **Homes differ.** Roof, fire, lamp, room and bed make a home rough, plain, good or fine.
- **Camp fever,** a sickbed and a latrine.
- **People with character:** 25 traits, a trade from before the crash, and an opinion of what
  the camp does. Heads can be overwhelmed, vengeful, grieving, and six other things, each with
  something you can do about it.
- **A memorial** with the names of your dead, and a service.
- **Survivors to find** at far wrecks, and strangers who come because your camp does well.
- **Three small studies to choose from** instead of a fixed list.
- **Stairs, a ladder,** and walls of stone, steel and composite that take the place of the old
  one. The roof stays on.
- **Machines wear and stop.** An engineer looks after them if there are parts.
- **Supply runs between two depots.** A porter walks them with a sled, an animal or the new hand
  cart, and robbers know about it.
- **Eight crops** instead of two. A plant nobody knows can be sown as a trial bed, and the
  harvest tells you what it does to people.
- **A Seed Vault** to put seed by. Nobody eats from it and raiders pass it by.
- **110 of the 124 leader requests** can be asked now, 67 before. Drills, a change of guard, medics who
  fetch the right medicine, stock wishes on a depot.
- **A gun nest** for a guard and **a sentry turret** on the power grid.

**Other people**
- **Camps have people in them.** Guards on their round, a leader, and a fight if you want one.
  A camp can be driven out.
- **Director Imrie** stands in his camp. Make the capital angry and he sends his own guard. He
  can be killed, or taken and made to call them off.
- **They don't stay as they were.** The capital mans its empty posts one by one and takes lost
  ones back, unless you burn them out. Hungry camps move in with a neighbour, beaten raiders
  leave, crowded camps split.
- **Raiders give up** when they are hurt and alone. Send them home, hold them, ask them things,
  or win them over.

**Saving and screens**
- The last eight autosaves are kept and listed in the main menu.
- Esc closes the top screen only. Tame animals can be given a name.

## Fixed

| What was wrong | What you would have seen |
|---|---|
| The way into a house that stands at an angle was not found | One cabin in twenty has an owner who sleeps outside |
| One lonely animal near the camp counted as a raid | Everybody drops their work and hides, morale falls |
| People far out in a storm had nowhere to run to | They stand in acid rain |
| The dog charged a hunter behind a wall again and again | Every 24 seconds, until the hunter leaves |
| Contracts of other camps and orders before the Root Cause trip got lost in a load | The work is done, nobody pays |
| A dead or held player could still act | You eat, build and trade while you lie there |
| Bad air hurt without a word | You die in a cave and don't know of what |
| Esc closed several screens, and some opened behind others | You press a key and nothing seems to happen |
| Deleting a save left its autosaves behind | A deleted world is still in the list |
| The Concordat's anger was counted and nobody read the number | You can do what you like to them |
| The test map's script tipped the big rocks over where it should have turned them | Boulders standing on edge or on their heads |
| Both rows of cradles on the ship were closed walls | Nobody can walk up to the front of cradle 614 |
| "Put two of the capital's posts out of action" counted posts nobody mans any more | Once Imrie is gone those posts stay empty, and you can never finish it |
| The eating station on the ship wanted you hungry | You eat the ration on a full stomach and it does not count |
| The journal named the default keys | You have moved a key, and the journal tells you the old one |

**Caught in the new code before it reached you**

| What was wrong | What you would have seen |
|---|---|
| The staged load forgot the difficulty you had chosen | You play on Hard, load, and it is Normal |
| Porters filled a bucket in 150 seconds wherever the water was | A camp 200 m from a pool never gets ahead of its thirst, or water arrives that nobody carried |
| A supply run stood still while you slept | You sleep a night, and the porter is where they were in the evening |
| Days that pass after everybody falls also emptied your starting wreck | You wake up and your own first camp has been picked clean |
| The people of a camp appeared one after another when you were already standing in it | You walk into an empty camp and it fills up around you |
| Imrie said "my guard is getting ready" with nobody left to send | A threat, and then nothing |
| The key that gave up on the ground was read while still held | You press Use as you fall, and you have given up before you know you are down |
| While you chose a new key, the controller also moved the menu | The key you wanted goes to another line |
| The launch tube in the crash scene was 3 m long, and the pod falls 200 m through it | A second of tube, then the underside of the ship's map |
| Skipping the ship during the crash scene left a red frame or grey cloud on the screen | Seven seconds of black with a frame hanging in it |
| Pack and journal opened over the crash scene | Your backpack lies across the window while the ship breaks up |
| A head could ask you to walk with a supply run too short to count | The request stays open for good |

---

# New since the first list

## Added

- **People find their way.** Villagers walk round walls, rocks and whole camps, and through
  doors and gates. In dust, acid rain or ash they go under a roof. In fog everybody sees less.
- **A dog that defends you.** It guards you or a spot, goes for hunters and raiders, and is
  knocked down instead of killed.
- **Hunters that pick off somebody alone,** guards who shoot at them, and Trench Diggers that
  dig through a wall.
- **Rough, good and match rounds.** Rough ones are cheap, dirty and jam. Match rounds are
  tighter and reach further. T changes the kind.
- **Power that runs while you sleep.** Panels and wind spires want open sky, and crouch + F on
  a power piece shows every grid on one sheet.
- **24 contracts of other camps,** asked for at the gate, by couriers or by your own people,
  and paid from that camp's real shelf.
- **A fourth ending, Root Cause:** hold up to three Remnant sites at once, in one of three ways.
- **People who leave together.** They tell you days ahead, you can talk them out of it, and if
  not they build a camp of their own nearby. A colony with nobody left gets its last page.
- **A character creator** before a new game, and a Wash Stand to change your look later.
- **A small map on the screen,** late in the game: the Map Eyepiece.
- **Sleeping together in co-op.** With danger near, getting something out of your pack takes
  two to three seconds.
- **An edge to the world:** dust and wind that get worse until you turn round.

## Fixed

| What was wrong | What you would have seen |
|---|---|
| Walking off the edge of the ground had no net under it | Minutes of falling, then your character is deleted with everything in the pack |
| The game saved every five minutes, fight or not | Saved a second before you die, and the backup soon after it. Autosave waits for a calm moment now |
| A step was lifted 45 cm in a doorway 2.2 m high | A colonist who sleeps in a cabin never comes out of it again |
| Any wall ended a colonist's walk | In a camp with a palisade the work stops |
| "On the way to bed" counted as asleep, and doors stay shut for sleepers | People stand outside their own cabin all night |
| A door asked how fast somebody was running, and that number is always zero for villagers | In a raid they run to hide and the door stays shut in their face |
| Raiders and guards saw as far in ice fog as on a clear day | Weather is no cover, for you or for them |
| Hunters looked for players only | They walk past your colonists as if nobody was there |
| Raiders could not hurt animals | They swing at the dog or your mount for ever and nothing happens |
| A pen without a lamp at dusk was far too much for a caught animal | Every animal you catch in the evening is gone by midnight |
| An animal at your trough still belonged to its herd | It walks off with the others before you can shut the gate |
| A whistled mount behind a wall had no other way | It walks against the wall until you fetch it |
| After a long sleep a herd was moved in one line | It marches straight through your camp |
| Axe strokes and half-done butchering were forgotten | A tree you chopped half through is whole again when you come back. What was left on a body is gone after a load |
| A quest gave 13 real minutes for a walk of up to 6 km | You bring the stranger along, and it ends on the way as if you had left them |
| Any animal of a quest that died near you counted as killed by you | A predator kills the dray you just treated, and the camp blames you |
| A load in the middle of a fight for a Remnant site forgot the attackers | The site is taken from you, and nothing says anybody is there |
| A cell that stood open only because you were inside was shut after a load | Locked in, with no way out |
| The prompt for a relay hid behind the one for studying | You have all the parts and never learn that you can build one |
| A slept night cost no fuel | You hold the rescue beacon for free by going to bed |
| A generator taken down lost its fuel | Move it and the fuel is gone |
| An EMP arrow that did nothing still counted as a hit | Waste one, and the next one there may fail as well |
| What a craft was really paid with was not saved | Pay with a stand-in, load, cancel, and you get other materials back than you gave |
| The host built the woods round the host only | A guest far away finds nothing to pick, and is pulled back from trees that are not there for the host |
| A guest's sprint was not agreed with the host | You run, and are pulled back every few steps |
| A guest's repeated or late request was carried out twice, or not at all | Items double or vanish on a bad connection |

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
- All 30 story missions, with four endings to choose from: stay, rescue by beacon, leave in a
  craft you build, or Root Cause.

**Co-op and tools**
- Host and join by IP from the main menu. Each guest's character is saved.
- One button in the editor (`qr_update.py`) for all data, items and art.
- An offline check that type-checks the whole game without Unreal. It has already stopped two
  breaks you would have met in Visual Studio.

The full numbers and a play-test list for each part are in `Audits/2026-12-22`.

---

# 3. What is left

## Your first build, in this order

1. `git pull`. If git stops because of `DefaultEngine.ini`: `git stash`, pull, `git stash pop`.
   Then open the solution in Visual Studio and build. Paste me every error; most will be
   one-line fixes.
2. In the editor's Python console:
   `exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_update.py').read())`
   and then `run()`. Restart the editor.
3. Open `L_DevTest` and call `run(maps=True)`. It dresses the map, puts the starter village
   in again and builds the ship.
4. For the ship's sounds, once, in a normal command window:
   `python Tools\AudioScripts\qr_synth_prologue_sfx.py`

Then play, and look at these first, because everything else stands on them:

| | Look at | Should |
|---|---|---|
| 1 | Main menu, "Play prologue" off, New Survival Game | load, and wake you inside the pod |
| 2 | Lid, kit, bandage, flares | lead you out into daylight |
| 3 | Belt 1 to 9, a swing at a tree | swap in about a second, fell the tree once |
| 4 | A wreck | be solid; you can't walk through its hull |
| 5 | Villagers and animals | walk round things, and turn the way they walk |
| 6 | Talk to a villager with F | open the talk window; they can join |
| 7 | B, then a wall and a door | build, and people use the door |
| 8 | Sleep, save, quit, Continue | bring back the same day, camp and pack |
| 9 | "Play prologue" on, New Survival Game | run the ship from cradle to crash |

## Changed on 24 December

- **Raiders use the stairs.** A depot on an upper floor could be robbed from the room below, and a
  depot near a wall from outside. Now they need the stairs, and a wall has to be broken first.
- **Fewer strangers walk in:** one at a time, about half as often, and none once 16 people live with
  you. More of your people have to come from rescues and other camps.
- **Three missions have new titles:** The Printhead, People at the Edge of Camp, The Council.
- **The village you start with** has the names from your list.
- **1,898 damaged files of the downloaded packs** are whole again.

## Open

- Real terrain. This one needs Unreal to prove anything.
- 14 of the 124 leader requests, which ask for things the game doesn't have.
- Art, all of it with a stand-in today: [ART_NEEDED.md](ART_NEEDED.md).
- The ATLAS tablet, last.
- Your decisions: [DECISIONS_FOR_REVIEW.md](DECISIONS_FOR_REVIEW.md) lists what I chose for you.
