# 29 Co-op and saving

Backlog 7.1, 7.2, 7.3, 1.5 and 1.6, plus two findings from the review of the
workshop code (report 26). Written without Unreal: type-checked and rule-tested
offline, never built or played.

## The two review findings

Both were right and are fixed.

* **EMP arrows.** A second pulse on the same machine was counted as wasted
  against the first one even after the first had worn off. Worn-off pulses are
  now kept as long as a later one was judged against them (`QRField::Prune`).
* **A half-made item and its paid material.** What a running job had already
  taken was forgotten on load, so taking the job back gave nothing. It is saved
  now (`CraftPaid`, part of the open version 16).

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
* The host player's own clicks need no number: they are done on the spot.

**Numbered:** moves in the grid, splits, equipping, dropping, destroying, using
an item from the menu, using what is in the hand, everything done with F (loot,
depots, racks, plants, traps), orders on panels (depots, mounts' packs, trade,
crews, power), talking to villagers, crafting, gun parts, loading loose rounds.

**Not numbered, on purpose:** choosing or binding a belt slot and stepping
through it (only points at things), reload and tool swings (they have their own
clock and state on the host), placing and removing a building piece (the host
answers those already and refuses the same spot twice), map pins and the sled's
let-go (set something to a value; twice is the same).

## 2. Autosave (7.2)

Rule and test: `QRSaveNet/Public/QRAutosaveRules.h`, `Tools/Tests/autosave_rules.cpp`.

* Every 3 minutes (GDD; it was 5), but not within 20 seconds of a fight, 10 of
  a blow or 5 of an item changing hands, for anybody who plays.
* It looks again every second and saves as soon as it is calm. After a minute
  of waiting it says once: "The game will save itself when things are calm."
* After one more interval it saves anyway (GDD). That save does not replace the
  backup file, so the last calm state stays on the disk.
* Leaving, quitting and the pause menu's Save are as before: at once.

## 3. What guests were missing (7.3)

**Sprint.** Rule and test: `QRSurvival/Public/QRPaceRules.h`,
`Tools/Tests/pace_rules.cpp`. The guest's machine says how fast it goes, the
host goes along with it and says no only if its own count disagrees for a whole
second. Then the guest obeys at once. Before, both counted by themselves and
the guest was pulled back when they differed.

**Somebody was first.** A chest that was emptied, a plant that was picked or a
thing on the ground that was taken a moment earlier says "Somebody else was
first." instead of nothing.

**Trees and plants far from the host.** What is really missing is less than the
notes say. Ore, trees that can be felled and streamed plants already stand
round every player. Missing are the harvestable plants, boulders, branches and
fungi of the woods, and trunks to bump into: the host builds those woods only
round its own player.

* Written: a plant that was picked now also shrinks on a guest's own screen
  (`UQRPickedPlants`), also when the guest comes back later. Before it kept
  standing there, looking whole, with nothing to take.
* **Not in yet:** the host has to build the near woods round guests too. That is
  a small change to `QRCrashClearing.h/.cpp`, which is not this lane's file. It
  was tried in a copy of the source and type-checks there; the main session has
  the lines.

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
  are within 150 m of the bed.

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

## 6. Whose numbers

* **Design:** autosave 180 / 20 / 10 / 5 seconds and "save anyway after one
  interval", 2 to 3 seconds for deep storage, numbers on requests.
* **Ours:** 10 requests a second and 20 at once, 8 seconds of patience, the
  sprint's 1 and 1.5 seconds, the line after 60 seconds of waiting, when the
  pack is slow at all (60 m, 40 m, 10 s; the design would have it always),
  1.6 seconds of dark, 70 cm for "got up", 150 m for raiders.

## 7. Stand-ins

* No lying-down animation: the standing body is laid on its back.
* No animation and no sound of a hand in a pack: a bar and a line stand in.
* No sound for falling asleep and waking.

## 8. Open

* The lines for the woods round guests (section 3).
* The design keeps the last 8 autosaves in turn. There is one file and one
  backup today.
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
4. Guest: walk 500 m from the host, pick a fern and lift a stone (needs the
   lines of section 3). The plant shrinks on both screens.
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
