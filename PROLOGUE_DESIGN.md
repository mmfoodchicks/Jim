# Prologue: *Meridian's Threshold* — design and build plan

**Status:** design only. Nothing in this file is built yet unless it is marked **(exists)**.
**Written:** 2026-12-10, on `claude/unreal-cpp-blueprint-catchup-nGaRb`.
**Scope:** a playable shipboard prologue for a New Survival game, from the ship to the first sunrise on the surface. The bible's MQ_000 "Cryo Wake" opening still runs at the end, unchanged in spirit.

**Reading order for implementers:**
1. §9, the flow.
2. §11, your track.
3. The content sections your track uses (§3–§8, §10).

The canon decisions in §1 and §2 are binding on all tracks.

---

## 0. The pitch in one paragraph

A New Survival game now starts on board the colony ship UCAV *Meridian's Threshold*, seven hours before moon orbit insertion. The player wakes in the Whitebox med bay, three days revived from a seven-year sleep. They walk the three open ribs of Ring B, meet the people they will later find (or fail to find) in the wreckage, and pass the Standard Readiness Assessment. That is a fourteen-station fitness test in a double-height gym the crew calls the Well, and it teaches every core control.

Signed off, the player climbs back into cradle 614 for the despin. Sedation pulls them under. They wake to meteors scratching the night side of the moon, and one point of light that does not move. The lights go red, the general alarm sounds, and ORA, the ship's calm female voice, says "Impact imminent. Brace. Brace. Brace." The character hyperventilates and screams "NO!" as the rock hits the spine.

Through the blown-out window they watch the forward half of the ship tumble away toward the moon, with people, cradles and cargo falling with it. Then their own cradle becomes a lifeboat. The pod's stripped-down copy of ORA counts it down: "Impact with terrestrial body in three. Two. One." Black. Silence. An earthy explosion.

The game proper opens with the bible's MQ_000:
1. Tinnitus, and a dead pod lid.
2. The emergency release, and a bleeding arm the player already knows how to bandage.
3. A walk out of the smoke to watch the first sunrise. The title drops there.

---

## 1. Canon check

The bibles were searched as text extracts, with line numbers cited:
- Master GDD v1.5.
- Encyclopedia/Field Manual v1.2.
- Mission & Leadership Bible v1.4.1.
- Dev Data Appendix v1.5.
- Visual World Bible v1.5.

`GAME_OVERVIEW.md` is team lore, not a bible. CLAUDE.md's "World canon" block outranks both.

### 1.1 What the bibles already say

| Element of the user's idea | In the bibles? | Where (quote, file : line) |
|---|---|---|
| Meteor strikes the ship on approach | **Yes** | Encyclopedia L8311: "On approach, the colony ship is struck by a meteor and breaks apart, scattering survivors, cargo modules, and critical equipment across the surface." Master v1.5 L49, L79 |
| Ship breaks in pieces; debris falls to the moon | **Yes** | Encyclopedia L8329: "A meteor shears the ship; debris rains down." Master L79: "The vessel fractures into multiple descending sections." |
| Alarms at impact | **Yes** | Encyclopedia L8328: "Cryo wake is triggered by cascading alarms." Master L79: "hears structural alarms" |
| Player in a cryo pod | **Yes** | Master L79: "Cryo systems trigger emergency wake protocols too late for organized evacuation. The player wakes in a pod…" |
| Game starts in the pod on the surface | **Yes** | Encyclopedia L8330–8331: "Player wakes in a pod, pulls the emergency cord, lid blows—game begins immediately." Dev Data L6792 (MQ_000): "New game begins in a damaged survivor pod", "Fixed: PlayerStart crash pod inside StartSafeRadiusMeters" |
| First mission is a tutorial | **Yes, but survival only** | Mission Bible L19–22, MQ_000 Cryo Wake: "Exit pod, recover emergency cord kit, stabilize bleeding, and reach daylight. / Tutorial authority: unlock basic interaction, body HUD, and emergency inventory. No external reward." Master L120–123: "Phase 0: Impact Hour / Wake, basic controls, starter wreckage, immediate cold/thirst/health tutorial." Dev Data L6792: "Teaches immediate survival, not quest UI dependency." |
| Survivors of the crash are found later | **Yes** | Mission Bible L29–32, MQ_002 Voices in the Debris: "Locate the first survivor signal, recover 1-3 survivors… first potential leader candidate". Dev Data L6794: "POI placeholder: SurvivorPod or CryoPodCluster" |
| Named ship sections | **Yes** | Master L251–307: POI_START_CRYO_FAN "First Impact Cryo Fan", POI_MERIDIAN_HULL_SCAR ("Major ship spine wreck"), POI_GALLEY_RIB_03 "Galley Rib Three", POI_MEDBAY_WHITEBOX "Whitebox Medbay", POI_AVIONICS_TALLFALL "Tallfall Avionics Mast", POI_POWER_CRADLE_NADIR "Nadir Power Cradle", POI_ARMORY_BLACKGLASS, POI_ENGINEERING_BORE "Bore Eight Engineering Bay". Visual World Bible L33: "galley, medbay, engineering, armory, avionics, and passenger compartments all need distinct dressing" |
| The voyage | **Yes** | Encyclopedia L8311: "A 2040s-era expedition travels seven years in cryo to investigate a newly discovered moon". Master L77: "A 2040s expedition ship… long cryogenic voyage". Encyclopedia L8319: the moon "Appears Suddenly". L8322: "Drones fail consistently" |
| **Starting awake on the ship, walking around** | **No** | Not anywhere. Every bible opens in the pod. |
| **Talking to other passengers before the crash** | **No** | Not anywhere. Survivors exist only post-crash (MQ_002). |
| **A physical fitness test that teaches the controls** | **No** | Not anywhere. Teaching happens in MQ_000 / Phase 0, and only for survival. |
| Lights turning red; a female voice; a computer countdown | **No** (but compatible) | "Cascading alarms" and "structural alarms" are the only audio given. |

**Verdict.** The crash, the break-up, the falling debris and the pod start are canon, and this design keeps them as written. The walkable ship, the passengers and the fitness test are **new**. Nothing in the bibles forbids them. They slot in *before* the bible's opening, so the bible's MQ_000 still runs as written as the first playable minute on the surface (§8).

### 1.2 Tensions and how this design resolves them

1. **"Cryo wake is triggered by cascading alarms"** (Encyclopedia L8328) versus the user's player being awake on the ship.
   - **Resolution:** the player *is* asleep at the moment of impact. Group C passengers were revived three days early for reconditioning and the assessment. They go back into their cradles, sedated, for the despin and the capture burn. The alarm triggers an emergency arousal ("Sedation reversal administered"), so the bible's line still happens word for word. Pod release stays automatic, which keeps "too late for organized evacuation" (Master L79) true.
2. **The tutorial's job.** MQ_000 is "Tutorial authority" for *survival*.
   - **Resolution:** the controls (move, sprint, jump, vault, crouch, lean, interact, inventory, eat and drink, aim, fire, reload, melee, codex, pause) move to the ship's assessment. MQ_000 keeps bleeding, the emergency kit, cold and daylight, which the Dev Data calls "immediate survival, not quest UI dependency".
   - One deliberate bridge: Umeh teaches the bandage on the ship, so the bleed on the surface is a callback, not a lecture.
   - If the prologue is skipped, MQ_000 shows its own key prompts as a fallback (§8.6).
3. **Timeline.**
   - The Encyclopedia says "2040s-era expedition travels seven years in cryo".
   - CLAUDE.md says the crash is in 2057.
   - `GAME_OVERVIEW.md` says "launched in 2057. The journey took fourteen months", which contradicts both.
   - **Resolution** (see the table in §2.1): launch **14 November 2049**, seven years in transit, crash **2 February 2057**. That satisfies the bible ("2040s-era", "seven years") and CLAUDE.md ("2057 crash"). GAME_OVERVIEW is the only document that changes.
4. **Jupiter's size.**
   - Visual World Bible L13 says "colossal striped gas giant".
   - CLAUDE.md fixes Jupiter at about 4° in the sky.
   - **CLAUDE.md wins.** From orbit Jupiter is still 4.25° across, a disk eight full Moons wide, which is dramatic enough. The moon itself is what fills the window.
5. **GAME_OVERVIEW.md conflicts with the 2026-05-24 world canon.**
   - "sky the color of a bruise" becomes blue Rayleigh sky.
   - "limited oxygen" becomes limited water, since the air is breathable.
   - "a fragment of rock the size of a building" becomes a 2.5 m rock at 14 km/s, which is plenty (§2.6).
6. **The moon's name.** Semele, chosen by the user on 2026-12-23. It follows the astronomers' rule for Jupiter's moons (people close to Zeus). It was "Tharsis IV" before, which is a region on Mars; older audits still say so.
   - ORA and the crew both say "Semele" (SEM-uh-lee).
7. **Imrie and the Concordat timing.**
   - `GAME_OVERVIEW.md` says "Six years before the Meridian's Threshold launched…", which with the new launch date would put Imrie's departure in 2043. The probes only confirmed the signal in 2044.
   - The `QRVanguardColony.h` comment says he "arrived on Semele six years before the Meridian's Threshold".
   - **Resolution:** Imrie leaves in 2044 on a faster, smaller ship, arrives in 2051 and has six years on the ground before the *Meridian* arrives. The code comment stays true. GAME_OVERVIEW changes to "Five years before the *Meridian's Threshold* launched" and "By the time your colony ship arrived, he had been there six years."

### 1.3 Documents to change when this ships (integration step, §11.9)

| File | Change |
|---|---|
| `QuietRiftEnigma/GAME_OVERVIEW.md` | Launch date and transit time. Imrie timing (two sentences). Rewrite "The Opening" to match §6–§8. "bruise" sky becomes blue sky. "limited oxygen" becomes "limited water". Building-sized rock becomes "a rock the size of a car at fourteen kilometres a second". |
| `CLAUDE.md` | Add a pointer to this file. Add the travel options `?Start=CrashPod` and `?Prologue=1`. Add the L_Prologue_Ship map and the `qr_build_prologue_ship.run()` one-liner to the user-paths section. Add to the active-priorities list. |
| `GDD_IMPLEMENTATION_STATUS.md` | A new row, "Prologue (ship + SRA + crash cinematic)". Update the MQ_000 row to "crash-pod wake implemented". |
| `SYSTEM_COHESION_AUDIT.md` | A new system section: the prologue director/subsystem, the cue player, `IQRInteractable`, `AQRSurfaceWakePod`, the input map additions (none: it reuses the existing bindings). |
| `MANUAL_EDITOR_TASKS.md` | The editor steps in §12.2. |
| `ART_CREDITS.md` | TTS voices (LJSpeech: public domain; LibriTTS-R: CC BY 4.0, attribution required) and any new Poly Haven or ambientCG sources used by Track F. |
| Bibles (`GDD_Dictionaries/`) | **No change.** They are read-only. This file is the record of the addition. |

---

## 2. Premise and science

The rule for this section: every number below is used somewhere, in a line of dialogue, a station parameter, a timing or a shot. Where real physics and drama disagree, the drama is moved into what the character *perceives* (sedation, adrenaline time-dilation, a window overlay), never into the physics itself.

### 2.1 Timeline

| Date (UTC) | Event | Used where |
|---|---|---|
| 2040 | The moon "appears suddenly" in Jupiter orbit (Encyclopedia L8319) | Bhat: "She wasn't there in 2039." |
| 2041–2046 | Seventeen probes sent; none return meaningful data (L8322). One image shows a geometric formation. | Forsgren's drones line |
| 2044 | The low-frequency periodic signal is confirmed to be structured. Imrie's Concordat leaves the same year on a small, fast ship. | Forsgren plays "the Song" |
| 2044–2048 | The UN Colonial Authority argues for four years | Claes's "sequencing" |
| **2049-11-14** | **UCAV *Meridian's Threshold* launches.** She is a Mars-class colony ship refitted for Jupiter ("built for Mars; they bolted on a bigger tank"). Venus–Earth–Earth gravity assists, the same family of trajectory Galileo flew. | Docherty |
| 2051 | Imrie arrives. He gets six years on the ground before the *Meridian* arrives. | later lore |
| 2056, late November | Jupiter orbit insertion. Months-long pump-down toward the moon. | — |
| 2057-01-03 | Ring spin-up begins; revival of Groups A and B | Docherty: "spun her up a month ago" |
| 2057-01-30 | Group C (the player) revived | Umeh: "three days behind" |
| **2057-02-02, 17:52 ship time** | **Prologue begins.** Mission Day 2,637, counting launch day as day 0 (14 Nov 2049 + 2,637 days = 2 Feb 2057). Range to the moon about 71,400 km. | Title card |
| 21:00 | Ring despin begins | ORA, Docherty |
| 23:55 | Impact, about 45 minutes before periapsis | Pod sequence |
| 00:41 (3 Feb) | Planned moon orbit insertion burn, which never happens | Title card |
| About 03 Feb, first light (06:00 local surface time) | Pod lands at the dawn terminator | Surface start |

### 2.2 The ship

UCAV *Meridian's Threshold* (United Colonial Authority Vessel):
- **480 m** stem to stern.
- 600 colonists, a 42-person crew, an 18-person science team and a 24-person Colonial Security detachment.
- A sealed Colonial Authority section, plus "unlisted specialists" (GAME_OVERVIEW).

Reading bow to stern:

| Section | What it is | Becomes this POI after the crash |
|---|---|---|
| **Tallfall** | Forward avionics and comms mast, 60 m | POI_AVIONICS_TALLFALL |
| **Ring A** | Forward habitat ring, 24 ribs, about 360 cradles. Counter-rotates against Ring B. | Forward-half wreck field |
| **The Waist** | 120 m of spine truss between the rings, carrying the propellant feed lines | Where the impactor hits |
| **Ring B** | Aft habitat ring, 24 ribs (B1–B24), about 300 cradles plus crew. **The player's ring.** Rib B3 is Galley Three, B4 is Cryo Bay C plus Whitebox, B5 is the Well, B6 is Colonial Authority. | POI_GALLEY_RIB_03, POI_MEDBAY_WHITEBOX, POI_START_CRYO_FAN |
| **The Spine** | Central truss through both ring hubs, with cargo landers docked along it | POI_MERIDIAN_HULL_SCAR ("Major ship spine wreck") |
| **Bores** | Engineering bays, Bore One to Bore Eight | POI_ENGINEERING_BORE |
| **Nadir** | Reactor cradle behind a shadow shield, radiator wings | POI_POWER_CRADLE_NADIR |
| (Rib B6) | Colonial Authority section, sealed. The "classified manifest" lives here. | Proposed home of POI_ARMORY_BLACKGLASS (a hook, not a bible change) |

The rooms the player walks through on the ship are the wrecks they will later loot on the surface. Galley Three, Whitebox and the cryo fan are all bible POIs.

### 2.3 Spin gravity (Ring B)

| Quantity | Value | Derivation |
|---|---|---|
| Floor radius R | 112 m | Chosen so 1 g lands under 3 rpm |
| Angular speed ω | 0.296 rad/s = **2.83 rpm** | ω = √(g/R) = √(9.81/112) |
| Rotation period | **21.2 s** | 2π/ω. The sun sweeps the lounge every 21 seconds; Jupiter rises in the floor cupola every 21 seconds. |
| Rim speed | **33.1 m/s** | ωR. Docherty: "the floor's doing thirty-three metres a second" |
| Ring circumference | 704 m; 24 ribs at about 29 m each | The level uses 28 m ribs plus pressure-door joints |
| Floor curvature over one rib | 0.87 m sagitta across 28 m | Hidden by dog-leg rib joints (§3.1) |
| Coriolis on a 9 mm round fired spinward | ω·d²/v = 0.296 × 15² / 360 ≈ **0.19 m over 15 m** | Matos: "twenty centimetres over fifteen metres". So the range lane runs **fore–aft, along the spin axis**. There ω × v = 0 and there is no Coriolis drift. |
| Ring A | Same radius, counter-rotating | Out the forward window it turns at 2ω relative to you: one lap every 10.6 s |

**Stretch goal (Track B, optional):** while sprinting, `g_eff = (V_rim ± v)² / R`. Spinward at 6 m/s is 1.39 g and anti-spinward is 0.67 g. That can scale `GravityScale` by ±10 % (clamped for playability) with a one-line Docherty bark the first time it is felt: "Feel that? Run spinward and you weigh more. Physics, not your legs."

### 2.4 "Cryo" is torpor

Nobody is frozen. The cradles hold passengers in **induced torpor**:
- Core temperature about 9 °C.
- Metabolism about 3 % of baseline.
- Neuromuscular electrical stimulation (NMES) and bisphosphonates against atrophy.

The real costs drive the medical scenes:
- About **8 % hip bone-density loss** over seven years, which is Umeh's line.
- **Vestibular readaptation**, so head turns in a spinning ring make the room tilt. Docherty covers this.
- Torpor slows epigenetic aging; hibernating mammals show a slowed epigenetic clock. Lina is "sixteen on paper", but nine biologically.

**Sedation, not torpor, for the last night.** Group C were revived three days ago and go back into the cradles under ordinary sedation for despin and the capture burn:
- A midazolam-class sedative with an anti-nausea drug for space motion sickness.
- On alarm the cradle reverses it ("Sedation reversal administered", a flumazenil-class antagonist).
- That is why the player is awake, foggy and pinned at the moment of impact.
- It is also why Umeh's fasting rule exists: "nothing after nineteen hundred".

### 2.5 Why everyone goes back in the cradles

- The capture burn at periapsis is a high-thrust burn along the spine. A spinning ring under axial thrust loads its bearings sideways, so **both rings are despun to zero** for the burn.
- At zero spin there is no gravity, so everyone straps in.
- **Every bed is a lifeboat.** Cradles are pressure vessels with an ablative backshell, a drogue, a main parachute and Soyuz-style soft-landing retro-rockets. They mount on each bay's aft bulkhead, facing forward toward the "Long Window", so engine thrust presses occupants *into* the cradle (eyeballs-in, +Gx).
- The Colonial Authority required the lifeboat rating after the Mars-class losses. Umeh jokes about it, and the design pays it off.

### 2.6 The debris stream and the impactor

The stream:
- Bhat tracks a **retrograde debris stream** crossing the approach that is **not in the ephemeris**.
- Physically, a stream like that is swept clean in a few thousand years by collisions and perturbations, "unless something keeps feeding it". This plants the Remnant mystery without claiming anything.
- Retrograde is what makes it deadly. The ship falls in at about 7 km/s, the stream moves the other way, and the closing speed is about **14 km/s**.

| Impactor | Value |
|---|---|
| Size | About 2.5 m, about 25 t (stony, 3 t/m³) |
| Speed relative to the ship | 14.1 km/s |
| Kinetic energy | ½mv² ≈ **2.5 TJ, about 0.6 kt TNT** |
| Energy per kg | 99 MJ/kg, **about 24 times its weight in TNT** (Bhat's line) |
| First lidar track | 25 s out at 352 km. The window overlay shows `TRK 0417 · 352 km · 14.1 km/s · T-25`. |
| What the eye sees | A sunlit point that does **not** move against the stars and brightens about 10,000 times (10 magnitudes) as range falls from 350 km to 3.5 km. It resolves to a visible disk only in the last tenth of a second. The game stretches that last instant with adrenaline time-dilation (§6). |
| Impact point | The Waist, about 70 m forward of Cryo Bay C, at about 18,000 km from the moon's centre on the night side |

**The constant-bearing rule (planted, then paid off).** Bhat tells the player the old sailors' rule: a light that does not drift across your window is on a collision course ("constant bearing, decreasing range"). In the pod, every meteor streaks across the moon except one.

### 2.7 The break-up

- The hit severs the Waist and ruptures a propellant line.
- Impact momentum plus the venting tank give the forward half a kick of about 50 m/s, mostly radial. On a hyperbolic approach that far out, 50 m/s drops periapsis by hundreds of kilometres, into the atmosphere.
- **The forward half has no engines.** It goes in, breaks up and crash-lands about 20 km from the aft half's pods. That is GAME_OVERVIEW's "forward half lands ~20 km away" and the bible's Meridian Hull Scar.
- The aft half keeps engines and reactor but loses its propellant feed, so it cannot finish the capture burn. Flying past is death in deep space. ORA decides "Orbit is not survivable", burns what it has to lower periapsis into the atmosphere, then releases every pod.
- **Casualties:** about 400 of 684, mostly in Ring A (matches GAME_OVERVIEW).

### 2.8 Pod descent

| Phase | Physics | Player experience |
|---|---|---|
| Release | Spring and pyro ejection from the rim hatch | Darkness in the launch tube for 0.8 s, then a bang and a tumble |
| Entry | Entry interface at about 11 km/s, close to Apollo's. Peak load 4–6 g, plasma blackout. | Orange-white plasma at the window, shaking, tunnel vision |
| Drogue | Opens at about 9 km | A hard jolt |
| Main chute | Partial failure (one of three canopies fouled). 11 m/s descent instead of about 7 m/s. | "Main parachute: anomaly" |
| Retros | Fire about 1 m above ground, like Soyuz. Bring 11 m/s down to about 4 m/s. | The roar, then the "earthy explosion". It is a survivable hard landing, which explains the bleed and the dead lid. |

**"Impact with terrestrial body"** is the pod firmware's planetary-science term for a rocky world, as opposed to "Splashdown", the water-landing branch. The phrase is the user's own, and it is kept word for word.

### 2.9 Landing site and time

- Pods land along the **dawn terminator**, the side of the moon turning into sunlight. The game clock starts at sunrise on Day 1 (§8.2), so the light comes up while the player is getting to their feet.
- **"Reach daylight" in MQ_000 is literal:** walk out of the smoke and watch the sunrise.
- At first light the sky is the canon blue: Rayleigh scattering in the N₂/O₂ atmosphere, dimmer than Earth's. Jupiter is a cream-banded 4° disk low in the west.

### 2.10 Sound rules

- **Vacuum carries no sound.** The impact is heard as *structure-borne* sound: a huge thump through the cradle frame you are strapped to.
- The decompression roar thins to nothing as the bay empties. Then silence, then tinnitus.
- Outside shots in space have no diegetic sound, only score and the player's breathing inside the helmet-less cradle.
- In the atmosphere sound returns: the entry roar through the hull, wind, then the ground.

### 2.11 Real procedures borrowed for authenticity

- **General alarm:** seven short blasts and one long, the maritime general emergency signal.
- **"Brace, brace, brace"** is the real cabin-crew command.
- **"Heads down, stay down"**, the brace position, is adapted for a reclined cradle as "Head back, chin down".
- Crew address passengers by **cradle number**, the way medical staff use bed numbers. Matos uses it as a personality trait.

---

## 3. Ship layout (`L_Prologue_Ship`)

### 3.1 Space and axes

The playable space is **three ribs of Ring B, unrolled flat**: B3, B4 and B5, each 28 m long. The map's axes:

- **+X is spinward**, along the unrolled ring.
- **+Y is forward**, along the spin axis toward Ring A. Every Long Window is on a +Y wall.
- **+Z is "up"**, toward the hub.

The origin is the aft-west corner of Main Street at floor level. Values below are in metres; the builder script multiplies by 100.

- **Hiding the flat floor.** A real 28 m rib bends 0.87 m (§2.3). The level is flat, so at each rib joint the corridor passes a 4 m **pressure vestibule** (door each side) and jogs 1.5 m aft. No sightline is longer than one rib.
- **Visual hint of curvature.** Ceiling light strips get 2 % closer together toward each vestibule, which reads as curve at a glance.
- **Sealed ends.** The west end of Main Street is the **Rib B2 hatch** next to the **Spoke 2 lift**. Its screen reads `LIFT LOCKED — DESPIN PREP`. The east end is the **Rib B6 hatch**, marked `COLONIAL AUTHORITY — RESTRICTED`, with Claes on post.

```
 +Y (forward, toward Ring A)
  ^
19|                                                  +----------- THE WELL (B5), 7 m high ----------+
  |                                                  | S07 locker  S09 bench    <-- S05 duct <--+   |
15|+== LONG WINDOW ==+=======+=== LW ===++=== LONG WINDOW ===+--------+ S10 lane  S06 corner      S04 wall|
  ||  GALLEY THREE   |COMMONS| OBS.     ||  CRYO BAY C        |WHITEBOX| | (fore-aft)                S03 gap |
  ||  Hauser counter |Abreus | LOUNGE   ||  back  601-612     |Umeh  | |  S11 pad  [gantry: Matos,   ^   |
  ||  Forsgren      |       | Bhat (o)||  front 613-624     |chair   | v            S12 S13 S14]   |   |
 3|+--------+--------+-------+----+-----++--------+-----------+---+----+ S01 pad -> S02 sprint 20 m -+   |
  | [lift]  ====== MAIN STREET ======  [vestibule] ====== MAIN ====== [vestibule] ==== MAIN ==== [B6] Claes
 0+------------------------------------------------------------------------------------------------------> +X (spinward)
   0        13      21    28            44         56                                                84
   B2 hatch           (o) = floor cupola                      Docherty at the service panel by the B4/B5 vestibule
```

### 3.2 Rooms

| Room | Bounds (X, Y, Z in m) | Purpose | Dressing (Fab, referenced only, never edited) |
|---|---|---|---|
| **Main Street** | X 0–84, Y 0–3, Z 0–3.2 | Spine corridor. Clocks show phase time (§9.1). | ModularSciFiStation `floor_400x400_01`, `wall_400_a_02`, `ceiling_pipes_*`, `lamp_200_01`, `cable_cover_*`, `vent_02`. Red `MI_stripes_red` floor bands at each vestibule. |
| **Vestibules** | X 26–30 and 54–58 | Pressure doors, corridor jog, sightline break | `wall_door_400_b_01` with `door_left_01` / `door_right_01` (open state). Overhead `speaker_01`. |
| **Galley Three** | X 0–13, Y 3–15 | Hauser's counter; Forsgren's corner table. Bible POI_GALLEY_RIB_03. | DeepWaterStation `SM_LabTable01` as long tables, `SM_ChairA04`, `SM_ScreensA01` as a menu board. IndustryProps `SM_Rack01` and `SM_Box*` as pantry. |
| **Commons** | X 13–21, Y 3–15 | Abreu family. Lina's corner has a paper "Capitão" drawing (a decal is optional). | `SM_DecompChairA01` as lounge seats, IndustryProps pallet as a low table, `SM_Tarp01` over crates. |
| **Observation Lounge** | X 21–28, Y 3–15 | Long Window on the +Y wall (6 × 2.4 m); floor cupola (3 m diameter, centred X 24.5, Y 9). Bhat at the window; Sayegh at the back. | `MI_glass_01` window panes, `railing_*` around the cupola, `lamp_80_01` dimmed. |
| **Cryo Bay C** | X 28–44, Y 3–15 | 24 cradles: front row 613–624 at Y 12, back row 601–612 on a 0.6 m riser at Y 8, all facing the +Y Long Window. (Since report 46 the front row counts back, from 613 at the +X end, 1.15 m apart, with a way round that end.) Player = **614**, Lina = 613, Tomas = 615, Onodera = 616, Matos = 624, Umeh = 612. Bible POI_START_CRYO_FAN source. | Cradles are Track F meshes (§11.8). Placeholder: `SM_BedBase01` tilted 60° with a `SM_WinMetal01` lid. Ceiling `lamp_120_02` night-dimmed. |
| **Whitebox** | X 44–56, Y 3–15 | Player wakes in the decompression chair. Bible POI_MEDBAY_WHITEBOX. | `MI_tiles_wall_01` walls, `MI_cross_red` decals, 3 × `SM_BedBase01` + `SM_BedSheets01`, `SM_DecompChairA01`, `SM_Terminal01`, `SM_ScreensA02`, `SM_LabLampA01`, `SM_OxygenCylinder01`. |
| **The Well** | X 56–84, Y 3–19, Z 0–7 | Assessment bay (§5). Gantry at Z 3.5 along X 62–74, Y 7–9, with stairs at X 64. Matos's desk is on the gantry. | `scaffold_*` gantry, `stairs_01`, `railing_*`, `ladder_200` (out of the foam pit), `hydraulic_pillar`. Station hardware is in §5.3. |

### 3.3 Out the windows

`AQRSpaceBackdrop` (Track C) draws everything outside. It is a **camera-centred diorama**: its root follows the active camera's location each tick (translation only), so the sky set behaves as if it were infinitely far away.

- **Sky set:**
  - A star sphere.
  - The moon: a 1:1000-scale sphere with baked albedo, night lights off, a Fresnel limb glow, and angular size matched to range.
  - Jupiter: a cream-banded disk, **4.25°**.
  - The sun: a disk plus a directional light at about 4,700 lux, which is space sunlight at 5.2 AU.
- **Spin:** while Ring B spins, the sky set rotates about the map's Y axis at **−ω = −0.296 rad/s**. Its directional light rotates with it, so sunbeams sweep across the lounge floor every 21.2 s, and Jupiter and the moon rise through the floor cupola once per lap.
- **Despin:** `SetSpinRate(0..1)` ramps the spin to zero. This is "the stars stop".
- **Near set:** Ring A's aft face, the Waist truss and the spine. It is anchored to the nearest window anchor actor (`PRO_WindowAnchor_Lounge` or `PRO_WindowAnchor_BayC`) rather than the camera, so it shows parallax. Ring A rotates at **−2ω** relative to the window. The near set uses the Track F exterior meshes, with a primitive placeholder (a torus and a cylinder) until those land.
- **Range scale:** the moon's angular size is driven by the `RangeKm` phase value: 71,400 km at the title card, about 18,000 km at impact. That is 10.2° growing to 39°.

### 3.4 Lights

Every ship light carries one actor tag: `PRO_Light_Normal`, `PRO_Light_Night`, `PRO_Light_Alarm` or `PRO_Light_Emergency`. `UQRPrologueSubsystem::SetShipLights(State)` toggles visibility and intensity by tag.

| State | Normal | Night | Alarm (red, 1 Hz, under 3 Hz so photosafe) | Emergency (amber strips) |
|---|---|---|---|---|
| Normal | on | off | off | off |
| Night (Cryo Bay after 20:40) | 30 % | on | off | off |
| Alarm | off | off | on (steady red if ReduceFlashing) | on |
| Dark (after the hit) | off | off | off | on, 40 % |

---

## 4. Cast

Each character has:
- A stable id, which is the row name in `DT_ProloguePassengers`.
- A post (where they stand).
- Dialogue nodes in `DT_PrologueDialogue`, keyed `<ID3>_<node>`.

All characters are `AQRPrologueNPC`: brain off, faces the player when talked to, invulnerable (§11.4). Mannequin bodies come from the existing NPC appearance pipeline (Manny / Quinn), with a per-row jumpsuit tint:
- Crew: slate blue.
- Security: olive-black.
- Colonial Authority: charcoal.
- Medical: white.
- Passengers: *Meridian* teal.

Lina is Quinn at 0.72 scale (see §12.1 risk R11).

The player is addressed in two ways:
- **Umeh** uses `{name}`, through the existing `UQRPronounLibrary` tokens. She is the only one who knows the player as a person.
- **Everyone else** uses the cradle number, "six-one-four", or nothing.

Pronoun tokens appear only where the player is talked *about*.

**Writing rules for every line in this file:**
- No double-quote characters inside spoken lines. The CSV import needs this, and they read better without.
- Every line fits two subtitle rows at the default scale.
- Each NPC conversation is a linear chain. `FQRDialogueNodeRow` has no branching (exists).
- Each NPC has a `_REPEAT` node and a `_POST` node. The NPC switches its `StartNodeId` when the prologue state changes, because `RequiredTags` is declared but not read by `UQRDialogueComponent` (exists, unenforced).

### 4.1 Roster

Names chosen by the user on 2026-12-23. The ids of dialogue nodes keep their first prefixes (`OKA_` Umeh, `REY_` Matos, `RAM_` Bhat, `HOL_` Docherty, `LIN_` Forsgren, `KES_` Claes, `SAT_` Onodera, `HAD_` Sayegh): only the ids, never shown.

| Id | Name, role | Post | Voice direction | After the crash (hooks, not built here) |
|---|---|---|---|---|
| `CRW_UMEH` | **Dr. Ngozi Umeh**, Chief Medical Officer, 54, Lagos-born, trained in London | Whitebox, then Bay C (cradle 612) | Alto, unhurried, dry warmth, clinical precision | Strong MQ_002 leader candidate. The voice in the player's head on the surface (§8.3). |
| `CRW_MATOS` | **SFC Ivelisse Matos**, Colonial Security, assessment instructor, 44, San Juan | The Well's gantry (cradle 624) | Clipped, deadpan, never raises her voice, which is why it lands when she does | **First MQ_002 survivor.** |
| `CRW_DOCHERTY` | **Callum Docherty**, ring engineer, 36, Glasgow | Main Street service panel by the B4/B5 vestibule | Fast, cheerful, fatalistic | Bore Eight engineering hook |
| `CRW_BHAT` | **Lt. Sahana Bhat**, Flight Dynamics Officer, 29, Bengaluru | Observation Lounge, at the Long Window | Precise; anxiety disguised as numbers | Forward half; likely lost |
| `CRW_FORSGREN` | **Isak Forsgren**, comms officer, 47, Uppsala | Galley Three, corner table, headset | Soft, insomniac, half-amused | Tallfall mast comms puzzle |
| `CRW_HAUSER` | **Benedikt "Benno" Hauser**, galley chief, 61, Rosenheim | Galley Three counter | Warm, theatrical | POI_GALLEY_RIB_03 flavour |
| `CA_CLAES` | **Olivier Claes**, Colonial Authority liaison, 45 | Rib B6 hatch | Courteous, immovable | Rib B6 = Blackglass hook |
| `CA_SAYEGH` | **N. Sayegh**, "unlisted specialist", no badge | Back of the lounge, by the cupola | Quiet, curious, unsettlingly calm | Never in a cradle. Gone after the assessment: her seat is empty, her cup is still warm. |
| `COL_ABREU_TOMAS` | **Tomás Abreu**, agronomist, 41, Goiás | Commons (cradle 615) | Gentle, proud | Seed potatoes: a farming hook |
| `COL_ABREU_LINA` | **Lina Abreu**, 9 ("sixteen on paper"), with **Capitão**, a toy capybara | Commons (cradle 613, next to the player) | Bright, deadpan | Pod 613's beacon is a natural MQ_002 lead; Capitão is a findable keepsake |
| `COL_ONODERA` | **Dr. Tomoko Onodera**, geologist, 72, Sendai | The Well, by the duct (cradle 616) | Sharp, competitive, funny | Basalt / meltline knowledge NPC |
| `ORA` | **ORA**, ship's operations voice | PA speakers, cradle speakers | Female, calm, clinical, precise to the second; never hurried, even at the end | Dies with the ship. The pod keeps a compressed copy (**Pod 614**). |
| `PLAYER` | **You** | — | Two drop-in takes, A and B (§10.4) | — |

### 4.2 Dialogue (interactive nodes)

`→` marks the `NextNodeId` chain. Every node's speaker is the character unless noted.

**Umeh** (auto-starts on `MedBayWake`)
- `OKA_MB_01`
  - "There you are. Don't stand yet. Your inner ear is three days behind the rest of you."
  - "Follow my finger. Good. Your eyes have caught up with your body."
  - "Blood's fine. Bone density is down eight percent, which is what seven years flat on your back buys you. Nothing heavier than a fork tonight."
  → `OKA_MB_02`
- `OKA_MB_02`
  - "Hold still. Last sample."
  - *(Director applies `AddInjury(Bleeding, Minor)`; sound: needle hiss.)*
  - "Ah. You're a bleeder. Good, that saves me a demonstration."
  - "Bandage is in your first slot. Put it on before you drip on my floor."
  - *(End. The objective prompt takes over; §5.1.)*
- `OKA_MB_03` (auto when Bleeding clears)
  - "Neat. Remember how that felt. You won't always have a doctor standing over you."
  - "Sergeant Matos runs your Readiness Assessment in the Well, aft along Main Street, Rib Five. Pass it and I sign you back into your cradle."
  - "If you fail she makes you do it again, and I stay up late. Off you go, {name}. Slowly."
- `OKA_REPEAT`
  - "The Well is through the second pressure door. If she shouts, it's because the fans are loud in there."
- `OKA_POST`
  - "Matos says you're fit. She used a whole sentence for it. I've been sending her notes for a month and I get 'seen'."
  - "Cradle six-one-four, front row. I'll come round and do your straps."

**Matos** (on the gantry; her station lines are PA cues in §5)
- `REY_TALK`
  - "You want a conversation, six-one-four, pass something first."
- `REY_REPEAT`
  - "Keep moving. I can see all fourteen from up here."
- `REY_POST`
  - "You're done. Go."
  - "Six-one-four. If anything does go wrong tonight, get moving first. You can look around once you're moving."

**Docherty**
- `HOL_01`
  - "You're one of Umeh's fresh ones. Turn your head slow. This ring does a full lap every twenty-one seconds."
  - "Floor's doing thirty-three metres a second. Whip your head round and you'll be lying on it. That's Coriolis, that."
  - "She was built for Mars, the old girl. They bolted on a bigger tank and pointed her at Jupiter. Seven years later, here we are."
  → `HOL_02`
- `HOL_02`
  - "Despin's at twenty-one hundred. Four minutes from three rpm to nothing."
  - "If you hear two, come and find me."
  - "Probably."
- `HOL_REPEAT`
  - "I'm only tightening a few things. Mind the panel, it's got my supper in it."
- `HOL_POST`
  - "Passed the Rat Run? Matos said adequate. Highest mark she's given since Mars."

**Bhat**
- `RAM_01`
  - "Come and look. That's Ring A going the other way. They counter-rotate so the ship doesn't twist itself apart every time we turn."
  - "And that's her. Semele. Seventy thousand kilometres and closing. I was eleven when she turned up. My father woke me to look, and you couldn't see a thing."
  → `RAM_02`
- `RAM_02`
  - "I'm tracking a debris stream across our approach. Retrograde. It isn't in the ephemeris."
  - "A stream like that gets swept clean in a few thousand years. Unless something keeps feeding it."
  - "It's nowhere near our corridor. I've run it six times."
  → `RAM_03`
- `RAM_03`
  - "Old sailors' rule, if you ever stand a watch. A light that drifts across your window is going somewhere else."
  - "A light that doesn't move is coming straight at you."
- `RAM_REPEAT`
  - "Stand here and watch the floor window. Jupiter comes round three times a minute, near enough."
- `RAM_POST`
  - "Seven times now. It's still nowhere near us."
  - "The small ones burn when they hit the air down there. If you're still awake on the night side, look for them."

**Forsgren**
- `LIN_01`
  - "We sent four drones ahead at forty thousand kilometres. Atmospheric profilers. All four went quiet at entry interface."
  - "The last packet from each one is clean. Temperature, pressure, all of it normal. Then there isn't a next packet."
  → `LIN_02`
- `LIN_02`
  - "Want to hear something?"
  - *(Plays cue `SFX_TheSong`, 6 s.)*
  - "That's the signal. The one that started all of this. Sped up six hundred times it's almost a melody."
  - "The crew call it the Song. I've listened every night for a month, and I still can't hum it back."
  → `LIN_03`
- `LIN_03`
  - "There's encrypted traffic on a Colonial Authority key. The light-lag is wrong for Earth."
  - "It's coming from down there."
- `LIN_REPEAT`
  - "Claes says it's a relay echo. I sent it a line of rubbish this morning. It asked me to repeat."
- `LIN_POST`
  - "Claes took my headset. A security matter, he says. It's a headset."

**Hauser**
- `HAU_01`
  - "Eat! Real potatoes, first in seven years. Well. From powder. But the powder was from real potatoes."
  - "Doctor says nothing after nineteen hundred, so tonight is the last supper. Ach, don't make that face. Eat."
- `HAU_REPEAT`
  - "Ration bars are at the Well. Mine taste better. Don't tell Matos."
- `HAU_POST`
  - "Kitchen's closed. Gute Nacht. Tomorrow I bake."

**Claes**
- `KES_01`
  - "Rib Six is a Colonial Authority section. Nothing in there concerns the passenger manifest."
  - "Your instructions are sealed until arrival. For everyone's benefit, including yours."
  → `KES_02`
- `KES_02`
  - "You'll be briefed when your group is briefed. There is a schedule. I don't write it."
- `KES_REPEAT`
  - "Still sealed."
- `KES_POST`
  - "Shouldn't you be in your cradle?"

**Sayegh**
- `HAD_01`
  - "Do you know what's strange about it? Not that it appeared. Its orbit."
  - "I grew up with four brothers. I know what a room looks like when somebody has just tidied it."
  - "Somebody tidied it."
- `HAD_REPEAT`
  - "You won't find me on the list. I looked."
- *(No post node. On `PostAssessment` the actor hides, and an empty chair plus a steaming cup, `SM_Device01` as placeholder, stay.)*

**Tomás Abreu**
- `ABT_01`
  - "Seed potatoes. Forty kilos from the Cerrado, and they let me bring every one."
  - "I wanted lime as well, for sour ground. They made me choose, lime or a winter coat. So I hope it's warm."
- `ABT_REPEAT`
  - "If you see Lina, tell her the capybara can't come to dinner."
- `ABT_POST`
  - "She's asleep already. She got in before they called her row."

**Lina Abreu**
- `ABL_01`
  - "This is Capitão. He's a capybara. He isn't allowed in the cradle, but Doctor Umeh said she didn't see him."
  - "Papai says I'm sixteen on paper. I'm nine. Sleeping doesn't count."
- `ABL_REPEAT`
  - "Capitão says you walk funny. It's the ring. Everybody does."
- `ABL_POST` (at her cradle)
  - "Capitão's scared of the dark. I'm not. I'm just telling you about him."

**Onodera**
- `SAT_01`
  - "I failed the duct twice. My knees are older than this ship's design."
  - "I'll crawl through something on the ground tomorrow and nobody will be holding a stopwatch."
  → `SAT_02`
- `SAT_02`
  - "Have you looked out the lounge window? Those dark plains are flood basalt. The bright edges are meltlines, where ice meets rock and makes water."
  - "That's where we'll live. Remember I said so."
- `SAT_POST`
  - "Passed? Show-off."

---

## 5. Fitness test: the Standard Readiness Assessment ("the Rat Run")

### 5.1 Before the Well: the bandage lesson (Whitebox)

This is the one survival skill taught on the ship, because the surface opens with a bleed (§8).

1. On `MedBayWake`, the player sits in the decompression chair. Look is allowed; movement unlocks after `OKA_MB_01`.
2. Umeh's `OKA_MB_02` applies `UQRSurvivalComponent::AddInjury(EQRInjuryType::Bleeding, Minor)` **(exists)**, and gives `MED_BANDAGE` ×2 into hotbar slot 1.
3. The prompt reads: `{key:Hotbar1} Select bandage · {key:UseHeld} Apply`.
   - Medicine use is the existing hotbar path: `UseHeld`, then `ApplyMedicine`. Any id containing `BANDAGE` treats Bleeding **(exists)**.
4. When `HasInjury(Bleeding)` turns false, the director plays `OKA_MB_03` and moves to `ShipOpen`. One bandage is left in slot 1 and is not carried to the surface (§9.4).

### 5.2 Design rules

- **One verb per station.** Each station teaches exactly one control and checks exactly that control.
- **Prompts show the player's real bindings.** `{key:Sprint}`-style tokens resolve through `UEnhancedInputLocalPlayerSubsystem::QueryKeysMappedToAction` against the character's `UInputAction` properties (`SprintAction`, `JumpAction` and so on), looked up by reflection. `{key:HotbarN}` maps to `HotbarSlotActions[N-1]`. Rebinding is therefore respected for free.
- **Nobody fails out.** A failed check replays the fail line and resets the station.
  - A **hint** cue plays after `HintAfterSeconds` (default 45 s).
  - After `SkipAfterSeconds` (default 150 s), Matos offers a skip (`REY_SKIP`) and the pause menu shows **Skip this station**.
- **Weapons never leave their station.**
  - The pistol and rounds are issued at the S10 rack and removed when the player leaves the lane volume.
  - The crash axe is issued at S11 and removed when the player leaves the S11 volume.
  - With no weapon anywhere else on the ship, NPC safety becomes a backstop, not the main defence (§11.4).
- **Matos watches from the gantry.** Her station lines are PA cues (`EQRCueBus::PA`), with a slight reverb so they read as coming from the room. Talking to her directly uses the dialogue nodes in §4.2.
- **Order is free after S01.** Stations unlock in sequence by default. `bStrictOrder=false` on a row lets later stations be done early. Default: S01–S06 strict, S07–S13 free, S14 last.
- **Vitals on entry to the prologue:** Hunger 35, Thirst 30 ("seven years on a drip"). Health is clamped to at least 20 for the whole prologue.

### 5.3 Stations

Coordinates are in Well space (map metres, §3.1). Params are columns `ParamA`, `ParamB`, `ParamC` in `DT_PrologueAssessment`.

| Id | Name | Teaches | Hardware and location | Prompt | Pass check (exact) | Params |
|---|---|---|---|---|---|---|
| S01 | Baseline | Move, look | Yellow floor pad X 58–62, Y 3–7. Three status lamps: west wall, ceiling, east wall. | `{key:Move} Move · {key:Look} Look` | Player inside the pad volume, then each lamp gazed in turn: camera forward within 6° of the lamp for ≥ 0.4 s. Each lamp turns green when it passes. | A = 6 (deg cone), B = 0.4 (s) |
| S02 | Gait | Sprint, stamina | 20 m lane, start X 62, finish X 82, Y 4–6.5 (runs spinward) | `Hold {key:Sprint} Sprint` | Timer starts when the foot leaves the start line and stops at the finish line. Pass if ≤ ParamB. A walk at 350 cm/s takes 5.7 s; a sprint at 600 cm/s takes 3.3 s. | A = 20 (m), B = 4.5 (s) |
| S03 | Gap | Jump | Foam-pit trench across X 79–84, Y 8.6–10.4: 1.8 m wide, 1.2 m deep. Ladder out on the east side. | `{key:Jump} Jump` | Player lands in the far volume without touching the pit volume. Pit overlap means fail; reset at the ladder top. | A = 180 (cm), B = 120 (cm depth) |
| S04 | Wall | Vault | Full-width wall at Y 12.5–13, height 110 cm. Above the about-90 cm jump apex, inside the 35–140 cm vault window **(exists)**. | `{key:Jump} at a ledge to vault` | `AQRCharacter::Vault->OnVaultStarted` **(exists)** fires while the player is inside the station volume, then the player reaches the far side. | A = 110 (cm) |
| S05 | Duct | Crouch | Duct X 70–76, Y 14–16: 1.2 m clearance, 6 m long. Entrance faces east. Standing capsule is 176 cm, crouched 80 cm. | `{key:Crouch} Crouch (toggle)` | Player overlaps the exit volume at X 70 after entering at X 76 | A = 120 (cm), B = 6 (m) |
| S06 | Corner | Lean | L-wall X 64–69, Y 13–17, with a "feet stay here" floor decal volume. Three numbers (7, 2, 9) one above the other on a board past the open end of the wall, X 64.2, Y 16.5: a lean moves the eye 22 cm and no more. | `{key:LeanLeft} / {key:LeanRight} Lean` | For each placard: `abs(FPView->GetCurrentLean()) ≥ ParamA` **(exists)**, the camera has a clear line trace to the placard, and the player's feet are inside the cover volume. Placards pass in any order and light when read. | A = 0.5 (lean fraction) |
| S07 | Locker | Interact | Issue locker X 60–63, Y 17–19 (`SM_Rack01` + `control_panel_01` thumb plate) | `{key:Interact} Sign for your kit` | Interact. Grants `FOD_FIELD_RATION` ×1 to slot 2 and `EQP_CANTEEN` ×1 to slot 3 with `LiquidML` 250, safe. | — |
| S08 | Pack | Inventory | Same place | `{key:Inventory} Inventory` | `InventoryGrid` opened, then closed | — |
| S09 | Fuel | Select, use, eat, drink | Bench X 63–66, Y 17–19 | `{key:Hotbar2} Ration · {key:Hotbar3} Canteen · {key:UseHeld} Use` | `Survival->Hunger` rose after a `Food` use, **and** the canteen instance's `LiquidML` fell | — |
| S10 | Lane | Aim, fire, reload | Lane X 56.5–59.5, Y 8–19, **fore–aft**. Firing line at Y 19. Targets at 5, 8 and 11 m (Y 14, 11, 8). Backstop at Y 7.5. Rack at the firing line. | `{key:UseHeld} Aim · {key:Fire} Fire · {key:Reload} Reload` | Rack interact grants `WPN_SERVICE_PISTOL` (`LoadedRounds` 4) and `AMO_PISTOL` ×12. Count `Weapon->OnWeaponFired` **(exists)** events whose Target is an `AQRAssessmentTarget`. Pass when hits ≥ ParamA, and ≥ 1 hit while `FPView->IsADS()`, and ≥ 1 `OnWeaponReloaded`. If rounds left plus loaded < hits still needed, auto-resupply +8 (`REY_S10_RESUP`). Leaving the lane strips the pistol and all `AMO_PISTOL`. | A = 5 (hits), B = 8 (resupply) |
| S11 | Breach | Melee | Red-glass axe box and strike pad on a mock pressure-door panel, X 61, Y 15 (east of the lane) | `{key:Interact} Take the crash axe · {key:Fire} Swing` | Grants `EQP_HATCHET_T1` (melee by name **(exists)**). ParamA hits on `AQRStrikePad`, via `OnWeaponFired` Target or the pad's `TakeDamage`. Leaving the volume strips the axe. | A = 3 |
| S12 | Log | Codex | Matos's gantry desk (stairs X 64, Y 8) | `{key:Codex} Codex` | `CodexWidget` opened, then closed. On station entry, codex entries are recorded so the log isn't empty: `CDX_LORE_MERIDIAN`, `CDX_LORE_SRA`, `CDX_LORE_SEMELE`, `CDX_PERSON_UMEH`, `CDX_PERSON_MATOS` (Category `Lore` / `Person`, via `UQRCodexSubsystem::Record` **(exists)**). | — |
| S13 | Hold | Pause | Same desk | `{key:Pause} Pause` | Pause menu opened, then closed | — |
| S14 | Sign-off | — | Same desk | `{key:Interact} Sign off with Matos` | Interact once all of S01–S13 have passed; plays `REY_S14_*` | — |

Expected total: 8–11 minutes for a first-timer.

### 5.4 Matos's PA lines

| Cue | Line |
|---|---|
| `REY_S00_01` (entering the Well) | "Six-one-four. Sergeant First Class Matos, Colonial Security. I have you for twenty minutes and Group D is already in the corridor." |
| `REY_S00_02` | "This is the Standard Readiness Assessment. The crew call it the Rat Run. Fourteen stations, and you do all of them." |
| `REY_S00_03` | "Nobody goes back in a cradle until I've seen them walk, run, climb, eat and shoot. Yellow pad. Now." |
| `REY_S01_IN` | "Walk to the yellow pad. Then look at each light as it comes on. Left. Up. Right." |
| `REY_S01_OK` | "Eyes work. Legs work. Strong start." |
| `REY_S01_HINT` | "The lights, six-one-four. West wall, ceiling, east wall." |
| `REY_S02_IN` | "Twenty metres in four and a half seconds. You'll have to sprint. Watch your stamina. The ring will lie to you about how fit you are." |
| `REY_S02_FAIL` | "Too slow. Seven years asleep, I'll allow it. Go again." |
| `REY_S02_OK` | "That'll do. Breathe through it." |
| `REY_S03_IN` | "Gap. One point eight metres. Run at it. The foam's there for people who stop to think." |
| `REY_S03_FAIL` | "Foam pit. Ladder's on your right. Nobody saw that." *(beat)* "I saw that." |
| `REY_S03_OK` | "Clean." |
| `REY_S04_IN` | "A hundred and ten centimetres. Too high to jump flat. Go at it and climb." |
| `REY_S04_HINT` | "Jump at the edge, not before it. Let your hands do the work." |
| `REY_S04_OK` | "There it is." |
| `REY_S05_IN` | "Duct. One point two metres of clearance, six long. Doctor Onodera has failed this one twice. She's seventy-two. Don't be slower than her." |
| `REY_S05_HINT` | "Crouch before you go in. You can't fold in half once you're stuck." |
| `REY_S05_OK` | "Onodera's going to hate you." |
| `REY_S06_IN` | "Without stepping out from that wall, read me the three numbers on the placards behind it." |
| `REY_S06_HINT` | "Lean. Don't step. Your feet stay behind the wall." |
| `REY_S06_OK` | "Seven. Two. Nine. You'll want that habit on the ground." |
| `REY_S07_IN` | "Issue locker. Ration and canteen. Thumb on the plate to sign for them." |
| `REY_S07_OK` | "If you lose the canteen, there's a form. Don't lose the canteen." |
| `REY_S08_IN` | "Open your pack. Know where everything lives before you need it in the dark." |
| `REY_S08_OK` | "Close it. Now you know." |
| `REY_S09_IN` | "Seven years on a drip and your stomach has forgotten what it's for. Doctor's orders, nothing after nineteen hundred, so eat now. Ration, then water. Slowly." |
| `REY_S09_OK` | "Good. Sit a second if it wants to come back up." |
| `REY_S10_IN` | "Range. This lane runs fore and aft, along the spin axis. Fire across the ring and it turns under your round, twenty centimetres over fifteen metres. The hull is not a backstop." |
| `REY_S10_IN2` | "Frangible rounds. Even so. Five hits, at least one aimed, and reload before you run dry, not after." |
| `REY_S10_RESUP` | "Out? I've restocked the rack. The Authority is billing you." |
| `REY_S10_OK` | "Holster it. It stays here." |
| `REY_S10_STRIP` | "Range weapons don't leave the range." |
| `REY_S11_IN` | "Crash axe. Every corridor has one behind red glass. If a pressure door jams, you don't go through the door. You go through the panel beside it. Three strikes." |
| `REY_S11_OK` | "Door's open. Somebody lives." |
| `REY_S11_STRIP` | "Back behind the glass." |
| `REY_S12_IN` | "Open your log. Anything you study goes in there. Write it down while you're looking at it." |
| `REY_S12_OK` | "Good. I still write down what I had for breakfast." |
| `REY_S13_IN` | "There's a pause on your handset. Find it now, so you're not looking for it later." |
| `REY_S13_OK` | "And back. Up the stairs. Sign-off." |
| `REY_S14_01` | "Six-one-four, you are fit for descent. I'm putting you down as adequate." |
| `REY_S14_02` | "Go see the doctor. Despin is at twenty-one hundred. If you're not strapped in when the stars stop, you'll be on the ceiling." |
| `REY_SKIP` | "If it isn't clicking, tell me on your handset and I'll mark this one done. I won't tell Onodera." |

---

## 6. Pod and meteor sequence (`PodSequence`, about 60 s)

**Trigger.** In `PostAssessment`, the cradle 614 actor (`AQRCryoPodActor`, `IQRInteractable`) shows `{key:Interact} Climb into cradle 614`. Every other cradle is inert.

**Camera.** A fade of 0.4 s, then the view moves to the pod's `EyeCamera`: reclined 30°, facing the Long Window. Look is allowed within yaw ±50° and pitch −30° to +20° of the pod's forward. Movement, interact and weapons are locked.

**Skip.** From t = 1 s, holding `{key:Jump}` for 1.5 s skips to the fall cinematic's F11 (§7, §9.3). The hint appears on the first press only.

| t (s) | Picture | Sound | Cue: line |
|---|---|---|---|
| 0.0 | Inside the cradle. Umeh at the side rail. Lina in 613 to the left, Capitão on her chest. | Bay ambience, ring hum | — |
| 0.5 | Umeh checks the straps | strap clicks | `OKA_POD_01` Umeh: "Arms in. Good." |
| 1.5 | | | `OKA_POD_02` Umeh: "Deep breath for me, {name}." |
| 3.0 | She steps back toward 612 | | `OKA_POD_03` Umeh: "I'm in six-one-two, right behind you. If you wake first, don't sit up quickly." |
| 5.0 | Lid lowers; glass shows the cradle HUD `614 · 20:52` | servo whine, seal hiss; outside sound low-passes to "inside the cradle" | — |
| 6.0 | | dry cradle speaker | `ORA_POD_01` ORA: "Cradle six-one-four. Occupant secure." |
| 8.0 | Hand-cold shimmer at the frame edge | IV pump tick | `ORA_POD_02` ORA: "Beginning sedation. You may feel cold in your hand." |
| 10.5 | Blur starts; vignette 0.3 | | `ORA_POD_03` ORA: "Sleep well. I'll wake you in orbit." |
| 11–14 | Slow blink: close 0.6 s, black 0.8 s, open 0.8 s | breath slows | — |
| 14.0 | **The stars stop.** Over 6 s the backdrop spin ramps from ω to 0. Ring A's turning slows too. Capitão drifts up off Lina's chest and bumps her lid glass. | ring hum pitches down (`SFX_Despin`) | `ORA_DESPIN_01` ORA (PA, muffled): "Ring B despin in progress." |
| 17.5 | | three clamp bangs through the frame (Docherty's bang) | `ORA_DESPIN_02` ORA: "Despin complete. Ring B is at rest." |
| 20.0 | Long blink, heavier blur | | — |
| 22.0 | **Eyes close.** Black for 2.0 s. Lid HUD ghost: `614 · 21:04`, ticking fast to `23:51`. | near silence, slow heartbeat | — |
| 24.0 | Eyes half-open, heavy blur. The moon's **night side** fills the lower window, faintly Jovianlit. Thin, bright **meteor streaks** scratch silently across its atmosphere: Bhat's stream. | faint hum, breath | — |
| 25–31 | More streaks; HUD `23:52 … 23:54` | | — |
| 31.0 | **One point of light does not move.** It brightens. The window's collision overlay snaps a red bracket onto it: `TRK 0417 · 352 km · 14.1 km/s · T-25`. | overlay chirp (`Sci-Fi_Interface_8-1`) | — |
| 33.0 | **Lights go red** (`SetShipLights(Alarm)`), visible through the lid | **General alarm**: 7 short + 1 long (`SFX_GeneralAlarm`, 10 s) | `ORA_ALM_01` ORA: "Collision warning. Collision warning." |
| 35.0 | Blur snaps clear over 1.5 s: the sharpest frame of the scene | heartbeat starts at 60 bpm and climbs | `ORA_ALM_02` ORA: "Emergency arousal. Sedation reversal administered." |
| 36.0 | Look-assist: the camera eases 25° left for 2.5 s (player can override). **Lina is awake**, both palms on her glass, staring at the player, Capitão clutched to her. Her mouth moves. | `[muffled shouting]` (caption only) | — |
| 38.0 | Bracket reads `T-18`. The point is brighter than any star. | | `ORA_ALM_03` ORA: "Debris track inbound. Contact in eighteen seconds. All hands, brace for impact." |
| 40–52 | **Hyperventilation builds.** Chromatic aberration 0 → 0.8; FOV pulses ±1.5° with each breath; vignette tightens to 0.6; slight camera tremor. | `PLY_HYPER` breath loop rising; heartbeat to 140 bpm | — |
| 42.0 | | intercom from 612, behind | `OKA_POD_04` Umeh: "Breathe with me, {name}. In. Out. Look at me, not the window." |
| 46.0 | | intercom from 624 | `REY_POD_01` Matos: "Heads back! Chins down! Hands on the bar!" |
| 50.0 | | each "Brace" 0.9 s apart | `ORA_ALM_04` ORA: "Impact imminent. Brace. Brace. Brace." |
| 52.5 | **Adrenaline time-dilation.** The rock's approach slows to 0.35×; it resolves into a tumbling, sunlit stone in the last frames. | world audio low-passes; heartbeat and breath dominate | — |
| 54.0 | | | `PLY_NO_01` You: "No. No, no, no." |
| 55.6 | | | `PLY_NO_02` You: "**NO!**" |
| **56.2** | **Impact.** White flash 0.12 s (ReduceFlashing: a 0.4 s fade to 60 % white). Camera impulse. The Long Window **cracks**, then **blows out** 0.4 s later. Loose objects, sheets and a tablet rush past the cradle toward the hole. | structure-borne `SFX_SubThump` + `Explosion_Large_1-1` low-passed at 300 Hz, `SFX_HullGroan`. `SFX_Decompression` roar **thins to nothing over 3 s**. | caption `[impact]`, `[air rushing out]` |
| 57.0 | Lights die. Emergency strips at 40 % amber (`SetShipLights(Dark)`). | | — |
| 59.6 | Through the empty frame: stars, the moon and, directly ahead, the **forward half of the ship drifting away**, venting a glittering plume of ice crystals | **Silence.** Then `SFX_Tinnitus` fades up. | caption `[silence]`, then `[ringing]` |
| 60.0 | Hand-off to the fall cinematic; no cut | cradle speaker crackles | `ORA_HIT_01` ORA (degraded): "Hull breach. Rib B4." / `ORA_HIT_02`: "Spine integrity lost." |

**Why this lands.**
- The player has been told the constant-bearing rule (Bhat), so the still point is dread before ORA says a word.
- They were told about the clamps (Docherty), so the despin bangs are familiar and safe, and the real bang is not.
- Umeh's calm is the last human voice, and the player's body refuses to obey it.

---

## 7. Fall cinematic (`FallCinematic`, about 99 s)

**Driver.** `AQRPrologueCinematic` (§11.5). Times are seconds from the start of the fall.
- **POV shots** use the pod's `EyeCamera`, which moves with the pod rig the cinematic animates.
- **Exterior shots** use a `UCineCameraComponent`.
- **Gating:** F05 and F08 are exterior by default. They fall back to POV when `bExteriorShots=false` (Track C setting) or until Track F's exterior meshes exist.

| Shot | t (s) | Camera | Picture | Sound | Cue: line |
|---|---|---|---|---|---|
| F01 | 0–9 | POV | The forward half (Ring A, spine stub, Tallfall mast) tumbles slowly away and below, venting ice that glitters in sunlight. Meteors still streak the night side. | silence, tinnitus fading, breath | `ORA_FALL_01` (t 2): "Forward section separating." / `ORA_FALL_02` (t 6.5): "Forward section: no telemetry." |
| F02 | 9–18 | POV | Debris drifts past the frame: hull panels, a truss, Ring A cradles, a cargo lander end over end. **Small figures**, people, silhouetted 40–200 m away against the Jovianlit limb. A tote stencilled `ABREU — SEED STOCK — CERRADO` splits; frosted seed potatoes tumble past the glass. | `Hit_Generic_2-1` knocks as small debris strikes the hull (structure-borne); low score drone | — |
| F03 | 18–26 | POV | Orange engine light floods the bay from behind. The cradle presses the camera back 5 cm (+Gx). The moon wheels across the window as the aft half flips. | deep rumble through the frame | `ORA_FALL_03` (t 19): "Orbit is not survivable." / `ORA_FALL_04` (t 21.5): "Committing to emergency descent." |
| F04 | 26–34 | POV | The cradle drops on its rail: clunk, 0.8 s of launch-tube black, then a bang and **outside**. One tumble; thrusters steady it. The aft half recedes above, engine burning, spraying **dozens of pods from its rim like seeds**. Pod 613 drifts alongside for a moment, beacon blinking green. | `Door_Close_4-1` (rail), `SFX_PyroBang`, thruster puffs | `ORA_FALL_05` (t 26): "All cradles: pod mode." / `ORA_FALL_06` (t 28): "Pod release in three. Two. One." / `ORA_FALL_07` (t 32.5, the last full-fidelity ORA line): "Good luck, six-one-four." |
| F05 | 34–44 | Exterior wide | The moon's limb. The forward half's ice plume curving toward the atmosphere. The aft half under thrust. A seed-spray of pods catching sunlight. | score only (vacuum) | — |
| F06 | 44–56 | POV | Entry interface: dull red at the window, then orange-white **plasma**. Shake, g-blur at the frame edges, vignette 0.5. | entry roar through the hull, rising | `POD_01` (t 44.5, compressed ORA): "Pod six-one-four. Autonomous." / `POD_02` (t 47): "Entry interface." / `POD_03` (t 51): "Communications blackout." |
| F07 | 56–64 | POV | Plasma fades. The sky turns **black to indigo to twilight blue**. The curve of the horizon. **Jupiter, a cream-banded 4° disk**, low over the dawn line. The first blue sky in seven years. | the roar drops to wind | — |
| F08 | 64–72 | Exterior (POV fallback) | Drogue snap. Far across the sky, **the forward half falls**: a brilliant streak with a smoke trail, breaking into three. Beyond the horizon, seconds later, a silent dome of light. | drogue jolt (`Whoosh_4-1` + clank); the far flash has **no** sound (distance) | `POD_04` (t 65): "Drogue deployed." |
| F09 | 72–82 | POV | The pod lurches and spins slowly: one main canopy fouled. Cloud rushes up and breaks. Dawn-grey ground below: basalt shelf, crystalline trees catching first light, the glint of a meltline. | wind howl, canopy flutter | `POD_05` (t 73): "Main parachute: anomaly." |
| F10 | 82–92 | POV | Ground fills the window. The pod swings. | heartbeat and breath return | `POD_06` (t 82.5): "Descent rate: eleven metres per second." / `POD_07` (t 85.5): "Retro-rockets armed." / `POD_08` (t 87.5): "Impact with terrestrial body in three. Two. One." |
| F11 | 92–93.5 | Black | **Hard cut to black.** | **Absolute silence, 1.5 s** | — |
| F12 | 93.5–99 | Black | — | **The earthy explosion:** retro roar 0.3 s, then `Explosion_Large_1-1` + `SFX_Vefects_Shockwave_*` (2 s) + `SFX_SubThump` (28 Hz) + `Rock_Large_Debris_1-3`. Dirt and stones rain on metal (`Rock_Impact_11` / `_37`, scattered over 3 s). Creaks. Tinnitus fades in at 97.5. | caption `[impact]`, `[debris raining down]`, `[ringing]` |

At t = 99 the director runs **Handoff** (§9.2). The black screen and tinnitus carry across the level load into §8.

**Debris budget (`DT_PrologueDebris`):**

| Shot | Debris |
|---|---|
| F01 | The forward half as one actor (Track F `SM_PRO_MeridianFwd`), plus ice-vent Niagara |
| F02 | 14 hull panels, 3 truss pieces, 6 Ring A cradles, 1 cargo lander, 1 seed tote that bursts into a 40-piece cluster, 5 body silhouettes |
| F04–F05 | 48 pods as instanced meshes, with emissive green beacons |
| F08 | The forward-half entry streak: a Niagara trail on a spline-moved emitter |

- Bodies use `AQRCineBody`: Mannequin plus a pose from `DeadBodies_Poses_nikoff` (`AS_DeadBody_Pose_Lie_*`), in a passenger-teal jumpsuit tint. They stay ≥ 40 m from camera, in silhouette, with no gore.
- `ReduceGraphicContent` removes every row with `bGraphic=true`.

---

## 8. Surface start: MQ_000 "Cryo Wake" on `L_DevTest`

**Bible source:** Mission Bible L19–22 and Dev Data L6792.

**Entry.** `OpenLevel(L_DevTest, "Mode=Survival?Start=CrashPod?Prologue=1")`. The `Prologue=1` option is present only when the ship was actually played. `AQRGameMode` parses `Start=CrashPod` into `bCrashPodStart` (Track D).

### 8.1 Placement (default; see the decision in §12.3)

- The pod is placed on valid ground **250 m west of `GetStartAnchor()`**, capped at 0.5 × the start safe radius (Dev Data: "Fixed: PlayerStart crash pod inside StartSafeRadiusMeters").
  - The ground trace and slope test are the same as `PlacePlayerAtSurfaceStart` **(exists)**: slope < 20°, no water.
  - The position is a pure function of the start anchor and world seed, so a reload can recompute it (§8.5).
- The pod (`AQRSurfaceWakePod`) lies tilted 14° in a shallow scorched crater:
  - Small fires (`/Game/Vefects/Free_Fire` `NS_Fire_Small*`).
  - A smoke column about 20 m across (`BP_FogArea` or Niagara smoke).
  - A pulsing red interior point light.
- The **daylight marker** is the highest ground-trace sample in a 30–60 m arc to the **east**, out of the smoke and facing both sunrise and the colony.
- The colony (starter village and infrastructure) stays at the start anchor, **unchanged**. From the ridge at first light the player sees its smoke and people 250 m away.

### 8.2 Clock

- Corrected 2026-12-22: the clock needs no offset. `GetDayProgress()` is 0 at **sunrise**, 0.25 at noon, 0.5 at sunset and 0.75 at midnight, and the day number turns at dawn, so every new world already opens on the dawn terminator. `QRWorldClock::HourOfDay` turns progress into o'clock.
- With `DayLengthRealSeconds = 1200` **(exists)**, one game hour is 50 real seconds. The sun stands 17° up after the first minute.

### 8.3 Beats and objectives

`w` is seconds since the map faded in. Objectives use `UQRPrologueSubsystem::SetObjective` (a world subsystem, so it is present on `L_DevTest` too).

| w | Beat |
|---|---|
| 0 | Black. `WAKE_TINNITUS` continues from F12. Input locked. Autosave suppressed (`bSuppressAutosave`). |
| 1.5 | Blink-fade in (camera fade plus a post-process blur 1 → 0 over 4 s). Cracked, frost-smeared lid glass; red light pulsing; smoke and blue dusk outside. |
| 3 | `PLY_GASP`. Health set to 70 and `AddInjury(Bleeding, Minor)` applied: the left forearm, flavour only. Look unlocks. |
| 4 | `POD_W_01` Pod 614: "Ground contact." |
| 5.5 | `POD_W_02` Pod 614: "Occupant: alive." |
| 7.5 | `POD_W_03` Pod 614: "Lid actuators failed. Use manual release." The yellow-and-black release handle glows. |
| 8+ | **Objective 1, "Pull the emergency release":** `{key:Interact}`. A pyro bang (`Explosion_Medium_2-1` + `Whoosh_4-1`) and the lid flies off as a physics-simulated mesh with impulse. Wind and fire ambience rush in (`Ambient_Wind_Loop_1`, `Fire_Burning_Loop_2`). The **emergency cord kit**, an orange bag on the lid tether, is flung about 4 m and lands with a strobe blinking. All input unlocks. |
| — | **Objective 2, "Get out of the pod":** leaving the pod's exit volume runs `ActivateMission("MQ_001")` (DT_MissionsMainQuestline trigger: "Player leaves pod."). Autosave suppression ends. |
| — | **Objective 3, "Recover the emergency kit":** interact grants `MED_BANDAGE` ×2 (slot 1), `FOD_MRE` ×1 (slot 2), `EQP_CANTEEN` ×1 (slot 3, 500 mL safe, the same values as `GrantPendingStarterKit`), `EQP_MULTI_TOOL` ×1 (slot 4). `GrantPendingStarterKit`'s canteen is skipped when `bCrashPodStart` is set. |
| — | **Objective 4, "Stop the bleeding":** prompt `You know how. {key:Hotbar1} Bandage · {key:UseHeld} Apply`. If Bleeding is still on 20 s after the kit, play **`OKA_ECHO_01`** (Umeh, through a memory reverb): "Put it on before you drip on my floor." Without `Prologue=1` the echo is skipped and the prompt reads `{key:Hotbar1} Select bandage · {key:UseHeld} Apply`. |
| — | **Objective 5, "Reach daylight":** the player reaches the marker (≤ 6 m) **and** the sun pitch is ≥ 0°. Arriving early changes the text to **"Watch the horizon"** (about 40 s worst case). |
| on sunrise | **First Light.** The sun's limb clears the ridge at the canon 2,800 lux. Long shadows. The crystalline forest below lights up like stained glass. `MUS_FirstLight` sting. **Title drop:** `QUIET RIFT: ENIGMA` fades in for 4 s, once per profile (`bTitleDropShown` in settings). |
| when objectives 3–5 are all done | `CompleteMission("MQ_000")`. `Codex->Record(CDX_EVENT_IMPACT_HOUR, Lore, "Impact Hour")`. |
| +4 s | From the pod, 45 m behind and attenuated: `POD_W_04` "Beacon active." / `POD_W_05` "Survivor locator transmitting." A red **flare** rises from the pod (a moving emissive sphere plus point light plus smoke trail). Seconds later **two answering flares**: one from the colony 250 m east, one about 900 m north-east (a future MQ_002 lead). |

- Objectives 3–5 may complete in any order. The objective panel lists what remains.
- The bible's tutorial authority ("unlock basic interaction, body HUD, and emergency inventory") is covered by: release (interaction), bleeding (body HUD), kit (emergency inventory).

### 8.4 Codex carry-over

`UQRCodexSubsystem` is a **world** subsystem **(exists)**, so entries recorded on the ship die with the ship's world. When `Prologue=1` is present, Track D records the ship entries again on `L_DevTest`:
- `CDX_LORE_MERIDIAN`, `CDX_LORE_SRA`, `CDX_LORE_SEMELE`.
- `CDX_PERSON_UMEH`, `CDX_PERSON_MATOS`, `CDX_PERSON_LINA`.

They then save normally through `ExportEntries`.

### 8.5 Save and resume (no save-version bump)

- **Autosave** is suppressed only between fade-in and objective 2.
- **A save made mid-MQ_000** (MQ_000 still in `ActiveMissionIds` **(exists, saved)**) reloads like this:
  1. Track D recomputes the pod position (deterministic).
  2. It spawns the pod as an **opened wreck**: no sequence, lid already off.
  3. It re-derives the objectives from world state:
     - Release and exit count as done.
     - The kit counts as done if the inventory holds `MED_BANDAGE` or `EQP_MULTI_TOOL`; otherwise the kit bag respawns beside the pod.
     - Bleeding comes from `HasInjury(Bleeding)`.
     - Daylight comes from distance plus clock.
- **MQ_000 already completed:** nothing spawns.

### 8.6 When the prologue is skipped

- **New Survival without the prologue** still starts in the crash pod. That is the bible opening, and it is now the only Survival start.
  - `Prologue=1` is absent: no Umeh echo, no codex carry-over.
  - Movement and look prompts appear for 6 s after control unlocks, because the player never did the Rat Run.
- **New Creative** is unchanged: no pod, the existing start.

---

## 9. Flow and options

### 9.1 States (`EQRPrologueState`, owned by `AQRPrologueDirector`)

Wall clocks are `ATextRenderActor`s tagged `PRO_Clock`. They show `MISSION DAY 2,637 · hh:mm`, set per state. Ship time jumps between states and does not run in real time, so the fiction never fights the player's pace.

| State | Ship clock | What the player can do | Enters on | Exits when |
|---|---|---|---|---|
| `TitleCard` | — | Nothing (any key skips after 2 s) | Map BeginPlay | 8 s or skip. Card text (typewriter, `ShipLog` style): `UCAV MERIDIAN'S THRESHOLD` / `MISSION DAY 2,637 · SHIP TIME 17:52` / `RANGE TO SEMELE: 71,400 KM` / `MOON ORBIT INSERTION: 00:41` |
| `MedBayWake` | 17:58 | Look; movement unlocks after `OKA_MB_01` | — | Bleeding treated and `OKA_MB_03` finished |
| `ShipOpen` | 18:10 | Everything. Stations live. ORA PA every 150 s (cycling `ORA_PA_01…05`, skipped while any VO/PA cue is playing). | — | S14 passed (or skip assessment) |
| `PostAssessment` | 20:40 | Roam. Bay C lights go `Night`. NPCs switch to `_POST` nodes. Sayegh's actor hides. Umeh moves to cradle 612 (teleported while not rendered). Cradle 614 becomes interactable. | — | Player climbs into 614 |
| `PodSequence` | 20:52 → 23:55 (lid HUD) | Look only; hold-to-skip | Cradle interact | `ReportSequenceFinished(Pod)` |
| `FallCinematic` | — | Hold-to-skip | Pod finished | `ReportSequenceFinished(Fall)` |
| `Handoff` | — | — | Fall finished or skip | Level opens |

ORA's PA and post-assessment lines:

| Cue | Line |
|---|---|
| `ORA_PA_01` | "Attention, Group C. The Readiness Assessment is open in Rib B5, the Well." |
| `ORA_PA_02` | "Range to Semele: sixty-eight thousand kilometres. Moon orbit insertion is scheduled for zero zero forty-one." |
| `ORA_PA_03` | "Galley Three closes at nineteen hundred." |
| `ORA_PA_04` | "Ring B despin begins at twenty-one hundred. All passengers to cradles by twenty fifty." |
| `ORA_PA_05` | "Reminder. Rib B6 is a restricted section." |
| `ORA_POST_01` (on entry) | "Passenger six-one-four, Readiness Assessment complete. Please report to Cryo Bay C, cradle six-one-four." |
| `ORA_POST_02` (+90 s) | "Passenger six-one-four, despin in fifteen minutes. Please report to Cryo Bay C." |
| `ORA_POST_03` (+180 s) | "Six-one-four. The doctor is waiting." |

In `PostAssessment` the wall clocks step with each ORA line: 20:40, then 20:45, then 20:50.

### 9.2 Handoff

1. The director sets `PrologueSeen=true` and `PlayPrologue=false`, auto-unchecking the box after the first full or skipped run. The player can tick it again.
2. It runs `UGameplayStatics::OpenLevel(this, NextLevel, true, "Mode=<Survival|Creative>?Start=CrashPod?Prologue=1")`. `Prologue=1` is passed only if `MedBayWake` was completed, so the Umeh echo always refers to something the player saw.
3. `NextLevel` comes from the `Next=` travel option the main menu passes. The menu's `GameplayLevelName` ("L_DevTest") **(exists)** stays the single source of truth. The default when the option is missing (PIE on the ship map) is `L_DevTest`; `Mode` defaults to Survival.

### 9.3 Skips

| What | How | Result |
|---|---|---|
| Title card | Any key after 2 s | `MedBayWake` |
| A dialogue line | Existing Continue button **(exists)** | Next line |
| A station | Pause menu **Skip this station** (appears after `SkipAfterSeconds`) | Station passed |
| The assessment | Pause menu **Skip assessment** (in `ShipOpen`) | All stations passed, S07 items granted, `PostAssessment` |
| The cinematic | Hold `{key:Jump}` 1.5 s in `PodSequence` or `FallCinematic`. A ring-fill prompt appears on the first press. | Jump to **F11** (black, silence, earthy explosion), then `Handoff`. A skip still ends on the bridge sound. |
| The whole prologue | Pause menu **Skip prologue** (any state; double-click confirm like the main menu's overwrite arm **(exists)**) | Fade, F11–F12, then `Handoff` |
| Never see it | Main menu: untick **Play prologue** | Straight to the crash pod (§8.6) |

### 9.4 What carries to the surface

- **Carries:**
  - The mode (`Mode=`).
  - The fact that the prologue was played (`Prologue=1`): the Umeh echo and the codex carry-over (§8.4).
  - Settings, which live in the ini.
- **Does not carry:**
  - Inventory. The ship's ration, canteen and spare bandage stay on the ship; the pod's cord kit replaces them.
  - Vitals. The surface start sets its own: Health 70 plus Bleeding, Hunger and Thirst at the defaults.
- No save is written in the prologue. Quitting mid-prologue means it restarts next time unless the box is unticked.

### 9.5 Main menu (`QRMainMenuWidget`, Track A)

- A new checkbox row under **New Survival**: `[x] Play prologue (about 15 minutes)`.
  - Its value is read from and written to the `PlayPrologue` setting.
  - It is hidden when no prologue map exists. The check is `FPackageName::DoesPackageExist("/Game/QuietRift/Maps/L_Prologue_Ship")`, so a checkout without the map degrades cleanly.
- **New Survival** deletes the slot as today **(exists)**, then does one of two things:
  - If Play prologue is ticked: `OpenLevel("L_Prologue_Ship", "Mode=Survival?Next=<GameplayLevelName>")`.
  - Otherwise: `OpenLevel(GameplayLevelName, "Mode=Survival?Start=CrashPod")`.
- **New Creative** and **Continue** are unchanged.

### 9.6 Pause menu (`QRPauseMenuWidget`, Track A) in the prologue world

| Entry | Behaviour |
|---|---|
| Resume, Settings, Quit to Menu, Quit to Desktop | As today. The quit paths already only save through `AQRGameMode`. |
| **Skip this station** | Visible only while a station has offered a skip |
| **Skip assessment** | Visible in `ShipOpen` only |
| **Skip prologue** | Always visible; double-click confirm |
| Save | Replaced with a disabled label reading **The ship keeps its own log.** Today's "Can't save here" check stays as the fallback for other non-`AQRGameMode` maps. |

The prologue world is detected with `UQRPrologueSubsystem::Get(this)->IsPrologueWorld()`.

### 9.7 Settings (`QRSettingsWidget`, Track A)

New keys live in the existing GConfig section `/Script/QuietRiftEnigma.UserSettings` in `GGameUserSettingsIni` **(exists)**, read through `FQRPrologueSettings`.

| Key | Default | UI | Effect |
|---|---|---|---|
| `Subtitles` | true | toggle | All cue and dialogue subtitles |
| `SubtitleScale` | 1.0 | slider 0.8–1.6 | Font scale |
| `SpeakerNames` | true | toggle | "Umeh:" prefixes |
| `ReduceCameraShake` | false | toggle | Shake ×0.25; disables FOV breath pulses and the pod look-assist |
| `ReduceFlashing` | false | toggle | Impact flash becomes a 0.4 s fade; alarm lights steady instead of 1 Hz |
| `ReduceGraphicContent` | false | toggle | Drops `bGraphic` debris rows (falling bodies) |
| `PlayPrologue` | true | (main menu checkbox) | §9.5 |
| `PrologueSeen` | false | hidden | Set at handoff |
| `PlayerVoice` | 0 | A / B / Silent | Which `PLY_*` take plays; Silent = subtitles only |
| `TitleDropShown` | false | hidden | §8.3 |

### 9.8 Co-op

- The prologue is **host or solo only**. `AQRPrologueGameMode::PreLogin` rejects remote joins with "The host is in the prologue. Join after landing."
- After handoff the host is on `L_DevTest` and the existing join flow applies.
- `bCrashPodStart` affects the host's pawn only. Clients spawn as today.

### 9.9 Developer commands and options

- **Exec functions on `AQRPrologueGameMode`:**

  | Command | Effect |
  |---|---|
  | `QRPro_Jump <State>` | e.g. `QRPro_Jump PodSequence` |
  | `QRPro_PassAll` | Pass every station |
  | `QRPro_Cue <CueId>` | Play one cue |
  | `QRPro_Lights <Normal\|Night\|Alarm\|Dark>` | Set the ship lights |
  | `QRPro_Handoff` | Run the handoff now |

  GameMode exec functions are reached through the player controller's console exec chain. If that fails in 5.7, move them to `UQRCheatManager`. That is a one-line change, but the file belongs to no track, so the integration step does it.
- **Travel option:** `?Jump=<State>`, e.g. `open L_Prologue_Ship?Jump=FallCinematic` from the console.

### 9.10 Time budget

| Segment | First-time player | Skipping everything optional |
|---|---|---|
| Title card | 0:08 | 0:02 |
| Med bay and bandage | 1:30 | 0:45 |
| Roaming and talking (optional) | 2:00–5:00 | 0 |
| Readiness Assessment | 8:00–11:00 | 0:05 (skip) |
| To the cradle | 0:45 | 0:30 |
| Pod sequence | 1:00 | 0 (hold-skip) |
| Fall cinematic | 1:39 | 0:05 (F11–F12) |
| **Total** | **about 15–20 minutes** | **about 1.5 minutes** |

---

## 10. Audio plan

### 10.1 How cues play

`UQRPrologueCuePlayer` (Track A) owns playback. It needs no SoundClass or SoundMix assets.

- **Per bus** it keeps the live `UAudioComponent`s.
  - `VO` and `PA` cues with `bDuckOthers` dip `Ambience` and `Music` by −8 dB over 0.2 s, and restore them over 0.6 s.
  - `SetBusLowPass(Bus, Hz)` calls `SetLowPassFilterEnabled` / `SetLowPassFilterFrequency` on that bus's components. This gives "inside the cradle" (cutoff 900 Hz) and the adrenaline dip (cutoff 2,500 Hz).
- **Volume** = row `VolumeDb` × the existing `MasterVolume` setting **(exists)**.
- **Duration** = the sound's duration if one is set. Otherwise `FallbackSeconds`, or 0.9 s + 0.06 s per character. Text-only cues therefore pace naturally, and the whole prologue plays before any audio exists.
- **Subtitles:**
  - Text passes through `UQRPronounLibrary::Substitute` with the local player's `FQRPlayerIdentity` **(exists)**.
  - Bracketed text renders in italics as a caption.
  - Speaker colours: ORA pale cyan, Pod 614 amber, Matos khaki, Umeh white, You italic white, others light grey.
- **Pause:** world timers pause with `SetGamePaused`, so cues pause too. Audio components are created with `bIsUISound=false`, so they pause with the world.

### 10.2 Paths and names

| Kind | Path | Name |
|---|---|---|
| Cue VO | `/Game/QuietRift/Audio/Prologue/VO/` | `VO_<CueId>` (e.g. `VO_ORA_ALM_04`) |
| Dialogue VO | same | `VO_<NodeId>_<NN>` (line index from 01, e.g. `VO_RAM_02_03`). `UQRDialogueComponent` looks these up through `VoiceFolder` (§11.4). |
| Player VO | `/Game/QuietRift/Audio/Prologue/VO/Player/` | `VO_PLY_<Cue>_A`, `VO_PLY_<Cue>_B` |
| SFX | `/Game/QuietRift/Audio/Prologue/SFX/` | `SFX_<Name>` |
| Ambience / Music | `…/Amb/`, `…/Music/` | `AMB_<Name>`, `MUS_<Name>` |
| Raw renders | `QuietRiftEnigma/Saved/QRPrologueAudio/` | not committed; regenerated by the scripts |

A drop-in recording with the right name simply replaces the placeholder. The re-import script rewires the cue table by name.

### 10.3 Voice production (placeholders now, actors later)

`Tools/AudioScripts/qr_tts_prologue_vo.py` (Track E) **reads the line text from the same CSV/JSON the game uses**, so the voice never drifts from the subtitles. It renders with **Piper** (offline neural TTS) and processes with **ffmpeg**.

| Speaker | Placeholder voice | Processing chain (ffmpeg `-af`) |
|---|---|---|
| ORA (ship PA) | `en_US-ljspeech-high` | `highpass=f=150,lowpass=f=7000,acompressor=threshold=-20dB:ratio=3:attack=5:release=80,aecho=0.8:0.6:28\|47:0.25\|0.15,loudnorm=I=-18:TP=-2:LRA=7` |
| ORA (cradle speaker, close) | same | `highpass=f=90,lowpass=f=11000,acompressor=threshold=-22dB:ratio=2.5,loudnorm=I=-16:TP=-1.5` |
| ORA (degraded, post-hit) | same | the cradle chain, plus `acrusher=bits=10:mode=log:aa=1:mix=0.35,tremolo=f=7:d=0.15`. The script also cuts 3–5 random 40–120 ms dropouts. |
| **Pod 614** (compressed ORA) | same voice, "a cheap copy" | `aresample=11025,highpass=f=350,lowpass=f=3400,acrusher=bits=8:mix=0.4,aresample=48000,asetrate=48000*0.97,aresample=48000,loudnorm=I=-16:TP=-1.5` |
| Matos (Well PA) | `en_US-libritts_r-medium`, speaker chosen at audition | `highpass=f=200,lowpass=f=6000,aecho=0.7:0.5:60\|90:0.3\|0.2,loudnorm=I=-18` |
| Intercom (pod scene: Umeh, Matos) | as cast | `highpass=f=400,lowpass=f=3200,acompressor=threshold=-24dB:ratio=4,asoftclip=type=tanh,loudnorm=I=-17` |
| Umeh memory echo (`OKA_ECHO_01`) | as cast | `aecho=0.8:0.7:180\|360:0.4\|0.25,lowpass=f=5000,volume=0.7` |
| Room dialogue (everyone else) | libritts_r speakers; Docherty from a Scottish-accented `en_GB-vctk-medium` speaker | `highpass=f=80,acompressor=threshold=-20dB:ratio=2,loudnorm=I=-18` |

- `--audition` renders three lines per candidate speaker id into `Saved/QRPrologueAudio/audition/`, so the user can pick ids. The picks go in a `VOICE_MAP` dict at the top of the script.
- The ORA voice should sound like **one person across four processing chains**. Her identity holds even as the ship dies. That is the point of the pod being "a cheap copy".
- **Direction for real actors (later):**
  - **ORA:** never emotes, never rushes. "Impact imminent" is read at the same tempo as "Galley Three closes at nineteen hundred."
  - **Umeh:** warm only in the pod.
  - **Matos:** never louder than conversational, except `REY_POD_01`.

### 10.4 The player's voice (hyperventilation and "NO")

TTS cannot scream convincingly, so these are **record-it-yourself** slots with two takes (A and B), chosen by the `PlayerVoice` setting.

| Cue | Content | Direction |
|---|---|---|
| `PLY_HYPER` | 12 s loop, fast shallow breaths speeding from about 0.5 to 1.6 Hz | Through the nose at first, then the mouth. Panic, not exertion. Record lying down; it changes the sound. |
| `PLY_NO_01` | "No. No, no, no." | Denial, not volume. Each "no" faster than the last. |
| `PLY_NO_02` | "NO!" | The voice breaks halfway. It is cut off by the impact at 56.2 s, so let it run long. |
| `PLY_GASP` | One sharp inhale (surface wake) | The first breath after being winded |

**Placeholder** until recorded: a synthesized breath (band-passed noise bursts) for `PLY_HYPER` and `PLY_GASP`, and **subtitles only** for the two "no" lines. A bad TTS scream is worse than silence plus text.

### 10.5 Sound effects

**Synthesized** by `Tools/AudioScripts/qr_synth_prologue_sfx.py` (numpy; 48 kHz, 24-bit WAV; Track E):

| Name | Recipe |
|---|---|
| `SFX_GeneralAlarm` | 7 × (0.9 s on, 0.5 s off) + 1 × 3.5 s long, about 13.3 s. Tone: 440 + 880 + 1320 Hz odd-weighted, 6 Hz vibrato ±1 %, soft-clipped. |
| `SFX_Tinnitus` | 6.8 kHz sine + faint 7.1 kHz, −26 dBFS, 0.2 Hz amplitude drift. 12 s loop; the cue fades in over 3 s. |
| `SFX_SubThump` | Exponential sweep 55 → 24 Hz over 1.4 s, decay τ 0.45 s, 20 ms noise transient, tanh soft-clip |
| `SFX_HullGroan` | Brown noise through three resonant band-passes (62, 91, 138 Hz, Q 12), pitch drifting ±8 % over 4 s |
| `SFX_Decompression` | Pink noise; low-pass sweeps 9 kHz → 150 Hz (exponential) over 3.2 s while the level falls 0 → −60 dB over 3.4 s. Sound dying with the air. |
| `SFX_Heartbeat_{60,90,120,140}` | "Lub-dub" pairs of decaying 45 / 60 Hz sines; 8 s loops at each tempo, crossfaded by the beat table |
| `AMB_RingHum` | 48 + 96 Hz hum, 33 Hz bearing rumble amplitude-modulated at 1/21.2 Hz. The loop is **exactly 21.2 s**, so the ship breathes once per rotation. |
| `SFX_Despin` | `AMB_RingHum` pitch-ramped 100 % → 40 % over 6 s with a fade-out |
| `SFX_Servo`, `SFX_SealHiss`, `SFX_IVPump`, `SFX_PyroBang` | Saw 220 → 330 Hz low-passed (1.6 s); noise band-passed 3–8 kHz (1.2 s); three soft ticks; 30 ms noise burst + 80 Hz thump |
| `SFX_TheSong` | The signal "sped up 600×": a 13-pulse repeating pattern on D3, F3, A3, C4, D4 with slow attacks and irregular-but-repeating spacing; 6 s. **Its first four notes are the motif of `MUS_FirstLight`.** |
| `SFX_BreathPlaceholder`, `SFX_GaspPlaceholder` | Band-passed (600–2500 Hz) noise bursts, inhale 0.35 s / exhale 0.3 s |

**From Fab packs** (referenced, never edited). Track E's import script finds them by asset name through the asset registry, so a moved pack still resolves. If one is missing it logs and plays nothing.

| Use | Asset |
|---|---|
| Hit, F12 | `/Game/Free_Sounds_Pack/cue/Explosion_Large_1-1_Cue`, `Rock_Large_Debris_1-3_Cue`, `Rock_Impact_11_Cue`, `Rock_Impact_37_Cue` |
| Shockwave layer, F12 | Vefects `Easy_Shockwaves_VFX` audio cues `SFX_Vefects_Shockwave_*` (2 s variants) |
| Ring clamps | `Shield_Metal_Impact_1-3_Cue` ×3, pitched 0.8 / 0.7 / 0.9 |
| Window overlay chirp, UI | `Sci-Fi_Interface_8-1_Cue`, `Interface_1-1_Cue` |
| Doors, cradle rail | `Door_Open_4-1_Cue`, `Door_Close_4-1_Cue` |
| Pod lid pyro (surface) | `Explosion_Medium_2-1_Cue` + `Whoosh_4-1_Cue` |
| Surface ambience | `Ambient_Wind_Loop_1_Cue`, `Fire_Burning_Loop_2_Cue` |
| Debris knocks | `Hit_Generic_2-1_Cue`, `Hit_Generic_5-1_Cue` |
| Range, axe | The existing weapon fire and reload sounds **(exist)**. `Shield_Metal_Impact_*` on the strike pad. |

### 10.6 Music

Placeholders are synthesized by the same script: detuned saw pads, low-passed, D minor.

| Cue | Where | Shape |
|---|---|---|
| `MUS_Prologue_Ship` | `ShipOpen`, very low, ducked under every line | 90 s loop. Warm, slightly too calm. |
| `MUS_Prologue_Fall` | F04–F10 | Builds from a single held note to full pad by F07 (first blue sky), **cuts dead at F11** |
| `MUS_FirstLight` | Surface sunrise and title drop | The Song's first four notes, resolving D minor → **D major** |

### 10.7 Captions (shown even when subtitles are off, if `Subtitles` is on)

`[general alarm]`, `[impact]`, `[air rushing out]`, `[silence]`, `[ringing]`, `[muffled shouting]`, `[breathing fast]`, `[heartbeat]`, `[debris raining down]`, `[wind]`.

### 10.8 Licences (to `ART_CREDITS.md` at integration)

| Source | Licence | Note |
|---|---|---|
| Piper (TTS engine) | Run locally | Its output is our audio |
| LJSpeech voice data | Public domain | ORA / Pod 614 |
| LibriTTS-R | CC BY 4.0 | Attribution required |
| VCTK | CC BY 4.0 (CSTR, University of Edinburgh) | Attribution required |
| Fab packs | Project's existing Fab licences | |

Track E must **check each Piper model card's licence** before a voice ships. All TTS is placeholder by design.

---

## 11. Technical build plan

### 11.0 Principles

- **All C++, in the game module** (`QuietRiftEnigma`). There are no new modules, and the one-way rule holds: the game module uses `QRCore`, `QRItems`, `QRSurvival` and `QRCombatThreat` APIs that already exist, and nothing in those modules changes.
- **Programmatic UMG** (WidgetTree), as everywhere else.
- **Data in DataTables** imported from files under `Content/QuietRift/Data/Prologue/`, so lines, timings and shots are tuned without recompiling.
- **No Level Sequences.** The cinematic is a C++ timeline that reads keys from a table:
  - It is diffable and CSV-tunable.
  - It needs no Sequencer authoring, and the Sequencer Python API has drifted in 5.7.
  - `AQRPrologueCinematic` keeps an `OverrideSequence` hook for a designer's Level Sequence later (needs the `LevelSequence` + `MovieScene` modules; not in this plan).
- **One new module dependency:** `CinematicCamera`, for `UCineCameraComponent` (Track C edits `QuietRiftEnigma.Build.cs`).
- **No save changes.** No `QRCurrentSaveVersion` bump; MQ_000 resume is re-derived (§8.5).
- **No new items.** Every id used exists: `MED_BANDAGE`, `FOD_FIELD_RATION`, `FOD_MRE`, `EQP_CANTEEN`, `EQP_MULTI_TOOL`, `WPN_SERVICE_PISTOL`, `AMO_PISTOL`, `EQP_HATCHET_T1`. **The recipe and research mirror rule is therefore not triggered.** (`MED_BANDAGE` has a pre-existing gap; see R16.)
- **Include convention:** headers in `Public/Prologue/`, sources flat in `Private/`, included as `#include "Prologue/QRPrologueTypes.h"`. This is the same pattern as `Public/Flora/` **(exists)**.

### 11.1 File ownership

Ownership is disjoint: **no file appears in two tracks.** A track may *include* another track's header only where §11.2 says so.

| Track | Owns (creates) | Edits (existing files) |
|---|---|---|
| **A0, contract** (first commit; then frozen) | `Public/Prologue/QRPrologueTypes.h`, `Public/Prologue/QRPrologueSubsystem.h`, `Public/QRInteractable.h` | — |
| **A, core flow and UI** | `Private/QRPrologueTypes.cpp` (settings helpers), `Private/QRPrologueSubsystem.cpp`, `Public/Prologue/` + `Private/` `QRPrologueGameMode`, `QRPrologueDirector`, `QRPrologueCuePlayer`, `QRSubtitleWidget`, `QRObjectivePromptWidget`, `QRSkipPromptWidget`, `QRPrologueCardWidget` (.h/.cpp each) | `QRMainMenuWidget.h/.cpp`, `QRPauseMenuWidget.h/.cpp`, `QRSettingsWidget.h/.cpp` |
| **B, ship interactables and NPCs** | `QRPrologueNPC`, `QRAssessmentStation`, `QRAssessmentTarget`, `QRStrikePad`, `QRIssueLocker` (.h in `Public/Prologue/`, .cpp in `Private/`) | `QRCharacter.h/.cpp` (interactable hook, input lock), `QRDialogueComponent.h/.cpp` (`VoiceFolder`, auto-advance) |
| **C, pod and cinematic** | `QRCryoPodActor`, `QRPrologueCinematic`, `QRCineDebris`, `QRCineBody`, `QRSpaceBackdrop`, `QRScreenFXComponent` | `QuietRiftEnigma.Build.cs` (add `"CinematicCamera"`) |
| **D, surface start** | `QRSurfaceWakePod`, `QRWakeKitBag`, `QRSignalFlare` | `QRGameMode.h/.cpp` |
| **E, data, map and audio pipeline** | `Content/QuietRift/Data/Prologue/*.csv` and `*.json`; `Tools/EditorScripts/qr_seed_prologue_tables.py`, `qr_build_prologue_ship.py`, `qr_import_prologue_audio.py`; `Tools/AudioScripts/qr_synth_prologue_sfx.py`, `qr_tts_prologue_vo.py` (new folder) | — |
| **F, Blender art** | `Tools/BlenderScripts/qr_build_prologue_ship_exterior.py`, `qr_build_prologue_cryocradle.py`, `qr_bake_prologue_planet.py` | — (the manifest is a build *output* of running Blender, not hand-edited) |
| **Integration** (orchestrator, last) | — | `CLAUDE.md`, `GDD_IMPLEMENTATION_STATUS.md`, `SYSTEM_COHESION_AUDIT.md`, `MANUAL_EDITOR_TASKS.md`, `ART_CREDITS.md`, `QuietRiftEnigma/GAME_OVERVIEW.md`, and `QRCheatManager.h/.cpp` only if the exec fallback in §9.9 is needed |

**Allowed cross-track includes:**
- Everyone may include the three A0 contract headers.
- D includes `QRGameMode.h` (its own edit).
- B and C include `QRCharacter.h` (existing class; B adds members, C only uses existing public members).
- **Nobody includes another track's new class headers.** Cross-track talk goes through `UQRPrologueSubsystem` delegates and services, actor tags, or engine base classes (`AActor`, `USkeletalMeshComponent`).

### 11.2 The contract (Track A0, written first, then frozen)

```cpp
// Source/QuietRiftEnigma/Public/Prologue/QRPrologueTypes.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "QRPrologueTypes.generated.h"

class USoundBase; class UStaticMesh; class USkeletalMesh; class UAnimSequence;

namespace QRPrologue
{
	inline const TCHAR* DT_Cues       = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueCues.DT_PrologueCues");
	inline const TCHAR* DT_Beats      = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueBeats.DT_PrologueBeats");
	inline const TCHAR* DT_Dialogue   = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueDialogue.DT_PrologueDialogue");
	inline const TCHAR* DT_Assessment = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueAssessment.DT_PrologueAssessment");
	inline const TCHAR* DT_Passengers = TEXT("/Game/QuietRift/Data/Prologue/DT_ProloguePassengers.DT_ProloguePassengers");
	inline const TCHAR* DT_Shots      = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueShots.DT_PrologueShots");
	inline const TCHAR* DT_CameraKeys = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueCameraKeys.DT_PrologueCameraKeys");
	inline const TCHAR* DT_Debris     = TEXT("/Game/QuietRift/Data/Prologue/DT_PrologueDebris.DT_PrologueDebris");
	inline const TCHAR* VoiceFolder   = TEXT("/Game/QuietRift/Audio/Prologue/VO");
	inline const TCHAR* ShipMap       = TEXT("L_Prologue_Ship");
	inline const TCHAR* ShipMapPackage= TEXT("/Game/QuietRift/Maps/L_Prologue_Ship");
}

UENUM(BlueprintType) enum class EQRPrologueState : uint8 { None, TitleCard, MedBayWake, ShipOpen, PostAssessment, PodSequence, FallCinematic, Handoff, Done };
UENUM(BlueprintType) enum class EQRPrologueSequence : uint8 { Pod, Fall, SurfaceWake };
UENUM(BlueprintType) enum class EQRPrologueSkip : uint8 { Station, Assessment, Cinematic, Prologue };
UENUM(BlueprintType) enum class EQRStationEvent : uint8 { Entered, Passed, Failed, Hinted, SkipOffered, Skipped, Exited };
UENUM(BlueprintType) enum class EQRAssessmentCheck : uint8 { Baseline, SprintTime, JumpGap, Vault, CrouchDuct, LeanRead, LockerIssue, OpenInventory, EatDrink, FiringLane, StrikePad, OpenCodex, OpenPause, SignOff };
UENUM(BlueprintType) enum class EQRCueBus : uint8 { VO, PA, Intercom, PlayerVO, SFX, Ambience, Music };
UENUM(BlueprintType) enum class EQRShipLightState : uint8 { Normal, Night, Alarm, Dark };
UENUM(BlueprintType) enum class EQRCardStyle : uint8 { ShipLog, GameTitle };
UENUM(BlueprintType) enum class EQRBeatAction : uint8 { PlayCue, StopBus, LowPass, SetLights, Fade, Blink, Blur, Vignette, Chromatic, FovPulse, Shake, Flash, TimeDilation, BackdropSpin, LookAssist, WindowState, WindowOverlay, ClockText, SpawnDebris, Stage, Mark };
UENUM(BlueprintType) enum class EQRCineCameraMode : uint8 { PodPOV, Exterior, Black };
UENUM(BlueprintType) enum class EQRCineInterp : uint8 { Linear, EaseIn, EaseOut, EaseInOut, Cut };
UENUM(BlueprintType) enum class EQRDebrisKind : uint8 { HullPanel, Truss, Cradle, Pod, CargoLander, Tote, Cluster, Body, ShipHalf, Trail };

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRPrologueCueRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRCueBus Bus = EQRCueBus::VO;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Speaker;            // passenger id, ORA, POD, PLAYER, or None (caption)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Subtitle;           // pronoun + {key:X} tokens; [brackets] = caption
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<USoundBase> SoundB;   // player take B
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FallbackSeconds = 0.f;         // 0 = 0.9 + 0.06 per char
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float VolumeDb = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bLoop = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bDuckOthers = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAttachToSource = false;
};

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRPrologueBeatRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRPrologueSequence Sequence = EQRPrologueSequence::Pod;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Time = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRBeatAction Action = EQRBeatAction::Mark;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Target;             // actor tag, if any
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float A = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float B = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float C = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Param;
};

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRAssessmentStationRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Order = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRAssessmentCheck Check = EQRAssessmentCheck::Baseline;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ParamA = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ParamB = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float ParamC = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName IntroCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName IntroCue2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName PassCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName FailCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName HintCue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Prompt;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float HintAfterSeconds = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SkipAfterSeconds = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bStrictOrder = true;
};

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRCineShotRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float StartTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float EndTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRCineCameraMode Mode = EQRCineCameraMode::PodPOV;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName KeyTrack;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FocalLengthMM = 24.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Aperture = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bExteriorOptional = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Stage;              // Space | Descent | Black
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FString Note;
};

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRCineKeyRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Track;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Time = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Location = FVector::ZeroVector;   // cm, relative to the Stage anchor
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float FOV = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRCineInterp Interp = EQRCineInterp::EaseInOut;
};

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRCineDebrisRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Group;              // spawned by a SpawnDebris beat
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpawnTime = 0.f;    // relative to the group trigger
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRDebrisKind Kind = EQRDebrisKind::HullPanel;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<USkeletalMesh> SkelMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<UAnimSequence> Pose;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector Velocity = FVector::ZeroVector;     // cm/s
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector AngularVelocityDeg = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) int32 Count = 1;          // >1 = instanced cluster
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Spread = 0.f;       // cm, cluster radius
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float LifeSeconds = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bGraphic = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Stage;
};

USTRUCT(BlueprintType) struct QUIETRIFTENIGMA_API FQRPassengerRow : public FTableRowBase
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Role;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName SpawnTag;           // PRO_NPC_<Id>
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor Tint = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName StartNodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName RepeatNodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName PostNodeId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) EQRPrologueState AutoTalkOnState = EQRPrologueState::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bHideOnPost = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName CradleId;
};

// Settings in GGameUserSettingsIni, section /Script/QuietRiftEnigma.UserSettings (same as QRSettingsWidget).
struct QUIETRIFTENIGMA_API FQRPrologueSettings
{
	static bool  GetBool(const TCHAR* Key, bool bDefault);
	static float GetFloat(const TCHAR* Key, float Default);
	static int32 GetInt(const TCHAR* Key, int32 Default);
	static void  SetBool(const TCHAR* Key, bool b);
	static void  SetFloat(const TCHAR* Key, float F);
	static void  SetInt(const TCHAR* Key, int32 I);
	// Keys: Subtitles, SubtitleScale, SpeakerNames, ReduceCameraShake, ReduceFlashing,
	//       ReduceGraphicContent, PlayPrologue, PrologueSeen, PlayerVoice, TitleDropShown
};
```

```cpp
// Source/QuietRiftEnigma/Public/Prologue/QRPrologueSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Prologue/QRPrologueTypes.h"
#include "QRPrologueSubsystem.generated.h"

class UQRPrologueCuePlayer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRPrologueStateChanged, EQRPrologueState, OldState, EQRPrologueState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRStationEventSig, FName, StationId, EQRStationEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRPrologueBeatSig, FName, BeatId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRSequenceFinishedSig, EQRPrologueSequence, Sequence);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRSkipRequestedSig, EQRPrologueSkip, What);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FQRInputLockSig, bool, bLocked, bool, bAllowLook);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FQRShipLightsSig, EQRShipLightState, State);

// Exists in every world (cheap). The ship map's director drives it; the surface wake pod uses its services.
UCLASS()
class QUIETRIFTENIGMA_API UQRPrologueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	static UQRPrologueSubsystem* Get(const UObject* WorldContext);

	// State: only AQRPrologueDirector calls SetState.
	EQRPrologueState GetState() const { return State; }
	void SetState(EQRPrologueState NewState);
	bool IsPrologueWorld() const;            // auth GameMode class name == QRPrologueGameMode

	// Reports, from any track to the director (broadcast on the matching delegate).
	void ReportStation(FName StationId, EQRStationEvent Event);
	void ReportBeat(FName BeatId);
	void ReportSequenceFinished(EQRPrologueSequence Sequence);
	void RequestSkip(EQRPrologueSkip What);

	// Services (Track A implements).
	float PlayCue(FName CueId, AActor* Source = nullptr);   // returns the duration in seconds
	void  StopBus(EQRCueBus Bus, float FadeSeconds = 0.25f);
	void  SetBusLowPass(EQRCueBus Bus, float CutoffHz);     // 0 = off
	void  SetShipLights(EQRShipLightState NewLights);       // by PRO_Light_* tags
	void  SetInputLock(bool bLocked, bool bAllowLook);      // broadcast; the character obeys
	void  SetObjective(const FText& Text);                  // empty hides
	void  ShowPrompt(const FText& Text, float Seconds = 0.f);
	void  ClearPrompt();
	void  ShowCard(const FText& Text, float Seconds, EQRCardStyle Style);
	FText ResolveKeyTokens(const FText& In) const;          // {key:Sprint}, {key:Hotbar2}, ...

	UPROPERTY(BlueprintAssignable) FQRPrologueStateChanged OnStateChanged;
	UPROPERTY(BlueprintAssignable) FQRStationEventSig      OnStationEvent;
	UPROPERTY(BlueprintAssignable) FQRPrologueBeatSig      OnBeat;
	UPROPERTY(BlueprintAssignable) FQRSequenceFinishedSig  OnSequenceFinished;
	UPROPERTY(BlueprintAssignable) FQRSkipRequestedSig     OnSkipRequested;
	UPROPERTY(BlueprintAssignable) FQRInputLockSig         OnInputLockChanged;
	UPROPERTY(BlueprintAssignable) FQRShipLightsSig        OnShipLightsChanged;

private:
	EQRPrologueState State = EQRPrologueState::None;
	UPROPERTY() TObjectPtr<UQRPrologueCuePlayer> CuePlayer;   // lazily created by PlayCue
};
```

```cpp
// Source/QuietRiftEnigma/Public/QRInteractable.h
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "QRInteractable.generated.h"

class AQRCharacter;

UINTERFACE(MinimalAPI, Blueprintable)
class UQRInteractable : public UInterface { GENERATED_BODY() };

// Generic interact target. AQRCharacter::DoInteract checks this before its built-in dispatch.
class QUIETRIFTENIGMA_API IQRInteractable
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintNativeEvent, Category = "QR|Interact") bool  CanInteract(AQRCharacter* By) const;
	UFUNCTION(BlueprintNativeEvent, Category = "QR|Interact") FText GetInteractPrompt(AQRCharacter* By) const;
	UFUNCTION(BlueprintNativeEvent, Category = "QR|Interact") void  Interact(AQRCharacter* By);
};
```

**Conventions every track follows:**

| Area | Convention |
|---|---|
| Actor tags (all `FName`) | `PRO_Built` on every builder-spawned actor. `PRO_Light_{Normal,Night,Alarm,Emergency}`. `PRO_Clock`. `PRO_WindowAnchor_{Lounge,BayC}`. `PRO_Window_BayC`. `PRO_Stage_{Space,Descent}`. `PRO_NPC_<PassengerId>`. Station hardware: `PRO_S01_Lamp_{1..3}`, `PRO_S06_Placard_{1..3}`, `PRO_S10_Target_{1..3}`, `PRO_S11_Pad`. |
| Beat ids (`ReportBeat`) | `AQRPrologueNPC` reports `<NodeId>_L<n>` on each `OnLineSpoken` (n from 1) and `<NodeId>_End` on `OnDialogueEnded`. Sequences report their `Mark` rows. |
| Director's beat hooks | `OKA_MB_02_L1`: apply Bleeding, give 2 × `MED_BANDAGE`. `LIN_02_L1`: `PlayCue(SFX_TheSong)`. `OKA_MB_03_End`: go to `ShipOpen`. `PRO_PodEntered`: go to `PodSequence`. |

### 11.3 Track A: core flow and UI

| Class | Responsibilities |
|---|---|
| `AQRPrologueGameMode : AGameModeBase` | **`InitGame`:** parses `Mode` (default Survival), `Next` (default `L_DevTest`), `Jump` (dev). **Classes:** `GameStateClass = AQRGameState`; `InitGameState` sets **`bCreativeMode = false`** (the default is true **(exists)**, and creative means unlimited ammo, which would void the S10 reload check). `DefaultPawnClass` is loaded the way `AQRGameMode` does (`BP_QRCharacter`, falling back to `AQRCharacter`). `HUDClass = AQRHUD`. **`PreLogin`:** rejects remote players. **`StartPlay`:** spawns `AQRPrologueDirector`. **Saves:** never. Holds the §9.9 exec functions. |
| `AQRPrologueDirector : AActor` | Owns the state machine (§9.1) and calls `Subsystem->SetState`. **Ship setup:** title card via `ShowCard(ShipLog)`; vitals init (Hunger 35, Thirst 30); a health floor of 20 each tick (writes `Survival->Health`, which is public); ORA PA scheduler; `PRO_Clock` text per state. **Stations:** tracks the 14 S-rows via `OnStationEvent`; handles skip requests and the beat hooks (§11.2). **Handoff:** writes the settings and calls `OpenLevel`. **State watchers:** in `PostAssessment` the cradle reports the beat `PRO_PodEntered` and the director sets `PodSequence`. The director advances on `OnSequenceFinished`. Allowed transitions are a hard-coded table, so an illegal `SetState` logs and is ignored. |
| `UQRPrologueCuePlayer : UObject` | §10.1. Loads `DT_PrologueCues`; plays 2D, at location, or attached; buses, ducking, low-pass; pronoun substitution; `PlayerVoice` take choice; subtitle and caption push. |
| `UQRSubtitleWidget`, `UQRObjectivePromptWidget`, `UQRSkipPromptWidget`, `UQRPrologueCardWidget` | Programmatic UMG. **Subtitle:** bottom-centre, 2 lines max, 60 % black backing, speaker colour, scale setting. **Objective:** top-left; key prompt bottom-centre. **Skip:** ring fill bound to the Jump action held. **Card:** typewriter `ShipLog` and fade `GameTitle`. All are added at Z-order 50 above the HUD. |
| Menus and settings | §9.5–§9.7 |

Estimate: about 1,700 lines of C++.

### 11.4 Track B: ship interactables and NPCs

- **`QRCharacter` edits:**
  1. In `DoInteract`, **first**:
     ```cpp
     if (Target && Target->Implements<UQRInteractable>()) {
         if (IQRInteractable::Execute_CanInteract(Target, this)) IQRInteractable::Execute_Interact(Target, this);
         return;
     }
     ```
     Mirror it in `ScanForInteractable`'s prompt text with `Execute_GetInteractPrompt`.
  2. Bind `UQRPrologueSubsystem::OnInputLockChanged` in BeginPlay and store `bCinematicLock` / `bCinematicAllowLook`. Every Enhanced Input handler except Look (when allowed) and Pause returns early while locked. Movement also calls `GetController()->SetIgnoreMoveInput`.
- **`QRDialogueComponent` edits:** an optional `FString VoiceFolder`. When a line starts, it tries `LoadObject<USoundBase>(VoiceFolder/VO_<NodeId>_<NN>)`. If found, it plays 2D, and with `bAutoAdvanceWithVoice` it advances 0.3 s after the sound ends. The existing behaviour is unchanged when `VoiceFolder` is empty.
- **`AQRPrologueNPC : AQRNPCActor`:**
  - `PassengerId` reads its `FQRPassengerRow`: mesh, tint (dynamic MI, parameter `Tint`, skipped if absent), scale, dialogue table and nodes.
  - Brain and Reaction are deactivated.
  - It faces the player while talking (yaw interp 6 °/frame).
  - **Invulnerable:** `SetCanBeDamaged(false)`, and `Survival->OnHealthChanged` resets health to max, because weapon damage goes to the Survival component directly **(exists)**.
  - On `OnStateChanged` it swaps `StartNodeId` to the repeat or post node, and hides when `bHideOnPost`.
  - It auto-talks on `AutoTalkOnState`.
  - It reports line and end beats (§11.2).
- **`AQRAssessmentStation : AActor`:**
  - Components: `ZoneBox`, `StartBox`, `FinishBox`, `FailBox`, `CoverBox`, all `UBoxComponent`, VisibleAnywhere and BlueprintReadOnly so the builder can size them.
  - Properties: `StationId`, `TargetTags` (`TArray<FName>`).
  - It runs one `switch (Row.Check)` per §5.3, plays cues through the subsystem, and runs the hint and skip timers.
  - It reports `Entered`, `Passed`, `Failed`, `Hinted`, `SkipOffered` and `Exited`.
  - It reads the existing public character members (`Vault`, `FPView`, `Weapon`, `Survival`, `InventoryGrid`, `CodexWidget`, `PauseMenu`, `Hotbar`, `Inventory`).
- **`AQRIssueLocker : AActor, IQRInteractable`** (also used for the range rack and the axe box):
  - `GrantSpec` (`ITEM:QTY[:slotN][:mlN][:roundsN];…`), e.g. `WPN_SERVICE_PISTOL:1:slot4:rounds4;AMO_PISTOL:12`.
  - `StripStationId`: when that station reports `Exited`, it removes every granted instance.
  - `PromptText`.
- **`AQRAssessmentTarget`:** flips 90° when hit and resets after 2 s. **`AQRStrikePad`:** flash plus metal clang. Both override `TakeDamage` and expose `NotifyHit()` for the station.

Estimate: about 1,500 lines.

### 11.5 Track C: pod and cinematic

> Built on 23 December, partly otherwise than planned here: the director runs every beat, and an ordinary camera is used. What there is: `Audits/2026-12-22/46_the_cradle_and_the_fall.md`.

- **`AQRCryoPodActor : AActor, IQRInteractable`:**
  - Components: `CradleMesh`, `LidMesh`, `EyeCamera` (UCameraComponent).
  - Properties: `CradleId`, `bIsPlayerCradle`.
  - **On `Interact`** (state `PostAssessment` only):
    1. `ReportBeat("PRO_PodEntered")`, so the director sets `PodSequence`. Hides the pawn and turns off its collision.
    2. `SetInputLock(true, true)`, then `SetViewTargetWithBlend(this, 0.4)`.
    3. Runs every `DT_PrologueBeats` row with `Sequence == Pod` on world timers.
  - **Look:** clamps the eye look to ±50° yaw and −30°/+20° pitch around the pod forward, from the controller's rotation delta.
  - **Scene beats:** poses tagged NPCs through generic `USkeletalMeshComponent::PlayAnimation` (Lina: `AS_ReachingForward` from `FreeAnimsMixPack`), and swaps `PRO_Window_BayC` from intact to cracked to gone.
  - **Skip:** listens for `OnSkipRequested(Cinematic)` and jumps to the end.
  - Ends with `ReportSequenceFinished(Pod)`.
- **`AQRPrologueCinematic : AActor`:**
  - Starts on `OnStateChanged(FallCinematic)`.
  - Owns a `PodRig` scene component with a `PodCamera`, plus a `UCineCameraComponent`. It reads `DT_PrologueShots` and `DT_PrologueCameraKeys` (interpolated per `EQRCineInterp`), runs the `Sequence == Fall` beats, and spawns `DT_PrologueDebris` groups.
  - F01–F03 start the `PodRig` at the cradle's eye transform, so there is no visible cut. F04's launch-tube black hides the move to the Space stage.
  - On skip it jumps to F11.
  - It plays F11–F12 itself, then calls `ReportSequenceFinished(Fall)`.
- **`AQRCineDebris`** (kinematic drift; instanced for `Count > 1`) and **`AQRCineBody`** (skeletal mesh plus a frozen pose).
- **`AQRSpaceBackdrop`** (§3.3):
  - **Sky set:** camera-following; `SetSpinRate`; `SetRangeKm`.
  - **Near set:** anchored at the window.
  - **`SetStage(Space | Descent)`:**
    - Descent enables its own `USkyAtmosphereComponent` (planet top at the `PRO_Stage_Descent` anchor; default ground at X +60 km, Z −20 km), `UVolumetricCloudComponent` and `UExponentialHeightFogComponent`.
    - It disables the sky set.
    - The same directional light stays (4,700 lux) and is flagged as the atmosphere sun, so the atmosphere does the dimming to about 2,800 lux at the ground.
- **`UQRScreenFXComponent`:**
  - An unbound `UPostProcessComponent` (priority 100) plus a UMG overlay for blink, flash and fade.
  - Controls: blur (Gaussian DOF), vignette, chromatic aberration (`SceneFringeIntensity`), saturation, FOV pulse.
  - It honours `ReduceCameraShake` and `ReduceFlashing`.
  - It is reached through `UQRScreenFXComponent::Get(World)`, which spawns a holder actor on demand.
- **`Build.cs`:** add `"CinematicCamera"` to `PublicDependencyModuleNames`.

Estimate: about 1,900 lines.

### 11.6 Track D: surface start

- **`QRGameMode` edits:**
  - `InitGame` parses `Start=CrashPod` into `bCrashPodStart` and `Prologue=1` into `bProloguePlayed`.
  - In `BeginFreshWorld`, after `PlacePlayerAtSurfaceStart` **(exists)**, when `bCrashPodStart` is set:
    1. `WorldTimeSeconds = DayLengthRealSeconds * 5/24`.
    2. Compute the crash-pod spot deterministically (§8.1).
    3. Spawn `AQRSurfaceWakePod` and hand it the player.
    4. Set `bSuppressAutosave`. The periodic autosave timer callback returns early while it is set.
  - `GrantPendingStarterKit` skips the canteen when `bCrashPodStart` is set; the pod kit has one.
  - **Load path:** if MQ_000 is active and not completed, spawn the opened-wreck pod (§8.5).
  - **Codex carry-over** (§8.4) when `bProloguePlayed`.
  - The `ActivateMission("MQ_000")` in BeginPlay stays as is **(exists, idempotent)**.
- **`AQRSurfaceWakePod : AActor, IQRInteractable`:**
  - Runs the §8.3 beat list (hard-coded; short enough not to need a table) using subsystem services: `PlayCue`, `SetObjective`, `ShowPrompt`, `SetInputLock`, `ShowCard(GameTitle)`.
  - While the lid is shut the view target is its eye camera and the pawn is hidden. On release, the pawn is placed at the pod's exit point and the view blends back (0.3 s).
  - **Missions:** calls `ActivateMission("MQ_001")` and `CompleteMission("MQ_000")` on `GetAuthGameMode<AQRGameMode>()`.
  - **Daylight:** `GetDayProgress() * 24 >= 6`.
  - **Wake look:** a blur post-process of its own plus `PlayerCameraManager->StartCameraFade`. It does not use Track C's screen FX, to keep the tracks independent.
- **`AQRWakeKitBag`** grants the kit (§8.3).
- **`AQRSignalFlare`:** a rising emissive sphere, point light and smoke-trail ribbon; one at the pod, two answering.
- The cue rows `POD_W_*`, `PLY_GASP`, `OKA_ECHO_01` and `WAKE_TINNITUS` live in `DT_PrologueCues` (Track E).

Estimate: about 800 lines.

### 11.7 Track E: data, map builder, audio pipeline

**Tables** (sources in `QuietRiftEnigma/Content/QuietRift/Data/Prologue/`, assets in `/Game/QuietRift/Data/Prologue/`):

| Table | Row struct | Source format | Columns |
|---|---|---|---|
| `DT_PrologueCues` | `FQRPrologueCueRow` | CSV | `---,Bus,Speaker,Subtitle,Sound,SoundB,FallbackSeconds,VolumeDb,bLoop,bDuckOthers,bAttachToSource` |
| `DT_PrologueBeats` | `FQRPrologueBeatRow` | CSV | `---,Sequence,Time,Action,Target,A,B,C,Param` |
| `DT_PrologueAssessment` | `FQRAssessmentStationRow` | CSV | `---,Order,DisplayName,Check,ParamA,ParamB,ParamC,IntroCue,IntroCue2,PassCue,FailCue,HintCue,Prompt,HintAfterSeconds,SkipAfterSeconds,bStrictOrder` |
| `DT_ProloguePassengers` | `FQRPassengerRow` | CSV | `---,DisplayName,Role,SpawnTag,Mesh,Tint,Scale,StartNodeId,RepeatNodeId,PostNodeId,AutoTalkOnState,bHideOnPost,CradleId` |
| `DT_PrologueShots` | `FQRCineShotRow` | CSV | `---,StartTime,EndTime,Mode,KeyTrack,FocalLengthMM,Aperture,bExteriorOptional,Stage,Note` |
| `DT_PrologueCameraKeys` | `FQRCineKeyRow` | CSV | `---,Track,Time,Location,Rotation,FOV,Interp` |
| `DT_PrologueDebris` | `FQRCineDebrisRow` | CSV | `---,Group,SpawnTime,Kind,Mesh,SkelMesh,Pose,Location,Rotation,Velocity,AngularVelocityDeg,Scale,Count,Spread,LifeSeconds,bGraphic,Stage` |
| `DT_PrologueDialogue` | `FQRDialogueNodeRow` **(exists)** | **JSON** generated from the flat `DT_PrologueDialogue_Authoring.csv` (`NodeId,Line,Speaker,Text,NextNodeId`) | — |

Example rows:

```
---,Bus,Speaker,Subtitle,Sound,SoundB,FallbackSeconds,VolumeDb,bLoop,bDuckOthers,bAttachToSource
ORA_ALM_04,VO,ORA,"Impact imminent. Brace. Brace. Brace.",/Game/QuietRift/Audio/Prologue/VO/VO_ORA_ALM_04.VO_ORA_ALM_04,,4.2,0,False,True,False
PLY_NO_02,PlayerVO,PLAYER,"NO!",/Game/QuietRift/Audio/Prologue/VO/Player/VO_PLY_NO_02_A.VO_PLY_NO_02_A,/Game/QuietRift/Audio/Prologue/VO/Player/VO_PLY_NO_02_B.VO_PLY_NO_02_B,0.8,0,False,False,False
CAP_SILENCE,SFX,None,"[silence]",,,1.5,0,False,False,False

---,Sequence,Time,Action,Target,A,B,C,Param
POD_033a,Pod,33.0,SetLights,,0,0,0,Alarm
POD_033b,Pod,33.0,PlayCue,,0,0,0,SFX_GeneralAlarm
POD_033c,Pod,33.0,PlayCue,,0,0,0,ORA_ALM_01
POD_052,Pod,52.5,TimeDilation,PRO_Impactor,0.35,3.7,0,
POD_056a,Pod,56.2,Flash,,0.12,0,0,
POD_056b,Pod,56.2,WindowState,PRO_Window_BayC,0,0,0,Cracked

---,Track,Time,Location,Rotation,FOV,Interp
K_F05_a,F05_Wide,34.0,"(X=-1800000,Y=-600000,Z=240000)","(Pitch=-8,Yaw=22,Roll=-4)",40,EaseInOut
```

Text cells avoid inner double quotes (§4 writing rules). Text imports as plain strings; namespaced localization keys are a later localization pass.

The dialogue JSON row shape the seed script emits:

```json
[{"Name":"RAM_03","Lines":[{"Speaker":"Bhat","Text":"Old sailors' rule, if you ever stand a watch. A light that drifts across your window is going somewhere else."},{"Speaker":"Bhat","Text":"A light that doesn't move is coming straight at you."}],"NextNodeId":"None","RequiredTags":{"GameplayTags":[]}}]
```

JSON import (`fill_data_table_from_json_string`) is more reliable than CSV for nested `TArray<FQRDialogueLine>`.

**Scripts:**

- **`qr_seed_prologue_tables.py`**, `run()`:
  1. Creates or updates each DataTable asset with its row struct, e.g. `unreal.load_object(None, "/Script/QuietRiftEnigma.QRPrologueCueRow")`.
  2. Folds the authoring CSV into JSON and fills every table.
  3. Re-reads the row counts and prints any mismatch.
  4. Saves. Idempotent.
- **`qr_build_prologue_ship.py`**, `run(rebuild=True)`:
  1. Creates `/Game/QuietRift/Maps/L_Prologue_Ship`.
  2. Sets the World Settings GameMode to `/Script/QuietRiftEnigma.QRPrologueGameMode`, using the `_set_game_mode` pattern from `qr_create_test_maps.py` **(exists)**.
  3. **Measures** each Fab kit piece's bounds before tiling. Never assume 400 cm.
  4. Builds the §3.2 rooms. Places lights with tags, clocks, window anchors, stage anchors, `AQRSpaceBackdrop`, `AQRPrologueCinematic`, 24 × `AQRCryoPodActor` (`cradle_id`, `is_player_cradle` for 614), 11 × `AQRPrologueNPC` (`passenger_id`), 14 × `AQRAssessmentStation` with sized boxes and hardware, lockers and racks with `grant_spec`, and a PlayerStart at the Whitebox chair.
  5. **Lays invisible `BlockingVolume`s** along every floor and wall, because Fab collision cannot be trusted and Fab assets must not be edited.
  6. Adds a PostProcessVolume with bounded auto exposure (EV −2 to 14, as in the rest of the project).
  7. Deletes everything tagged `PRO_Built` first, so it is idempotent.
  8. Python property names drop the `b` prefix (CLAUDE.md drift note).
- **`qr_import_prologue_audio.py`**, `run()`:
  - Imports `Saved/QRPrologueAudio/**/*.wav` into `/Game/QuietRift/Audio/Prologue/...` and sets looping on `AMB_*`, `SFX_Tinnitus` and `SFX_Heartbeat_*`.
  - Resolves Fab cues by asset-registry name.
  - Writes `Sound`/`SoundB` paths into `DT_PrologueCues` by name match.
  - Prints missing cues as text-only.
- **`Tools/AudioScripts/qr_synth_prologue_sfx.py`** (numpy only) and **`qr_tts_prologue_vo.py`** (Piper CLI + ffmpeg; `--audition`; `--only <CueId…>`). Plain Python 3 outside UE. Output goes to `Saved/QRPrologueAudio/`.

Estimate: about 1,600 lines of Python plus data.

### 11.8 Track F: Blender art

Built with the shared `qr_pbr_pipeline.py` toolkit **(exists)**, ambientCG CC0 materials (painted metal, scratched aluminium, rubber, glass) and the existing bake (`T_<Mesh>_{BC,N,ORM}`). Exports go to `Content/Meshes/Prologue/` and are recorded in `QR_PBR_Manifest.json` through the pipeline. Imported with `qr_apply_pbr_manifest.run()` **(exists)**.

| Script | Meshes |
|---|---|
| `qr_build_prologue_cryocradle.py` | `SM_PRO_Cradle` (frame, mattress, harness, side rail); `SM_PRO_CradleLid` (separate, for the lid animation) and `SM_PRO_CradleLid_Cracked`; `SM_PRO_CradleWreck`, `SM_PRO_CradleWreckLid` (surface: scorched ablative shell, release handle with a yellow-black stripe); `SM_PRO_KitBag` (orange, tethered) |
| `qr_build_prologue_ship_exterior.py` | `SM_PRO_MeridianFwd` and `SM_PRO_MeridianAft`: the 480 m ship split at the Waist, low-poly at distance. `SM_PRO_RingA_Face`, `SM_PRO_Waist` (near set). `SM_PRO_HullPanel_01..04`, `SM_PRO_Truss_01..02`, `SM_PRO_CargoLander`, `SM_PRO_SeedTote`, `SM_PRO_SeedPotato`, `SM_PRO_PodExterior` (backshell, chute canister, beacon), `SM_PRO_Canopy` and `SM_PRO_Canopy_Fouled` |
| `qr_bake_prologue_planet.py` | `T_PRO_Moon_BC` (basalt plains, bright meltline edges, biome tints matching the worldgen palette), `T_PRO_Moon_Clouds`, `T_PRO_Jupiter_BC` (cream-tan bands), `T_PRO_Stars` (procedural star field; Saturn and the other planets as bright points, per canon) |

Every code path that references `/Game/Meshes/Prologue/SM_PRO_*` falls back to `/Engine/BasicShapes/*` while the asset is missing, so Tracks B–E never wait on F.

Estimate: about 1,500 lines of Python.

### 11.9 Order, integration and review

1. **A0** lands the three contract headers on their own.
2. **A, B, C, D, E and F** can then run in parallel. Each touches only its own files.
   - Recommended order if run one at a time: A → E → B → C → D → F. A and E make the prologue *playable* as a text-only, greybox ship early.
3. **Integration:** doc updates (§1.3), plus the exec fallback if needed.
4. **Review:** one Fable agent signs off the combined diff. Per the hard rule, **never more than one Fable agent at a time**. If it is split by track, the reviews run one after another, never in parallel.
5. **Static checks before handing to the user:**
   - Brace and paren balance on every new or edited C++ file.
   - `python3 -m py_compile` on every new script.
   - `Tools/qr_check_asset_paths.py` **(exists)** over the new `/Game/` paths.
   - CSV column counts per row.

### 11.10 In-editor acceptance checklist (for the user after `Ctrl+B`)

1. Main menu shows **Play prologue**. New Survival lands in Whitebox after the title card.
2. Umeh's bleed lesson works, and the bandage clears Bleeding.
3. All 14 stations pass and fail as specified. Prompts show *your* bindings (rebind Sprint and check S02).
4. The pistol and axe disappear when leaving their stations. NPCs cannot be hurt.
5. Lounge: the sun sweeps every 21 s; Jupiter passes the cupola; Ring A counter-rotates.
6. Cradle 614: the full 60 s sequence, the stars stop at despin, alarm and red lights, "NO!", the window blows out, silence.
7. The fall plays F01–F12. Hold Space skips to the black-and-explosion ending.
8. Surface: wake in the pod, release, kit, bandage, sunrise about 50 s in, title drop, flares. MQ_001 activates on leaving the pod; MQ_000 completes.
9. Save mid-MQ_000, reload: the opened wreck is there and the objectives resume.
10. Settings toggles behave (subtitles, reduce flashing, reduce graphic content, player voice).

---

## 12. Risks and what needs the editor

### 12.1 Risks

| # | Risk | Mitigation |
|---|---|---|
| R1 | All code is written without compiling (CLAUDE.md limits) | The contract comes first and stays small. Existing patterns are reused (`GetAuthGameMode` guards, programmatic UMG, the `Flora/` include style). Expect a round of `Ctrl+B` fixes; paste the errors. |
| R2 | `CinematicCamera` dependency | One Build.cs line. Track C wraps the CineCamera use so swapping to `UCameraComponent` is a one-line change. |
| R3 | One map with two lighting rigs (space, descent) causes an exposure or Lumen pop | Stage switches happen under plasma glare (F06) and launch-tube black (F04). Exposure bias per stage is set by `Stage` beats. Fallback: a gradient sky-sphere for F07–F10. |
| R4 | SkyAtmosphere seen from 80 km altitude | Supported by the engine (space views). The descent ground patch is small and fogged. |
| R5 | DataTable import of nested arrays | Dialogue uses JSON. Flat tables use CSV. The seed script verifies row counts. |
| R6 | Fab modular pieces: pivots, sizes, missing collision | The builder measures bounds and lays its own blocking volumes. Fab assets are never edited. |
| R7 | `BP_QRCharacter` Blueprint logic may bypass the C++ input lock | The lock sits in the C++ handlers plus `SetIgnoreMoveInput`. Check BP input nodes after the build. |
| R8 | `AQRGameState::bCreativeMode` defaults to **true**, giving unlimited ammo, so the reload check never fires | `AQRPrologueGameMode::InitGameState` sets it false (§11.3) |
| R9 | Motion sickness (rotating window, FOV breath pulses, look-assist) | Slow rotation (21 s per lap). `ReduceCameraShake` kills the pulses and the assist. |
| R10 | Pacing: the Rat Run may feel long | One verb per station, an 8–11 min budget, hints at 45 s, skips at 150 s, Skip assessment, Skip prologue. Playtest and tune the CSV params. |
| R11 | Lina as a 0.72-scale Quinn reads as a small adult | She is mostly seen seated or in her cradle. Replace with a proper child mesh later (one row in `DT_ProloguePassengers`). |
| R12 | Content: falling bodies, a child in danger | Silhouettes only, ≥ 40 m, no gore. `ReduceGraphicContent`. Lina's pod is seen ejecting, so her fate is open. |
| R13 | TTS quality and licences | Placeholders by design; the per-model licence check is in Track E. The screams are recorded, never synthesized. |
| R14 | Exec functions on a GameMode may not be reachable in 5.7 | Fallback to `UQRCheatManager` at integration (§9.9) |
| R15 | Level-load hitch at handoff | It happens during black plus tinnitus, which is designed to sit there. |
| R16 | `MED_BANDAGE` exists only via `qr_seed_drop_items.py`, not in `DT_Items_Master`, and has no recipe. This is a pre-existing mirror-rule gap. | The prologue needs only the definition to resolve (and logs if it does not). Follow-up outside this plan: add its recipe and tech-node rows. |
| R17 | Pause during the pod or fall | World timers pause with the game, and so do cues. Hold-to-skip ignores input while paused. |
| R18 | Packaging | Add `L_Prologue_Ship` to *Project Settings → Packaging → Maps to Cook* (not needed for editor play) |

### 12.2 Editor steps (append to `MANUAL_EDITOR_TASKS.md` at integration)

1. **Build** (`Ctrl+B`) after the code lands; paste any errors.
2. **Seed the tables** in the UE Python console:
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_seed_prologue_tables.py').read())
   run()
   ```
3. **Art (optional; greybox works without it).** Run Blender headless, then import in UE:
   ```
   "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" -b -P D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\BlenderScripts\qr_build_prologue_cryocradle.py
   "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" -b -P D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\BlenderScripts\qr_build_prologue_ship_exterior.py
   "C:\Program Files\Blender Foundation\Blender 5.1\blender.exe" -b -P D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\BlenderScripts\qr_bake_prologue_planet.py
   ```
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_apply_pbr_manifest.py').read())
   run()
   ```
4. **Audio (optional; text-only works without it).** In a Windows terminal. This needs `pip install numpy piper-tts`, ffmpeg on PATH, and a one-time voice-model download into `Saved\QRPrologueAudio\voices\`.
   ```
   cd D:\QuietRiftEnigma\Jim\QuietRiftEnigma
   python Tools\AudioScripts\qr_synth_prologue_sfx.py
   python Tools\AudioScripts\qr_tts_prologue_vo.py --audition
   python Tools\AudioScripts\qr_tts_prologue_vo.py
   ```
   Then in UE:
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_import_prologue_audio.py').read())
   run()
   ```
5. **Build the ship map:**
   ```
   exec(open(r'D:\QuietRiftEnigma\Jim\QuietRiftEnigma\Tools\EditorScripts\qr_build_prologue_ship.py').read())
   run()
   ```
6. **Play:** Main menu → tick **Play prologue** → **New Survival**. Or open `L_Prologue_Ship` and press Play (PIE defaults to Survival).
7. **Record the player's lines** (optional, §10.4): save `VO_PLY_HYPER_A.wav`, `VO_PLY_NO_01_A.wav`, `VO_PLY_NO_02_A.wav`, `VO_PLY_GASP_A.wav` (and `_B` takes) into `Saved\QRPrologueAudio\VO\Player\`, then re-run step 4's UE import.
8. **Look-dev by eye** (Claude cannot see the editor):
   - Descent-stage sky colour and exposure.
   - Long Window glass.
   - Plasma strength.
   - Whether 0.72-scale Lina reads acceptably.
9. **For packaged builds:** add the map to Maps to Cook (R18).

### 12.3 Open decisions for the user (defaults are what gets built if you say nothing)

| # | Question | Default |
|---|---|---|
| D1 | Where is the starter colony relative to the crash pod? | Pod **250 m west** of the colony, which stays where it spawns today. You wake alone, walk out of the smoke at sunrise and see the colony's smoke. Alternative: hold the colony until MQ_002. |
| D2 | The moon's name | Semele (user, 2026-12-23). |
| D3 | Show falling people in the fall cinematic? | Yes: distant silhouettes, with a toggle. |
| D4 | Lina's fate | Pod 613 is seen ejecting. Her beacon becomes a natural MQ_002 lead, and Capitão a keepsake to find. |
| D5 | Player's voice | Record two takes (A/B) yourself. Until then: synthesized breath plus subtitles. |
| D6 | Prologue for New Creative too? | No. Creative stays a sandbox start. |
| D7 | Keep the Sayegh thread (unlisted, vanishes before despin)? | Yes, as an unanswered hook. |

### 12.4 Hooks this sets up (not built here)

- **MQ_002 "Voices in the Debris"** can name its first survivors from `DT_ProloguePassengers`:
  - Matos first (bible: "first potential leader candidate", with Umeh as the alternative).
  - Pod 613 as a beacon lead.
- **Wreck POIs echo rooms the player walked through:**
  - POI_GALLEY_RIB_03 has Hauser's menu board.
  - POI_MEDBAY_WHITEBOX has the decompression chair.
  - POI_START_CRYO_FAN has the cradles.
- **POI_MERIDIAN_HULL_SCAR** is the forward half seen falling in F08.
- **Rib B6 / Blackglass:** Claes's sealed manifest.
- **The Song:** its motif in `MUS_FirstLight` and Forsgren's line set up the signal mystery and the Remnants. "Unless something keeps feeding it" and "Somebody tidied it" both point the same way without saying it.
