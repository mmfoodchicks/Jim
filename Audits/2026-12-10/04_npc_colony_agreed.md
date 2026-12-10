# Slice 4: agreed fix list (Opus + Fable + user answers)

Opus accepts every Fable modification, all 8 misses (M1–M8) and Fable's fix order. There are no open disagreements. The user's slice-4 answers are in `00_user_decisions.md`.

The slice lands in two parts, each with its own Fable diff sign-off.

## Part 1: fixes (independent of design)

| Id | Fix |
|---|---|
| S4-P1 + M1 | Mesh fallback in `AQRNPCActor::BeginPlay` using `/Game/ControlRig/Characters/Mannequins/Meshes/...`, which is the path that exists in this repo. Anims fall back to the tracked `MM_Idle` / `MM_Walk_Fwd` / `MM_Run_Fwd`. Delete the dead-path stamp in `SpawnStarterVillageAtStart`. Raiders get a visible tell: a red material tint. |
| S4-P17 (part) | `HandleRaidLaunched` turns the raider nav invoker off. |
| M2 | `HandleDied` puts the raid FSM in its Dead state. The dead tests read `Survival->bIsDead`. |
| M3 | A dead NPC stops ticking and stops its hauler. |
| M7 | A corpse capsule ignores Pawn, so it no longer blocks the player or villagers. |
| S4-P9 | Medics skip raiders and the dead. Raiders skip the dead. `AcquireFightTarget` skips the dead. |
| S4-P10 | Raiders don't run the civilian reaction. |
| S4-P8 | One movement helper for NPCs: a horizontal sweep lifted by the step height, then a down-trace that accepts the hit within the step limit, with 2–3 cm of clearance. It slides along a blocking wall and gives up after a blocked timeout. Villagers, reactions, the hauler and guard patrol (M8: skip the waypoint on give-up) all use it. |
| S4-P7 + M6 + M4 | Raiders use the same helper. The spawn ring and the arrival radius sit outside the camp mesh. The ground trace uses the WorldStatic object type, not the trace channel. A no-progress timeout sends Marching to Retreat, and Retreat to report and despawn. Melee range is 2D plus a Z limit, with an Engage timeout when no hit lands. |
| S4-P2 | Each raid gets a serial. The camp credits a raid once per serial (`LastCreditedSerial`). |
| S4-P3 | `DeployedMilitary` accounting, plus a `bReported` flag on the raid AI. Its `EndPlay` returns a soldier that never reported. |
| M5 | Pick the raid target before committing the party. No target means no launch. |
| S4-G6 | Camp sim state persists: a Capture/Apply pair, `Deployed` folded back into `Mil` at capture, and `PopulationFraction`. Save v5 with a migration step. |
| S4-P11 | The work schedule uses the sky's day convention. |
| GM-1 | Save-restore spawns colonists deferred, setting role, name and mesh before `FinishSpawning`, and assigns `AssignedWorkPost` after it. |

## Part 2: design work (user answers)

| Id | Fix |
|---|---|
| S4-P4 (Q1) | Raids go for the **colony**. Camps stop raiding each other (`bAllowInterCampRaids=false`). The target is a live colony anchor: the depot, else the colonist centroid, else the player's build pieces, else the start anchor. The march is abstracted: on launch a travel timer runs, then the party spawns a few hundred metres from the anchor. |
| S4-P5 | Proximity trigger: a live raider within `TriggerRadiusCm` of a villager. `LastThreatLocation` refreshes on each check. Iterates `TActorIterator<AQRNPCActor>`. |
| S4-P6 (Q2) | The reaction follows **morale**: great → Fight, good → Hide, bad → Flee. A fighter first runs to an **armory station** to collect a gun, then engages. With no armory it falls back to Hide. Colonists get a per-NPC morale value, seeded from colony morale. Docs: CLAUDE.md #9 goes to 🟡 until this lands, then back to ✅. |
| S4-G1 + P13 + P14 (Q3) | The starter village comes with farm plots and one depot. Both are also build pieces. One depot model. The hauler returns its cargo on any abort. The depot clamp stores a new instance for the accepted part. |
| S4-G2 + G3 + P12 (Q4 default) | A `UQRLeaderComponent` on `AQRGameState`. The GameMode feeds it one blocker and the game-hour delta. The director binds it. The colony registry is fed. The leader timers use game hours. CLAUDE.md #7 goes to 🟡 until this lands. |
| S4-G4 + P15 (Q5) | The Concordat becomes a super-camp: it gets a `UQRCampSimComponent` and raids like a camp. Delete the dead raid-scheduler path and point the `QRForceRaid` cheat at the camp sim. The GameMode's Concordat lookup moves after worldgen. |

## Logged, not in this slice

- **S4-G5** faction reputation, and **S4-G7** camp leader scope: questions for the user, still to ask.
- **S4-G8 / Q6:** the dead `AQRNPCSurvivor` stack is left in place.
- **S4-P16:** fix when the faction layer gets a caller.
- **The rest of S4-P17.** Part C co-op items C1–C6.
