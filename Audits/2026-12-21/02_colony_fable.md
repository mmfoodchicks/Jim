# 02 — Colony slice, Fable static audit (2026-12-21)

Read-only pass over villagers, jobs and leaders, building, crafting and logistics,
missions and directives, and raids. Nothing was compiled or run. Paths are relative
to `QuietRiftEnigma/Source/`. Items already logged in
`Audits/2026-12-10/04_npc_colony_agreed.md` and `06_missions_crafting_agreed.md`
(co-op NPC replication C1–C6, client-side bench queue calls F6-11, `OnFailed`
spam, no long-range pathfinding, host-only management, `AddDirective` has no
caller) are not repeated as findings.

**Result: 0 critical, 1 major, 4 minor.** Most of the slice held up when traced;
the bulk of what is wrong here is code that exists but cannot be reached (section B).

---

## A. Findings (most severe first)

### 1. MAJOR — The leader's food directive is silently dropped whenever three missions are active
- **Where:** `QuietRiftEnigma/Private/QRMissionDirector.cpp:89` (cap check),
  `QRColonyAI/Private/QRLeaderComponent.cpp:253-260` (one-shot broadcast),
  `QuietRiftEnigma/Private/QRGameMode.cpp:339-346` (procedural roll).
- **What happens:** Depot food drops below `FoodBlockerDays`. The leader escalates
  and, on crossing score 100, broadcasts `OnQuestIssued` exactly once.
  `IssueDirectiveMission` returns `NAME_None` when
  `ActiveMissions.Num() >= MaxConcurrentMissions` (3). Procedural missions are
  rolled on a timer until that cap is full and never expire, so three active
  missions is the normal state. The leader is now in `QuestIssued` with no mission,
  and nothing retries. The player sees only the "Colony food is low" toast; no
  "Collect Lattice Tuber" mission appears. After `QuestIssuedTimeoutHours` the
  leader force-resolves, takes a morale penalty (`-Severity * 5`) and the cycle
  starts again, hitting the same cap.
- **Evidence:** the return value of `IssueDirectiveMission` is discarded in
  `HandleLeaderQuestIssued` (`QRMissionDirector.cpp:560-563`); the only caller of
  `OnQuestIssued.Broadcast` is inside the `Escalating` case, which is left
  immediately.
- **Certainty:** certain by reading. How often the cap is full depends on how
  quickly the player clears procedural missions.
- **Smallest fix:** in `IssueDirectiveMission`, skip the cap check (a directive is
  rare and should not compete with procedural missions), or keep a
  `PendingDirective` in the director and retry it from the roll timer and from
  mission completion.
- **Related, same code:** when it does issue, the mission completes when the
  player has *picked up* 6 tubers (FetchItem progress counts pickups, not depot
  stock). The leader's state is resolved separately by depot food level
  (`QRGameMode.cpp:2507-2514`), so a completed mission with the tubers still in
  the player's pocket leaves the leader in `QuestIssued` until the timeout
  penalty. Fix with the same change: resolve the leader issue only from depot
  food (as now) and say so in the mission text, or make the directive count
  depot deposits.

### 2. MINOR — Rations and "food days" count spoiled food
- **Where:** `QuietRiftEnigma/Private/QRGameMode.cpp:2409-2414` (`CountDepotFood`),
  `2446-2457` (`ConsumeDailyRations`).
- **What happens:** both loops accept any item of category Food. The settlement
  training payment (`QRSettlementWidget.cpp:96`) and the roast recipe
  (`QRCraftingComponent.cpp:419`) both require `QRCampFood::Usable(SpoilProgress)`.
  A depot full of rotten meat reports days of food, suppresses the low-food alert
  and the leader blocker, and feeds the colony with no penalty.
- **Certainty:** certain that the filter is missing. Whether depot stock actually
  spoils depends on the depot's inventory component running the spoil tick
  (`QRItems/Private/QRInventoryComponent.cpp:654`) — not verified here.
- **Smallest fix:** add `&& QRCampFood::Usable(I->SpoilProgress)` to both loops
  (ConsumeDailyRations then needs to remove by instance, not by id).

### 3. MINOR — A poorly matched villager standing at a bench makes the player's crafts slower than an empty bench
- **Where:** `QuietRiftEnigma/Private/QRDepartment.cpp:325-343`; used at
  `QRCraftingResearch/Private/QRCraftingComponent.cpp` tick
  (`CurrentTaskTimeRemaining -= DeltaTime*CrewRate`) and
  `QuietRiftEnigma/Private/QRCraftingBench.cpp:293` (research points).
- **What happens:** every second each bench's `CrewRate` is reset to 1.0, then, if
  a villager of the bench's crew role is in Work state within `JobReachCm`, set to
  `clamp(WorkRate*SkillRate, 0.35, 2.0)`. An out-of-specialty worker has
  `Worker() = 1/1.35 = 0.74`, times the mood term (0.84 at morale 30), so about
  0.62. The player's own queue and research at that bench then run at 62 % (down
  to 35 %) until the villager walks away, with nothing on screen explaining it.
- **Certainty:** certain by reading.
- **Smallest fix:** `CrewRate = FMath::Clamp(Best, 1.f, 2.f)` — an operator can
  help, never hurt.

### 4. MINOR — Individual colonist morale is lost on every load
- **Where:** `QRSaveNet/Private/QRSaveSnapshotLibrary.cpp:379` (capture saves only
  the aggregate), `:386` → `QRColonyAI/Private/QRColonyStateComponent.cpp:69-75`
  (`SetColonyMorale` writes the aggregate into every living record).
- **What happens:** records are keyed by actor name and only `ColonyMorale` is
  saved. After a load every colonist has the same morale, so the fight / hide /
  flee split of `UQRCivilianReactionComponent` and the mood term of `WorkRate`
  reset to the average. A colonist who was at 20 after a death is back at the
  colony mean.
- **Certainty:** certain by reading.
- **Smallest fix:** add `Morale` to `FQRNPCSaveData` and apply it through
  `UpdateSurvivorRecord` after the NPC respawns (save version bump).

### 5. MINOR (latent) — A mutated crop would leave its plot unharvestable forever
- **Where:** `QuietRiftEnigma/Private/QRFarmPlotActor.cpp:104-107` sets
  `CurrentYieldItemId = MUT_<id>`; `QuietRiftEnigma/Private/QRNPCColonist.cpp:590-591`
  (`if (!Def) continue;`) skips a plot whose yield id has no item definition.
- **What happens:** `DT_Items_Master.csv` has no `MUT_` rows, so the farmer never
  harvests that plot and it stays "ready" for good.
- **Certainty:** the failure is certain *if* a mutation happens. Today it cannot:
  see B1. Fix both together.
- **Smallest fix:** in `TickGameHours`, only switch to the `MUT_` id when
  `UQRItemDefinition::FindById(MutId)` resolves; otherwise keep the base id.

---

## B. Exists but can never be reached, or does nothing

1. **Crop mutation pipeline.** `ToxicSoil`, `InfectedWater` and
   `FarmerCrossContamScore` (`QRFarmPlotActor.h:60-76`) default to 0 and nothing
   in Source writes them. `SporeLoad` only rises next to an already mutated plot
   (`QRFarmPlotActor.cpp:141-151`). Exposure is therefore always 0 against a
   threshold of 4.0: no plot can ever mutate or become Contaminated.
2. **`DT_MissionsLeaderDirectives.csv` (124 rows).** The file name appears nowhere
   in Source or Tools. Only two ids are hard-coded as work orders
   (`LD_WOODCUT_001`, `LD_MINER_001` in `QRWorkOrders.cpp`); the other 122 rows
   are never loaded.
3. **Leader directive chain** (`QRLeaderComponent.cpp`): `AddDirective` (:104),
   `ResolveDirective` (:122), `AddCondition` (:139) and `UpdateCampAlignment`
   (:283) have no callers; `TickDirectiveEscalation` (:56) therefore always runs
   over an empty list. The only live leader path is the food blocker in finding 1.
4. **`UQRMissionDirector::AbandonMission`** (`QRMissionDirector.cpp:497`) has no
   caller and no UI. A mission the player cannot finish holds one of the three
   slots forever, which also feeds finding 1.
5. **`AQRFactionCamp::OnLeaderDied`** (`QRFactionCamp.cpp:205`) and
   `UQRCampSimComponent::ReportRaidDefeated` / `ReportRaidSuccessful`
   (`QRCampSimComponent.cpp:214, 220`) have no callers.
6. **`UQRColonyStateComponent::FoodSupplyDays` / `WaterSupplyDays`**
   (`QRColonyStateComponent.h:55, 58`) are replicated but never written or read;
   the real number comes from `AQRGameMode::GetColonyFoodDays`.
7. **Hauler enum states `SeekDemand` and `PickUp`** (`QRHaulerComponent.h:20, 22`)
   are never entered.
8. **Depots, benches, farm plots, armory racks and the cookfire cannot be removed
   once placed.** `UQRBuildModeComponent::RequestRemoval` only accepts frame
   pieces and field shelters (`QRBuildModeComponent.cpp:976-993`). A misplaced
   depot is permanent and becomes the raid anchor.
9. **Bench storage never receives outputs** (by design, F6D-4) — listed so nobody
   expects villagers to "collect finished goods"; finished items go to the
   crafter's pocket or drop at the bench.
10. **`AQRNPCSurvivor`** — still unused (known since 2026-12-10).

## C. Doc claims the code contradicts

- **CLAUDE.md priority 5 and `GDD_IMPLEMENTATION_STATUS.md` §N.5** say the
  cross-contamination mutation pipeline is closed. The code path exists but its
  inputs are never non-zero (B1) and its output item ids do not exist (finding 5).
- **CLAUDE.md priority 7** says that at QuestIssued the director "issues a
  FetchItem for `FOD_LATTICE_TUBER`". True only when fewer than three missions
  are active (finding 1).
- **CLAUDE.md priority 7 "Still open: `AddDirective` has no caller"** is accurate
  but understates it: the whole directive / condition / alignment set and the
  124-row table are unreachable (B2, B3).

## D. Still present from the 2026-12-10 audit (not re-counted)

- All-actor scans with `FindComponentByClass` per villager:
  `QRNPCColonist.cpp:617` (husbandry), `:645` (guard posts), `:675` (medic
  triage), `:730` (work post), `QRNPCBrainComponent.cpp:479` (social partner),
  `QRFramePiece.cpp:559`, `QRGameMode.cpp` colony anchor step 3. At 20–30
  villagers this is a handful of full-world scans per second: a steady cost,
  not a hitch, by reading.
- Bench `InputInventory` / `OutputInventory` are set by the local widget
  (`QRCraftingWidget.cpp:201-202`), so a guest's bench crafting does nothing on
  the host. Hand crafting and bench crafting are host-correct.

## E. Checked and fine (do not re-check)

- Recruit flow: talk commands are range-checked on the server
  (`QRCharacter.cpp:1532-1543`); two food gifts a day; Join gated on rapport;
  recruit gets pack + hauler FSM; unrecruited survivors do not eat or anchor raids.
- Leader training cost can be paid: Proof Tokens repeat from active Remnant sites
  (`QRRemnantSite.cpp:227-234`).
- Settlement buttons are host-only end to end, so no guest-only state changes.
- Training payment reserves before it consumes; no partial payment path in practice.
- Guard patrol skips a blocked waypoint (`QRNPCColonist.cpp:546-554`).
- Medic never treats the dead or raiders; wildlife has no survival component.
- Hauler: claim released and cargo dropped on death; tool taken from and returned
  to the depot each trip; `Reject` waits 15 s without re-planning; depot deposit
  clamps to capacity (no dupe); work pack is saved (`FQRNPCSaveData::WorkPack`).
- Depot transfers do not count toward FetchItem missions.
- Building: materials consumed only after a successful spawn; salvage refunds
  half; `RemovalBlocker` covers assigned offices, bunks and supported pieces;
  pre-v12 walls load finished (`QRSaveGameSystem.cpp:111`); stone-wall repair
  using chunks is deliberate and the prompt names the item.
- Nothing destroys build pieces during a raid, so a leader's office cannot vanish
  under them.
- Crafting: inputs consumed at start and refunded on cancel (reusables excluded);
  `ClearQueue` on an idle bench refunds nothing; outputs with no room drop at the
  bench (`HandleCraftOverflow` is bound on the host); research gate applies to
  every bench and to rows without an explicit node; supply cost paid once.
- Raids: launch → abstract march → spawn 300 m out; party that cannot spawn is
  returned to the camp; deployed counts balance on death, retreat and EndPlay;
  raid alert only for raids aimed within 500 m of the anchor; with no colonists
  the anchor is the player's depot or nearest build piece, which is the intent.
- Corpse timer and other lambdas use weak captures.
- Mission HUD indexing, `CompleteMission` idempotence, work-order peak stock.
