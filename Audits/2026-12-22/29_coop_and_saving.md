# 29 Co-op and saving

Backlog 7.1, 7.2, 7.3, 1.5 and 1.6, the last eight autosaves in turn, a walk
through every screen, and four findings from two reviews. Written without
Unreal: type-checked and rule-tested offline, never built or played.

## The four review findings

All were right and are fixed.

* **EMP arrows.** A second pulse on the same machine was counted as wasted
  against the first one even after the first had worn off. Worn-off pulses are
  now kept as long as a later one was judged against them (`QRField::Prune`).
* **A half-made item and its paid material.** What a running job had already
  taken was forgotten on load, so taking the job back gave nothing. It is saved
  now (`CraftPaid`, part of the open version 16).
* **The host's own numbers were never answered.** The host's own orders carry
  numbers too, but the answer only came by way of the network, which does not
  run on the host's machine. After 24 orders on panels the host, and everybody
  who plays alone, could give no more for 8 seconds at a time. The answer is
  now noted on the spot.
* **Lying down with an animal after you.** Nothing stopped you when an animal
  charged somebody from 12 to 40 m away; a moment later you were up again
  without a word. Now it is refused at once ("Something is after you. Nobody
  sleeps now."), and whoever is already lying down reads why they are up.

## 1. Requests carry a number (7.1)

Rule and test: `QRItems/Public/QRRequestRules.h`, `Tools/Tests/request_rules.cpp`.

Every request of a guest that moves, uses, makes or takes something carries the
next number. The host does numbers in order, each once. A number it has done
already does nothing. It answers every number, also the ones it refused, and
the answer travels with the inventory itself, so the guest's screen can never
show the answer without the goods or the other way round.

* What a guest has asked for goes pale until the answer is there. The same
  thing cannot be asked for twice meanwhile.
* No answer for 8 seconds: the thing can be asked for again.
* "Destroy" is refused if the stack changed since the guest looked at it.
* More than 10 requests a second for longer than a moment (20 at once are fine)
  are not done. The guest is told, and nothing is lost.
* The host player's own clicks are done on the spot. The orders on panels take
  the same road as a guest's and are answered at once.

**Numbered:** moves in the grid, splits, equipping, dropping, destroying, using
an item from the menu, using what is in the hand, everything done with F (loot,
depots, racks, plants, traps), orders on panels (depots, mounts' packs, trade,
crews, power), talking to villagers, crafting, gun parts, loading loose rounds.

**Not numbered, on purpose:** choosing or binding a belt slot and stepping
through it (only points at things), reload and tool swings (they have their own
clock and state on the host), placing and removing a building piece (the host
answers those already and refuses the same spot twice), map pins and the sled's
let-go (set something to a value; twice is the same).

## 2. Saving (7.2)

Rules and tests: `QRSaveNet/Public/QRAutosaveRules.h` (when) and
`QRSaveShelf.h` (where), `Tools/Tests/autosave_rules.cpp`, `save_shelf.cpp`.

**When the game saves itself**

* Every 3 minutes (GDD; it was 5), but not within 20 seconds of a fight, 10 of
  a blow or 5 of an item changing hands, for anybody who plays.
* It looks again every second and saves as soon as it is calm. After a minute
  of waiting it says once: "The game will save itself when things are calm."
* After one more interval it saves anyway (GDD). The calm autosaves before it
  are still there.

**Where it goes**

* The last eight autosaves are kept (GDD), in `QuickSave_auto1` to
  `QuickSave_auto8`. Each new one takes the place of the oldest, or of one that
  cannot be read.
* Leaving, quitting and the pause menu's Save write at once, to their own file
  as before: `QuickSave`, with the copy `QuickSave_bak`. No autosave touches it.
* **Continue** takes the newest file of them all that is whole. If one turns out
  to be broken it is passed over and the next older one is loaded. Only when
  none can be read does the game say so.
* The main menu says what Continue will load ("DAY 12, 14:05, WET BASINS").
  **Older saves** under it opens a list, newest first: day, time and place, and
  below that the kind of save and the date. A save from another world says
  "another expedition". Click one to load it.
* Files that cannot be read are counted at the end of the list. They block
  nothing, and a later save takes their place.
* Saves from before this change load as they did. They count as older than any
  new one and show the day alone.

**How it knows without loading everything.** Behind each file stands one short
label: a running number, day, hour, place, world, and a check sum over the
file. The menu reads only that. The running number decides what is newest, not
the computer's clock, which can be wrong. A game loaded from an older save goes
on counting from the highest number, so its next save is the newest again.

## 3. What guests were missing (7.3)

**Sprint.** Rule and test: `QRSurvival/Public/QRPaceRules.h`,
`Tools/Tests/pace_rules.cpp`. The guest's machine says how fast it goes, the
host goes along with it and says no only if its own count disagrees for a whole
second. Then the guest obeys at once. Before, both counted by themselves and
the guest was pulled back when they differed.

**Somebody was first.** A chest that was emptied, a plant that was picked or a
thing on the ground that was taken a moment earlier says "Somebody else was
first." instead of nothing.

**Trees and plants far from the host.** Ore, trees that can be felled and
streamed plants already stood round every player. The harvestable plants,
boulders, branches and fungi of the woods, and trunks to bump into, stood only
round the host. Now the host builds the nearest woods round every guest too
(`QRCrashClearing`).

A plant that was picked now also shrinks on a guest's own screen
(`UQRPickedPlants`), also when the guest comes back later. Before, it kept
standing there, looking whole, with nothing to take.

## 4. Sleeping together (1.5)

Rule and test: `QRNightRules.h`, `Tools/Tests/night_rules.cpp`. Host side:
`UQRNightDirector`.

* F at a shelter or bedroll shows what the hours cost, F again lies down. Your
  eyes go down to the ground; the others see you lie there.
* Every screen says who wants to sleep and who is waited for. The others lie
  down too, or press **Y** to let the time pass while they stay up. At least one
  has to lie down.
* When everybody is in, it goes dark for a moment and it is morning. By day it
  is the usual short rest.
* Moving, shooting, Y or F at the shelter gets you up; then you are waited for
  again. If anybody who is in on it is hurt, everybody is up and the screen says
  who was hurt. That also goes for the moment when it is already dark.
* Everybody pays the food and water of those hours. Whoever cannot is told why
  when they lie down or agree, and once more before it goes dark. Sleepers rest
  and heal; whoever stayed up is tired.
* The dead are not waited for, and neither is somebody whose world still loads.
* Alone it works as before, at once. New for both: nobody sleeps while raiders
  are within 150 m of the bed or while something is after you.

## 5. Reaching into the pack (1.6)

Rule and test: `QRItems/Public/QRReachRules.h`, `Tools/Tests/reach_rules.cpp`.

* Hands, belt slots with things from pockets or the rig, and worn things are at
  once. Out of the pack on your back it takes 2 seconds (small pack) to 3 (the
  largest), as the design says for deep storage.
* Only when it matters: raiders within 60 m, an animal that is after somebody
  within 40 m, or a blow in the last 10 seconds. Otherwise the pack is at once
  too. Never in creative.
* A gold bar above the belt shows it. A blow breaks it off ("Hit. Still in the
  pack: ..."), and so do a swing, a shot or choosing something else. The thing
  stays in the pack and what was in the hand stays there.
* A gun reloads from the rig at once. If the only rounds are in the pack, they
  are got out first.

## 6. Every screen, read as a player would use it

Read in the source for 1280x720 and 2560x1440, not seen on a monitor. All
panels are drawn to one size and scaled to fit the window, so what fits at one
size fits at the other. What was wrong and is fixed:

* **Esc closes the top screen only.** One list now knows every open screen and
  its order. Esc closes the last one; with nothing open it brings the pause
  menu. Before, the talk with another camp, the mission sheet, the power sheet,
  the name sheet and the creator were not known: the pack could open over them,
  and closing it left them standing there without a mouse.
* **No screen opens behind another.** The pack may open on top of a bench or a
  talk, and the journal on top of anything but the pause menu; Esc then goes
  back one at a time. Map, build list, item browser and hand crafting open only
  when nothing else is. F closes the screens that F opened and nothing else;
  before, it could pick things up behind the pack. G no longer drops what
  you hold while a screen is open.
* **Pause in co-op.** Only a game played alone stops. Before, the host's pause
  menu froze everybody, and a guest's second Esc put a second menu on the first.
* **Bench and research** close when you are carried off, walk away or the bench
  is taken apart. Before, they stayed open and refused every click.
* **Prompts and messages** in the middle of the screen were tiny at 1440p and
  ran out of the picture when long. They grow with the screen, wrap, and stay
  clear of the mission panel.
* **Item browser in a Creative game.** A guest saw belt buttons that only
  worked for the host. They work for everybody now; the host still decides, so
  it only happens in a Creative game.
* **Main menu:** Esc folds up the list of saves or the join box; long names on
  the buttons wrap.

Checked and right as they were: long lists scroll everywhere; the death screen
closes what was open and gives the mouse and the controls back on waking; Save
in the pause menu is off for guests and says "Only the host can save." There is
no knocked-down state for players, only for the dog.

## 7. Whose numbers

* **Design:** autosave 180 / 20 / 10 / 5 seconds and "save anyway after one
  interval", eight autosaves in turn, 2 to 3 seconds for deep storage, numbers
  on requests.
* **Ours:** 10 requests a second and 20 at once, 8 seconds of patience, the
  sprint's 1 and 1.5 seconds, the line after 60 seconds of waiting, when the
  pack is slow at all (60 m, 40 m, 10 s; the design would have it always),
  1.6 seconds of dark, 70 cm for "got up", 150 m for raiders. The quick save as
  a ninth file beside the eight, what the list shows, text in the middle of the
  screen 1.8 times as large at 1440p as at 720p, 8 m to a bench (6 and 2 for a
  guest's delay).

## 8. Stand-ins and open points

Stand-ins:

* No lying-down animation: the standing body is laid on its back.
* No animation and no sound of a hand in a pack: a bar and a line stand in.
* No sound for falling asleep and waking.
* The list of saves has no pictures; the design does not ask for any.

Open:

* The list of saves is in the main menu only. The pause menu loads nothing.
* A new expedition does not get its own set of files. Its autosaves take the
  places of the old one's, oldest first, and its first quick save replaces the
  old quick save. The menu says so before it starts.
* A save cannot be deleted or named in the game.
* A save written by a newer build counts as one that cannot be read, so an
  older build may write over it.
* Saves live on the host's machine. Guests have none of their own.
* A runner's breath is counted on the guest's machine. The host only checks
  that it could be true.
* An autosave in the middle of a fight can still happen if the fight lasts
  longer than 3 minutes; that is the design's rule.
* On a guest's screen a plant that has grown back stays small until somebody is
  within 8 m of it.
* Somebody who is away from the keyboard holds up the night. Nobody can be
  overruled.
* Colonists do not go to bed because the players do; they follow the clock.

## 9. Play test, two players

1. Guest: drag things round the grid quickly, split a stack, equip a pack. Each
   goes pale for a moment and then sits where it was put. Nothing doubles.
2. Both open the same chest; the host empties it, the guest presses F after.
   The guest reads "Somebody else was first."
3. Guest: run until out of breath, with and without a full pack. No rubber
   band. Then overload the pack: it slows down once, without jumping.
4. Guest: walk 500 m from the host, pick a fern and lift a stone. The plant
   shrinks on both screens.
5. With no danger near, take a thing out of the pack: at once. With raiders in
   sight: the gold bar, 2 to 3 seconds.
6. Let somebody hit you while the bar runs: it stops, the thing stays in the pack.
7. Empty the rig of rounds, keep some in the pack, reload under fire: first the
   bar, then the reload.
8. Shoot at something every few seconds for more than 3 minutes: the line about
   saving comes once, after about a minute; "Saved." comes when it is calm.
9. Quit in the middle of a fight and load: you are where you were.
10. At night one lies down: both screens say who is waited for. The other
    presses Y: dark, then dawn on both screens, food and water down on both.
11. The same, but the waiting one is hurt by a fall before pressing Y: nothing
    ends. Hurt after pressing Y: everybody is up, with the name.
12. Alone: rest at a shelter by day and by night, as before.

## 10. Play test, saves and screens

1. Play 10 minutes in peace, quit to the menu. The line over Continue shows day,
   time and place. Older saves lists the quick save and about three autosaves.
2. Load the oldest in the list: you are back at that hour and place. Wait for
   the next autosave, quit: that one is on top.
3. Play past eight autosaves: there are never more than `_auto1` to `_auto8` in
   `Saved/SaveGames`.
4. Close the game, open the newest file in a text editor, delete half of it,
   save. The list counts one file that cannot be read; Continue loads the next.
5. Put a save from an older build in the folder alone: Continue loads it.
6. Alone: click more than 24 orders on a depot in a few seconds. All are done.
7. Let an animal charge you from about 30 m and press F twice at a bedroll: the
   line says why you cannot sleep.
8. With each of these open press I, K, M, B, Tab, F and G, then Esc: pack,
   bench, depot, settlement, talk, talk with a camp, power sheet, mission sheet,
   map, journal, creator. The pack or the journal may open on top, nothing opens
   behind, nothing is dropped, each Esc closes one, and after the last the mouse
   steers the view again.
9. Pause, open Settings, Esc: back in the pause menu. Esc: back in the game.
10. Die with the pack open. On waking no screen is open and you can walk.
11. Two players: the host pauses. The guest walks on. The guest presses Esc
    twice: menu, then game. Creative: the guest puts an item on the belt.
12. At 1280x720 and at 2560x1440 look at a long prompt (a locked wreck room) and
    a long message: whole words, readable, not over the mission panel.
