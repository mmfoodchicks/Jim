# Slice 4: NPCs, Colony, Factions, Raids, Logistics (Fable second review)

**Reviewer:** Fable (second pass on `04_npc_colony_opus.md`)
**Date:** 2026-12-10
**Method:** every cited line opened; callers re-grepped; tracked `Content/` listed to check asset paths.
Static only. Paths relative to `QuietRiftEnigma/Source/`.

**Tally:** 14 AGREE, 11 AGREE-MODIFY, 0 DISAGREE (17 defects + 8 gaps). 8 misses.
Opus's file:line citations are accurate throughout; I found no wrong line.

---

## Part A: Defects

### S4-P1: AGREE-MODIFY (finding right and worse than stated; the fix as written fixes nothing)
Confirmed: `QRFactionCamp.cpp:47/:82`, `QRNPCActor.cpp:66-72`, restore at `QRGameMode.cpp:432`.
- **The four Mannequin paths do not exist in this repo.** `QRGameMode.cpp:1267-1270` all point at
  `/Game/Characters/Mannequins/Meshes/...`. There is no `Content/Characters/`. The meshes are tracked at
  `Content/ControlRig/Characters/Mannequins/Meshes/SKM_{Quinn,Manny}[_Simple]`. No redirect in `Config/`.
  So `MannequinPath` stays invalid and the **fresh starter village is invisible too**, not only raiders
  and restored colonists. Moving "the same four paths" into `AQRNPCActor::BeginPlay` changes nothing.
- Fix: put the fallback in `AQRNPCActor::BeginPlay` as proposed, but use the list from
  `qr_assign_npc_appearance.py:46-53` (`/Game/ControlRig/Characters/Mannequins/Meshes/...` first). Then delete
  the stamp in `SpawnStarterVillageAtStart`.
- Anims: only `MM_Idle`, `MM_Walk_Fwd`, `MM_Run_Fwd` are tracked for that skeleton
  (`/Game/ControlRig/Characters/Mannequins/Animations/Manny/`). The script's `/Game/QuietRift/Animations/...`
  clones are not in the repo. Fall back to those three; leave Death/Attack empty (the pose-freeze path covers death).
- Side effect to state to the user: raiders and colonists will be the same grey mannequin. A raider needs some
  tell (material tint, name plate) or the player cannot pick targets.
- Severity: high stands. Size S stands.

### S4-P2: AGREE
All lines confirmed (`QRRaidPartyAI.cpp:142-144`, `:217`; `QRCampSimComponent.cpp:82`, `:96-101`). 36 h vs 84 h
is right (`RaidCooldownHours` 36 + `DefeatExtraCooldownHours` 48). The serial fix is correct and minimal; the
camp needs one `LastCreditedSerial` field. Raids can overlap (36 game h cooldown is 30 real min, a march can
take longer), so the serial is needed, not a single bool.

### S4-P3: AGREE-MODIFY
Confirmed (`:53`, `:156`, `:76-88`). The `DeployedMilitary` fix is right, with one hole:
- **Raiders destroyed without a report leak.** The load path destroys every `AQRNPCActor`
  (`QRGameMode.cpp:415-417`), and capture skips raiders (`:910`). Today those soldiers just vanish from
  `MilitaryStrength`. After the fix they stay in `Deployed` forever and permanently shrink
  `Spare = Pop - Mil - Deployed`.
- Fix: give `UQRRaidPartyAI` a `bReported` flag; set it on death report and on return; in its `EndPlay`, if not
  reported, return the soldier (`Deployed -= 1; Mil += 1`). When S4-G6 saves camp state, fold `Deployed` back into
  `Mil` at capture, since the raiders are not saved.

### S4-P4: AGREE-MODIFY
Scoring math re-derived and correct (`MilitaryRaidCommitment` 0.6, floor(6×0.6)=3, remainder 3; 0.43 vs 0.30).
Stale target confirmed (`:202-208`).
- **Overstated for the camps that actually raid.** The inter-camp branch needs own hostility ≥ 0.55 (`:227`).
  Low-leadership camps launch at 0.55 × scalar (0.275 at L=0), and by S4-G6's own timing those are the only
  camps that reach a first raid in a normal session. Their early raids target the player. "Mostly raid each
  other" is true once hostility creeps past 0.55 (3 game days), not from the start.
- Fix 1 (`bAllowInterCampRaids=false`) is right. Add: choose the target **before** committing the party
  (see M5).
- Fix 2 depends on **Q1**. Note for the user: the numbers are for the 8 km bootstrap map. On the 64 km world the
  march is 10–35 km at 2.2 m/s, which is hours of real time across terrain that is not loaded. Whichever answer
  Q1 gets, the march should be abstracted (camp launches, a timer runs, the party spawns a few hundred metres
  from the target). That also removes most of S4-P7's exposure and the raider nav cost in S4-P17.

### S4-P5: AGREE-MODIFY
Confirmed (`:65-92`, 50 m `TriggerRadiusCm`, timeouts at `:126/:141/:167`).
- Do not test `Raid->State != Dead`. A dead raider's state is never set to Dead (M1). Test
  `Survival->bIsDead`.
- **S4-P10 must land first or in the same change.** With a proximity trigger, a raider's own Reaction component
  sees fellow raiders inside 50 m and sends the raider into Hide.
- Refresh `LastThreatLocation` on each check, or a villager keeps backing away from where the raider was and
  can walk into it.
- Use `TActorIterator<AQRNPCActor>`, not all actors.

### S4-P6: AGREE (fix choice gated on **Q2**)
Confirmed: no `UQRInventoryComponent` or `UQRLeaderComponent` on `AQRNPCActor`/`AQRNPCColonist`. Fight is
unreachable; CLAUDE.md #9 should go to 🟡.
- The morale fallback to `ColonyMorale` is inert until S4-G3: the value is a constant 50.0
  (`QRColonyStateComponent.h:45`), same as today's hard-coded 50.
- Design note for Q2: guards sleep at night like everyone else (`QRNPCBrainComponent.cpp:222`), and camps prefer
  night raids. The Reacting check runs before the night check, so a reaction does wake them, but only once S4-P5 exists.

### S4-P7: AGREE-MODIFY (finding right; the sweep fix breaks raids unless four things are handled; size M, not S)
Confirmed (`:252-260`; build pieces are `ECC_WorldStatic`, block-all; camp sphere 800 cm; depot sphere 150 cm).
Problems with the proposed fix:
1. **Raiders spawn inside their own camp mesh.** Spawn ring is 250 cm (`QRFactionCamp.cpp:75`). `CampMesh` is
   scaled to an 800 cm max extent with `QueryAndPhysics` (`:28`, `:39`). A swept move that starts penetrating
   does not move. The party never leaves.
2. **Arrival is inside the mesh.** Retreat completes within 300 cm of the camp centre
   (`QRRaidPartyAI.cpp:206`). With a sweep, raiders stop at the mesh wall and never arrive, never despawn, never
   report. Move the spawn ring and the arrival radius outside the mesh bounds (or ignore the source camp in the sweep).
3. **Raids can stop ending.** There is no pathfinding and `SetActorLocation` does not slide. A raider blocked
   by a wall, a rock, another raider or an animal stands still forever in Marching or Retreat. Add a
   no-progress timeout (Marching → Retreat; Retreat → report + despawn). "Side-step" alone does not get
   round a closed wall. "Attack the blocking build piece" needs piece health, which is a feature, not a fix.
4. **`ECC_WorldStatic` as a trace channel is wrong.** The `Pawn` profile blocks that channel, so the ground
   trace would hit villagers, the player and wildlife from 300 cm above, and raiders would step onto heads.
   Use `LineTraceSingleByObjectType` with the WorldStatic object type. (Today's `ECC_Visibility` at least
   skips pawns.)
Also keep 2–3 cm of clearance under the capsule; a sweep along the ground at exactly +90 catches on every seam.

### S4-P8: AGREE-MODIFY
Confirmed (`QRNPCBrainComponent.cpp:272-273`, reaction `:123/:139`, hauler `:202-203`, spawn at ground+95 in
`QRGameMode.cpp:1299`).
- The helper as specified ("sweep horizontally, trace down, snap to ground+90") keeps the bug: a
  horizontal sweep at ground level is what blocks on a 5 cm rise today. Do the horizontal sweep lifted by the
  step height, then trace down and accept the hit if it is within the step limit. That is the standard
  step-up order.
- A blocked move needs a slide or a give-up. Example of the same class Opus did not list: M8 (guard patrol).
- Severity: medium is right, and for a normal session it matters more than S4-P7, because villagers are on
  screen every minute and raids are rare (S4-G6). Do P8 first and build P7 on the same helper.

### S4-P9: AGREE
All four call sites confirmed (`QRNPCColonist.cpp:175-207`, `QRRaidPartyAI.cpp:148-201`, `:279-284`,
`QRNPCBrainComponent.cpp:326-337`; `ApplyHealing` early-out on `bIsDead`). Fixes are minimal and correct.
Add `AcquireFightTarget` (`QRCivilianReactionComponent.cpp:190`) to the list; see M1.

### S4-P10: AGREE
Confirmed. A raider does not react to its own launch (the delegate broadcast iterates a copy), but it does to
any later launch. Ordering: before S4-P5.

### S4-P11: AGREE
Confirmed against `QRSkyManager.cpp:207-213` and `QRGameMode.cpp:701`. 13:12→18:00 is right. Proposed values
are right.

### S4-P12: AGREE-MODIFY (label it latent and fold it into S4-G2)
The unit error is real (`QRLeaderComponent.cpp:57`, `:75`; one game hour is 50 real seconds). But nothing can
reach it: `AddDirective`, `AddCondition` and `AdvanceIssueEscalation` have zero callers, and
`LeadershipInstabilityScore` only moves through the dead `AQRNPCSurvivor`. Both loops run over empty arrays
today. There is no player-visible effect, so it should not sit at step 7. Fix it when S4-G2 gives the
components a caller. Depends on **Q4**.

### S4-P13: AGREE-MODIFY
Item-loss paths confirmed (`:139-148`, `:172-178`).
- Role-after-BeginPlay: confirmed (`QRGameMode.cpp:432`, `:449`). Do not attach lazily in
  `AQRNPCColonist::Tick`; that function returns early outside work hours (`QRNPCColonist.cpp:61`). Fix the
  cause: use `SpawnActorDeferred` in the restore loop, set role, name and mesh, then `FinishSpawning`, exactly
  as the starter village does. Keep assigning the saved `AssignedWorkPost` **after** `FinishSpawning`, because
  `AQRNPCColonist::BeginPlay` overwrites it.
- Two more loss paths in the same file: if the station dies while the hauler walks
  (`TickMoveTo` → Idle, `:87-91`) or has no inventory (`:166-170`), the cargo stays on the hauler for good.
  Return it to the depot on any abort.
- Gated on S4-G1 and **Q3**.

### S4-P14: AGREE-MODIFY
The dupe and the overfill are both real; Opus's worked example checks out.
- "Return true and leave the leftover in `Item->Quantity`" cannot work as written. The depot stores the
  caller's own instance (`StoredItems.Add(Item)`, `:51`), so the stored stack and the "leftover" are the same
  object. And the only caller returns on `true` (`QRCraftingComponent.cpp:321`), so a leftover would be dropped.
- Fix: when the add must be clamped, store a new instance for the accepted part and leave the rest on the
  caller's instance. Change the caller to loop while `Inst->Quantity > 0`.

### S4-P15: AGREE
Code and names disagree as described. Confirm intent first; only matters if **Q5** keeps outposts.

### S4-P16: AGREE
Confirmed (`QRFactionComponent.cpp:27-33`). After `InitRelation`, re-find the relation (the array may have
reallocated) before the normal update.

### S4-P17: AGREE-MODIFY
Lines confirmed. Two corrections and one change of priority:
- The raider scan (`QRRaidPartyAI.cpp:291`) is already class-filtered; only its rate is high.
- The reaction scan (`:185`) only runs in Fight, which is unreachable today (S4-P6).
- **Pull the raider nav invoker out and do it with S4-P1.** A marching party drags three 50/65 m generation
  bubbles across kilometres of terrain while using none of it. Slice 3 tied invoker load to the freeze
  reports. One line in `AQRFactionCamp::HandleRaidLaunched`: `Raider->NavInvoker->Deactivate()`.
The rest stays low.

---

## Part B: Gaps

- **S4-G1: AGREE.** One correction: `AQRCraftingBench` carries both `UQRCraftingComponent` and a `Storage`
  inventory, so a bench with a stalled queue is valid hauler demand. The chain still fails, for the reasons
  given (no depot actor, no colonist inventory). Gated on **Q3**.
- **S4-G2: AGREE.** Zero callers confirmed. The director is a GameMode subobject, so its bind does run before
  worldgen. Gated on **Q4**.
- **S4-G3: AGREE.** `HandleDied` is shared with raiders; only call `MarkSurvivorDead` for a registered
  colonist.
- **S4-G4: AGREE.** All sub-claims confirmed, including the 75 plateau and the cooldown zeroed before a
  refused trigger. Gated on **Q5**.
- **S4-G5: AGREE.** Its question ("does faction reputation exist in v1?") is not in the Q1–Q6 list. Add it.
- **S4-G6: AGREE-MODIFY (move it up).** Evidence and timing confirmed (2 resources/day at Pop 5, 8 per
  soldier). This is the gate on the whole raid half of the slice: with the sim reset on every load, a
  leadership-5 camp needs about four real hours in one sitting to raid at all. S4-P2 through P7 are invisible
  until this lands. Do it straight after P2+P3, when `FQRCampState` has its final shape. Needs a
  Capture/Apply pair in `FQRSaveSnapshot`, a save-version bump to 5 and a migration step (CLAUDE.md save rule).
  Persist `PopulationFraction` too. CampIds are stable across loads (same seed, same spawn order).
- **S4-G7: AGREE.** Its scope question is also missing from the Q list.
- **S4-G8: AGREE.** Gated on **Q6**.

## Part C: Co-op
C1–C6 read correctly. Logged, not ranked. No change.

## GameMode notes (verify only)
- **Concordat lookup before worldgen: AGREE.** `QRGameMode.cpp:134` runs before `:171`, and on the load path
  worldgen is later still. But fixing the lookup only lets `AdvanceTime` run, which does nothing useful
  (S4-G4). Hold it for the **Q5** answer.
- **Colonist role set after BeginPlay: AGREE.** Fix with deferred spawn; see S4-P13.

---

## Missed by Opus

- **M1 [medium]: the starter village is invisible too.** `QRGameMode.cpp:1267-1270`. Described under S4-P1.
  It is a GameMode line, but S4-P1's fix copies it.
- **M2 [medium]: a dead raider is never marked Dead.** `QRNPCActor.cpp:98-100` turns the raid tick off but
  leaves `State` at Marching/Engage (`SetState` is private). The FSM's own death branch
  (`QRRaidPartyAI.cpp:97-119`) can never run. Every `State != Dead` test passes for a corpse for 30 s:
  `AcquireFightTarget` (`QRCivilianReactionComponent.cpp:190`) shoots corpses, and S4-P5's proposed trigger
  would fire on them. Latent today, live the moment P5 or P6 lands. Fix: set the state in `HandleDied`, or
  test `Survival->bIsDead` everywhere.
- **M3 [low-medium]: dead colonists keep working.** `HandleDied` (`QRNPCActor.cpp:96-97`) stops Brain and
  Reaction only. `AQRNPCColonist::Tick` keeps running with `Brain->State` frozen. A medic killed during work
  hours keeps healing anyone within 250 cm for the 30 s corpse window; a dead farmer keeps harvesting and
  planting. A hauler component would keep walking the corpse. Fix: `SetActorTickEnabled(false)` and stop the
  hauler in `HandleDied`.
- **M4 [low-medium]: raider melee range is 3D with no height tolerance.** `QRRaidPartyAI.cpp:161-173`. A target
  more than 180 cm above or below (player on a roof or wall top; a villager left hovering by S4-P8) is never
  "in range". `MoveToward` is 2D, so the raider stands underneath in Engage, never swings and never leaves
  while the target is inside the leash. That raid does not end, which contradicts the "raids always end"
  note. The reverse also holds: 180 cm reaches through a wall. Fix: 2D range plus a Z limit, and an
  Engage timeout when no hit lands.
- **M5 [low]: a raid launches with no target.** `QRCampSimComponent.cpp:156-162` commits the party and zeroes
  the cooldown before picking a target. With no player pawn (dead, respawning) and no eligible camp, the target
  is the camp itself (`:187`). The party spawns, "arrives" at once and walks home as N successful raids. Fix:
  pick the target first; no target, no launch.
- **M6 [low]: raiders spawn inside the camp mesh.** `QRFactionCamp.cpp:75` against `:28/:39`. Today the ground
  trace puts them on the outpost roof and they walk off it. It becomes a blocker with S4-P7's sweep; see there.
- **M7 [low]: corpses still block movement.** `QRNPCActor.cpp:126-129` switches the capsule to `QueryOnly` so
  it stops being "a pawn-blocking wall". Movement sweeps are queries, so the player and the villager sweep
  (`QRNPCBrainComponent.cpp:273`) still stop on a corpse for 30 s. Set the Pawn response to Ignore instead.
- **M8 [low]: guard patrol can stall for good.** `QRNPCColonist.cpp:145-159` targets the centre of each build
  piece and advances only when within 700 cm. The brain walks a straight swept line; a wall between two
  waypoints stops the guard short and the cursor never moves. No timeout. Fix with the S4-P8 helper, or skip
  the waypoint after N seconds.

Also noted, not counted: `UQRDepotComponent::CanAccept` (`QRDepotComponent.cpp:21`) needs the item's
`DepotCategory` to equal the depot's, and crafting only finds depots with an empty category, so any
categorised item can never be deposited or rolled back. Latent; fold into S4-G1's "pick one depot model".

---

## Fix order

1. **Body and death hygiene, one commit:** S4-P1 (ControlRig paths), raider nav invoker off (from P17), M2, M3,
   M7, S4-P9, S4-P10. All XS, all independent of user answers.
2. **Movement:** S4-P8 first, then S4-P7 on the same helper, with M6, M4 and the no-progress timeout.
3. **Camp accounting:** S4-P2 + S4-P3 (with the `EndPlay` reconcile) + M5. **Then S4-G6 immediately**, moved up
   from step 10. Test with the time-skip cheat (`PendingTimeSkipSeconds`).
4. S4-P5, then S4-P6 (**Q2**).
5. S4-P4 (**Q1**).
6. S4-P11.
7. S4-G1 + S4-P13 + S4-P14 (**Q3**). S4-G2 + S4-G3 + S4-P12 (**Q4**).
8. Keep-or-delete calls: S4-G4/P15 (**Q5**), S4-G5/P16 and S4-G7 (questions missing from the list), S4-G8 (**Q6**).
   Rest of S4-P17 when convenient.

## Overall verdict

**AGREE AFTER FIXES.**
- The audit is accurate; no finding is refuted.
- Must change before implementing: S4-P1 (wrong asset paths), S4-P7 (the sweep strands raiders at their own
  camp and can make raids endless), S4-P14 (leftover cannot live on the stored instance), S4-P5 (order after
  P10, dead test), S4-P3 (leak on destroy).
- Re-rank: S4-G6 up to step 3; S4-P12 down into S4-G2.
- Docs to correct in the implementing commit: CLAUDE.md priorities #7 and #9 to 🟡.
