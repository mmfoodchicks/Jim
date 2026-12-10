"""
Quiet Rift: Enigma -- photoreal creatures (Blender 5.x headless).

Replaces the rigid primitive wildlife (spheres + cylinders, one bone per
leg) with organic, smooth-skinned, animated creatures:

  * BODY   -- one metaball organism per species (torso masses, neck,
              skull + muzzle, tapered tail, three-segment legs with
              joints) converted to a mesh, smoothed, lightly displaced
              for musculature and decimated to a game budget.
  * RIG    -- root / pelvis / spine_01 / spine_02 / neck / head / jaw /
              tail_01-03 and three bones per leg (upper / lower / foot);
              floaters get tendril chains, buried ambushers a vertical
              column, swarms one bone per mote, the Crackrunner a hub.
  * SKIN   -- smooth weights computed from distance to the bone
              capsules with parent / child blending across each joint
              (deterministic, no heat-map solve); hard parts (crystal
              plates, horns, shells, hooves) ride one bone rigidly.
  * LOOK   -- scanned ambientCG / Poly Haven CC0 leather for the skin's
              micro-relief, dyed per species with countershading
              (dark back, pale belly), mottling and dorsal stripes;
              crystal growths (the moon's silicate-reinforced fauna) use
              the scanned ice / obsidian / amber finishes; ivory horns,
              tusks, claws and hooves; glossy eyes. All baked to one
              BC / N / ORM set per species.
  * ANIMS  -- A_Idle (breathing, head look-around, tail sway), A_Walk /
              A_Run (per-leg phased gait: lateral-sequence walk, trot /
              gallop, alternating tripods for hexapods, tetrapod waves for
              eight legs; stance sweep + swing flexion; body bob, spine
              sway, head counter-bob, tail lag), A_Death (collapse onto
              the side, legs curl, head drops; floaters sink, buried
              ones slump into the ground, swarms fall).

Species dimensions, colours and feature tags come from the existing
SPECIES table in qr_generate_wildlife_rigged.py, so both generators
agree on what each animal is. Output names are unchanged:
  wildlife_rigged/SK_<id>.fbx (+ takes A_Idle/A_Walk/A_Run/A_Death)
  wildlife/SM_<id>.fbx        (rest-pose static fallback)
qr_import_wildlife_rigged.py imports the skeletal set, then
qr_apply_pbr_manifest.py puts the baked texture sets on both.

Run headless (regenerate_all_fbx.bat runs it after the old generators):
    blender --background --python qr_build_photoreal_creatures.py
    blender --background --python qr_build_photoreal_creatures.py -- ANM_MireOx
Env: QR_PREVIEW_DIR (renders), QR_PREVIEW_ONLY=1 (no bake / export),
     QR_PREVIEW_ANIM=1 (also renders walk-cycle frames).
"""

import bpy
import math
import os
import random
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qr_pbr_pipeline as P  # noqa: E402
import qr_build_photoreal_melee as ML  # noqa: E402
import qr_rift_materials as R  # noqa: E402
from qr_generate_wildlife_rigged import SPECIES  # noqa: E402
from mathutils import Matrix, Quaternion, Vector  # noqa: E402

RIG_FOLDER = "wildlife_rigged"
STATIC_FOLDER = "wildlife"
UE_RIG_DEST = "/Game/Meshes/WildlifeRigged"
SRC = "qr_build_photoreal_creatures.py"
PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")

# Static-only legacy names -> the species that now owns that body.
STATIC_ALIAS = {
    "ANM_FogleechSwarm": "PRD_FOGLEECH_SWARM",
    "ANM_IronstagStalker": "PRD_IRONSTAG_STALKER",
    "ANM_ShardbackGrazer": "ANI_SHARDBACK_GRAZER",
    "ANM_ShellmawAmbusher": "PRD_SHELLMAW_AMBUSHER",
}

# ─── Planet-native design (PLANET_MATERIALS_SCIENCE.md, Visual_Fauna) ──
# Rift fauna build hard parts from biogenic opal (SiO2.nH2O) and iron
# biominerals; one SIGNATURE material cue per species (Visual World Bible
# rule). Palettes are the bible's (sRGB). Material specs:
#   ("opal", tint[, rough])  frosted biogenic silica, glassy coat
#   ("ceramic", tint)        opal-apatite composite plate
#   ("chitin", tint[, rust]) silicified cuticle (+ goethite rims)
#   ("magnetite",) ("goethite",) ("pyrite",) ("obsidian",) ("smoked",)
#   ("scuffed", tint)        sand-abraded dark opal (matte, bright worn edges)
#   ("glow", rgb)            bioluminescent organ (bakes to T_*_E)
#   ("guanine", base)        oil-sheen structural colour
#   ("membrane", tint[, vein_glow])
# skin: coat = silica-cuticle gloss (S1..S2), iron = magnetite flecks,
#       stain = (rgb, height 0..1) low-body staining
# feats_add / feats_drop / over: body-plan changes vs the SPECIES table.
_BONE = (0.86, 0.82, 0.72)
DESIGN = {
    # ── legacy ANM_ roster: same animals, Rift material language ─────
    "ANM_RidgebackGrazer": dict(
        cue="frosted opal ridge plates", back=(0.56, 0.48, 0.37), belly=(0.74, 0.68, 0.58),
        skin=dict(coat=R.S1), crystal=("opal", _BONE), ivory=("opal", _BONE)),
    "ANM_GlasshornRunner": dict(
        cue="optical-grade light-pipe horn (sponge-spicule silica) with a lit tip",
        back=(0.6, 0.53, 0.42), belly=(0.8, 0.76, 0.68),
        skin=dict(coat=R.S1), crystal=("opal", (0.82, 0.9, 0.93), 0.12), glow=(0.55, 0.85, 1.0),
        feats_add=["horn_tip_glow"]),
    "ANM_AshbackBoar": dict(
        cue="ash-grey crust plates, bone-opal tusks", back=(0.36, 0.34, 0.32), belly=(0.55, 0.5, 0.44),
        skin=dict(coat=R.S1), ivory=("ceramic", (0.75, 0.7, 0.6)), crystal=("ceramic", (0.4, 0.38, 0.36))),
    "ANM_HookjawStalker": dict(
        cue="glassy bone-opal hook jaws", back=(0.2, 0.12, 0.11), belly=(0.34, 0.25, 0.22),
        skin=dict(coat=R.S1), chitin=("opal", (0.82, 0.78, 0.7), 0.25)),
    "ANM_ThornhideDray": dict(
        cue="ring of frosted opal thorns", back=(0.45, 0.36, 0.27), belly=(0.62, 0.55, 0.45),
        skin=dict(coat=R.S1), crystal=("opal", (0.8, 0.74, 0.62))),
    "ANM_MireOx": dict(
        cue="wet mud-caked hide, ceramic horns", back=(0.4, 0.33, 0.24), belly=(0.55, 0.48, 0.38),
        skin=dict(coat=(0.45, 0.15), stain=((0.2, 0.18, 0.12), 0.35)), ivory=("ceramic", (0.62, 0.58, 0.5))),
    "ANM_LanternMiteSwarm": dict(
        cue="green bioluminescent abdomens (GFP-like, ~509 nm)", back=(0.22, 0.24, 0.18), belly=(0.3, 0.32, 0.25),
        skin=dict(coat=R.S1), glow=(0.35, 1.0, 0.45), membrane=("membrane", (0.75, 0.82, 0.7))),
    "ANM_BurrowEel": dict(
        cue="opal-ringed segments, wet red maw", back=(0.4, 0.42, 0.32), belly=(0.55, 0.52, 0.42),
        skin=dict(coat=(0.6, 0.1)), chitin=("opal", (0.7, 0.72, 0.62)), ivory=("opal", _BONE), interior=True),
    "ANM_IronmantleBeetle": dict(
        cue="iron-mineralised mantle plates (magnetite + goethite)", back=(0.22, 0.21, 0.22), belly=(0.3, 0.27, 0.25),
        skin=dict(coat=R.S1), chitin=("magnetite",)),
    "ANM_PaleRafter": dict(
        cue="translucent pale glide membranes with light-pipe veins", back=(0.8, 0.79, 0.74), belly=(0.86, 0.85, 0.8),
        skin=dict(coat=R.S1), membrane=("membrane", (0.9, 0.88, 0.82)), chitin=("opal", (0.8, 0.78, 0.72))),
    "ANM_StonebellyTortoise": dict(
        cue="opal-apatite scute shell, basalt-grey", back=(0.42, 0.4, 0.36), belly=(0.6, 0.56, 0.48),
        skin=dict(coat=R.S1), shell=("ceramic", (0.5, 0.48, 0.44))),
    "ANM_EmbermaneAlpha": dict(
        cue="fire-opal mane spikes (Fe3+ tint) with far-red glow at the roots", back=(0.2, 0.12, 0.1),
        belly=(0.32, 0.22, 0.18), skin=dict(coat=(0.35, 0.2)),
        crystal=("opal", (0.95, 0.5, 0.18), 0.12), glow=(1.0, 0.28, 0.08), ivory=("opal", (0.3, 0.22, 0.2)),
        feats_add=["spike_root_glow"]),
    # ── canonical v15 ANI_ roster ────────────────────────────────────
    "ANI_PEBBLE_SKITTER": dict(
        cue="stone-grey opal dome that reads as a pebble", back=(0.42, 0.41, 0.4), belly=(0.82, 0.76, 0.68),
        skin=dict(coat=R.S1), crystal=("ceramic", (0.45, 0.44, 0.43)),
        over=dict(legs=10, leg_h=0.06), feats_add=["radial_legs", "stilt_legs", "pebble_dome"]),
    "ANI_GLEAM_LARVER": dict(
        cue="reflective guanine plates on a segmented tube", back=(0.78, 0.74, 0.66), belly=(0.82, 0.76, 0.66),
        skin=dict(coat=(0.8, 0.08)), crystal=("guanine", (0.62, 0.64, 0.68)), ivory=("opal", _BONE),
        over=dict(hover=0.0), feats_add=["larva", "hook_anchors:3"], feats_drop=["segments"]),
    "ANI_SHARDBACK_GRAZER": dict(
        cue="overlapping ceramic back plates: a moving armoured stone", back=(0.62, 0.56, 0.45),
        belly=(0.3, 0.25, 0.21), skin=dict(coat=R.S1), crystal=("ceramic", (0.84, 0.8, 0.7)),
        over=dict(leg_h=0.45, H=1.25), feats_add=["imbricate_plates:7", "trilobe_mouth"],
        feats_drop=["dorsal_plates"]),
    "ANI_SILT_STRIDER": dict(
        cue="teal buoyant GAS sac whose walls are laced with haemocyanin (copper blood, blue when oxygenated)", back=(0.4, 0.3, 0.21),
        belly=(0.74, 0.7, 0.62), skin=dict(coat=(0.45, 0.15)), membrane=("membrane", (0.25, 0.62, 0.6)),
        feats_add=["spring_legs", "teal_sac"]),
    "ANI_PILLARBACK_HAULER": dict(
        cue="stacked basalt-like vertebral columns with opal-filled mineral cavities",
        back=(0.12, 0.11, 0.1), belly=(0.5, 0.45, 0.36), skin=dict(coat=R.S1),
        crystal=("ceramic", (0.16, 0.15, 0.14)), shell=("opal", (0.7, 0.64, 0.5)),
        over=dict(L=6.0, W=2.4, H=4.2, leg_h=2.1),
        feats_add=["vertebra_columns:6", "mineral_cavities:5"], feats_drop=["dorsal_plates", "glow_nodes"]),
    "ANI_BASIN_TREADER": dict(
        cue="ceramic-sheathed piston legs: reads like machinery", back=(0.4, 0.41, 0.43), belly=(0.6, 0.6, 0.58),
        skin=dict(coat=R.S1), chitin=("ceramic", (0.46, 0.47, 0.5)), crystal=("ceramic", (0.46, 0.47, 0.5)),
        feats_add=["radial_legs", "pistons", "cilia:40"]),
    "ANI_NESTWEAVER_DRIFTER": dict(
        cue="cream membrane kite fins with light-pipe veins", back=(0.6, 0.6, 0.58), belly=(0.72, 0.7, 0.66),
        skin=dict(coat=R.S1), membrane=("membrane", (0.92, 0.88, 0.78), (0.9, 0.95, 1.0)),
        feats_add=["kite", "gas_sacs:3"], feats_drop=["fins", "belly_sac"]),
    "ANI_MILKBLADDER_HERDLING": dict(
        cue="pale ventral milk sac", back=(0.62, 0.53, 0.4), belly=(0.78, 0.72, 0.6),
        skin=dict(coat=R.S1, stain=((0.35, 0.42, 0.22), 0.3)), membrane=("membrane", (0.95, 0.93, 0.86)),
        feats_add=["milk_sac", "blunt_face"], feats_drop=["belly_sac"]),
    "ANI_BONE_LANTERN": dict(
        cue="cold blue bioluminescence (~480 nm) in an ivory gas bladder", back=(0.88, 0.86, 0.8),
        belly=(0.9, 0.88, 0.82), skin=dict(coat=R.S1), glow=(0.3, 0.62, 1.0),
        feats_add=["photophores:6", "tendril_glow"]),
    "ANI_LATCHFIN_MITE": dict(
        cue="adhesive fin skirt with translucent edges", back=(0.22, 0.16, 0.11), belly=(0.3, 0.22, 0.15),
        skin=dict(coat=R.S1), membrane=("membrane", (0.6, 0.5, 0.36)),
        over=dict(legs=0, leg_h=0.0, L=0.014, W=0.011, H=0.005), feats_add=["fin_skirt"]),
    "ANI_CRACKRUNNER": dict(
        cue="black silicified spine-wheel with goethite rust rims", back=(0.08, 0.07, 0.07), belly=(0.14, 0.11, 0.1),
        skin=dict(coat=R.S1), chitin=("chitin", (0.07, 0.065, 0.065), True), crystal=("goethite",)),
    "ANI_RIDGE_COURSER": dict(
        cue="pale opal sensory faceplate", back=(0.6, 0.5, 0.36), belly=(0.7, 0.62, 0.5),
        skin=dict(coat=R.S1), crystal=("opal", (0.88, 0.86, 0.8)), chitin=("chitin", (0.16, 0.14, 0.12)),
        feats_add=["outriggers", "vane_tail"]),
    "ANI_VAULTBACK_DRAY": dict(
        cue="harness ribs over a dorsal vault; black tread skin with magnetite flecks", back=(0.37, 0.33, 0.28),
        belly=(0.12, 0.11, 0.1), skin=dict(coat=R.S1, iron=True), crystal=("ceramic", (0.42, 0.38, 0.33)),
        feats_add=["vault", "harness_ribs:5"], feats_drop=["shell_dome"]),
    "ANI_TETHERBACK_PACKGRAZER": dict(
        cue="dorsal anchor ridges (ceramic knobs a load can be lashed to)", back=(0.5, 0.47, 0.42),
        belly=(0.64, 0.58, 0.47), skin=dict(coat=R.S1), crystal=("ceramic", (0.66, 0.6, 0.5)),
        feats_add=["anchor_ridges:4"]),
    # ── canonical v15 PRD_ roster ────────────────────────────────────
    "PRD_SUTURE_WISP": dict(
        cue="oil-sheen ribbon: thin-film structural colour, violet edges REFLECTED (no emission); stands, does not float", back=(0.06, 0.05, 0.07), belly=(0.08, 0.07, 0.09),
        skin=dict(coat=R.S3), guanine=(0.05, 0.04, 0.06), over=dict(hover=0.0),
        feats_add=["violet_sheen_edges"]),
    "PRD_NEEDLE_MAW": dict(
        cue="ring of opal needle plates: idle, it reads as a rock", back=(0.72, 0.66, 0.56), belly=(0.6, 0.55, 0.46),
        skin=dict(coat=R.S1), crystal=("opal", (0.84, 0.8, 0.7)), interior=True,
        feats_add=["cone", "slit_mouth"], feats_drop=["maw"]),
    "PRD_DRIFT_STALKER": dict(
        cue="smoked-glass vent vanes; red bioluminescence (~620 nm) at the vents only", back=(0.42, 0.41, 0.4), belly=(0.5, 0.49, 0.47),
        skin=dict(coat=R.S1), crystal=("smoked",), glow=(1.0, 0.3, 0.1),
        feats_add=["sled", "vent_vanes:5"], feats_drop=["canopy", "fins"]),
    "PRD_VANE_RIPPERS": dict(
        cue="knife-thin dark opal dorsal vanes, sand-scuffed matte with bright worn edges; pale sensor face", back=(0.17, 0.16, 0.17), belly=(0.26, 0.25, 0.25),
        skin=dict(coat=R.S1), crystal=("scuffed", (0.13, 0.13, 0.14)), faceplate=("opal", (0.84, 0.82, 0.78))),
    "PRD_GLASSJAW_CLUSTER": dict(
        cue="glassy translucent-beige jaw pods on pink tendon cords", back=(0.78, 0.7, 0.58), belly=(0.8, 0.72, 0.6),
        skin=dict(coat=R.S1), crystal=("opal", (0.86, 0.78, 0.64), 0.2), membrane=("membrane", (0.85, 0.55, 0.58)),
        over=dict(hover=0.0), feats_add=["jaw_pods:16"], feats_drop=["swarm"]),
    "PRD_SILT_HOUNDS": dict(
        cue="teal wet sheen (haemocyanin under thin skin)", back=(0.07, 0.065, 0.06), belly=(0.12, 0.13, 0.12),
        skin=dict(coat=(0.8, 0.06), teal=True), chitin=("chitin", (0.1, 0.1, 0.1)),
        over=dict(leg_h=0.18, H=0.42), feats_add=["stab_limbs", "breath_slits"], feats_drop=["hook_jaw"]),
    "PRD_TRENCH_DIGGERS": dict(
        cue="rotating magnetite-capped tooth collars, iron dust", back=(0.1, 0.09, 0.09), belly=(0.18, 0.16, 0.15),
        skin=dict(coat=R.S1, iron=True), chitin=("magnetite",), ivory=("ceramic", (0.75, 0.7, 0.58)),
        over=dict(legs=0, leg_h=0.0), feats_add=["tooth_collar"], feats_drop=["drill", "collar_rings"]),
    "PRD_CARRION_CHOIR": dict(
        cue="flock of pale bladders with cold blue sacs", back=(0.76, 0.72, 0.62), belly=(0.8, 0.76, 0.66),
        skin=dict(coat=R.S1), glow=(0.3, 0.6, 1.0), feats_add=["bladder_flock:8"], feats_drop=["swarm"]),
    "PRD_FOGLEECH_SWARM": dict(
        cue="faint green bioluminescent dots on grey-black leeches", back=(0.1, 0.1, 0.1), belly=(0.14, 0.14, 0.13),
        skin=dict(coat=(0.7, 0.1)), glow=(0.4, 1.0, 0.5), membrane=("membrane", (0.3, 0.3, 0.3)),
        feats_add=["leech_swarm:16"], feats_drop=["swarm"]),
    "PRD_IRONSTAG_STALKER": dict(
        cue="ferric blade antlers (goethite-haematite, magnetite edges) and a spark-catching chest plate",
        back=(0.32, 0.12, 0.08), belly=(0.12, 0.1, 0.1), skin=dict(coat=(0.35, 0.2), iron=True),
        crystal=("goethite",), chitin=("magnetite",), feats_add=["blade_antlers"],
        feats_drop=["antlers"]),
    "PRD_SHELLMAW_AMBUSHER": dict(
        cue="black shell hump crusted with mud and opal mineral growths; trapdoor maw",
        back=(0.36, 0.27, 0.19), belly=(0.7, 0.6, 0.5), skin=dict(coat=R.S1),
        shell=("chitin", (0.06, 0.055, 0.05)), crystal=("opal", (0.8, 0.76, 0.66)), interior=True,
        feats_add=["trapdoor", "encrust:14"]),
}


_M = {}


def _reset():
    P.reset_scene()
    for act in list(bpy.data.actions):
        bpy.data.actions.remove(act)
    for mb in list(bpy.data.metaballs):
        bpy.data.metaballs.remove(mb)
    _M.clear()
    ML._M.clear()
    import qr_build_photoreal_guns as G
    G._MATS.clear()


def _feats(p):
    out = {}
    for f in p.get("feats", []):
        k, _, v = f.partition(":")
        out[k] = int(v) if v else True
    return out


def _lin(c):
    return tuple(max(0.0, x) ** 2.2 for x in c)


# ─── Materials ──────────────────────────────────────────────────────

def _scan_mean_max(path):
    img = bpy.data.images.load(path, check_existing=True)
    px = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(px)
    rgb = px.reshape(-1, 4)[:, :3]
    if img.colorspace_settings.name.lower().startswith("srgb"):
        rgb = np.power(np.clip(rgb, 0, 1), 2.2)
    return float(rgb.mean(axis=0).max())


def _hide_rgb(c, cap=0.52, sat=1.3):
    """Map a species table colour (sRGB, tuned for flat primitives) to a
    plausible hide albedo: saturation x1.3, brightest channel capped at
    0.52 sRGB (real skin / hide albedo rarely exceeds that)."""
    lum = 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]
    c = [max(0.0, lum + (v - lum) * sat) for v in c]
    k = min(1.0, cap / max(max(c), 1e-4))
    return tuple(v * k for v in c)


def skin_mat(name, back_srgb, belly_srgb, z_lo, z_hi, L, ry, stripe=False, wet=False, scan="Leather037",
             stain=None):
    """Countershaded, mottled animal skin over a scanned leather relief.
    Colour = mix(belly, back, height) x mottling (x stripe darkening);
    roughness + normal from the scan (greyed: only its relief is used)."""
    maps = P.ambientcg(scan)
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    # height gradient
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = z_lo
    mr.inputs["From Max"].default_value = z_hi
    nt.links.new(sep.outputs["Z"], mr.inputs["Value"])
    mix = nt.nodes.new("ShaderNodeMix")
    mix.data_type = 'RGBA'
    nt.links.new(mr.outputs["Result"], mix.inputs["Factor"])
    mix.inputs[6].default_value = (*_lin(belly_srgb), 1)
    mix.inputs[7].default_value = (*_lin(back_srgb), 1)
    col = mix.outputs[2]
    # mottling
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = 2.2 / max(L, 0.05)
    nz.inputs["Detail"].default_value = 6.0
    nt.links.new(tc.outputs["Object"], nz.inputs["Vector"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.3
    ramp.color_ramp.elements[0].color = (0.72, 0.72, 0.72, 1)
    ramp.color_ramp.elements[1].position = 0.75
    ramp.color_ramp.elements[1].color = (1.12, 1.1, 1.08, 1)
    nt.links.new(nz.outputs["Fac"], ramp.inputs["Fac"])
    mul = nt.nodes.new("ShaderNodeMix")
    mul.data_type = 'RGBA'
    mul.blend_type = 'MULTIPLY'
    mul.inputs["Factor"].default_value = 1.0
    nt.links.new(col, mul.inputs[6])
    nt.links.new(ramp.outputs["Color"], mul.inputs[7])
    col = mul.outputs[2]
    if stripe:   # dark dorsal stripe: |y| small on the upper half
        ay = nt.nodes.new("ShaderNodeMath")
        ay.operation = 'ABSOLUTE'
        nt.links.new(sep.outputs["Y"], ay.inputs[0])
        st = nt.nodes.new("ShaderNodeMapRange")
        st.inputs["From Min"].default_value = ry * 0.18
        st.inputs["From Max"].default_value = ry * 0.32
        st.inputs["To Min"].default_value = 0.45
        st.inputs["To Max"].default_value = 1.0
        nt.links.new(ay.outputs[0], st.inputs["Value"])
        up = nt.nodes.new("ShaderNodeMapRange")
        up.inputs["From Min"].default_value = (z_lo + z_hi) / 2
        up.inputs["From Max"].default_value = z_hi
        up.inputs["To Min"].default_value = 1.0
        up.inputs["To Max"].default_value = 0.0
        nt.links.new(sep.outputs["Z"], up.inputs["Value"])
        mx = nt.nodes.new("ShaderNodeMath")
        mx.operation = 'MAXIMUM'
        nt.links.new(st.outputs["Result"], mx.inputs[0])
        nt.links.new(up.outputs["Result"], mx.inputs[1])
        sm = nt.nodes.new("ShaderNodeMix")
        sm.data_type = 'RGBA'
        sm.blend_type = 'MULTIPLY'
        sm.inputs["Factor"].default_value = 1.0
        nt.links.new(col, sm.inputs[6])
        cc = nt.nodes.new("ShaderNodeCombineColor")
        for k in ("Red", "Green", "Blue"):
            nt.links.new(mx.outputs[0], cc.inputs[k])
        nt.links.new(cc.outputs["Color"], sm.inputs[7])
        col = sm.outputs[2]
    # fine mottle / blotches at a second, smaller scale
    nz2 = nt.nodes.new("ShaderNodeTexNoise")
    nz2.inputs["Scale"].default_value = 9.0 / max(L, 0.05)
    nz2.inputs["Detail"].default_value = 4.0
    nz2.inputs["Roughness"].default_value = 0.65
    nt.links.new(tc.outputs["Object"], nz2.inputs["Vector"])
    ramp2 = nt.nodes.new("ShaderNodeValToRGB")
    ramp2.color_ramp.elements[0].position = 0.35
    ramp2.color_ramp.elements[0].color = (0.8, 0.78, 0.76, 1)
    ramp2.color_ramp.elements[1].position = 0.7
    ramp2.color_ramp.elements[1].color = (1.08, 1.06, 1.04, 1)
    nt.links.new(nz2.outputs["Fac"], ramp2.inputs["Fac"])
    mul2 = nt.nodes.new("ShaderNodeMix")
    mul2.data_type = 'RGBA'
    mul2.blend_type = 'MULTIPLY'
    mul2.inputs["Factor"].default_value = 1.0
    nt.links.new(col, mul2.inputs[6])
    nt.links.new(ramp2.outputs["Color"], mul2.inputs[7])
    col = mul2.outputs[2]
    if stain:   # low-body staining (mud, reed-green): strongest on the legs
        srgb, frac = stain
        sm_ = nt.nodes.new("ShaderNodeMapRange")
        sm_.inputs["From Min"].default_value = z_lo
        sm_.inputs["From Max"].default_value = z_lo + (z_hi - z_lo) * frac * 2.0
        sm_.inputs["To Min"].default_value = 0.75
        sm_.inputs["To Max"].default_value = 0.0
        nt.links.new(sep.outputs["Z"], sm_.inputs["Value"])
        smx = nt.nodes.new("ShaderNodeMix")
        smx.data_type = 'RGBA'
        nt.links.new(sm_.outputs["Result"], smx.inputs["Factor"])
        nt.links.new(col, smx.inputs[6])
        smx.inputs[7].default_value = (*_lin(srgb), 1)
        col = smx.outputs[2]
    # scanned relief (normal + roughness + pore colour), box-projected so
    # one tile covers ~15-25 cm of hide whatever the animal's size
    mp = nt.nodes.new("ShaderNodeMapping")
    s = min(max(8.0 / max(L, 0.05), 5.0), 60.0)
    mp.inputs["Scale"].default_value = (s, s, s)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])

    def tex(path, srgb=False):
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = P._img(path, not srgb)
        t.projection = 'BOX'
        t.projection_blend = 0.3
        nt.links.new(mp.outputs["Vector"], t.inputs["Vector"])
        return t

    if "diff" in maps:
        # the scan's own luminance (normalised to its mean) darkens creases
        # and pores: wrinkle colour that lines up with the wrinkle normal
        lum = nt.nodes.new("ShaderNodeRGBToBW")
        nt.links.new(tex(maps["diff"], True).outputs["Color"], lum.inputs["Color"])
        mean = _scan_mean_max(maps["diff"])
        nrm = nt.nodes.new("ShaderNodeMath")
        nrm.operation = 'MULTIPLY_ADD'
        nrm.use_clamp = True
        nt.links.new(lum.outputs["Val"], nrm.inputs[0])
        nrm.inputs[1].default_value = 0.55 / max(mean, 0.02)
        nrm.inputs[2].default_value = 0.45
        cc = nt.nodes.new("ShaderNodeCombineColor")
        for k in ("Red", "Green", "Blue"):
            nt.links.new(nrm.outputs[0], cc.inputs[k])
        mul3 = nt.nodes.new("ShaderNodeMix")
        mul3.data_type = 'RGBA'
        mul3.blend_type = 'MULTIPLY'
        mul3.inputs["Factor"].default_value = 1.0
        nt.links.new(col, mul3.inputs[6])
        nt.links.new(cc.outputs["Color"], mul3.inputs[7])
        col = mul3.outputs[2]
    nt.links.new(col, b.inputs["Base Color"])

    if "rough" in maps:
        r = nt.nodes.new("ShaderNodeMath")
        r.operation = 'MULTIPLY_ADD'
        r.use_clamp = True
        nt.links.new(tex(maps["rough"]).outputs["Color"], r.inputs[0])
        r.inputs[1].default_value = 0.6 if wet else 0.8
        r.inputs[2].default_value = 0.05 if wet else 0.2
        nt.links.new(r.outputs[0], b.inputs["Roughness"])
    if "nor_gl" in maps:
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = 1.6
        nt.links.new(tex(maps["nor_gl"]).outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    b.inputs["Metallic"].default_value = 0.0
    return m


def hard_mat(kind, srgb=None):
    """Hard parts: 'crystal_*' (scanned ice / obsidian / amber), 'chitin'
    and 'shell' (dyed scanned rock), 'ivory', 'hoof', 'eye'."""
    key = (kind, srgb)
    if key in _M:
        return _M[key]
    A = P.ambientcg
    if kind == "crystal_frost":
        m = ML.mat("frost")
    elif kind == "crystal_obsidian":
        m = ML.mat("obsidian")
    elif kind == "crystal_amber":
        m = ML.mat("amber")
    elif kind in ("chitin", "shell"):
        maps = A("Rock035" if kind == "chitin" else "Rock030")
        grey = _scan_mean_max(maps["diff"])
        tint = tuple(c / 0.8 for c in _lin(srgb or (0.3, 0.28, 0.26)))
        m = P.scan_material(kind.title(), maps, scale=6.0, hue_sat_val=(0.5, 0.0, 0.8 / max(grey, 1e-3)),
                            tint=tint, metal=0.0, rough_add=-0.15 if kind == "chitin" else 0.0)
    elif kind == "ivory":
        m = ML.mat("bone")
    elif kind == "hoof":
        maps = A("Ivory001A")
        grey = _scan_mean_max(maps["diff"])
        m = P.scan_material("Hoof", maps, scale=8.0, hue_sat_val=(0.5, 0.0, 0.8 / max(grey, 1e-3)),
                            tint=tuple(c / 0.8 for c in _lin((0.16, 0.14, 0.12))), metal=0.0)
    elif kind == "eye":
        m = P.flat_material("Eye", (0.012, 0.01, 0.008), rough=0.03)
    elif kind == "membrane":
        m = P.flat_material("Membrane", _lin(srgb or (0.5, 0.4, 0.35)), rough=0.45)
    else:
        raise KeyError(kind)
    _M[key] = m
    return m


def crystal_kind(acc):
    rgb, _r, emissive = acc
    c = emissive or rgb
    if max(c) < 0.25:
        return "crystal_obsidian"
    r, g, b = c
    if r > b * 1.4 and r > 0.4:
        return "crystal_amber"
    return "crystal_frost"


# ─── Metaball body ──────────────────────────────────────────────────

class Body:
    """Collects metaball elements + bones + rigid parts for one species."""

    def __init__(self, res):
        self.res = res
        self.elems = []      # (type, co, radius, size, quat)
        self.bones = []      # (name, head, tail, parent, r_head, r_tail)
        self.parts = []      # (object, bone)

    # metaball primitives -------------------------------------------
    def ball(self, co, r):
        """Isolated ball with SURFACE radius r."""
        self.elems.append(('BALL', Vector(co), r / 0.574, None, None))

    def tube(self, p0, p1, r0, r1):
        """Tapered tube with surface radii r0 -> r1 (chained balls)."""
        p0, p1 = Vector(p0), Vector(p1)
        Ln = (p1 - p0).length
        rmin = max(min(r0, r1), self.res * 1.5)
        n = max(2, int(Ln / (0.35 * rmin / 0.68)) + 1)
        for i in range(n + 1):
            t = i / n
            r = r0 + (r1 - r0) * t
            self.elems.append(('BALL', p0.lerp(p1, t), max(r, self.res * 1.2) / 0.68, None, None))

    def ellipsoid(self, co, semi, quat=None):
        """Ellipsoid with SURFACE semi-axes semi=(a, b, c)."""
        self.elems.append(('ELLIPSOID', Vector(co), 1.0, tuple(s / 0.573 for s in semi), quat))

    # rig ------------------------------------------------------------
    def bone(self, name, head, tail, parent, r_head, r_tail=None):
        self.bones.append((name, Vector(head), Vector(tail), parent, r_head,
                           r_head if r_tail is None else r_tail))

    def part(self, obj, bone):
        self.parts.append((obj, bone))
        return obj

    def build_mesh(self, name, target_tris, lump=0.0, lump_scale=1.0):
        mb = bpy.data.metaballs.new(name)
        mb.resolution = self.res
        mb.render_resolution = self.res
        mb.threshold = 0.6
        ob = bpy.data.objects.new(name, mb)
        bpy.context.collection.objects.link(ob)
        for t, co, r, size, quat in self.elems:
            e = mb.elements.new(type=t)
            e.co = co
            e.radius = r
            e.stiffness = 2.0
            if size:
                e.size_x, e.size_y, e.size_z = size
            if quat is not None:
                e.rotation = quat
        bpy.context.view_layer.update()
        for o in bpy.context.scene.objects:
            o.select_set(False)
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.convert(target='MESH')
        body = bpy.context.active_object
        body.name = name
        sm = body.modifiers.new("smooth", 'SMOOTH')
        sm.factor = 0.5
        sm.iterations = 3
        if lump:
            tex = bpy.data.textures.new(name + "_lump", 'CLOUDS')
            tex.noise_scale = lump_scale
            d = body.modifiers.new("lump", 'DISPLACE')
            d.texture = tex
            d.texture_coords = 'OBJECT'
            d.strength = lump
            d.mid_level = 0.5
        tris = sum(len(p.vertices) - 2 for p in body.data.polygons)
        if tris > target_tris:
            dec = body.modifiers.new("dec", 'DECIMATE')
            dec.ratio = target_tris / tris
        P.apply_all(body)
        for p_ in body.data.polygons:
            p_.use_smooth = True
        return body


# ─── Hard-part helpers ──────────────────────────────────────────────

def _orient(o, base, direction):
    rot = Vector((0, 0, 1)).rotation_difference(Vector(direction).normalized())
    o.data.transform(Matrix.Translation(Vector(base)) @ rot.to_matrix().to_4x4())
    return o


def shard(base, direction, length, radius, mat, sides=6, flat=1.0):
    prof = [(-radius * 0.5, 0.0), (-radius * 0.5, radius * 0.8), (length * 0.05, radius), (length * 0.7, radius * 0.9),
            (length, 0.0)]
    o = P.lathe("shard", prof, sides, axis='Z')
    if flat != 1.0:
        o.scale = (1.0, flat, 1.0)
        P.apply_all(o)
    _orient(o, base, direction)
    P.shade_flat(o)
    P.assign(o, mat)
    return o


def cluster(body, bone, base, normal, size, mat, n=5, seed=1, flat=1.0):
    rnd = random.Random(seed)
    nrm = Vector(normal).normalized()
    for k in range(n):
        d = (nrm + Vector((rnd.uniform(-0.5, 0.5), rnd.uniform(-0.5, 0.5), rnd.uniform(-0.3, 0.3)))).normalized()
        ln = size * (0.5 + 0.7 * rnd.random()) * (1.3 if k == 0 else 1.0)
        off = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), 0)) * size * 0.15
        body.part(shard(Vector(base) + off, d, ln, ln * 0.16, mat, flat=flat), bone)


def horn(body, bone, pts, r0, mat):
    radii = [r0 * (1.0 - 0.92 * i / (len(pts) - 1)) for i in range(len(pts))]
    o = P.tube_path("horn", pts, r0, 12, radii=radii)
    P.shade_smooth_auto(o, 60)
    P.assign(o, mat)
    return body.part(o, bone)


def _ring_y(r, y):
    return [(0.0, y, 0.0)]


# ─── Body plans ─────────────────────────────────────────────────────

def _blob(loc, scale, mat, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=1.0, location=loc, segments=16, ring_count=10)
    o = bpy.context.active_object
    o.scale = scale
    o.rotation_euler = rot
    P.apply_all(o)
    P.shade_smooth_auto(o, 60)
    P.assign(o, mat)
    return o


def face_parts(B, hb, rh, head, mats):
    """Flat sensor plate + lateral slit nostrils + a mouth slit (or the
    Shardback's tri-lobed scraping mouth). Rigid on the head bone."""
    c = hb + Vector((rh * 1.55, 0, -rh * 0.12))
    wide = 1.2 if head == "blunt" else 1.0
    if head == "blunt":
        c = hb + Vector((rh * 1.38, 0, -rh * 0.2))
    plate = P.lathe("faceplate", [(0.0, 0.0), (0.0, rh * 0.6), (rh * 0.05, rh * 0.6), (rh * 0.11, rh * 0.5),
                                  (rh * 0.13, 0.0)], 28, axis='Z')
    plate.scale = (wide, 0.78, 1.0)
    P.apply_all(plate)
    _orient(plate, c - Vector((rh * 0.08, 0, 0)), (1, 0, -0.3))
    P.shade_smooth_auto(plate, 50)
    P.assign(plate, mats["face"])
    B.part(plate, "head")
    for sd in (1, -1):    # lateral slit nostrils (Courser canon)
        B.part(_blob(hb + Vector((rh * 1.2, sd * rh * 0.5, rh * 0.02)), (rh * 0.22, rh * 0.03, rh * 0.06),
                     mats["slit"], rot=(0, 0.2, -sd * 0.35)), "head")
    if head == "trilobe":
        m = hb + Vector((rh * 1.42, 0, -rh * 0.62))
        for a in (90, 210, 330):
            r = math.radians(a)
            B.part(_blob(m + Vector((0, math.cos(r) * rh * 0.26, math.sin(r) * rh * 0.26)),
                         (rh * 0.2, rh * 0.17, rh * 0.17), mats["face"]), "head")
        B.part(_blob(m + Vector((rh * 0.08, 0, 0)), (rh * 0.12, rh * 0.12, rh * 0.12), mats["slit"]), "head")
    else:
        B.part(_blob(hb + Vector((rh * 1.32, 0, -rh * 0.56)), (rh * 0.08, rh * 0.42 * wide, rh * 0.035),
                     mats["slit"]), "head")


def plan_walker(sid, p, f, mats):
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    n = p.get("legs", 4)
    splay = "disc_body" in f or "mantle_plates" in f or "segments" in f or n == 8
    res = max(L, H) / 85.0
    B = Body(res)
    ry = W * (0.45 if splay else 0.42)
    if splay:
        body_z = lh + (H - lh) * 0.5
        rz = (H - lh) * 0.45
    else:
        # bulk 0 (deer) .. 1 (ox): deeper barrel, so legs + neck read heavy
        bulk = min(max((W / L - 0.3) / 0.2, 0.0), 1.0)
        body_z = lh + (H - lh) * 0.42
        rz = (H - lh) * (0.33 + 0.22 * bulk)
        ry = min(ry, rz * 1.05)
    xr, xf = -L * 0.3, L * 0.22
    if "disc_body" in f:
        xr, xf = -L * 0.38, L * 0.38
    info = dict(body_z=body_z, rz=rz, ry=ry, xr=xr, xf=xf, splay=splay)

    # torso
    if "disc_body" in f:
        B.ellipsoid((0, 0, body_z), (L * 0.46, W * 0.46, rz))
    elif "segments" in f:
        k = f["segments"]
        for i in range(k):
            x = xf - (xf - xr) * i / max(1, k - 1)
            B.ellipsoid((x, 0, body_z), ((xf - xr) / k * 0.75, ry * (1.0 - 0.06 * i), rz * (1.0 - 0.05 * i)))
    elif splay:
        B.ellipsoid((0, 0, body_z), (L * 0.36, ry, rz))
        B.ellipsoid((xr * 0.9, 0, body_z), (L * 0.18, ry * 0.8, rz * 0.8))
    else:
        B.ellipsoid((xr * 0.75, 0, body_z + rz * 0.05), (L * 0.2, ry * 0.95, rz * 0.95))      # haunch
        B.ellipsoid((xr * 0.1, 0, body_z - rz * 0.05), (L * 0.24, ry, rz))                   # barrel
        B.ellipsoid((xf * 0.75, 0, body_z + rz * 0.08), (L * 0.17, ry * 0.92, rz * 1.06))    # chest
    if "belly_sac" in f:
        B.ellipsoid((xr * 0.1, 0, body_z - rz * 0.55), (L * 0.22, ry * 0.85, rz * 0.6))

    # spine bones
    B.bone("pelvis", (xr * 0.6, 0, body_z), (0.0, 0, body_z), "root", rz * 0.95)
    B.bone("spine_01", (0.0, 0, body_z), (xf * 0.55, 0, body_z + rz * 0.05), "pelvis", rz)
    B.bone("spine_02", (xf * 0.55, 0, body_z + rz * 0.05), (xf, 0, body_z + rz * 0.12), "spine_01", rz * 0.95)

    # neck + head. Canon: no muzzles, no eyeballs -- faces are "flat
    # sensor plates", ring-mouths, tri-lobed scrapers, blunt grazing faces.
    head = f.get("head_type") or ("none" if splay else "plate")
    if splay:
        hb = Vector((xf + L * 0.06, 0, body_z + rz * 0.1))
        rh = min(W * 0.22, (H - lh) * 0.38)
        hn = hb + Vector((rh * 1.8, 0, -rh * 0.25))
        if head != "none":
            B.ellipsoid(hb + Vector((rh * 0.6, 0, 0)), (rh * 1.1, rh * 0.95, rh * 0.75))
        B.bone("neck", (xf, 0, body_z + rz * 0.1), hb, "spine_02", rh * 0.9)
    else:
        rh = max(min(W * 0.27, (H - lh) * 0.3), 0.01)
        neck_up = rz * (1.25 if H > (H - lh) * 1.6 else 0.8) * f.get("neck_lift", 1.0)
        hb = Vector((L * 0.36, 0, body_z + neck_up))
        hn = hb + Vector((rh * 1.5, 0, -rh * 0.35))
        B.tube((xf * 0.95, 0, body_z + rz * 0.35), hb, rz * 0.62, rh * 0.82)
        if head == "blunt":      # short, broad, flat-fronted grazing face
            B.ellipsoid(hb + Vector((rh * 0.35, 0, 0)), (rh * 1.05, rh * 0.95, rh * 0.8))
            B.ellipsoid(hb + Vector((rh * 0.95, 0, -rh * 0.2)), (rh * 0.45, rh * 0.85, rh * 0.6))
        else:                    # wedge skull that ends in a flat plate
            B.ellipsoid(hb + Vector((rh * 0.45, 0, 0)), (rh * 1.25, rh * 0.78, rh * 0.68))
            B.ellipsoid(hb + Vector((rh * 1.05, 0, -rh * 0.12)), (rh * 0.6, rh * 0.62, rh * 0.5))
        B.bone("neck", (xf, 0, body_z + rz * 0.12), hb, "spine_02", rz * 0.6, rh * 0.85)
    B.bone("head", hb, hn, "neck", rh, rh * 0.5)
    if "hook_jaw" in f or "maw" in f:
        jb = hb + Vector((rh * 0.2, 0, -rh * 0.45))
        B.bone("jaw", jb, hn + Vector((0, 0, -rh * 0.35)), "head", rh * 0.4)
    info.update(hb=hb, hn=hn, rh=rh, head=head)
    if head in ("plate", "blunt", "trilobe") and not splay:
        face_parts(B, hb, rh, head, mats)

    # tail
    if "tail" in f:
        t0 = Vector((xr * 0.95, 0, body_z + rz * 0.2))
        tl = L * (0.42 if not splay else 0.25)
        pts = [t0 + Vector((-tl * k / 3, 0, -tl * 0.25 * (k / 3) ** 1.5)) for k in range(4)]
        rr = [rz * 0.42, rz * 0.28, rz * 0.16, rz * 0.06]
        for k in range(3):
            B.tube(pts[k], pts[k + 1], rr[k], rr[k + 1])
            B.bone(f"tail_{k + 1:02d}", pts[k], pts[k + 1], "pelvis" if k == 0 else f"tail_{k:02d}", rr[k], rr[k + 1])
    else:
        B.bone("tail_01", (xr * 0.95, 0, body_z), (xr * 1.2, 0, body_z), "pelvis", rz * 0.3)

    # legs
    legs = []
    if n == 3:
        stations = [(xf * 0.8, 1), (xf * 0.8, -1), (xr * 0.8, 0)]
    else:
        per = n // 2
        xs = [xf * 0.85 - (xf * 0.85 - xr * 0.85) * i / max(1, per - 1) for i in range(per)]
        stations = [(x, s) for x in xs for s in (1, -1)]
    span = max(lh * 1.4, W * 0.55)
    for i, (sx, side) in enumerate(stations):
        front = sx > (xr + xf) * 0.5 - 1e-6 if len(stations) > 2 else True
        rear = not front
        y = side * ry * (0.55 if not splay else 0.8)
        hip = Vector((sx, y, body_z - rz * (0.35 if not splay else 0.15)))
        hz = hip.z
        if splay:
            knee = Vector((sx + 0.12 * span * (1 if front else -1), y + side * span * 0.5, body_z + lh * 0.3))
            ankle = Vector((sx + 0.2 * span * (1 if front else -1), y + side * span * 0.85, lh * 0.12))
            toe = Vector((ankle.x + 0.03 * span, ankle.y + side * span * 0.08, 0.0))
            r0 = max(min(W * 0.06, lh * 0.18), res * 1.6)
            radii = (r0, r0 * 0.75, r0 * 0.5, r0 * 0.3)
        elif rear:
            knee = hip + Vector((0.14 * hz, 0, -0.38 * hz))
            ankle = Vector((sx - 0.1 * hz, y, 0.3 * hz))
            toe = Vector((sx - 0.05 * hz, y, 0.0))
            r0 = max(min(W * 0.17, hz * 0.2, rz * 0.6), res * 1.6)
            radii = (r0, r0 * 0.5, r0 * 0.36, r0 * 0.34)
        else:
            knee = hip + Vector((-0.06 * hz, 0, -0.42 * hz))
            ankle = Vector((sx + 0.02 * hz, y, 0.14 * hz))
            toe = Vector((sx + 0.06 * hz, y, 0.0))
            r0 = max(min(W * 0.15, hz * 0.17, rz * 0.55), res * 1.6)
            radii = (r0, r0 * 0.52, r0 * 0.38, r0 * 0.36)
        if side == 0:
            front = False
        joints = [hip, knee, ankle, toe + Vector((0, 0, radii[3] * 0.8))]
        for k in range(3):
            B.tube(joints[k], joints[k + 1], radii[k], radii[k + 1])
        if not splay:   # muscle mass on the upper leg
            B.ellipsoid(hip.lerp(knee, 0.3) + Vector((0, 0, 0)), (radii[0] * 1.15, radii[0] * 0.95, radii[0] * 1.5))
        base = f"leg_{i:02d}"
        parent = "spine_02" if front and not splay else "pelvis"
        names = [base + "_a", base + "_b", base + "_c"]
        for k in range(3):
            B.bone(names[k], joints[k], joints[k + 1], parent if k == 0 else names[k - 1], radii[k], radii[k + 1])
        legs.append(dict(names=names, side=side, front=front, x=sx, splay=splay, toe=joints[3], r=radii[3]))
        # feet: claws, spike tips (stilt / spring legs) or a broad pad --
        # never hooves (no bible animal has them)
        if "claws" in f and front and not splay:
            for c in (-1, 0, 1):
                d = Vector((1, c * 0.35, -0.6))
                B.part(shard(joints[3] + Vector((radii[3] * 0.6, c * radii[3] * 0.5, -radii[3] * 0.4)), d,
                             radii[3] * 1.6, radii[3] * 0.28, mats["ivory"], sides=8), names[2])
        elif splay or "stilt_legs" in f or "spring_legs" in f:
            B.part(shard(joints[3] + Vector((0, 0, radii[3] * 0.4)), (0, 0, -1), radii[3] * 2.2, radii[3] * 0.7,
                         mats["chitin"], sides=8), names[2])
        else:
            pad = radii[3] * (1.35 if "stump_legs" in f else 1.15)
            B.ellipsoid(Vector((toe.x + radii[3] * 0.1, toe.y, pad * 0.45)), (pad * 1.15, pad, pad * 0.5))
    info["legs"] = legs
    return B, info


def plan_floater(sid, p, f, mats):
    L, W, H = p["L"], p["W"], p["H"]
    hov = p.get("hover", 0.3)
    res = max(L, H) / 80.0
    B = Body(res)
    cz = hov + H * 0.55
    info = dict(body_z=cz, rz=H * 0.4, ry=W * 0.45, legs=[], floater=True)
    if "swarm" in f:
        n = f["swarm"]
        rr = max(L, W) * 0.5
        mote = max(L, W) * 0.055
        B.bone("pelvis", (0, 0, cz), (0, 0, cz + H * 0.2), "root", mote)
        motes = []
        for i in range(n):
            a = i * 2.399963
            rad = rr * math.sqrt((i + 0.5) / n)
            c = Vector((math.cos(a) * rad, math.sin(a) * rad, cz + math.sin(i * 1.7) * H * 0.3))
            # each mote: a small segmented body + wing pair, its own bone
            B.ellipsoid(c, (mote * 1.4, mote * 0.8, mote * 0.7))
            B.ellipsoid(c + Vector((mote * 1.2, 0, mote * 0.15)), (mote * 0.6, mote * 0.55, mote * 0.5))
            name = f"mote_{i:02d}"
            B.bone(name, c, c + Vector((mote * 2.0, 0, 0)), "pelvis", mote * 1.1)
            for s in (1, -1):
                wing = P.profile_slab("wing", [(0.0, 0.0), (mote * 1.2, mote * 0.3), (mote * 2.2, mote * 0.1),
                                               (mote * 1.6, -mote * 0.4), (mote * 0.4, -mote * 0.3)],
                                      lambda x, z: mote * 0.04, cuts=1)
                wing.rotation_euler = (0, 0, s * math.radians(80))
                wing.location = c + Vector((0, s * mote * 0.5, mote * 0.55))
                P.apply_all(wing)
                P.assign(wing, mats["membrane"])
                B.part(wing, name)
            motes.append(name)
        info["motes"] = motes
        return B, info
    if "ribbon" in f:
        # tall drifting ribbon organism: column of flattened lobes
        n = 6
        prev = "pelvis"
        B.bone("pelvis", (0, 0, hov), (0, 0, hov + H / n), "root", W * 0.4)
        for k in range(n):
            z0 = hov + H * k / n
            z1 = hov + H * (k + 1) / n
            B.ellipsoid((0, 0, (z0 + z1) / 2), (L * 0.35 * (1 - 0.08 * k), W * 0.25, H / n * 0.7))
            if k:
                name = f"spine_{k:02d}"
                B.bone(name, (0, 0, z0), (0, 0, z1), prev, W * 0.4)
                prev = name
        info["chain"] = ["pelvis"] + [f"spine_{k:02d}" for k in range(1, n)]
        tend_root = Vector((0, 0, hov))
    else:
        # gas bladder / bell: big upper sac + lower body
        B.ellipsoid((0, 0, cz), (L * 0.45, W * 0.45, H * 0.38))
        B.ellipsoid((L * 0.1, 0, cz - H * 0.32), (L * 0.22, W * 0.25, H * 0.18))
        B.bone("pelvis", (0, 0, cz - H * 0.3), (0, 0, cz), "root", min(L, W) * 0.3)
        B.bone("spine_01", (0, 0, cz), (0, 0, cz + H * 0.35), "pelvis", min(L, W) * 0.4)
        info["chain"] = ["pelvis", "spine_01"]
        tend_root = Vector((0, 0, cz - H * 0.4))
        if "canopy" in f:
            dome = P.lathe("canopy", [(0.0, 0.0), (0.0, L * 0.55), (H * 0.12, L * 0.5), (H * 0.3, L * 0.32),
                                      (H * 0.4, 0.0)], 40, axis='Z')
            dome.scale = (1.0, W / max(L, 1e-3), 1.0)
            dome.location = (0, 0, cz + H * 0.05)
            P.apply_all(dome)
            P.shade_smooth_auto(dome, 60)
            P.assign(dome, mats["membrane"])
            B.part(dome, "spine_01")
        for k in range(f.get("glow_nodes", 0)):
            a = 2 * math.pi * k / max(1, f["glow_nodes"])
            B.part(shard((math.cos(a) * L * 0.3, math.sin(a) * W * 0.3, cz + H * 0.1),
                         (math.cos(a), math.sin(a), 0.6), H * 0.15, H * 0.03, mats["crystal"]), "spine_01")
    if "fins" in f:
        # fleshy undulating side lobes (cuttlefish-like), part of the skin
        for s in (1, -1):
            for k in range(3):
                x = L * (0.18 - 0.2 * k)
                B.ellipsoid((x, s * W * (0.44 + 0.03 * k), info["body_z"] - H * 0.05 * k),
                            (L * 0.16, W * 0.2, max(H * 0.035, res * 2.2)),
                            quat=Quaternion((1, 0, 0), s * math.radians(18)))
    # tendrils: tapered chains hanging below
    nt_ = f.get("tendrils", 0)
    info["tendrils"] = []
    if "belly_sac" in f:
        B.ellipsoid(tend_root + Vector((0, 0, H * 0.05)), (L * 0.2, W * 0.2, H * 0.15))
    for k in range(nt_):
        a = 2 * math.pi * k / nt_
        base = tend_root + Vector((math.cos(a) * W * 0.18, math.sin(a) * W * 0.18, 0))
        length = max(hov * 0.85, H * 0.3)
        prev = "pelvis"
        chain = []
        r = max(W * 0.04, res * 1.6)
        for j in range(3):
            p0 = base + Vector((0, 0, -length * j / 3))
            p1 = base + Vector((0, 0, -length * (j + 1) / 3))
            B.tube(p0, p1, r * (1 - 0.3 * j), r * (1 - 0.3 * (j + 1)) + res)
            name = f"tendril_{k}_{j}"
            B.bone(name, p0, p1, prev, r)
            chain.append(name)
            prev = name
        info["tendrils"].append(chain)
    return B, info


def plan_buried(sid, p, f, mats):
    L, W, H = p["L"], p["W"], p["H"]
    R = max(L, W) * 0.45
    res = max(L, H) / 80.0
    B = Body(res)
    zs = [-H * 0.1, H * 0.3, H * 0.55, H * 0.78, H * 0.95]
    rs = [R, R * 0.85, R * 0.72, R * 0.62, R * 0.55]
    names = ["pelvis", "spine_01", "spine_02", "head"]
    segs = f.get("segments", 0)
    for k in range(4):
        B.tube((0, 0, zs[k]), (0, 0, zs[k + 1]), rs[k], rs[k + 1])
        B.bone(names[k], (0, 0, zs[k]), (0, 0, zs[k + 1]), "root" if k == 0 else names[k - 1], rs[k], rs[k + 1])
    for k in range(segs):   # segment rings
        z = H * 0.9 * (k + 0.5) / max(1, segs)
        rr = R * (1.02 - 0.45 * z / H)
        tor = P.torus("ring", (0, 0, z), rr, rr * 0.1, 'Z', 40, 8)
        P.assign(tor, mats["chitin"])
        B.part(tor, names[min(3, int(z / H * 4))])
    info = dict(body_z=H * 0.5, rz=H * 0.5, ry=R, legs=[], buried=True, chain=names)
    if "maw" in f:
        top = H * 0.95
        lip = P.torus("lip", (0, 0, top), R * 0.5, R * 0.12, 'Z', 40, 10)
        P.assign(lip, mats["skin"])
        B.part(lip, "head")
        for k in range(14):
            a = 2 * math.pi * k / 14
            B.part(shard((math.cos(a) * R * 0.42, math.sin(a) * R * 0.42, top),
                         (-math.cos(a) * 0.6, -math.sin(a) * 0.6, 0.8), R * 0.28, R * 0.05, mats["ivory"], sides=5),
                   "head")
    for k in range(f.get("needle_ring", 0)):
        a = 2 * math.pi * k / f["needle_ring"]
        B.part(shard((math.cos(a) * R * 0.6, math.sin(a) * R * 0.6, H * 0.8),
                     (math.cos(a) * 0.55, math.sin(a) * 0.55, 0.85), H * 0.45, R * 0.06, mats["crystal"], sides=6),
               "head")
    if "shell_dome" in f:
        dome = P.lathe("shell", [(0.0, 0.0), (0.0, L * 0.5), (H * 0.25, L * 0.46), (H * 0.45, L * 0.3), (H * 0.55, 0.0)],
                       48, axis='Z')
        dome.scale = (1.0, W / max(L, 1e-3), 1.0)
        dome.location = (0, 0, -H * 0.05)
        P.apply_all(dome)
        # open the top so the maw shows
        P.boolean_cut(dome, P.cylinder_between("hole", (0, 0, H * 0.2), (0, 0, H * 0.8), R * 0.65, 32))
        P.shade_smooth_auto(dome, 50)
        P.assign(dome, mats["shell"])
        B.part(dome, "pelvis")
    return B, info


def plan_roller(sid, p, f, mats):
    """Rolling animal curled into a hoop, like a giant pill-isopod: a ring
    of overlapping armoured tergites (head and tail meet at the front),
    a fringe of tucked legs inside the hoop, crystal spines on the rim."""
    L, W, H = p["L"], p["W"], p["H"]
    res = H / 80.0
    B = Body(res)
    R = H * 0.36                      # hoop radius to the segment centres
    cz = H * 0.5
    nseg = 13
    th = W * 0.5                      # half thickness across the hoop
    rad = H * 0.13                    # radial half-depth of a segment
    # head at angle 0 (front, +X); tail tucks back under it at ~345 deg
    for k in range(nseg):
        t = k / (nseg - 1)
        ang = math.radians(8 + 337 * t)
        taper = 1.0 - 0.45 * t ** 1.6
        c = Vector((math.cos(ang) * R, 0, cz + math.sin(ang) * R))
        # local X -> hoop tangent, Z -> radial
        B.ellipsoid(c, (R * 0.27 * taper + res, th * taper, rad * taper), quat=Quaternion((0, 1, 0), -(ang + math.pi / 2)))
        # tucked legs: short pairs pointing to the hoop centre
        if 0 < k < nseg - 1:
            inward = (Vector((0, 0, cz)) - c).normalized()
            for sd in (1, -1):
                l0 = c + inward * rad * 0.6 + Vector((0, sd * th * 0.45, 0))
                l1 = l0 + inward * rad * 0.9 + Vector((0, sd * th * 0.15, 0))
                B.tube(l0, l1, max(th * 0.12, res * 1.3), max(th * 0.07, res))
    hd = Vector((math.cos(math.radians(8)) * R, 0, cz + math.sin(math.radians(8)) * R))
    B.bone("pelvis", (0, 0, cz), (R * 0.5, 0, cz), "root", R + rad)
    # overlapping chitin tergites over the outer rim (pill-bug armour)
    import bmesh
    for k in range(nseg - 1):
        t = k / (nseg - 1)
        taper = 1.0 - 0.45 * t ** 1.6
        a0 = math.radians(8 + 337 * t) - 0.2
        a1 = a0 + math.radians(337 / (nseg - 1)) + 0.12
        tor = P.torus("terg", (0, 0, cz), R, rad * taper * 1.08, 'Y', 96, 16)
        bm = bmesh.new()
        bm.from_mesh(tor.data)
        drop = []
        for v in bm.verts:
            rel = Vector((v.co.x, v.co.z - cz))
            ang = math.atan2(rel.y, rel.x) % (2 * math.pi)
            outward = rel.length - R
            if not (a0 <= ang <= a1 or a0 <= ang + 2 * math.pi <= a1) or outward < -rad * taper * 0.25:
                drop.append(v)
        bmesh.ops.delete(bm, geom=drop, context='VERTS')
        for v in bm.verts:
            v.co.y *= th / max(rad, 1e-4) * 1.02
        bm.to_mesh(tor.data)
        bm.free()
        so = tor.modifiers.new("so", 'SOLIDIFY')
        so.thickness = rad * 0.07
        so.offset = 1.0
        P.apply_all(tor)
        P.shade_smooth_auto(tor, 50)
        P.assign(tor, mats["chitin"])
        B.part(tor, "pelvis")
    for s_ in (1, -1):
        # no eyes (canon): sensory micro-spines swept back over the rim
        horn(B, "pelvis", [hd + Vector((rad * 0.9, s_ * th * 0.4, rad * 0.1)),
                           hd + Vector((rad * 1.3, s_ * th * 0.75, rad * 0.9)),
                           hd + Vector((rad * 0.7, s_ * th * 0.85, rad * 2.3))], rad * 0.05, mats["chitin"])
    ns = f.get("edge_spines", 8)
    for k in range(ns):
        ang = math.radians(20 + 320 * k / max(1, ns - 1))
        base = Vector((math.cos(ang) * (R + rad * 0.85), 0, cz + math.sin(ang) * (R + rad * 0.85)))
        B.part(shard(base, (math.cos(ang), 0, math.sin(ang)), H * 0.12, H * 0.022, mats["crystal"]), "pelvis")
    return B, dict(body_z=cz, rz=R + rad, ry=th, legs=[], roller=True)


# ─── Features on walkers ────────────────────────────────────────────

def add_features(B, info, p, f, mats):
    L, W, H = p["L"], p["W"], p["H"]
    bz, rz, ry = info["body_z"], info["rz"], info["ry"]
    xr, xf = info["xr"], info["xf"]
    hb, hn, rh = info["hb"], info["hn"], info["rh"]
    cr = mats["crystal"]

    def spine_bone(x):
        return "pelvis" if x < 0 else ("spine_01" if x < xf * 0.55 else "spine_02")

    def top_z(x):
        u = max(0.0, 1.0 - (x / (L * 0.45)) ** 2)
        return bz + rz * (0.75 + 0.2 * u)

    if "dorsal_plates" in f:
        n = f["dorsal_plates"]
        for i in range(n):
            x = xf * 0.8 - (xf * 0.8 - xr * 0.8) * i / max(1, n - 1)
            h = H * (0.1 + 0.1 * math.sin(math.pi * (i + 0.5) / n))
            B.part(shard((x, 0, top_z(x) - h * 0.15), (0.15, 0, 1), h, h * 0.35, cr, sides=6, flat=0.3), spine_bone(x))
    if "vanes" in f:
        n = f["vanes"]
        for i in range(n):
            x = xf * 0.7 - (xf * 0.7 - xr * 0.7) * i / max(1, n - 1)
            B.part(shard((x, 0, top_z(x) - 0.02 * H), (-0.35, 0, 1), H * 0.3, H * 0.09, cr, sides=4, flat=0.15),
                   spine_bone(x))
    if "glow_nodes" in f:
        n = f["glow_nodes"]
        for i in range(n):
            x = xf * 0.75 - (xf * 0.75 - xr * 0.75) * i / max(1, n - 1)
            cluster(B, spine_bone(x), (x, 0, top_z(x)), (0, 0, 1), min(W, H) * 0.12, cr, n=3, seed=i)
    if "thorn_ring" in f:
        n = f["thorn_ring"]
        for i in range(n):
            a = 2 * math.pi * i / n
            base = Vector((math.cos(a) * L * 0.22, math.sin(a) * ry * 0.9, bz + rz * 0.35))
            B.part(shard(base, (math.cos(a) * 0.5, math.sin(a), 0.8), H * 0.18, H * 0.025, cr, sides=5),
                   spine_bone(base.x))
    if "mantle_plates" in f:
        n = f["mantle_plates"]
        for i in range(n):
            x = xf * 0.9 - (xf * 0.9 - xr) * i / max(1, n - 1)
            pl = P.lathe("plate", [(0.0, 0.0), (0.0, ry * 1.05), (rz * 0.35, ry * 0.85), (rz * 0.6, ry * 0.4),
                                   (rz * 0.68, 0.0)], 32, axis='Z')
            pl.scale = ((xf - xr) / n * 0.75 / max(ry, 1e-4), 1.0, 1.0)
            pl.location = (x, 0, bz + rz * 0.35)
            P.apply_all(pl)
            P.shade_smooth_auto(pl, 50)
            P.assign(pl, mats["chitin"])
            B.part(pl, spine_bone(x))
    if "shell_dome" in f:
        # carapace: a high dome that swallows the whole torso (only head,
        # tail and legs show), skirted a little below the body's equator
        dome = P.lathe("shell", [(0.0, 0.0), (0.0, L * 0.42), (rz * 0.6, L * 0.41), (rz * 1.4, L * 0.33),
                                 (rz * 2.0, L * 0.18), (rz * 2.25, 0.0)], 48, axis='Z')
        dome.scale = (1.0, (ry * 1.45) / (L * 0.42), 1.0)
        dome.location = (-L * 0.03, 0, bz - rz * 0.5)
        P.apply_all(dome)
        P.shade_smooth_auto(dome, 50)
        P.assign(dome, mats["shell"])
        B.part(dome, "spine_01")
    if "horn" in f:
        pts = [hb + Vector((rh * 0.6, 0, rh * 0.6)), hb + Vector((rh * 1.0, 0, rh * 1.6)), hb + Vector((rh * 1.2, 0, rh * 2.6)),
               hb + Vector((rh * 1.6, 0, rh * 3.4))]
        horn(B, "head", pts, rh * 0.28, cr)
    if "side_horns" in f:
        for s in (1, -1):
            pts = [hb + Vector((0, s * rh * 0.6, rh * 0.5)), hb + Vector((-rh * 0.1, s * rh * 1.6, rh * 0.6)),
                   hb + Vector((rh * 0.3, s * rh * 2.4, rh * 1.0)), hb + Vector((rh * 0.8, s * rh * 2.6, rh * 1.6))]
            horn(B, "head", pts, rh * 0.3, mats["ivory"])
    if "tusks" in f:
        for s in (1, -1):
            b0 = hb.lerp(hn, 0.65) + Vector((0, s * rh * 0.35, -rh * 0.15))
            pts = [b0, b0 + Vector((rh * 0.4, s * rh * 0.15, -rh * 0.1)), b0 + Vector((rh * 0.75, s * rh * 0.25, rh * 0.25)),
                   b0 + Vector((rh * 0.85, s * rh * 0.2, rh * 0.6))]
            horn(B, "head", pts, rh * 0.11, mats["ivory"])
    if "antlers" in f:
        for s in (1, -1):
            b0 = hb + Vector((-rh * 0.1, s * rh * 0.45, rh * 0.7))
            main = [b0, b0 + Vector((-rh * 0.3, s * rh * 0.6, rh * 1.2)), b0 + Vector((-rh * 0.2, s * rh * 1.2, rh * 2.3)),
                    b0 + Vector((rh * 0.2, s * rh * 1.5, rh * 3.2))]
            horn(B, "head", main, rh * 0.12, cr)
            for k, t in enumerate((0.35, 0.6, 0.85)):
                a = main[1].lerp(main[2], t) if t < 0.7 else main[2].lerp(main[3], (t - 0.6) / 0.4)
                horn(B, "head", [a, a + Vector((rh * 0.6, s * rh * 0.15, rh * 0.5)),
                                 a + Vector((rh * 0.9, s * rh * 0.2, rh * 1.0))], rh * 0.06, cr)
    if "mane_spikes" in f:
        n = f["mane_spikes"]
        for i in range(n):
            a = math.pi * (i / max(1, n - 1)) - math.pi * 0.5
            nb = Vector((xf * 0.95, 0, bz + rz * 0.35)).lerp(hb, 0.35)
            base = nb + Vector((0, math.sin(a) * rz * 0.5, math.cos(a) * rz * 0.45))
            B.part(shard(base, (-0.4, math.sin(a) * 0.7, math.cos(a)), H * 0.22, H * 0.03, cr, sides=5), "neck")
    if "hook_jaw" in f:
        jb = hb + Vector((rh * 0.2, 0, -rh * 0.45))
        pts = [jb, jb.lerp(hn, 0.5) + Vector((0, 0, -rh * 0.35)), hn + Vector((rh * 0.15, 0, -rh * 0.4)),
               hn + Vector((rh * 0.35, 0, -rh * 0.05))]
        for s in (1, -1):
            horn(B, "jaw", [v + Vector((0, s * rh * 0.25, 0)) for v in pts], rh * 0.16, mats["chitin"])
    if "faceplate" in f:
        fp = P.lathe("face", [(0.0, 0.0), (0.0, rh * 0.85), (rh * 0.2, rh * 0.7), (rh * 0.3, 0.0)], 6, axis='Z')
        fp.scale = (1.0, 1.0, 1.0)
        _orient(fp, hb + Vector((rh * 0.75, 0, rh * 0.25)), (1, 0, 0.35))
        P.shade_flat(fp)
        P.assign(fp, cr)
        B.part(fp, "head")
    if "chest_plate" in f:
        cp = P.lathe("chest", [(0.0, 0.0), (0.0, rz * 0.8), (rz * 0.18, rz * 0.7), (rz * 0.25, 0.0)], 8, axis='Z')
        cp.scale = (1.0, 1.0, 1.0)
        _orient(cp, (xf * 0.95 + rz * 0.35, 0, bz - rz * 0.05), (1, 0, -0.2))
        P.shade_flat(cp)
        P.assign(cp, mats["chitin"])
        B.part(cp, "spine_02")
    if "collar_rings" in f:
        for i in range(f["collar_rings"]):
            c = Vector((xf * 0.95, 0, bz + rz * 0.3)).lerp(hb, 0.2 + 0.2 * i)
            ring = P.torus("collar", (0, 0, 0), rz * (0.62 - 0.05 * i), rz * 0.07, 'Z', 40, 8)
            _orient(ring, c, (hb - Vector((xf, 0, bz))).normalized())
            P.shade_smooth_auto(ring, 60)
            P.assign(ring, mats["chitin"])
            B.part(ring, "neck")
    if "drill" in f:
        d = P.lathe("drill", [(0.0, 0.0), (0.0, rh * 0.95), (rh * 2.2, 0.0)], 24, axis='Z')
        _orient(d, hn - Vector((rh * 0.4, 0, 0)), (1, 0, -0.1))
        P.shade_smooth_auto(d, 40)
        P.assign(d, mats["chitin"])
        B.part(d, "head")
        hel = [hn - Vector((rh * 0.4, 0, 0)) + Vector((rh * 2.2 * t, math.cos(t * 18) * rh * 0.95 * (1 - t),
                                                            math.sin(t * 18) * rh * 0.95 * (1 - t))) for t in
               [i / 60 for i in range(61)]]
        h = P.tube_path("flute", hel, rh * 0.07, 6)
        P.assign(h, mats["chitin"])
        B.part(h, "head")
    if "wing_flaps" in f:
        for s in (1, -1):
            w = P.profile_slab("wing", [(0.0, 0.0), (L * 0.2, H * 0.05), (L * 0.05, H * 0.08), (-L * 0.35, H * 0.06),
                                        (-L * 0.2, -H * 0.02)], lambda x, z: max(L * 0.004, 0.002), cuts=2)
            w.rotation_euler = (s * math.radians(80), 0, 0)
            w.location = (xf * 0.6, s * ry * 0.9, bz + rz * 0.3)
            P.apply_all(w)
            P.assign(w, mats["membrane"])
            B.part(w, "spine_02")
    if "fins" in f:
        for s in (1, -1):
            w = P.profile_slab("fin", [(0.0, 0.0), (L * 0.15, H * 0.02), (L * 0.05, H * 0.06), (-L * 0.25, H * 0.04)],
                               lambda x, z: max(L * 0.004, 0.002), cuts=2)
            w.rotation_euler = (s * math.radians(75), 0, 0)
            w.location = (0, s * ry * 0.95, bz)
            P.apply_all(w)
            P.assign(w, mats["membrane"])
            B.part(w, "spine_01")


# ─── Skin weights ───────────────────────────────────────────────────

def skin_weights(obj, bones):
    """Smooth weights from distance to each bone capsule, then blend
    across joints with the parent / nearest child."""
    V = np.empty(len(obj.data.vertices) * 3)
    obj.data.vertices.foreach_get("co", V)
    V = V.reshape(-1, 3)
    names = [b[0] for b in bones]
    heads = np.array([b[1][:] for b in bones])
    tails = np.array([b[2][:] for b in bones])
    rh_ = np.array([b[4] for b in bones])
    rt_ = np.array([b[5] for b in bones])
    parent = {b[0]: b[3] for b in bones}
    children = {}
    for b in bones:
        children.setdefault(b[3], []).append(b[0])
    nb = len(bones)
    score = np.empty((len(V), nb))
    tpar = np.empty((len(V), nb))
    for i in range(nb):
        d = tails[i] - heads[i]
        ll = max(float(d @ d), 1e-12)
        t = np.clip(((V - heads[i]) @ d) / ll, 0.0, 1.0)
        c = heads[i] + t[:, None] * d
        dist = np.linalg.norm(V - c, axis=1)
        score[:, i] = dist - (rh_[i] + (rt_[i] - rh_[i]) * t)
        tpar[:, i] = t
    prim = np.argmin(score, axis=1)
    groups = {n: obj.vertex_groups.new(name=n) for n in names}
    idx = {n: i for i, n in enumerate(names)}
    blend = 0.3
    for vi in range(len(V)):
        b = prim[vi]
        t = tpar[vi, b]
        w = {names[b]: 1.0}
        par = parent.get(names[b])
        if t < blend and par in idx:
            k = 0.5 * (1.0 - t / blend)
            w[par] = k
            w[names[b]] = 1.0 - k
        kids = [c for c in children.get(names[b], []) if c in idx]
        if t > 1.0 - blend and kids:
            ci = min(kids, key=lambda c: score[vi, idx[c]])
            k = 0.5 * (t - (1.0 - blend)) / blend
            w[ci] = w.get(ci, 0.0) + k
            w[names[b]] = w[names[b]] - k
        for n, val in w.items():
            if val > 1e-4:
                groups[n].add([vi], val, 'REPLACE')


def rigid_weight(obj, bone):
    g = obj.vertex_groups.new(name=bone)
    g.add(list(range(len(obj.data.vertices))), 1.0, 'REPLACE')


# ─── Armature ───────────────────────────────────────────────────────

def build_armature(token, bones):
    arm_data = bpy.data.armatures.new(f"SK_{token}_Skel")
    arm = bpy.data.objects.new(f"SK_{token}_Armature", arm_data)
    bpy.context.collection.objects.link(arm)
    for o in bpy.context.scene.objects:
        o.select_set(False)
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm_data.edit_bones
    root = eb.new("root")
    root.head = (0, 0, 0)
    root.tail = (0, max(0.05, bones[0][4]), 0)
    for name, h, t, par, _r0, _r1 in bones:
        b = eb.new(name)
        b.head = h
        if (t - h).length < 1e-4:
            t = h + Vector((0, 0, 1e-3))
        b.tail = t
        d = (t - h).normalized()
        # Roll convention (the anims rely on it):
        #  legs + near-vertical bones: local Z -> world +X, so +X-rotation
        #    swings the tip forward and Z-rotation lifts it sideways;
        #  everything else: local Z -> world up, so +X-rotation pitches
        #    the tip up and Z-rotation yaws it.
        b.align_roll(Vector((1, 0, 0)) if name.startswith("leg") or abs(d.z) > 0.95 else Vector((0, 0, 1)))
        b.parent = eb[par] if par in eb else root
    bpy.ops.object.mode_set(mode='OBJECT')
    return arm


# ─── Animation ──────────────────────────────────────────────────────

def _new_action(arm, name, frames):
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    if arm.animation_data is None:
        arm.animation_data_create()
    arm.animation_data.action = act
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = 1, frames
    for pb in arm.pose.bones:
        pb.rotation_mode = 'XYZ'
        pb.rotation_euler = (0, 0, 0)
        pb.location = (0, 0, 0)
        pb.scale = (1, 1, 1)
    return act


def _k(arm, bone, f, rot=None, loc=None):
    if bone not in arm.pose.bones:
        return
    pb = arm.pose.bones[bone]
    if rot is not None:
        pb.rotation_euler = rot
        pb.keyframe_insert("rotation_euler", frame=f)
    if loc is not None:
        pb.location = loc
        pb.keyframe_insert("location", frame=f)


def _phases(legs, run):
    """Per-leg phase offset (0..1) for the gait pattern."""
    n = len(legs)
    out = []
    if n == 3:
        return [0.0, 1 / 3, 2 / 3]
    if n == 4:
        for lg in legs:
            left = lg["side"] > 0
            if run:     # trot: diagonals together
                out.append(0.0 if (lg["front"] == left) else 0.5)
            else:       # lateral sequence walk: LH, LF, RH, RF
                base = 0.0 if left else 0.5
                out.append(base + (0.25 if lg["front"] else 0.0))
        return out
    # 6 / 8 legs: alternating tripods / tetrapods with a slight wave
    xs = sorted({round(lg["x"], 5) for lg in legs}, reverse=True)
    for lg in legs:
        row = xs.index(round(lg["x"], 5))
        grp = (row + (0 if lg["side"] > 0 else 1)) % 2
        out.append(grp * 0.5 + row * 0.04)
    return out


def anim_walker(arm, info, p, name, cycle, run):
    _new_action(arm, name, cycle + 1)
    legs = info["legs"]
    ph = _phases(legs, run)
    duty = 0.45 if run else 0.62
    A = 0.42 if run else 0.3
    Bk = 1.0 if run else 0.75
    H = p["H"]
    for fr in range(1, cycle + 2):
        u = (fr - 1) / cycle
        for lg, phi in zip(legs, ph):
            q = (u + phi) % 1.0
            if q < duty:
                s = q / duty
                swing, bend = A * (1 - 2 * s), 0.0
                push = max(0.0, s - 0.7) / 0.3
            else:
                s = (q - duty) / (1 - duty)
                swing = -A + 2 * A * (0.5 - 0.5 * math.cos(math.pi * s))
                bend = Bk * math.sin(math.pi * s)
                push = 0.0
            a, b, c = lg["names"]
            if lg["splay"]:
                sd = 1.0 if lg["side"] > 0 else -1.0
                _k(arm, a, fr, rot=(swing * 0.9, 0, sd * 0.5 * bend))
                _k(arm, b, fr, rot=(0, 0, sd * 0.3 * bend))
                _k(arm, c, fr, rot=(0, 0, sd * 0.2 * bend))
            elif lg["front"]:
                _k(arm, a, fr, rot=(swing, 0, 0))
                _k(arm, b, fr, rot=(0.25 * bend, 0, 0))
                _k(arm, c, fr, rot=(-1.3 * bend - 0.35 * push, 0, 0))
            else:
                _k(arm, a, fr, rot=(swing * 0.9, 0, 0))
                _k(arm, b, fr, rot=(-0.7 * bend, 0, 0))
                _k(arm, c, fr, rot=(1.1 * bend + 0.3 * push, 0, 0))
        t = 2 * math.pi * u
        bob = (0.035 if run else 0.015) * (H - p.get("leg_h", 0))
        _k(arm, "pelvis", fr, loc=(0, 0, -abs(math.cos(t)) * bob + bob * 0.5),
           rot=(0, math.sin(t) * (0.05 if run else 0.025), 0))
        _k(arm, "spine_01", fr, rot=(math.sin(2 * t) * (0.04 if run else 0.015), 0, math.sin(t) * 0.03))
        _k(arm, "spine_02", fr, rot=(-math.sin(2 * t) * (0.03 if run else 0.01), 0, -math.sin(t) * 0.02))
        _k(arm, "neck", fr, rot=(math.sin(2 * t + 0.6) * (0.06 if run else 0.03), 0, 0))
        _k(arm, "head", fr, rot=(-math.sin(2 * t + 0.6) * (0.05 if run else 0.025), 0, math.sin(t) * 0.03))
        for k, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            _k(arm, tb, fr, rot=(math.sin(2 * t - k * 0.8) * 0.06, 0, math.sin(t - k * 0.9) * (0.18 if run else 0.12)))
        _k(arm, "jaw", fr, rot=(-abs(math.sin(t)) * (0.08 if run else 0.02), 0, 0))


def anim_idle_walker(arm, info, p):
    _new_action(arm, "A_Idle", 97)
    H = p["H"]
    for fr in range(1, 98, 2):
        t = 2 * math.pi * (fr - 1) / 96
        _k(arm, "pelvis", fr, loc=(0, 0, math.sin(2 * t) * H * 0.004))
        _k(arm, "spine_02", fr, rot=(math.sin(2 * t) * 0.015, 0, 0))
        _k(arm, "neck", fr, rot=(math.sin(t) * 0.05 - 0.03, 0, math.sin(t + 0.5) * 0.12))
        _k(arm, "head", fr, rot=(math.sin(t * 2 + 1.0) * 0.04, 0, math.sin(t) * 0.2))
        _k(arm, "jaw", fr, rot=(-max(0.0, math.sin(t * 3)) * 0.04, 0, 0))
        for k, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            _k(arm, tb, fr, rot=(0, 0, math.sin(t - k * 0.7) * 0.1))


def anim_death_walker(arm, info, p):
    _new_action(arm, "A_Death", 41)
    bz, ry = info["body_z"], info["ry"]
    drop = max(0.0, bz - ry * 0.95)
    keys = [(1, 0.0), (10, 0.25), (20, 0.85), (26, 1.0), (32, 0.97), (41, 1.0)]
    for fr, s in keys:
        _k(arm, "pelvis", fr, rot=(0, 1.35 * s, 0), loc=(0, 0, -drop * s))
        _k(arm, "spine_01", fr, rot=(0, 0.1 * s, 0.05 * s))
        _k(arm, "neck", fr, rot=(-0.5 * s, 0, 0.3 * s))
        _k(arm, "head", fr, rot=(-0.4 * s, 0, 0.2 * s))
        _k(arm, "jaw", fr, rot=(-0.25 * s, 0, 0))
        for lg in info["legs"]:
            a, b, c = lg["names"]
            if lg["splay"]:   # curl up and under
                sd = 1.0 if lg["side"] > 0 else -1.0
                _k(arm, a, fr, rot=(0, 0, sd * 0.5 * s))
                _k(arm, b, fr, rot=(0, 0, -sd * 1.2 * s))
                _k(arm, c, fr, rot=(0, 0, -sd * 0.6 * s))
            else:
                k = 1.0 if lg["front"] else -1.0
                _k(arm, a, fr, rot=(0.35 * k * s, 0, 0))
                _k(arm, b, fr, rot=(-0.6 * k * s, 0, 0))
                _k(arm, c, fr, rot=(-0.4 * k * s, 0, 0))
        for kk, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            _k(arm, tb, fr, rot=(-0.15 * s, 0, 0.1 * s))


def anim_other(arm, info, p, name, cycle, speed, death=False):
    """Floaters, swarms, buried columns, the roller."""
    H = p["H"]
    frames = 41 if death else cycle + 1
    _new_action(arm, name, frames)
    for fr in range(1, frames + 1):
        u = (fr - 1) / max(1, (frames - 1) if death else cycle)
        t = 2 * math.pi * u
        s = min(1.0, u * 1.6) if death else 0.0
        if info.get("roller"):
            if death:
                _k(arm, "pelvis", fr, rot=(0, 1.45 * s, 0), loc=(0, 0, -H * 0.3 * s))
            elif name == "A_Idle":
                _k(arm, "pelvis", fr, rot=(math.sin(t) * 0.08, 0, 0))
            else:   # whole revolutions per cycle so the loop is seamless
                _k(arm, "pelvis", fr, rot=(-t * (1 if speed < 1.5 else 2), 0, 0))
        elif info.get("buried"):
            ch = info["chain"]
            amp = 0.06 * speed
            for k, bname in enumerate(ch):
                if death:
                    _k(arm, bname, fr, rot=(0.35 * s * (k > 0), 0, 0.1 * s), loc=(0, -H * 0.25 * s, 0) if k == 0 else None)
                else:
                    _k(arm, bname, fr, rot=(math.sin(t - k * 0.9) * amp, 0, math.cos(t - k * 0.7) * amp))
        elif "motes" in info:
            for k, m in enumerate(info["motes"]):
                if death:
                    pb = arm.pose.bones[m]
                    z0 = pb.bone.head_local.z
                    # bone-local axes: mote bones point +X with Z up -> local Z is world up
                    _k(arm, m, fr, loc=(0, 0, -(z0 - 0.02) * s), rot=(0, 0, 1.2 * s))
                else:
                    a = t + k * 0.7
                    r = p["L"] * 0.06 * speed
                    _k(arm, m, fr, loc=(math.cos(a) * r, math.sin(2 * a) * r * 0.6, math.sin(a) * r),
                       rot=(0, 0, math.sin(a) * 0.4))
        else:
            hov = p.get("hover", 0.3)
            if death:
                _k(arm, "pelvis", fr, loc=(0, 0, -hov * s), rot=(0.6 * s, 0, 0))
            else:
                _k(arm, "pelvis", fr, loc=(0, 0, math.sin(t) * H * 0.05 * speed),
                   rot=(math.sin(t) * 0.05 * speed, 0, math.sin(t * 0.5) * 0.05))
            for k, bname in enumerate(info.get("chain", [])[1:]):
                _k(arm, bname, fr, rot=(math.sin(t - k * 0.8) * 0.08 * speed, 0, math.cos(t - k) * 0.06 * speed))
            for j, chain in enumerate(info.get("tendrils", [])):
                for k, bname in enumerate(chain):
                    amp = (0.5 if death else 0.12 * speed)
                    _k(arm, bname, fr, rot=(math.sin(t - k * 0.9 + j) * amp * (1 - s * 0.5),
                                            0, math.cos(t - k * 0.8 + j * 1.3) * amp))


# ─── Build one species ──────────────────────────────────────────────

# ─── Per-species plug-ins ────────────────────────────────────────────
# Body plans that don't fit the four archetypes live in their own modules
# (qr_creature_plans_*.py). Each module has register(K) where K is this
# module; it fills:
#   K.CUSTOM_PLANS[sid]  = fn(sid, p, f, mats, K) -> (Body, info)
#   K.FEATURE_HOOKS[sid] = fn(B, info, p, f, mats, K)   (after add_features)
# info may carry "animate": fn(arm, info, p, K) to replace the stock anims.
CUSTOM_PLANS = {}
FEATURE_HOOKS = {}
_PLUGINS_LOADED = []


def _load_plugins():
    if _PLUGINS_LOADED:
        return
    import glob
    import importlib
    here = os.path.dirname(os.path.abspath(__file__))
    K = sys.modules[__name__]
    for path in sorted(glob.glob(os.path.join(here, "qr_creature_plans_*.py"))):
        try:   # one broken plug-in must not take the whole batch down
            mod = importlib.import_module(os.path.splitext(os.path.basename(path))[0])
            mod.register(K)
        except Exception:
            import traceback
            traceback.print_exc()
            print(f"[photoreal creatures] plug-in FAILED: {os.path.basename(path)}")
    _PLUGINS_LOADED.append(True)


# Elites (VB s7): same body, altered proportion / accent / material --
# "rather than a cheap colour swap". Built from their base species.
ELITES = {
    "ANI_PILLARBACK_TITAN": dict(base="ANI_PILLARBACK_HAULER", over=dict(H=5.6, L=7.4, W=2.9, leg_h=2.8),
                                 design=dict(back=(0.09, 0.085, 0.08), glow=(1.0, 0.62, 0.22),
                                             cue="taller column stacks; dorsal cavities glow amber (biotic heat)",
                                             feats_add=["cavity_glow"])),
    "ANI_RIDGE_COURSER_STORMLINE": dict(base="ANI_RIDGE_COURSER", over=dict(L=2.9),
                                        design=dict(back=(0.42, 0.41, 0.4), belly=(0.14, 0.13, 0.13),
                                                    cue="longer vane tail, stiff outriggers, bright pale vane edges",
                                                    feats_add=["long_vane_tail"])),
    "ANI_VAULTBACK_DRAY_BASTION": dict(base="ANI_VAULTBACK_DRAY", over=dict(W=2.7, L=5.4),
                                       design=dict(back=(0.16, 0.15, 0.15), belly=(0.3, 0.2, 0.13),
                                                   cue="deeper dorsal vaults, heavier armour folds, broader stance",
                                                   feats_add=["armor_folds"])),
    "PRD_SUTURE_WISP_PRIME": dict(base="PRD_SUTURE_WISP", over=dict(H=3.2, W=0.4, L=0.85),
                                  design=dict(cue="denser ribbon body, harder violet refraction, aggressive filament tail",
                                              feats_add=["dense_ribbon"])),
    "PRD_VANE_RIPPERS_GALEPACK": dict(base="PRD_VANE_RIPPERS", over=dict(L=1.45),
                                      design=dict(back=(0.22, 0.22, 0.23), cue="larger vanes with pale edges",
                                                  feats_add=["big_vanes"])),
    "PRD_TRENCH_DIGGERS_SAPPER": dict(base="PRD_TRENCH_DIGGERS", over=dict(L=3.0, W=1.05, H=1.15),
                                      design=dict(back=(0.16, 0.08, 0.06), crystal=("goethite",), cue="larger tooth collars, rust-red reinforced head plates",
                                                  feats_add=["head_plates", "big_collar"])),
}


def species(sid):
    """Merged spec for a species or elite: SPECIES row (+ elite base) with
    the DESIGN overrides applied. Returns (p, design)."""
    if sid in ELITES:
        e = ELITES[sid]
        p0, d0 = species(e["base"])
        p = dict(p0, **e.get("over", {}))
        d = dict(d0)
        ed = dict(e.get("design", {}))
        d["feats_add"] = list(d0.get("feats_add", [])) + ed.pop("feats_add", [])
        d.update(ed)
        return p, d
    d = DESIGN.get(sid, {})
    p = dict(SPECIES[sid], **d.get("over", {}))
    feats = [x for x in p.get("feats", []) if x.partition(":")[0] not in d.get("feats_drop", [])]
    p["feats"] = feats + list(d.get("feats_add", []))
    return p, d


def all_ids():
    return list(SPECIES) + list(ELITES)


def design_mat(spec, key):
    """DESIGN material spec -> material (see the DESIGN legend)."""
    kind = spec[0]
    if kind == "opal":
        return R.opal(key, spec[1], rough=spec[2] if len(spec) > 2 else 0.32)
    if kind == "ceramic":
        return R.ceramic_plate(key, spec[1])
    if kind == "chitin":   # silicified cuticle: dark opal, optional goethite rims
        m = R.opal("Chitin" + key, spec[1], rough=0.38, coat=R.S2, edge=0.15,
                   milk=tuple(min(1.0, c * 1.6 + 0.05) for c in spec[1]))
        if len(spec) > 2 and spec[2]:
            R.rust_edges(m)
        return m
    if kind == "scuffed":  # sand-abraded dark opal: matte faces, bright worn edges
        m = R.opal("Scuffed" + key, spec[1], rough=0.62, coat=(0.15, 0.3), edge=0.0, sparkle_m=0.0)
        return R.thin_edges(m, (0.62, 0.6, 0.57), amount=0.8, lo=0.5, hi=0.56)
    if kind == "magnetite":
        return R.magnetite(key, spec[1] if len(spec) > 1 else (0.1, 0.1, 0.11))
    if kind == "goethite":
        return R.goethite(key)
    if kind in ("pyrite", "greigite"):
        return R.iron_sulfide(key, kind)
    if kind == "obsidian":
        return R.obsidian(key)
    if kind == "smoked":
        return R.smoked_glass(key)
    if kind == "glow":
        return R.biolum(key, spec[1])
    if kind == "guanine":
        return R.guanine_sheen(key, spec[1])
    if kind == "membrane":
        return R.membrane(key, spec[1], vein_glow=spec[2] if len(spec) > 2 else None)
    raise KeyError(spec)


def build(sid, p, d=None):
    _reset()
    _load_plugins()
    d = d if d is not None else species(sid)[1]
    f = _feats(p)
    arch = p["arch"]
    L, W, H = p["L"], p["W"], p["H"]
    rnd = random.Random(sid)
    # Hide palette: the bible's (sRGB), lightly varied, capped at a real
    # skin albedo; fall back to the SPECIES table colour.
    src = d.get("back") or p["body"][0]
    back = _hide_rgb(tuple(min(1.0, c * (0.95 + 0.08 * rnd.random())) for c in src), cap=0.72, sat=1.05)
    belly = d.get("belly") or tuple(min(1.0, c * 0.6 + w * 0.4) for c, w in zip(back, (0.86, 0.8, 0.7)))
    belly = _hide_rgb(belly, cap=0.78, sat=1.0)
    face_tint = tuple(min(1.0, c * 1.12 + 0.03) for c in back)
    mats = {
        "crystal": design_mat(d.get("crystal", ("opal", (0.86, 0.82, 0.72))), "Cue_" + sid),
        "chitin": design_mat(d.get("chitin", ("chitin", tuple(c * 0.55 for c in back))), "Chitin_" + sid),
        "shell": design_mat(d.get("shell", ("ceramic", tuple(c * 1.1 for c in back))), "Shell_" + sid),
        "membrane": design_mat(d.get("membrane", ("membrane", belly)), "Membrane_" + sid),
        "ivory": design_mat(d.get("ivory", ("opal", (0.86, 0.82, 0.72))), "Bone_" + sid),
        "face": design_mat(d["faceplate"], "Face_" + sid) if "faceplate" in d else R.ceramic_plate(
            "Face_" + sid, face_tint, coat=(0.12, 0.35)),
        "slit": R.wet_interior("Slit_" + sid, (0.06, 0.035, 0.035)),
        "interior": R.wet_interior("Maw_" + sid),
        "eye": hard_mat("eye"),
    }
    if d.get("glow"):
        mats["glow"] = design_mat(("glow", d["glow"]), "Glow_" + sid)
    if d.get("guanine"):
        mats["guanine"] = design_mat(("guanine", d["guanine"]), "Sheen_" + sid)
    mats["skin"] = P.flat_material("SkinPlaceholder", (0.5, 0.4, 0.3))
    custom = CUSTOM_PLANS.get(sid) or (CUSTOM_PLANS.get(ELITES[sid]["base"]) if sid in ELITES else None)
    if custom:
        B, info = custom(sid, p, f, mats, sys.modules[__name__])
    elif arch == "walker":
        B, info = plan_walker(sid, p, f, mats)
    elif arch == "floater":
        B, info = plan_floater(sid, p, f, mats)
    elif arch == "buried":
        B, info = plan_buried(sid, p, f, mats)
    else:
        B, info = plan_roller(sid, p, f, mats)
    bz, rz, ry = info["body_z"], info["rz"], info["ry"]
    sk = d.get("skin", {})
    skin = skin_mat(f"Skin_{sid}", back, belly, bz - rz, bz + rz * 0.8, L, ry, stripe="dorsal_stripe" in f,
                    wet=arch in ("buried", "floater") or bool(sk.get("teal")),
                    stain=sk.get("stain"))
    # matte pebble-grain body (cue rule): a thin cuticle sheen + seam glints
    R.glaze(skin, sk.get("coat", (0.1, 0.3)))
    R.sparkle(skin, cell_m=min(max(L * 0.0025, 0.0015), 0.012), density=0.05, gloss=0.5, strength=0.12)
    if sk.get("iron"):
        R.iron_flecks(skin, cell_m=min(max(L * 0.004, 0.002), 0.02), density=0.06)
    for o, _b in B.parts:          # parts assigned before the skin existed
        if o.data.materials and o.data.materials[0] is mats["skin"]:
            P.assign(o, skin)
    if arch == "walker" and not custom:
        add_features(B, info, p, f, mats)
    hook = FEATURE_HOOKS.get(sid) or (FEATURE_HOOKS.get(ELITES[sid]["base"]) if sid in ELITES else None)
    if hook:
        hook(B, info, p, f, mats, sys.modules[__name__])
    big = max(L, H)
    target = 16000 if big > 2.5 else (10000 if big > 0.8 else 6000)
    body = B.build_mesh(f"SK_{sid}", target, lump=rz * 0.03, lump_scale=max(L, H) * 0.12)
    P.assign(body, skin)
    skin_weights(body, B.bones)
    for o, bone in B.parts:
        P.apply_all(o)
        rigid_weight(o, bone)
    obj = P.join([body] + [o for o, _b in B.parts], f"SK_{sid}")
    obj.name = f"SK_{sid}"
    arm = build_armature(sid, B.bones)
    return obj, arm, info


def animate(arm, info, p):
    g = p.get("gait", 1.0)
    if info.get("animate"):
        info["animate"](arm, info, p, sys.modules[__name__])
    elif p["arch"] == "walker" and info["legs"]:
        anim_idle_walker(arm, info, p)
        anim_walker(arm, info, p, "A_Walk", max(16, int(round(36 / g))), run=False)
        anim_walker(arm, info, p, "A_Run", max(10, int(round(20 / g))), run=True)
        anim_death_walker(arm, info, p)
    else:
        anim_other(arm, info, p, "A_Idle", 96, 0.6)
        anim_other(arm, info, p, "A_Walk", max(16, int(round(40 / g))), 1.0)
        anim_other(arm, info, p, "A_Run", max(10, int(round(24 / g))), 1.7)
        anim_other(arm, info, p, "A_Death", 40, 1.0, death=True)
    for pb in arm.pose.bones:
        pb.rotation_euler = (0, 0, 0)
        pb.location = (0, 0, 0)
    arm.animation_data.action = bpy.data.actions.get("A_Idle")


def _preview(objs, name, view=(0.6, -1.0, 0.45)):
    if PREVIEW_DIR:
        P.render_preview(objs, os.path.join(PREVIEW_DIR, name + ".png"), view=view, samples=24)


def _record_skeletal(sid, slots, obj):
    mn, mx = P.bounds([obj])
    P.record(f"SK_{sid}", {
        "folder": RIG_FOLDER, "bucket": P.FOLDER_TO_BUCKET[RIG_FOLDER], "slots": slots,
        "source": "Modelled + rigged + animated in " + SRC + "; ambientCG / Poly Haven CC0 scanned finishes",
        "size_cm": [round((mx[i] - mn[i]) * 100, 1) for i in range(3)], "sockets": [],
        "skeletal": True, "ue_path": f"{UE_RIG_DEST}/{sid}", "kind": "creature",
    })


def gen(sid):
    p, d = species(sid)
    print(f"[photoreal creatures] {sid}")
    obj, arm, info = build(sid, p, d)
    if os.environ.get("QR_PREVIEW_ONLY"):
        _preview([obj], f"SK_{sid}")
        if os.environ.get("QR_PREVIEW_ANIM"):
            obj.parent = arm
            mod = obj.modifiers.new("Armature", 'ARMATURE')
            mod.object = arm
            animate(arm, info, p)
            arm.animation_data.action = bpy.data.actions["A_Walk"]
            n = int(bpy.data.actions["A_Walk"].frame_range[1])
            for fr in (1, n // 4 + 1, n // 2 + 1):
                bpy.context.scene.frame_set(fr)
                _preview([obj], f"SK_{sid}_walk{fr:02d}")
            arm.animation_data.action = bpy.data.actions["A_Death"]
            bpy.context.scene.frame_set(41)
            _preview([obj], f"SK_{sid}_death")
        return
    res = 2048 if max(p["L"], p["H"]) > 1.5 else 1024
    slots = [P.bake_pbr_atlas(obj, f"SK_{sid}", RIG_FOLDER, res=res, ao_samples=16, e_nits=d.get("e_nits", 30.0))]
    # static rest-pose copy for the wildlife/ fallback set (same textures)
    statics = [f"SM_{sid}"] + [f"SM_{k}" for k, v in STATIC_ALIAS.items() if v == sid]
    for sname in statics:
        st = obj.copy()
        st.data = obj.data.copy()
        st.vertex_groups.clear()
        st.name = sname
        bpy.context.collection.objects.link(st)
        P.finish_static(st, sname, STATIC_FOLDER, slots,
                        "Modelled in " + SRC + " (rest pose of SK_" + sid + "); CC0 scanned finishes",
                        [], collision='hull', extra={"kind": "creature"})
        bpy.data.objects.remove(st, do_unlink=True)
    obj.parent = arm
    mod = obj.modifiers.new("Armature", 'ARMATURE')
    mod.object = arm
    animate(arm, info, p)
    P.export_fbx([arm, obj], f"SK_{sid}", RIG_FOLDER, skeletal=True, anim=True)
    _record_skeletal(sid, slots, obj)
    _preview([obj], f"SK_{sid}")


def main(only=None):
    for sid in all_ids():
        if only and sid not in only:
            continue
        try:
            gen(sid)
        except Exception as e:   # keep the batch going; report at the end
            import traceback
            traceback.print_exc()
            print(f"[photoreal creatures] FAILED {sid}: {e}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    main(set(argv) or None)
