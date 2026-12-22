# 02 Wildlife: audit and fixes (2026-12-22)

Scope: meeting animals, being hunted, hunting, butchering, taming, riding, the camp dog.
Nothing here was compiled or run in Unreal. What was checked is listed under "Checks".
Paths are under `QuietRiftEnigma/Source/QuietRiftEnigma/` unless they start with `Tools/`.

## 1. Findings

Severity: P0 = the feature cannot be used, P1 = it works wrongly in normal play, P2 = rough edge.

| # | Sev | Finding | Where | State |
|---|---|---|---|---|
| F1 | P0 | **No player could tame or ride.** The husbandry component had tame days, stress and `TryMount`, but nothing a player can press reached it. `AQRCharacter::DoInteract` has no wildlife branch, and it never calls `IQRInteractable` although that header says it does. `TryMount` only stored a pointer: no seat, no steering, no dismount. | `QRMountHusbandryComponent.cpp`, `QRCharacter.cpp:1608`, `QRInteractable.h:9` | Built. Needs 4 lines from you (section 4). |
| F2 | P0 | **A wild mount could not be approached.** Coursers sense a crouched person at 4 m by ear and 8.8 m by eye, and F reaches 2.5 m. | `QRWildlifeEcology.h:10`, `QRWildlifeAIController.cpp` `ScanForThreat` | Fixed: crouched with fodder in the pack is tolerated. |
| F3 | P1 | **Taming progress was wiped within seconds.** A per-day failure chance was rolled every frame once a feed was 18 game-hours late. | old `QRMountHusbandryComponent.cpp:35-45` | Fixed: steady trust loss, no dice (matches the Mounts addendum). |
| F4 | P1 | **One feed had no cooldown.** `FeedOrPet` gave a day of trust per call, so five presses tamed a Courser. Colonists were gated; a player would not have been. | old `FeedOrPet` | Fixed: one counted feed per 8 game-hours. |
| F5 | P1 | **A panic un-tamed the animal for good.** One bad moment reset `bIsTamed` and all days. The addendum says panic ends when stress falls under 0.45, with a 3 % setback during taming only. | old `Panic()` | Fixed. |
| F6 | P1 | **Predators were not a threat.** A hunter noticed a person only inside a flat 20 % of its range (Hookjaw 5 m, Vane Ripper 3.2 m), with no effect from crouching, speed or night. It then charged at once with no sound. | `QRWildlifeAIController.cpp` `ScanForPrey` | Fixed: notice range by stance, pace and night; 1.6 s stalk with a growl before the charge. |
| F7 | P1 | **Guests never saw an animal die.** `bIsDead` replicated with no RepNotify. On a guest the body froze upright and its capsule still blocked. | `QRWildlifeBase.h` `bIsDead`, `OnDied_Implementation` | Fixed: `OnRep_IsDead` → `ShowDeath`. |
| F8 | P1 | **Per-frame cost.** `TickGameHours` runs every game-mode tick for every mount and walked every actor in the world looking for the weather component. | old `QRMountHusbandryComponent.cpp:52-63` | Fixed: reads it from the game state. |
| F9 | P1 | **64 km map is nearly empty of animals.** Fauna is not streamed. `MaxFaunaPerPopulate = 2000` over 4,096 km² is one animal per 2 km², against a 350 m wake range. The 8 km dev plate gets about 384 (6 per km², two or three awake around a player). | `QRWorldGenSpawner.h:127`, `QRWorldGenSpawner.cpp:943` | Open. Not my file. See section 8. |
| F10 | P1 | **Tamed animals are not saved.** No wildlife state is saved; worldgen re-places the plan on load, so a mount is wild again after Continue. | save system | Helpers written; needs your v16 field (section 4). |
| F11 | P2 | **No butchering step.** A kill scatters its `DeathDrops` as ground items at once, with no tool needed. Melee weapons, guns and tools all kill through `TakeDamage`. Animals do not bleed. | `QRWildlifeBase.cpp` `OnDied_Implementation` | Open, by choice: works, and a knife gate touches your item tables. |
| F12 | P2 | **The dog only followed.** | `QRWildlife_ColonyDog.cpp` | Fixed: it warns. |
| F13 | P2 | **Dog follows the host only.** A guest gets no dog and no warning. | `ThinkCompanion` uses `GetHostCharacter` | Open. |
| F14 | P2 | **A rider high on a Dray may be out of a hunter's reach** (`InReach` compares capsule heights), so it would give up rather than attack the mount. | `QRWildlifeEcology.h` `InReach` | Open. PIE check 14. |
| F15 | P2 | `LoadCargo` / `UnloadCargo` on the Dray have no caller. Carrying is done through the rider's pack weight instead. | `QRWildlife_VaultbackDray.cpp` | Open. |

## 2. The seven questions

1. **Meeting animals.**
   - Dev plate: two starter Ridgebacks at 51 to 56 m in the opening view, about 384 planned animals on the 8 km floor.
   - 64 km map: too sparse to meet anything (F9).
   - Waking: any player wakes an animal inside 300 m; it sleeps beyond 350 m from every player (`UpdateDormancy` loops all player controllers). The dog is the only host-only animal.
   - Sleep is clean: movement, nav invoker, pose and anim timer stop; it refuses to sleep mid-fall; a 30 s fall removes the animal.
   - Cost: a sleeping animal costs one timer call at 4 Hz that returns after a once-a-second distance check. An awake one runs up to two whole-list scans per think (`TActorIterator<AQRWildlifeBase>`). With 384 animals and a handful awake this is small. It grows with (awake × total), so fauna streaming must cap total live animals, not only awake ones. Not measured.
2. **Behaviour.** Graze, drink, rest, night sleep, flee, herd alarm, stalk, charge, attack, stalled-chase disengage and carrion feeding all exist in the controller and were left alone.
   - Noise and stance mattered for prey already (`Senses`). They now matter for hunters too (`HuntNotice`).
   - Night: foragers sleep (existing); hunters notice people 30 % further (new).
   - Reading a predator: growl when it picks you out, 1.6 s of stalking at walk speed, a louder call when it charges, and the dog. Audio is one cue from `Free_Sounds_Pack` (`Creature_1-21_Cue`), pitched by body mass: a Vane Ripper is high, an Ironstag low. There is no other creature sound in Content. `VoiceSound` on the animal is the per-species slot.
3. **Hunting.** Guns and tools go through `AActor::TakeDamage` → `TakeDamage_Wildlife`; a hit in the crit zone multiplies damage; a hit animal turns on or flees from the shooter; under 30 % health it runs. `OnDied` returns early if already dead and loot rolls once (`bDeathLootRolled`), so no double death. The carcass lasts `CarcassDespawnHours` (8 game-hours = 6 min 40 s real), its meat stacks shrink by stage and scavengers eat them. Drops are replicated `AQRWorldItem`s, so a guest can pick them up; a guest's shots are server calls. The guest now also sees the body fall (F7).
4. **Taming and riding.** The chain stopped at the first step (F1, F2). It now runs end to end in code; see section 3.
5. **Dog.** Follows, and now warns (section 3).
6. **Data.**
   - Herd routes: not now. Herds already walk to water, graze and regroup. Routes need authored per-biome paths and only pay off once fauna streams across the big map (F9).
   - Predator pressure-pull: not now. It needs a per-camp attraction value (livestock, noise, carcasses) that nothing computes yet. Build it with fauna streaming, where "which hunters exist near the camp" is decided.
7. **Co-op.** Replicated: health, `AIState`, `bIsDead`, herd id, juvenile flag, and on mounts days tamed, tame flag, stress, hours since care, rider, panic, stamina, name, keeper. Animation is chosen on each machine from replicated state and velocity. Not replicated: dormancy (server only), the Shellmaw's target, the dog's follow state. A guest can feed, tame, ride and dismount (server calls through the mount, which the rider's controller owns while ridden). A guest hears growls and gets mount messages. A guest does not get dog warnings (F13).

## 3. What changed

New files: `Public/Wildlife/QRMountRules.h` (pure rules), `Tools/Tests/mount_rules.cpp`.

- **`QRMountHusbandryComponent` (rewritten).**
  - Wild: crouch with fodder in the pack (lattice tuber, potato, grain sack, aroma pod; `FodderItemIds`), walk up, F. One counted feed per 8 game-hours adds a day of trust. At `BaseTameDays` (Courser 5, Dray 10) it is tame, gets a name from a short list, and records the tamer as keeper. After the first feed it lets a walking person near.
  - Tame: F rides, crouch + F feeds and calms (takes food only when that does something). Anyone may ride.
  - Riding: the rider is attached to the animal's back with their own movement off. WASD steers by the view, Shift runs on the mount's stamina (Courser about 25 s at 8.8 m/s, then winded until a quarter is back). F gets off on clear ground beside it, left side first. The mount then waits within 4.5 m of where it was left and skips water trips.
  - Weight: rider 80 kg plus the rider's pack against `CarryCapacityKg` (Courser 120, Dray 320). Over capacity it is slower and tires sooner, using the addendum's EncumbranceFactor.
  - Panic: gunfire (up to 30 stress beside the muzzle, fading with distance), wounds, weather and long rides add stress. At the threshold it warns once, then throws the rider and bolts, and refuses handling until stress is under 45 (about two game-hours). About three shots from the saddle; the fourth throws you.
  - Safety: the server dismounts if the rider or the mount dies, the rider leaves the game, or the animal is destroyed. Input older than 0.5 s stops the mount.
  - Server authority throughout. `Server_RideInput` (unreliable, 15 Hz) and `Server_Dismount` (reliable).
  - Save helpers `CaptureTamed` / `RestoreTamed` with a plain `FQRMountRecord`.
- **`QRWildlifeBase`.** Implements `IQRInteractable` (answers only when it has a husbandry component). `OnRep_IsDead` + `ShowDeath` (F7). `Voice` / `Multicast_Voice` (unreliable) and `Tell` / `Multicast_Tell` (reliable; shows on the named player's HUD, host or guest). Damage feeds mount stress; death puts the rider down first.
- **`QRWildlifeAIController`.** Hunters notice people by `QRWildlifeEcology::HuntNotice` (new `PlayerNoticeScale`, default 1). Stalk hold and voices. Ridden mounts skip `Think`. Mounts take noise as stress, and a tame one no longer startles from its keeper's shots. New `YieldToRider`, `StayNear`, `Bolt`. `ReportDisturbance` keeps its signature; a radius of 20 m or more counts as loud.
- **Courser / Dray.** Ride speeds, capacity and stamina set from the addendum. The Courser's old trick of multiplying `MoveSpeedWalk` on mount is gone.
- **Dog.** Every 1.5 s it smells for a hunter on the move within 35 m, one lying still or buried within 16 m, or raiders within 45 m. It stops, faces the danger, growls, and the host reads "The dog growls at something to your left, about 20 m." It repeats for the same danger every 14 s. It finds a buried Shellmaw before you step on it.

Hunter notice range, for tuning (Hookjaw, range 25 m; ×1.3 at night):

| You are | Before | Now |
|---|---|---|
| Crouched, still | 5 m | 2.5 m |
| Crouched, moving | 5 m | 5 m |
| Standing still | 5 m | 7.5 m |
| Walking | 5 m | 11 m |
| Sprinting | 5 m | 17.5 m |

## 4. Lines I need from you

**A. `Private/QRCharacter.cpp`** (includes: `QRMountHusbandryComponent.h`, `QRInteractable.h`)

1. `AQRCharacter::TryInteract`, first statement:
```cpp
	if (UQRMountHusbandryComponent::HandleInteractKey(this)) return;   // F while riding = get off
```
2. `AQRCharacter::DoInteract`, right after `OnInteract.Broadcast(Target);`:
```cpp
	if (Target->Implements<UQRInteractable>() && IQRInteractable::Execute_CanInteract(Target, this))
	{
		IQRInteractable::Execute_Interact(Target, this);
		return;
	}
```
3. `AQRCharacter::UpdateInteractPrompt`, before `if (const auto* Frame=Cast<AQRFramePiece>(Target))` (make that one `else if`, or keep the `return`):
```cpp
	if (Target->Implements<UQRInteractable>() && IQRInteractable::Execute_CanInteract(Target, this))
	{
		const AQRWildlifeBase* Animal = Cast<AQRWildlifeBase>(Target);
		HUD->ShowInteractionPrompt(IQRInteractable::Execute_GetInteractPrompt(Target, this),
			Animal ? Animal->InteractName() : FText::GetEmpty(), true);
		return;
	}
```
Without 1 to 3 none of the mount work is reachable. Nothing else in the game implements the interface today, so 2 and 3 change no other target.

**B. Save v16** (in the existing v15 → v16 step; older saves: empty array)

- `QRSaveTypes.h`: `USTRUCT FQRMountSaveData` with `FName SpeciesId; FVector Location; float Yaw; float Health; float DaysTamed; bool bIsTamed; float Stress; float HoursSinceLastCare; FString MountName; FString KeeperName;` and `TArray<FQRMountSaveData> TamedMounts` on `FQRGameSaveData`.
- Capture (game mode, beside the other world capture): `TArray<FQRMountRecord> R; UQRMountHusbandryComponent::CaptureTamed(GetWorld(), R);` then copy field by field.
- Apply: after worldgen has spawned its fauna, copy back and call `UQRMountHusbandryComponent::RestoreTamed(GetWorld(), R)`.
- Known cost: the wild animal it was tamed from is also re-placed by worldgen, so each load adds one wild animal per saved mount.

**C. Optional.** `QRWorldGenSpawner` (F9) is not in my list; see section 8.

## 5. Corrected `GDD_IMPLEMENTATION_STATUS.md` rows (lines 104 to 108)

| Row | Correct status |
|---|---|
| Pebble Skitter … Crackrunner | 🟡 Four of eleven have C++ actors with AI: Shardback Grazer, Silt Strider, Pillarback Hauler, Nestweaver Drifter. Missing: Pebble Skitter, Gleam Larver, Basin Treader, Milkbladder Herdling, Bone Lantern, Latchfin Mite, Crackrunner. |
| Ridge Courser, Vaultback Dray, Tetherback Packgrazer (mounts) | 🟡 Courser and Dray: actors, taming, stress, riding, carry weight (2026-12-22, uncompiled, needs the three `QRCharacter` lines and the v16 save field). No Tetherback. No gear (saddle, harness), training levels, pens or hauling routes. |
| Predators | 🟡 Six of eleven have actors driven by `AQRWildlifeAIController`: Suture Wisp, Vane Rippers, Trench Diggers, Fogleech Swarm, Ironstag Stalker, Shellmaw Ambusher (plus Hookjaw Stalker, not in this list). Carrion Choir exists as a form of `AQRScavengerFlight`. Missing: Needle Maw, Drift Stalker, Glassjaw Cluster, Silt Hounds. |
| `AQRWildlifeActor` placeholder for everything | Legacy. Only the creative-mode "drop a wildlife item" path and old checks use it. 18 species classes derive from `AQRWildlifeBase`. |
| `DT_Species_Wildlife.csv` | Not checked in this pass. |

Section N item 1: "dog follow/guard" → follow and warn are in; guard (attack) is not. Predator audio: one pitched cue, per-species sounds still missing. Item 6 (mount husbandry): the loop existed as numbers only; a player can use it after this pass.
CLAUDE.md priority 15 "Still open: dog follow" is stale: the dog follows (2026-12-14).

## 6. Editor steps

None. No assets, maps, config, input or data tables changed.
If `/Game/Free_Sounds_Pack/cue/Creature_1-21_Cue` is missing, animals are silent and everything else works.

## 7. PIE checks

1. Survival start. Carry a lattice tuber, crouch, walk to a Ridge Courser (creative: drop one). It should not run. Stand up and sprint at another: it runs.
2. F on it: prompt "Feed  trust 0/5", the tuber is taken, message shows trust 1 of 5. F again at once: "has eaten", no tuber taken.
3. Feed five times, 8 game-hours apart (6 min 40 s each, or raise `DaysTamed` in the details panel). On the fifth it is named.
4. F rides. Check the camera height, that W goes where you look, A/D/S steer, and the animal turns to its travel.
5. Shift runs. About 25 s later it drops to a walk, and runs again after a rest.
6. F gets off beside it, not inside it or a wall. Try with a rock on the left side.
7. Walk 100 m away and return: it is within a few metres of where you left it.
8. Fire a rifle from the saddle. Third shot: shying warning. Fourth: thrown, it bolts. It refuses F for about two game-hours, then rides again and is still tame.
9. Load the pack past 40 kg and ride: slower, tires sooner.
10. Kill the mount while riding, and die while riding: in both cases you end up on the ground and can move or respawn normally.
11. Guest: repeat 2, 4, 6 and 8. Watch for rubber-banding on mount and dismount. Check the guest sees the host riding.
12. Guest shoots an animal dead: it must fall on the guest's screen and stop blocking.
13. Walk past a Hookjaw at 15 m by day: no reaction. At 10 m: growl, about 1.6 s of walking toward you, a second call, then the charge. Crouch-walk past at 6 m: nothing. Repeat at night: it notices from further. If the opening area is too deadly, lower `PlayerNoticeScale` on `AQRWildlifeAIController`.
14. Ride a Dray past a Hookjaw. Does it attack, give up, or go for the mount?
15. With the dog following, approach a buried Shellmaw and a stalking hunter: the dog stops, faces it, HUD line with the right side and a believable distance. Check the cue at pitch 1.6 is acceptable as a growl.
16. Listen to the stalk and charge cues on a small and a large hunter. Check a pack is not a wall of sound.
17. Log: `[QRMount]`, `[QRDog] warned of`, `[QRChase]`.

## 8. Still open

- **Fauna streaming (F9).** The largest gap for "finding animals" on the real map. Suggested shape: herds decided per cell from the world seed (as `AQRResourceStreamer` does for plants), spawned inside about 500 m of any player and removed beyond about 700 m, with a hard cap on live animals. Kills and tamed animals need a small per-cell delta. Herd routes and predator pressure belong in the same piece.
- Butchering with a knife, bleeding and blood trails (F11).
- Dog for guests; dog guard or attack; dog health is not saved (F13).
- Rider on a tall mount vs a hunter's reach (F14); a ridden mount does not gain stress from a hunter nearby, only from being hit.
- Mount gear, training levels, pens, feed troughs, hauling routes, Dray cargo UI (F15).
- A rider who is over-encumbered cannot hold Shift (the player's own sprint check), so an overloaded mount only walks. Sprinting in the saddle still drains the rider's own fatigue.
- The rider's reported speed is zero while seated, so hunters treat a rider as standing still.
- Per-species creature audio; a real dog bark.
- Naming a mount yourself (needs a text box).

## 9. Checks

- `g++ -std=c++20 -Wall -Wextra -Werror`: `mount_rules`, `wildlife_ecology`, `dog_follow`, `fauna_placement`, `carrion`, `locomotion` all pass.
- `Tools/CompileCheck/check.py --files` on `QRMountHusbandryComponent.cpp`, `QRWildlifeBase.cpp`, `QRWildlifeAIController.cpp`, `QRWildlife_ColonyDog.cpp`, `QRWildlife_RidgeCourser.cpp`, `QRWildlife_VaultbackDray.cpp`: 0 errors. It caught one real mistake (a RepNotify parameter), now fixed. The stubs are still being written, so this is weaker than a build.
- The same check on files that include my headers (`QRCharacter*.cpp`, `QRGameMode.cpp`, `QRNPCColonist.cpp`, …) reported 6 errors, all in stubs or `QRCrashClearing.cpp` / `QRFieldShelter.h`, none naming a wildlife file.
- Braces and parentheses balance in every touched file. Every new replicated property is in `GetLifetimeReplicatedProps`; every RPC has its `_Implementation`.
- Not checked: anything in the engine. In particular the attached rider on a guest's machine (movement correction), stepping off on slopes, and how the cue sounds.
