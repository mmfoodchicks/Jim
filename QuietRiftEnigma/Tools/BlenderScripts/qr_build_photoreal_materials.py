"""
Quiet Rift: Enigma -- photoreal raw materials (Blender 5.x headless).

One world / hand mesh for every MAT_* item in DT_Items_Master.csv
(items_handheld/SM_MAT_<ID>.fbx), each built as what the item really is
(PLANET_MATERIALS_SCIENCE.md section 3, "Earth would call it ..."):

  * The four Rift timbers: bark-on logs with axe-bucked ends and growth
    rings in the end grain, sawn planks, peeled bark slabs, and sap in
    cut-gourd jars. Glassbark sap is a milky silica sol, Velvetspine sap
    is water-clear, Slagroot sap is red-brown resin, Asterbark sap is
    wine-violet (iron-catechol complexes from an iron-taking tree).
  * Rock, ore and mineral:
      - basalt chunk, rock-faced ashlar, ground brick, sharp gravel and
        rock flour (Stone Chunk / Block / Brick / Gravel / Dust);
      - tachylite (Darkglass) with conchoidal scars, and its sawn,
        lapped Blackglass plate;
      - chert flake (Razor Shard) and flint chip with cortex (Strike Chip);
      - marcasite nodule broken open on its radiating fibres, and a shard
        of it (Sparkstone Core / Shard);
      - elbaite: a striated prism with a rounded-triangle section, and a
        water-rounded nodule (Frostspark Crystal / Nodule);
      - native copper wire grown from a vein in amygdaloidal basalt, and
        an open-mould ingot (Sunwire Vein / Ingot);
      - magnetite sand in a pouch, and a forged bloomery-iron bar (Magnet
        Grain / Ingot);
      - trona pebble (Flux Pebble), alum octahedra and epsomite needles on
        a brine crust (Bitter Crystal), frothy impact glass (Vitrified
        Nodule), bitumen (Tar Glob), resin drip (Resin Nodule), nest wax;
      - opaline sinter grit on a sieve (Clear Grit), washed white opaline
        sand (Silica Sand), dark basalt sand (Grit Sand), sticky
        weathered-basalt clay (Binding Clay).
  * Fire and kiln goods: split charcoal, wood ash, quicklime in a rawhide
    parfleche, lime mortar, a hand-struck fired brick, an ash-glazed
    stoneware tile, a soda-glazed bell-and-spigot pipe, a triangular-mouth
    refractory crucible with slag, and colonist soda-lime glass (cast
    sheet, tempered sheet with ground edges, shard, ground glass, blown
    bottle, tube). Colonist glass is smooth and uniform with seed bubbles
    and an iron-green edge: visibly man-made, never biogenic opal.
  * Hide and fibre: rolled pebble-grain raw hide (no fur), alum-tawed
    leather, sinew, retted bast fibre hank, cord coil and reel, a woven
    patch, and a field-dressing meat sack.
  * Wreck salvage stays Earth-made: pressed recycled polymer, flakes,
    rubber strip, scrap metal. Voidfilament stays Remnant: a
    light-drinking black strand on a stone-metal bobbin.

Gloss follows the silica scale (section 4): glass, resin, tar and crystal
faces S3; chert, raw bark, alum S2; wood, hide, fibre, wax S1; metal,
salvage, basalt, powders S0.

Takes over SM_MAT_GLASS_TUBE / POLYMER_SHEET / RAW_HIDE / SILICA_SAND /
SINEW_STRAND from qr_build_photoreal_items.py (one writer per mesh).
Real size in metres, +Z up, origin and SOCKET_Grip at the bounds centre.

Run headless (regenerate_all_fbx.bat runs it after the items builder):
    blender --background --python qr_build_photoreal_materials.py
    blender --background --python qr_build_photoreal_materials.py -- MAT_GLASSBARK_LOG
Env: QR_PREVIEW_DIR, QR_PREVIEW_ONLY, QR_PREVIEW_VIEW as for the guns.
"""

import bpy
import bmesh
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qr_pbr_pipeline as P  # noqa: E402
import qr_build_photoreal_guns as G  # noqa: E402
import qr_build_photoreal_items as IT  # noqa: E402
import qr_rift_materials as RM  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402
from mathutils import noise as MN  # noqa: E402

HAND = "items_handheld"
SRC = "qr_build_photoreal_materials.py"
PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")
G.PREVIEW_DIR = PREVIEW_DIR
IT.PREVIEW_DIR = PREVIEW_DIR

TAU = 2.0 * math.pi
lin = RM.lin
SPECIES = ("glassbark", "slagroot", "velvetspine", "asterbark")

_MC = {}


def _reset():
    IT._reset()
    _MC.clear()


# ─── Materials ──────────────────────────────────────────────────────
# Native finishes come from qr_rift_materials (RM); the few looks it has
# no function for (kiln goods, colonist glass, powders, liquids, salvage
# polymer, Remnant) are built here from the same node helpers.

def _proc(name, stops, **kw):
    """IT._proc with sRGB colour stops (and sRGB spots)."""
    if kw.get("spots"):
        rgb, thr, sc = kw["spots"]
        kw["spots"] = (lin(rgb), thr, sc)
    return IT._proc(name, [(p, lin(c)) for p, c in stops], **kw)


def _xyz(nt, tc, out="Object"):
    s = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs[out], s.inputs["Vector"])
    return s


def _inner_bark(sp):
    """Inner bark (secondary phloem): fibrous, matte, the species' own
    hue -- Slagroot rust-stained by goethite, Asterbark iron red-brown."""
    stops = {
        "glassbark": [(0.3, (0.6, 0.6, 0.53)), (0.7, (0.76, 0.75, 0.67))],
        "velvetspine": [(0.3, (0.36, 0.25, 0.22)), (0.7, (0.53, 0.41, 0.36))],
        "slagroot": [(0.3, (0.32, 0.13, 0.05)), (0.7, (0.52, 0.25, 0.1))],
        "asterbark": [(0.3, (0.27, 0.11, 0.08)), (0.7, (0.42, 0.19, 0.13))],
    }[sp]
    return _proc("InnerBark_" + sp, stops, scale=30.0, rough=0.78, bump=0.35, stretch=(1, 14, 14), detail=5.0)


def _liquid(key, deep, shallow, rough=0.03, ior=1.36):
    """A liquid surface in an opaque vessel: deep colour where the vessel
    floor is far, paler at the meniscus; mirror coat (S3)."""
    m, nt, b, tc = RM._new("Liquid_" + key)
    n = RM._noise(nt, tc, 5.0, 3.0, 0.5)
    nt.links.new(RM._ramp(nt, n.outputs["Fac"], [(0.25, lin(deep)), (0.75, lin(shallow))]), b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["IOR"].default_value = ior
    RM.glaze(m, (1.0, 0.015), ior=ior)
    RM.edge_tint(m, shallow, amount=0.5, radius=0.002)
    return m


def _granular(key, grain, stops, glint=0.1, rough=0.55, metal=0.0, gap=0.55):
    """Loose grains (sand, magnetite, ground glass): Voronoi grains each
    their own colour from `stops` (sRGB), dark gaps, domed normals,
    glints on a `glint` fraction of grains."""
    m, nt, b, tc = RM._new("Granular_" + key)
    vo = RM._voronoi(nt, tc.outputs["Object"], grain)
    ve = RM._voronoi(nt, tc.outputs["Object"], grain, 'DISTANCE_TO_EDGE')
    vs = RM._sep(nt, vo.outputs["Color"])
    col = RM._ramp(nt, vs.outputs["Red"], [(p, lin(c)) for p, c in stops])
    gm = RM._mr(nt, ve.outputs["Distance"], 0.0, 0.12, 1.0, 0.0, smooth=True)
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', gm, gap), col, (0.0, 0.0, 0.0))
    nt.links.new(col, b.inputs["Base Color"])
    RM._set_rough(nt, b, RM._madd(nt, vs.outputs["Green"], 0.2, rough))
    dome = RM._mr(nt, vo.outputs["Distance"], 0.0, 0.75, 1.0, 0.0, smooth=True)
    RM._chain_normal(nt, b, dome, 0.5, distance=grain * 0.3)
    b.inputs["Metallic"].default_value = metal
    RM.sparkle(m, cell_m=grain, density=glint, gloss=0.25, strength=0.3)
    return m


def _ceramic(key, body, dark, rough=0.8, speck=0.05, glaze=None, top_only=True, soot=None, band=None):
    """Kiln-fired clay (kaolinite -> metakaolin -> mullite + glass).
    body / dark: sRGB mottle; speck: iron-oxide grains in the body.
    glaze = (pool rgb, thin rgb, amount): a glassy ash or soda glaze (S3
    coat) -- on top-facing surfaces only (wood-ash fall) or everywhere
    (soda vapour). soot = (z_lo, z_hi): fire-blackening below z_hi.
    band = (z_lo, z_hi, rgb, amount): salt efflorescence in a height band.
    Heights are in the final mesh's object space (origin = bounds centre)."""
    m, nt, b, tc = RM._new("Ceramic_" + key)
    n = RM._noise(nt, tc, 6.0, 5.0, 0.6)
    col = RM._ramp(nt, n.outputs["Fac"], [(0.3, lin(dark)), (0.72, lin(body))])
    fine = RM._noise(nt, tc, 420.0, 2.0, 0.5)
    col = RM._scale_col(nt, col, RM._madd(nt, fine.outputs["Fac"], 0.2, 0.9))
    vo = RM._voronoi(nt, tc.outputs["Object"], 0.0013)
    vs = RM._sep(nt, vo.outputs["Color"])
    spk = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', vs.outputs["Red"], speck),
                   RM._math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.3))
    col = RM._mix_rgb(nt, spk, col, lin((0.09, 0.07, 0.06)))
    r = RM._madd(nt, fine.outputs["Fac"], 0.12, rough - 0.06)
    z = _xyz(nt, tc).outputs["Z"]
    if soot:
        sn = RM._noise(nt, tc, 9.0, 4.0, 0.6)
        sm = RM._math(nt, 'MULTIPLY', RM._mr(nt, z, soot[0], soot[1], 1.0, 0.0),
                      RM._madd(nt, sn.outputs["Fac"], 1.4, 0.75))
        sm = RM._math(nt, 'MINIMUM', sm, 1.0)
        col = RM._mix_rgb(nt, sm, col, lin((0.05, 0.045, 0.04)))
        r = RM._mix_f(nt, sm, r, 0.9)
    bmask = None
    if band:
        bn = RM._noise(nt, tc, 14.0, 5.0, 0.6)
        bmask = RM._math(nt, 'MULTIPLY', RM._mr(nt, z, band[0], band[1], 0.0, 1.0, smooth=True),
                         RM._mr(nt, bn.outputs["Fac"], 0.4, 0.58))
        bmask = RM._math(nt, 'MULTIPLY', bmask, band[3])
        col = RM._mix_rgb(nt, bmask, col, lin(band[2]))
        r = RM._mix_f(nt, bmask, r, 0.92)
    gm = None
    if glaze:
        pool, thin, amt = glaze
        gn = RM._noise(nt, tc, 5.0, 4.0, 0.6)
        gm = RM._mr(nt, gn.outputs["Fac"], 0.3, 0.55, 0.0, 1.0, smooth=True)
        if top_only:
            gm = RM._math(nt, 'MULTIPLY', gm, RM._mr(nt, _xyz(nt, tc, "Normal").outputs["Z"], 0.3, 0.85,
                                                      0.0, 1.0, smooth=True))
        gm = RM._math(nt, 'MINIMUM', RM._math(nt, 'MULTIPLY', gm, amt), 1.0)
        gcol = RM._ramp(nt, gn.outputs["Fac"], [(0.35, lin(thin)), (0.75, lin(pool))])
        col = RM._mix_rgb(nt, gm, col, gcol)
        r = RM._mix_f(nt, gm, r, 0.1)
    nt.links.new(col, b.inputs["Base Color"])
    RM._set_rough(nt, b, r)
    RM._chain_normal(nt, b, fine.outputs["Fac"], 0.12, distance=0.0006)
    if bmask is not None:
        RM._chain_normal(nt, b, bmask, 0.4, distance=0.0012)
    if gm is not None:
        op = RM._noise(nt, tc, 260.0, 2.0, 0.5)          # orange-peel glaze surface
        RM._chain_normal(nt, b, RM._math(nt, 'MULTIPLY', op.outputs["Fac"], gm), 0.15, distance=0.0008)
        nt.links.new(gm, b.inputs["Coat Weight"])
        b.inputs["Coat Roughness"].default_value = 0.04
        b.inputs["Coat IOR"].default_value = 1.5
    b.inputs["IOR"].default_value = 1.55
    return m


def _charcoal():
    """Charcoal: pyrolysed wood keeps its fibre; shrinkage opens deep
    'alligator' checks across the grain; graphitic carbon gives the
    sub-metallic silver sheen."""
    m, nt, b, tc = RM._new("Charcoal")
    fib = RM._noise(nt, tc, 240.0, 3.0, 0.6)
    nt.links.new(RM._stretch(nt, tc, 'X', 0.04), fib.inputs["Vector"])
    ck = RM._voronoi(nt, RM._stretch(nt, tc, 'X', 0.3), 0.016, 'DISTANCE_TO_EDGE')
    crack = RM._math(nt, 'MULTIPLY', RM._mr(nt, ck.outputs["Distance"], 0.0, 0.03, 1.0, 0.0, smooth=True), 0.7)
    n = RM._noise(nt, tc, 8.0, 4.0, 0.5)
    col = RM._ramp(nt, n.outputs["Fac"], [(0.3, lin((0.07, 0.07, 0.075))), (0.7, lin((0.15, 0.15, 0.16)))])
    col = RM._scale_col(nt, col, RM._madd(nt, fib.outputs["Fac"], 0.6, 0.7))
    col = RM._mix_rgb(nt, crack, col, lin((0.015, 0.015, 0.015)))
    nt.links.new(col, b.inputs["Base Color"])
    RM._set_rough(nt, b, RM._mix_f(nt, crack, RM._madd(nt, fib.outputs["Fac"], 0.2, 0.55), 0.95))
    b.inputs["Metallic"].default_value = 0.15
    RM._chain_normal(nt, b, RM._math(nt, 'SUBTRACT', 1.0, crack), 0.6, distance=0.0012)
    RM._chain_normal(nt, b, fib.outputs["Fac"], 0.2, distance=0.0005)
    RM.sparkle(m, cell_m=0.0015, density=0.08, gloss=0.5, strength=0.2)
    return m


def _knapped(key, tint, band, edge, cortex=0.0, platform=(-0.03, 0.0, 0.0)):
    """Knapped chert / flint at hand scale (RM.chert's banding and ripple
    are sized for tools and blocks): waxy (S2) microcrystalline quartz,
    centimetre mottle, millimetre colour banding, conchoidal ripple rings
    centred on the point of percussion (`platform`, object space), thin
    edges going honey; cortex 0-1 = chalky nodule rind."""
    m, nt, b, tc = RM._new("Knapped_" + key)
    n = RM._noise(nt, tc, 70.0, 5.0, 0.6)
    col = RM._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.8 for c in lin(tint))),
                                         (0.72, tuple(min(1.0, c * 1.15) for c in lin(tint)))])
    wb = nt.nodes.new("ShaderNodeTexWave")
    wb.wave_type = 'BANDS'
    wb.bands_direction = 'DIAGONAL'
    wb.inputs["Scale"].default_value = 60.0
    wb.inputs["Distortion"].default_value = 8.0
    wb.inputs["Detail"].default_value = 3.0
    nt.links.new(tc.outputs["Object"], wb.inputs["Vector"])
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', RM._mr(nt, wb.outputs["Fac"], 0.55, 0.9), 0.6), col, lin(band))
    rp = nt.nodes.new("ShaderNodeTexWave")
    rp.wave_type = 'RINGS'
    rp.rings_direction = 'SPHERICAL'
    rp.inputs["Scale"].default_value = 150.0
    rp.inputs["Distortion"].default_value = 3.0
    rp.inputs["Detail"].default_value = 1.0
    nt.links.new(RM._map(nt, tc, loc=tuple(-c for c in platform)), rp.inputs["Vector"])
    r = RM._madd(nt, n.outputs["Fac"], 0.12, 0.3)
    if cortex:
        cn = RM._noise(nt, tc, 45.0, 5.0, 0.6)
        cm = RM._math(nt, 'MINIMUM', RM._math(nt, 'MULTIPLY', RM._mr(nt, cn.outputs["Fac"], 0.56, 0.62, smooth=True),
                                              cortex * 2.0), 1.0)
        col = RM._mix_rgb(nt, cm, col, RM._ramp(nt, cn.outputs["Fac"], [(0.5, lin((0.62, 0.58, 0.5))),
                                                                         (0.8, lin((0.76, 0.72, 0.64)))]))
        r = RM._mix_f(nt, cm, r, 0.9)
        RM._coat_mask(nt, b, RM._mix_f(nt, cm, 0.6, 0.0), 0.12)
        RM._chain_normal(nt, b, RM._math(nt, 'MULTIPLY', cm, RM._noise(nt, tc, 600.0, 3.0, 0.6).outputs["Fac"]),
                         0.4, distance=0.0005)
    else:
        RM.glaze(m, RM.S2, ior=1.54)
    nt.links.new(col, b.inputs["Base Color"])
    RM._set_rough(nt, b, r)
    RM._chain_normal(nt, b, rp.outputs["Fac"], 0.07, distance=0.0006)
    b.inputs["IOR"].default_value = 1.54
    RM.edge_tint(m, edge, amount=0.35, radius=0.0007)
    return m


def _cglass(key, tint=(0.11, 0.145, 0.125), edge=(0.38, 0.66, 0.46), rough=0.02, seeds=0.03, wave=0.0, ground=False):
    """Colonist soda-lime glass (Clear Grit + Flux Pebble soda + lime) as
    an opaque PBR surface: a dark body light falls into, mirror coat,
    iron-green thick edges, sparse seed bubbles. Smooth and uniform -- no
    laminae, no hackle: kiln glass, not biogenic opal. ground=True: a
    ground / sand-blasted face (frosted, no coat)."""
    m, nt, b, tc = RM._new("ColonistGlass_" + key)
    n = RM._noise(nt, tc, 3.0, 2.0, 0.5)
    t = lin(tint)
    col = RM._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.92 for c in t)), (0.7, tuple(c * 1.06 for c in t))])
    if ground:
        col = RM._mix_rgb(nt, 0.55, col, lin((0.72, 0.78, 0.75)))
    if seeds:
        vo = RM._voronoi(nt, tc.outputs["Object"], 0.0018)
        vs = RM._sep(nt, vo.outputs["Color"])
        bub = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', vs.outputs["Red"], seeds),
                       RM._mr(nt, vo.outputs["Distance"], 0.06, 0.12, 1.0, 0.0))
        col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', bub, 0.6), col, lin((0.72, 0.8, 0.76)))
    nt.links.new(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.42 if ground else rough
    b.inputs["IOR"].default_value = 1.52
    if wave:
        wn = RM._noise(nt, tc, 2.5, 2.0, 0.4)
        RM._chain_normal(nt, b, wn.outputs["Fac"], wave, distance=0.004)
    if not ground:
        RM.glaze(m, (1.0, 0.015), ior=1.52)
    RM.edge_tint(m, edge, amount=0.75, radius=0.0012)
    return m


def _recycled(key="Sheet"):
    """Pressed recycled polymer: mixed wreck flakes hot-pressed into a
    sheet, so every flake keeps its own colour (mostly greys, a scatter of
    blue, white, orange, green) -- the 'confetti' of recycled HDPE board."""
    m, nt, b, tc = RM._new("Recycled_" + key)
    vo = RM._voronoi(nt, RM._map(nt, tc, (1.0, 1.0, 3.0)), 0.0035)
    vs = RM._sep(nt, vo.outputs["Color"])
    col = RM._ramp(nt, vs.outputs["Red"], [
        (0.0, lin((0.22, 0.22, 0.23))), (0.3, lin((0.34, 0.34, 0.35))), (0.55, lin((0.48, 0.48, 0.47))),
        (0.7, lin((0.22, 0.33, 0.55))), (0.77, lin((0.85, 0.85, 0.83))), (0.84, lin((0.12, 0.12, 0.13))),
        (0.9, lin((0.78, 0.42, 0.12))), (0.95, lin((0.28, 0.45, 0.25)))])
    col.node.color_ramp.interpolation = 'CONSTANT'
    nt.links.new(col, b.inputs["Base Color"])
    RM._set_rough(nt, b, RM._madd(nt, vs.outputs["Green"], 0.12, 0.38))
    ve = RM._voronoi(nt, RM._map(nt, tc, (1.0, 1.0, 3.0)), 0.0035, 'DISTANCE_TO_EDGE')
    RM._chain_normal(nt, b, RM._mr(nt, ve.outputs["Distance"], 0.0, 0.05), 0.08, distance=0.0004)
    b.inputs["IOR"].default_value = 1.5
    return m


def _remnant():
    """Remnant stone-metal composite: pale fine-grained stone polished to
    'impossible seam tolerances', with metallic flecks bound in it."""
    m = _proc("RemnantComposite", [(0.3, (0.6, 0.605, 0.6)), (0.7, (0.67, 0.675, 0.665))], scale=9.0, rough=0.16,
              bump=0.01, detail=2.0)
    return RM._flecks(m, 0.0005, 0.06, (0.82, 0.82, 0.84), rough=0.08, tilt=0.2)


def _meat_sack():
    """Field-dressing sack: native fibre weave, dried blood soaked into the
    base where the quarters sit."""
    m = RM.fibre_weave("MeatSack", tint=(0.6, 0.53, 0.4))
    nt = m.node_tree
    b = RM._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sn = RM._noise(nt, tc, 5.0, 5.0, 0.6)
    st = RM._math(nt, 'MULTIPLY', RM._mr(nt, _xyz(nt, tc).outputs["Z"], -0.05, -0.25, 0.0, 1.0, smooth=True),
                  RM._mr(nt, sn.outputs["Fac"], 0.38, 0.58))
    sp = RM._mr(nt, sn.outputs["Fac"], 0.66, 0.72, 0.0, 0.8)
    st = RM._math(nt, 'MINIMUM', RM._math(nt, 'MAXIMUM', st, sp), 1.0)
    nt.links.new(RM._mix_rgb(nt, st, RM._color_socket(nt, b), lin((0.2, 0.05, 0.04))), b.inputs["Base Color"])
    RM._set_rough(nt, b, RM._mix_f(nt, st, RM._rough_socket(nt, b), 0.5))
    return m


def _frosted(m, add=0.35, coat_rough=0.3):
    """Water-worn crystal: the same mineral, its faces frosted by
    abrasion (rougher body and coat)."""
    nt = m.node_tree
    b = RM._principled(m)
    nt.links.new(RM._math(nt, 'ADD', RM._rough_socket(nt, b), add), b.inputs["Roughness"])
    b.inputs["Coat Roughness"].default_value = coat_rough
    return m


KINDS = {
    # rock and ore
    "basalt_chunk": lambda: RM.basalt("Chunk", vesicles=0.07, weather=0.12),
    "basalt_ashlar": lambda: RM.basalt("Ashlar", polish=0.15, vesicles=0.03),
    "basalt_brick": lambda: RM.basalt("Brick", polish=0.5, vesicles=0.015),
    "basalt_gravel": lambda: RM.basalt("Gravel", vesicles=0.03, weather=0.08),
    "basalt_matrix": lambda: RM.basalt("Amygdaloid", vesicles=0.1, weather=0.25),
    "vein_calcite": lambda: RM.glaze(_proc("VeinCalcite", [(0.25, (0.5, 0.5, 0.45)), (0.5, (0.66, 0.64, 0.57)),
                                                           (0.8, (0.76, 0.74, 0.67))], scale=45.0, rough=0.4,
                                           bump=0.3, spots=((0.36, 0.5, 0.36), 0.7, 25.0)), (0.4, 0.2)),
    "darkglass": lambda: RM.tachylite(),
    "darkglass_edge": lambda: RM.tachylite("Edge", knapped=True),
    "blackglass": lambda: RM.blackglass(),
    "chert": lambda: _knapped("Chert", (0.4, 0.35, 0.29), (0.29, 0.25, 0.21), (0.55, 0.45, 0.31),
                              platform=(-0.026, 0.0, 0.0)),
    "flint": lambda: _knapped("Flint", (0.17, 0.165, 0.165), (0.11, 0.105, 0.105), (0.32, 0.28, 0.23), cortex=0.28,
                              platform=(-0.016, 0.0, 0.0)),
    "marcasite_fresh": lambda: RM.marcasite("Fresh", tarnish=0.05),
    "marcasite_crust": lambda: RM.marcasite("Crust", tarnish=0.95),
    "elbaite": lambda: RM.elbaite("Crystal", axis='X'),
    "elbaite_nodule": lambda: _frosted(RM.elbaite("Nodule", tint=(0.58, 0.7, 0.75), axis='X')),
    "copper_vein": lambda: RM.native_copper("Vein", tarnish=0.7, verdigris=0.22),
    "copper_ingot": lambda: RM.native_copper("Ingot", tarnish=0.05, verdigris=0.0),
    "magnet_ingot": lambda: RM.bloom_iron("Ingot", axis='X', polish=0.3),
    "magnetite_sand": lambda: _granular("Magnetite", 0.0007, [(0.0, (0.07, 0.07, 0.075)), (0.6, (0.15, 0.15, 0.16)),
                                                              (1.0, (0.24, 0.24, 0.25))],
                                        glint=0.25, rough=0.3, metal=0.55),
    "trona": lambda: RM.evaporite("Flux", "trona"),
    "alum": lambda: RM.evaporite("Bitter", "alum"),
    "epsomite": lambda: RM.evaporite("Bitter", "epsomite"),
    "impact_glass": lambda: RM.glass("Vitrified", (0.05, 0.065, 0.045), rough=0.05, edge_rgb=(0.18, 0.28, 0.14),
                                     edge=0.6),
    "tar": lambda: RM.tar("Glob", "tar"),
    "pitch": lambda: RM.tar("Jar", "pitch"),
    "resin": lambda: RM.resin("Nodule", tint=(0.68, 0.4, 0.09)),
    "wax_clump": lambda: RM.wax("Clump"),
    "sand_clear": lambda: RM.sinter_sand("Grit", "clear"),
    "sand_silica": lambda: RM.sinter_sand("Sand", "silica"),
    "sand_basalt": lambda: RM.sinter_sand("Grit", "basalt"),
    "glass_dust": lambda: _granular("GlassDust", 0.0005, [(0.0, (0.72, 0.76, 0.74)), (1.0, (0.92, 0.94, 0.93))],
                                    glint=0.4, rough=0.35, gap=0.3),
    "clay_wet": lambda: RM.glaze(_proc("BindingClay", [(0.3, (0.25, 0.22, 0.19)), (0.6, (0.33, 0.29, 0.24)),
                                                       (0.9, (0.4, 0.33, 0.25))], scale=14.0, rough=0.5,
                                       bump=0.35, detail=7.0), (0.18, 0.3)),
    # powders and pastes
    "ash": lambda: _proc("WoodAsh", [(0.3, (0.48, 0.47, 0.45)), (0.7, (0.66, 0.65, 0.62))], scale=40.0, rough=0.95,
                         bump=0.4, spots=((0.06, 0.06, 0.06), 0.72, 90.0)),
    "lime": lambda: _proc("Quicklime", [(0.3, (0.86, 0.86, 0.83)), (0.7, (0.93, 0.93, 0.91))], scale=50.0,
                          rough=0.95, bump=0.3),
    "stone_dust": lambda: _proc("RockFlour", [(0.3, (0.36, 0.355, 0.34)), (0.7, (0.47, 0.46, 0.44))], scale=60.0,
                                rough=0.92, bump=0.35, spots=((0.16, 0.16, 0.16), 0.7, 140.0)),
    "mortar": lambda: RM.glaze(_proc("LimeMortar", [(0.3, (0.6, 0.59, 0.56)), (0.7, (0.72, 0.71, 0.68))],
                                     scale=25.0, rough=0.6, bump=0.5, spots=((0.17, 0.17, 0.17), 0.68, 220.0)),
                               (0.25, 0.3)),
    "crust_rim": lambda: _proc("SaltCreep", [(0.3, (0.74, 0.7, 0.5)), (0.55, (0.9, 0.88, 0.8)),
                                             (0.85, (0.84, 0.74, 0.36))], scale=60.0, rough=0.82, bump=0.8),
    # wood, fibre, hide
    "bast": lambda: RM.sparkle(RM.glaze(_proc("Bast", [(0.25, (0.48, 0.42, 0.3)), (0.55, (0.67, 0.59, 0.43)),
                                                        (0.85, (0.77, 0.69, 0.52))], scale=40.0, rough=0.55,
                                              bump=0.25, stretch=(1, 45, 45), detail=4.0), (0.15, 0.3)),
                               cell_m=0.0012, density=0.03, gloss=0.4, strength=0.1),
    "rope": lambda: RM.fibre_cord("Rope", scale=40.0),
    "weave": lambda: RM.fibre_weave("Cloth"),
    "weave_coarse": lambda: RM.fibre_weave("Coarse", tint=(0.5, 0.45, 0.35), scale=4.0),
    "weave_grey": lambda: RM.fibre_weave("Dusty", tint=(0.56, 0.53, 0.47), scale=5.0),
    "hide_hair": lambda: RM.pebble_hide("Rolled", tint=(0.5, 0.44, 0.36)),
    "hide_flesh": lambda: RM.rawhide("Flesh", tint=(0.76, 0.62, 0.44)),
    "tawed_grain": lambda: RM.tawed_leather("Sheet"),
    "tawed_flesh": lambda: RM.tawed_leather("SheetFlesh", tint=(0.86, 0.79, 0.66)),
    # dried tendon: pale honey-tan (a saturated orange reads as copper wire)
    "sinew_strand": lambda: RM.sinew("Strand", tint=(0.7, 0.55, 0.34), axis='X'),
    "rawhide_bag": lambda: RM.rawhide("Parfleche", tint=(0.74, 0.6, 0.4)),
    # dried calabash: hard waxy rind, tan with brown mottle (S1)
    "calabash": lambda: RM.glaze(_proc("Calabash", [(0.25, (0.42, 0.3, 0.16)), (0.5, (0.6, 0.46, 0.27)),
                                                    (0.8, (0.7, 0.57, 0.36))], scale=7.0, rough=0.42, bump=0.06,
                                       spots=((0.33, 0.22, 0.12), 0.62, 18.0)), (0.3, 0.25)),
    "meat_sack": _meat_sack,
    "glassbark_bowl": lambda: RM.native_wood("glassbark", "Bowl", axis='X', pith=(0.02, -0.12)),
    "glassbark_y": lambda: RM.native_wood("glassbark", "Reel", axis='Y', pith=(0.03, 0.2)),
    "velvetspine_x": lambda: RM.native_wood("velvetspine", "Peg", pith=(0.01, 0.006)),
    "velvetspine_hoop": lambda: RM.native_wood("velvetspine", "Hoop", axis='X', pith=(0.0, 0.4)),
    "velvetspine_stick": lambda: RM.native_wood("velvetspine", "Stick", axis='Z', pith=(0.012, 0.01)),
    # kiln goods and glass
    "charcoal": _charcoal,
    "brick": lambda: _ceramic("Brick", body=(0.6, 0.3, 0.18), dark=(0.38, 0.17, 0.1), rough=0.85, speck=0.08),
    "tile": lambda: _ceramic("Tile", body=(0.62, 0.57, 0.49), dark=(0.5, 0.45, 0.38), rough=0.78,
                             glaze=((0.3, 0.32, 0.14), (0.52, 0.47, 0.26), 1.25)),
    "pipe": lambda: _ceramic("Pipe", body=(0.55, 0.42, 0.3), dark=(0.4, 0.27, 0.17), rough=0.75,
                             glaze=((0.33, 0.17, 0.06), (0.55, 0.36, 0.17), 1.6), top_only=False),
    "earthenware": lambda: _ceramic("Earthenware", body=(0.64, 0.4, 0.27), dark=(0.48, 0.27, 0.17), rough=0.88),
    "cglass": lambda: _cglass("Clear"),
    "cglass_sheet": lambda: _cglass("Sheet", tint=(0.16, 0.2, 0.18), wave=0.05),
    "cglass_ground": lambda: _cglass("Ground", ground=True, seeds=0.0),
    "cglass_break": lambda: _cglass("Break", tint=(0.2, 0.32, 0.24), seeds=0.0),
    "cglass_tempered": lambda: _cglass("Tempered", tint=(0.15, 0.19, 0.17), seeds=0.0),
    # salvage and Remnant
    "recycled": _recycled,
    "voidfilament": lambda: P.flat_material("Voidfilament", (0.004, 0.004, 0.0045), rough=1.0),
    "remnant": _remnant,
}


def mat(kind):
    """Kinds: KINDS above, plus every items / melee / gun kind (IT.mat)."""
    if kind in _MC:
        return _MC[kind]
    fn = KINDS.get(kind)
    if fn is None:
        if kind.startswith("bark_"):
            m = RM.native_bark(kind[5:], axis='X')
        elif kind.startswith("inner_"):
            m = _inner_bark(kind[6:])
        else:
            m = IT.mat(kind)
    else:
        m = fn()
    _MC[kind] = m
    return m


# ─── Geometry helpers ───────────────────────────────────────────────

def slots(obj, kinds):
    """Set the material slots in place (materials.clear() would reset
    every face's material index to 0)."""
    ms = obj.data.materials
    for i, k in enumerate(kinds):
        m = mat(k) if isinstance(k, str) else k
        if i < len(ms):
            ms[i] = m
        else:
            ms.append(m)
    return obj


def part(obj, kinds, bev=0.0, seg=2, angle=30, smooth=45, flat=False):
    """Apply modifiers + transforms, shade, set material slots (a kind,
    a material, or a list of them for multi-slot meshes). The slots go on
    first: applying a modifier or transform to a mesh with no material
    slots clamps every face's material index to 0."""
    slots(obj, kinds if isinstance(kinds, (list, tuple)) else [kinds])
    if bev:
        P.bevel(obj, bev, seg, angle)
    P.apply_all(obj)
    if flat:
        P.shade_flat(obj)
    elif smooth:
        P.shade_smooth_auto(obj, smooth)
    return obj


def _ax(axis, a, u, v):
    if axis == 'X':
        return (a, u, v)
    if axis == 'Y':
        return (v, a, u)
    return (u, v, a)


def lathe_m(name, prof, mats=0, segs=32, axis='Z', closed=False, rfun=None):
    """Revolve [(axial, radius)] around an axis. mats: slot index per
    profile segment (int = all). closed=True: the profile is a loop (a
    wall) -- revolved uncapped with the seam welded. rfun(axial, angle)
    multiplies the radius (non-round sections, folds, lopsided growth)."""
    bm = bmesh.new()
    pts = list(prof) + ([prof[0]] if closed else [])
    ms = list(mats) if isinstance(mats, (list, tuple)) else [mats] * (len(pts) - 1)
    rings = []
    for a, r in pts:
        if r <= 1e-7:
            rings.append([bm.verts.new(_ax(axis, a, 0.0, 0.0))])
            continue
        ring = []
        for s in range(segs):
            t = TAU * s / segs
            rr = r * (rfun(a, t) if rfun else 1.0)
            ring.append(bm.verts.new(_ax(axis, a, math.cos(t) * rr, math.sin(t) * rr)))
        rings.append(ring)
    for i, (r0, r1) in enumerate(zip(rings, rings[1:])):
        mi = ms[min(i, len(ms) - 1)]
        if len(r0) == 1 and len(r1) == 1:
            continue
        if len(r0) == 1:
            fs = [bm.faces.new((r0[0], r1[s], r1[(s + 1) % segs])) for s in range(segs)]
        elif len(r1) == 1:
            fs = [bm.faces.new((r0[(s + 1) % segs], r0[s], r1[0])) for s in range(segs)]
        else:
            fs = [bm.faces.new((r0[s], r0[(s + 1) % segs], r1[(s + 1) % segs], r1[s])) for s in range(segs)]
        for f in fs:
            f.material_index = mi
    if closed:
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-7)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return P.mesh_object(name, bm)


def _spline(keys, sub=4):
    """Catmull-Rom through (a, r) keys: a grown or hand-formed outline."""
    out = []
    for i in range(len(keys) - 1):
        p0, p1, p2, p3 = keys[max(i - 1, 0)], keys[i], keys[i + 1], keys[min(i + 2, len(keys) - 1)]
        for k in range(sub):
            t = k / sub
            out.append(tuple(0.5 * (2 * p1[j] + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t * t
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t ** 3) for j in range(2)))
    out.append(keys[-1])
    return out


def _interp(prof, a):
    """Radius of a monotonic (axial, radius) profile at axial position a."""
    for (a0, r0), (a1, r1) in zip(prof, prof[1:]):
        if a0 <= a <= a1 and a1 > a0:
            return r0 + (r1 - r0) * (a - a0) / (a1 - a0)
    return prof[-1][1] if a > prof[-1][0] else prof[0][1]


def _ell_pts(n, size, rnd, jag=0.2):
    """n points spread over an ellipsoid of full size `size`, each pulled
    in by up to `jag` -- the seed of a broken-rock convex hull."""
    pts = []
    for i in range(n):
        z = 1.0 - 2.0 * (i + 0.5) / n
        rr = math.sqrt(max(0.0, 1.0 - z * z))
        a = i * 2.39996 + rnd.uniform(-0.4, 0.4)
        d = Vector((math.cos(a) * rr, math.sin(a) * rr, z)) + Vector([rnd.gauss(0, 0.12) for _ in range(3)])
        d.normalize()
        k = 1.0 - jag * rnd.random()
        pts.append(Vector((d.x * size[0] / 2 * k, d.y * size[1] / 2 * k, d.z * size[2] / 2 * k)))
    return pts


def hull(name, pts, dissolve=3.0):
    bm = bmesh.new()
    vs = [bm.verts.new(p) for p in pts]
    bmesh.ops.convex_hull(bm, input=vs)
    bmesh.ops.delete(bm, geom=[e for e in bm.edges if not e.link_faces], context='EDGES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    if dissolve:
        bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(dissolve), verts=bm.verts[:], edges=bm.edges[:])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return P.mesh_object(name, bm)


def roughen(obj, amp, freq, seed=0, sub=2, octaves=3, smooth_sub=False, mask=None):
    """Subdivide, then push every vertex along its normal by fractal noise
    (amp in metres, freq in cycles per metre). mask(co) -> 0..1 weight."""
    P.apply_all(obj)
    if sub:
        m = obj.modifiers.new("sub", 'SUBSURF')
        m.subdivision_type = 'CATMULL_CLARK' if smooth_sub else 'SIMPLE'
        m.levels = sub
        m.render_levels = sub
        P.apply_all(obj)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.normal_update()
    off = Vector((seed * 17.31, seed * 5.77, seed * 11.13))
    moves = []
    for v in bm.verts:
        w = 1.0 if mask is None else mask(v.co)
        if w > 0.0:
            moves.append((v, v.normal * (MN.fractal(v.co * freq + off, 0.6, 2.0, octaves) * amp * w)))
    for v, d in moves:
        v.co += d
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    return obj


def scar(obj, d, R, depth, seg=28):
    """Conchoidal flake scar: a sphere bite `depth` deep at the object's
    extreme point along direction d (a struck-off flake leaves a shallow
    spherical cup with ripple rings)."""
    d = Vector(d).normalized()
    p = max((v.co for v in obj.data.vertices), key=lambda c: c.dot(d)).copy()
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=seg // 2, radius=R, location=p + d * (R - depth))
    P.boolean_cut(obj, bpy.context.active_object)
    return obj


def blob(name, balls, voxel, floor=None, slump=0.04):
    """Organic lump: union of scaled spheres [(centre, radius, scale)]
    fused by a voxel remesh. floor: z below which the lump flattens (it
    sat and slumped on the ground)."""
    objs = []
    for c, r, s in balls:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=r, location=c)
        o = bpy.context.active_object
        o.scale = s
        P.apply_all(o)
        objs.append(o)
    o = P.join(objs, name)
    rm = o.modifiers.new("rm", 'REMESH')
    rm.mode = 'VOXEL'
    rm.voxel_size = voxel
    P.apply_all(o)
    if floor is not None:
        for v in o.data.vertices:
            if v.co.z < floor:
                v.co.z = floor + (v.co.z - floor) * slump
        sm = o.modifiers.new("sm", 'SMOOTH')
        sm.factor = 0.5
        sm.iterations = 3
        P.apply_all(o)
    return o


def dent(obj, centre, radius, depth):
    """A finger / thumb press: verts within `radius` of `centre` pushed
    in along their normal, smoothly."""
    c = Vector(centre)
    for v in obj.data.vertices:
        d = (v.co - c).length
        if d < radius:
            v.co -= v.normal * depth * (0.5 + 0.5 * math.cos(math.pi * d / radius))
    obj.data.update()
    return obj


def octa(name, a, c, rot):
    """Octahedron (alum's habit)."""
    bm = bmesh.new()
    X, x, Y, y, Z, z = [bm.verts.new(p) for p in ((a, 0, 0), (-a, 0, 0), (0, a, 0), (0, -a, 0), (0, 0, a), (0, 0, -a))]
    for f in ((X, Y, Z), (Y, x, Z), (x, y, Z), (y, X, Z), (Y, X, z), (x, Y, z), (y, x, z), (X, y, z)):
        bm.faces.new(f)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object(name, bm)
    o.rotation_euler = rot
    o.location = c
    return o


def grid_sheet(name, nu, nv, fn):
    """Open surface from fn(u, v) -> (x, y, z), u, v in [0, 1]."""
    bm = bmesh.new()
    g = [[bm.verts.new(fn(i / nu, j / nv)) for j in range(nv + 1)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((g[i][j], g[i + 1][j], g[i + 1][j + 1], g[i][j + 1]))
    bm.normal_update()
    return P.mesh_object(name, bm), bm


def _orient(obj, want):
    """Flip an open sheet so its normals agree with want(face centre)."""
    me = obj.data
    me.update()
    s = sum(p.normal.dot(Vector(want(p.center))) for p in me.polygons)
    if s < 0:
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
        bm.to_mesh(me)
        bm.free()
    return obj


def solidify(obj, th, mat_offset=1, offset=-1.0):
    so = obj.modifiers.new("so", 'SOLIDIFY')
    so.thickness = th
    so.offset = offset
    so.use_even_offset = True
    so.material_offset = mat_offset
    so.material_offset_rim = mat_offset
    return obj


def ztop(obj, x, y, r=0.012):
    """Highest vertex z of obj near (x, y)."""
    zs = [v.co.z for v in obj.data.vertices if (v.co.x - x) ** 2 + (v.co.y - y) ** 2 < r * r]
    return max(zs) if zs else max(v.co.z for v in obj.data.vertices)


def _centre(parts):
    mn, mx = P.bounds([p for p in parts if p is not None])
    return (mn + mx) / 2


def _mat_slot(obj, idx, m):
    obj.data.materials[idx] = m


def _preview(obj, path, view, samples, res=(900, 600)):
    """Look-dev render (preview mode only): P.render_preview's framing,
    but under a sky-over-ground gradient with a soft overhead key so
    glossy and glassy surfaces show what they reflect (a flat grey world
    makes black glass read as matte plastic)."""
    sc = bpy.context.scene
    for o in sc.objects:
        if o.type == 'MESH' and o is not obj:
            o.hide_render = True
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.view_settings.view_transform = 'AgX'
    w = bpy.data.worlds.new("LookDevWorld")
    sc.world = w
    w.use_nodes = True
    nt = w.node_tree
    bg = nt.nodes["Background"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Generated"], sep.inputs["Vector"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.0, (0.05, 0.048, 0.045, 1)
    els[1].position, els[1].color = 1.0, (0.95, 1.0, 1.08, 1)
    e = els.new(0.47)
    e.color = (0.3, 0.29, 0.28, 1)
    e = els.new(0.53)
    e.color = (0.55, 0.58, 0.62, 1)
    nt.links.new(sep.outputs["Z"], ramp.inputs["Fac"])
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = -1.0
    mr.inputs["From Max"].default_value = 1.0
    nt.links.new(sep.outputs["Z"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bg.inputs[0])
    bg.inputs[1].default_value = 0.75
    mn, mx = P.bounds([obj])
    ctr, ext = (mn + mx) / 2, (mx - mn)
    d = Vector(view).normalized()
    cam = P.link(bpy.data.objects.new("LookDevCam", bpy.data.cameras.new("LookDevCam")))
    cam.data.type = 'ORTHO'
    cam.location = ctr + d * ext.length * 4
    cam.data.clip_end = ext.length * 10
    cam.rotation_euler = (ctr - cam.location).to_track_quat('-Z', 'Y').to_euler()
    rot = cam.rotation_euler.to_matrix()
    right, up = rot.col[0], rot.col[1]
    corners = [Vector((x, y, z)) - ctr for x in (mn.x, mx.x) for y in (mn.y, mx.y) for z in (mn.z, mx.z)]
    wd = max(c.dot(right) for c in corners) - min(c.dot(right) for c in corners)
    ht = max(c.dot(up) for c in corners) - min(c.dot(up) for c in corners)
    cam.data.ortho_scale = max(wd, ht * res[0] / res[1], 0.01) * 1.08
    sc.camera = cam
    lights = []
    for i, (r, en) in enumerate([((50, 10, 30), 2.4), ((60, -20, -95), 0.8)]):
        s = P.link(bpy.data.objects.new(f"LookDevSun{i}", bpy.data.lights.new(f"LookDevSun{i}", 'SUN')))
        s.data.energy = en
        s.data.angle = math.radians(3.0)
        s.rotation_euler = [math.radians(a) for a in r]
        lights.append(s)
    sz = max(ext.length, 0.05)
    a = P.link(bpy.data.objects.new("LookDevSoftbox", bpy.data.lights.new("LookDevSoftbox", 'AREA')))
    a.data.size = sz * 1.5
    a.data.energy = 60.0 * sz * sz
    a.location = ctr + Vector((-0.6, -0.4, 1.4)) * sz * 2.0
    a.rotation_euler = (ctr - a.location).to_track_quat('-Z', 'Y').to_euler()
    lights.append(a)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for o in [cam] + lights:
        bpy.data.objects.remove(o, do_unlink=True)


V34 = (0.45, -1.0, 0.6)
VTOP = (0.25, -0.7, 1.0)
VLONG = (0.3, -1.0, 0.5)


def item(name, parts, view=V34, res=1024, grip=None):
    """Bake + export with SOCKET_Grip at the bounds centre (the mesh
    origin). Preview mode only joins and renders (with this item's own
    view unless QR_PREVIEW_VIEW overrides it) -- nothing is written."""
    parts = [p for p in parts if p is not None]
    if grip is None:
        grip = tuple(_centre(parts))
    if os.environ.get("QR_PREVIEW_ONLY"):
        obj = P.join(parts, name)
        P.apply_all(obj)
        P.set_origin(obj, grip)
        mn, mx = P.bounds([obj])
        tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
        print(f"[photoreal materials] {name}: {tris} tris, "
              f"{tuple(round((mx[i] - mn[i]) * 100, 1) for i in range(3))} cm")
        if PREVIEW_DIR:
            env = os.environ.get("QR_PREVIEW_VIEW")
            v = tuple(float(c) for c in env.split(",")) if env else view
            _preview(obj, os.path.join(PREVIEW_DIR, name + ".png"), v,
                     int(os.environ.get("QR_PREVIEW_SAMPLES", "24")))
        return None
    return G.assemble(name, parts, grip=grip, res=res, folder=HAND, kind="material", source=SRC)


# ─── The four timbers: log / plank / bark / sap ─────────────────────

WOODS = {
    # length, radius, bark thickness, girth irregularity, bow, axe-chop
    # slopes at the two ends, branch stubs (position along, angle round)
    "glassbark": dict(L=1.05, r=0.1, bark=0.007, lump=0.04, bend=0.014, chop=(0.5, 0.42),
                      stubs=((0.64, 1.35),), seed=3),
    "velvetspine": dict(L=1.15, r=0.085, bark=0.011, lump=0.035, bend=0.02, chop=(0.45, 0.55),
                        stubs=((0.32, 1.8),), seed=5),
    "slagroot": dict(L=0.8, r=0.115, bark=0.013, lump=0.14, bend=0.045, chop=(0.38, 0.5),
                     stubs=((0.27, 1.6), (0.72, 0.2)), seed=7),
    "asterbark": dict(L=1.0, r=0.1, bark=0.012, lump=0.05, bend=0.012, chop=(0.55, 0.45),
                      stubs=((0.57, 1.5),), seed=9),
}


def _relief(sp, x, t):
    """Radial bark relief (m) at position x along the trunk, angle t:
    Glassbark shallow light-pipe ribs; Velvetspine soft rounded ridges;
    Asterbark flat plates split by deep narrow fissures; Slagroot
    heat-crazed blocky plates."""
    if sp == "glassbark":
        return 0.0012 * math.cos(22 * t + 0.4 * math.sin(x * 9.0))
    if sp == "velvetspine":
        w = 13 * t + 0.9 * math.sin(x * 5.0 + 2.0 * math.cos(t))
        return 0.0065 * (0.5 + 0.5 * math.cos(w)) ** 1.5
    if sp == "asterbark":
        w = 11 * t + 1.3 * MN.noise(Vector((x * 3.0, math.cos(t), math.sin(t))))
        return -0.008 * max(0.0, math.cos(w)) ** 8
    p = Vector((x * 12.0, math.cos(t) * 2.0, math.sin(t) * 2.0))
    return 0.004 * MN.noise(p) - 0.005 * (1.0 - abs(MN.noise(p * 2.2))) ** 10


def wood_log(sp):
    """Bark-on log, felled and bucked with an axe: both ends cut as blunt
    V-wedges (the end grain shows the growth rings at a slant), a thin
    band of inner bark between bark and wood, one or two branch stubs
    with their own end grain. ~1 m: a shoulder load."""
    _reset()
    S = WOODS[sp]
    L, r0, bt, seed = S["L"], S["r"], S["bark"], S["seed"]
    MN.seed_set(seed)
    NT, NX = 48, 30
    ts = [TAU * j / NT for j in range(NT)]

    def base(u, t):
        lump = 1.0 + S["lump"] * MN.noise(Vector(((u - 0.5) * L * 2.2 + seed, math.cos(t) * 0.7, math.sin(t) * 0.7)))
        return r0 * (1.04 - 0.08 * u) * lump

    def centre(u):
        s = math.sin(math.pi * u)
        return Vector((0.0, S["bend"] * 0.5 * s * math.cos(seed), S["bend"] * s))

    def xend(end, y, z):
        k = S["chop"][end]
        c = k * abs(z) + 0.004 * MN.noise(Vector((y * 35.0, z * 35.0, end * 5.0 + seed)))
        return -L / 2 + c if end == 0 else L / 2 - c

    bm = bmesh.new()
    ends = {}
    for end, u in ((0, 0.0), (1, 1.0)):
        ends[end] = []
        for t in ts:
            rr = base(u, t) + _relief(sp, (u - 0.5) * L, t)
            ends[end].append(xend(end, math.cos(t) * rr, math.sin(t) * rr))
    rows = []
    for i in range(NX):
        u = i / (NX - 1)
        c = centre(u)
        row = []
        for j, t in enumerate(ts):
            rr = base(u, t) + _relief(sp, (u - 0.5) * L, t)
            x = ends[0][j] + (ends[1][j] - ends[0][j]) * u
            row.append(bm.verts.new((x, c.y + math.cos(t) * rr, c.z + math.sin(t) * rr)))
        rows.append(row)
    caps = []
    for end, u in ((0, 0.0), (1, 1.0)):
        rings = []
        for f in (1.0, 0.72, 0.45, 0.18):
            ring = []
            for t in ts:
                rc = (base(u, t) - bt) * f
                y, z = math.cos(t) * rc, math.sin(t) * rc
                ring.append(bm.verts.new((xend(end, y, z), y, z)))
            rings.append(ring)
        caps.append((rings, bm.verts.new((xend(end, 0.0, 0.0), 0.0, 0.0))))

    def quad(a, b, c, d, mi):
        bm.faces.new((a, b, c, d)).material_index = mi

    for i in range(NX - 1):
        for j in range(NT):
            k = (j + 1) % NT
            quad(rows[i][j], rows[i][k], rows[i + 1][k], rows[i + 1][j], 0)
    for (rings, ctr), outer in ((caps[0], rows[0]), (caps[1], rows[-1])):
        seq = [outer] + rings
        for a, b in zip(seq, seq[1:]):
            mi = 1 if a is outer else 2
            for j in range(NT):
                k = (j + 1) % NT
                quad(a[j], a[k], b[k], b[j], mi)
        for j in range(NT):
            bm.faces.new((rings[-1][j], rings[-1][(j + 1) % NT], ctr)).material_index = 2
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    log = part(P.mesh_object("log", bm), ["bark_" + sp, "inner_" + sp, RM.native_wood(sp)], smooth=50)
    parts = [log]
    stubs = []
    for k, (us, ta) in enumerate(S["stubs"]):
        c = centre(us)
        rr = base(us, ta)
        n = Vector((0.0, math.cos(ta), math.sin(ta)))
        d = (n + Vector((0.35, 0.0, 0.0))).normalized()
        p0 = Vector(((us - 0.5) * L, c.y, c.z)) + n * (rr * 0.6)
        rs = rr * (0.22 if sp != "slagroot" else 0.3)
        reach = rr * 0.4 + 0.03
        st = lathe_m("stub", [(0.0, rs * 1.3), (reach - 0.03, rs * 1.15), (reach - 0.01, rs), (reach, rs * 0.97),
                              (reach + 0.002, rs * 0.55), (reach + 0.002, 0.0)], [0, 0, 0, 0, 1], 20, 'Z')
        st.data.transform(Matrix.Translation(p0) @ Vector((0, 0, 1)).rotation_difference(d).to_matrix().to_4x4())
        stubs.append((part(st, ["bark_" + sp, RM.native_wood(sp)], smooth=50), p0 + d * reach, d, k))
        parts.append(stubs[-1][0])
    C = _centre(parts)
    _mat_slot(log, 2, RM.native_wood(sp, "Log", axis='X', pith=(0.006 - C.y, 0.004 - C.z)))
    for o, tip, d, k in stubs:
        if abs(d.z) >= abs(d.y):
            m = RM.native_wood(sp, f"Knot{k}", axis='Z', pith=(tip.x - C.x, tip.y - C.y))
        else:
            m = RM.native_wood(sp, f"Knot{k}", axis='Y', pith=(tip.x - C.x, tip.z - C.z))
        _mat_slot(o, 1, m)
    return item(f"SM_MAT_{sp.upper()}_LOG", parts, view=VLONG, res=2048)


PLANKS = {   # length, width, thickness (m), ring centre (y, z) for the sawing pattern
    "glassbark": (1.0, 0.16, 0.032, (0.03, -0.2)),
    "velvetspine": (1.0, 0.14, 0.028, (-0.05, -0.13)),
    "slagroot": (0.8, 0.17, 0.04, (0.01, -0.09)),
    "asterbark": (1.0, 0.15, 0.03, (0.04, -0.25)),
}


def wood_plank(sp):
    """Sawbench plank: flat-sawn (cathedral arcs on the face, ring arcs on
    the end grain), eased arrises, a little bow, cup and twist from
    drying."""
    _reset()
    L, w, t, pith = PLANKS[sp]
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * L, v.co.y * w, v.co.z * t))
    bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs(e.verts[0].co.x - e.verts[1].co.x) > L * 0.5],
                              cuts=16, use_grid_fill=True)
    bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs(e.verts[0].co.y - e.verts[1].co.y) > w * 0.5],
                              cuts=4, use_grid_fill=True)
    rnd = random.Random(len(sp))
    bow, cup, twist = rnd.uniform(0.003, 0.007), rnd.uniform(0.001, 0.0025), rnd.uniform(-0.004, 0.004)
    for v in bm.verts:
        u, s = 2 * v.co.x / L, 2 * v.co.y / w
        v.co.z += bow * (1 - u * u) + cup * s * s + twist * u * s
    o = P.mesh_object("plank", bm)
    return item(f"SM_MAT_{sp.upper()}_PLANK",
                [part(o, RM.native_wood(sp, "Plank", axis='X', pith=pith), bev=0.0018, seg=2, angle=40, smooth=40)],
                view=(0.3, -1.0, 0.75), res=2048)


BARKS = {   # length, curl radius, arc (rad), thickness (m)
    "glassbark": (0.4, 0.055, 3.7, 0.006),
    "velvetspine": (0.38, 0.075, 2.9, 0.011),
    "slagroot": (0.3, 0.11, 1.75, 0.015),
    "asterbark": (0.36, 0.085, 2.4, 0.012),
}


def bark_slab(sp):
    """A peeled slab of bark, curling inward as it dries, ragged where it
    tore; outer bark on the convex face, the pale inner bark on the
    concave face and in the torn edges."""
    _reset()
    L, R, arc, th = BARKS[sp]
    MN.seed_set(11)

    def fn(u, v):
        ex = 1.0 - 0.05 * (1 + MN.noise(Vector((v * 3.0, 2.0 + u * 0.5, 0.3))))
        ea = 1.0 - 0.07 * (1 + MN.noise(Vector((u * 4.0, 5.0, 1.7))))
        x = (u - 0.5) * L * ex
        a = math.pi / 2 + (v - 0.5) * arc * ea
        rr = R * (1.0 - 0.18 * abs(2 * v - 1) ** 2) + _relief(sp, x, a)
        return (x, math.cos(a) * rr, math.sin(a) * rr - R)
    o, bm = grid_sheet("bark", 32, 24, fn)
    bm.free()
    _orient(o, lambda c: (0.0, c[1], c[2] + R))
    slots(o, ["bark_" + sp, "inner_" + sp])
    solidify(o, th)
    o = part(o, ["bark_" + sp, "inner_" + sp], smooth=55)
    P.rotate(o, 'X', -38)
    return item(f"SM_MAT_{sp.upper()}_BARK", [o], view=(0.4, -1.0, 0.5))


SAPS = {   # (deep, meniscus) sRGB
    # silica-rich sap: a colloidal silica sol -- milky, faint blue opalescence
    "glassbark": ((0.56, 0.6, 0.6), (0.8, 0.83, 0.82)),
    # "clear sap favoured for coatings": water-white, straw where deep
    "velvetspine": ((0.3, 0.25, 0.13), (0.64, 0.57, 0.38)),
    # "thick resin-sap, burns hot": tannin red-brown
    "slagroot": ((0.1, 0.035, 0.015), (0.34, 0.13, 0.045)),
    # iron-taking tree: Fe(III)-catechol complexes stain the sap wine-violet
    "asterbark": ((0.09, 0.015, 0.06), (0.32, 0.07, 0.2)),
}


def sap_jar(sp):
    """Sap jar: a calabash cut at the shoulder (canon's T0 container --
    glass comes later), fibre cord round the neck, the sap standing just
    below the cut and one run down the outside."""
    _reset()
    deep, shallow = SAPS[sp]
    sap = _liquid("Sap_" + sp, deep, shallow, rough=0.04 if sp != "slagroot" else 0.08)
    outer = _spline([(0.0, 0.03), (0.006, 0.052), (0.03, 0.071), (0.06, 0.078), (0.09, 0.073), (0.11, 0.063),
                     (0.122, 0.056)], 3)
    fill = 0.114
    prof = [(0.0, 0.0)] + outer + [(0.1235, 0.0545), (0.1225, 0.0515), (0.116, 0.0545), (fill, 0.0552),
                                   (fill, 0.0)]
    mats = [0] * (len(prof) - 2) + [1]

    def rf(a, t):
        return 1.0 + 0.03 * math.sin(t * 2 + 0.7) * min(1.0, a / 0.06) + 0.012 * math.sin(t * 5 + 1.3)
    jar = part(lathe_m("gourd", prof, mats, 48, 'Z', rfun=rf), ["calabash", sap], smooth=55)
    parts = [jar]
    for z in (0.1, 0.106):
        parts.append(part(P.torus("cord", (0, 0, z), _interp(outer, z) * rf(z, 0.0) + 0.0016, 0.0024, 'Z', 44, 6),
                          "cord", smooth=60))
    a = -1.35
    pts, radii = [], []
    for k in range(12):
        z = 0.1245 - k * 0.0068
        rr = _interp(outer, min(z, 0.122)) * rf(z, a) + 0.0012 if z < 0.122 else 0.054
        pts.append((math.cos(a) * rr, math.sin(a) * rr, z))
        radii.append(0.0032 - 0.00012 * k + (0.0016 if k == 11 else 0.0))
    parts.append(part(P.tube_path("drip", pts, 0.003, 8, radii), sap, smooth=60))
    return item(f"SM_MAT_{sp.upper()}_SAP", parts, view=(0.3, -0.75, 1.0))


# ─── Rock, ore and mineral ──────────────────────────────────────────

def stone_chunk():
    """Stone Chunk: a broken lump of basalt (~4 kg), fresh fracture faces
    and a weathered skin, gas vesicles."""
    _reset()
    rnd = random.Random(5)
    o = hull("chunk", _ell_pts(18, (0.19, 0.15, 0.12), rnd, 0.22))
    roughen(o, 0.004, 22, seed=3, sub=3)
    roughen(o, 0.0012, 90, seed=4, sub=0)
    return item("SM_MAT_STONE_CHUNK", [part(o, "basalt_chunk", smooth=38)])


def stone_block():
    """Cut Stone Block: rock-faced basalt ashlar -- each face pitched
    rough in the middle with a flat chisel-drafted margin round the
    arrises (masonry)."""
    _reset()
    hx, hy, hz = 0.15, 0.1, 0.085
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * hx * 2, v.co.y * hy * 2, v.co.z * hz * 2))
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=18, use_grid_fill=True)
    half = (hx, hy, hz)
    MN.seed_set(4)
    for v in bm.verts:
        on = [a for a in range(3) if abs(abs(v.co[a]) - half[a]) < 1e-5]
        if len(on) != 1:
            continue
        a = on[0]
        b, c = [k for k in range(3) if k != a]
        dd = min(half[b] - abs(v.co[b]), half[c] - abs(v.co[c]))
        k = max(0.0, min(1.0, (dd - 0.012) / 0.016))
        k = k * k * (3 - 2 * k)
        push = k * (0.016 + 0.009 * MN.noise(v.co * 14.0) + 0.006 * MN.fractal(v.co * 45.0, 0.6, 2.0, 4))
        v.co[a] += math.copysign(push, v.co[a])
    o = P.mesh_object("block", bm)
    return item("SM_MAT_STONE_BLOCK", [part(o, "basalt_ashlar", bev=0.002, seg=1, angle=50, smooth=32)])


def stone_brick():
    """Stone Brick: basalt sawn and ground square (sharper and finer than
    the block), one arris knocked in handling."""
    _reset()
    o = P.box("brick", (0, 0, 0), (0.24, 0.115, 0.07))
    P.bevel(o, 0.0015, 2, 40)
    P.apply_all(o)
    scar(o, (0.6, -0.5, 0.6), 0.03, 0.005)
    return item("SM_MAT_STONE_BRICK", [part(o, "basalt_brick", smooth=35)])


def gravel():
    """Sharp Gravel: a heap of angular crushed basalt, 1.2-3 cm, laid up
    in courses like a real tipped heap (only the visible shell is
    modelled)."""
    _reset()
    rnd = random.Random(11)
    parts = []
    H, R0, step = 0.056, 0.08, 0.017
    layers = [i * 0.011 for i in range(6)]
    for li, z in enumerate(layers):
        R = R0 * (1 - z / H)
        Rn = R0 * (1 - (z + 0.011) / H) if li + 1 < len(layers) else 0.0
        if R <= 0.004:
            continue
        for i in range(-6, 7):
            for j in range(-6, 7):
                x = (i + 0.5 * (j % 2)) * step + rnd.uniform(-0.004, 0.004)
                y = j * step * 0.866 + rnd.uniform(-0.004, 0.004)
                r = math.hypot(x, y)
                if r > R or r < Rn - 0.012:
                    continue
                s = rnd.uniform(0.016, 0.032)
                g = hull("g", _ell_pts(9, (s, s * rnd.uniform(0.6, 0.9), s * rnd.uniform(0.45, 0.75)), rnd, 0.25))
                g.rotation_euler = (rnd.uniform(-0.5, 0.5), rnd.uniform(-0.5, 0.5), rnd.random() * TAU)
                g.location = (x, y, z + s * 0.3)
                parts.append(part(g, "basalt_gravel", flat=True))
    core = lathe_m("core", [(0.0, 0.0), (0.0, R0 * 0.9), (H * 0.8, 0.0)], 0, 24, 'Z')
    roughen(core, 0.003, 60, seed=2, sub=2)
    parts.append(part(core, "basalt_gravel", flat=True))
    return item("SM_MAT_GRAVEL_SHARP", parts)


def sack_open(name, h, r, sack, fill, squash=0.82, rim=0.008, mound=0.02, lump=0.008, folds=9, seed=1,
              view=V34, extra=(), tie=None):
    """Open sack / bag / pouch, its mouth rolled down, the load heaped
    in the mouth. tie: material kind of a drawstring cord under the rim."""
    _reset()
    dip = 0.006
    prof = [(0.0, 0.0), (0.0, r * 0.8), (0.012, r * 0.96), (h * 0.3, r * 1.03), (h * 0.7, r * 1.0), (h, r * 0.95),
            (h - dip, r * 0.88), (h - dip, 0.0)]

    def rf(a, t):
        return 1.0 + 0.035 * math.sin(folds * t + seed) * max(0.0, (a / h - 0.45) / 0.55)
    body = lathe_m("sack", prof, [0, 0, 0, 0, 0, 0, 1], 40, 'Z', rfun=rf)
    body.scale = (1.0, squash, 1.0)
    sub = body.modifiers.new("sub", 'SUBSURF')
    sub.levels = 1
    d = body.modifiers.new("d", 'DISPLACE')
    d.texture = bpy.data.textures.new("sk", 'CLOUDS')
    d.texture.noise_scale = 0.06 + 0.015 * (seed % 4)
    d.strength = lump
    parts = [part(body, [sack, fill], smooth=70)]
    top = lathe_m("load", [(h - dip - 0.002, 0.0), (h - dip - 0.002, r * 0.9), (h - dip + mound * 0.45, r * 0.62),
                           (h - dip + mound * 0.85, r * 0.3), (h - dip + mound, 0.0)], 0, 36, 'Z')
    top.scale = (1.0, squash, 1.0)
    roughen(top, mound * 0.12, 60.0, seed=seed, sub=2)
    parts.append(part(top, fill, smooth=70))
    rl = P.torus("rim", (0, 0, h - 0.002), r * 0.97, rim, 'Z', 40, 8)
    rl.scale = (1.0, squash, 1.0)
    roughen(rl, rim * 0.3, 40.0, seed=seed + 1, sub=0)
    parts.append(part(rl, sack, smooth=70))
    if tie:
        z = h - rim * 2.6
        t = P.torus("tie", (0, 0, z), r * 0.97 * (1 + 0.035 * 0.5) + 0.002, 0.0022, 'Z', 48, 6)
        t.scale = (1.0, squash, 1.0)
        parts.append(part(t, tie, smooth=60))
        a = -1.2
        rr = r + 0.004
        tail = [(math.cos(a) * rr, math.sin(a) * rr * squash, z), (math.cos(a) * (rr + 0.01), math.sin(a) * (rr + 0.012)
                                                                     * squash, z - 0.01),
                (math.cos(a) * (rr + 0.014), math.sin(a) * (rr + 0.02) * squash, z - 0.035),
                (math.cos(a) * (rr + 0.012), math.sin(a) * (rr + 0.022) * squash, z - 0.055)]
        parts.append(part(P.tube_path("tail", tail, 0.0022, 6), tie, smooth=60))
    parts += [e() for e in extra]
    return item(name, parts, view=view)


def stone_dust():
    """Stone Dust: rock flour from crushing basalt -- paler than the rock
    (fine particles scatter), in a small coarse-weave sack."""
    return sack_open("SM_MAT_STONE_DUST", 0.13, 0.075, "weave_grey", "stone_dust", mound=0.016, seed=2)


def sand_grit():
    """Grit Sand: coarse dark basaltic sand."""
    return sack_open("SM_MAT_SAND_GRIT", 0.2, 0.12, "weave_coarse", "sand_basalt", folds=7, seed=3)


def silica_sand():
    """Silica Sand: the washed, sorted fine white grade of the opaline
    sinter sand."""
    return sack_open("SM_MAT_SILICA_SAND", 0.2, 0.11, "weave", "sand_silica", squash=0.78, seed=1)


def darkglass_chunk():
    """Darkglass Chunk: tachylite (basaltic glass crowded with magnetite
    nanocrystals) -- a lump with big conchoidal scars and hackle ripples,
    black and glassy."""
    _reset()
    rnd = random.Random(8)
    o = hull("darkglass", _ell_pts(22, (0.16, 0.12, 0.09), rnd, 0.12), dissolve=1.0)
    roughen(o, 0.0015, 22, seed=2, sub=2)
    for i in range(11):   # shells of conchoidal fracture, big and small
        d = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, 0.8)))
        R = rnd.uniform(0.045, 0.1)
        scar(o, d, R, R * rnd.uniform(0.1, 0.17), seg=40)
    return item("SM_MAT_DARKGLASS_CHUNK", [part(o, "darkglass", smooth=28)])


def blackglass_plate():
    """Blackglass Plate: the dense, magnetite-poor grade sawn into a
    tabular plate and lapped flat -- mirror faces, sawn edges, one corner
    chipped in a conchoidal flake."""
    _reset()
    o = P.box("plate", (0, 0, 0), (0.19, 0.12, 0.012))
    P.bevel(o, 0.0012, 2, 40)
    P.apply_all(o)
    scar(o, (0.75, -0.55, 0.35), 0.035, 0.0045)
    for p in o.data.polygons:
        p.material_index = 0 if abs(p.normal.z) > 0.95 else 1
    return item("SM_MAT_BLACKGLASS_PLATE", [part(o, ["blackglass", "darkglass_edge"], smooth=30)], view=VTOP)


def _flake(name, L, W, T, seed, scars=4, bulb=0.0015, ridge=0.0):
    """Knapped flake, ventral face down (z = 0), striking platform at -X:
    a convex hull of a feather-thin outline, the platform and a dorsal
    ridge, then the dorsal side bitten by the shallow spherical scars of
    earlier removals (the arrises between them stay sharp). A bulb of
    percussion swells the ventral face below the platform."""
    rnd = random.Random(seed)
    pts = []
    n = 22
    for i in range(n):
        a = TAU * i / n
        rx = L / 2 * (1 + 0.1 * (rnd.random() - 0.5))
        ry = W / 2 * (1 + 0.14 * (rnd.random() - 0.5))
        x = math.cos(a) * rx
        if x < -L * 0.38:                     # the platform end is struck off square
            x = -L * 0.38 - (x + L * 0.38) * 0.25
        pts.append(Vector((x, math.sin(a) * ry * (0.75 + 0.25 * math.cos(a)), 0.0003)))
    for k in range(7):                        # dorsal ridge, highest behind the platform
        u = k / 6
        x = -L * 0.34 + L * 0.7 * u
        pts.append(Vector((x, ridge * W * math.sin(u * 3.0), T * (1 - u ** 1.6) * (0.85 + 0.15 * rnd.random()))))
    for y in (-W * 0.16, W * 0.16):          # platform
        pts.append(Vector((-L * 0.4, y, T * 0.55)))
    pts.append(Vector((-L * 0.3, 0.0, -bulb)))
    o = hull(name, pts, dissolve=1.0)
    m = o.modifiers.new("sub", 'SUBSURF')
    m.subdivision_type = 'SIMPLE'
    m.levels = 3
    P.apply_all(o)
    for i in range(scars):
        a = (i + rnd.uniform(-0.3, 0.3)) * TAU / scars
        d = (math.cos(a) * 0.55, math.sin(a) * 0.9, 1.0)
        R = rnd.uniform(0.55, 0.95) * W
        scar(o, d, R, T * rnd.uniform(0.22, 0.34), seg=36)
    roughen(o, T * 0.012, 400.0, seed=seed, sub=0, octaves=2)
    return o


def razor_shard():
    """Razor Shard: a chert flake -- conchoidal scars on the back, a flat
    ventral face with its bulb, feather edges going honey where thin;
    waxy (S2); palm-sized."""
    _reset()
    o = _flake("razor", 0.078, 0.046, 0.0105, 3, scars=7, ridge=0.08)
    return item("SM_MAT_RAZOR_SHARD", [part(o, "chert", smooth=22)], view=(0.3, -0.8, 1.0))


def strike_chip():
    """Strike Chip: a chunky flint chip, grey-black and glassy, a patch of
    chalky cortex from the nodule rind."""
    _reset()
    o = _flake("chip", 0.046, 0.036, 0.013, 7, scars=6, bulb=0.002, ridge=0.15)
    return item("SM_MAT_STRIKE_CHIP", [part(o, "flint", smooth=22)], view=(0.3, -0.8, 1.0))


def sparkstone_core():
    """Sparkstone Core: a marcasite nodule (FeS2, orthorhombic) broken
    open -- knobbly brown-tarnished skin, a bright brass-grey fracture of
    fibres radiating from the centre."""
    _reset()
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=0.042)
    o = bpy.context.active_object
    o.scale = (1.0, 0.92, 0.88)
    roughen(o, 0.005, 28, seed=5, sub=0)
    roughen(o, 0.0022, 75, seed=6, sub=0, octaves=2)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    pn = Vector((0.55, -0.1, 0.83)).normalized()
    pc = pn * 0.004
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=pc, plane_no=pn,
                           clear_outer=True)
    edges = [e for e in bm.edges if e.is_boundary]
    res = bmesh.ops.holes_fill(bm, edges=edges, sides=0)
    cap = res["faces"]
    for f in bm.faces:
        f.material_index = 0
    poked = bmesh.ops.poke(bm, faces=cap)
    capf = poked["faces"]
    spokes = list({e for f in capf for e in f.edges if not e.is_boundary and
                   all(abs((v.co - pc).dot(pn)) < 1e-4 for v in e.verts)})
    bmesh.ops.subdivide_edges(bm, edges=spokes, cuts=5, use_grid_fill=False)
    u = pn.orthogonal().normalized()
    w = pn.cross(u)
    for f in bm.faces:
        if all(abs((v.co - pc).dot(pn)) < 1e-4 for v in f.verts):
            f.material_index = 1
    MN.seed_set(3)
    for v in bm.verts:
        q = v.co - pc
        if abs(q.dot(pn)) < 1e-4:
            ang = math.atan2(q.dot(w), q.dot(u))
            rr = q.length
            v.co += pn * (0.00035 * math.sin(40 * ang + 3 * MN.noise(q * 200)) * min(1.0, rr / 0.012)
                          + 0.0025 * MN.noise(q * 35) - 0.003 * (1 - (rr / 0.04) ** 2))
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bm.to_mesh(o.data)
    bm.free()
    return item("SM_MAT_SPARKSTONE_CORE", [part(o, ["marcasite_crust", "marcasite_fresh"], smooth=40)],
                view=(0.15, -1.0, 0.45))


def sparkstone_shard():
    """Sparkstone Shard: a wedge split from a marcasite nodule along its
    radiating fibres -- bright fibrous faces, a sliver of tarnished skin."""
    _reset()
    rnd = random.Random(4)
    pts = [Vector((0.0, 0.0, 0.0)), Vector((0.004, 0.002, -0.001))]
    for i in range(16):
        a = rnd.uniform(-0.38, 0.38)
        b = rnd.uniform(-0.24, 0.24)
        r = rnd.uniform(0.044, 0.05)
        pts.append(Vector((math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b))) * r)
    for i in range(6):
        a = rnd.uniform(-0.3, 0.3)
        pts.append(Vector((rnd.uniform(0.015, 0.03), math.sin(a) * 0.012, rnd.uniform(-0.006, 0.006))))
    o = hull("shard", pts, dissolve=2.0)
    roughen(o, 0.0004, 160, seed=2, sub=3)
    rnd2 = random.Random(9)
    ph = [rnd2.uniform(0, TAU) for _ in range(3)]
    for v in o.data.vertices:       # split along the radiating fibres: fine ridges fanning from the apex
        q = v.co
        a = math.atan2(q.z, math.hypot(q.x, q.y) + 1e-6) * 3 + math.atan2(q.y, q.x + 1e-6)
        k = min(1.0, q.length / 0.012)
        v.co = q + v.normal * k * (0.00035 * math.sin(a * 55 + ph[0]) + 0.0002 * math.sin(a * 131 + ph[1]))
    o.data.update()
    me = o.data
    me.update()
    for p in me.polygons:
        c = Vector(p.center)
        p.material_index = 0 if (c.length > 0.036 and p.normal.dot(c.normalized()) > 0.75) else 1
    return item("SM_MAT_SPARKSTONE_SHARD", [part(o, ["marcasite_crust", "marcasite_fresh"], smooth=25)],
                view=(0.4, -1.0, 0.8))


def _tri_prism(name, L, r, term=0.25, cap_base=True, n=48, seed=1, apex=0.0):
    """Elbaite prism along +X: rounded-triangle (convex-sided) section,
    fine c-axis striations, a low trigonal termination at +X."""
    rnd = random.Random(seed)
    ph = [rnd.uniform(0, TAU) for _ in range(3)]

    def ring(k):
        pts = []
        for i in range(n):
            a = TAU * i / n
            rr = r * k * (1.0 + 0.21 * math.cos(3 * a) + 0.012 * math.cos(37 * a + ph[0])
                          + 0.01 * math.cos(23 * a + ph[1]) + 0.014 * math.cos(17 * a + ph[2])
                          + 0.008 * math.cos(53 * a + ph[0] * 2))
            pts.append((math.cos(a) * rr, math.sin(a) * rr))
        return pts
    secs = []
    for x, k in ((0.0, 1.0), (0.2, 1.0), (0.45, 0.99), (0.7, 0.98), (1.0 - term, 0.97)):
        secs.append((x * L, ring(k)))
    for f, k in ((0.92, 0.64), (1.0, 0.6)):   # rhombohedral facets onto a flat pedion
        secs.append(((1.0 - term + term * f) * L + (apex if f == 1.0 else 0.0), ring(k)))
    return P.loft(name, secs, axis='X', cap=True)


def frostspark_crystal():
    """Frostspark Crystal: an elbaite (tourmaline) prism cleaned and cut
    -- pale ice-blue, striated along the c-axis, rounded-triangle section,
    natural termination, the base sawn and polished flat."""
    _reset()
    o = _tri_prism("prism", 0.078, 0.0095, term=0.09, seed=3)
    o.location.x = -0.039
    return item("SM_MAT_FROSTSPARK_CRYSTAL", [part(o, "elbaite", smooth=24)], view=(0.35, -1.0, 0.45))


def frostspark_nodule():
    """Frostspark Nodule: an elbaite prism weathered out of pegmatite and
    stream-rounded -- still triangular in section, faces frosted."""
    _reset()
    o = _tri_prism("nodule", 0.042, 0.016, term=0.1, seed=5, n=36)
    o.location.x = -0.021
    P.apply_all(o)
    for v in o.data.vertices:        # tumbled: corners and ends worn back
        v.co.y *= 1.0 - 0.06 * (abs(v.co.y) / 0.02) ** 2
        v.co.z *= 1.0 - 0.06 * (abs(v.co.z) / 0.02) ** 2
    P.bevel(o, 0.004, 3, 30)
    P.apply_all(o)
    roughen(o, 0.0006, 60, seed=7, sub=1)
    return item("SM_MAT_FROSTSPARK_NODULE", [part(o, "elbaite_nodule", smooth=60)], view=(0.35, -1.0, 0.6))


def sunwire_vein():
    """Sunwire Vein: native copper grown in a calcite vein through
    amygdaloidal basalt (Keweenaw-type), the rock split along the vein:
    flat dendritic copper (branches at 60 degrees, the cubic habit) on
    the pale vein face, a few wires curling free; the copper tarnished
    brown, green brochantite in the hollows."""
    _reset()
    rnd = random.Random(21)
    rock = hull("matrix", _ell_pts(22, (0.13, 0.1, 0.075), rnd, 0.18))
    roughen(rock, 0.003, 28, seed=2, sub=2)
    zc = 0.012
    bm = bmesh.new()
    bm.from_mesh(rock.data)
    for f in bm.faces:
        f.material_index = 0
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, zc),
                           plane_no=(0.0, 0.0, 1.0), clear_outer=True)
    res = bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=0)
    bmesh.ops.triangulate(bm, faces=res["faces"])
    face = [f for f in bm.faces if all(abs(v.co.z - zc) < 1e-5 for v in f.verts)]
    for f in face:
        f.material_index = 1
    rim = [v.co.copy() for v in bm.verts if abs(v.co.z - zc) < 1e-5]
    bm.to_mesh(rock.data)
    bm.free()
    parts = [part(rock, ["basalt_matrix", "vein_calcite"], smooth=38)]

    def inside(x, y, margin=0.008):
        # within the vein face: every rim point further out than (x, y) in its direction
        d = math.hypot(x, y)
        if d < 1e-6:
            return True
        a = math.atan2(y, x)
        best = min(rim, key=lambda c: abs(math.atan2(math.sin(math.atan2(c.y, c.x) - a),
                                                     math.cos(math.atan2(c.y, c.x) - a))))
        return d < math.hypot(best.x, best.y) - margin

    segs = []

    def grow(p, ang, length, r, depth):
        n = max(2, int(length / 0.004))
        pts = [p]
        for i in range(1, n + 1):
            a = ang + rnd.uniform(-0.12, 0.12)
            q = pts[-1] + Vector((math.cos(a), math.sin(a), 0.0)) * (length / n)
            if not inside(q.x, q.y):
                break
            pts.append(q)
        if len(pts) < 2:
            return
        segs.append((pts, r))
        if depth == 0:
            return
        for i in range(1, len(pts) - 1, 2 if depth > 1 else 3):
            for s in (-1, 1):
                if rnd.random() < 0.7:
                    grow(pts[i], ang + s * math.radians(60), length * rnd.uniform(0.3, 0.45), r * 0.6, depth - 1)

    for p0, ang in (((-0.03, -0.012), 0.35), ((0.0, 0.016), -0.5), ((0.012, -0.022), 1.3)):
        grow(Vector((p0[0], p0[1], zc)), ang, 0.045, 0.0016, 2)
    for pts, r in segs:
        path = [(q.x, q.y, zc + r * 0.35) for q in pts]
        parts.append(part(P.tube_path("dendrite", path, r, 6, [r * (1 - 0.35 * i / len(path)) for i in range(len(path))]),
                          "copper_vein", smooth=60))
    for k in range(3):                       # wire habit: a few curls standing free of the face
        x0, y0 = rnd.uniform(-0.02, 0.02), rnd.uniform(-0.015, 0.015)
        h = rnd.uniform(0.012, 0.022)
        om = rnd.uniform(4.0, 6.5) * rnd.choice((-1, 1))
        ph = rnd.uniform(0, TAU)
        pts = []
        for i in range(18):
            q = i / 17
            pts.append((x0 + 0.005 * q * (math.cos(om * q + ph) - math.cos(ph)),
                        y0 + 0.005 * q * (math.sin(om * q + ph) - math.sin(ph)), zc - 0.001 + h * q))
        parts.append(part(P.tube_path("wire", pts, 0.0009, 6, [0.001 * (1 - 0.5 * i / 17) for i in range(18)]),
                          "copper_vein", smooth=60))
    return item("SM_MAT_SUNWIRE_VEIN", parts, view=(0.3, -0.8, 1.0))


def _bar(name, L, wb, wt, h, cuts=(16, 4, 3)):
    """Bar with a mould draft: wider at the top (wt) than the base (wb)."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * L, v.co.y, v.co.z * h))
    for ax, c in zip(range(3), cuts):
        bmesh.ops.subdivide_edges(bm, edges=[e for e in bm.edges if abs(e.verts[0].co[ax] - e.verts[1].co[ax]) >
                                             (L, 1.0, h)[ax] * 0.5], cuts=c, use_grid_fill=True)
    for v in bm.verts:
        k = (v.co.z / h) + 0.5
        v.co.y *= wb + (wt - wb) * k
    return P.mesh_object(name, bm)


def sunwire_ingot():
    """Sunwire Ingot: native copper smelted and cast in an open stone
    mould -- drafted sides, a puckered, shrink-pitted open face, cuprite
    tarnish with bright handled edges."""
    _reset()
    L, h = 0.13, 0.02
    o = _bar("ingot", L, 0.026, 0.034, h)
    MN.seed_set(2)
    for v in o.data.vertices:
        u = 2 * v.co.x / L
        v.co.x *= 1.0 - 0.08 * ((v.co.z / h) + 0.5)
        if v.co.z > h * 0.49:
            v.co.z -= 0.0022 * (1 - u * u) * (1 - (2 * v.co.y / 0.034) ** 2) - 0.0007 * MN.noise(v.co * 260)
    o.data.update()
    P.bevel(o, 0.0022, 2, 40)
    P.apply_all(o)
    roughen(o, 0.0004, 300, seed=4, sub=1, mask=lambda c: 1.0 if c.z > h * 0.4 else 0.25)
    return item("SM_MAT_SUNWIRE_INGOT", [part(o, "copper_ingot", smooth=35)])


def magnet_ingot():
    """Magnet Ingot: bloomery iron from magnetite + charcoal, the bloom
    forge-welded and drawn into a bar -- hammer facets, blue-black scale,
    slag stringers along the bar, the ends left ragged."""
    _reset()
    o = _bar("bar", 0.16, 0.034, 0.036, 0.028, cuts=(14, 4, 3))
    MN.seed_set(5)
    rnd = random.Random(5)
    for v in o.data.vertices:
        u = 2 * v.co.x / 0.16
        k = 1.0 - 0.22 * max(0.0, abs(u) - 0.65) / 0.35
        v.co.y *= k
        v.co.z *= k
        v.co.z += 0.002 * (1 - u * u)                      # a slight set from the anvil
        v.co += Vector([MN.noise(v.co * 22 + Vector((i * 3.1, 0, 0))) for i in range(3)]) * 0.0026
    o.data.update()
    for i in range(14):                                    # hammer blows: shallow flat-bottomed dents
        x = rnd.uniform(-0.07, 0.07)
        d = Vector((0.0, rnd.uniform(-0.6, 0.6), rnd.choice((1.0, 1.0, -1.0))))
        for v in o.data.vertices:
            if abs(v.co.x - x) < 0.011 and v.normal.dot(d.normalized()) > 0.6:
                v.co -= v.normal * 0.0009 * (1 - abs(v.co.x - x) / 0.011)
    o.data.update()
    return item("SM_MAT_MAGNET_INGOT", [part(o, "magnet_ingot", bev=0.0012, seg=1, angle=35, flat=True)])


def magnet_grain():
    """Magnet Grain: magnetite (Fe3O4) sand -- black, sub-metallic,
    glittering -- in an open tawed-leather pouch with a cord drawstring."""
    return sack_open("SM_MAT_MAGNET_GRAIN", 0.085, 0.052, "tawed", "magnetite_sand", squash=0.85, rim=0.006,
                     mound=0.014, lump=0.006, folds=6, seed=5, tie="cord")


def flux_pebble():
    """Flux Pebble: trona (Na2CO3.NaHCO3.2H2O), a soda evaporite from the
    alkaline basins -- a crusty white-grey pebble of fibrous crystal."""
    _reset()
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=1.0)
    o = bpy.context.active_object
    o.scale = (0.029, 0.022, 0.016)
    roughen(o, 0.0028, 30, seed=3, sub=0)
    roughen(o, 0.0018, 120, seed=4, sub=0, octaves=2)
    roughen(o, 0.0007, 380, seed=5, sub=0, octaves=1)
    return item("SM_MAT_FLUX_PEBBLE", [part(o, "trona", smooth=50)], view=(0.35, -1.0, 0.7))


def bitter_crystal():
    """Bitter Crystal: a scrape of brine-pool crust -- fibrous white
    epsomite ('bitter salt', MgSO4.7H2O) bearing glassy alum octahedra
    (KAl(SO4)2.12H2O, the tawing salt)."""
    _reset()
    rnd = random.Random(6)
    base = hull("crust", _ell_pts(18, (0.09, 0.07, 0.022), rnd, 0.1))
    roughen(base, 0.0015, 60, seed=2, sub=2)
    parts = [part(base, "epsomite", smooth=40)]
    for i in range(10):
        a = rnd.uniform(0.004, 0.011)
        x, y = rnd.uniform(-0.03, 0.03), rnd.uniform(-0.022, 0.022)
        z = ztop(base, x, y, 0.008) + a * rnd.uniform(0.1, 0.45)
        parts.append(part(octa("alum", a, (x, y, z), (rnd.uniform(0, 0.6), rnd.uniform(0, 0.6), rnd.uniform(0, TAU))),
                          "alum", flat=True))
    for t in range(3):
        cx, cy = rnd.uniform(-0.03, 0.03), rnd.uniform(-0.02, 0.02)
        cz = ztop(base, cx, cy, 0.008) - 0.001
        for k in range(8):
            d = Vector((rnd.gauss(0, 0.45), rnd.gauss(0, 0.45), 1.0)).normalized()
            ln = rnd.uniform(0.007, 0.014)
            p0 = Vector((cx, cy, cz))
            parts.append(part(P.cylinder_between("needle", p0, p0 + d * ln, 0.0006, 5, radius1=0.0002), "epsomite",
                              flat=True))
    return item("SM_MAT_BITTER_CRYSTAL", parts, view=(0.35, -0.9, 0.9))


def vitrified_nodule():
    """Vitrified Nodule: impact glass (a heat event fused the ground) --
    a frothy, lumpy bottle-green-black glass, pitted with vesicles."""
    _reset()
    rnd = random.Random(12)
    balls = [((0, 0, 0), 0.036, (1.15, 0.95, 0.85))]
    for i in range(5):
        d = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, 0.6))).normalized()
        balls.append((tuple(d * 0.026), rnd.uniform(0.014, 0.022), (1, 1, 1)))
    o = blob("nodule", balls, 0.0025)
    roughen(o, 0.0025, 25, seed=3, sub=0)
    for i in range(12):
        d = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, 1)))
        R = rnd.uniform(0.0025, 0.006)
        scar(o, d, R, R * rnd.uniform(0.6, 1.1), seg=16)
    return item("SM_MAT_VITRIFIED_NODULE", [part(o, "impact_glass", smooth=50)])


def tar_glob():
    """Tar Glob: natural bitumen from a seep -- a slumped, dead-black,
    wet-glossy glob with a drawn string, dust caught on it."""
    _reset()
    o = blob("tar", [((0, 0, 0), 0.04, (1.3, 1.0, 0.6)), ((0.03, 0.015, 0.006), 0.022, (1, 1, 0.8)),
                     ((-0.03, -0.01, 0.004), 0.024, (1, 1, 0.7)), ((0.055, 0.01, 0.0), 0.012, (1.4, 0.8, 0.6))],
             0.0028, floor=-0.016, slump=0.02)
    roughen(o, 0.0012, 30, seed=2, sub=0)
    pts = [(0.06, 0.012, 0.0), (0.075, 0.018, 0.006), (0.09, 0.02, 0.004), (0.1, 0.022, -0.008), (0.104, 0.023, -0.015)]
    s = part(P.tube_path("string", pts, 0.002, 8, [0.005, 0.0024, 0.0016, 0.0018, 0.003]), "tar", smooth=60)
    return item("SM_MAT_TAR_GLOB", [part(o, "tar", smooth=60), s])


def resin_nodule():
    """Resin Nodule: a hardened tear of terpenoid resin from a sap line
    -- an amber run with flow ripples, honey-pale where thin."""
    _reset()
    L = 0.042
    prof = [(0.0, 0.0)]
    for i in range(1, 20):
        z = L * i / 20
        t = z / L
        prof.append((z, 0.0125 * math.sin(math.pi * min(1.0, t ** 0.75)) ** 0.8 * (1 - 0.25 * t)
                     * (1 + 0.04 * math.sin(t * 19))))
    prof.append((L, 0.0))

    def rf(a, t):
        return 1.0 + 0.06 * math.sin(2 * t + a * 120) + 0.04 * math.sin(3 * t + 1.0)
    o = lathe_m("resin", prof, 0, 32, 'Z', rfun=rf)
    for v in o.data.vertices:
        t = v.co.z / L
        v.co.x += 0.007 * t * t
        v.co.y *= 0.85
    o.data.update()
    roughen(o, 0.0003, 120, seed=3, sub=1, smooth_sub=True)
    P.rotate(o, 'Y', 72)
    return item("SM_MAT_RESIN_NODULE", [part(o, "resin", smooth=60)], view=(0.3, -1.0, 0.7))


def wax_clump():
    """Wax Clump: wax esters scraped from a wild nest, kneaded into a
    soft clump -- cream, waxy, thumb-pressed."""
    _reset()
    o = blob("wax", [((0, 0, 0), 0.032, (1.2, 1.0, 0.7)), ((0.025, 0.012, 0.006), 0.022, (1, 1, 0.8)),
                     ((-0.022, -0.01, 0.004), 0.024, (1, 1, 0.75)), ((0.0, 0.02, 0.012), 0.016, (1, 1, 1))],
             0.0024, floor=-0.016, slump=0.05)
    dent(o, (0.01, -0.005, 0.03), 0.014, 0.004)
    dent(o, (-0.02, 0.015, 0.025), 0.011, 0.003)
    roughen(o, 0.0006, 70, seed=2, sub=0)
    return item("SM_MAT_WAX_CLUMP", [part(o, "wax_clump", smooth=60)], view=(0.35, -1.0, 0.8))


def clay_binding():
    """Binding Clay: a kneaded lump of sticky clay weathered from basalt
    -- grey-brown, damp satin sheen, finger presses."""
    _reset()
    o = blob("clay", [((0, 0, 0), 0.055, (1.25, 1.0, 0.65)), ((0.04, 0.02, 0.01), 0.035, (1, 1, 0.8)),
                      ((-0.04, -0.015, 0.006), 0.038, (1, 1, 0.75))], 0.0035, floor=-0.03, slump=0.03)
    for c, r, d in (((0.02, -0.01, 0.04), 0.022, 0.009), ((-0.03, 0.02, 0.036), 0.019, 0.008),
                    ((0.05, 0.03, 0.02), 0.017, 0.007), ((-0.05, -0.03, 0.018), 0.016, 0.006)):
        dent(o, c, r, d)
    roughen(o, 0.0018, 35, seed=2, sub=0)
    roughen(o, 0.0005, 160, seed=3, sub=0, octaves=2)
    return item("SM_MAT_CLAY_BINDING", [part(o, "clay_wet", smooth=60)], view=(0.35, -1.0, 0.8))


def clear_grit():
    """Clear Grit: opaline sinter grit (opal-A / opal-CT, the Rift's
    diatomite analog) heaped on a sieve -- a Velvetspine bentwood hoop
    over a coarse woven fibre mesh, as it is worked (sieve, wash)."""
    _reset()
    parts = [part(lathe_m("hoop", [(0.0, 0.148), (0.055, 0.148), (0.055, 0.155), (0.0, 0.155)], 0, 64, 'Z',
                          closed=True), "velvetspine_hoop", smooth=40)]
    parts.append(part(lathe_m("mesh", [(0.008, 0.0), (0.008, 0.149), (0.011, 0.149), (0.011, 0.0)], 0, 64, 'Z'),
                      "weave_coarse", smooth=40))
    g = lathe_m("grit", [(0.009, 0.0), (0.009, 0.14), (0.02, 0.12), (0.034, 0.07), (0.04, 0.0)], 0, 48, 'Z')
    roughen(g, 0.003, 30.0, seed=4, sub=2)
    parts.append(part(g, "sand_clear", smooth=60))
    for k in range(4):   # cord lashing where the hoop's ends overlap
        z = 0.012 + 0.01 * k
        t = P.torus("lash", (0.1515, 0.0, z), 0.0058, 0.0016, 'Y', 12, 6)
        t.scale = (1.0, 1.0, 0.55)
        parts.append(part(t, "cord", smooth=60))
    return item("SM_MAT_CLEAR_GRIT", parts, view=(0.3, -1.0, 0.8))


# ─── Fire and kiln goods ────────────────────────────────────────────

def charcoal_chunk():
    """Charcoal Chunk: Glassbark split and carbonised in a clamp kiln --
    a wedge that kept its wood fibre, cracked across the grain into
    cubical checks, black with a silvery graphitic sheen."""
    _reset()
    rnd = random.Random(3)
    pts = []
    for x in (-0.065, -0.03, 0.0, 0.03, 0.065):
        pts.append(Vector((x + rnd.uniform(-0.004, 0.004), 0.0, -0.035 + rnd.uniform(-0.003, 0.003))))
        for a in (-0.65, -0.3, 0.0, 0.3, 0.65):
            r = 0.058 * rnd.uniform(0.94, 1.0)
            pts.append(Vector((x + rnd.uniform(-0.004, 0.004), math.sin(a) * r, math.cos(a) * r - 0.035)))
    o = hull("charcoal", pts, dissolve=2.0)
    roughen(o, 0.002, 35, seed=4, sub=2)
    x = -0.05
    while x < 0.05:
        w = rnd.uniform(0.0015, 0.0035)
        dep = rnd.uniform(0.006, 0.016)
        sk = rnd.uniform(-0.004, 0.004)
        cut = P.profile_extrude("check", [(x - w + sk, 0.03), (x + w + sk, 0.03), (x + 0.0003, 0.023 - dep),
                                          (x - 0.0003, 0.023 - dep)], 0.13)
        cut.rotation_euler = (0.0, 0.0, rnd.uniform(-0.12, 0.12))
        P.apply_all(cut)
        P.boolean_cut(o, cut)
        x += rnd.uniform(0.018, 0.03)
    return item("SM_MAT_CHARCOAL_CHUNK", [part(o, "charcoal", smooth=35)])


def wood_ash():
    """Wood Ash Bag: potash-rich ash (K2CO3 + silica phytolith ash) from the
    charcoal burn, flecked with char, in a dusty fibre bag."""
    return sack_open("SM_MAT_WOOD_ASH_BAG", 0.16, 0.085, "weave_grey", "ash", mound=0.022, seed=6)


def lime_powder():
    """Lime Powder: quicklime (CaO) burnt from vent travertine -- chalk
    white, dead matte, kept dry in a stiff rawhide bag."""
    return sack_open("SM_MAT_LIME_POWDER", 0.14, 0.08, "rawhide_bag", "lime", squash=0.75, rim=0.006, lump=0.011,
                     folds=7, seed=7, tie="cord")


def mortar_paste():
    """Mortar Paste: lime + clay + basalt grit worked to a paste in a
    turned Slagroot bowl, trowel-ridged."""
    _reset()
    prof = _spline([(0.0, 0.05), (0.004, 0.09), (0.025, 0.118), (0.055, 0.13), (0.062, 0.128)], 3)
    prof = [(0.0, 0.0)] + prof + [(0.06, 0.12), (0.035, 0.105), (0.035, 0.0)]
    bowl = part(lathe_m("bowl", prof, 0, 56, 'Z'), "slagroot", smooth=50)
    paste = lathe_m("paste", [(0.034, 0.0), (0.034, 0.108), (0.05, 0.11), (0.066, 0.08), (0.076, 0.03),
                              (0.078, 0.0)], 0, 48, 'Z')
    roughen(paste, 0.003, 30, seed=5, sub=2)
    for v in paste.data.vertices:
        if v.co.z > 0.052:
            v.co.z += 0.0022 * math.sin(v.co.x * 160 + 0.6 * v.co.y * 160)
    paste.data.update()
    return item("SM_MAT_MORTAR_PASTE", [bowl, part(paste, "mortar", smooth=55)], view=(0.3, -1.0, 0.9))


def brick_fired():
    """Fired Brick: hand-struck from iron-bearing clay, kiln-fired red --
    soft arrises, a frog in the bed face, fire flashing."""
    _reset()
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * 0.215, v.co.y * 0.1025, v.co.z * 0.065))
    o = P.mesh_object("brick", bm)
    P.bevel(o, 0.004, 3, 40)
    P.apply_all(o)
    frog = P.box("frog", (0, 0, 0.03), (0.11, 0.045, 0.014))
    P.bevel(frog, 0.004, 2, 40)
    P.apply_all(frog)
    P.boolean_cut(o, frog)
    roughen(o, 0.0008, 45, seed=3, sub=2)
    return item("SM_MAT_BRICK_FIRED", [part(o, "brick", smooth=40)])


def ceramic_tile():
    """Ceramic Tile: stoneware, its top caught a natural ash glaze in the
    firing (wood ash + the body's silica melt to glass) -- olive runs on
    a buff body."""
    _reset()
    o = P.box("tile", (0, 0, 0), (0.15, 0.15, 0.012))
    m = o.modifiers.new("sub", 'SUBSURF')
    m.subdivision_type = 'SIMPLE'
    m.levels = 3
    P.apply_all(o)
    for v in o.data.vertices:
        v.co.z += 0.0012 * (1 - (v.co.x / 0.075) ** 2) * (1 - (v.co.y / 0.075) ** 2)
    return item("SM_MAT_CERAMIC_TILE", [part(o, "tile", bev=0.0016, seg=2, angle=40, smooth=35)], view=VTOP)


def ceramic_pipe():
    """Ceramic Pipe: a bell-and-spigot stoneware drain pipe, soda-glazed
    (Flux Pebble soda vaporised in the kiln) to an orange-peel brown."""
    _reset()
    prof = [(-0.16, 0.027), (-0.16, 0.035), (0.092, 0.035), (0.104, 0.049), (0.16, 0.049), (0.162, 0.046),
            (0.16, 0.038), (0.106, 0.037), (0.1, 0.027)]
    o = lathe_m("pipe", prof, 0, 48, 'X', closed=True)
    return item("SM_MAT_CERAMIC_PIPE", [part(o, "pipe", smooth=50)], view=VLONG)


def ceramic_crucible():
    """Ceramic Crucible: a refractory (kaolin + grog) crucible with the
    classic triangular pouring mouth, fire-blackened outside, dark glassy
    fayalite slag pooled in the bottom."""
    _reset()
    h = 0.105

    def rf(a, t):
        k = max(0.0, (a - 0.02) / (h - 0.02)) ** 2
        return 1.0 + 0.16 * k * math.cos(3 * t)
    prof = [(0.0, 0.0), (0.0, 0.026), (0.006, 0.033), (0.03, 0.042), (h - 0.004, 0.052), (h, 0.051),
            (h, 0.046), (0.03, 0.035), (0.016, 0.024), (0.016, 0.0)]
    o = lathe_m("crucible", prof, 0, 48, 'Z', rfun=rf)
    slag = lathe_m("slag", [(0.015, 0.0), (0.015, 0.026), (0.022, 0.024), (0.027, 0.012), (0.028, 0.0)], 0, 32, 'Z')
    roughen(slag, 0.0008, 90, seed=3, sub=1)
    parts = [part(o, "pipe", smooth=50), part(slag, "impact_glass", smooth=60)]
    C = _centre(parts)
    body = _ceramic("Crucible", body=(0.78, 0.76, 0.72), dark=(0.62, 0.6, 0.56), rough=0.86, speck=0.06,
                    soot=(0.0 - C.z, 0.1 - C.z))
    _mat_slot(parts[0], 0, body)
    return item("SM_MAT_CERAMIC_CRUCIBLE", parts, view=(0.3, -0.8, 1.0))


def _jar(name, outer_keys, rim, inner, fill_z, vessel, content, view=(0.35, -1.0, 0.75), extra=None, segs=48,
         rf=None):
    """Open vessel with a content surface: outer spline, rim points, inner
    wall points down to fill_z, then the content disc."""
    outer = _spline(outer_keys, 3)
    prof = [(0.0, 0.0)] + outer + rim + inner + [(fill_z, 0.0)]
    mats = [0] * (len(prof) - 2) + [1]
    jar = part(lathe_m("jar", prof, mats, segs, 'Z', rfun=rf), [vessel, content], smooth=55)
    parts = [jar]
    if extra:
        parts += extra(outer)
    return item(name, parts, view=view)


def pitch_jar():
    """Pitch Jar: dry-distilled resin tar (the birch-tar hafting glue) in
    an ash-glazed stoneware jar, a Velvetspine stirring stick set in it,
    pitch over the lip."""
    _reset()
    pitch = mat("pitch")

    def extra(outer):
        out = [part(P.cylinder_between("stick", (0.008, -0.004, 0.11), (0.04, -0.03, 0.29), 0.006, 12),
                    "velvetspine_stick", smooth=50)]
        out.append(part(P.tube_path("coat", [(0.009, -0.005, 0.118), (0.014, -0.009, 0.14), (0.018, -0.0125, 0.16)],
                                    0.008, 12, [0.009, 0.0078, 0.0068]), pitch, smooth=55))
        a = -1.1
        pts, radii = [], []
        for k in range(8):
            z = 0.168 - k * 0.007
            rr = (_interp(outer, min(z, 0.162)) + 0.0018) if z < 0.164 else 0.044
            pts.append((math.cos(a) * rr, math.sin(a) * rr, z))
            radii.append(0.0034 - 0.0002 * k + (0.0016 if k == 7 else 0.0))
        out.append(part(P.tube_path("drip", pts, 0.003, 8, radii), pitch, smooth=60))
        return out
    return _jar("SM_MAT_PITCH_JAR",
                [(0.0, 0.045), (0.005, 0.056), (0.04, 0.07), (0.1, 0.072), (0.13, 0.062), (0.146, 0.046),
                 (0.155, 0.04), (0.162, 0.043)],
                [(0.167, 0.044), (0.169, 0.04)], [(0.166, 0.036), (0.155, 0.035), (0.142, 0.042), (0.134, 0.05)],
                0.134, "tile", pitch, extra=extra)


def sour_brine_jar():
    """Sour Brine Jar: acid sulfate brine (Fe3+ from oxidising iron
    sulfide) in an unglazed earthenware pot; the brine wicks through the
    porous wall and blooms a white-and-yellow salt crust (alum, epsomite,
    ferric sulfate) round the rim."""
    _reset()
    brine = _liquid("Brine", (0.28, 0.09, 0.02), (0.62, 0.33, 0.08), rough=0.03, ior=1.37)
    outer = _spline([(0.0, 0.05), (0.01, 0.065), (0.05, 0.082), (0.09, 0.079), (0.118, 0.07), (0.126, 0.0715)], 3)
    prof = [(0.0, 0.0)] + outer + [(0.13, 0.071), (0.128, 0.065), (0.112, 0.068), (0.108, 0.069), (0.108, 0.0)]
    mats = [0] * (len(prof) - 2) + [1]
    jar = part(lathe_m("jar", prof, mats, 48, 'Z'), ["earthenware", brine], smooth=55)
    t = P.torus("crust", (0, 0, 0.127), 0.0705, 0.0042, 'Z', 48, 8)
    roughen(t, 0.0018, 120, seed=4, sub=1)
    parts = [jar, part(t, "crust_rim", smooth=50)]
    # the salt bloom sits in a band below the rim, in final object space
    # (origin = bounds centre)
    C = _centre(parts)
    _mat_slot(jar, 0, _ceramic("Earthenware_Bloom", body=(0.64, 0.4, 0.27), dark=(0.48, 0.27, 0.17), rough=0.88,
                               band=(0.07 - C.z, 0.125 - C.z, (0.9, 0.88, 0.8), 1.0)))
    return item("SM_MAT_SOUR_BRINE_JAR", parts, view=(0.35, -1.0, 0.75))


def glass_dust():
    """Glass Dust: ground colonist glass (Grinder) -- white, glittering
    -- in a short open glass jar."""
    _reset()
    return _jar("SM_MAT_GLASS_DUST",
                [(0.0, 0.031), (0.004, 0.035), (0.05, 0.036), (0.062, 0.032), (0.066, 0.028), (0.07, 0.028)],
                [(0.073, 0.03), (0.075, 0.0285), (0.074, 0.026)], [(0.068, 0.0255), (0.066, 0.0258)],
                0.066, "cglass", "glass_dust", view=(0.3, -0.9, 0.9), extra=lambda outer: [
                    part(roughen(lathe_m("heap", [(0.064, 0.0), (0.064, 0.0258), (0.07, 0.02), (0.076, 0.009),
                                                  (0.078, 0.0)], 0, 32, 'Z'), 0.0008, 90, seed=3, sub=1),
                         "glass_dust", smooth=60)])


# ─── Colonist glass ─────────────────────────────────────────────────

def glass_sheet():
    """Clear Glass Sheet: cast on a table at the Kiln Furnace -- faint
    ripple in the surface, fire-rounded edges, iron-green when seen edge
    on, seed bubbles."""
    _reset()
    o = P.box("sheet", (0, 0, 0), (0.3, 0.24, 0.005))
    P.bevel(o, 0.0022, 2, 40)
    P.apply_all(o)
    m = o.modifiers.new("sub", 'SUBSURF')
    m.subdivision_type = 'SIMPLE'
    m.levels = 2
    P.apply_all(o)
    MN.seed_set(4)
    for v in o.data.vertices:
        v.co.z += 0.0007 * MN.noise(Vector((v.co.x * 9, v.co.y * 9, 0.5)))
    return item("SM_MAT_GLASS_SHEET", [part(o, "cglass_sheet", smooth=40)], view=VTOP)


def glass_tempered():
    """Tempered Glass Sheet: thicker, dead flat, the edges ground and
    arrised (frosted) before the air-quench."""
    _reset()
    o = P.box("sheet", (0, 0, 0), (0.3, 0.24, 0.006))
    P.bevel(o, 0.0012, 2, 40)
    P.apply_all(o)
    for p in o.data.polygons:
        p.material_index = 0 if abs(p.normal.z) > 0.95 else 1
    return item("SM_MAT_GLASS_TEMPERED", [part(o, ["cglass_tempered", "cglass_ground"], smooth=40)], view=VTOP)


def glass_shard():
    """Glass Shard: a broken piece of sheet -- uniform thickness, curved
    conchoidal break edges, sharp corners, iron-green edges."""
    _reset()
    rnd = random.Random(3)
    corners = [(-0.052, -0.008), (-0.006, -0.03), (0.046, -0.016), (0.018, 0.024), (-0.028, 0.02)]
    out = []
    for (x0, y0), (x1, y1) in zip(corners, corners[1:] + corners[:1]):
        bow = rnd.uniform(-0.12, 0.12)
        nx, ny = -(y1 - y0), (x1 - x0)
        for k in range(6):
            t = k / 6
            b = bow * math.sin(math.pi * t)
            out.append((x0 + (x1 - x0) * t + nx * b, y0 + (y1 - y0) * t + ny * b))
    bm = bmesh.new()
    f = bm.faces.new([bm.verts.new((x, y, 0.0)) for x, y in out])
    if f.normal.z < 0:
        f.normal_flip()
    ex = bmesh.ops.extrude_face_region(bm, geom=[f])
    bmesh.ops.translate(bm, verts=[v for v in ex["geom"] if isinstance(v, bmesh.types.BMVert)], vec=(0, 0, 0.005))
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method='BEAUTY', ngon_method='BEAUTY')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object("shard", bm)
    for p in o.data.polygons:
        p.material_index = 0 if abs(p.normal.z) > 0.9 else 1
    return item("SM_MAT_GLASS_SHARD", [part(o, ["cglass", "cglass_break"], smooth=30)], view=VTOP)


def glass_bottle():
    """Glass Bottle: free-blown soda-lime glass -- a little lopsided, a
    pushed-up base, an applied lip, a whittled Velvetspine stopper."""
    _reset()
    prof = [(0.012, 0.0), (0.004, 0.02), (0.0, 0.034), (0.006, 0.038), (0.06, 0.039), (0.13, 0.037), (0.15, 0.03),
            (0.166, 0.016), (0.186, 0.0125), (0.208, 0.012), (0.211, 0.0148), (0.221, 0.0148), (0.224, 0.0118),
            (0.222, 0.0095), (0.205, 0.0095), (0.2, 0.0)]

    def rf(a, t):
        return 1.0 + 0.018 * math.cos(t + 0.4) * (a / 0.2)
    b = part(lathe_m("bottle", prof, 0, 48, 'Z', rfun=rf), "cglass", smooth=55)
    s = part(lathe_m("stopper", [(0.205, 0.0), (0.205, 0.0092), (0.224, 0.0097), (0.234, 0.011), (0.243, 0.0105),
                                 (0.245, 0.0)], 0, 24, 'Z'), "velvetspine_stick", smooth=50)
    return item("SM_MAT_GLASS_BOTTLE", [b, s], view=(0.3, -1.0, 0.35))


def glass_tube():
    """Glass Tube: drawn colonist glass, the cut ends fire-polished round."""
    _reset()
    prof = [(-0.125, 0.006), (0.125, 0.006), (0.1258, 0.0063), (0.1262, 0.00675), (0.1258, 0.0072), (0.125, 0.0075),
            (-0.125, 0.0075), (-0.1258, 0.0072), (-0.1262, 0.00675), (-0.1258, 0.0063)]
    return item("SM_MAT_GLASS_TUBE", [part(lathe_m("tube", prof, 0, 32, 'X', closed=True), "cglass", smooth=50)],
                view=VLONG)


# ─── Hide and fibre ─────────────────────────────────────────────────

def raw_hide():
    """Raw Hide: stripped, fleshed and rolled hair-side out for carrying.
    There is no fur on the Rift: the hair side is pebble-grain skin with
    glinting opal seams; the scraped flesh side shows in the spiral ends.
    Tied with fibre cord."""
    _reset()
    L, turns, r0, gap = 0.58, 2.3, 0.028, 0.0115
    MN.seed_set(9)

    def fn(u, v):
        phi = TAU * turns * u
        r = r0 + gap * phi / TAU + 0.0018 * MN.noise(Vector((phi * 0.9, v * 4.0, 0.2)))
        x = (v - 0.5) * L * (1.0 + 0.07 * MN.noise(Vector((phi * 0.6, 3.0 if v > 0.5 else -3.0, 0.2))))
        return (x, math.cos(phi) * r, math.sin(phi) * r)
    o, bm = grid_sheet("hide", int(turns * 48), 14, fn)
    bm.free()
    _orient(o, lambda c: (0.0, c[1], c[2]))
    slots(o, ["hide_hair", "hide_flesh"])
    solidify(o, 0.004)
    parts = [part(o, ["hide_hair", "hide_flesh"], smooth=55)]
    rout = r0 + gap * turns + 0.006
    for x in (-0.16, 0.17):
        parts.append(part(P.torus("tie", (x, 0, 0), rout, 0.0032, 'X', 40, 6), "cord", smooth=60))
    return item("SM_MAT_RAW_HIDE", parts, view=(0.35, -1.0, 0.45), res=2048)


def leather_sheet():
    """Leather Sheet: alum-tawed hide (Tanning Salts: Bitter Crystal alum
    + wood ash + sour brine) -- pale and soft, trimmed square on three
    sides, the natural belly edge left on the fourth, a corner lifting."""
    _reset()
    MN.seed_set(3)

    def fn(u, v):
        x = (u - 0.5) * 0.56
        y = (v - 0.5) * 0.42
        if v > 0.5:
            y *= 1.0 + 0.16 * MN.noise(Vector((u * 6.0, 1.3, 0.0))) * (v - 0.5) * 2
        k = max(0.0, (u - 0.6) / 0.4) * max(0.0, (v - 0.5) / 0.5)
        z = 0.07 * k * k + 0.008 * MN.noise(Vector((u * 2.5, v * 2.5, 2.0))) + 0.0025 * MN.noise(
            Vector((u * 9, v * 9, 4.0)))
        return (x, y, z)
    o, bm = grid_sheet("leather", 36, 28, fn)
    bm.free()
    _orient(o, lambda c: (0.0, 0.0, 1.0))
    slots(o, ["tawed_grain", "tawed_flesh"])
    solidify(o, 0.0032)
    return item("SM_MAT_LEATHER_SHEET", [part(o, ["tawed_grain", "tawed_flesh"], smooth=50)], view=(0.3, -0.8, 0.8),
                res=2048)


def sinew_strand():
    """Sinew Strand: dried tendon split into flat strands -- translucent
    honey-amber, fine parallel fibres -- tied in a hank with a sinew
    wrap."""
    _reset()
    rnd = random.Random(8)
    parts = []
    for k in range(12):
        y, z = rnd.gauss(0, 0.004), rnd.gauss(0, 0.0018)
        ln = rnd.uniform(0.22, 0.28)
        w = rnd.uniform(0.0016, 0.0024)
        pts = [(-ln / 2 + ln * i / 10, y + 0.005 * math.sin(i * 0.8 + k) * (abs(i - 5) / 5) ** 1.5,
                z + 0.003 * math.cos(i * 1.1 + k) * (abs(i - 5) / 5)) for i in range(11)]
        t = P.tube_path("fibre", pts, w, 8, [w * (1 - 0.45 * (abs(i - 5) / 5) ** 2) for i in range(11)])
        for v in t.data.vertices:
            v.co.z = z + (v.co.z - z) * 0.3
        t.data.update()
        parts.append(part(t, "sinew_strand", smooth=60))
    for x in (-0.006, -0.002, 0.002, 0.006):
        tt = P.torus("wrap", (x, 0, 0), 0.0098, 0.0011, 'X', 24, 6)
        tt.scale = (1.0, 1.0, 0.55)
        parts.append(part(tt, "sinew_strand", smooth=60))
    return item("SM_MAT_SINEW_STRAND", parts, view=(0.3, -1.0, 0.7))


def fiber_bundle():
    """Fiber Bundle: a hank of retted, scutched bast fibre (Spiral Reed /
    Threadmold) -- folded double, tied near the fold, the cut tails
    splaying; straw-tan satin with sparse phytolith glints."""
    _reset()
    rnd = random.Random(5)
    spine = []
    for i in range(14):
        spine.append(Vector((-0.2 + 0.38 * i / 13, -0.012, 0.0)))
    for k in range(1, 8):
        a = -math.pi / 2 + math.pi * k / 8
        spine.append(Vector((0.18 + 0.012 * math.cos(a), 0.012 * math.sin(a), 0.0)))
    for i in range(14):
        spine.append(Vector((0.18 - 0.38 * i / 13, 0.012, 0.0)))
    core = P.tube_path("core", [tuple(p) for p in spine], 0.0085, 10)
    for v in core.data.vertices:
        v.co.z *= 0.6
    core.data.update()
    parts = [part(core, "bast", smooth=60)]
    for s in range(22):                       # surface strands, each wandering through the hank
        a = TAU * s / 22 + rnd.uniform(-0.1, 0.1)
        ph = rnd.uniform(0, TAU)
        path = []
        for j, p in enumerate(spine):
            nxt = spine[min(j + 1, len(spine) - 1)] - spine[max(j - 1, 0)]
            side = Vector((-nxt.y, nxt.x, 0.0)).normalized()
            aa = a + 0.35 * math.sin(j * 0.45 + ph)
            q = p + side * math.cos(aa) * 0.0086 + Vector((0, 0, math.sin(aa) * 0.0058))
            path.append(tuple(q))
        cut = rnd.randint(0, 2)
        parts.append(part(P.tube_path("strand", path[cut:len(path) - rnd.randint(0, 2)], 0.0016, 4), "bast",
                          smooth=60))
    for k in range(20):
        y0 = rnd.choice((-0.012, 0.012)) + rnd.gauss(0, 0.004)
        z0 = rnd.gauss(0, 0.003)
        sp = Vector((rnd.gauss(0, 0.012), rnd.gauss(0, 0.012), rnd.gauss(0, 0.004)))
        fp = [(-0.19, y0, z0), (-0.23, y0 + sp.y * 0.5, z0 + sp.z * 0.5), (-0.27 - rnd.uniform(0, 0.02), y0 + sp.y,
                                                                        z0 + sp.z - 0.004)]
        parts.append(part(P.tube_path("tail", fp, 0.0008, 5, [0.0011, 0.0008, 0.0004]), "bast", smooth=60))
    for x in (0.115, 0.122, 0.129):
        t = P.torus("tie", (x, 0, 0), 0.025, 0.0016, 'X', 32, 6)
        t.scale = (1.0, 1.0, 0.42)
        parts.append(part(t, "rope", smooth=60))
    return item("SM_MAT_FIBER_BUNDLE", parts, view=(0.3, -1.0, 0.7))


def binding_rope():
    """Binding Rope: reverse-wrap twined bast cord, coiled and bound with
    its own tail, the end hanging free."""
    _reset()
    d, R, turns, n = 0.011, 0.11, 6, 40
    rnd = random.Random(2)
    pts = []
    for i in range(turns * n + 1):
        t = TAU * i / n
        k = i / n
        rr = R + 0.01 * math.sin(k * 2.1 + 0.4) + 0.004 * math.sin(t * 2 + k)
        pts.append((math.cos(t) * rr, math.sin(t) * rr, d * 0.5 + 0.009 * (0.5 + 0.5 * math.sin(k * 3.3))
                    + 0.0015 * math.sin(t * 3 + k)))
    last = Vector(pts[-1])
    for j in range(1, 7):
        pts.append((last.x + 0.03 * j, last.y - 0.012 * j, max(d * 0.5, last.z - 0.012 * j)))
    parts = [part(P.tube_path("coil", pts, d / 2, 10), "rope", smooth=60)]
    for off in (-0.012, -0.006, 0.0, 0.006, 0.012):
        t = P.torus("wrap", (-R, off, 0.0112), 0.0205, d * 0.4, 'Y', 32, 8)
        t.scale = (1.05, 1.0, 0.62)
        parts.append(part(t, "rope", smooth=60))
    return item("SM_MAT_BINDING_ROPE", parts, view=(0.3, -0.9, 0.9))


def rope_reel():
    """Rope Reel: Binding Rope wound on a Glassbark reel, a Velvetspine
    axle peg, the free end hanging."""
    _reset()
    d = 0.012
    parts = []
    for x in (-0.1, 0.1):
        parts.append(part(lathe_m("flange", [(x - 0.009, 0.0), (x - 0.009, 0.135), (x - 0.007, 0.14), (x + 0.007, 0.14),
                                             (x + 0.009, 0.135), (x + 0.009, 0.0)], 0, 56, 'X'),
                          "glassbark_y", smooth=40))
    parts.append(part(lathe_m("peg", [(-0.13, 0.0), (-0.13, 0.012), (0.13, 0.012), (0.13, 0.0)], 0, 16, 'X'),
                      "velvetspine_x", smooth=40))
    parts.append(part(lathe_m("under", [(-0.091, 0.0), (-0.091, 0.088), (0.091, 0.088), (0.091, 0.0)], 0, 48, 'X'),
                      "rope", smooth=40))
    turns = 15
    pts = []
    for i in range(turns * 32 + 1):
        t = TAU * i / 32
        x = -0.085 + 0.17 * i / (turns * 32)
        rr = 0.094 + 0.0008 * math.sin(t * 3)
        pts.append((x, math.cos(t) * rr, math.sin(t) * rr))
    last = Vector(pts[-1])
    a0 = math.atan2(last.z, last.y)
    for j in range(1, 6):
        a = a0 + 0.25 * j
        pts.append((last.x + 0.002 * j, math.cos(a) * 0.098, math.sin(a) * 0.098 - 0.03 * max(0, j - 2)))
    parts.append(part(P.tube_path("wind", pts, d / 2, 8), "rope", smooth=60))
    return item("SM_MAT_ROPE_REEL", parts, view=(0.55, -1.0, 0.45))


def cloth_patch():
    """Cloth Patch: a square of hand-woven native fibre cloth folded
    once."""
    _reset()
    rf = 0.0018
    MN.seed_set(6)

    def fn(u, v):
        x = (u - 0.5) * 0.22
        s = -0.11 + v * (0.22 + math.pi * rf)
        if s < 0:
            y, z = s, 0.0
        elif s <= math.pi * rf:
            a = s / rf
            y, z = rf * math.sin(a), rf * (1 - math.cos(a))
        else:
            y, z = -(s - math.pi * rf), 2 * rf
        z += 0.0012 * MN.noise(Vector((x * 30, y * 30, 0.4)))
        return (x, y + 0.055, z)
    o, bm = grid_sheet("patch", 24, 40, fn)
    bm.free()
    slots(o, ["weave", "weave"])
    solidify(o, 0.0012, mat_offset=0, offset=0.0)
    return item("SM_MAT_CLOTH_PATCH", [part(o, ["weave", "weave"], smooth=60)], view=VTOP)


def meat_sack():
    """Bulk Meat Sack: a field-dressed megafauna quarter sewn into a
    breathable fibre game sack for the sled, lumpy with the load, tied at
    the neck, blood soaked into the base."""
    _reset()
    h, r = 0.62, 0.21
    prof = [(0.0, 0.0), (0.0, r * 0.7), (0.025, r * 0.94), (h * 0.3, r * 1.05), (h * 0.6, r * 1.0), (h * 0.78, r * 0.72),
            (h * 0.86, r * 0.26), (h * 0.9, r * 0.15), (h * 0.94, r * 0.22), (h * 1.0, r * 0.3), (h * 1.01, r * 0.12),
            (h * 0.99, 0.0)]

    def rf(a, t):
        k = max(0.0, (a / h - 0.9) / 0.1)
        return 1.0 + 0.3 * math.sin(14 * t) * k
    o = lathe_m("sack", prof, 0, 48, 'Z', rfun=rf)
    o.scale = (1.0, 0.72, 1.0)
    sub = o.modifiers.new("sub", 'SUBSURF')
    sub.levels = 1
    dsp = o.modifiers.new("d", 'DISPLACE')
    dsp.texture = bpy.data.textures.new("lumps", 'CLOUDS')
    dsp.texture.noise_scale = 0.22
    dsp.strength = 0.045
    parts = [part(o, "meat_sack", smooth=70)]
    for z in (h * 0.895, h * 0.91):
        parts.append(part(P.torus("tie", (0, 0, z), r * 0.16, 0.004, 'Z', 24, 6), "rope", smooth=60))
    return item("SM_MAT_BULK_MEAT_SACK", parts, view=(0.35, -1.0, 0.4))


# ─── Wreck salvage and Remnant ──────────────────────────────────────

def polymer_sheet():
    """Polymer Sheet: wreck flakes hot-pressed into a flexible sheet
    (Chem Bench) -- recycled-plastic confetti, one end curling."""
    _reset()
    parts = []
    for k, (rot, z0, curl) in enumerate(((0.0, 0.0, 0.05), (9.0, -0.0035, 0.0))):
        def fn(u, v, curl=curl):
            x = (u - 0.5) * 0.42
            y = (v - 0.5) * 0.3
            z = 0.0
            if curl and x > 0.1:
                a = (x - 0.1) / curl
                x, z = 0.1 + curl * math.sin(a), curl * (1 - math.cos(a))
            return (x, y, z)
        o, bm = grid_sheet("sheet", 40, 12, fn)
        bm.free()
        _orient(o, lambda c: (0.0, 0.0, 1.0))
        slots(o, ["recycled"])
        solidify(o, 0.003, mat_offset=0)
        o.rotation_euler = (0, 0, math.radians(rot))
        o.location.z = z0
        parts.append(part(o, "recycled", smooth=40))
    return item("SM_MAT_POLYMER_SHEET", parts, view=(0.3, -0.9, 0.8))


def polymer_flakes():
    """Polymer Flakes: shredded wreck plastics, a heap of mixed colours
    (mostly greys and whites, a few coloured housings)."""
    _reset()
    rnd = random.Random(7)
    kinds = ["plastic_white", "plastic_black", "plastic_white", "plastic_black", "plastic_blue", "plastic_white",
             "plastic_black", "plastic_red", "plastic_green", "plastic_black"]
    parts = []
    flakes = []
    for i in range(90):
        r = 0.055 * math.sqrt(rnd.random())
        flakes.append((r, rnd.random() * TAU))
    flakes.sort(key=lambda f: -f[0])
    for r, a in flakes:
        s = rnd.uniform(0.008, 0.018)
        n = rnd.randint(5, 7)
        out = []
        for k in range(n):
            aa = TAU * k / n + rnd.uniform(-0.3, 0.3)
            rr = s * rnd.uniform(0.5, 1.0)
            out.append((math.cos(aa) * rr, math.sin(aa) * rr))
        f = P.profile_slab("flake", out, lambda x, z: 0.0012, cuts=0)
        P.rotate(f, 'X', 90)
        top = 0.032 * max(0.0, 1.0 - (r / 0.06) ** 1.5)
        f.rotation_euler = (rnd.uniform(-0.35, 0.35), rnd.uniform(-0.35, 0.35), rnd.uniform(0, TAU))
        f.location = (math.cos(a) * r, math.sin(a) * r, top * rnd.uniform(0.7, 1.0))
        parts.append(part(f, rnd.choice(kinds), flat=True))
    return item("SM_MAT_POLYMER_FLAKES", parts)


def rubber_strip():
    """Rubber Strip: a strip cut from wreck belting, rolled loosely, the
    tail lying out."""
    _reset()
    w, turns = 0.045, 2.6
    curve = []
    for i in range(int(turns * 40) + 1):
        phi = TAU * turns * i / (turns * 40)
        r = 0.022 + 0.0075 * phi / TAU
        curve.append(Vector((r * math.sin(phi), 0.0, -r * math.cos(phi))))
    end = curve[-1]
    for j in range(1, 8):
        curve.append(Vector((end.x - 0.022 * j, 0.0, end.z - 0.0005 * j)))

    def fn(u, v):
        p = curve[min(int(round(u * (len(curve) - 1))), len(curve) - 1)]
        return (p.x, (v - 0.5) * w, p.z)
    o, bm = grid_sheet("strip", len(curve) - 1, 2, fn)
    bm.free()
    slots(o, ["rubber"])
    solidify(o, 0.005, mat_offset=0, offset=0.0)
    return item("SM_MAT_RUBBER_STRIP", [part(o, "rubber", smooth=50)], view=(0.3, -1.0, 0.6))


def scrap_metal():
    """Scrap Metal: wreck salvage -- a folded painted panel, a torn
    piece of corrugated sheet, a holed angle bracket, a crushed tube."""
    _reset()
    MN.seed_set(2)
    parts = []

    def panel(u, v):
        x, y = (u - 0.5) * 0.28, (v - 0.5) * 0.18
        z = 0.0
        if x > 0.03:
            a = math.radians(38)
            z = (x - 0.03) * math.sin(a)
            x = 0.03 + (x - 0.03) * math.cos(a)
        z += 0.004 * MN.noise(Vector((u * 5, v * 5, 1.0)))
        return (x, y, z)
    o, bm = grid_sheet("panel", 28, 18, panel)
    bm.free()
    slots(o, ["painted"])
    solidify(o, 0.0012, mat_offset=0, offset=0.0)
    parts.append(part(o, "painted", smooth=30))

    def corr(u, v):
        x, y = (u - 0.5) * 0.22, (v - 0.5) * 0.12
        return (x - 0.03, y + 0.06, 0.012 + 0.006 * math.sin(x * TAU / 0.038) + 0.003 * v * v)
    o, bm = grid_sheet("corr", 48, 8, corr)
    bm.free()
    slots(o, ["corrugated"])
    solidify(o, 0.001, mat_offset=0, offset=0.0)
    o.rotation_euler = (0.12, 0.05, 0.3)
    parts.append(part(o, "corrugated", smooth=60))
    br = P.profile_extrude("bracket", [(0.0, 0.0), (0.04, 0.0), (0.04, 0.004), (0.004, 0.004), (0.004, 0.04),
                                       (0.0, 0.04)], 0.2)
    P.rotate(br, 'Z', 90)
    for y in (-0.06, 0.0, 0.06):
        P.boolean_cut(br, P.cylinder_between("hole", (0.022, y, -0.01), (0.022, y, 0.02), 0.004, 16))
    br.rotation_euler = (0.0, 0.0, 0.5)
    br.location = (-0.05, -0.02, 0.01)
    parts.append(part(br, "rust", smooth=30))
    tube = P.tube_path("tube", [(0.02, -0.09, 0.012), (0.08, -0.07, 0.014), (0.13, -0.02, 0.016)], 0.011, 16)
    for v in tube.data.vertices:
        v.co.z = 0.012 + (v.co.z - 0.012) * 0.6
    parts.append(part(tube, "aluminum", smooth=50))
    return item("SM_MAT_SCRAP_METAL", parts, view=(0.3, -0.9, 0.8))


def voidfilament():
    """Voidfilament Strand: Remnant micro-conductor -- 'light-drinking',
    an almost perfectly absorbing black strand (the real analogue is a
    carbon-nanotube forest) close-wound on a stone-metal bobbin finished
    to impossible tolerances."""
    _reset()
    prof = [(-0.019, 0.004), (-0.019, 0.022), (-0.0155, 0.022), (-0.0155, 0.009), (0.0155, 0.009), (0.0155, 0.022),
            (0.019, 0.022), (0.019, 0.004)]
    parts = [part(lathe_m("bobbin", prof, 0, 48, 'X', closed=True), "remnant", smooth=30)]
    for x in (-0.0172, 0.0172):
        parts.append(part(lathe_m("inlay", [(x - 0.0004, 0.02205), (x + 0.0004, 0.02205), (x + 0.0004, 0.0215),
                                            (x - 0.0004, 0.0215)], 0, 48, 'X', closed=True), "alloy", smooth=30))
    pts = []
    turns, rw = 17, 0.00085
    for layer, (r0, sgn) in enumerate(((0.0099, 1), (0.0114, -1))):
        for i in range(turns * 20 + 1):
            t = TAU * i / 20
            q = i / (turns * 20)
            x = (-0.0145 + 0.029 * q) * sgn
            pts.append((x, math.cos(t) * r0, math.sin(t) * r0))
    last = Vector(pts[-1])
    a0 = math.atan2(last.z, last.y)
    for j in range(1, 13):                    # the free end comes off the top and hangs down the side
        a = a0 + 0.22 * min(j, 4)
        rr = 0.0114 + 0.0012 * min(j, 4) + 0.0015 * max(0, j - 4)
        pts.append((last.x + 0.0006 * j, math.cos(a) * rr, math.sin(a) * rr - 0.0045 * max(0, j - 4)))
    parts.append(part(P.tube_path("strand", pts, rw, 6), "voidfilament", smooth=60))
    return item("SM_MAT_VOIDFILAMENT_STRAND", parts, view=(0.35, -1.0, 0.5))


# ─── Registry ───────────────────────────────────────────────────────

B = {}
for _sp in SPECIES:
    B[f"MAT_{_sp.upper()}_LOG"] = (lambda s=_sp: wood_log(s))
    B[f"MAT_{_sp.upper()}_PLANK"] = (lambda s=_sp: wood_plank(s))
    B[f"MAT_{_sp.upper()}_BARK"] = (lambda s=_sp: bark_slab(s))
    B[f"MAT_{_sp.upper()}_SAP"] = (lambda s=_sp: sap_jar(s))
B.update({
    # rock, ore and mineral
    "MAT_STONE_CHUNK": stone_chunk,
    "MAT_STONE_BLOCK": stone_block,
    "MAT_STONE_BRICK": stone_brick,
    "MAT_GRAVEL_SHARP": gravel,
    "MAT_STONE_DUST": stone_dust,
    "MAT_SAND_GRIT": sand_grit,
    "MAT_SILICA_SAND": silica_sand,
    "MAT_CLEAR_GRIT": clear_grit,
    "MAT_CLAY_BINDING": clay_binding,
    "MAT_DARKGLASS_CHUNK": darkglass_chunk,
    "MAT_BLACKGLASS_PLATE": blackglass_plate,
    "MAT_RAZOR_SHARD": razor_shard,
    "MAT_STRIKE_CHIP": strike_chip,
    "MAT_SPARKSTONE_CORE": sparkstone_core,
    "MAT_SPARKSTONE_SHARD": sparkstone_shard,
    "MAT_FROSTSPARK_CRYSTAL": frostspark_crystal,
    "MAT_FROSTSPARK_NODULE": frostspark_nodule,
    "MAT_SUNWIRE_VEIN": sunwire_vein,
    "MAT_SUNWIRE_INGOT": sunwire_ingot,
    "MAT_MAGNET_GRAIN": magnet_grain,
    "MAT_MAGNET_INGOT": magnet_ingot,
    "MAT_FLUX_PEBBLE": flux_pebble,
    "MAT_BITTER_CRYSTAL": bitter_crystal,
    "MAT_VITRIFIED_NODULE": vitrified_nodule,
    "MAT_TAR_GLOB": tar_glob,
    "MAT_RESIN_NODULE": resin_nodule,
    "MAT_WAX_CLUMP": wax_clump,
    # fire and kiln
    "MAT_CHARCOAL_CHUNK": charcoal_chunk,
    "MAT_WOOD_ASH_BAG": wood_ash,
    "MAT_LIME_POWDER": lime_powder,
    "MAT_MORTAR_PASTE": mortar_paste,
    "MAT_BRICK_FIRED": brick_fired,
    "MAT_CERAMIC_TILE": ceramic_tile,
    "MAT_CERAMIC_PIPE": ceramic_pipe,
    "MAT_CERAMIC_CRUCIBLE": ceramic_crucible,
    "MAT_PITCH_JAR": pitch_jar,
    "MAT_SOUR_BRINE_JAR": sour_brine_jar,
    # colonist glass
    "MAT_GLASS_SHEET": glass_sheet,
    "MAT_GLASS_TEMPERED": glass_tempered,
    "MAT_GLASS_SHARD": glass_shard,
    "MAT_GLASS_DUST": glass_dust,
    "MAT_GLASS_BOTTLE": glass_bottle,
    "MAT_GLASS_TUBE": glass_tube,
    # hide and fibre
    "MAT_RAW_HIDE": raw_hide,
    "MAT_LEATHER_SHEET": leather_sheet,
    "MAT_SINEW_STRAND": sinew_strand,
    "MAT_FIBER_BUNDLE": fiber_bundle,
    "MAT_BINDING_ROPE": binding_rope,
    "MAT_ROPE_REEL": rope_reel,
    "MAT_CLOTH_PATCH": cloth_patch,
    "MAT_BULK_MEAT_SACK": meat_sack,
    # salvage and Remnant
    "MAT_POLYMER_SHEET": polymer_sheet,
    "MAT_POLYMER_FLAKES": polymer_flakes,
    "MAT_RUBBER_STRIP": rubber_strip,
    "MAT_SCRAP_METAL": scrap_metal,
    "MAT_VOIDFILAMENT_STRAND": voidfilament,
})
BUILDERS = B


def main(only=None):
    for k, fn in BUILDERS.items():
        if only and k not in only:
            continue
        print(f"[photoreal materials] {k}")
        try:
            fn()
        except Exception as e:   # keep the batch going; report at the end
            import traceback
            traceback.print_exc()
            print(f"[photoreal materials] FAILED {k}: {e}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    main(set(argv) or None)
