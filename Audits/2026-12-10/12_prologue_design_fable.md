# 12 — Prologue design: Fable canon, science and feasibility review

Reviewer: Fable (single reviewer). Read-only pass over `PROLOGUE_DESIGN.md`, 2026-12-10.
Nothing in the design doc, the bibles or the source was changed. This file is the only output.

**Verdict.** The design is buildable and it keeps the user's beats: the walkable ship, the passengers, the fitness test, the red lights and female voice, the hyperventilating "NO", the half-ship falling with people and parts, "Impact with terrestrial body in 3, 2, 1", black, earthy explosion. Its §1.1 bible table is accurate; I re-checked every quoted line.

Seven things must change before implementation starts. Two of them are code facts the plan got wrong (the day clock and the dialogue plumbing). Four are physics the user would catch. One is a canon clash with the first three main quests.

## Sources and citation keys

| Key | Source |
|---|---|
| **ENC Ln** | `JIM_Final_Encyclopedia_GDD_v1_2…_1_1.txt` |
| **MG Ln** | `Quiet_Rift_Enigma_Master_GDD_Dev_Ready_v1_5_VISUAL_WORLD.txt` (v1.3 is a strict subset) |
| **MLB Ln** | `Quiet_Rift_Enigma_Mission_and_Leadership_Bible_v1_4_1.txt` |
| **DD Ln** | `Quiet_Rift_Enigma_Dev_Data_Appendix_v1_5_VISUAL_WORLD.txt` |
| **VB Ln** | `Quiet_Rift_Enigma_Visual_World_and_Ecology_Bible_v1_5.txt` |
| **GO** | `QuietRiftEnigma/GAME_OVERVIEW.md` (team lore, not a bible) |
| **CLAUDE** | `CLAUDE.md` world canon block |
| **SRC file:line** | `QuietRiftEnigma/Source/…` |

All 14 extracts were grepped for: ship, cryo, pod, meteor, crash, Meridian, Voss, Authority, Concordat, Tharsis, signal, drone, probe, survivor, MQ_000–MQ_005, Act 0, tutorial, onboarding, POI_START_CRYO_FAN, CryoPodCluster, SurvivorPod, StartSafeRadiusMeters, Interloper, convoy, Emergence, keepsake, Survival Manual, hands slot. The patch-notes files, QA report, feature map and item parse hold nothing on the opening beyond what the five keyed files say.

Facts worth knowing up front (the design cites ENC L8328 and L8329 for the wake and shear lines; they are L8329 and L8330):

- **"Tharsis", "Voss", "Colonial Authority" and "Concordat" appear in no bible** (0 hits each). They exist only in GO and code comments. "Meridian" appears in the bibles only as `POI_MERIDIAN_HULL_SCAR` (MG L259–260).
- The bibles' own name for the body is the **Jovian Interloper Moon** (ENC L1; MG L9).
- No bible mentions a ship AI or voice, a walkable ship, passengers before the crash, or a fitness test. The design's §1.1 "No" rows are right.

Physics assumptions used below: moon mass 1 M⊕ and radius 6,371 km (CLAUDE: "Earth-mass"), μ = 398,600 km³/s², Jupiter distance 1.88 million km, hyperbolic excess speed 2.2 km/s, planned periapsis about 330 km altitude.

---

## Tier 1 — contradicts canon or science, or will not build

### T1-1. The surface clock is wrong: `WorldTime = DayLength × 5/24` wakes the player at noon

Design §8.2 says the sky manager puts sunrise at 06:00 and marks it "(exists: −90° midnight, 0° sunrise, +90° noon)". The code does not work that way.

- `SunPitch = -cos((DayProgress - 0.25) * 2π) * 90` (SRC `Private/QRSkyManager.cpp:213`). The comment above it states the phase: **progress 0 = dawn, 0.25 = noon, 0.5 = sunset, 0.75 = midnight**. Pitch −90 is the sun overhead, not midnight.
- The game mode agrees: `bIsNight = DayProgress > 0.5` (SRC `Private/QRGameMode.cpp:988`).
- So `DayProgress = 5/24 = 0.208` gives a pitch of −87°. The player would pull the cord under a near-overhead sun. The "about 50 s to sunrise" beat, the dawn landing in §2.9 and objective 5 all fail.
- `GetDayProgress() * 24 >= 6` (§11.6 "Daylight") is also wrong for the same reason.

What the code needs instead:

1. Pre-dawn is `DayProgress` just under 1.0. For sunrise T seconds after fade-in, `WorldTimeSeconds = DayLengthRealSeconds − T`.
2. Sun elevation in this code is `90° × sin(2π × progress)`, not 15° per hour. T = 50 s puts the sun 23° below the horizon at fade-in. T = 32 s gives 15°.
3. Starting at `DayLength − T` means the day counter rolls from 1 to 2 at the first sunrise, which also fires `ConsumeDailyRations(1)` and `OnDayStarted(2)` (SRC `QRGameMode.cpp:992–1001`). Track D must decide this explicitly. Options: guard the first rollover when `bCrashPodStart` is set, or audit every `WorldTimeSeconds` consumer and start at a negative time so the crash is "Day 0" and sunrise starts Day 1. The second fits the bible's "Phase 0: Impact Hour" (MG L120) and "Act 0 - Impact" (MLB L20), but negative time is a real risk for `Fmod` and the save.
4. Test daylight with the sun actor's pitch (or `DayProgress < 0.5` after the wrap), not with an hour number.
5. **Sunrise is not "east".** The light's yaw is `30 + DayProgress × 360` (SRC `QRSkyManager.cpp:217`), and the disk renders opposite the light, so at dawn the sun stands at yaw 210°. Place the daylight marker along the real sun bearing read from the `SunLight` actor.
6. **Jupiter does not move.** The sky manager treats the moon as tidally locked and keeps Jupiter fixed (SRC `Public/QRSkyManager.h:94`, `QRSkyManager.cpp:272`). "Low in the west" (§2.9) and "low over the dawn line" (F07) contradict each other and may contradict the map. Read the bearing from the `QR_Jupiter` actor.
7. "The sun's limb clears the ridge at the canon 2,800 lux" (§8.3) is not what happens. Intensity is `lerp(Night 3 lux, Day 2,800 lux, height²)`, so the sun at the horizon is about 3 lux. First light in this game is a colour change and a disk, then a climb. Write the beat to that.
8. A sun 15° down is **astronomical** twilight, not nautical (nautical is 6–12°). The sky is black, not deep blue. See push P9: the scene should be lit by Jovianlight.

### T1-2. Dialogue plumbing: auto-start shows nothing, and one F press can soft-lock the med bay

- The dialogue widget is created in exactly one place: `AQRCharacter::TryInteract`, when the player presses F on the focused actor (SRC `Private/QRCharacter.cpp:879–897`). `DialogueWidgetOpen` is private (SRC `Public/QRCharacter.h:569`). The design's "auto-starts on `MedBayWake`", "auto when Bleeding clears" and `AutoTalkOnState` would call `StartConversation` with no widget. Lines would broadcast to nobody and the conversation would sit on line 1 forever.
- Pressing F while a dialogue is open removes the widget (SRC `QRCharacter.cpp:817–834`). The widget's destructor only unbinds (SRC `Private/QRDialogueWidget.cpp:121–129`). Nobody calls `Cancel()`. The component stays `IsTalking()`, so `StartConversation` returns false for that NPC for the rest of the session, and `OnDialogueEnded` never fires.
- The design hangs state on those end events: "`OKA_MB_03_End`: go to `ShipOpen`" (§11.2) and "`MedBayWake` exits when Bleeding treated and `OKA_MB_03` finished" (§9.1). One early F press and the prologue cannot advance.

Fixes, all inside Track B's files:

1. Add a public `AQRCharacter::BeginDialogueWith(AActor* Speaker)` that mounts the widget and starts the conversation. `AQRPrologueNPC` calls it for auto-talk.
2. In the F-close branch of `TryInteract`, call `Cancel()` on the bound component before removing the widget. This is a live bug today for every NPC.
3. The director must never wait on an `_End` beat alone. Exit `MedBayWake` on "Bleeding cleared", with the line as decoration.

### T1-3. The approach timetable does not fit an Earth-mass moon

§2.1 and the title card put the ship 71,400 km out at 17:52 with orbit insertion at 00:41, which is 6 h 49 min later. Falling toward one Earth mass, that distance is covered in under 4 hours.

| Quantity | Design | Computed (assumptions above) |
|---|---|---|
| Time from 71,400 km to periapsis | 6 h 49 min | **3 h 57 min** |
| Range that is 6 h 49 min from periapsis | 71,400 km | **about 108,000 km** |
| Moon's width from there | 10.2° | **6.7°** |
| Range at 46 min before periapsis | 18,000 km | **about 20,000 km** (18,000 km is 39 min out) |
| Moon's width at impact | 39° | **37°** at 20,000 km; 41.5° at 18,000 km |
| Ship speed at impact | about 7 km/s | 6.7–7.0 km/s (correct) |
| Entry speed | about 11 km/s | 11.3 km/s (correct) |

Change: title card `RANGE: 108,000 KM`, Raman's "seventy thousand kilometres", `ORA_PA_02` "sixty-eight thousand", the `RangeKm` curve in §3.3, and either the impact range or "45 minutes". Angular size is `2·asin(R/r)`, not `2·atan`.

### T1-4. In burn attitude the forward window cannot see the moon or the rock

- The capture burn slows the ship, so thrust points against the velocity. Thrust pushes toward the bow, so in burn attitude **the bow points backward along the flight path**.
- The cradles face forward so thrust presses people into them (§2.5, correct). That means the Long Window looks back the way the ship came.
- Forty minutes before periapsis the moon is roughly ahead, and so is anything on a closing course. Through a bow window in burn attitude the player would see neither.

The fix is one explicit attitude plan, and a real mission supplies it. Cassini crossed Saturn's ring plane just before its insertion burn with its high-gain dish pointed forward as a debris shield, then turned to burn attitude.

- The *Meridian* flies **bow-on, Tallfall mast and forward bumper leading**, until it has crossed the charted debris. Turnover to burn attitude is scheduled about 20 minutes before the burn.
- The moon and the rock are then both legitimately in the Long Window, and Raman has a line worth more than exposition: "We fly bow-first until we're through the dust. Then we turn our back on her and brake."
- The rock must come in **obliquely**, not head-on. A head-on rock hits the bow. A rock crossing at an angle (see T2-1: about 50°) passes through the open wheel of Ring A and takes the Waist, which is also what "shears" means (ENC L8330).
- The rings are already despun at impact, so the constant-bearing cue is valid in the cradle's frame. Keep that ordering.

### T1-5. A 2.5 m rock is invisible to the eye until the last four seconds

§2.6 and the pod table have "one point of light that does not move" from 25 s out, "brighter than any star" at T−18.

Sunlight at 5.2 AU on a 2.5 m stony body (albedo 0.15):

| Time to impact | Range | Apparent magnitude |
|---|---|---|
| 25 s | 352 km | +6.1 (naked-eye limit, in perfect dark) |
| 18 s | 254 km | +5.4 |
| 4 s | 56 km | +2.2 (an ordinary star) |
| 1 s | 14 km | −0.9 |
| 0.25 s | 3.5 km | −3.9 (and only now wider than the eye can resolve) |

A sedated passenger looking through two panes of glass sees nothing for 21 seconds. The "10 magnitudes" arithmetic in §2.6 is right; the starting point is too faint.

The fix keeps the constant-bearing payoff and is scarier:

- At T−25 the window's collision overlay snaps its red bracket onto **empty black**. The bracket does not drift across the glass while every meteor streak does. Raman's rule pays off on the bracket.
- A faint point appears inside the bracket at about T−5 and brightens fast. The adrenaline slow-down at T−3.7 then covers exactly the interval in which the rock is really visible.
- Alternative if a visible light is wanted earlier: the ship's ranging laser lighting the target. Say so in ORA's overlay text (`LIDAR LOCK`).

### T1-6. The starter colony 250 m away at dawn contradicts the first three main quests

§8.1 and decision D1 keep "the colony (starter village and infrastructure) … unchanged", visible with "its smoke and people" at first light.

- What that colony is in code: eight named colonists with jobs (Asha, Bram, Cyra, Dev, Enna, Frey, Goran, Hale), a depot, farm plots, a weapon rack, a workbench and a German Shepherd, all spawned by `BeginFreshWorld` → `SpawnStarterVillageAtStart` (SRC `QRGameMode.cpp:286–292`, `1700–1766`).
- In the prologue's fiction everyone hit the ground in the same minute. A working farm cannot exist yet.
- The bibles say the same thing mechanically. MQ_001: "Find or construct a windbreak, place first camp marker… The reward is the player's own established camp, not an NPC gift" (DD L6793; MLB L24–27). MQ_002: "Locate the first survivor signal, recover 1-3 survivors, and escort them to camp… Population unlock" (DD L6794; MLB L29–33). MG L79: "starter crash field with partial gear, local wreckage, and limited visibility."
- GO agrees on scale: "three survivors found their pods near yours", which is `GetStartingNPCCount()` = 3 solo (SRC `QRGameMode.cpp:1010–1014`).

This needs the user's call, but the default should not be "unchanged". Two honest options:

1. **Smallest change.** When `bCrashPodStart` is set, the same eight people spawn as *survivors at landed pods* scattered inside the start radius, and the depot, plots and rack are held back until the camp marker of MQ_001. The two answering flares come from pods, not from "the colony".
2. **Bible-faithful.** Spawn three survivors at pods (the solo count), make the rest MQ_002 recoveries over the first days, and let the dev village remain only in Creative and in PIE without `Start=CrashPod`.

Either way the surface people should be people the player met on the ship (T2-9).

### T1-7. Haddad's orbit line contradicts the bible and real moons

`HAD_01`: "Eccentricity zero. Inclination zero. A perfect circle in Jupiter's plane. Nothing in nature is that tidy."

- The bible says the opposite about this moon: "orbital behavior that implies more than one repeating pattern" (MG L75) and "Multiphasic Orbit / Emergence Window… an orbital model with more than one repeating pattern (multi-period behavior)" (ENC L8323–8327).
- It is also bad astronomy. Tides circularise regular moons. Callisto's eccentricity is 0.007 and its inclination 0.2°. A near-perfect circle in the planet's plane is the most natural orbit there is.

Replacement that uses the bible and is true: the strange thing is an orbit that will not reduce to one period, plus a mass that leaves no fingerprints. Suggested: "Its orbit has two periods. Nothing has two periods. And it weighs as much as Earth, and Io, Europa and Ganymede are still keeping perfect time. Something that heavy should have shaken them. It hasn't." (See P12 for why this second half matters to the canon.)

---

## Tier 2 — weak or missing

### T2-1. The debris stream's speed needs a definition

"The ship falls in at about 7 km/s, the stream moves the other way, closing about 14 km/s" (§2.6).

- Debris in orbit around the moon cannot exceed escape speed, 6.3–6.7 km/s at that range. Head-on against a 7 km/s ship that tops out near 13.6 km/s, so 14.1 km/s is not reachable with moon-bound debris.
- Raman's "swept clean in a few thousand years" describes a stream orbiting **Jupiter** backwards. Say so. Such a stream meets the moon at about 16.4 km/s and passes the 20,000 km mark at about 17.7 km/s. Against the ship that gives anything from 11 to 25 km/s depending on angle.
- 14.1 km/s corresponds to the two paths crossing at about 50°. That is the oblique geometry T1-4 needs, so the energy table can stay as written.
- This is good for the mystery. Jupiter's real retrograde moons orbit more than 20 million km out. A retrograde stream at Callisto's distance has no natural source, which is Raman's "unless something keeps feeding it".

### T2-2. Break-up dynamics

- "Mostly radial… 50 m/s drops periapsis by hundreds of kilometres" (§2.7). A radial 50 m/s kick at 20,000 km lowers periapsis by about 30 km. A kick against the direction of travel lowers it by about 170 km. Say "retrograde", and state the planned periapsis (about 330 km) so 170 km lands the forward half inside the atmosphere.
- The rock cannot supply the kick. Its whole momentum is 3.5 × 10⁸ kg·m/s, and a rock that punches through a truss carries most of that out the far side. Give the 50 m/s to the ruptured tank and say so in one ORA line ("Forward tank venting").
- "Flying past is death in deep space" is not right. Without the burn the aft half stays in orbit around Jupiter. ORA's reason should be the true one: no propellant feed, no capture, no second approach for months, 280 people on emergency power. "Capture is not achievable" is more exact than "Orbit is not survivable".
- Two halves on different paths landing 20 km apart (GO) needs a cause. Give ORA one: it commits the aft half to **the forward section's entry corridor** so the survivors come down together.

### T2-3. The aft half's fate is never shown, and the POI biomes are unaddressed

- In F04 the aft half "recedes above, engine burning" and then leaves the story. But Galley Rib Three, Whitebox, Bore Eight and Nadir are all aft-half rooms in §2.2, and all are surface wrecks in the bible (MG L251–307). MG L79: "The vessel fractures into multiple descending sections."
- The bible puts those wrecks in different biomes: Galley in MeltlineEdges, Whitebox at the WetBasins edge, Tallfall in WindPlains / GlassDunes, Nadir in ThermalCracks, Blackglass in GlassDunes / BasaltShelf, Bore Eight on RazorstoneRidge. That is a break-up footprint, not two intact halves.
- Add one shot or one line: in F08 a second streak, the aft half, breaking up behind the first. "Aft section: structural failure" from the pod voice would do it.
- §2.2 maps Meridian Hull Scar to the forward half "about 20 km away". The bible makes the Hull Scar a BasaltShelf T0–T1 site and "first major identity landmark" (MG L259–266). Keep it within early reach.

### T2-4. Descent numbers

- **Parachutes.** Descent rate goes as 1/√area. One of three canopies fouled gives 7 × √(3/2) = **8.6 m/s**. 11 m/s needs two of three fouled (12.1 m/s). Change the count or the number, and `POD_06`.
- **Entry load.** 4–6 g is a lifting, guided entry. An unguided pod on a ballistic path from 11.3 km/s pulls more. Soyuz ballistic returns from only 7.8 km/s reach 8–9 g; the Soyuz 18a crew survived about 21 g. Use **8–10 g, eyeballs-in**, which a reclined couch tolerates, and let the tunnel vision in F06 come from that.
- **Time compression.** From 20,000 km to the atmosphere is about 35 minutes. The cinematic does it in 18 seconds with no cut. That breaks §2's own rule that drama lives in perception, not physics. The lid HUD clock is already a device: jump it (`23:56` → `00:31`) across the F04 launch-tube black, with a line from the pod ("Coast phase complete").
- **Despin.** Hollis says four minutes; the pod table does it in 6 s with "Despin complete" 3.5 s after it starts. Put a sedation blink in the middle of the despin so the perceived cut carries the four minutes.

### T2-5. Torpor claims

- A human heart fibrillates below about 28 °C. A 9 °C core is ground-squirrel territory. Either raise the number or give Okafor half a line on what makes it possible ("the cardioplegic line is what keeps your heart from quitting at nine degrees"). The 3 % metabolic figure is fine for deep hibernators.
- Flumazenil takes one to two minutes to work, not two seconds. It is also known to cause agitation and panic on reversal, which is free justification for the hyperventilation. Move "Sedation reversal administered" to the first lidar track, and let the clear-up take the whole alarm section.

### T2-6. Timeline loose ends

- The dates check: 14 Nov 2049 + 2,637 days is 2 Feb 2057.
- "Voss leaves in 2044 on a faster, smaller ship, arrives 2051" is seven years, the same as the *Meridian*. Drop "faster" or shorten his transit.
- GO's "By the time your colony ship launched, he had been there for years" becomes false under this timeline (he arrives two years after the launch). §1.2 item 7 rewrites it; add GO's "four hours out from orbital insertion" and "The alarm has been going for forty seconds" to the §1.3 change list too.
- Do not tie the launch date to a named Venus–Earth–Earth window unless someone checks one exists in November 2049. "Gravity assists, the long way round, like Galileo" is safe.

### T2-7. The contract in §11.2 has holes between tracks

File ownership itself is disjoint; I found no file claimed twice. The gaps are in what tracks need from each other at run time.

1. **Builder-facing properties are not frozen.** Track E's `qr_build_prologue_ship.py` sets properties on Track B and C actors (`CradleId`, `bIsPlayerCradle`, `PassengerId`, `StationId`, `TargetTags`, `GrantSpec`, `StripStationId`, `PromptText`, the five station boxes). Those names live only in prose. Add a table to A0: class path, property, type, `EditAnywhere`. Without it E and B/C will diverge in parallel.
2. **Station pass state has no query.** Strict order, `QRPro_PassAll`, "Skip assessment" and "Skip this station" all need a station to learn it is unlocked, passed or skipped. Add `IsStationPassed(FName)` and `MarkStation(FName, EQRStationEvent)` to the subsystem, and say that stations listen for `Skipped` on their own id.
3. **Who detects hold-to-skip?** Track B's lock makes every handler but Look and Pause return early, so the Jump action is dead during the pod and fall. The skip widget (Track A) must poll the keys mapped to `JumpAction` itself and call `RequestSkip(Cinematic)`. State that.
4. **"Skip prologue" from the ship.** §9.3 promises "Fade, F11–F12, then Handoff" from any state. Only Track C's cinematic plays F11–F12 and it starts on `FallCinematic`. Say that it also answers `RequestSkip(Prologue)` from any state, and give the director a timeout so a greybox map without the cinematic actor still hands off.
5. **S13 cannot see the pause.** `OnPausePressed` pauses the game; a normal actor does not tick while paused, and by the time it ticks again the menu is closed. The station must set `SetTickableWhenPaused(true)` or the check must be "the game was paused while this station was current".
6. **`{key:Move}`** is a 2D axis. `QueryKeysMappedToAction` returns four keys; special-case it to "W A S D".
7. **Dialogue voice bypasses the cue player.** `VoiceFolder` audio (Track B) plays outside Track A's buses, so it is not ducked, not low-passed and ignores `MasterVolume`. Either route it through `PlayCue` or accept and document it.
8. **Prompt text** is produced in `UpdateInteractPrompt` (SRC `QRCharacter.cpp:1529`), not `ScanForInteractable` as §11.4 says.
9. **Autosave suppression** only stops the timer. `EndPlay`, `Logout` and the pause-menu Save still write (SRC `QRGameMode.cpp:341–372`). §8.5 copes with a mid-MQ_000 save, but only if the hidden pawn is parked at the pod's exit point from the first frame. Say so, and grey out Save while the lid is shut.

### T2-8. Bible tutorial coverage on the surface

MQ_000 keeps bleeding, kit and daylight. Three bible items fall through:

- **Hands slot / drop.** POI_START_CRYO_FAN is the "tutorial for hands slot, hunger/thirst, first depot" (MG L258), and the vertical slice lists "hands slot" by name (MG L996). `G` (drop / place) is the one bound control the Rat Run never teaches (see T2-10).
- **Thirst.** "Immediate cold/thirst/health tutorial" (MG L121) and "Delay increases hypothermia/dehydration" (DD L6792). §9.4 starts Thirst at the default 80. Start it low so the canteen is used in the first minute. Cold stays out: CLAUDE priority 14 records temperature as deferred by the user.
- **The kit's contents.** The cryo fan's recoveries are "Survival Manual, torn blanket, sealed water, MREs, weak hand tool" (MG L257). The Survival Manual (Ripped Edition) is a Reference Component found in "Crash seat packs" (ENC L4261–4264) and it exists in data (`REF_SURVIVAL_MANUAL`, `DT_Items_Master.csv` row 193; it gates the Camp research node). The cord kit *is* a crash seat pack. Put the manual in it, or leave it visibly at the pod.

Wording: the bible's object is the **emergency cord** ("pulls the emergency cord, lid blows", ENC L8331; "emergency cord kit", MLB L22). Objective 1 should read "Pull the emergency cord".

### T2-9. The cast does not connect to the people the player actually finds

- The ship introduces eleven named people. The surface gives the player eight different named people and a dog. Nobody from the ship is on the ground at start, and nobody on the ground was on the ship.
- Put Asha, Bram, Cyra, Dev, Enna, Frey, Goran and Hale on the ship as Group C: named cradles in Bay C, two lines each, or just faces and name plates. The bay has 24 cradles and only six are assigned. Then "Voices in the Debris" is about voices the player has heard.
- The colony dog (`AQRWildlife_ColonyDog`, a skinned German Shepherd) belongs in the Well with Reyes as the Colonial Security dog. It costs one placed actor and pays off the moment the player sees it alive on the surface.

### T2-10. Does every control get taught?

Checked against the input map (`SYSTEM_COHESION_AUDIT.md` §D).

| Control | Taught? |
|---|---|
| Move, look, sprint, jump, vault, crouch, lean | Yes (S01–S06) |
| Interact, inventory, hotbar keys, use held, ADS, fire, reload, melee, codex, pause | Yes (S07–S13, Whitebox) |
| **G — drop / place** | **No** |
| **Scroll wheel — hotbar next / previous** | **No** |
| F on a ground item (pick up) | No; S07 is a locker interact |
| F to leave a conversation | No, and today it breaks the NPC (T1-2) |

Cheap fixes: S11 ends with "put the axe back" using `G` at the box instead of an automatic strip, and S07's ration sits on the bench as a world item to pick up. Add the scroll wheel to the S09 prompt.

### T2-11. Writing

The dialogue is competent and specific. Three habits weaken it.

1. **Everybody foreshadows.** Okafor ("You won't always have a doctor standing over you"), Reyes ("Nothing will go wrong tonight. But if it does…"), Hauser ("last supper", "See you on the ground"), Hollis ("If you hear a bang tonight… Probably"), Raman (checked "eleven times"), Sato ("on the ground tomorrow, where it counts"), ORA ("I'll wake you in orbit"), Reyes again ("Out there it's the only memory you can trust"). Eight winks in fifteen minutes tells the player the writer knows. Keep the two that are planted mechanics, Raman's rule and Hollis's clamps, plus ORA's one line. Let the rest want ordinary things: dinner, sleep, a promotion, to win the argument.
2. **Lecture chains.** `HOL_01` is three lines of figures. `RAM_01` → `RAM_03` is six lines covering counter-rotation, the moon's history, the stream, its lifetime and the sailors' rule, with no break and nothing asked of the player. `HAD_01` and `SAT_02` are the same shape. Lindqvist works because he *does* something (plays the Song). Give each of the others one action or one want: Raman hands the player her tablet to hold the bracket on a streak; Hollis has the player hold a torch; Sato bets a ration bar on the duct.
3. **One voice.** The dry one-word sting is used by Okafor ("Much."), Hollis ("Probably.", "Mostly."), Hauser ("Well. … Well."), Reyes ("I saw that.") and Lindqvist ("It's a headset."). It is Reyes's by right. Take it away from the others. Hauser can be long-winded, Raman can talk in half-sentences when nervous, Okafor can be exact.

Smaller: Okafor says "Nothing heavier than a fork tonight" one minute before the player sprints, vaults and swings an axe. Either she is overruled on screen ("Reyes disagrees. Reyes always disagrees.") or the line goes.

### T2-12. The user's own image is slightly re-ordered

The request: "as you start closing your eyes you see a meteor coming closer to the ship as the lights turn red". The design closes the eyes at 22 s, cuts to black, skips three hours, re-opens them, and then shows the meteor.

- The skip exists to satisfy "Cryo wake is triggered by cascading alarms" (ENC L8329) and it works. But it costs the user's continuous image and it raises a question the design does not answer: why sedate people at 20:52 for a burn at 00:41?
- An option closer to the request: cradles at 23:20, despin at 23:30, sedation at 23:50 for the burn. The eyes are closing, for the first and only time, when the bracket appears. One blink instead of two, a shorter sequence, and the schedule makes medical sense. The bible line still holds because the alarm is what drags the player back.
- Put both versions to the user as a decision alongside D1–D7.

---

## Tier 3 — polish

1. **"UCAV"** is a real acronym in common use: unmanned combat aerial vehicle. It comes from GO, so it is the user's call, but a reader who knows aviation will stumble. "UCA *Meridian's Threshold*" or the name alone avoids it.
2. **"Tharsis IV".** Tharsis is the volcanic plateau on Mars, and Roman numeral IV at Jupiter is already Callisto (Jupiter IV). Under real naming rules a moon found in 2040 would be **S/2040 J 1** until named. Suggested use: ORA and the title card say "S/2040 J 1"; the crew say "Tharsis" as a nickname the ship carried over from its Mars days ("built for Mars" already explains it); the bibles' own word, "the Interloper" (ENC L1), is available for the scientists. This sharpens D2 rather than answering it.
3. **Counter-rotation line.** "So the ship doesn't twist itself apart every time we turn" should be "so she isn't one big gyroscope. Two wheels, opposite ways, and she turns like there's nothing spinning at all."
4. **Why despin for the burn (§2.5).** Axial thrust loads a ring's bearings axially, not "sideways". The better reasons: under thrust the floor's "down" tilts by atan(a/g), and the cradles only take the load eyeballs-in when the ring is still.
5. **The sun** from 5.2 AU is 6 arcminutes across, a fifth of its width from Earth. It reads as a blinding point with razor-edged shadows, not "a disk". 4,700 lux in space is right (4,700–4,900 depending on the constant used).
6. **Meteors seen from 14,000 km** are sparks and short scratches a fraction of a degree long, not long streaks. Only bolides are visible at all, which suits a stream that carries 2.5 m rocks.
7. **Overlay countdown versus slow motion.** From 52.5 s the picture runs at 0.35×, so 3.7 screen-seconds cover 1.3 real seconds. The `T-` number on the bracket has to be driven by the sequence, or it will reach zero early.
8. **Seed potatoes do not keep seven years.** Tomás would carry true potato seed or microtubers in culture, "kept as cold as we were". The frosted tubers spilling past the window in F02 still work.
9. **"Crash axe" is `EQP_HATCHET_T1`**, which the HUD will label "Hatchet (T1)". Accept it or have Reyes call it a hatchet.
10. **Fab mesh names.** Eleven ModularSciFiStation names in §3.2 are not asset names as written; the pack prefixes them `SM_` and sizes them (`SM_scaffold_400x200_01`, `SM_hydraulic_pillar_400_01`). The builder resolves by registry so this is only a note to Track E: resolve by substring and log misses. All Free_Sounds_Pack, DeepWaterStation, Vefects, FogArea, DeadBodies and FreeAnimsMixPack names I spot-checked exist.
11. **Map path.** Every project map lives in `/Game/Maps` (`MAP_ROOT` in `qr_create_test_maps.py:33`; `DefaultGame.ini:19`). The contract uses `/Game/QuietRift/Maps/L_Prologue_Ship`. It will work, but follow the convention.
12. **"Sergeant First Class"** is a US Army rank. Fine if Colonial Security borrowed its structure; one word in her codex entry covers it.
13. **`MED_BANDAGE`** is already flagged in R16. Agreed, and it should be fixed before the prologue leans on it twice.

Things I checked and found correct, so nobody re-derives them: the spin table in §2.3 (2.83 rpm, 21.2 s, 33.1 m/s, 0.88 m sagitta, 0.19 m Coriolis drift, zero drift fore-and-aft, 1.39 g and 0.67 g sprinting); the impactor energy (2.5 TJ, 0.6 kt, 24× TNT by mass); 352 km at 25 s; Jupiter at 4.25°; entry at 11.3 km/s; the maritime general alarm and "brace, brace, brace"; structure-borne sound and the dying decompression roar; Jupiter being full and opposite the rising sun at a dawn landing, with the night side facing Jupiter. Code APIs the plan marks "(exists)" that I confirmed: `Vault->OnVaultStarted` and the 35–140 cm window, `FPView->IsADS()` and `GetCurrentLean()`, `OnWeaponFired(Target, Damage)` and `OnWeaponReloaded`, `AddInjury` / `HasInjury`, `EQRInjurySeverity::Minor`, the `BANDAGE` medicine path, public `InventoryGrid` / `CodexWidget` / `PauseMenu` / `Hotbar` / `Survival`, `HotbarSlotActions`, the menu's `GameplayLevelName` and armed-button confirm, the settings ini section, `bCreativeMode` defaulting to true, `UQRCodexSubsystem` as a world subsystem, walk 350 and sprint 600 cm/s, `Tools/qr_check_asset_paths.py`, and all eight item ids except `MED_BANDAGE`.

---

## Pushes — ideas the author missed, including bible details worth using

**P1. The stream is already in the bible's sky.** VB L13: "Upper atmosphere haze, thin aurora curtains, distant particulate bands, and occasional silent meteor streaks keep the sky alive." The "distant particulate bands" are Raman's stream seen from the ground, and the "silent meteor streaks" are the same rocks that killed the ship, every night, forever. Say it once on the surface (a codex line on the first night) and the prologue stays present for the whole game. Show the aurora curtains on the night limb in F01.

**P2. Cast the ship against the bible's ten leader types.** The directive tables have exactly ten: Civic, Engineer, Farmer, Hunter, Logistics, Medical, Military, Miner, Research, Woodcut (DD, `LD_*` rows). The cast already covers Medical (Okafor), Military (Reyes), Engineer (Hollis), Farmer (Abreu), Research (Sato, Raman, Lindqvist), Logistics (Hauser) and Civic (Kessler). GO: "The best leaders are found, not made… surviving security commanders, medical officers". Record a leader type per row in `DT_ProloguePassengers` now, so later quests can promote the person the player remembers.

**P3. Three bible side quests the prologue can seed for free.**
- *The Person Who Won't Sleep*: "Find their keepsake" (DD L6954); "Recovering a keepsake reduces night panic for that NPC" (MLB L7). Capitão is that keepsake. The design has the right instinct; cite the quest and it becomes canon rather than a hook.
- *Tools From Home*: "Engineer survivor. Personal tool lost in wreck" (DD L6955). Give Hollis a named tool at his panel.
- *The Last Message*: "Recover/send/record final message from another pod" (DD L6956). Lindqvist, or the headset Kessler took.
- *The Cryo Count*: "Some pods damaged. Prioritize rescue, salvage, or power reroute" (DD L6976). Okafor counting her 24 cradles aloud in Bay C sets it up.

**P4. Read the Survival Manual on the ship.** Reyes's assessment is "the Standard Readiness Assessment"; the manual it comes from is the book the player later finds as the *Ripped Edition* (ENC L4261–4264). Put an intact copy on her desk as the S12 codex object. Finding it torn in the seat pack is a better callback than any line.

**P5. Luggage.** MG L49 lists "personal luggage" among what the crash scatters, and LuggageWreck is "polymer suitcases, scattered personal goods… Should feel civilian and vulnerable, not military" (VB L201–202). Put tagged cases in the Commons and under the cradles, and send two past the window in F02.

**P6. Serial numbers.** VB L33 asks for "serial-numbered equipment with grime and frost" and "emergency strip lighting" in wrecks. `REY_S07_OK` ("Everything in that locker has a serial number. So do you.") and the amber emergency strips already rhyme with this. Stencil the same serial format on ship props and on the surface wreck pieces, so a wreck can be recognised as "the locker from the Well".

**P7. Why two rings.** Counter-rotating rings can spin up and down against each other with no propellant: brake one against the other and both stop. That is the real engineering reason for the pair, it fits Hollis's mouth, and it explains why despin is routine rather than a manoeuvre.

**P8. "Shears", not "explodes".** At 14 km/s a rock meeting a thin truss goes through it. Most of its energy leaves with the exit debris. That is why the people 70 m away are alive, and it is the bible's own verb (ENC L8330). Stage the hit as a line drawn through the ship with a cone of glitter out the far side, then the tank letting go. It is more accurate and it looks less like every other space explosion.

**P9. Light the crash site with Jovianlight.** At a dawn landing Jupiter is full and opposite the sun, and the project's Jovianlight is a constant 125 lux (SRC `QRSkyManager.h:101`). The pre-dawn scene is therefore lit cream-gold from Jupiter's side, with long shadows, before any twilight. As the sun comes up there are two shadows for a short while, which the sky manager's own comment describes. Nothing else in games looks like that, and it is canon.

**P10. Day 0.** If T1-1 is solved with a negative start time, the HUD can read "Day 0 — Impact" until the first sunrise. That is the bible's "Phase 0: Impact Hour" (MG L120) made literal.

**P11. The emergence window.** ENC L8323–8327 says the moon is reachable only in windows, and the Rescue ending is "survive until emergence window" (MG L88). ENC L8311 calls the voyage "one-way". One ORA announcement on the ship ("Next Earth-return window: nine years, forty days") states the stakes of the whole campaign before the rock arrives.

**P12. The mass problem is the enigma; do not let a character explain it away.** An Earth mass at Callisto's distance is forty times Ganymede. In real dynamics it would wreck the Io–Europa–Ganymede resonance and evict Callisto. CLAUDE fixes the mass and the distance, so the honest move is to have a scientist say the Galilean moons have not shifted and nobody knows why. That is consistent with "does not behave like a normal discovered body" (MG L75), costs one line (see T1-7), and turns the weakest point of the setting's physics into its title.

**P13. Show the Rift.** GO: "You didn't land near it by accident." Sato's window line can end on a feature she cannot explain: a dark straight scar across the basalt, too long and too clean for a fault. The player sees the title's namesake from orbit, and ORA's choice of corridor (T2-2) quietly aims at it.

**P14. "Convoy".** ENC L8311 says "A mixed convoy… launches". The Master GDD says one ship. A single line from Lindqvist about a second hull that went quiet in year three would reconcile the two and leave a wreck for later. Optional, and the user's call.

**P15. The Cassini turn.** If T1-4 is adopted, the scheduled turnover is a third "safe" event to plant alongside the clamps: ORA announces "Turnover in twenty minutes" during the red-light section, and the audience understands the ship ran out of time to turn its shield away.

---

## Counts

| Tier | Count |
|---|---|
| Tier 1 — contradicts canon or science, or will not build | 7 |
| Tier 2 — weak or missing | 12 |
| Tier 3 — polish | 13 |
| Pushes | 15 |

Not verified, by nature of a static review: that any of this compiles, that the Fab kit pieces tile, that `SkyAtmosphere` reads well from 80 km, or how the sequence feels in motion.
