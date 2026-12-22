# 10. Screens audit, guests running the colony, colony actor index

Date: 2026-12-22. Static work: nothing here was run in the editor.
Checks run: CompileCheck on 19 files (0 errors, 0 warnings), and the five
rule tests (directive_rules, crop_rules, leadership, workforce,
mission_rules) pass. Saves stay v16: no save struct changed.

Paths are under `QuietRiftEnigma/Source/QuietRiftEnigma/`.

## Part 1. Screens: what I found and what I fixed

| # | Finding | Where | Status |
|---|---|---|---|
| 1 | A green cross stayed at screen centre all game. The scope's two reticle lines were never hidden with the scope. | `Private/QRScopeOverlayWidget.cpp:61,109` | Fixed: hidden unless scoped. |
| 2 | Scope porthole was a wide slot at 21:9 (side bars fixed at 20% of width). | `Private/QRScopeOverlayWidget.cpp:78-90` | Fixed: side bars are sized from the widget's own size so the porthole stays square. Recomputed only when the size changes. |
| 3 | Dialogue box had one way out: clicking Continue. No Esc, no Enter. | `Private/QRDialogueWidget.cpp:97` | Fixed: Enter, Space or E continue; Esc closes the box. Button reads "Continue / Enter". |
| 4 | Mission tracker showed the mission row id when a template had no name, and the abandon list and the "Mission lapsed" toast did the same. | `Private/QRMissionDirector.cpp:546` (`GetMissionTitle`) | Fixed: one resolver. "Collect X", "Hold V to study X", the template name, else a plain job name. Never the id. |
| 5 | A leader request's long detail text sat in the tracker's narrow, right-aligned, non-wrapping count column. It would overlap the title at 1280x720. | `Private/QRMissionHUDWidget.cpp:404-415` | Fixed: detail wraps under the title; the right column keeps only the count and the distance. |
| 6 | Tracker scanned every colonist actor twice a second per player, and rewrote every label each refresh. | `Private/QRMissionHUDWidget.cpp:294` | Fixed: reads the replicated board; text is set only when it changes. |
| 7 | Ammo panel showed an item id when a weapon or arrow had no display name. "JAM" did not say what to do. | `Private/QRAmmoHUDWidget.cpp:201,237-241` | Fixed: readable name; the reserve line reads "Press R to clear" / "Clearing the jam". |
| 8 | Journal entry with no written name showed its row id. | `Private/QRCodexWidget.cpp:128` | Fixed: readable name. |
| 9 | Creative browser texts were developer notes ("Check the Asset Manager scan paths", "Check your hotbar and game mode"). | `Private/QRCreativeBrowserWidget.cpp:249,285,291` | Fixed: reworded for a player. |
| 10 | Settlement panel and villager talk stayed open under the death screen (death disables input, so they could not be closed). | `Private/QRSettlementWidget.cpp:129`, `Private/QRColonistTalkWidget.cpp` NativeTick | Fixed for these two: they close when the player is dead. The others need line C4 below. |
| 11 | Settlement panel opening line said "Select a record to inspect it." | `Private/QRSettlementWidget.cpp` OpenAt | Fixed: says what to do at a depot and at an office. |
| 12 | Depot move feedback read "Moved 3 / 0 left in place". | `Private/QRColonyBoard.cpp` Run | Fixed: "Moved 3." or says which side had no room. |
| 13 | Villager talk used an anonymous namespace (unity build rule). | `Private/QRColonistTalkWidget.cpp:22` | Fixed: `QRTalkMenu`. |
| 14 | Pause menu: hard-coded red, "Saving unavailable.", "Save failed". | `Private/QRPauseMenuWidget.cpp` | Fixed: `QRFieldUI::Alert`; texts say to try again. |

Checked and left as they are (no fault found): main menu (two-press
overwrite, join panel, travel failure restores the buttons), settings
(Esc closes, undo and defaults work, VERA and ATLAS untouched), loading
screen, death screen (hit-test invisible, text changes once a second).
No widget I own scans actors or builds strings every frame: settlement
1 Hz, talk 4 Hz, tracker 2 Hz, the rest on events.

Against the GDD v1.5 HUD spec: no compass, minimap or clock is shown by
any widget I own. The mission tracker sits top right; the spec says "top:
none persistent". It hides itself when there is nothing to track, so I
left it. Your call if it should be on a key.

### Not fixed, with the reason

- 1280x720 and 21:9 were read from the layout code, not seen. Every sheet
  sits in a scale-down box inside a 3-4% safe margin, so it should shrink
  and not clip. Needs eyes in PIE.
- Dialogue Esc closes the box only. `UQRDialogueComponent::EndConversation`
  is private and the component is not mine. See line C5.
- Pause menu on a guest does not pause anything (the server keeps running).
  The menu does not say so. Quit to Desktop is one click. Both are design
  choices; left.
- Creative browser cards show item ids. It is the builder's tool; left.
- Other modals (journal, inventory, crafting, research, build selector)
  can stay open under the death screen. Needs line C4.

## Part 2. Guests run the colony

How it works now:

- `UQRColonyBoardComponent` (`Public/QRColonyBoardComponent.h`): a
  replicated record on the game state. Missions with resolved titles,
  counts, hours left, whether they can be abandoned; each staffed desk's
  note; the stalled crew's request; the open survey goal. The mission
  director fills it once a second (`Private/QRColonyBoard.cpp:358`) and
  at once on mission events on the host.
- `UQRColonyRelayComponent` (same header): one per player pawn, added by
  the director (`QRColonyBoard.cpp:346`). The panel calls
  `Server_Order(Site, Action, Subject, ItemGuid, Record)`. The server
  runs `QRColonyOrders::Run` (`QRColonyBoard.cpp:162`) and answers with
  `Client_Answer(sentence, done)`. Host and guest use the same path.
- Server checks: player alive; site is a depot or an office, school or
  bunk; within 6 m; the villager is a living member; the stack is found
  by its instance id in the right inventory; farm beds within 80 m of the
  depot; trial costs are reserved before anything is taken. All the game
  logic that lived in `UQRSettlementWidget::Execute` moved there
  unchanged.
- The settlement panel (`Private/QRSettlementWidget.cpp`) no longer needs
  authority. It keeps the two-press confirmation locally (abandon, burn,
  promote, dismiss, trials), then sends ids. A guest's rows redraw 0.45 s
  after an answer so replication has landed.
- Mission tracker reads the board, so a guest sees missions once line C2
  is in.
- Villagers: the name now replicates (`NetName`), and the follow / hold
  order (`OrderNote`), so the talk menu and the roster read right on a
  guest (`Private/QRNPCColonist.cpp:533`). Talk and recruit already went
  through the server.
- Every player now counts: pickups by a guest advance fetch missions, any
  player reaching a scout site completes it
  (`Private/QRMissionDirector.cpp:711`), and leader requests, withdrawals
  and lapsed missions are toasted to everyone (`TellAll`,
  `QRColonyBoard.cpp:337`).

### Lines for you

C1. `Private/QRCharacter.cpp:1156-1160`, in `TryInteract`: delete the block

```cpp
if (!HasAuthority())
{
	NotifyHUD(FText::FromString(TEXT("Settlement controls are host-only.")));
	return;
}
```

C2. `Private/QRCharacter.cpp:570-584`: create the tracker for every local player:

```cpp
if (MissionHUDClass)
{
	MissionHUD = CreateWidget<UQRMissionHUDWidget>(LocalPC, MissionHUDClass);
	if (MissionHUD)
	{
		MissionHUD->AddToViewport(/*ZOrder*/ 10);
		const AQRGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AQRGameMode>() : nullptr;
		MissionHUD->Bind(GM ? GM->MissionDirector.Get() : nullptr);
	}
}
```

C3. Optional, removes the up-to-one-second wait before a panel can send:
in the `AQRCharacter` constructor
`CreateDefaultSubobject<UQRColonyRelayComponent>(TEXT("ColonyRelay"));`
(include `QRColonyBoardComponent.h`). The director skips pawns that
already have one.

C4. `Private/QRCharacter.cpp:3342`, top of `Client_ShowDeathScreen_Implementation`:
close what is open, or it sits under the death screen with no input:

```cpp
while (UUserWidget* Open = GetTopOpenModal())
{
	if (Open == CreativeBrowser) { CreativeBrowser->Close(); continue; }   // it collapses, it is not removed
	Open->RemoveFromParent();
}
```

(use whatever the browser's close call is named; the loop must not spin on it).

C5. `Public/QRDialogueComponent.h:160`: make `EndConversation()` public.
Then in `QRDialogueWidget.cpp` the Esc branch can call it before
`HandleEnded()`, so the speaker is not left mid-line.

C6. `AQRFarmPlotActor` does not replicate. A guest's depot panel
therefore shows no FARM BEDS section (the orders themselves already work
through the relay). Needs `bReplicates = true` plus replicated
`PlantedSeedId`, `bHarvestable` and the risk state behind `RiskReport()`,
`AtRisk()`, `SoilIsToxic()`, `IsLimed()`, `PressureNow()`. Then also
replicate `CropContam` on the colonist (mine; one line when you do it).

C7. Review 06 finding 5 (a bed's F press goes to the nearest player) is
unchanged: `OnInteract` still does not carry the presser.

## Part 3. Colony actor index

`UQRColonyActorIndex` (`Public/QRColonyActorIndex.h`), a world subsystem:
`Enter(this)` in BeginPlay, `Leave(this)` in EndPlay, then
`Colonists(World)`, `Depots(World)`, `Benches(World)`. Villagers and
depots register themselves. All scans for them in the files I own now
use it (board, settlement panel, departments, leader directives, mission
director, depot, colonist).

Lines for you, when convenient:

- `AQRCraftingBench::BeginPlay` (`Private/QRCraftingBench.cpp:179`) add
  `UQRColonyActorIndex::Enter(this);`, and `Leave(this)` in its EndPlay.
  Benches then come from `UQRColonyActorIndex::Benches(World)`.
- Remaining scans: `QRGameMode.cpp` (8), `QRBuildModeComponent.cpp` (3),
  `QRHaulerComponent.cpp` (3), `QRCharacterCamp.cpp`, `QRFramePiece.cpp`,
  `QRGameModePlaytest.cpp` (1 each). Replace
  `for (TActorIterator<AQRNPCColonist> It(W); It; ++It)` with
  `for (AQRNPCColonist* It : UQRColonyActorIndex::Colonists(W))` and
  `*It` with `It`; same for `AQRDepotActor` and `Depots`.

## Not done

- Guest farm section (C6).
- A guest sees only villagers that are network-relevant to them (150 m by
  default). At the colony that is everyone nearby; a far-off escort is
  missing from the guest's lists. `bAlwaysRelevant` on the colonist would
  fix it at some network cost. Your decision.
- The roster's "carrying" list reads the hauler pack; I did not verify
  that pack replicates, so a guest may see names without loads.
- The first-steps tracker (starter goals) reads the game mode. A guest
  sees missions only.
- The host's open panel does not redraw when a guest changes something;
  it redraws on the host's next press.
- Mission rewards still drop by the first player.
- No rate limit on `Server_Order`.
- Status docs (CLAUDE.md, GDD_IMPLEMENTATION_STATUS.md) not updated.

## PIE checks

Solo:
1. Scope a long gun: black frame with a square porthole and a green cross. Unscope: no cross. Repeat at 21:9.
2. Talk to a story NPC: Enter advances, Esc closes, movement works after.
3. Depot: store a stack, take it back, fill the pack and take again ("no room"). Abandon a mission (two presses).
4. Office: appoint, cycle priority, field work, escort, recall, relieve. Bunk: assign, release. School: start a trial, short on tokens first.
5. Open the depot panel in the first second after spawning: it may answer "The colony is not answering yet"; a second press works.
6. Die with the settlement panel open: it closes, and input returns after respawn.
7. Jam a gun: reserve line says "Press R to clear".
8. Tracker: a leader request shows its detail wrapped under the title; counts update as you carry items.

Host plus one guest (after C1 and C2):
9. Guest repeats 3 and 4. Host sees the result in the world; guest's panel shows the answer and redraws.
10. Guest sees the same missions as the host, and their own distance to a scout site.
11. Guest picks up a fetch item: the count moves for both. Guest walks onto a scout site: it completes.
12. A leader raises a request: both players get the toast.
13. Guest talks to a villager: the right name, "Following you" after Follow, recruit works.
14. Guest walks 5 m from the depot with the panel open: it closes.
