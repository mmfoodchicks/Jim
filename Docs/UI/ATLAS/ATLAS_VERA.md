# ATLAS and VERA | Design Bible 01

## Identity

ATLAS (Adaptive Terrain, Lifeform and Analysis System) is expedition equipment. VERA (Virtual Expedition and Research Assistant) is the local voice. A colonist can replace a damaged terminal and still care desperately about recovering the old memory module. Make that distinction tangible through the removable back plate, service markings and persistent preferences.

Use 2042 as the industrial design baseline. Preserve PROLOGUE_DESIGN.md launch on 14 November 2049 and crash on 2 February 2057. Proposed fiction below is subject to story review. Never rewrite prologue scenes to accommodate it.

The ship supplies compute, specialist libraries and a shared map. Impact cuts those connections. Local inference, cached survival procedures and the player's observations survive. Offline refers to the network. Basic journal and accessibility controls always work. An observation cannot supply a chemical assay, identity or motive without evidence.

## First minute

K raises a scuffed tablet. A short two-note rising chime accompanies the amber key. Cyan illuminates the sensor strip. The display reads ATLAS, then VERA LOCAL. First use offers voice style and a skip path. Subsequent opens return to the last safe page. Skip boot and movement for reduced motion. Never delay urgent HUD information behind an animation.

Home groups Journal, Map and Missions first. Research, Colony and Communications open as their underlying systems become available. Settings and local assistance remain accessible. Keep existing independent menus callable until parity is tested. Avoid two input owners. Esc clears search, backs out, then lowers the terminal. Release focus on death, travel or interruption. Multiplayer continues during reading.

## Field evidence

A held V study brings the new subject into focus. Match the approved reference with a dark matte 16:9 display, cyan technical lines and amber selection. Species thumbnails on the left, annotated specimen on the right. Provide a plain list at narrow widths. Any anatomical measurement must come from a validated species definition. Show juveniles and carcasses as evidence within a species page unless an individual has a story identity.

Observed records hold field impressions. Sampled adds practical measurements. Known adds supported science. Mastered connects behavior, habitat and uses. Every distinct discoverable subject should have a stable ID. Keep ordinary objects brief. Use the existing codex as authority. See ../FieldJournal/Journal.md. Never show undiscovered categories in search, narration or counters. Remnant site observation and the eventual FinalClan story record are independent.

## VERA voice direction

Default to Professional. Every tone must convey the same gameplay fact. Preview with a completed wildlife study.

| Profile | Direction | Preview |
|---|---|---|
| Professional | Measured, specific | Specimen recorded. Field notes updated. |
| Endearing | Warm, encouraging | Nice find, sweetheart. I saved your notes. |
| Sassy | Playful confidence | Look at you, field scientist. Logged. |
| Sarcastic | Dry understatement | Another triumph for standing very still. Recorded. |
| Motherly | Reassuring and practical | Saved it, love. Check your footing on the way back. |
| Flirtatious | Opt-in, light | You have a good eye. I saved that one. |
| Military | Clipped and factual | Study complete. Record filed. |
| Enthusiastic | Delighted curiosity | We got it! Take a look at the new entry. |
| Unhinged | Eccentric and harmless | The archive demands another specimen. This one is filed. |
| Minimalist | Fewest words | Logged. |

### Delivery contract

Local authored lines and localized subtitles first. No network dependency. Store tone separately from voice, pitch, speed, preferred address, profanity, commentary frequency and emergency override. Start with the controls in Claude_ATLAS.txt. Preview cannot consume history. Subtitles-only suppresses voice. Silent suppresses unsolicited speech. Preserve independent visual hazards in every mode.

Prioritize imminent danger, requested responses, discoveries, then ambient remarks. Interrupt banter immediately. Example emergency line — “Oxygen low. Surface now.” Use only when underwater. A cave hazard needs different advice. Trigger once per threshold crossing, rearm after recovery, discard expired messages. Avoid repeated greetings during rapid opens. Never claim a predator is nearby from carcass count alone. Report observations and uncertainty separately.

Remember confirmed events per expedition using counters and stable IDs, never raw player speech. Acknowledge a first study, repeated mistake or day milestone only once. An old save with no history begins neutral. No invented survival odds, motives or offscreen knowledge.

## Progression proposals

1. Emergency — cached procedures, immediate alerts and local logging.
2. Restored — recovered biological database allows comparisons when sampled.
3. Expanded — lab and geological analysis with uncertainty labels.
4. Networked — colony telemetry and machinery status within connectivity limits.
5. Decipherment — verified fragments unlock tentative translations.
6. Interference — optional narrative branch after an authored reveal. A familiar greeting changes one word. Later an unfamiliar record appears with an independently inspectable origin. Keep alerts, controls, subtitles, saves and real player preferences reliable. Do not impersonate real system warnings.

Ship intelligence fragments are a separate proposed story thread. Do not silently give VERA access to navigation logs or the cause of the crash.

## Art and engine handoff

The adjacent ATLAS_Art.zip contains alternate static and animated GLBs. Pick one. Rebuild from QuietRiftEnigma/Tools/BlenderScripts/build_atlas.py in Blender 4.3 in a disposable output directory. It resets Blender to an empty scene and writes beside the script. Never run inside a working scene. No Unreal Python step.

Body pivot at center. Blender millimetre design converted to metres. Front +Z, up +Y before glTF conversion. Approximately 30 cm wide. Display plane UV0 spans 256 × 144 mm. Bind a 1536 × 864 draw target to ATLAS_Display with low glare. Boot artwork in the studio render is illustrative and excluded from the mesh. Wake key and wheel have local pivots. Use the left rail as the support grip and right thumb at the wheel. Check handedness after import with asymmetric text.

Motion study at 30 fps raises frames 1–18, reads 18–46 and lowers 46–60. Hold frame 18 during use. Retarget relative movement to the actual player camera and both hand IK targets before enabling. Test weapon interruption, near clipping, reticle removal, controller focus, ultrawide, subtitles and world travel. Keep the existing journal fallback until verified.

Current deliverables are material-colored geometry and a device-only transform study. Detailed wear texture maps, hands, audio, live display binding, dialogue runtime, UE import, LOD and in-engine profiling remain open.
