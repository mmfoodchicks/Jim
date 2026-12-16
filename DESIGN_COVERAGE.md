# Quiet Rift design coverage • 15 December 2026

This is the baseline before the workforce update at b406f3d2. Use the dated entries in AI_HANDOFF.md for changes since this baseline. Earlier status tables mix data, prototypes and player-facing systems. A data row alone is insufficient to close a gameplay task.

## Reproduce the inventory

Run from the repository with Python 3 and openpyxl. No Unreal console step is involved.

```powershell
python QuietRiftEnigma/Tools/audit_design.py
python QuietRiftEnigma/Tools/audit_design.py --index > design-index.json
python QuietRiftEnigma/Tools/audit_design.py --find "PriorityTree|LeaderOverrideMod|BlockerDurationHours"
```

The tool reads HEAD, scans both top-level archives recursively, deduplicates byte-identical copies and never edits source documents. The JSON contains the archive paths, SHA-256 digests, body paragraph offsets for headings and worksheet inventories. Word tables are included. Offsets count nonempty paragraphs from one. Text embedded in drawings, comments or images is outside this check.

| Source group | Scope and authority |
|---|---|
| Integrated Merge Patch v1.17 | Overrides older formulas and conflicting logistics, leadership, food and progression rules. Check Brodey's later decisions in CLAUDE.md and Audits/2026-12-10/00_user_decisions.md first. |
| Master GDD v1.5 and Feature Map | Current system map and dependencies. Use v1.3 and v1.4 for historical comparisons. |
| JIM Final Encyclopedia v1.2 merged field manual v8 and patch | 27,509 nonempty paragraphs and 1,573 styled titles/headings including earlier and repeated addenda. Keep both sides of legacy conflicts visible. |
| Mission and Leadership Bible v1.4 and patch | Ten directive families, costs, escalation, conditions, culture, contracts, raids and reward provenance. |
| Visual World and Ecology Bible v1.5 and patch | Sky, depth, terrain, wrecks, camp evolution, flora, fauna, elites, visual and audio cues. |
| QA report v1.3 and procedural roadmap v1.0 | Import checks, release gates and simulation requirements. The nested v1.4 handoff in the full sweep archive contains both the roadmap and a distinct v1.4 master. |
| Parsed items v2 and Dev Data v1.4 / v1.5 | 153 worksheet instances across three workbooks, including version overlap. |

Total inventory covers 13 distinct Word files with 37,788 nonempty body paragraphs, 2,010 styled headings/titles and three workbooks. This is a searchable source inventory and a targeted implementation review. Full semantic parity, asset quality and Unreal behavior remain open.

## Data check at baseline

All expected distinct nonblank first-column IDs in these 17 v1.5 sheets occur in their corresponding CSV first columns. The check does not establish field equality, uniqueness, correct DataTable import, branching logic, assets or runtime availability.

| Data family | Matching distinct keys |
|---|---|
| Items, recipes, physical reference components | 246, 150, 19 |
| Main, leader, side, faction and procedural missions | 30, 124, 25, 24, 12 |
| Leader parameters, conditions and compass axes | 15, 12, 8 |
| Visual flora, visual fauna, food nutrition | 18, 25, 15 |
| Canonical, save and world generation variables | 709, 21, 17 |

## What still needs proof

The workforce follow-up added local worker routes, wall upkeep, dynamic recovery requests and two direct mission handlers. LD_WOODCUT_001 and LD_MINER_001 use general depots in the current build. The other 122 authored rows still need individual runtime verification and integration. See AI_HANDOFF.md for tests and adaptations.

| Source | Evidence at baseline | Open acceptance check |
|---|---|---|
| Master §§1–3, Mission §2 | Starter objectives, prologue design, main quest data | Play the opening through recovery and each ending. Verify progression cannot bypass recovered components. |
| Master §§4–5, Visual §§2–4 | World generation, crash clearing, terrain and ecology placement | Validate depth gates, route continuity, biome silhouettes and every wreck across seeds. |
| Master §6 and merge food rules | Food state, camp food and cooking | Track provenance and spoilage through storage, split transfers, research, cooking and reload. Check disease, feed and quarantine. |
| Master §7, JIM ¶16729–16926 | Farmer, guard, medic and bench behavior. Gathering and physical construction are missing at baseline. | Require eligible tools, distance, claims, scarcity, fallback, safe interruption and credit only after output. Check fatigue, exposure and mistakes separately. |
| Master §8, JIM ¶16242–16724, Mission §§3,7–9 | Department offices, specialty, deployment, Field School and shared buff slots. Colony food leadership is separate. | Seven legacy role pools need explicit reconciliation with ten directive families. Builder and Engineer currently share a department. Cook, Civic, Hunter and Scout need design mapping. Test witnessed success, all conditions, ideology and relief transfers. |
| Master §9, merge logistics | Physical depot and station actors plus an older separate station component system | Verify per-category depots, hand slots, spatial gear, access times, mounts, caravan routes and real pack conservation. |
| Master §§10–11,19–20 | Recipe queues, research and item data | Validate gates, component custody, micro-research caps, salvage and missing asset fallbacks. |
| JIM ¶15202–15229, Visual §2 | Modular cabins and salvage, no staffed work sites at baseline | Check support, paid repair, exposure, power, debt and staged construction. Final presentation needs visible loads and character work animation. |
| Master §§12–13, Mission §§5,10–11 | Civilian reactions, camp simulation and Remnant sites | Exercise diplomacy, raid response, changing allegiances and multiple faction states over time. |
| Master §14, Visual §§5–8 | Wildlife routines, field journal, carrion and husbandry hooks | Verify species-specific motion, visual warning cues, final meshes, domestication, transport and performance. |
| Master §15, Mission §§1–6 | HUD, First Steps and First Night | Check every directive and contract trigger, objective, reward, failure and reload. The 124 data IDs are a backlog, never a count of playable missions. |
| Master §§16–18, QA and roadmap | Versioned snapshots and host simulation | Test migration, unsupported data, reconnects, world streaming, sustained performance and packaged builds. |

Before closing a row, record its source section, actual entry point, affected save state, failure test and evidence from a playable build. Use the broader GDD_IMPLEMENTATION_STATUS.md for subsystem detail and record superseded claims there.
