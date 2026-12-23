# 13. The player, the inventory and guests

A review from 2026-12-22 and the loose ends closed on 2026-12-23.
Nothing here was built in Unreal or played.

# Part 1. Review (2026-12-22)

Read as it stands at `fa745c22`: inventory, item instances, item catalog, character
(main, Motion, Use, Tools), hotbar, grid screen, world items, loot containers,
vault, input defaults, the HUD widgets and the engine-free rules. Each of the
eight scenarios was walked as host and as guest.

Checks run after the edits:
`Tools/CompileCheck/check.py` on the whole game (376 files, 0 errors) and
all 68 standalone tests (0 failed). No rule header changed, so no test was added.
Nothing is committed.

Files changed: `QRCharacter.cpp`, `QRCharacterMotion.cpp`, `QRHotbarComponent.cpp`,
`QRInventoryGridWidget.cpp`, `QRInventoryComponent.h/.cpp`, and one file outside
the list I was given: `QRSaveNet/Private/QRSaveSnapshotLibrary.cpp` (fix 2 cannot
be made anywhere else). No save data changed; save version stays 16.
`Tools/CompileCheck/check.py` shows as modified in the tree; that is not mine.

## Fixed

Paths are under `QuietRiftEnigma/Source/`.

1. **Dead players kept their keys; Space could end the game for them.**
   `QuietRiftEnigma/Private/QRCharacter.cpp:3083` and `:3132`, `QRCharacterMotion.cpp:169`.
   Death switched off the controller's input, which leaves every key bound on
   the pawn live. A dead body has no capsule collision, so Space (jump or
   vault) dropped it through the ground and out of the world; the pawn was
   destroyed and the respawn timer found nobody: no respawn, ever. A dead host
   could also pick up, drop, shoot and open the inventory.
   Fix: the death screen now switches off the pawn's own input after letting go
   of fire, sprint, lean and aim (their release would never arrive, so full-auto
   or a tool swing would have resumed on respawn); respawn switches it back on
   (not while the world-build hold still owns it). Jump also refuses while dead.

2. **Loading a game rearranged the pack.**
   `QRSaveNet/Private/QRSaveSnapshotLibrary.cpp:201`.
   Saved cells were replayed with `TryMoveItem`, which also auto-places every
   item still waiting. After the first item, the rest were dropped into the
   first free cells, often cells a later item had saved; that item then lost
   its place. The player saw a different layout after every load, and in a
   tight pack could find items in the "needs space" tray, which blocks pickups.
   Fix: `TryPlaceItemAt` (places only that item). The existing last pass still
   auto-places anything whose saved cells are invalid.

3. **Armour or a pack carried in the hands could not be put on.**
   `QuietRiftEnigma/Private/QRInventoryGridWidget.cpp:632`, `:1155`, `:673`.
   The bare body has 4x1 pockets. Chest armour, or a pack picked up with full
   pockets, goes to the hands. From there the menu offered only Remove (no
   cells: refused) and Drop, and it could not be dragged (only loose items
   drag). The only way to wear it was to drop it and pick it up with free cells.
   Fix: its menu has a "Wear" row, and clicking the matching empty slot wears
   what is in the hands. The refusal text now says so.

4. **A click on an open menu fired the gun or ate the food in hand.**
   `QRCharacter.cpp:1153` (LMB), `:2441` (RMB).
   Menus use Game-and-UI input, so a click that no widget takes falls through
   to the pawn. With the inventory open, a left click beside the panel fired or
   swung, and a right click used the held item (food eaten, bandage spent).
   Fix: both presses are ignored while a menu or the cursor is up. Releases
   still pass.

5. **Aim or lean stuck after opening a menu.** `QRCharacter.cpp:801`.
   Opening a menu with RMB or Q/E held can swallow the release; the player came
   back zoomed in or leaning with no key down. Fix: while a menu is open the
   local pawn lets go of aim and lean.

6. **Guest pressing G with a build piece in hand (creative).**
   `QRCharacter.cpp:2080`, `:2183`.
   The request went to the server, which entered build mode and opened the
   build menu on the host's copy of the guest's pawn. The guest saw nothing.
   Fix: the guest's own machine enters build mode; the server does nothing for
   a pawn it does not play.

7. **Refusals without a reason.**
   - `QRCharacter.cpp:1566`: a pickup refused because something carried still
     waits for cells said "No room for the X" with free cells in plain sight.
     It now says something carried needs space first.
   - `QRHotbarComponent.cpp:585`: dropping a worn pack or armour that cannot
     come off was silent (a deny sound for the host, nothing for a guest). The
     server now sends the reason to the player concerned.
   - `QRItems/Private/QRInventoryComponent.cpp:997`, `:1051`, `:655` (+ header
     `:432`): a guest's take-off, wear and pack-swap requests always answered
     "yes" on the guest's screen, then the server refused in silence (confirm
     sound, nothing happens). The guest's screen now runs the same room check
     the server runs (`CanTakeOff`, `ChangeContainer(..., bPlanOnly)`), so the
     guest gets the host's "no room" text. The server still decides.

## Found and left

- **Held-item placement (not mine to edit):** nothing new beyond the known
  "items float, `ArmsMesh` has no mesh". I did not review the placement maths.
- **Guest sprint can rubber-band.** The guest decides to sprint locally;
  `Server_SetSprinting` refuses in silence if the server's `CanSprint` says no
  (load or breath differ for a moment). The guest then runs at sprint speed
  while the server moves them at walk speed until the two agree. Needs a
  replicated "sprint allowed" or a client correction RPC: more than a small fix.
- **A guest's failed move, split or equip-to-hand** is still silent in the
  rare case where the guest's view was stale (two requests in flight). The
  screen corrects itself on the next replication; no item is lost.
- **Two guests, one ground item / one loot stack:** the server serves the
  first; the second gets nothing and no message. Not a loss or a duplicate.
- **Guest HUD creation, the world-build hold on a guest, and server checks for
  the dead:** closed on 2026-12-23, see part 2.
- **Dropping worn armour needs room to take it off first** (cells or free
  hands), although it is leaving anyway. Now it says why; the rule is unchanged.
- **Partial reloads** are not saved. (Half-chopped trees are, since 2026-12-23.)
- **Unread:** the inspect popup of the grid screen and `UpdateInteractPrompt`.

Checked and found right: pickup and merge counts (nothing lost or doubled when
a stack only partly fits), part-stack transfer to and from containers and
depots, use / eat / drink / medicine / canteen / repair / gun parts consumed
once and only on the server, hotbar slots following their instance through
drop, eat, break, store and save/load, swap during reload (reload cancelled)
and during a swing (no blow lands), sprint key cleared when a menu opens, no
sprint at 85 % load on both sides, day clock use (0 = sunrise).

## Design questions

1. (Answered: G drops the stack, crouched G drops one.)
2. Should a worn pack with contents be droppable as one bundle (contents stay inside) instead of needing room for the contents?
3. Swapping guns clears a jam, and a gun never loaded before comes with a full magazine. Intended?
4. Should F (interact) work with the inventory open? Today it does.
5. Should the camera still turn while dead? After fix 1 it does not.
6. Death keeps every item on the player. Intended for survival mode?

## Could not verify

- Everything above in a running game; the stubs can be wrong.
- That `APawn::DisableInput` / `EnableInput` behave in 5.7 as in the engine source I know (flag on the pawn, read when the input stack is built).
- That unhandled clicks really reach the pawn under Game-and-UI in this project's setup (fix 4 is harmless if they do not).
- Guest timing: sprint agreement, messages arriving through `Client_NotifyHUD`.

## PIE check list (in play order)

Solo, new survival game:
1. Pick up sticks and pebbles until the pockets are full; the next one goes to the hands; the one after is refused with a reason.
2. Open the inventory (I). Left-click and right-click beside the panel: the held item must not swing, fire or be eaten.
3. Hold RMB with a gun, press I, release RMB, close: not zoomed. Same with lean.
4. With full pockets pick up a pack: it sits in the hands. Click the empty pack slot, or right-click it and choose Wear: it is worn.
5. Fill the pack, then G on the hotbar slot of the worn pack with no room elsewhere: refused, with a sentence on screen.
6. Arrange the pack in a distinct pattern (rotate one item), save, quit to menu, Continue: same cells, same rotation.
7. Die (fall or starve). While the death screen is up press Space, F, G, LMB, I: nothing happens. After the countdown you stand at the respawn point, can move, fire once per click, and still carry everything.
8. Die while holding LMB with an automatic gun and while sprinting: after respawn the gun is silent and you walk.

Two machines (host + guest), each step on the guest:
9. Guest has a hotbar, vitals and gets "+1 Stick" notes.
10. Repeat 1, 4, 5 and 7 as the guest; the refusals in 1 and 5 show on the guest's screen.
11. Guest takes off a pack with no room: the guest's screen says "no room" (no confirm sound).
12. Creative: guest holds a build piece and presses G: the guest gets build mode; the host sees no menu.
13. Guest sprints at 80 % and 90 % load, and until out of breath: no rubber-banding (if there is, see "Found and left").
14. Host and guest press F on the same ground item at once: exactly one gets it.

# Part 2. Loose ends of the player and of guests (2026-12-23)

Twelve known gaps, each looked up in the source first. Three were not what the
list said; they are named below.

## What a player notices

- **Dead is dead, on the server too.** Nobody who is dead, or still held while the
  world is built, can shoot, reload, drop, use, build, swing, vault, change the
  quick slot or move items, whatever their own machine sends.
- **G drops the stack in your hand, crouched G drops one of it.**
- **Taking a big magazine off a gun gives its rounds back.** What the smaller
  magazine cannot hold goes into your pack as the kind that was loaded. No room:
  the magazine stays on and a line says why.
- **A gun you make with full pockets lands on the ground empty,** as it does in the pack.
- **Taking a Map Eyepiece apart gives the fitted Optic Lens back.**
- **Getting on or off an animal, taking a sled rope or vaulting lowers the gun.** You
  can raise it again in the saddle, not with the rope in your hands.
- **The field journal keeps up while it is open:** new finds, finished research and
  the state of the farm beds appear within two seconds and the page stays where you were.
- **Guests:** the first-night steps show on their screen, their hotbar and vitals
  no longer depend on which arrives first, body or controller, and they stand
  still until the world is ready, like the host.
- **Guests see the wreck's haze and the sun dimmed by it.** Their sky looked for the
  clearing once, too early, and never again.
- **Bad air is told in time.** Forty seconds before it hurts, or at once in a room that
  gives less, a line says what it is (dust, gas, the belt at the world's edge, a bad
  room) and what helps there. It comes again while you stay, and once more when you
  can breathe. The belt said nothing before.
- **Needle Maws feel villagers and raiders** by the rules for you: a step inside the ring.
  A villager with a deep needle bleeds and needs a medic.
- **Name your animals.** H on a tame animal in reach opens one line to type in. The
  hint "(H: name it)" shows until it has a name of yours. Everybody sees it, in the
  pen list too, and it is saved.
- **Loading a save inside a running game leaves no second animal.** Wild ones behind
  a gate, on a hobble or on your rope were kept by the save but not cleared.
- **No more loot springing from a placeholder animal.** The old one is a marker in old
  maps now and turns into a real animal when the world starts. Four animals of the
  creative list that used to be placeholders are real ones now; six names have no
  animal, and a line says so instead.

## Decisions

- **Breath** (numbers ours, `QRAirRules.h`): 100 in all. A locked room with bad air
  takes 15 seconds, a full dust storm about two minutes, the belt two to five.
  Below 5 health falls by 2 a second. Clean air gives 8 a second back, so it always ends by itself.
- **The name sheet has no key of its own:** a whistle is no use to an animal that
  stands before you. Twenty letters, as for people, and no name twice.
- **The starter steps travel as one byte** on the colony board, so host and guest read
  the same list.
- **Needle Maws measure a villager's pace** from one look to the next (four a second),
  because villagers and raiders have no velocity of their own.

## Taken out, because something else does the job

- Hands "locked by an action", shoulder stacks, bulk items and carry weight by strength.
  Nothing ever set them, and the game has no attributes. The design wanted logs and
  panels on the shoulder, outside the pack; here they weigh what they weigh in the pack
  (three logs a cell), and sleds, pack animals and haulers move the big loads. The base
  stays 38 kg, the design's 20 + 6 x 3.
- The second formula for gun fouling. Rough rounds and suppressors already wear a gun
  more with each shot (`QRCombatRules.h`), as the design asks.
- The scent component and its cheat. Hunters already come for carcasses and for raw
  meat in the stores.

## Not what the list said

- **Gun parts lose their wear when taken off:** they have none. No part has a condition
  in the item table or the design.
- **A guest's sky and exposure:** both follow the shared clock and weather already;
  only the search for the clearing was wrong.
- **Glassjaws are not rooted:** they walk at 3.8 m/s and already hunt players, lone
  villagers and animals. Raiders they still pass by; that is in the shared hunting code.
- **The guest's farm page** in the journal was there already.

## Stand-ins

None. Nothing new needs a model or a sound.

## Open

- Hunters that walk (Glassjaw, Hookjaw and the rest) do not go for raiders.
- Raw meat in your own pack draws nobody; only stores, ground and carcasses do.
- With the rope in your hands you can still fire from the hip. Wanted?
- Villagers do not walk round a Needle Maw they know of.
- The colony dog cannot be renamed.

## Play test

1. Take a stack of sticks in hand. G drops all. Pick them up, crouch, G: one falls.
2. Fit an extended magazine, load it full, take it off: the rounds are in the pack.
   Fill the pack and try again: refused, with a line.
3. Make a gun at a bench with full pockets. Pick it up from the ground: it is empty.
4. Raise the gun and mount an animal: it goes down. Take a sled rope and try to raise it.
5. Open the journal, let a farm bed grow or a friend finish a study: the page follows.
6. Walk into a dust storm without a mask and wait: a line about 40 seconds before it
   hurts. Get under a roof: health stops falling, and a line says you can breathe.
7. Walk to the world's edge until the dust begins: a line tells you to turn back.
8. Look at a tame animal, press H, type a name, Enter. Then Esc on a second try.
   Save, load: the name is there, and there is one animal, not two.
9. Hobble a wild animal, save, load without leaving the game: still one animal.
10. Creative: drop a Shardback Grazer from the wildlife list. Shoot it: a body to
    butcher, nothing on the ground.
11. As a guest: join while the world is built. You cannot move until it is ready, then
    hotbar, vitals and the first-night steps are there. Look at the wreck: haze.
12. As a guest: die, then press G, F and the mouse: nothing happens on the host.
