# Fable sign-off: hands, harvest, chase, collision and VERA

Diff reviewed: `0099a3c3..e2095725`. Three passes, one agent at a time, 2026-12-21. Static reading only.

**Status 2026-12-21: all 11 findings checked against the code and fixed** in the commit that adds this file. The fixes themselves have not been compiled in Unreal yet. While fixing hotbar finding 1, one more problem turned up and was fixed too: `OnRep_Placement` and `OnRep_Quantity` on `UQRItemInstance` were empty, so a co-op guest's grid would not have redrawn after a server-side move.

## Hotbar and saves: sign-off

### 1. [major] Pre-existing, not from this diff: grid Equip / Remove / Destroy / Drop run on the co-op client with no server call
`QuietRiftEnigma/Private/QRInventoryGridWidget.cpp:1226`

- Scenario: Co-op client opens the inventory, right-clicks a rifle and picks Equip (or Drop / Destroy, or clicks a hand slot). The change is made only to the client's local copy. The client sees the rifle in hand (or gone, or a ground item that only exists on their machine), while the server still has it in the grid. Fire, use and the hotbar then act on the server's state, so the gun does not shoot and the dropped item cannot be picked up by anyone. Solo and the listen host are unaffected. The new RequestBind path does go through the server correctly; it is the only grid action that does.
- Evidence: QRInventoryGridWidget.cpp has no HasAuthority check and no Server_ RPC anywhere (grep). Case 1 calls Inventory->TryEquipToHandSlot(Item) (line 1226), case 8 calls Inventory->ConsumeInstance (line ~1270), case 9 calls Hotbar->DropInstance (line 1304), HandleEquipSlotClicked calls TryEquipToHandSlot / TryEquipToOffhand (lines 596-599), RemoveGear calls ClearHandSlot / ClearOffhand (lines 636-637). None of those inventory functions check authority (QRInventoryComponent.cpp 288, 313, 357, 392, 405), and DropInstance (QRHotbarComponent.cpp 495) spawns the AQRWorldItem locally. The same calls exist at 0099a3c3 (lines 1131, 1171, 1190), so this predates the diff.
- Fix: Route these grid actions through server RPCs on the character or inventory component (as RequestBind does), validating that the instance is carried by the caller; until then, refuse them in the widget when the owner lacks authority.

### 2. [minor] Drop key and ammo readout ignore a held item that is not on the quick bar
`QuietRiftEnigma/Private/QRCharacter.cpp:2202`

- Scenario: Hold an axe on slot 1, right-click it and pick 'Off quick slot 1' (the item stays in hand by design), or equip an unbound rifle from the grid. Press G: nothing drops, and a held BLD_ piece does not open build mode. With the unbound rifle the ammo readout is hidden. Solo and co-op both.
- Evidence: BindItem(Slot, nullptr) keeps the hand and calls SyncActiveToHand (QRHotbarComponent.cpp 223-230); a grid equip reaches the same SyncActiveToHand via HandleOwnerInventoryChanged (line 87). Both set ActiveSlotIndex = HandSlotIndex() = -1 (lines 192-201). DoDropHeld reads Hotbar->GetActiveItem() (QRCharacter.cpp 2202), which is null, so the wildlife / BLD branches are skipped and DropActiveItem(-1) -> DropInstance(nullptr) returns nullptr (QRHotbarComponent.cpp 490-497). QRAmmoHUDWidget.cpp 171 uses GetActiveItem() the same way. DoUseHeld already reads Inventory->HandSlot (QRCharacter.cpp 2596).
- Fix: In DoDropHeld use Inventory->HandSlot.Get() as Held and call Hotbar->DropInstance(Held, -1); in UQRAmmoHUDWidget::RefreshAll read the owner inventory's HandSlot instead of GetActiveItem().

### 3. [minor] Mid-session load (qr load): the new refill re-equip fires inside ApplyInventory and leaves an item in hand that the save had stowed
`QuietRiftEnigma/Private/QRHotbarComponent.cpp:72`

- Scenario: Survival start, no rig or pack: the starter canteen is the first inventory item and sits on slot 1. An autosave is written with it stowed. The player then selects slot 1 (canteen in hand) and runs the console QuickLoad. After the load the canteen is in hand with slot 1 active, although the save had empty hands. Nothing is lost or duplicated. Only happens when the first restored instance has the same item id as the slot that was active before the load.
- Evidence: QuickLoad applies onto the live host pawn (QRGameMode.cpp 608 -> ApplyLoadedDataToPlayer -> ApplyInventory at 690). ApplyInventory empties Items and nulls HandSlot without touching the hotbar (QRSaveSnapshotLibrary.cpp 103-111), then the first ForceAddByDefinition broadcasts OnInventoryChanged (QRInventoryComponent.cpp 213-233). HandleOwnerInventoryChanged finds the stale slot dead, FindRefill returns the just-added instance, and because i == ActiveSlotIndex (stale), HandSlot is null and SwapPhase is none it calls TryEquipToHandSlot(Refill) (QRHotbarComponent.cpp 67-86). With no saved Hand entry nothing puts it back; the Placed loop then writes grid coordinates onto the in-hand instance via TryMoveItem (no Items.Contains check, QRInventoryComponent.cpp 841), and RestoreHotbar ends with RestoreActiveSlot(-1, false), which keeps the hand (QRGameMode.cpp 966-968).
- Fix: At the top of AQRGameMode::ApplyLoadedDataToPlayer, before ApplyInventory, null every Player->Hotbar->Slots entry and set ActiveSlotIndex = -1 (RestoreHotbar rewrites them afterwards), so the prune has nothing to refill during the restore.

Checked and fine:

- Read-only static review; nothing compiled or run.
- One place per instance through the swap: TryEquipToHandSlot removes the incoming item from Items and from the offhand before publishing it, then returns the previous hand item to Items by the same instance (AddUnique, 'needs space' tray if no cell). TryEquipToOffhand now moves hand to offhand instead of copying. No path found that loses or duplicates.
- Cancel mid-lower: ResolveSelect + KeepsHand turn the same item back up; the hand is not touched and the timer is replaced with OnSwapFinished.
- Retarget mid-lower and rapid scroll: only SwapTargetSlot changes, the single midpoint timer stays, the hand changes once. StepSelection runs on the server from the server's current target.
- Retarget mid-raise starts a new lower from the current alpha; a repeat of the slot coming up is ignored.
- Target dropped, eaten, crafted away or unbound mid-swap: the slot is pruned (or refilled) before the midpoint; the midpoint re-reads the slot and requires IsValid + CarriesLoose, otherwise keeps the hand.
- Held item dropped or drained mid-swap: ConsumeInstance / TryRemoveItem null HandSlot, the midpoint sees Previous == null and just equips the target. Use, fire, reload and swings are refused while IsSwapping; a pending swing lands no blow if a swap started.
- Death mid-swap: the pawn is kept (Revive), the timer completes normally, no inventory change on death.
- Full storage at the midpoint: the stowed item stays in Items unplaced and Client_StowedWithoutRoom fires for the owner.
- Each item on at most one slot: BindItem, AssignSlot, FindRefill (FindSlotOf < 0) and RestoreHotbar (Claimed set) all enforce it.
- Slot references do not dangle: every inventory mutation that removes an instance broadcasts OnInventoryChanged, and the prune clears or refills on authority. Refill requires same id, valid, not broken, unbound.
- Drop does not refill the slot (bSuppressRefill around ConsumeInstance); the later ForgetInstance is a no-op because the prune already cleared the slot.
- Server validation: Server_RequestBind checks slot range, that the instance is in the caller's own Items / hand / offhand, and IsQuickUsable. Server_SelectSlot checks range. Server_StepSelection only uses the sign.
- Swap phase cannot stick on the server: every Lower sets a timer to OnSwapMidpoint, which always moves to Raise and sets the OnSwapFinished timer; RestoreActiveSlot and EndPlay clear the timer and reset the phase. HandsSlotState::LockedByAction is never set anywhere.
- Client visual clock: OnRep_Swap handles Lower, Raise, and a missed Raise (phase None while locally lowering turns it back up). A local Raise decays to alpha 0 by itself. Fire/use gating on clients reads the replicated SwapPhase, which follows the server.
- Save during a swap: slots, ActiveSlotIndex and HandSlot are captured consistently before the midpoint (old item) and after it (new item).
- Save v15: HotbarSlotGuids captured in BuildSaveData, QRCurrentSaveVersion = 15, migration step present. InstanceGuid is saved and restored per item (CaptureOne / ApplyInstanceFields), so the GUID match works; new stacks from split, pickup and transfer get fresh GUIDs.
- Pre-v15 saves: empty Guids skips step 0 and the id match runs as before; the active slot claims the hand instance first.
- RestoreHotbar sets the active slot through RestoreActiveSlot, which also clears any pending swap timer and phase.
- No certain UHT or MSVC error found in the hotbar header, component, logic header, save types or migration code.

## Swing and harvest: fix-first

### 1. [critical] Compile error: SurfaceCreature used without its namespace
`QuietRiftEnigma/Private/QRCharacterTools.cpp:494`

- Scenario: The game module does not build. MSVC reports C2065 'SurfaceCreature': undeclared identifier in AQRCharacter::ResolveToolSwing, so nothing in this pass can be played.
- Evidence: QRCharacterTools.cpp:52 declares `constexpr uint8 SurfaceCreature = 255;` inside `namespace QRToolSwingDetail`. Line 494 writes `Surface = SurfaceCreature;` unqualified inside an AQRCharacter member. There is no `using namespace QRToolSwingDetail` and no AQRCharacter member of that name (grep over Source finds only lines 52, 494 and 526). Line 526 and every other use in the function (`QRToolSwingDetail::SwingCreature`, etc.) is qualified.
- Fix: Line 494: `Surface = QRToolSwingDetail::SurfaceCreature;`

### 2. [major] Every pickaxe node is treated as a tree: picks 'fell' rocks, F on rocks gives twigs
`QuietRiftEnigma/Private/QRHarvestRules.h:14`

- Scenario: Hold the Stone Pick and left click a Stone outcrop (or Razorstone, Fluxstone, Magnet, Sunwire, Frostspark, Darkglass, Vitrified). The HUD shows 'Chopping 1 / 4' with a wood chop sound; on the fourth hit the whole node empties in one batch (0.6 x remaining charges), the message is 'Timber!', and a streamed rock tips over and sinks like a trunk. The intended 'one charge per WorkPerYield hits' path never runs for ore. The outcrop's bare-hand yields (stone chunk, sparkstone shard) are also silently re-gated to Tool.Knife, so the pick no longer gives them. With F on the same rock, bare hands get 1-2 MAT_BRANCH 'dead twigs' twice, then 'No more dead twigs in reach'; the rock's hand yields are unreachable. The F half was already present since 108d1a09; this diff adds the felling half and makes F take the twig branch even with a tool in hand.
- Evidence: QRHarvestRules.h:14 `Y.RequiredToolTag.ToString().Contains(TEXT("Axe"))`: FString::Contains defaults to ESearchCase::IgnoreCase, and the pick tag is "Tool.Pickaxe" (QRGameplayTags.cpp:185), which contains "axe". So QRIsTreeNode is true for every AQRMineralNode kind with a Pick yield (QRMineralNode.cpp:146-205). QRCharacterTools.cpp:369-370 then runs QRGateTreeYields (stamps Tool.Knife on every untagged yield not named BRANCH/STICK). Line 390 repeats the same Contains test, so `bAxeYield` is true for the Pick yield and line 394 sets `bFelling = bTree && bAxeYield`. Lines 429-439 take the felling branch: AddWork to GetWorkToFell() (4 for rock heights), then Node->Fell(), which calls Harvest at 0.6 x charges, zeroes the node and Multicast_Topple (QRHarvestableBase.cpp:320-341). `bWood = bTree` at line 372 gives the Wood surface and chop sound. F path: QRCharacter.cpp:1663-1664 and the now unconditional `if (bTree)` at 1695 give twigs instead of Harvest().
- Fix: Compare tags instead of substrings in both places: a yield is an axe yield when `Y.RequiredToolTag == Tool_Axe || Y.RequiredToolTag == Tool_HeavyAxe` (or at least pass ESearchCase::CaseSensitive to Contains). Apply in QRIsTreeNode (QRHarvestRules.h:14) and at QRCharacterTools.cpp:390.

### 3. [minor] A blade stroke on a tree wipes axe felling progress, and blade strokes alone turn the tree into a stump with no logs
`QuietRiftEnigma/Private/QRCharacterTools.cpp:453`

- Scenario: (a) Chop a Smokebark 3 / 4 with the stone axe, switch to the stone flake for one stroke of bark (or a co-op partner does it), switch back: the next axe hit reads 'Chopping 1 / 4'. (b) Three flake strokes on a Smokebark (MaxHarvestCharges 3) deplete it: it shrinks to a stump with no topple and no logs, and the axe then gets 'Nothing left on it' for the 72 h regrowth. (b) is the old F-with-knife charge cost carried into the swing path.
- Evidence: WorkDone is one counter per node (QRHarvestableBase.h, `int32 WorkDone`). The non-felling branch, QRCharacterTools.cpp:451-457, does `Done = Node->AddWork(1)` on top of the axe's total, `Done >= Need` (Need is 1 for a blade) is true, then `Node->ResetWork()`. The same branch calls `Node->Harvest(Use, 1.0f)`, which does `--RemainingCharges` and marks the node depleted at 0 (QRHarvestableBase.cpp:487-503), the same charges Fell() pays out as logs.
- Fix: In the non-felling branch on a tree node, do not touch WorkDone (grant the blade yield directly, no AddWork / ResetWork), and do not let a blade stroke take a tree's last charge (refuse with a message when RemainingCharges <= 1, or roll blade yields without spending tree charges).

### 4. [minor] Swing always lands on the node whose interact sphere the camera is inside
`QuietRiftEnigma/Private/QRCharacterTools.cpp:344`

- Scenario: Stand against tree A (inside its 90 cm interact sphere) and swing the axe at tree B a step away: every blow counts on A, never B. The same happens standing inside any large walk-through plant's sphere: the axe reports 'Nothing to cut. Gather it by hand (F).' and takes quarter wear instead of hitting the trunk in front of you.
- Evidence: Line 344 sweeps a 9 cm sphere from the eye on InteractTraceChannel. A sweep that starts overlapping returns that shape as a blocking hit with Distance 0 (bStartPenetrating). Line 347 `NodeHit.Distance <= Hit.Distance + 1.0f` then always prefers it over the Visibility hit on the trunk actually aimed at. Interact spheres are up to 90 cm radius centred up to 90 cm above the ground (QRHarvestableBase.cpp:157-160), and up to 100 cm for forest-instance nodes (QRResourceForest.cpp:106), so the eye is inside when standing next to the node.
- Fix: Ignore a start-penetrating interact hit when the Visibility sweep hit a different harvestable: `if (NodeHit.bStartPenetrating && Cast<AQRHarvestableBase>(Hit.GetActor()) && Hit.GetActor() != NodeHit.GetActor())` keep `Hit`.

Checked and fine:

- One contact per swing: BeginToolSwing arms a single SwingTimer and ResolveToolSwing does one sweep pair; the server gate ServerNextSwingTime (0.85 x cycle) bounds a spamming client; reach and aim are computed on the server, not sent by the client.
- No harvesting through walls: the nearer of the Visibility hit and the interact-channel hit wins (QRCharacterTools.cpp:342-351).
- Fell pays out once: Harvest decrements, then Fell zeroes charges and calls OnDepleted only if Harvest did not already; a second player resolving in the same frame hits CanBeHarvested() false and gets SwingDepleted with no yields.
- Streaming out mid-topple loses nothing: yields are granted in the same call as Fell; the topple is a cosmetic timer on the node and dies with it.
- Depleted state persists: AQRResourceStreamer::SyncMemory reads bIsDepleted / RemainingCharges on unload, on the regrowth tick and for saves; SpawnSlot restores a stump with RestoreCharges(0). WorkDone is reset on regrow and restore.
- Miss, out of range, broken tool and depleted node grant no yields; miss applies no wear; a broken tool contributes no tool tags and deals no creature damage.
- Wear goes to the swung instance: SwingItem is a weak pointer checked against HandSlot at contact; swapping, dropping or starting a hotbar swap mid-swing cancels the blow; a broken tool stays in the hand as a broken instance, nothing is freed.
- Swing state cannot stick: it is time-based only (NextSwingTime, ServerNextSwingTime, SwingVisStart); bFireHeld is cleared when a menu or cursor is up.
- Full inventory: GrantHarvestYields drops the remainder as an AQRWorldItem at the feet (AlwaysSpawn) and reports the count; same code the F path used before, now shared.
- F on non-tree nodes with bare-hand yields still calls Harvest with an empty tag exactly as bare hands did before; item definition lookup is unchanged (FindById).
- Third-person swing replication: SwingSerial is COND_SkipOwner, the host starts the visual for remote swings, the owner starts it locally; no double start.
- Held pose: recoil, gather reach, swing and hotbar lower are composed in one place; no other code writes HeldItemMesh or ArmsMesh relative transforms per frame, and the mesh is unhidden with one settling write when the swap ends.
- PreferredMeshPath returns an empty string for ids without a catalog mesh, so the held mesh and world item fall through to the existing SM_<ItemId> lookup.
- The flora subclasses' own no-argument Fell() UFUNCTIONs only hide the new base Fell(tag, direction); the swing calls the base through an AQRHarvestableBase pointer.

## Chase, gait, collision, VERA: fix-first

### 1. [major] A stalled chase makes the predator flee from a target that never hurt it
`QuietRiftEnigma/Private/QRWildlifeAIController.cpp:1334`

- Scenario: A Hookjaw sees the player standing in a creek pool (or a Glasshorn, flee 780 vs charge 650, that outruns it). It gains no 150 cm in the first 5 s. At about t+5.25 s it logs '[QRChase] ... (no progress)' and runs away from the player or the grazer in the Fleeing state, instead of wandering. It also sets HomeLocation where the flee ends. The same happens when a pack-mate's herd alert hands it a target it had marked unreachable: it flees from a player who only stood there. MANUAL_EDITOR_TASKS.md line 38 expects 'go back to wandering'.
- Evidence: All three stall calls pass bFlee = Now < PushedTargetUntilSec (lines 1281, 1307, 1334). The comment says 'One that hurt it is fled from', but PushedTargetUntilSec is not a damage stamp. The predator's own detection edge calls WildlifePawn->NotifyThreat(CurrentTarget) (lines 1126, 1156, 1388). That runs OnThreatDetected (Stalking), then AIC->SetThreatTarget (QRWildlifeBase.cpp:744), which sets PushedTargetUntilSec = Now + 8 (line 113). AlertHerd does the same for every pack-mate (QRWildlifeBase.cpp:884). ChaseStalled's window is 5 s (QRLocomotion.h:120), shorter than the 8 s memory, so any chase that stalls from the start reaches DisengageTarget with bFlee true and takes the RequestRoam(PickFleeTarget) / SetState(Fleeing) branch (lines 803-809).
- Fix: Give the controller a damage-only stamp (for example HurtByTargetUntilSec, set from the TakeDamage_Wildlife path at QRWildlifeBase.cpp:686 for the damage causer) and pass bFlee = Now < HurtByTargetUntilSec && CurrentTarget == HurtBy at lines 1281, 1307 and 1334.

### 2. [major] Unreachable memory never re-tests reach, so a reachable or attacking player is ignored or fled from for 25 s
`QuietRiftEnigma/Private/QRWildlifeAIController.cpp:771`

- Scenario: The player stands on a 2 m rock or wreck deck and the predator gives up ('no progress'). The player drops straight down beside it, or steps 3 m out of the water onto the bank. For up to 25 s the predator will not acquire them. If the player hits it, it runs away instead of fighting, because the hit makes Pushed live. Second case: the player leaves, the predator re-acquires them on open ground, and the chase passes within 5 m (2D) of the old spot. The chase is dropped at once with 'target still out of reach'.
- Evidence: IsUnreachable (lines 771-777) is only Unreachable == Target && Now < UnreachableUntil && DistSquared2D(Target, UnreachableAt) < 500^2. It is 2D, so a vertical move off a ledge counts as zero. It has no path or reach test. ScanForPrey skips the player on it (line 423). The pursuit branch runs it every think before the InReach test (lines 1279-1283), so a target standing inside attack reach is still dropped. The memory is never cleared when the target moves away, only gated by distance, so it applies again when the target comes back inside the radius.
- Fix: In the pursuit branch, test InReach first and clear Unreachable when it passes. In IsUnreachable use the 3D distance with a smaller radius (about 200 cm), and Reset() Unreachable the first time the target is seen outside the radius. Do not apply the IsUnreachable disengage at line 1279 to a target that just damaged the animal and is in reach.

### 3. [minor] Measured mesh yaw is overwritten on co-op clients
`QuietRiftEnigma/Private/QRWildlifeBase.cpp:322`

- Scenario: Co-op client, and any animal whose skeleton measures a non-zero yaw (a Fab body authored down +Y; the Blender creatures measure 0 and are unaffected). The host sees it facing its travel. The client sees it turned 90 degrees, walking sideways. I could not confirm from the repo that any shipped wildlife mesh measures non-zero; the colony dog is the candidate.
- Evidence: AQRWildlifeBase is a replicated ACharacter (bReplicates, QRWildlifeBase.cpp:35). ACharacter caches the mesh offset in PostInitializeComponents (CacheInitialMeshOffset). On simulated proxies UCharacterMovementComponent::SmoothClientPosition_UpdateVisuals then sets the mesh relative rotation to MeshRotationOffset * GetBaseRotationOffset() every frame. ApplyBodySizing runs later, in BeginPlay (line 583), and QRMeshFacing::Apply only calls SetRelativeRotation (QRMeshFacing.cpp:136). Nothing in the module calls CacheInitialMeshOffset (grep found none). Before this diff the value written was ZeroRotator, which matched the cached C++ default, so this is new. This rests on engine behaviour, not on code in the repo.
- Fix: At the end of ApplyBodySizing call CacheInitialMeshOffset(MeshComp->GetRelativeLocation(), MeshComp->GetRelativeRotation()).

### 4. [minor] A preview requested from an OnLineEnded listener is overwritten by the line the arbiter had already started
`QuietRiftEnigma/Private/QRVeraSubsystem.cpp:295`

- Scenario: A settings page chains previews by calling PreviewTone from its OnLineEnded handler. A health warning is showing with a study line queued behind it. The warning ends, the listener starts a preview, and OnLine(preview) fires. Then the study line is presented over it. The UI shows the study line while the arbiter is timing the preview, and no OnLineEnded is ever sent for the preview. The same order problem exists in Deliver's Interrupted case (lines 245-247), where EndShowing(true) is broadcast before Present(Line).
- Evidence: In Pump, Arbiter.Advance has already made Next the current line before EndShowing(false) broadcasts OnLineEnded (line 295). A nested PreviewTone calls Deliver, and Offer returns Interrupted, since Requested outranks Discovery or Ambient. The nested EndShowing is a no-op because ShowingLine was already cleared, and the nested Present shows the preview. The outer Pump then runs Present(*Next) (line 300) without checking the arbiter. Present sets ShowingLine to the study line and calls Waiting.Remove(Arbiter.Current.Key), which is the preview's key, so the study line's Waiting entry stays until the stale sweep.
- Fix: In Pump, after the EndShowing broadcast, present Next only if Arbiter.bShowing && Arbiter.Current.Key == Step.Next.Key. In Deliver's Interrupted case, apply the same check on Entry.Key before Present(Line), or broadcast OnLineEnded after ShowingLine is set to the new line.

Checked and fine:

- Read-only static review; nothing was compiled or run.
- Scope A: every DisengageTarget path ends in a kicked move with state Wandering or Fleeing (a surfaced Shellmaw then reburies through its own branch); it never leaves the animal Idle with no dwell.
- Scope A: a predator cannot re-acquire the same target at once. RestUntil is pushed 8 s, ScanForPrey filters the remembered target for both wildlife and players, and a moving prey leaves the 5 m mark so it stays huntable.
- Scope A: the chase stall timer and path-fail count reset on a new target, on leaving pursuit, and on every in-reach think, so a steady approach or an ongoing melee never counts as a stall.
- Scope A: the Attacking hysteresis band cannot lock out attacks. The in-reach test runs first and calls TryAttack, the band applies only in Attacking with sight, and it is bounded by the same 5 s timer.
- Scope A: juvenile following is untouched (PickWanderTarget pull, PickFleeTarget lane, and the 4500 guard check are outside the diff), and the gait rate still uses bJuvenile.
- Scope A: QRMeshFacing::Apply sets an absolute yaw, so BeginPlay plus EnsureLeaderBody plus RefreshOutfit re-entry is idempotent. Wildlife applies it once, in ApplyBodySizing; no species subclass sets its own mesh yaw. AQRNPCActor is not an ACharacter, so client smoothing does not touch its mesh. The facing cache is keyed by FObjectKey, so it is safe against reused pointers.
- Scope A: the UE mannequin (toes down +Y) measures yaw -90, which turns +Y onto +X, matching QRNPCMovement and QRRaidPartyAI turning the actor toward travel.
- Scope A: gait. Backward travel always picks Walk with a negative rate (never Run) for wildlife and NPCs. Every branch of TickAnimSwap now sets the play rate after PlayAnimation, and only Walk/Run clips are reversed, so Pounce, idle and death stay forward. An NPC teleport is not read as a sprint.
- Scope A: the dog's new Gap < 260 guard only skips the last-resort direct step that pointed away from the host.
- Scope B: GuardPawnCollision runs only from one-shot build functions (BuildWreck stage 0, DressCradle, DressCreekBanks, BuildRingB behind bSectionBuilt), never per tick, and runs the same on host and client.
- Scope B: the bounds box is added only when the mesh has no pawn collision and its scaled size is 450 cm or less, so walk-in wrecks never get one. It is a WorldDynamic object type, so the WorldStatic ground traces for loot, plants and nodes still pass. No loot is spawned inside the guarded props.
- Scope B: QRWreckAssembly now accepts Complex-As-Simple meshes as blocking and leaves pieces without collision as NoCollision with nav off, as before.
- Scope C: preferences are keyed per local-player index, sanitised on load (Flirtatious without the opt-in reads back as Professional), saved on each change, and reloaded if the index changes.
- Scope C: a preview does not touch HealthGate, LastGreeting, the codex or the world. It plays in Silent and survives SetFrequency(Silent) and the death purge, because Requested is always permitted.
- Scope C: an Urgent line interrupts Requested, Discovery and Ambient at once. The same event never queues twice, the health gate fires once per crossing and re-arms at 35%, and death disarms it.
- Scope C: Silent blocks Urgent, Discovery and Ambient; Essential allows Urgent only; going quieter cuts the showing line and purges the queue.
- Scope C: a world change resets the arbiter, queue, gate and greeting clock and sends OnLineEnded. Timing uses FPlatformTime, so pausing in a menu does not freeze a subtitle.
- Scope C: ticker lifetime. It is added in Initialize, removed in Deinitialize, and bound with CreateUObject, so a destroyed subsystem is not ticked.
- Scope C: no broadcast happens while the Waiting map is being iterated, and Present takes its line by value, so listener re-entry cannot invalidate an iterator or a pointer.
- Scope C: both hooks run on the owning local controller only (ForController returns null for remote players on the host). The study line fires only when the species was not yet Known, and RecordFauna makes it Known, so repeats stay quiet. Lines name no subject.
