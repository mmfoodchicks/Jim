# 34. The pod: MQ_000 from the inside

Backlog 8.1 and the open prologue findings F13 to F16. Written 23 December 2026,
type-checked offline, rules tested, the inside of the pod checked in one Blender render
with the real cradle mesh. Not built, not played.

## A. What a player gets

New Survival (with or without the ship first) no longer starts beside an open pod. You
wake **in** cradle 614:

1. Black, ringing. The view clears with tunnel vision. Above you a window of cracked
   glass with frost round the edge, a red alarm light, the harness, the pod's lamps.
   You can turn your head, not get up.
2. The pod reports: "Ground contact." "Occupant: alive." "Lid actuators failed. Use
   manual release."
3. The yellow release on your right starts to glow. **F** pulls it. It waits for you as
   long as you like; nothing can hurt you in there.
4. Bang. The lid flies off, turns over once and lands where it always lay. Steam, sparks,
   open sky.
5. **W** (or Space, or F) climbs out. Your eye comes up over the rim and looks at the kit.
6. Three things are left, any order, listed at the top of the screen:
   - **Open the emergency kit** beside the pod (a strobe blinks on it): two bandages, a
     ration, a multi-tool, straight into free quick slots.
   - **Stop the bleeding.** You climbed out with a shallow cut (health 70). The prompt
     names the slot the bandage really is in. Leave it for 20 s and, if you played the
     ship, you hear Dr. Umeh: "Put it on before you drip on my floor."
   - **Reach daylight.** The game looks for the most open sunny ground near the pod and
     names direction and distance. Any other sunny place 18 m or more from the pod counts
     too; under the trees does not. By night it says to wait for the sun.
7. In the light the game's title comes up, once per profile.
8. When everything is done: "Beacon active." "Survivor locator transmitting." A red flare
   goes up from the pod. Eight seconds later one answers from where the nearest survivors
   really are, then a second from the direction of the nearest other camp.

The story's first chapter finishes with the last of the three. Whoever walks 120 m away or
takes a quarter of an hour is through as well: nothing here can hold the story up.

**Quit in the middle and come back:** the pod is an open wreck, and only what is still to
do is listed. The kit lies there until somebody opens it, in every survival world, also
long after the scene.

**Co-op:** the scene is the host's. Guests see an open pod and may open the kit. Flares
are seen by everybody.

Without the imported art packs there is no cradle, and the normal start stands as before.

## B. How it is built

| File | What |
|---|---|
| `Public/Prologue/QRSurfaceWakeRules.h` | every time, distance and choice, free of the engine; `Tools/Tests/surface_wake.cpp` |
| `Public/Prologue/QRSurfaceWake.h`, `Private/QRSurfaceWake.cpp` | the scene: camera in the pod, the lid's inside from plain bars, lid flight, jobs, title, call |
| `QRWakeKitBag.*` | makes the clearing's orange bag something to open. "Opened" is one fixed id in the list of looted containers, so the save did not change |
| `QRSignalFlare.*` | a flare; every machine draws it by itself |
| `QRStoryDirector.cpp` | `F_OnSurface` waits for `AQRSurfaceWake::IsUnfinished` |

While the view lies in the pod the body stands hidden beside it, cannot be damaged, and
its controls are locked. `Release()` gives all of that back and runs on every way out,
the actor's end included.

Kept different from `PROLOGUE_DESIGN.md` 8 on purpose:

- The pod lies where the crash clearing has it, not 250 m west of the camp.
- The canteen stays on the player's belt (`GiveStarterKit`), so nobody can miss it. The
  bag holds the rest.
- No hold on autosaves: a save from the pod loads cleanly.
- The kit lies where the art has it, on its cord, and is not thrown 4 m.

## C. Prologue findings closed

| # | What changed |
|---|---|
| F13 | "Skip prologue" in the last seven seconds of the fall runs on from there and no longer starts them over |
| F14 | A ship left at once because its tables are missing is not noted as seen |
| F15 | `python3 Tools/EditorScripts/qr_import_prologue_audio.py --check` works outside the editor: which cues have a sound, which play as text (today 16 and 115) |
| F16 | `qr_seed_prologue_tables.py --check` compares the dialogue JSON and no longer writes it |
| F12 | Still open: whether a long subtitle can touch the key prompt has to be seen in the game |

## D. Review of the round before (one Fable reviewer, five findings, all real, all fixed)

1. **A lone animal was treated like a raid.** Colonists hid from a hunter outside their
   own cabin, ran 100 m, and lost 4 morale afterwards, every night, until the whole camp
   only ran. Now they mind an animal only when they can see it (or it is within 4 m), run
   30 m, and it costs no morale.
2. **Woodcutters 100 m out found no roof in a storm** although the camp had free ones, lost
   morale and set off the "not enough roofs" warning. Now they run home, up to 400 m.
3. **A medic lost the storm's morale after every patient.** Now once a storm.
4. **The dog charged the same wall every 24 s** at a hunter behind it, and said so each
   time. Now it leaves that one alone for two minutes, or until it comes out.
5. **A dog knocked down on guard** guarded the spot where it fell after a load, and one
   knocked down after the save stayed down. Both fixed (`FQRDogSaveData::Post`).

## E. To look at in the editor

1. New Survival, prologue off. Is the window over you, the release on the right, the red
   light not too strong? Turn the head as far as it goes: no hole into the sky besides the
   window, nothing flickering close to the eye.
2. Wait a minute before pulling. Nothing should happen to you.
3. The lid: does it leave without passing through your face, and land where the clearing
   has it? After it lands there must be one lid, and you must bump into it.
4. Climb out: no jump at the end of the camera move, hands and hotbar are back.
5. Kit: prompt "[F] Open the emergency kit", three items in free slots, strobe off.
6. Bandage: the prompt names the right slot. Throw both bandages away: the list goes on
   to daylight.
7. Daylight: is the named place open, and can you walk to it? Title card, then the pod's
   two lines (only near the pod), then three flares. Are the far ones visible by day?
8. Save and quit in the pod, after climbing out, and after the kit. Continue each time.
9. Pause menu while lying in the pod; die right after climbing out.
10. Co-op: a guest joins while the host still lies in the pod.
