"""
Quiet Rift: Enigma -- flora plug-in: small plants, ground cover and rocks.

Loaded by qr_build_photoreal_flora.py (the driver), which calls
register(F) with itself and then reads BUILDERS. The driver's docstring
holds the full contract. In short:

  * One builder per catalog id, registered with @builds("PLT_FERRIC_BLOOM")
    on fn(job) -> F.Output(obj, slots, collision_from=None, extra=None).
    job.entry is the qr_flora_catalog dict (canon, parts, sizes, sources),
    job.variant the species variant being built, job.rnd a seeded Random.
  * Build at REAL size in metres, +Z up, the plant's base at x = y = 0.
    The driver drops the mesh onto z = 0, then checks height / size against
    the catalog and the triangle cap (small plant 15k, shrub 30k, rock 12k,
    landform 40k). It also adds collision, exports the FBX and writes the
    manifest.
  * Texture sets come from the driver's kit:
      - F.bake: one set per mesh, or selected-to-active from a high-poly scan.
      - F.bake_cards: alpha leaf cards.
      - F.bake_tile: tiling bark.
    Everything honours QR_PREVIEW_ONLY.
  * Materials follow the catalog parts:
      - Colours are sRGB (F.lin converts to linear); gloss stops go
        through F.gloss.
      - Scans are re-dyed with F.scan_dyed; leaves use F.leaf_glass
        (LEAF_GLASS).
      - F.ao_node tags the AO the bake should use.
    Any Normal Map node needs real UVs on its faces. Give every part a UV
    layer (UVs in metres are fine) and pass uv= to the material.
  * Plants are walk-through (catalog collision 'none'); rocks get a hull.
  * Credit every new source in ART_CREDITS.md and in
    qr_flora_catalog.SOURCES.

This module owns every SPECIES / COVER / ROCKS id that is not in
qr_build_photoreal_flora.TREE_PLUGIN_IDS. Two exemplars are implemented
and reviewed:
  * PLT_FERRIC_BLOOM: a small plant with LEAF_GLASS geometry leaves and
    metallic magnetite petal margins.
  * SM_NAT_BOULDER_BASALT: a scan rock (the high-poly scan re-dyed to
    basalt and baked onto a decimated mesh).
scan_rock() is catalog-driven and handles every ROCKS entry's features,
but only the boulder has been reviewed. Register the others once their
previews pass.
"""

import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector

F = None      # the driver module (qr_build_photoreal_flora), bound in register()
P = None      # qr_pbr_pipeline
RM = None     # qr_rift_materials
FC = None     # qr_flora_catalog

BUILDERS = {}


def builds(*ids):
    """Decorator: register fn as the builder of these catalog ids."""
    def deco(fn):
        for i in ids:
            BUILDERS[i] = fn
        return fn
    return deco


def register(f):
    global F, P, RM, FC
    F, P, RM, FC = f, f.P, f.RM, f.FC


# ─── Shared material overlays ────────────────────────────────────────

def cavity_dust(m, rgb, amount, lo=0.25, hi=0.62, grain_m=0.004):
    """Pale mineral dust packed into cavities (catalog cavity_dust). Mixes
    rgb (sRGB) into the base colour where the tagged AO (QR_AO) is low,
    broken up into packed grains (grain_m), and roughens it (S0 dust)."""
    nt = m.node_tree
    b = RM._principled(m)
    ao = nt.nodes.get("QR_AO")
    ao_s = ao.outputs[0] if ao else RM._math(nt, 'SUBTRACT', 1.0, RM._cavity(nt, 0.02))
    tc = nt.nodes.new("ShaderNodeTexCoord")
    grain = RM._noise(nt, tc, 1.0 / grain_m, 3.0, 0.7)
    depth = RM._mr(nt, ao_s, hi, lo, 0.0, 1.0, smooth=True)
    # deep cavities fill solid, shallow ones only between grains
    fac = RM._mr(nt, RM._math(nt, 'ADD', depth, RM._madd(nt, grain.outputs["Fac"], 0.9, -0.45)), 0.45, 0.85,
                 smooth=True)
    fac = RM._math(nt, 'MULTIPLY', fac, amount)
    nt.links.new(RM._mix_rgb(nt, fac, RM._color_socket(nt, b), F.lin(rgb)), b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, fac, RM._rough_socket(nt, b), 0.95), b.inputs["Roughness"])
    return fac


def basalt_groundmass(m, salt_m=0.006, vesicles=0.04, vesicle_m=0.012):
    """rm.basalt's micro-look over a re-dyed scan, sized to survive a 1k
    bake of a metre-scale rock (about 3 mm texels):
      * pale plagioclase laths salted through a dark groundmass;
      * gas vesicles: dark, rough, sunken.
    `vesicles` is the fraction of cells that are holes."""
    nt = m.node_tree
    b = RM._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    col = RM._color_socket(nt, b)
    fine = RM._noise(nt, tc, 1.0 / salt_m, 2.0, 0.5)
    col = RM._scale_col(nt, col, RM._madd(nt, fine.outputs["Fac"], 0.35, 0.82))
    pl = RM._voronoi(nt, RM._stretch(nt, tc, 'Y', 0.35), salt_m * 0.7)
    ps = RM._sep(nt, pl.outputs["Color"])
    lath = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', ps.outputs["Red"], 0.12),
                    RM._math(nt, 'LESS_THAN', pl.outputs["Distance"], 0.38))
    # laths: fainter on small stones, where the salt cells are near the texel size
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', lath, 0.18 + 0.10 * min(1.0, salt_m / 0.006)), col,
                      F.lin((0.46, 0.46, 0.44)))
    rough = RM._rough_socket(nt, b)
    if vesicles:
        vo = RM._voronoi(nt, tc.outputs["Object"], vesicle_m)
        vs = RM._sep(nt, vo.outputs["Color"])
        hole = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', vs.outputs["Red"], vesicles),
                        RM._mr(nt, vo.outputs["Distance"], 0.22, 0.34, 1.0, 0.0, smooth=True))
        col = RM._mix_rgb(nt, hole, col, F.lin((0.03, 0.03, 0.03)))
        rough = RM._mix_f(nt, hole, rough, 0.95)
        RM._chain_normal(nt, b, RM._math(nt, 'SUBTRACT', 1.0, hole), 0.6, distance=vesicle_m * 0.2)
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(rough, b.inputs["Roughness"])
    return m


def scan_hue_mask(nt, color_socket, s_lo, s_hi, v_lo, v_hi):
    """0..1 where a scan's colour (sRGB HSV, as measured on the JPG) is
    saturated and bright enough: lichen, oxide rinds."""
    g = nt.nodes.new("ShaderNodeGamma")
    g.inputs["Gamma"].default_value = 1.0 / 2.2          # linear -> the file's sRGB values
    nt.links.new(color_socket, g.inputs["Color"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    sep.mode = 'HSV'
    nt.links.new(g.outputs["Color"], sep.inputs["Color"])
    return RM._math(nt, 'MULTIPLY', RM._mr(nt, sep.outputs["Green"], s_lo, s_hi, smooth=True),
                    RM._mr(nt, sep.outputs["Blue"], v_lo, v_hi, smooth=True))


def _scan_diffuse(m):
    """The raw scan diffuse colour socket inside a scan_dyed material."""
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and "_diff" in n.image.name.lower():
            return n.outputs["Color"]
    return None


# ─── Rocks (generic, catalog-driven) ─────────────────────────────────

_ROUGH = {"S0": (0.72, 0.95), "S1": (0.5, 0.8), "S2": (0.35, 0.6), "S3": (0.05, 0.2)}

# Poly Haven boulder_01's orange lichen, measured on its 2k diffuse (sRGB
# HSV): S 0.52-0.64, V 0.35-0.45 covers ~2.6 % of the texels, all lichen.
LICHEN_HSV = (0.52, 0.64, 0.35, 0.45)

# Colour masks on other scans' 2k diffuse maps (sRGB HSV, measured
# 2026-12-11 with a histogram + contact sheet of each map). Each channel is
# a smooth window (rise lo0..lo1, fall hi0..hi1); None = any value.
SCAN_MASKS = {
    # rock_07: the dark rust-brown weathering rind (S >= ~0.45 with V <= ~0.4,
    # ~13 % of texels) against the pale tan fracture faces (S 0.2-0.35, V 0.5+)
    "ph:rock_07": {"h": None, "s": (0.44, 0.54, 1.0, 1.0), "v": (0.0, 0.0, 0.3, 0.4)},
    # namaqualand_boulder_04: bright orange crust lichen (S 0.66-0.85 is the top
    # ~8 % of texels; the brown rock body sits at S 0.4-0.6)
    "ph:namaqualand_boulder_04": {"h": (0.0, 0.03, 0.11, 0.14), "s": (0.62, 0.72, 1.0, 1.0),
                                  "v": (0.3, 0.38, 1.0, 1.0)},
    # mountainside: green moss tufts (hue 0.12-0.4 with S >= 0.25: ~5 %)
    "ph:mountainside": {"h": (0.12, 0.15, 0.4, 0.45), "s": (0.16, 0.26, 1.0, 1.0), "v": None},
}


def _win(nt, x, w):
    """Smooth window on socket x: 0 below w[0], 1 over w[1]..w[2], 0 above w[3]."""
    up = RM._mr(nt, x, w[0], max(w[1], w[0] + 1e-3), smooth=True) if w[1] > 0 else None
    dn = RM._mr(nt, x, w[2], max(w[3], w[2] + 1e-3), 1.0, 0.0, smooth=True) if w[2] < 1.0 else None
    if up is None and dn is None:
        return RM._math(nt, 'ADD', x, 1.0, clamp=True)        # constant 1
    if up is None or dn is None:
        return up if dn is None else dn
    return RM._math(nt, 'MULTIPLY', up, dn)


def scan_mask(nt, color_socket, spec):
    """0..1 where a scan's diffuse colour falls inside spec's HSV windows."""
    g = nt.nodes.new("ShaderNodeGamma")
    g.inputs["Gamma"].default_value = 1.0 / 2.2          # linear -> the file's sRGB values
    nt.links.new(color_socket, g.inputs["Color"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    sep.mode = 'HSV'
    nt.links.new(g.outputs["Color"], sep.inputs["Color"])
    out = None
    for ch, k in (("Red", "h"), ("Green", "s"), ("Blue", "v")):
        if spec.get(k):
            f = _win(nt, sep.outputs[ch], spec[k])
            out = f if out is None else RM._math(nt, 'MULTIPLY', out, f)
    return out


def _scan_lum(nt, raw, mean):
    """Scan diffuse luminance / its mean (1 = average texel)."""
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(raw, bw.inputs["Color"])
    return RM._math(nt, 'DIVIDE', bw.outputs["Val"], max(mean, 1e-3))


def _paint(m, mask, rgb, rough=None, lum=None, lum_amount=0.35):
    """Mix rgb (sRGB) into the base colour where mask; lum (scan luminance
    / mean) keeps the scan's light and dark inside the painted area."""
    nt = m.node_tree
    b = RM._principled(m)
    col = F.lin(rgb)
    if lum is not None:
        rgbn = nt.nodes.new("ShaderNodeRGB")
        rgbn.outputs[0].default_value = (*col, 1.0)
        col = RM._scale_col(nt, rgbn.outputs[0], RM._math(nt, 'MAXIMUM', RM._madd(nt, lum, lum_amount,
                                                                               1.0 - lum_amount), 0.3))
    nt.links.new(RM._mix_rgb(nt, mask, RM._color_socket(nt, b), col), b.inputs["Base Color"])
    if rough is not None:
        nt.links.new(RM._mix_f(nt, mask, RM._rough_socket(nt, b), rough), b.inputs["Roughness"])


def _obj_axis(nt, axis):
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    return sep.outputs["XYZ".index(axis)], tc


def _streaks(nt, cell_m, length_m, coverage, seed=0.0):
    """Vertical seep / drip streaks (0..1): noise stretched along Z, gated by
    a coarse noise so only `coverage` of the surface carries them."""
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0 / cell_m, 1.0 / cell_m, 1.0 / length_m)
    mp.inputs["Location"].default_value = (seed * 3.1, seed * 1.7, 0.0)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    n = nt.nodes.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = 1.0
    n.inputs["Detail"].default_value = 4.0
    n.inputs["Roughness"].default_value = 0.6
    nt.links.new(mp.outputs["Vector"], n.inputs["Vector"])
    line = RM._mr(nt, n.outputs["Fac"], 0.56, 0.68, smooth=True)
    gate = RM._noise(nt, tc, 1.0 / (cell_m * 6.0), 2.0, 0.5)
    g = RM._mr(nt, gate.outputs["Fac"], 1.0 - coverage - 0.05, 1.0 - coverage + 0.08, smooth=True)
    return RM._math(nt, 'MULTIPLY', line, g)


def _detail_cells(job, hi):
    """Overlay cell sizes for this rock: about 2-3 texels of its bake (from
    the scan's real surface area), capped at the reviewed boulder's values,
    so grains never alias away on small stones. "micro" is False for
    landforms (their texels are centimetres: the scan alone carries the
    detail there). "height" is the scaled scan's height in metres."""
    area = sum(p.area for p in hi.data.polygons)
    texel = math.sqrt(area / 0.6) / max(job.tex_res, 1)
    a, b = P.bounds([hi])
    return {"texel": texel, "height": b.z - a.z, "micro": (job.size_m or 0.0) < 4.0,
            "salt": min(0.006, max(0.0006, 2.2 * texel)), "ves": min(0.012, max(0.0015, 4.4 * texel)),
            "grain": min(0.004, max(0.0006, 1.5 * texel))}


def rock_material(job, maps, part, uv="UVMap", cells=None):
    """A catalog rock part on its scan's own UVs:
      * the scan's luminance is re-dyed with the part's tint ramp (canon
        colour, scan relief);
      * roughness follows the gloss stop;
      * then the part's features are applied (catalog feature names)."""
    m = F.scan_dyed("Rock_" + job.mesh, maps, part["tint"], tile_m=1.0, uv=uv,
                    rough=part.get("rough", _ROUGH[part.get("gloss", "S0")]),
                    normal_strength=1.0, contrast=1.2)
    nt = m.node_tree
    b = RM._principled(m)
    feats = dict((k, v) for k, v in part.get("features", []))
    key = job.entry.get("source") or job.entry["sources"][0]
    raw = _scan_diffuse(m)
    lum = _scan_lum(nt, raw, RM._scan_grey(maps["diff"])) if raw is not None else None
    c = cells or {"salt": 0.006, "ves": 0.012, "grain": 0.004, "texel": 0.003, "height": job.size_m,
                  "micro": True}
    tc = nt.nodes.new("ShaderNodeTexCoord")
    if raw is not None and ("lichen_to_dust" in feats or "scan_orange_to_oxide" in feats):
        if key in SCAN_MASKS:
            mask = scan_mask(nt, raw, SCAN_MASKS[key])
        else:
            mask = scan_hue_mask(nt, raw, *LICHEN_HSV)
        rgb = (0.58, 0.57, 0.54) if "lichen_to_dust" in feats else (0.38, 0.19, 0.10)
        grain = RM._noise(nt, tc, 1.0 / max(0.005, 2 * c["texel"]), 3.0, 0.7)
        mask = RM._math(nt, 'MULTIPLY', mask, RM._mr(nt, grain.outputs["Fac"], 0.35, 0.65, 0.25, 0.8))
        if "scan_orange_to_oxide" in feats:
            _paint(m, RM._math(nt, 'MULTIPLY', mask, 0.8), rgb, rough=0.9, lum=lum, lum_amount=0.45)
        else:
            nt.links.new(RM._mix_rgb(nt, mask, RM._color_socket(nt, b), F.lin(rgb)), b.inputs["Base Color"])
            nt.links.new(RM._mix_f(nt, mask, RM._rough_socket(nt, b), 0.95), b.inputs["Roughness"])
    if raw is not None and "keep_scan_oxide" in feats and key in SCAN_MASKS:
        mask = scan_mask(nt, raw, SCAN_MASKS[key])
        _paint(m, RM._math(nt, 'MULTIPLY', mask, 0.75), (0.36, 0.19, 0.11), rough=0.88, lum=lum,
               lum_amount=0.5)
    if raw is not None and "moss_to_lichen" in feats and key in SCAN_MASKS:
        mask = scan_mask(nt, raw, SCAN_MASKS[key])
        _paint(m, mask, (0.50, 0.52, 0.52), rough=0.8, lum=lum, lum_amount=0.4)
    if "rm_basalt_weather" in feats:
        # rm.basalt(weather=0.8): iron-red oxide patina in patches + rust in the cavities
        wn = RM._noise(nt, tc, 1.0 / 0.12, 5.0, 0.6)
        pat = RM._math(nt, 'MULTIPLY', RM._mr(nt, wn.outputs["Fac"], 0.5, 0.68, smooth=True), 0.35)
        _paint(m, pat, (0.30, 0.19, 0.13), lum=lum, lum_amount=0.4)
        ao = nt.nodes.get("QR_AO")
        if ao is not None:
            cav = RM._mr(nt, ao.outputs[0], 0.7, 0.35, 0.0, 0.55, smooth=True)
            _paint(m, cav, (0.30, 0.14, 0.07))
    if c["micro"] and ("rm_basalt_detail" in feats or "vesicles" in feats
                              or job.entry.get("geology") in ("basalt", "iron_basalt")):
        ves = 0.05 if "vesicles" in feats else (0.04 if "rm_basalt_detail" in feats else 0.015)
        basalt_groundmass(m, salt_m=c["salt"], vesicles=ves, vesicle_m=c["ves"])
    if "joint_faces" in feats:
        # flat joint faces (low curvature on the dense scan): a touch darker and smoother
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        flat = RM._mr(nt, RM._math(nt, 'ABSOLUTE', RM._math(nt, 'SUBTRACT', geo.outputs["Pointiness"], 0.5)),
                      0.035, 0.012, smooth=True)
        _paint(m, RM._math(nt, 'MULTIPLY', flat, 0.35), (0.07, 0.07, 0.068), rough=0.68, lum=lum)
    if "laminae" in feats:
        # opaline sinter: fine horizontal growth laminae, colour + relief
        z, _ = _obj_axis(nt, 'Z')
        # growth bands a few texels and up wide (finer ones alias away in the bake),
        # wobbling with the crust, two harmonics so they read as layers, not stripes
        per = max(0.012, 8.0 * c["texel"])
        wn = RM._noise(nt, tc, 1.0 / 0.15, 3.0, 0.5)
        ph = RM._madd(nt, z, 2 * math.pi / per, RM._math(nt, 'MULTIPLY', wn.outputs["Fac"], 9.0))
        s1 = RM._math(nt, 'SINE', ph)
        s2 = RM._math(nt, 'SINE', RM._madd(nt, ph, 2.7, 1.3))
        band = RM._madd(nt, RM._math(nt, 'ADD', s1, RM._math(nt, 'MULTIPLY', s2, 0.45)), 0.34, 0.5)
        nt.links.new(RM._scale_col(nt, RM._color_socket(nt, b), RM._madd(nt, band, 0.22, 0.86)),
                     b.inputs["Base Color"])
        RM._chain_normal(nt, b, band, 0.35, distance=per * 0.08)
    if "stain" in feats:
        # sulfur and rust seep stains on the lower third
        z, _ = _obj_axis(nt, 'Z')
        low = RM._mr(nt, z, 0.45 * c["height"], 0.1 * c["height"], smooth=True)
        st = _streaks(nt, 0.035, 0.35, 0.7, seed=1.0)
        sul = RM._math(nt, 'MULTIPLY', RM._math(nt, 'MULTIPLY', low, st), 0.8)
        _paint(m, sul, (0.74, 0.64, 0.27), rough=0.85, lum=lum)
        st2 = _streaks(nt, 0.03, 0.3, 0.5, seed=4.0)
        _paint(m, RM._math(nt, 'MULTIPLY', RM._math(nt, 'MULTIPLY', low, st2), 0.75), (0.46, 0.24, 0.11),
               rough=0.85, lum=lum)
    if "strata" in feats:
        # weathered flow tops: 1-2 thin iron-red 'bole' layers between the flows
        z, _ = _obj_axis(nt, 'Z')
        wn = RM._noise(nt, tc, 1.0 / 0.6, 3.0, 0.55)
        zz = RM._madd(nt, wn.outputs["Fac"], 0.25, RM._math(nt, 'SUBTRACT', z, 0.125))
        hgt = c["height"]
        # real boles: 10-40 cm of reddened, weathered flow top, earthy not painted
        brk = RM._noise(nt, tc, 1.0 / 0.35, 4.0, 0.6)
        for z0, w in ((0.36 * hgt, 0.045 * hgt), (0.68 * hgt, 0.028 * hgt)):
            d = RM._math(nt, 'ABSOLUTE', RM._math(nt, 'SUBTRACT', zz, z0))
            band = RM._mr(nt, d, w, w * 0.3, smooth=True)
            band = RM._math(nt, 'MULTIPLY', band, RM._mr(nt, brk.outputs["Fac"], 0.3, 0.55, 0.35, 0.75))
            _paint(m, band, (0.31, 0.17, 0.11), rough=0.92, lum=lum, lum_amount=0.55)
    if "drip_stains" in feats:
        st = _streaks(nt, 0.05, 0.9, 0.35, seed=2.0)
        _paint(m, RM._math(nt, 'MULTIPLY', st, 0.55), (0.035, 0.035, 0.034), rough=0.6, lum=lum)
    if "iron_seep" in feats:
        st = _streaks(nt, 0.06, 1.2, 0.18, seed=3.0)
        _paint(m, RM._math(nt, 'MULTIPLY', st, 0.7), (0.40, 0.20, 0.10), lum=lum)
    if "iron_flecks" in feats:
        fl = feats["iron_flecks"]
        # magnetite: sub-metallic, dull grey glints (a few, never white sparkles)
        dens = fl.get("density", 0.05) * min(1.0, 0.0015 / max(c["texel"], 1e-4))
        RM._flecks(m, max(fl.get("cell_m", 0.004), 2.0 * c["texel"]), max(0.012, dens), (0.34, 0.34, 0.35),
                   rough=0.42, tilt=0.5)
    if raw is not None and "joint_cracks" in feats:
        # pale dust packed into the scan's dark joint lines (canon BasaltShelf)
        dark = RM._mr(nt, lum, 0.55, 0.3, smooth=True)
        cd = feats.get("cavity_dust", {"rgb": (0.64, 0.63, 0.60)})
        _paint(m, RM._math(nt, 'MULTIPLY', dark, 0.5), cd["rgb"], rough=0.95)
    if "cavity_dust" in feats:
        cd = feats["cavity_dust"]
        # landforms: cracks are long continuous lines at this scale; full-strength
        # dust there reads as marble veining, so it is thinned
        cavity_dust(m, cd["rgb"], cd["amount"] * (1.0 if c["micro"] else 0.55), grain_m=c["grain"])
    if "sparkle" in feats:
        sp = feats["sparkle"]
        RM.sparkle(m, cell_m=max(sp.get("cell_m", 0.002), 2.5 * c["texel"]), density=sp.get("density", 0.05),
                   gloss=0.4, strength=0.15)
    b.inputs["IOR"].default_value = 1.6
    F.gloss(m, part.get("gloss", "S0"), part.get("coat"))
    return m


def tachylite_material(job, maps, part, uv="UVMap", cells=None):
    """SM_NAT_BOULDER_GLASS: rm.tachylite (basaltic glass, brown-black even at
    thin edges, magnetite microlites) over the scan's own relief:
      * windward faces (+X, the prevailing wind) polished, rough 0.05 with a
        full coat; lee faces sand-frosted, rough 0.35, coat 0.35;
      * 3-6 fresh conchoidal chip scars with ripple rings;
      * the scan luminance only mottles the black body by +-12 %."""
    m = bpy.data.materials.new("Tachylite_" + job.mesh)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    src = nt.nodes.new("ShaderNodeUVMap")
    src.uv_map = uv
    d = F._tex(nt, src.outputs["UV"], maps["diff"], box=False)
    lum = _scan_lum(nt, d.outputs["Color"], RM._scan_grey(maps["diff"]))
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = RM._noise(nt, tc, 1.0 / 0.2, 3.0, 0.5)
    body = RM._ramp(nt, n.outputs["Fac"], [(0.3, F.lin((0.10, 0.094, 0.09))), (0.7, F.lin((0.14, 0.13, 0.124)))])
    col = RM._scale_col(nt, body, RM._math(nt, 'MAXIMUM', RM._madd(nt, lum, 0.12, 0.88), 0.6))
    # magnetite microlites: sparse sub-metallic specks
    cm = (cells or {}).get("texel", 0.0008) * 2.2
    vo = RM._voronoi(nt, tc.outputs["Object"], max(0.0012, cm))
    vs = RM._sep(nt, vo.outputs["Color"])
    speck = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', vs.outputs["Red"], 0.03),
                     RM._math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.3))
    col = RM._mix_rgb(nt, speck, col, F.lin((0.3, 0.3, 0.31)))
    nt.links.new(RM._mix_f(nt, speck, 0.0, 1.0), b.inputs["Metallic"])
    # windward polish vs lee frost
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(geo.outputs["Normal"], sep.inputs["Vector"])
    wind = RM._mr(nt, sep.outputs["X"], -0.15, 0.55, smooth=True)
    frost = RM._noise(nt, tc, 1.0 / 0.004, 2.0, 0.6)
    lee_r = RM._madd(nt, frost.outputs["Fac"], 0.15, 0.5)
    # the polish is sand-worn, not wet: a faint low-frequency haze over 0.05
    haze = RM._noise(nt, tc, 1.0 / 0.05, 2.0, 0.5)
    rough = RM._mix_f(nt, wind, lee_r, RM._madd(nt, haze.outputs["Fac"], 0.1, 0.16))
    # sand-frosted lee faces carry a thin grey-brown dust film (frosted glass, not tar)
    film = RM._math(nt, 'MULTIPLY', RM._mr(nt, haze.outputs["Fac"], 0.35, 0.65, smooth=True),
                    RM._mix_f(nt, wind, 0.3, 0.06))
    col = RM._mix_rgb(nt, film, col, F.lin((0.25, 0.23, 0.21)))
    # conchoidal chips: a few Voronoi cells (~8 cm) carry ripple rings and are fresh (glossy, darker)
    cv = RM._voronoi(nt, tc.outputs["Object"], 0.09)
    cs = RM._sep(nt, cv.outputs["Color"])
    chip = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', cs.outputs["Red"], 0.08),
                    RM._mr(nt, cv.outputs["Distance"], 0.42, 0.3, smooth=True))
    rings = RM._madd(nt, RM._math(nt, 'SINE', RM._math(nt, 'MULTIPLY', cv.outputs["Distance"], 140.0)), 0.5, 0.5)
    rough = RM._mix_f(nt, chip, rough, 0.07)
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', chip, 0.5), col, F.lin((0.06, 0.055, 0.052)))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(rough, b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = uv
    rel = part.get("relief", (None, 0.35, 1.0))
    nm.inputs["Strength"].default_value = rel[1] * 0.75
    nt.links.new(F._tex(nt, src.outputs["UV"], maps["nor_gl"], True, box=False).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    RM._chain_normal(nt, b, RM._math(nt, 'MULTIPLY', rings, chip), 0.12, distance=0.0015)
    b.inputs["IOR"].default_value = 1.5
    # a thin coat only: a full mirror coat over the scan's lumpy relief reads as wet tar
    RM._coat_mask(nt, b, RM._mix_f(nt, wind, 0.0, 0.3), 0.12)
    RM.edge_tint(m, (0.17, 0.115, 0.08), amount=0.5, radius=0.004)
    if "QR_AO" not in nt.nodes and maps.get("arm"):
        a = F._tex(nt, src.outputs["UV"], maps["arm"], True, box=False)
        F.ao_node(m, RM._sep(nt, a.outputs["Color"]).outputs["Red"])
    # wind-blown grit packed into the hollows: what keeps it reading as a rock
    cavity_dust(m, (0.40, 0.38, 0.35), 0.65, lo=0.4, hi=0.8,
                grain_m=max(0.0008, 1.5 * (cells or {}).get("texel", 0.0015)))
    return m


def slab_hulls(obj, pieces, overlap=0.02):
    """Copies of obj cut into `pieces` slabs along its longest horizontal
    axis (each slab keeps a small overlap): one convex hull per slab gives a
    landform 3-4 hulls that follow its silhouette instead of one blob."""
    a, b = P.bounds([obj])
    ax = 0 if (b.x - a.x) >= (b.y - a.y) else 1
    lo, hi = a[ax], b[ax]
    out = []
    for i in range(pieces):
        x0 = lo + (hi - lo) * i / pieces - overlap
        x1 = lo + (hi - lo) * (i + 1) / pieces + overlap
        c = obj.copy()
        c.data = obj.data.copy()
        c.data.materials.clear()
        c.name = "%s_hull%d" % (obj.name, i)
        P.link(c)
        bm = bmesh.new()
        bm.from_mesh(c.data)
        n = Vector((1.0, 0.0, 0.0)) if ax == 0 else Vector((0.0, 1.0, 0.0))
        g = bm.verts[:] + bm.edges[:] + bm.faces[:]
        r = bmesh.ops.bisect_plane(bm, geom=g, plane_co=n * x0, plane_no=n, clear_inner=True)
        g = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=g, plane_co=n * x1, plane_no=n, clear_outer=True)
        bm.to_mesh(c.data)
        bm.free()
        if len(c.data.vertices) >= 4:
            out.append(c)
        else:
            bpy.data.objects.remove(c, do_unlink=True)
    return out


def scan_rock(job, decimate_to=None, material=rock_material, hulls=1):
    """ROCKS entry -> one texture set. The full-resolution scan (re-dyed,
    with overlays) is the bake source; a decimated copy with fresh UVs is
    the game mesh, so the scan's relief survives as the baked normal map.
    The rock is scaled so its largest dimension is the catalog size_m and
    keeps the scan's upright pose (bury_m goes to the manifest; nothing is
    sunk here). Nanite and a hull come from the catalog; hulls > 1 cuts the
    collision into that many slab hulls (landforms)."""
    e = job.entry
    key = e["source"]
    hi = F.import_scan(key, e["scan_node"][key])
    hi.name = "ScanHigh"
    uv = hi.data.uv_layers.active.name
    maps = F.gltf_images(F.source(key))
    a, b = P.bounds([hi])
    s = job.size_m / max(b - a)
    hi.data.transform(Matrix.Scale(s, 4) @ Matrix.Translation((-(a.x + b.x) / 2, -(a.y + b.y) / 2, -a.z)))
    for p in hi.data.polygons:
        p.use_smooth = True
    mat = material(job, maps, e["parts"][0], uv=uv, cells=_detail_cells(job, hi))
    hi.data.materials.clear()
    hi.data.materials.append(mat)
    lo = hi.copy()
    lo.data = hi.data.copy()
    lo.name = job.mesh
    P.link(lo)
    target = min(int(decimate_to or e["scan_node"].get("decimate_to") or job.tri_budget), int(job.tri_cap * 0.98))
    F.decimate(lo, target)
    job.check_tris(lo, "decimated rock")
    lo.data.materials.clear()              # a plain bake target; hi keeps the shading
    size = job.size_m
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.012 * size, ray=0.04 * size,
                  preview_bake=True)
    bpy.data.objects.remove(hi, do_unlink=True)
    cols = slab_hulls(lo, hulls) if hulls > 1 else None
    a, b = P.bounds([lo])
    w = 0.22 * size
    c = Vector(((a.x + b.x) / 2, a.y, a.z + 0.45 * (b.z - a.z)))
    closeup = ("_detail", (c - Vector((w, 0.0, w * 0.66)), c + Vector((w, 0.4 * size, w * 0.66))),
               (0.25, -1.0, 0.2))
    return F.Output(lo, [slot], collision_from=cols, extra={"closeups": [closeup]})


@builds("SM_NAT_BOULDER_BASALT", "SM_NAT_ROCK_BASALT_A", "SM_NAT_ROCK_BASALT_B", "SM_NAT_ROCK_IRON",
        "SM_NAT_BLOCK_BASALT", "SM_NAT_BOULDER_IRON", "SM_NAT_SLAB_SINTER")
def boulder_basalt(job):
    return scan_rock(job)


@builds("SM_NAT_BOULDER_GLASS")
def boulder_glass(job):
    return scan_rock(job, material=tachylite_material)


@builds("SM_NAT_OUTCROP_STRATA")
def outcrop_strata(job):
    return scan_rock(job, hulls=2)


@builds("SM_NAT_SHELF_BASALT", "SM_NAT_CLIFF_BASALT")
def landform(job):
    return scan_rock(job, hulls=4 if job.id == "SM_NAT_SHELF_BASALT" else 3)


# ─── Ferric Bloom (PLT_FERRIC_BLOOM) ─────────────────────────────────

def _petal_material(job):
    """VB s5 / catalog petal: goethite lamina (dull iron-red, S2 coat 0.4),
    the rust_coarse_01 scan as relief only, growth bands parallel to the
    margin (QREdge = metres to the edge) and a 3-5 mm magnetite margin,
    which is metallic dark gunmetal and glossier."""
    part = job.part("petal")
    key, strength, tile = part["relief"]
    maps = job.src(key)
    t = part["tint"]
    m = F.scan_dyed("FerricPetal", maps, [(0.0, tuple(c * 0.55 for c in t)), (0.5, t),
                                          (1.0, tuple(min(1.0, c * 1.3) for c in t))],
                    tile_m=tile, uv="UVSrc", rough=(0.42, 0.66), normal_strength=strength * 2.0,
                    contrast=0.9)
    nt = m.node_tree
    b = RM._principled(m)
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "QREdge"
    edge = attr.outputs["Fac"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    nz = RM._noise(nt, tc, 45.0, 2.0, 0.5)
    ph = RM._madd(nt, edge, 2 * math.pi / 0.0035, RM._math(nt, 'MULTIPLY', nz.outputs["Fac"], 9.0))
    band = RM._madd(nt, RM._math(nt, 'SINE', ph), 0.5, 0.5)
    col = RM._scale_col(nt, RM._color_socket(nt, b), RM._madd(nt, band, 0.07, 0.95))
    line = RM._mr(nt, band, 0.9, 0.98, smooth=True)              # fine magnetite laminae lines
    # the magnetite margin wanders between ~2.5 and 5 mm wide
    wn = RM._noise(nt, tc, 25.0, 3.0, 0.6)
    edge_w = RM._math(nt, 'ADD', edge, RM._madd(nt, wn.outputs["Fac"], 0.005, -0.0025))
    mag = RM._math(nt, 'MAXIMUM', RM._mr(nt, edge_w, 0.0045, 0.0022, 0.0, 1.0, smooth=True),
                   RM._math(nt, 'MULTIPLY', line, 0.25))
    col = RM._mix_rgb(nt, mag, col, F.lin((0.36, 0.36, 0.38)))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, mag, RM._rough_socket(nt, b), 0.3), b.inputs["Roughness"])
    nt.links.new(RM._math(nt, 'GREATER_THAN', mag, 0.5), b.inputs["Metallic"])
    RM._chain_normal(nt, b, band, 0.1, distance=0.0003)
    c = part.get("coat") or FC.GLOSS["S2"]["coat"]
    RM._coat_mask(nt, b, RM._mix_f(nt, mag, c[0], 0.1), c[1])
    b.inputs["IOR"].default_value = 1.6
    RM.sparkle(m, cell_m=0.0015, density=0.05, gloss=0.5, strength=0.12)
    return m


# Poly Haven grass_medium_02 atlas: one straight green blade (x 0.372-0.41,
# y 0.28-0.70 of the 2k diffuse, measured). The stems sample its centre
# strip for real fibre striations, then are dyed black.
GRASS_BLADE_UV = ((0.381, 0.399), (0.32, 0.68))


def _stem_material(job):
    """Wiry black stems (S1): the grass blade's striations and normal map,
    sampled along the stem (UVSrc from F.tube), dyed to the canon
    near-black."""
    part = job.part("stem")
    key, strength, tile = part["relief"]
    maps = F.gltf_images(F.source(key))
    m = bpy.data.materials.new("FerricStem")
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UVSrc"
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uvn.outputs["UV"], sep.inputs["Vector"])
    (u0, u1), (v0, v1) = GRASS_BLADE_UV
    u = RM._madd(nt, RM._math(nt, 'FRACT', sep.outputs["X"]), u1 - u0, u0)
    v = RM._madd(nt, RM._math(nt, 'PINGPONG', RM._math(nt, 'MULTIPLY', sep.outputs["Y"], tile / 0.9), 1.0),
                 v1 - v0, v0)
    cc = nt.nodes.new("ShaderNodeCombineXYZ")
    nt.links.new(u, cc.inputs["X"])
    nt.links.new(v, cc.inputs["Y"])
    d = F._tex(nt, cc.outputs["Vector"], maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], 0.18)
    rgb = nt.nodes.new("ShaderNodeRGB")
    rgb.outputs[0].default_value = (*F.lin(part["tint"]), 1.0)
    nt.links.new(RM._scale_col(nt, rgb.outputs[0], RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.8, 0.6), 2.0)),
                 b.inputs["Base Color"])
    nt.links.new(RM._mr(nt, norm, 0.5, 1.5, 0.58, 0.42), b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = "UVSrc"
    nm.inputs["Strength"].default_value = strength * 2.0
    nt.links.new(F._tex(nt, cc.outputs["Vector"], maps["nor_gl"], True, box=False).outputs["Color"],
                 nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    F.gloss(m, "S1")
    RM.sparkle(m, cell_m=0.0012, density=0.04, gloss=0.4, strength=0.1)
    return m


def _soil_material(job):
    part = job.part("soil")
    maps = job.src(part["base"])
    t = part["tint"]
    m = F.scan_dyed("FerricSoil", maps, [(0.0, tuple(c * 0.5 for c in t)), (0.6, t),
                                         (1.0, tuple(min(1.0, c * 1.45) for c in t))],
                    tile_m=0.7, uv="UVSrc", rough=(0.72, 0.95), contrast=1.1)
    fl = dict(part.get("features", [])).get("iron_flecks", {})
    RM._flecks(m, 0.0025, fl.get("density", 0.08), (0.45, 0.45, 0.47), rough=0.3, tilt=0.5)
    return m


def _petal(bm, uvl, edge_layer, base, axis, out, length, width, cup, curl, mat_index, rnd, tile_m=1.0):
    """One rigid spoon petal from `base` along `out`: a narrow claw, a
    broad blade and a rounded tip. The margins cup toward the bloom axis
    (cup x half-width) and the blade curves in toward the axis (tip offset
    curl x length). The petal is 1.5 mm thick (solidified).
      * QREdge: metres to the nearest margin.
      * UVSrc: metres, so the relief scan tiles at its real size."""
    axis, out = Vector(axis).normalized(), Vector(out).normalized()
    inner = axis - out * axis.dot(out)
    inner = inner.normalized() if inner.length > 1e-4 else axis.orthogonal().normalized()
    side = out.cross(inner).normalized()
    ns, nt = 9, 2
    ph1, ph2 = rnd.uniform(0, 6.3), rnd.uniform(0, 6.3)
    twist = math.radians(rnd.uniform(-10, 10))
    wave = rnd.uniform(0.002, 0.004)

    def half_w(s):
        claw = 0.22 + 0.78 * math.sin(0.5 * math.pi * min(1.0, s / 0.55)) ** 0.8
        tip = math.sqrt(max(0.0, 1.0 - ((s - 0.6) / 0.4) ** 2)) if s > 0.6 else 1.0
        return 0.5 * width * claw * tip

    grid = []
    for i in range(ns + 1):
        s = i / ns
        hw = max(half_w(s), 0.0015)
        row = []
        for j in range(-nt, nt + 1):
            t = j / nt
            tw = twist * s                       # the blade twists a little toward the tip
            sd = side * math.cos(tw) + inner * math.sin(tw)
            nr = inner * math.cos(tw) - side * math.sin(tw)
            ruffle = wave * math.sin(5.0 * s + ph1) * math.sin(2.2 * t + ph2) * s
            p = Vector(base) + out * (s * length) + sd * (t * hw) \
                + nr * (cup * hw * t * t + curl * length * s * s + ruffle)
            v = bm.verts.new(p)
            d = min((1.0 - abs(t)) * hw, (1.0 - s) * length) if i < ns else 0.0
            v[edge_layer] = (d, d, d, 1.0)
            row.append((v, (t * hw / tile_m, s * length / tile_m)))
        grid.append(row)
    faces = []
    for i in range(ns):
        for j in range(2 * nt):
            cs = (grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j])
            f = bm.faces.new([c[0] for c in cs])
            f.material_index = mat_index
            f.smooth = True
            for lp, c in zip(f.loops, cs):
                lp[uvl].uv = c[1]
            f.normal_update()
            if f.normal.dot(inner) < 0:
                f.normal_flip()
            faces.append(f)
    bmesh.ops.solidify(bm, geom=faces, thickness=0.0015)
    return faces


def _sphere_uvs(bm, uvl, faces, center):
    """Cylindrical UVs in metres for a small closed blob (the boss)."""
    for f in faces:
        for lp in f.loops:
            d = lp.vert.co - center
            lp[uvl].uv = (math.atan2(d.y, d.x) * 0.012, d.z)


def _soil_disc(bm, uvl, radius, height, rnd, mat_index, rings=6, segs=24):
    """A low soil mound the rosette sits in, UVs in metres (planar)."""
    centre = bm.verts.new((0.0, 0.0, height))
    grid = []
    for k in range(1, rings + 1):
        f = k / rings
        row = []
        for s in range(segs):
            a = 2 * math.pi * s / segs
            rr = radius * f * (1.0 + 0.12 * math.sin(3 * a + 1.3) * f + rnd.uniform(-0.03, 0.03) * f)
            z = height * max(0.0, 1.0 - f ** 1.6) + (rnd.uniform(-0.002, 0.002) if k < rings else 0.0)
            row.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), z)))
        grid.append(row)
    faces = []
    for s in range(segs):
        faces.append(bm.faces.new((centre, grid[0][s], grid[0][(s + 1) % segs])))
    for k in range(rings - 1):
        for s in range(segs):
            q = (s + 1) % segs
            faces.append(bm.faces.new((grid[k][s], grid[k + 1][s], grid[k + 1][q], grid[k][q])))
    for fc in faces:
        fc.material_index = mat_index
        fc.smooth = True
        fc.normal_update()
        if fc.normal.z < 0:
            fc.normal_flip()
        for lp in fc.loops:
            lp[uvl].uv = (lp.vert.co.x, lp.vert.co.y)
    return faces


@builds("PLT_FERRIC_BLOOM")
def ferric_bloom(job):
    """VB s5 Ferric Bloom.
      * 3-5 wiry black stems rise from a rosette of narrow gunmetal
        LEAF_GLASS leaves in a red-mud soil collar.
      * Each stem ends in a cupped bloom of 6-9 rigid goethite petals
        with magnetite margins around a magnetite boss.
      * EVERY bloom axis tilts ~25 deg toward +X (the local field), so a
        patch reads like compass needles.
    The streamer must not randomise its yaw (catalog cpp_change)."""
    rnd = job.rnd
    vkey = (job.variant or {}).get("key", "A")
    n_blooms = {"A": 4, "B": 1, "C": 3}.get(vkey, 4)
    H = job.height_m
    stem_tile = job.part("stem")["relief"][2]
    mats = [_petal_material(job), _stem_material(job),
            F.leaf_glass("FerricLeaf", job.part("leaf")["tint"], cell_m=(0.003, 0.007), seed=1.0),
            _soil_material(job)]
    PET, STEM, LEAF, SOIL = range(4)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    edge = bm.verts.layers.float_color.new("QREdge")
    field = Vector((math.sin(math.radians(25)), 0.0, math.cos(math.radians(25))))
    soil_h = 0.025
    for k in range(n_blooms):
        az = 2 * math.pi * k / n_blooms + rnd.uniform(-0.35, 0.35)
        rad = Vector((math.cos(az), math.sin(az), 0.0))
        foot = rad * rnd.uniform(0.012, 0.03) + Vector((0, 0, soil_h * 0.5))
        frac = 1.0 if n_blooms == 1 else 1.0 - 0.3 * k / (n_blooms - 1)
        top_h = (H - 0.13) * frac
        spread = rad * rnd.uniform(0.05, 0.13)
        pts, radii = [], []
        nseg = 12
        for i in range(nseg + 1):
            u = i / nseg
            wob = Vector((math.sin(u * 6.0 + 2 * k) * 0.005, math.cos(u * 4.5 + 3 * k) * 0.005, 0.0))
            pts.append(foot + spread * (u ** 1.3) + Vector((0.07 * u ** 3, 0, (top_h - soil_h * 0.5) * u))
                       + wob)
            radii.append(0.0068 - 0.0026 * u)
        F.tube("stem", pts, radii, sides=7, mat_index=STEM, bm=bm, tile_m=stem_tile, cap_tip=False)
        ax = (field + Vector((rnd.uniform(-0.07, 0.07), rnd.uniform(-0.07, 0.07), 0.0))).normalized()
        centre = pts[-1] + ax * 0.004
        npet = rnd.randint(6, 9)
        closed = vkey == "C"
        e1 = ax.cross(Vector((0, 1, 0))).normalized()
        e2 = ax.cross(e1).normalized()
        ph0 = rnd.uniform(0, 2 * math.pi)
        for j in range(npet):
            th = ph0 + 2 * math.pi * j / npet + rnd.uniform(-0.1, 0.1)
            radial = e1 * math.cos(th) + e2 * math.sin(th)
            op = math.radians(rnd.uniform(12, 18) if closed else rnd.uniform(46, 58))
            out = (ax * math.cos(op) + radial * math.sin(op)).normalized()
            L = rnd.uniform(0.12, 0.18) * (0.6 if closed else 1.0)
            _petal(bm, uvl, edge, centre + radial * 0.006, ax, out, L, L * rnd.uniform(0.36, 0.44),
                   cup=0.5, curl=rnd.uniform(0.16, 0.22), mat_index=PET, rnd=rnd)
        boss = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.012)
        for v in boss["verts"]:
            v.co = centre + ax * 0.008 + Vector((v.co.x, v.co.y, v.co.z * 0.75))
            v[edge] = (0.0, 0.0, 0.0, 1.0)
        bfaces = list({f for v in boss["verts"] for f in v.link_faces})
        for f in bfaces:
            f.material_index = PET
            f.smooth = True
        _sphere_uvs(bm, uvl, bfaces, centre)
    nl = rnd.randint(9, 12)
    for k in range(nl):
        az = 2 * math.pi * k / nl + rnd.uniform(-0.25, 0.25)
        d = Vector((math.cos(az), math.sin(az), 0.0))
        axis = (d + Vector((0, 0, rnd.uniform(0.5, 1.0)))).normalized()
        nrm = Vector((0, 0, 1)) - axis * axis.z
        F.leaf(bm, d * 0.012 + Vector((0, 0, soil_h * 0.8)), axis, nrm, rnd.uniform(0.15, 0.25),
               width_ratio=0.17, segs=(10, 2), fold=0.3, arch=rnd.uniform(0.3, 0.5),
               twist=rnd.uniform(-25, 25), mat_index=LEAF, flip=rnd.random() < 0.5,
               profile=lambda s: F._ovate(s, 0.3, 1.3), thickness=0.0009)
    _soil_disc(bm, uvl, 0.2, soil_h, rnd, SOIL)
    obj = P.mesh_object(job.mesh, bm)
    for m in mats:
        obj.data.materials.append(m)
    a, b = P.bounds([obj])
    s = H / max(b.z - min(a.z, 0.0), 1e-3)
    if abs(s - 1.0) > 0.03:
        obj.data.transform(Matrix.Scale(s, 4))
    job.check_tris(obj)
    a, b = P.bounds([obj])
    top = Vector((b.x - 0.16, (a.y + b.y) / 2, b.z - 0.13))
    closeup = ("_detail", (top - Vector((0.16, 0.16, 0.13)), top + Vector((0.16, 0.16, 0.13))),
               (0.35, -1.0, 0.55))
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [closeup]})


# ─── Ground cover: shared kit ────────────────────────────────────────

_ATLAS_MEAN = {}


def atlas_mean(path, floor=0.004):
    """Brightest-channel linear mean of a card atlas over its non-black
    texels. RM._scan_grey averages the black background in too, which
    would push every re-dyed card toward the top of its tint ramp."""
    if path in _ATLAS_MEAN:
        return _ATLAS_MEAN[path]
    import numpy as np
    img = bpy.data.images.load(path, check_existing=True)
    px = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(px)
    rgb = px.reshape(-1, 4)[:, :3]
    if img.colorspace_settings.name.lower().startswith("srgb"):
        rgb = np.power(np.clip(rgb, 0, 1), 2.2)
    sel = rgb[rgb.max(axis=1) > floor]
    v = float(sel.mean(axis=0).max()) if len(sel) else 0.18
    _ATLAS_MEAN[path] = v
    return v


def renorm(m, mean):
    """Point a scan_dyed material's luminance normalisation at `mean`."""
    for n in m.node_tree.nodes:
        if n.type == 'MATH' and n.operation == 'DIVIDE' and n.inputs[0].is_linked \
                and n.inputs[0].links[0].from_node.type == 'RGBTOBW':
            n.inputs[1].default_value = mean
    return m


def _img_node(m, path):
    """The image node of `path` inside material m (scan_dyed builds them)."""
    import os
    want = os.path.basename(path)
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and os.path.basename(n.image.filepath) == want:
            return n
    return None


def tint_ramp(tint, lo=0.55, hi=1.45, mid=0.6):
    """A catalog tint as ramp stops: a single colour becomes a dark-mid-light
    ramp around it, so the scan's own light and dark survive the re-dye."""
    if isinstance(tint[0], (int, float)):
        return [(0.0, tuple(c * lo for c in tint)), (mid, tuple(tint)),
                (1.0, tuple(min(1.0, c * hi) for c in tint))]
    return tint


def wet(m, amount, cell_m=0.06):
    """Catalog 'wet': a water film in patches -- darker, glossier, coated."""
    nt = m.node_tree
    b = RM._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = RM._noise(nt, tc, 1.0 / cell_m, 3.0, 0.5)
    f = RM._math(nt, 'MULTIPLY', RM._mr(nt, n.outputs["Fac"], 0.35, 0.6, 0.45, 1.0), amount)
    nt.links.new(RM._scale_col(nt, RM._color_socket(nt, b), RM._madd(nt, f, -0.3, 1.0)), b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, f, RM._rough_socket(nt, b), 0.07), b.inputs["Roughness"])
    RM._coat_mask(nt, b, RM._math(nt, 'MULTIPLY', f, 0.9), 0.03)
    return m


def _fit(obj, height=None, size=None):
    """Centre obj on x = y = 0 with its base at z = 0; scale it so its
    height (or its largest dimension) is the given value."""
    a, b = P.bounds([obj])
    s = height / max(b.z - a.z, 1e-6) if height else (size / max(b - a) if size else 1.0)
    obj.data.transform(Matrix.Scale(s, 4) @ Matrix.Translation((-(a.x + b.x) / 2, -(a.y + b.y) / 2, -a.z)))
    return s


def _texel(obj, res):
    """About one texel of a res bake of obj's surface (metres)."""
    area = sum(p.area for p in obj.data.polygons)
    return math.sqrt(area / 0.6) / max(res, 1)


def _cut_below(obj, z=0.0):
    """Delete everything below the plane z (a sunk stone keeps only what
    shows above the ground)."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    g = bm.verts[:] + bm.edges[:] + bm.faces[:]
    bmesh.ops.bisect_plane(bm, geom=g, plane_co=(0.0, 0.0, z), plane_no=(0.0, 0.0, 1.0), clear_inner=True)
    bm.to_mesh(obj.data)
    bm.free()


def _scale_to_height(objs, H):
    """Uniform scale about the origin so the objects' top is at H (base at 0)."""
    a, b = P.bounds(objs)
    s = H / max(b.z - min(a.z, 0.0), 1e-6)
    if abs(s - 1.0) > 0.005:
        for o in objs:
            o.data.transform(Matrix.Scale(s, 4))
    return s


def _lo_copy(job, hi, target=None, name=None):
    """A decimated copy of hi (the game mesh; hi stays the bake source)."""
    lo = hi.copy()
    lo.data = hi.data.copy()
    lo.name = name or job.mesh
    P.link(lo)
    t = min(int(target or job.tri_budget), int(job.tri_cap * 0.98))
    F.decimate(lo, t)
    lo.data.materials.clear()
    return lo


def _closeup(obj, frac=0.3, view=(0.35, -1.0, 0.45), zf=0.6, x=0.5):
    a, b = P.bounds([obj])
    w = frac * max(b - a)
    c = Vector((a.x + x * (b.x - a.x), (a.y + b.y) / 2, a.z + zf * (b.z - a.z)))
    return ("_detail", (c - Vector((w, w, w * 0.66)), c + Vector((w, w, w * 0.66))), view)


def _remove_attr(obj, name):
    a = obj.data.attributes.get(name)
    if a is not None:
        obj.data.attributes.remove(a)


# ─── SM_NAT_PEBBLE_SUCCULENT ─────────────────────────────────────────

# The catalog's clump f (10.1k tris) has to lose 60 % of its triangles to
# fit the 4k budget, which turns fleshy leaves into faceted crystals and
# leaves bake misses between them. Clump c (3.9k tris, same species, same
# texture set, no flower material) fits the budget at full resolution.
SUCCULENT_NODE = "cheiridopsis_succulent_c_LOD0"


@builds("SM_NAT_PEBBLE_SUCCULENT")
def pebble_succulent(job):
    """A cheiridopsis_succulent clump at full scan resolution (node c, see
    SUCCULENT_NODE), re-dyed to the catalog's grey-green: a satin, waxy
    (glaucous) cuticle with phytolith glints, baked onto its own mesh."""
    e = job.entry
    key = e["sources"][0]
    obj = F.import_scan(key, SUCCULENT_NODE)
    obj.name = job.mesh
    uv = obj.data.uv_layers.active.name
    maps = F.gltf_images(F.source(key))
    _fit(obj, height=job.height_m)
    for p in obj.data.polygons:
        p.use_smooth = True
    part = job.part("leaves")
    m = F.scan_dyed("Succulent_" + job.mesh, maps, part["tint"], uv=uv, rough=(0.42, 0.66), contrast=1.2)
    tex = _texel(obj, job.tex_res)
    sp = dict(part["features"])["sparkle"]
    RM.sparkle(m, cell_m=max(sp["cell_m"], 2.5 * tex), density=sp["density"], gloss=0.4, strength=0.12)
    RM._principled(m).inputs["IOR"].default_value = 1.45
    c = part.get("coat") or (0.45, 0.2)
    F.gloss(m, part["gloss"], (c[0] * 0.6, 0.32))       # wax bloom: a soft sheen, not a lacquer
    obj.data.materials.clear()
    obj.data.materials.append(m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, uv="smart", preview_bake=True)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.22)]})


# ─── SM_NAT_ICEPLANT ─────────────────────────────────────────────────

@builds("SM_NAT_ICEPLANT")
def iceplant(job):
    """crystalline_iceplant a at real size. The scan's leaves are cards on a
    black atlas (alphaMode MASK, but its JPG has no alpha), so the mask is
    the atlas luminance: faces wholly on the black are deleted and the rest
    bake with alpha (a two-sided, wind-free masked slot in UE). The bladder
    cells become clear glass beads over a smoky body."""
    import numpy as np
    e = job.entry
    key = e["sources"][0]
    obj = F.import_scan(key, e["scan_node"][key])
    obj.name = job.mesh
    uv = obj.data.uv_layers.active.name
    maps = F.gltf_images(F.source(key))
    _fit(obj, height=job.height_m)
    img = bpy.data.images.load(maps["diff"], check_existing=True)
    W, H = img.size
    px = np.empty(W * H * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    lum = px.reshape(H, W, 4)[:, :, :3].max(axis=2)

    def sample(p):
        return lum[int((p.y % 1.0) * (H - 1)), int((p.x % 1.0) * (W - 1))]

    bm = bmesh.new()
    bm.from_mesh(obj.data)
    uvl = bm.loops.layers.uv[uv]
    dead = []
    for f in bm.faces:
        pts = [lp[uvl].uv.copy() for lp in f.loops]
        c = sum(pts, Vector((0.0, 0.0))) / len(pts)
        probe = pts + [c] + [p.lerp(c, 0.5) for p in pts]
        if max(sample(p) for p in probe) < 0.06:
            dead.append(f)
    bmesh.ops.delete(bm, geom=dead, context='FACES')
    bm.to_mesh(obj.data)
    bm.free()
    for p in obj.data.polygons:
        p.use_smooth = True
    part = job.part("plant")
    m = F.scan_dyed("Iceplant_" + job.mesh, maps, part["tint"], uv=uv, rough=(0.3, 0.55), contrast=1.1)
    renorm(m, atlas_mean(maps["diff"]))
    nt = m.node_tree
    b = RM._principled(m)
    raw = _img_node(m, maps["diff"]).outputs["Color"]
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(raw, bw.inputs["Color"])
    nt.links.new(RM._mr(nt, bw.outputs["Val"], 0.004, 0.013, smooth=True), b.inputs["Alpha"])
    # bladder cells: clear domed beads (papillae), glossy, catching the sky
    tex = _texel(obj, job.tex_res)
    cell = max(0.0009, 3.0 * tex)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    vo = RM._voronoi(nt, tc.outputs["Object"], cell, 'F1', 0.85)
    vs = RM._sep(nt, vo.outputs["Color"])
    pick = RM._math(nt, 'LESS_THAN', vs.outputs["Red"], 0.6)
    dome = RM._math(nt, 'MULTIPLY', pick, RM._mr(nt, vo.outputs["Distance"], 0.46, 0.0, 0.0, 1.0, smooth=True))
    bead = RM._math(nt, 'MULTIPLY', pick, RM._mr(nt, vo.outputs["Distance"], 0.44, 0.3, smooth=True))
    RM._chain_normal(nt, b, dome, 0.7, distance=cell * 0.3)
    nt.links.new(RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', bead, 0.3), RM._color_socket(nt, b),
                             F.lin((0.64, 0.70, 0.69))), b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, bead, RM._rough_socket(nt, b), 0.07), b.inputs["Roughness"])
    c = part.get("coat") or (0.7, 0.08)
    RM._coat_mask(nt, b, RM._madd(nt, bead, 1.0 - c[0] * 0.5, c[0] * 0.5), c[1])
    b.inputs["IOR"].default_value = 1.4
    obj.data.materials.clear()
    obj.data.materials.append(m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, uv="smart", preview_bake=True)
    slot["wind"] = False                   # a stiff succulent mat: no foliage sway
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.18, view=(0.3, -1.0, 0.9))]})


# ─── SM_NAT_PEBBLES_BASALT ───────────────────────────────────────────

@builds("SM_NAT_PEBBLES_BASALT")
def pebbles_basalt(job):
    """The namaqualand_stones_01 set re-dyed to basalt (rock_material with
    groundmass salt and cavity dust), laid out as a loose spread 1.2 m
    across, each stone sunk 30-40 % and cut at the ground; after the bake,
    20 smaller copies (30-60 %) of the baked stones share the texture set."""
    e = job.entry
    key = e["sources"][0]
    nodes = e["scan_node"][key]
    rnd = job.rnd
    maps = F.gltf_images(F.source(key))
    placed = []

    def spot(r_min, rad, tries=200):
        for _ in range(tries):
            a = rnd.uniform(0, 2 * math.pi)
            d = rad * math.sqrt(rnd.random())
            p = Vector((d * math.cos(a), d * math.sin(a), 0.0))
            if all((p - q).length > r_min + rq for q, rq in placed):
                return p
        return p

    his, los = [], []
    for k, node in enumerate(nodes):
        o = F.import_scan(key, node)
        a, b = P.bounds([o])
        h = b.z - a.z
        rad = 0.5 * max(b.x - a.x, b.y - a.y)
        p = spot(rad, 0.42)
        placed.append((p, rad))
        sink = max(0.3 * h, h - 0.058) + rnd.uniform(0.0, 0.06 * h)
        M = (Matrix.Translation((p.x, p.y, -sink)) @ Matrix.Rotation(rnd.uniform(0, 2 * math.pi), 4, 'Z')
             @ Matrix.Translation((-(a.x + b.x) / 2, -(a.y + b.y) / 2, -a.z)))
        o.data.transform(M)
        for pg in o.data.polygons:
            pg.use_smooth = True
        lo = o.copy()
        lo.data = o.data.copy()
        P.link(lo)
        F.decimate(lo, 420)
        _cut_below(lo)
        _cut_below(o)
        bm = bmesh.new()
        bm.from_mesh(lo.data)
        pid = bm.faces.layers.int.new("pid")
        for f in bm.faces:
            f[pid] = k
        bm.to_mesh(lo.data)
        bm.free()
        his.append(o)
        los.append(lo)
    hi = P.join(his, "ScanHigh")
    lo = P.join(los, job.mesh)
    lo.data.materials.clear()
    part = dict(job.part("pebbles"))
    part["tint"] = tint_ramp(part["tint"], 0.5, 1.5)
    m = rock_material(job, maps, part, uv=hi.data.uv_layers.active.name, cells=_detail_cells(job, hi))
    hi.data.materials.clear()
    hi.data.materials.append(m)
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.004, ray=0.015, preview_bake=True)
    bpy.data.objects.remove(hi, do_unlink=True)
    # 20 small copies of the baked stones (they reuse the stones' texels)
    copies = []
    for i in range(20):
        k = rnd.randrange(len(nodes))
        c = lo.copy()
        c.data = lo.data.copy()
        P.link(c)
        bm = bmesh.new()
        bm.from_mesh(c.data)
        pid = bm.faces.layers.int.get("pid")
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[pid] != k], context='FACES')
        ctr = sum((v.co for v in bm.verts), Vector()) / max(len(bm.verts), 1)
        bm.to_mesh(c.data)
        bm.free()
        F.decimate(c, 110)
        s = rnd.uniform(0.3, 0.6)
        r0 = placed[k][1] * s
        p = spot(r0 * 0.8, 0.6)
        placed.append((p, r0))
        c.data.transform(Matrix.Translation((p.x, p.y, -rnd.uniform(0.0, 0.25) * 0.06 * s))
                         @ Matrix.Rotation(rnd.uniform(0, 2 * math.pi), 4, 'Z') @ Matrix.Scale(s, 4)
                         @ Matrix.Translation((-ctr.x, -ctr.y, 0.0)))
        _cut_below(c)
        copies.append(c)
    lo = P.join([lo] + copies, job.mesh)
    _remove_attr(lo, "pid")
    job.check_tris(lo)
    return F.Output(lo, [slot], extra={"closeups": [_closeup(lo, 0.12, view=(0.3, -1.0, 0.6), zf=0.3)]})


# ─── SM_NAT_CRYSTAL_LICHEN ───────────────────────────────────────────

def _plate(bm, centre, normal, up, r, sides, thick, rnd, mat_index, bottom=True):
    """One angular crystal plate: an irregular polygon (radius r) with a
    real thickness, lying across `normal`; returns the top-face verts.
    bottom=False leaves the underside open (it lies against the rock)."""
    n = Vector(normal).normalized()
    t1 = (Vector(up) - n * n.dot(up))
    t1 = t1.normalized() if t1.length > 1e-6 else n.orthogonal().normalized()
    t2 = n.cross(t1)
    a0 = rnd.uniform(0, 2 * math.pi)
    angs = sorted(a0 + 2 * math.pi * (i + rnd.uniform(-0.3, 0.3)) / sides for i in range(sides))
    top, bot = [], []
    for a in angs:
        rr = r * rnd.uniform(0.6, 1.0)
        p = Vector(centre) + (t1 * math.cos(a) * 1.15 + t2 * math.sin(a)) * rr
        top.append(bm.verts.new(p))
        bot.append(bm.verts.new(p - n * thick))
    fs = [bm.faces.new(top)]
    if bottom:
        fs.append(bm.faces.new(list(reversed(bot))))
    for i in range(sides):
        j = (i + 1) % sides
        fs.append(bm.faces.new((bot[i], bot[j], top[j], top[i])))
    for f in fs:
        f.material_index = mat_index
        f.smooth = False
    return top


def _surface_samples(obj, rnd, n, min_nz=0.15, min_z=0.0):
    """n area-weighted random points (location, normal) on obj's faces
    whose normal.z > min_nz."""
    me = obj.data
    me.calc_loop_triangles()
    tris, acc, tot = [], [], 0.0
    for t in me.loop_triangles:
        if t.normal.z > min_nz and t.center.z > min_z and t.area > 0.0:
            tot += t.area
            tris.append(t)
            acc.append(tot)
    import bisect
    out = []
    for _ in range(n):
        t = tris[min(len(tris) - 1, bisect.bisect_left(acc, rnd.random() * tot))]
        u, v = rnd.random(), rnd.random()
        if u + v > 1.0:
            u, v = 1.0 - u, 1.0 - v
        a, b, c = (me.vertices[i].co for i in t.vertices)
        out.append((a + (b - a) * u + (c - a) * v, t.normal.copy()))
    return out


@builds("SM_NAT_CRYSTAL_LICHEN")
def crystal_lichen(job):
    """A cold-grey moon_rock_04 chip stood up as an outcrop corner through
    the soil; its upper faces carry colonies of overlapping angular opal
    plates (2-15 mm, stepped like frost feathers) with clear gel beads on
    the plate rims (0.5-1.5 mm, bake-only geometry). Small plates live in
    the bake only; the larger ones are real (open-backed) geometry."""
    rnd = job.rnd
    key = job.entry["sources"][0]
    rock = F.import_scan(key, job.entry.get("scan_node", {}).get(key, "moon_rock_04_LOD0"))
    rock.name = "RockHigh"
    uv = rock.data.uv_layers.active.name
    maps = F.gltf_images(F.source(key))
    a, b = P.bounds([rock])
    ctr = (a + b) / 2
    rock.data.transform(Matrix.Rotation(math.radians(-55), 4, 'X') @ Matrix.Scale(1.5, 4)
                        @ Matrix.Translation(-ctr))
    a, b = P.bounds([rock])
    rock.data.transform(Matrix.Translation((0.0, 0.0, -a.z - 0.16 * (b.z - a.z))))
    _cut_below(rock)
    for p in rock.data.polygons:
        p.use_smooth = True
    part = job.part("rock")
    m_rock = F.scan_dyed("LichenRock_" + job.mesh, maps, tint_ramp(part["tint"], 0.5, 1.35), uv=uv,
                         rough=_ROUGH["S0"], contrast=1.1)
    pl = job.part("plates")
    # clear crystal over dark rock: a darker blue-grey body (the rock shows
    # through), milky-bright thin rims, glassy coat, specular glints
    clear = tuple(c * 0.66 for c in pl["tint"])
    m_plate = RM.opal("CrystalLichen", clear, rough=0.12, coat=RM.S3, laminae=0.0015,
                      milk=(0.86, 0.92, 0.96), edge=0.6, sparkle_m=0.0012)
    et = dict(pl.get("features", [])).get("edge_tint", {})
    RM.edge_tint(m_plate, et.get("rgb", (0.92, 0.96, 0.98)), amount=et.get("amount", 0.5), radius=0.0005)
    gb = job.part("gel_beads")
    m_gel = bpy.data.materials.new("GelBead")
    m_gel.use_nodes = True
    g = m_gel.node_tree.nodes["Principled BSDF"]
    g.inputs["Base Color"].default_value = (*F.lin(tuple(c * 0.62 for c in gb["tint"])), 1.0)
    g.inputs["Roughness"].default_value = 0.03
    g.inputs["IOR"].default_value = 1.38
    RM.glaze(m_gel, gb.get("coat", (1.0, 0.02)))
    a, b = P.bounds([rock])
    h_rock = b.z - a.z
    # colonies: 7-10 patch centres on the upper faces; plates are kept with a
    # gaussian falloff from the nearest centre, so they crowd and shingle
    samples = _surface_samples(rock, rnd, 5200, min_nz=0.12, min_z=0.12 * h_rock)
    centres = [samples[rnd.randrange(len(samples))][0] for _ in range(rnd.randint(7, 10))]
    sig = [rnd.uniform(0.018, 0.034) for _ in centres]
    bm_hi, bm_lo = bmesh.new(), bmesh.new()
    n_lo, n_hi = 0, 0
    lo_cap = 135
    for loc, nrm in samples:
        w = max(math.exp(-((loc - c).length / s) ** 2) for c, s in zip(centres, sig))
        if rnd.random() > w * 0.95:
            continue
        r = min(0.0075, max(0.001, rnd.lognormvariate(math.log(0.0024 + 0.0016 * w), 0.45)))
        downhill = Vector((0, 0, 1)) - nrm * nrm.z
        tilt = math.radians(rnd.uniform(10, 34))
        pn = (nrm * math.cos(tilt) - (downhill.normalized() if downhill.length > 1e-4 else nrm.orthogonal())
              * math.sin(tilt)).normalized()
        centre = loc + nrm * (r * math.sin(tilt) * 0.5 + 0.0003)
        thick = rnd.uniform(0.00035, 0.0006)
        sides = rnd.randint(5, 7)
        seed = rnd.random()
        up = downhill if downhill.length > 1e-4 else Vector((0, 1, 0))
        top = _plate(bm_hi, centre, pn, up, r, sides, thick, random.Random(seed), 1)
        n_hi += 1
        if r >= 0.0032 and n_lo < lo_cap:
            _plate(bm_lo, centre, pn, up, r, sides, thick, random.Random(seed), 0, bottom=False)
            n_lo += 1
        if r > 0.0016:
            for _ in range(rnd.randint(1, 3)):
                v = top[rnd.randrange(len(top))].co
                br = rnd.uniform(0.0005, 0.0015)
                pos = centre.lerp(v, 0.82) + pn * br * 0.5
                ico = bmesh.ops.create_icosphere(bm_hi, subdivisions=1, radius=br)
                for vv in ico["verts"]:
                    vv.co += pos
                for f in {f for vv in ico["verts"] for f in vv.link_faces}:
                    f.material_index = 2
                    f.smooth = True
    job.note("crystal lichen: %d plates (%d as geometry)" % (n_hi, n_lo))
    lo_tris = sum(len(f.verts) - 2 for f in bm_lo.faces)
    plates_hi = P.mesh_object("PlatesHigh", bm_hi)
    plates_lo = P.mesh_object("PlatesLow", bm_lo)
    lo_rock = _lo_copy(job, rock, target=job.tri_budget - lo_tris - 60, name="RockLow")
    rock.data.materials.clear()
    for mm in (m_rock, m_plate, m_gel):
        rock.data.materials.append(mm)
        plates_hi.data.materials.append(mm)
    hi = P.join([rock, plates_hi], "ScanHigh")
    lo = P.join([lo_rock, plates_lo], job.mesh)
    lo.data.materials.clear()
    _scale_to_height([hi, lo], job.height_m)
    job.check_tris(lo)
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.003, ray=0.01, preview_bake=True)
    bpy.data.objects.remove(hi, do_unlink=True)
    return F.Output(lo, [slot], extra={"closeups": [_closeup(lo, 0.2, view=(0.4, -1.0, 0.7), zf=0.75)]})


# ─── Moss cushions (SM_NAT_MOSS_DARK / _TEAL, PLT_NULLMINT_NODES bed) ──

def _outline(theta, lobes):
    return 1.0 + sum(a * math.cos(k * theta + ph) for k, a, ph in lobes)


def moss_bed(name, rx, ry, height, domes, lobes, res=0.015, edge_w=0.05, tile_m=0.45, floor=0.0,
             lumps=(0.0, 0.05), seed=0.0):
    """A low moss cushion: a top-projected grid clipped to a lobed outline
    (rx, ry radii; lobes = [(k, amp, phase)]); its height is a base mat
    `floor` thick plus the merged domes [(x, y, radius, h)], broken into
    hummocks (lumps = (relative amplitude, cell size m)), rolled off to
    z = 0 over edge_w at the margin with a rounded, tucked lip (a cushion
    has a wall, never a feathered flat skirt). UVSrc is in metres, UVDisp
    in tiles of tile_m (for the displacement). Returns the object."""
    from mathutils import noise as _nz
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    uvd = bm.loops.layers.uv.new("UVDisp")
    span = 1.0 + sum(abs(a) for _, a, _ in lobes)
    nx = int(2 * rx * span / res) + 1
    ny = int(2 * ry * span / res) + 1
    grid = {}

    def inside(x, y):
        u, v = x / rx, y / ry
        rho = math.hypot(u, v)
        lim = _outline(math.atan2(v, u), lobes)
        return (lim - rho) * min(rx, ry), lim, rho

    for i in range(nx):
        for j in range(ny):
            x = -rx * span + i * res
            y = -ry * span + j * res
            grid[i, j] = (x, y, inside(x, y))
    keep = set()
    for i in range(nx - 1):
        for j in range(ny - 1):
            if any(grid[i + di, j + dj][2][0] > 0 for di, dj in ((0, 0), (1, 0), (0, 1), (1, 1))):
                keep.add((i, j))
    verts = {}

    def vert(i, j):
        if (i, j) in verts:
            return verts[i, j]
        x, y, (d, lim, rho) = grid[i, j]
        if d <= 0:                                      # snap onto the outline
            k = lim / max(rho, 1e-6)
            x, y, d = x * k, y * k, 0.0
        zs = []
        for (cx, cy, cr, ch) in domes:
            q = ((x - cx) ** 2 + (y - cy) ** 2) / (cr * cr)
            zs.append(ch * max(0.0, 1.0 - q) ** 0.7)
        z = floor + (sum(zz ** 4 for zz in zs) ** 0.25 if zs else 0.0)
        if lumps[0] > 0.0:
            q = Vector((x / lumps[1], y / lumps[1], seed))
            z *= 1.0 + lumps[0] * (_nz.noise(q) + 0.45 * _nz.noise(q * 2.3 + Vector((5.1, 1.7, 0.0))))
        t = min(1.0, d / edge_w)
        z *= math.sqrt(max(0.0, 1.0 - (1.0 - t) ** 2)) * (0.35 + 0.65 * t)
        verts[i, j] = bm.verts.new((x, y, z))
        return verts[i, j]

    for (i, j) in sorted(keep):
        vs = [vert(i, j), vert(i + 1, j), vert(i + 1, j + 1), vert(i, j + 1)]
        if len(set(map(id, vs))) < 4:
            continue
        try:
            f = bm.faces.new(vs)
        except ValueError:
            continue
        f.smooth = True
        for lp in f.loops:
            lp[uvl].uv = (lp.vert.co.x, lp.vert.co.y)
            lp[uvd].uv = (lp.vert.co.x / tile_m, lp.vert.co.y / tile_m)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context='VERTS')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    obj = P.mesh_object(name, bm)
    a, b = P.bounds([obj])
    if b.z > 1e-6:
        obj.data.transform(Matrix.Diagonal((1.0, 1.0, height / b.z, 1.0)))
    return obj


def moss_high(lo, disp_path, disp_m, cuts=3):
    """The bake source of a moss cushion: lo subdivided and displaced along
    its normals by the scan's height map (real moss relief)."""
    hi = lo.copy()
    hi.data = lo.data.copy()
    hi.name = "MossHigh"
    P.link(hi)
    bm = bmesh.new()
    bm.from_mesh(hi.data)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=cuts, use_grid_fill=True)
    bm.to_mesh(hi.data)
    bm.free()
    tex = bpy.data.textures.new("MossDisp", 'IMAGE')
    tex.image = bpy.data.images.load(disp_path, check_existing=True)
    tex.image.colorspace_settings.name = 'Non-Color'
    d = hi.modifiers.new("Disp", 'DISPLACE')
    d.texture = tex
    d.texture_coords = 'UV'
    d.uv_layer = "UVDisp"
    d.strength = disp_m
    d.mid_level = 0.5
    P.apply_all(hi)
    for p in hi.data.polygons:
        p.use_smooth = True
    return hi


def moss_material(name, maps, tint, rough, tile_m, tips=None, tip_amount=0.7, litter=True, tint_hi=1.7):
    """Moss001 re-dyed (luminance -> tint ramp), its red needle-litter
    specks masked back to moss, optional paler tips on the scan's high
    points (its displacement map)."""
    m = F.scan_dyed(name, maps, tint_ramp(tint, 0.45, tint_hi), tile_m=tile_m, uv="UVSrc", rough=rough,
                    contrast=1.25)
    nt = m.node_tree
    b = RM._principled(m)
    dn = _img_node(m, maps["diff"])
    if litter and dn is not None:
        hsv = scan_mask(nt, dn.outputs["Color"], {"h": (0.0, 0.0, 0.08, 0.11), "s": (0.22, 0.32, 1.0, 1.0),
                                                   "v": (0.42, 0.52, 1.0, 1.0)})
        hsv2 = scan_mask(nt, dn.outputs["Color"], {"h": (0.88, 0.92, 1.0, 1.0), "s": (0.22, 0.32, 1.0, 1.0),
                                                    "v": (0.42, 0.52, 1.0, 1.0)})
        lit = RM._math(nt, 'MAXIMUM', hsv, hsv2)
        t0 = tint_ramp(tint, 0.45, tint_hi)[1][1]
        nt.links.new(RM._mix_rgb(nt, lit, RM._color_socket(nt, b), F.lin(t0)), b.inputs["Base Color"])
    if tips and maps.get("disp"):
        vec = dn.inputs["Vector"].links[0].from_socket if dn is not None and dn.inputs["Vector"].is_linked else None
        dt = F._tex(nt, vec, maps["disp"], True, box=False)
        hi = RM._math(nt, 'MULTIPLY', RM._mr(nt, dt.outputs["Color"], 0.66, 0.86, smooth=True), tip_amount)
        nt.links.new(RM._mix_rgb(nt, hi, RM._color_socket(nt, b), F.lin(tips)), b.inputs["Base Color"])
    return m


def _domes(rnd, rx, ry, n, r_rng, h_rng):
    out = []
    for k in range(n):
        a = 2 * math.pi * k / n + rnd.uniform(-0.4, 0.4)
        d = rnd.uniform(0.0, 0.55) if k else 0.0
        out.append((math.cos(a) * d * rx, math.sin(a) * d * ry, rnd.uniform(*r_rng), rnd.uniform(*h_rng)))
    return out


def _moss_job(job, part, rx, ry, n_domes, r_rng, h_rng, lobes, res, edge_w, disp_m, tips=None,
              extra=None, floor=0.0, lumps=(0.0, 0.05), tint_hi=1.7):
    key = part["base"]
    maps = job.src(key)
    tile = 0.45
    lo = moss_bed(job.mesh, rx, ry, job.height_m, _domes(job.rnd, rx, ry, n_domes, r_rng, h_rng), lobes,
                  res=res, edge_w=edge_w, tile_m=tile, floor=floor, lumps=lumps, seed=job.rnd.uniform(0, 50))
    hi = moss_high(lo, maps["disp"], disp_m)
    m = moss_material("Moss_" + job.mesh, maps, part["tint"], part.get("rough", (0.8, 0.95)), tile, tips=tips,
                      tint_hi=tint_hi)
    for k, w in dict(part.get("features", [])).items():
        if k == "wet":
            wet(m, w["amount"])
    F.gloss(m, part.get("gloss", "S0"), part.get("coat"))
    hi.data.materials.clear()
    hi.data.materials.append(m)
    return lo, hi, m


@builds("SM_NAT_MOSS_DARK")
def moss_dark(job):
    """MossFields black-green cushion: 3-5 merged domes 0.8 x 0.6 m, the
    Moss001 height map displacing real moss relief before the bake."""
    rnd = job.rnd
    part = job.part("moss")
    tips = dict(part.get("features", [])).get("tips")
    lobes = [(2, rnd.uniform(0.04, 0.08), rnd.uniform(0, 6.3)), (3, rnd.uniform(0.04, 0.08), rnd.uniform(0, 6.3)),
             (5, rnd.uniform(0.03, 0.05), rnd.uniform(0, 6.3)), (9, rnd.uniform(0.015, 0.025), rnd.uniform(0, 6.3)),
             (14, rnd.uniform(0.008, 0.014), rnd.uniform(0, 6.3))]
    lo, hi, m = _moss_job(job, part, 0.4, 0.3, rnd.randint(4, 6), (0.12, 0.22), (0.07, 0.13), lobes,
                          res=0.012, edge_w=0.045, disp_m=0.01, tips=(0.20, 0.23, 0.21) if tips else None,
                          floor=0.03, lumps=(0.16, 0.045), tint_hi=2.1)
    job.check_tris(lo)
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.012, ray=0.03, preview_bake=True)
    bpy.data.objects.remove(hi, do_unlink=True)
    return F.Output(lo, [slot], extra={"closeups": [_closeup(lo, 0.12, view=(0.3, -1.0, 0.55), zf=0.8)]})


@builds("SM_NAT_MOSS_TEAL")
def moss_teal(job):
    """Mid-depth teal moss: a thin creeping mat 1.2 x 0.7 m, 3-6 cm high,
    irregular lobed outline, damp in patches."""
    rnd = job.rnd
    part = job.part("moss")
    lobes = [(2, rnd.uniform(0.05, 0.1), rnd.uniform(0, 6.3)), (3, rnd.uniform(0.06, 0.1), rnd.uniform(0, 6.3)),
             (5, rnd.uniform(0.04, 0.07), rnd.uniform(0, 6.3)), (7, rnd.uniform(0.02, 0.04), rnd.uniform(0, 6.3)),
             (11, rnd.uniform(0.012, 0.02), rnd.uniform(0, 6.3)), (17, rnd.uniform(0.006, 0.012), rnd.uniform(0, 6.3))]
    lo, hi, m = _moss_job(job, part, 0.6, 0.35, rnd.randint(6, 9), (0.12, 0.24), (0.015, 0.035), lobes,
                          res=0.016, edge_w=0.03, disp_m=0.007, floor=0.016, lumps=(0.22, 0.05))
    job.check_tris(lo)
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.01, ray=0.025, preview_bake=True)
    bpy.data.objects.remove(hi, do_unlink=True)
    return F.Output(lo, [slot], extra={"closeups": [_closeup(lo, 0.1, view=(0.3, -1.0, 0.55), zf=0.8)]})


# ─── SM_NAT_KNIFELEAF_FAN ────────────────────────────────────────────

def _knife_material(job):
    """Knifeleaf blade: smoky silica glass as an opaque PBR surface -- grey
    body, faint parallel venation from the scan, glassy coat, and a
    continuous 1-2 mm pale opal band along both margins (F.leaf's QRRim)."""
    part = job.part("blade")
    maps = F.venation_maps()
    m = bpy.data.materials.new("Knifeleaf_" + job.mesh)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UVSrc"
    d = F._tex(nt, uvn.outputs["UV"], maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], 0.05)
    vm = F._tex(nt, uvn.outputs["UV"], maps["veins"], True, box=False)
    vein = RM._mr(nt, vm.outputs["Color"], 0.15, 0.8, smooth=True)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = RM._noise(nt, tc, 1.0 / 0.05, 3.0, 0.5)
    # smoky glass reads dark where it is thick (the midrib) and clears toward
    # the thin margins; the opal band itself is a narrow 1-2 mm line
    tint = part["tint"]
    body = RM._ramp(nt, n.outputs["Fac"], [(0.3, F.lin(tuple(c * 0.42 for c in (tint[0] * 1.02, tint[1], tint[2] * 0.96)))),
                                          (0.7, F.lin(tuple(c * 0.6 for c in (tint[0] * 1.03, tint[1], tint[2] * 0.95))))])
    body = RM._scale_col(nt, body, RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.12, 0.88), 1.2))
    body = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', vein, 0.35), body, F.lin(tuple(c * 0.36 for c in tint)))
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "QRRim"
    rr = RM._sep(nt, vc.outputs["Color"]).outputs["Red"]
    thin = RM._math(nt, 'MULTIPLY', RM._mr(nt, rr, 0.4, 0.9, smooth=True), 0.55)
    body = RM._mix_rgb(nt, thin, body, F.lin(tuple(min(1.0, c * 1.45) for c in tint)))
    rim = RM._mr(nt, rr, 0.9, 0.975, smooth=True)
    eb = dict(part.get("features", [])).get("edge_band", {})
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', rim, 0.8), body, F.lin(eb.get("rgb", (0.82, 0.84, 0.86))))
    nt.links.new(col, b.inputs["Base Color"])
    # sand-blast frost low on the blade (wind-driven sand near the ground),
    # polished toward the tip: roughness 0.3 at the crown -> 0.05 up high
    geo_z = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], geo_z.inputs["Vector"])
    frost = RM._mr(nt, geo_z.outputs["Z"], 0.22, 0.02, smooth=True)
    pit = RM._noise(nt, tc, 1.0 / 0.0015, 2.0, 0.6)
    r_frost = RM._madd(nt, pit.outputs["Fac"], 0.18, 0.2)
    r_pol = RM._madd(nt, n.outputs["Fac"], 0.04, 0.04)
    nt.links.new(RM._mix_f(nt, rim, RM._mix_f(nt, frost, r_pol, r_frost), 0.12), b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = "UVSrc"
    nm.inputs["Strength"].default_value = part.get("relief", (None, 0.2, 0.2))[1]
    nt.links.new(F._tex(nt, uvn.outputs["UV"], maps["nor_gl"], True, box=False).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    RM._chain_normal(nt, b, vein, 0.15, distance=0.0004)
    b.inputs["IOR"].default_value = 1.45
    RM.glaze(m, (1.0, 0.04))
    RM._coat_mask(nt, b, RM._mix_f(nt, frost, 1.0, 0.2), 0.04)
    return m


@builds("SM_NAT_KNIFELEAF_FAN")
def knifeleaf_fan(job):
    """GlassDunes Knifeleaf Fan: 9-15 stiff blade leaves (30-60 cm, 4-6 cm
    wide, 2 mm thick, pointed) fanning from a buried crown like an open
    hand of knives; pale opal margins."""
    rnd = job.rnd
    H = job.height_m
    crown = job.part("crown")
    mats = [_knife_material(job),
            F.scan_dyed("KnifeCrown", job.src(crown["base"]), tint_ramp(crown["tint"], 0.6, 1.6), tile_m=0.5,
                        uv="UVSrc", rough=_ROUGH.get(crown.get("gloss", "S1")), contrast=1.2)]
    F.gloss(mats[1], crown.get("gloss", "S1"))
    BLADE, CROWN = 0, 1
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    # an open hand: the blades stand in one fan plane (equitant, like an
    # iris fan) spread from vertical to ~70 deg either side, the middle
    # ones longest; each leans a few degrees out of the plane, alternately
    n = rnd.randint(12, 15)
    fan_az = rnd.uniform(0, 2 * math.pi)
    D = Vector((math.cos(fan_az), math.sin(fan_az), 0.0))
    N = Vector((-math.sin(fan_az), math.cos(fan_az), 0.0))
    Z = Vector((0.0, 0.0, 1.0))
    spread = math.radians(rnd.uniform(62, 74))
    for k in range(n):
        f = -1.0 + 2.0 * (k + 0.5) / n
        th = f * spread + math.radians(rnd.uniform(-5, 5))
        oop = math.radians((7 if k % 2 else -7) + rnd.uniform(-4, 4))
        L = 0.62 * (1.0 - 0.5 * abs(f) ** 1.6) * rnd.uniform(0.88, 1.05)
        axis = (Z * math.cos(th) + D * math.sin(th)).normalized()
        axis = (axis * math.cos(oop) + N * math.sin(oop)).normalized()
        w = rnd.uniform(0.042, 0.06) * (1.0 - 0.2 * abs(f))
        base = D * (0.022 * f + rnd.uniform(-0.004, 0.004)) + N * rnd.uniform(-0.006, 0.006) + Vector((0, 0, 0.008))
        broken = k in (0, n - 1) and rnd.random() < 0.6
        if broken:                                  # an old blade snapped off: blunt conchoidal end
            L *= rnd.uniform(0.25, 0.45)

            def prof(s):
                return (0.42 + 0.58 * min(1.0, s / 0.22)) * (1.0 - 0.25 * s)
        else:
            def prof(s):
                return (0.42 + 0.58 * min(1.0, s / 0.22)) * (1.0 if s < 0.3 else max(0.0, (1.0 - s) / 0.7) ** 0.9)

        F.leaf(bm, base, axis, N if k % 2 else -N, L, width_ratio=w / L, segs=(10, 2), fold=0.1,
               arch=rnd.uniform(0.0, 0.03) + 0.04 * abs(f), twist=rnd.uniform(-10, 10), mat_index=BLADE,
               flip=rnd.random() < 0.5, profile=prof, thickness=0.002)
    _soil_disc(bm, uvl, 0.06, 0.018, rnd, CROWN, rings=4, segs=14)
    obj = P.mesh_object(job.mesh, bm)
    for m in mats:
        obj.data.materials.append(m)
    _scale_to_height([obj], H)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.18, view=(0.45, -1.0, 0.35), zf=0.55)]})


# ─── Grass blades from the grass_medium_02 atlas ─────────────────────
# Blade centre lines measured on grass_medium_02_diff_2k.jpg (connected
# components of the non-black texels): (u, v, half-width) from the blade
# base (low v) to its tip, in UV units. Each ribbon blade maps one of
# these strips, a little wider than the blade, so the atlas luminance
# cuts the real blade outline (and its tip) as alpha.
GRASS_BLADES = {
    "g1": [(0.041, 0.133, 0.0107), (0.0469, 0.322, 0.0127), (0.0518, 0.512, 0.0156), (0.0594, 0.701, 0.0186),
           (0.0699, 0.795, 0.0166), (0.0875, 0.891, 0.0156), (0.13, 0.95, 0.01)],
    "g3": [(0.9336, 0.0996, 0.0088), (0.9281, 0.197, 0.0146), (0.9283, 0.295, 0.0156), (0.9307, 0.393, 0.0195),
           (0.9297, 0.488, 0.0225), (0.9297, 0.586, 0.0205), (0.931, 0.684, 0.0156), (0.9395, 0.781, 0.0137),
           (0.9447, 0.879, 0.016), (0.905, 0.94, 0.008)],
    "g5": [(0.1984, 0.1113, 0.0078), (0.1587, 0.1914, 0.0088), (0.1562, 0.2715, 0.0088), (0.1592, 0.3535, 0.0098),
           (0.1611, 0.4336, 0.0117), (0.165, 0.5137, 0.0117), (0.1705, 0.5957, 0.0098), (0.1748, 0.6758, 0.0059),
           (0.1939, 0.7559, 0.0049)],
    "g6": [(0.685, 0.1074, 0.0049), (0.6865, 0.1797, 0.0098), (0.6836, 0.252, 0.0107), (0.6836, 0.3242, 0.0088),
           (0.6803, 0.3965, 0.0078), (0.6777, 0.4688, 0.0068), (0.6777, 0.541, 0.0068), (0.6738, 0.6133, 0.0049),
           (0.6748, 0.6855, 0.0059), (0.6799, 0.7578, 0.0049)],
    "g7": [(0.3689, 0.2754, 0.0088), (0.373, 0.3262, 0.0127), (0.376, 0.375, 0.0137), (0.3803, 0.4238, 0.0137),
           (0.384, 0.4727, 0.0127), (0.3887, 0.5215, 0.0107), (0.3916, 0.5723, 0.0098), (0.3949, 0.6211, 0.0088),
           (0.4004, 0.6699, 0.0068), (0.4006, 0.7188, 0.0039)],
    # dry tan blades (the outer, older ones)
    "d8": [(0.8053, 0.3828, 0.0117), (0.8094, 0.4199, 0.0137), (0.8107, 0.4551, 0.0146), (0.8125, 0.4902, 0.0146),
           (0.8158, 0.5273, 0.0146), (0.8201, 0.5625, 0.0137), (0.8235, 0.5977, 0.0127), (0.8281, 0.6348, 0.0107),
           (0.833, 0.6699, 0.0098), (0.8383, 0.7051, 0.0088), (0.8425, 0.7402, 0.0078)],
    "d10": [(0.8441, 0.0039, 0.0059), (0.8447, 0.0312, 0.0078), (0.8405, 0.0586, 0.0078), (0.8371, 0.084, 0.0078),
            (0.8338, 0.1113, 0.0078), (0.8301, 0.1367, 0.0068), (0.8265, 0.1641, 0.0068), (0.8232, 0.1914, 0.0059),
            (0.8203, 0.2168, 0.0068)],
}
GREEN_BLADES = ("g1", "g3", "g5", "g6", "g7")
DRY_BLADES = ("d8", "d10")


def _strip_at(strip, s):
    """(u, v, hw) at fraction s (0 base .. 1 tip) along a measured strip."""
    s = min(max(s, 0.0), 1.0) * (len(strip) - 1)
    i = min(int(s), len(strip) - 2)
    f = s - i
    return tuple(a + (b - a) * f for a, b in zip(strip[i], strip[i + 1]))


def ribbon_blade(bm, uvl, col, pts, normals, widths, strip, rnd_val, dry, fold=0.25, mat_index=0, pad=1.35):
    """One grass ribbon along pts (centre line) with per-point surface
    normals and half-widths; V-folded along its midrib (fold x half-width),
    UVs on the atlas strip (padded), QRBlade colour = (random, dry, s)."""
    n = len(pts)
    rows = []
    for i, p in enumerate(pts):
        s = i / (n - 1)
        t_ = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
        nr = (normals[i] - t_ * normals[i].dot(t_)).normalized()
        side = t_.cross(nr).normalized()
        w = widths[i]
        u, v, hw = _strip_at(strip, s)
        row = []
        for t in (-1.0, 0.0, 1.0):
            co = p + side * (t * w) + nr * ((1.0 - abs(t)) * fold * w)
            vv = bm.verts.new(co)
            vv[col] = (rnd_val, dry, s, 1.0)
            row.append((vv, (u + t * hw * pad, v)))
        rows.append(row)
    for i in range(n - 1):
        for j in range(2):
            q = (rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j])
            f = bm.faces.new([c[0] for c in q])
            f.material_index = mat_index
            f.smooth = True
            for lp, c in zip(f.loops, q):
                lp[uvl].uv = c[1]


def grass_material(name, maps, tint, mean, teal=None, dry_shift=0.32, rough=(0.5, 0.8), coat=None,
                   contrast=1.1, alpha=True):
    """Atlas blades re-dyed: luminance / the atlas's blade mean -> tint
    ramp; QRBlade.g (dry) shifts a blade up the ramp (straw), QRBlade.r
    < 0.1 turns it soft teal; the margins (alpha fringe) paler and glossier
    (silica edge); atlas luminance = alpha."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UVSrc"
    d = F._tex(nt, uvn.outputs["UV"], maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], mean)
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "QRBlade"
    vs = RM._sep(nt, vc.outputs["Color"])
    pos = RM._madd(nt, RM._math(nt, 'SUBTRACT', norm, 1.0), 0.5 * contrast,
                   RM._madd(nt, vs.outputs["Green"], dry_shift, 0.5))
    stops = [(p, F.lin(c)) for p, c in tint_ramp(tint)]
    col = RM._ramp(nt, RM._math(nt, 'MINIMUM', RM._math(nt, 'MAXIMUM', pos, 0.0), 1.0), stops)
    col = RM._scale_col(nt, col, RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.35, 0.65), 1.5))
    if teal:
        tl = RM._scale_col(nt, F.lin(teal), RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.35, 0.65), 1.5))
        col = RM._mix_rgb(nt, RM._math(nt, 'LESS_THAN', vs.outputs["Red"], 0.1), col, tl)
    a = RM._mr(nt, bw.outputs["Val"], 0.004, 0.014, smooth=True)
    edge = RM._math(nt, 'MULTIPLY', RM._mr(nt, bw.outputs["Val"], 0.004, 0.02, 1.0, 0.0, smooth=True), a)
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', edge, 0.5), col, RM._scale_col(nt, col, 1.45))
    nt.links.new(col, b.inputs["Base Color"])
    if maps.get("arm"):
        arm = F._tex(nt, uvn.outputs["UV"], maps["arm"], True, box=False)
        r = RM._mr(nt, RM._sep(nt, arm.outputs["Color"]).outputs["Green"], 0.0, 1.0, rough[0], rough[1])
    else:
        r = sum(rough) / 2
    nt.links.new(RM._mix_f(nt, edge, r, rough[0] * 0.6), b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = "UVSrc"
    nt.links.new(F._tex(nt, uvn.outputs["UV"], maps["nor_gl"], True, box=False).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    if alpha:
        nt.links.new(a, b.inputs["Alpha"])
    b.inputs["IOR"].default_value = 1.45
    if coat:
        RM.glaze(m, coat)
    return m


def _blade_path(base, L, az_out, lean0, comb_dir, comb_deg, kink=None, nseg=10, rnd=None):
    """Centre line of one blade: rises from `base` leaning lean0 (deg) toward
    az_out, then bends toward comb_dir until comb_deg at the tip; a kink
    (s, extra deg) snaps it down sharply there (dry, broken blades).
    Returns (points, surface normals)."""
    pts, nrms = [base.copy()], []
    p = base.copy()
    dl = L / nseg
    out = Vector((math.cos(az_out), math.sin(az_out), 0.0))
    for i in range(nseg):
        s = (i + 0.5) / nseg
        ang = math.radians(lean0 + (comb_deg - lean0) * s ** 1.4)
        if kink and s > kink[0]:
            ang += math.radians(kink[1])
        horiz = (out * (1.0 - s ** 0.8) + comb_dir * (s ** 0.8 + 0.25)).normalized()
        d = horiz * math.sin(ang) + Vector((0, 0, math.cos(ang)))
        p = p + d * dl
        pts.append(p.copy())
    for i, q in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        side = Vector((0, 0, 1)).cross(t)
        side = side.normalized() if side.length > 1e-5 else Vector((0, 1, 0))
        nrms.append(t.cross(side).normalized() * -1.0)
    return pts, nrms


@builds("SM_NAT_WINDGRASS")
def windgrass(job):
    """WindPlains wind-combed growth: a 0.35 m tuft of 60-90 V-folded
    silica blade ribbons, all combed 25-40 deg toward +X (the mesh keeps
    a fixed yaw, so scattered tufts line up into parallel bands); outer,
    older blades dry, straw-tan and kinked. Each ribbon carries one real
    blade of grass_medium_02 (atlas strip, alpha-cut outline)."""
    rnd = job.rnd
    part = job.part("blades")
    maps = F.gltf_images(F.source(part["base"]))
    feats = dict(part.get("features", []))
    teal = tuple(part["tint"][-1][1]) if "teal_cast" in feats else None
    tint = [st for st in part["tint"] if st[0] < 1.0] if teal else part["tint"]
    tint = [(p / tint[-1][0], c) for p, c in tint]
    m = grass_material("Windgrass_" + job.mesh, maps, tint, atlas_mean(maps["diff"]), teal=teal,
                       rough=_ROUGH[part.get("gloss", "S1")], coat=part.get("coat"))
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    col = bm.verts.layers.float_color.new("QRBlade")
    comb = Vector((1.0, 0.0, 0.0))
    n = rnd.randint(72, 86)
    for k in range(n):
        r = 0.055 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        base = Vector((r * math.cos(a), r * math.sin(a), 0.0))
        outer = r / 0.055
        dry = 1.0 if (outer > 0.75 and rnd.random() < 0.7) or rnd.random() < 0.12 else 0.0
        L = rnd.uniform(0.17, 0.46) * (0.85 if dry else 1.0)
        comb_deg = rnd.uniform(25, 40) + 22 * (L / 0.46) ** 2 + (10 if dry else 0)
        lean0 = 4 + 22 * outer + rnd.uniform(-4, 4)
        kink = (rnd.uniform(0.45, 0.7), rnd.uniform(25, 55)) if dry and rnd.random() < 0.6 else None
        pts, nrms = _blade_path(base, L, a + rnd.uniform(-0.3, 0.3), lean0, comb, comb_deg, kink=kink, nseg=11)
        key = rnd.choice(DRY_BLADES if dry else GREEN_BLADES)
        W = rnd.uniform(0.002, 0.0035)          # ribbon half-width; the alpha-cut blade is ~1/1.35 of it
        widths = [W * (1.0 if i < len(pts) - 2 else 0.6) for i in range(len(pts))]
        ribbon_blade(bm, uvl, col, pts, nrms, widths, GRASS_BLADES[key], rnd.random(), dry, fold=0.3)
    obj = P.mesh_object(job.mesh, bm)
    obj.data.materials.append(m)
    _scale_to_height([obj], job.height_m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, uv="smart", preview_bake=True)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.2, view=(0.2, -1.0, 0.25), zf=0.5)]})


# ─── wild_rooibos_bush: cards -> geometry (SHRUB_DRY, CINDER_THORN) ───

ROOIBOS = "ph:wild_rooibos_bush"
ROOIBOS_BARK_UV = ((0.665, 0.985), (0.04, 0.96))     # the atlas's tiling bark strip (u, v ranges)


def rooibos_cards(obj):
    """Split an imported wild_rooibos_bush node into its opaque stems and
    its alpha cards. Each card island becomes a record of what it draws:
    the drawn pixels (atlas luminance) inside the card are mapped to 3D
    through the card's UV->3D affine map, and their principal axis gives
    the sprig / twig line. The base is the end nearest the stems.
    Returns (stem material index, [card dicts]); the card faces are deleted
    from obj (the stems stay)."""
    import numpy as np
    from mathutils.kdtree import KDTree
    me = obj.data
    names = [m.name.split(".")[0] if m else "" for m in me.materials]
    i_twig = next(i for i, n in enumerate(names) if n.endswith("_twigs"))
    i_leaf = next(i for i, n in enumerate(names) if n.endswith("_leaves"))
    i_stem = next(i for i, n in enumerate(names) if i not in (i_twig, i_leaf))
    maps = F.gltf_images(F.source(ROOIBOS))
    img = bpy.data.images.load(maps["diff"], check_existing=True)
    W, H = img.size
    px = np.empty(W * H * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    lum = px.reshape(H, W, 4)[:, :, :3].max(axis=2)
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.faces.ensure_lookup_table()
    uvl = bm.loops.layers.uv.active
    stem_co = [v.co.copy() for f in bm.faces if f.material_index == i_stem for v in f.verts]
    kd = KDTree(len(stem_co))
    for i, c in enumerate(stem_co):
        kd.insert(c, i)
    kd.balance()
    seen = set()
    cards = []
    for f0 in bm.faces:
        if f0.material_index not in (i_twig, i_leaf) or f0.index in seen:
            continue
        kind = f0.material_index
        stack, isl = [f0], []
        while stack:
            g = stack.pop()
            if g.index in seen:
                continue
            seen.add(g.index)
            isl.append(g)
            for e in g.edges:
                for h in e.link_faces:
                    if h.material_index == kind and h.index not in seen:
                        stack.append(h)
        # UV -> 3D affine map of the card (least squares over its corners)
        rows, xyz = [], []
        for f in isl:
            for lp in f.loops:
                u, v = lp[uvl].uv
                rows.append((u, v, 1.0))
                xyz.append(tuple(lp.vert.co))
        A = np.array(rows)
        X = np.array(xyz)
        M, *_ = np.linalg.lstsq(A, X, rcond=None)
        u0, v0 = A[:, 0].min(), A[:, 1].min()
        u1, v1 = A[:, 0].max(), A[:, 1].max()
        x0, x1 = int(u0 * (W - 1)), int(u1 * (W - 1)) + 1
        y0, y1 = int(v0 * (H - 1)), int(v1 * (H - 1)) + 1
        sub = lum[max(y0, 0):min(y1, H), max(x0, 0):min(x1, W)]
        ys, xs = np.nonzero(sub > 0.12)
        if len(xs) < 6:
            continue
        step = max(1, len(xs) // 400)
        uv = np.stack([(xs[::step] + max(x0, 0)) / (W - 1), (ys[::step] + max(y0, 0)) / (H - 1),
                       np.ones(len(xs[::step]))], axis=1)
        P3 = uv @ M
        c = P3.mean(axis=0)
        _, sv, vt = np.linalg.svd(P3 - c, full_matrices=False)
        ax = vt[0]
        t = (P3 - c) @ ax
        lo_t, hi_t = np.percentile(t, 2), np.percentile(t, 98)
        p0 = Vector(c + ax * lo_t)
        p1 = Vector(c + ax * hi_t)
        d0 = kd.find(p0)[2]
        d1 = kd.find(p1)[2]
        base, tip = (p0, p1) if d0 <= d1 else (p1, p0)
        side = (P3 - c) @ vt[1]
        cards.append({"kind": "twig" if kind == i_twig else "leaf", "base": base, "tip": tip,
                      "spread": float(np.percentile(np.abs(side), 90)),
                      "normal": Vector(vt[2]).normalized(), "plane": Vector(vt[1]).normalized()})
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index in (i_twig, i_leaf)], context='FACES')
    bm.to_mesh(me)
    bm.free()
    return i_stem, cards


def needle(bm, uvl, base, tip, r0, mat_index, sides=3):
    """A needle / thorn: an open cone of `sides` faces, base radius r0.
    UV v runs 0 (base) -> 1 (tip): materials ramp along it."""
    d = tip - base
    t = d.normalized()
    a = t.orthogonal().normalized()
    b = t.cross(a)
    ring = [bm.verts.new(base + (a * math.cos(th) + b * math.sin(th)) * r0)
            for th in (2 * math.pi * i / sides for i in range(sides))]
    apex = bm.verts.new(tip)
    for i in range(sides):
        f = bm.faces.new((ring[i], ring[(i + 1) % sides], apex))
        f.material_index = mat_index
        f.smooth = True
        for lp, uvv in zip(f.loops, ((i / sides, 0.0), ((i + 1) / sides, 0.0), ((i + 0.5) / sides, 1.0))):
            lp[uvl].uv = uvv


def _rot(v, axis, ang):
    return Matrix.Rotation(ang, 3, axis) @ v


def strip_material(name, maps, strip, tint, tile=1.0, rough=(0.5, 0.8), contrast=1.1, mean=None):
    """Bark / stalk relief from one strip of a model atlas (like the Ferric
    stem): UVs from F.tube (u around, v along, in tiles) are folded into the
    strip (u wraps, v ping-pongs), luminance re-dyed to tint."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UVSrc"
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uvn.outputs["UV"], sep.inputs["Vector"])
    (u0, u1), (v0, v1) = strip
    u = RM._madd(nt, RM._math(nt, 'FRACT', sep.outputs["X"]), u1 - u0, u0)
    v = RM._madd(nt, RM._math(nt, 'PINGPONG', RM._math(nt, 'MULTIPLY', sep.outputs["Y"], tile), 1.0), v1 - v0, v0)
    cc = nt.nodes.new("ShaderNodeCombineXYZ")
    nt.links.new(u, cc.inputs["X"])
    nt.links.new(v, cc.inputs["Y"])
    d = F._tex(nt, cc.outputs["Vector"], maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], mean or atlas_mean(maps["diff"]))
    pos = RM._madd(nt, RM._math(nt, 'SUBTRACT', norm, 1.0), 0.5 * contrast, 0.5)
    col = RM._ramp(nt, RM._math(nt, 'MINIMUM', RM._math(nt, 'MAXIMUM', pos, 0.0), 1.0),
                   [(p, F.lin(c_)) for p, c_ in tint_ramp(tint)])
    col = RM._scale_col(nt, col, RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.35, 0.65), 1.6))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(RM._mr(nt, norm, 0.5, 1.5, rough[1], rough[0]), b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = "UVSrc"
    nt.links.new(F._tex(nt, cc.outputs["Vector"], maps["nor_gl"], True, box=False).outputs["Color"],
                 nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    return m


def rooibos_stem_material(name, tint, rough, char=False, uv="UVMap"):
    """The scan's own opaque stems (their atlas UVs), re-dyed. char=True:
    heat-baked charcoal wood with a fine alligator crackle (Cinder Thorn)."""
    maps = F.gltf_images(F.source(ROOIBOS))
    m = F.scan_dyed(name, maps, tint_ramp(tint, 0.5, 1.6), uv=uv, rough=rough, contrast=1.2)
    renorm(m, atlas_mean(maps["diff"]))
    if char:
        nt = m.node_tree
        b = RM._principled(m)
        tc = nt.nodes.new("ShaderNodeTexCoord")
        ve = RM._voronoi(nt, RM._stretch(nt, tc, 'Z', 0.45), 0.004, 'DISTANCE_TO_EDGE', 0.9)
        crack = RM._mr(nt, ve.outputs["Distance"], 0.0, 0.07, 1.0, 0.0, smooth=True)
        nt.links.new(RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', crack, 0.8), RM._color_socket(nt, b),
                                 F.lin((0.012, 0.011, 0.01))), b.inputs["Base Color"])
        nt.links.new(RM._mix_f(nt, crack, RM._madd(nt, ve.outputs["Distance"], -0.6, 0.42), 0.9),
                     b.inputs["Roughness"])
        RM._chain_normal(nt, b, RM._math(nt, 'SUBTRACT', 1.0, crack), 0.5, distance=0.0006)
        RM.sparkle(m, cell_m=0.0012, density=0.05, gloss=0.4, strength=0.1)
    return m


def needle_material(name, stops, rough=(0.35, 0.55), coat=None, tip=None, seed=0.0):
    """Needles / thorns: colour ramps base -> tip along UV v, each needle
    jittered by object-space noise; tip = (rgb, from_v, rough): a pale
    cap over the last part (the opal tip)."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UVSrc"
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uvn.outputs["UV"], sep.inputs["Vector"])
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = RM._noise(nt, tc, 1.0 / 0.03, 2.0, 0.5)
    pos = RM._math(nt, 'MINIMUM', RM._math(nt, 'MAXIMUM', RM._madd(nt, n.outputs["Fac"], 0.3, RM._madd(
        nt, sep.outputs["Y"], 0.85, -0.15)), 0.0), 1.0)
    col = RM._ramp(nt, pos, [(p, F.lin(c_)) for p, c_ in stops])
    fine = RM._noise(nt, tc, 1.0 / 0.002, 2.0, 0.5)
    col = RM._scale_col(nt, col, RM._madd(nt, fine.outputs["Fac"], 0.3, 0.85))
    r = RM._madd(nt, fine.outputs["Fac"], rough[1] - rough[0], rough[0])
    if tip:
        cap = RM._mr(nt, sep.outputs["Y"], tip[1] - 0.04, tip[1] + 0.02, smooth=True)
        col = RM._mix_rgb(nt, cap, col, F.lin(tip[0]))
        r = RM._mix_f(nt, cap, r, tip[2])
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(r, b.inputs["Roughness"])
    RM._chain_normal(nt, b, fine.outputs["Fac"], 0.2, distance=0.0003)
    b.inputs["IOR"].default_value = 1.45
    if coat:
        RM.glaze(m, coat)
    return m


def _sprig_needles(bm, uvl, card, rnd, n, length, r0, mat_index, spread_deg=(25, 55), along=(0.08, 0.9)):
    """n needles fanning from a sprig line (card base -> tip), alternating
    sides in the card plane with some out-of-plane scatter."""
    base, tip = card["base"], card["tip"]
    ax = (tip - base)
    L = ax.length
    if L < 1e-4:
        return
    ax = ax / L
    for i in range(n):
        s = rnd.uniform(*along)
        p = base + ax * (L * s)
        sgn = 1.0 if i % 2 else -1.0
        d = _rot(ax, card["normal"], sgn * math.radians(rnd.uniform(*spread_deg)))
        d = _rot(d, ax, math.radians(rnd.uniform(-35, 35)))
        ln = length * rnd.uniform(0.7, 1.15) * (1.0 - 0.35 * s)
        needle(bm, uvl, p, p + d * ln, r0 * rnd.uniform(0.8, 1.2), mat_index)


def rooibos_import(nodes, offsets=None, rnd=None):
    """Import wild_rooibos_bush nodes (each centred, base at z = 0, placed
    at its offset with a random yaw); returns one joined object."""
    objs = []
    for k, node in enumerate(nodes):
        o = F.import_scan(ROOIBOS, node)
        a, b = P.bounds([o])
        off = (offsets or [(0.0, 0.0)] * len(nodes))[k]
        yaw = rnd.uniform(0, 2 * math.pi) if rnd else 0.0
        o.data.transform(Matrix.Translation((off[0], off[1], 0.0)) @ Matrix.Rotation(yaw, 4, 'Z')
                         @ Matrix.Translation((-(a.x + b.x) / 2, -(a.y + b.y) / 2, -a.z)))
        objs.append(o)
    return P.join(objs, "Rooibos") if len(objs) > 1 else objs[0]


@builds("SM_NAT_SHRUB_DRY")
def shrub_dry(job):
    """The wild_rooibos_bush d at real size: its opaque wiry stems kept and
    re-dyed grey-brown; every alpha needle card becomes geometry needles
    (3-sided, straw-grey ramp base -> tip) along the sprig the card drew;
    twig cards become thin stalks. No black, no red, no pods."""
    rnd = job.rnd
    e = job.entry
    obj = rooibos_import([e["scan_node"][ROOIBOS]], rnd=rnd)
    obj.name = job.mesh
    uv = obj.data.uv_layers.active.name
    i_stem, cards = rooibos_cards(obj)
    st, nd = job.part("stems"), job.part("needles")
    maps = F.gltf_images(F.source(ROOIBOS))
    m_stem = rooibos_stem_material("ShrubStem", st["tint"], _ROUGH[st.get("gloss", "S1")], uv=uv)
    F.gloss(m_stem, st.get("gloss", "S1"))
    m_twig = strip_material("ShrubTwig", maps, ROOIBOS_BARK_UV, tint_ramp(st["tint"], 0.55, 1.5), tile=0.6)
    F.gloss(m_twig, "S1")
    m_need = needle_material("ShrubNeedle", nd["tint"], rough=(0.4, 0.6), coat=nd.get("coat"))
    me = obj.data
    me.materials.clear()
    for m in (m_stem, m_twig, m_need):
        me.materials.append(m)
    bm = bmesh.new()
    bm.from_mesh(me)
    for f in bm.faces:
        f.material_index = 0
    uvl = bm.loops.layers.uv[uv]
    leaves = [c for c in cards if c["kind"] == "leaf"]
    twigs = [c for c in cards if c["kind"] == "twig"]
    stem_tris = sum(len(f.verts) - 2 for f in bm.faces)
    budget = job.tri_budget - stem_tris - 18 * len(twigs) - 100
    per = max(3, min(9, budget // max(1, 3 * len(leaves))))
    for c in twigs:
        L = (c["tip"] - c["base"]).length
        mid = c["base"].lerp(c["tip"], 0.5) + c["plane"] * (0.08 * L * rnd.uniform(-1, 1))
        F.tube("twig", [c["base"], mid, c["tip"]], [0.0012, 0.0009, 0.0004], sides=3, mat_index=1, bm=bm, uv=uv,
               tile_m=0.05, cap_tip=False)
    for c in leaves:
        L = (c["tip"] - c["base"]).length
        _sprig_needles(bm, uvl, c, rnd, per, max(0.012, min(0.04, 0.9 * c["spread"] + 0.25 * L)), 0.0006, 2)
    bm.to_mesh(me)
    bm.free()
    job.note("%d needle cards -> %d needles each, %d twig cards -> stalks" % (len(leaves), per, len(twigs)))
    _scale_to_height([obj], job.height_m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.15, view=(0.4, -1.0, 0.35), zf=0.7)]})


@builds("PLT_CINDER_THORN")
def cinder_thorn(job):
    """VB s5 Cinder Thorn: three wild_rooibos_bush scans (a, b, c) at real
    size, 0.3-0.4 m apart, their stems interleaving into one low cluster.
      * stems: charcoal heat-baked wood, fine alligator crackle (S1);
      * needle cards -> whorls of ember-red geometry thorns (8-14 mm, 1.5 mm
        at the base, opal tip cap) at the sprig nodes;
      * twig cards -> thin charred stalks;
      * tiny grey ash pods (6-10 mm) bunched at the outer branch tips.
    The full stems bake onto a decimated copy; the 15k small-plant cap sets
    how many whorls survive (one per few cards, spread evenly)."""
    rnd = job.rnd
    e = job.entry
    nodes = e["scan_node"][ROOIBOS]
    offs = []
    for k in range(len(nodes)):
        a = 2 * math.pi * k / len(nodes) + rnd.uniform(-0.3, 0.3)
        d = 0.0 if k == 0 else rnd.uniform(0.3, 0.4)
        offs.append((d * math.cos(a), d * math.sin(a)))
    hi = rooibos_import(nodes, offs, rnd)
    hi.name = "ScanHigh"
    uv = hi.data.uv_layers.active.name
    i_stem, cards = rooibos_cards(hi)
    st, th, ap = job.part("stems"), job.part("thorns"), job.part("ash_pods")
    maps = F.gltf_images(F.source(ROOIBOS))
    m_stem = rooibos_stem_material("CinderStem", st["tint"], (0.45, 0.7), char=True, uv=uv)
    F.gloss(m_stem, st.get("gloss", "S1"), st.get("coat"))
    m_twig = strip_material("CinderTwig", maps, ROOIBOS_BARK_UV, tint_ramp(st["tint"], 0.55, 1.6), tile=0.6,
                            rough=(0.45, 0.7))
    F.gloss(m_twig, "S1")
    m_thorn = needle_material("CinderThornSpine", th["tint"], rough=(0.2, 0.35), coat=th.get("coat"),
                              tip=((0.80, 0.78, 0.74), 0.86, 0.12))
    pod_maps = job.src(ap["base"] if ap["base"] != "proc" else ap["relief"][0])
    m_pod = F.scan_dyed("CinderAshPod", pod_maps, tint_ramp(ap["tint"], 0.6, 1.35), tile_m=0.05, uv="UVSrc",
                        rough=ap.get("rough", (0.85, 0.95)), contrast=1.2)
    me = hi.data
    me.materials.clear()
    for m in (m_stem, m_twig, m_thorn, m_pod):
        me.materials.append(m)
    # low copy of the stems only (before the thorns go in: they are shared geometry)
    bm = bmesh.new()
    bm.from_mesh(me)
    for f in bm.faces:
        f.material_index = 0
    bm.to_mesh(me)
    bm.free()
    lo = _lo_copy(job, hi, target=4700, name=job.mesh)
    extra = bmesh.new()
    uvx = extra.loops.layers.uv.new(uv)
    leaves = [c for c in cards if c["kind"] == "leaf"]
    twigs = [c for c in cards if c["kind"] == "twig"]
    # twigs: every card, 3-sided stalks (cheap); thorn whorls: an even subset of the needle cards
    for c in twigs:
        L = (c["tip"] - c["base"]).length
        mid = c["base"].lerp(c["tip"], 0.5) + c["plane"] * (0.08 * L * rnd.uniform(-1, 1))
        F.tube("twig", [c["base"], mid, c["tip"]], [0.0014, 0.001, 0.0005], sides=3, mat_index=1, bm=extra, uv=uv,
               tile_m=0.05, cap_tip=False)
    twig_tris = sum(len(f.verts) - 2 for f in extra.faces)
    n_pods = 26
    room = int(job.tri_cap * 0.97) - (4700 + twig_tris + n_pods * 40)
    n_thorns = max(0, room // 3)
    whorl = 6
    n_whorls = max(1, n_thorns // whorl)
    rnd.shuffle(leaves)
    keep = leaves[:n_whorls] if n_whorls < len(leaves) else leaves
    for c in keep:
        ax = (c["tip"] - c["base"])
        L = ax.length
        if L < 1e-4:
            continue
        ax = ax / L
        # the node: a third of the way up the sprig; thorns radiate forward 35-65 deg
        p = c["base"] + ax * (L * rnd.uniform(0.15, 0.45))
        k = rnd.randint(5, 7)
        ph = rnd.uniform(0, 2 * math.pi)
        perp = ax.orthogonal().normalized()
        for i in range(k):
            rad = _rot(perp, ax, ph + 2 * math.pi * i / k + rnd.uniform(-0.2, 0.2))
            ang = math.radians(rnd.uniform(35, 65))
            d = (ax * math.cos(ang) + rad * math.sin(ang)).normalized()
            needle(extra, uvx, p, p + d * rnd.uniform(0.008, 0.014), 0.00075, 2)
    # ash pods at the outermost sprig tips
    ctr = Vector((0.0, 0.0, 0.0))
    tips = sorted(leaves, key=lambda c: -((c["tip"] - ctr).length + 0.5 * c["tip"].z))[:n_pods * 3]
    rnd.shuffle(tips)
    for c in tips[:n_pods]:
        r = rnd.uniform(0.003, 0.005)
        sph = bmesh.ops.create_uvsphere(extra, u_segments=6, v_segments=4, radius=r)
        for v in sph["verts"]:
            v.co = c["tip"] + Vector((v.co.x, v.co.y, v.co.z * 1.25))
        for f in {f for v in sph["verts"] for f in v.link_faces}:
            f.material_index = 3
            f.smooth = True
            for lp in f.loops:
                lp[uvx].uv = (lp.vert.co.x * 3.0, lp.vert.co.z * 3.0)
    ex = P.mesh_object("CinderParts", extra)
    for m in (m_stem, m_twig, m_thorn, m_pod):
        ex.data.materials.append(m)
    ex2 = ex.copy()
    ex2.data = ex.data.copy()
    P.link(ex2)
    hi = P.join([hi, ex], "ScanHigh")
    lo = P.join([lo, ex2], job.mesh)
    lo.data.materials.clear()
    job.note("%d needle cards -> %d thorn whorls; %d twig cards; %d ash pods"
             % (len(leaves), len(keep), len(twigs), n_pods))
    _scale_to_height([hi, lo], job.height_m)
    job.check_tris(lo)
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.003, ray=0.01)
    bpy.data.objects.remove(hi, do_unlink=True)
    return F.Output(lo, [slot], extra={"closeups": [_closeup(lo, 0.08, view=(0.4, -1.0, 0.3), zf=0.75)]})


# ─── Lathe parts with UVs (cysts, fungi, cups) ───────────────────────

def lathe_bm(bm, uvl, profile, segs, origin, axis, mat_index=0, col=None, colv=None, rfun=None,
             flip=False, phase=0.0):
    """Revolve profile [(h, r)] (h along `axis` from `origin`) into bm with
    UVs: u = arc length (m), v = profile length (m). r = 0 rows collapse to
    a pole. rfun(i, theta) -> radius multiplier (lobes, torn rims).
    col / colv: a float-colour layer and the value to write per vertex."""
    ax = Vector(axis).normalized()
    e1 = ax.orthogonal().normalized()
    e2 = ax.cross(e1)
    o = Vector(origin)
    rings, vs = [], [0.0]
    for i in range(1, len(profile)):
        (h0, r0), (h1, r1) = profile[i - 1], profile[i]
        vs.append(vs[-1] + math.hypot(h1 - h0, r1 - r0))
    for i, (h, r) in enumerate(profile):
        ring = []
        n = 1 if r <= 1e-7 else segs
        for s in range(n):
            th = phase + 2 * math.pi * s / segs
            rr = r * (rfun(i, th) if (rfun and n > 1) else 1.0)
            v = o + ax * h + (e1 * math.cos(th) + e2 * math.sin(th)) * rr
            vv = bm.verts.new(v)
            if col is not None:
                vv[col] = colv
            ring.append(vv)
        rings.append(ring)
    faces = []
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        ra = max(profile[i][1], 1e-6)
        rb = max(profile[i + 1][1], 1e-6)
        for s in range(segs):
            q = s + 1
            if len(a) == 1 and len(b) == 1:
                continue
            if len(a) == 1:
                fv = (a[0], b[q % segs], b[s])
                uvs = ((2 * math.pi * rb * (s + 0.5) / segs, vs[i]), (2 * math.pi * rb * q / segs, vs[i + 1]),
                       (2 * math.pi * rb * s / segs, vs[i + 1]))
            elif len(b) == 1:
                fv = (a[s], a[q % segs], b[0])
                uvs = ((2 * math.pi * ra * s / segs, vs[i]), (2 * math.pi * ra * q / segs, vs[i]),
                       (2 * math.pi * ra * (s + 0.5) / segs, vs[i + 1]))
            else:
                fv = (a[s], a[q % segs], b[q % segs], b[s])
                uvs = ((2 * math.pi * ra * s / segs, vs[i]), (2 * math.pi * ra * q / segs, vs[i]),
                       (2 * math.pi * rb * q / segs, vs[i + 1]), (2 * math.pi * rb * s / segs, vs[i + 1]))
            if flip:
                fv, uvs = tuple(reversed(fv)), tuple(reversed(uvs))
            f = bm.faces.new(fv)
            f.material_index = mat_index
            f.smooth = True
            for lp, uvv in zip(f.loops, uvs):
                lp[uvl].uv = uvv
            faces.append(f)
    return rings, faces


def _tag_new(bm, n0, layer, val):
    """Write val into `layer` on every vertex created since len(bm.verts) was n0."""
    bm.verts.ensure_lookup_table()
    for i in range(n0, len(bm.verts)):
        bm.verts[i][layer] = val


def _fungus_material(name, part, relief_maps, stops_by_part, coat, wet_amount):
    """Fungal flesh: tint by QRPart (0 stalk, 0.5 gills / under, 1 cap top)
    and noise mottling; Leather037 relief (UVSrc in metres); satin coat; wet."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    vc = nt.nodes.new("ShaderNodeVertexColor")
    vc.layer_name = "QRPart"
    sel = RM._sep(nt, vc.outputs["Color"]).outputs["Red"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = RM._noise(nt, tc, 1.0 / 0.012, 4.0, 0.55)
    fine = RM._noise(nt, tc, 1.0 / 0.0015, 2.0, 0.5)
    pos = RM._math(nt, 'MINIMUM', RM._math(nt, 'MAXIMUM', RM._madd(nt, n.outputs["Fac"], 0.35, RM._madd(
        nt, sel, 0.8, -0.075)), 0.0), 1.0)
    col = RM._ramp(nt, pos, [(p, F.lin(c_)) for p, c_ in stops_by_part])
    col = RM._scale_col(nt, col, RM._madd(nt, fine.outputs["Fac"], 0.25, 0.88))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(RM._madd(nt, n.outputs["Fac"], 0.2, 0.38), b.inputs["Roughness"])
    if relief_maps:
        key, strength, tile = part["relief"]
        uvn = nt.nodes.new("ShaderNodeUVMap")
        uvn.uv_map = "UVSrc"
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (1.0 / tile, 1.0 / tile, 1.0)
        nt.links.new(uvn.outputs["UV"], mp.inputs["Vector"])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nm.uv_map = "UVSrc"
        nm.inputs["Strength"].default_value = strength * 2.0
        nt.links.new(F._tex(nt, mp.outputs["Vector"], relief_maps["nor_gl"], True, box=False).outputs["Color"],
                     nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    b.inputs["Subsurface Weight"].default_value = 0.0
    b.inputs["IOR"].default_value = 1.4
    if coat:
        RM.glaze(m, coat)
    if wet_amount:
        wet(m, wet_amount, cell_m=0.02)
    return m


@builds("SM_NAT_AMBER_FUNGUS")
def amber_fungus(job):
    """WetBasins amber fungal bloom: 18-26 small fruiting bodies (caps
    1-5 cm; buttons on stalks and open cups), in 3-4 tufts erupting from
    a wet black silt patch 0.4 m across; a few tall Mycena-like stalks
    carry the tuft to 15 cm. Amber is pigment, not glow."""
    rnd = job.rnd
    fr, sl = job.part("fruit"), job.part("silt")
    relief = job.src(fr["relief"][0])
    t = fr["tint"]
    stops = [(0.0, tuple(c * 1.05 for c in (0.70, 0.58, 0.38))),       # stalk: pale buff
             (0.35, (0.62, 0.46, 0.22)),
             (0.5, tuple(c * 0.75 for c in t[0][1])),                     # gills / under: dark amber
             (0.75, t[0][1]), (1.0, t[-1][1])]                            # cap: amber
    m_fruit = _fungus_material("AmberFruit", fr, relief, stops, fr.get("coat"),
                               dict(fr.get("features", [])).get("wet", {}).get("amount", 0.0))
    m_silt = F.scan_dyed("AmberSilt", job.src(sl["base"]), tint_ramp(sl["tint"], 0.55, 1.5), tile_m=0.6,
                         uv="UVSrc", rough=(0.4, 0.75), contrast=1.2)
    wet(m_silt, dict(sl.get("features", [])).get("wet", {}).get("amount", 0.9), cell_m=0.08)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    col = bm.verts.layers.float_color.new("QRPart")
    STALK, UNDER, TOP = (0.0, 0, 0, 1), (0.5, 0, 0, 1), (1.0, 0, 0, 1)
    soil_h = 0.018
    tufts = [(Vector((math.cos(a), math.sin(a), 0.0)) * rnd.uniform(0.0, 0.11))
             for a in (rnd.uniform(0, 6.3) for _ in range(rnd.randint(3, 4)))]
    n = rnd.randint(18, 24)
    for k in range(n):
        c0 = tufts[k % len(tufts)]
        foot = c0 + Vector((rnd.gauss(0, 0.025), rnd.gauss(0, 0.025), soil_h * 0.6))
        tall = k < 3
        cup = (not tall) and rnd.random() < 0.38
        cap_r = rnd.uniform(0.006, 0.025) * (1.15 if tall else 1.0)
        lean = Vector((rnd.gauss(0, 0.18), rnd.gauss(0, 0.18), 1.0)).normalized()
        if cup:
            # Peziza-like cup: thin wall, flared rim, sitting on the silt
            R = cap_r
            prof = [(0.0, 0.0), (0.004, R * 0.35), (0.010, R * 0.7), (0.016, R * 0.95), (0.019, R * 1.02)]
            inner = [(0.0185, R * 0.96), (0.015, R * 0.86), (0.009, R * 0.6), (0.0045, R * 0.28), (0.003, 0.0)]
            ph = rnd.uniform(0, 6.3)
            wob = (lambda i, th, ph=ph: 1.0 + 0.08 * math.sin(3 * th + ph) + 0.04 * math.sin(7 * th + 2 * ph))
            lathe_bm(bm, uvl, [(h * R / 0.02 * 1.4, r) for h, r in prof], 10, foot, lean, col=col, colv=TOP, rfun=wob)
            lathe_bm(bm, uvl, [(h * R / 0.02 * 1.4, r) for h, r in inner], 10, foot, lean, col=col, colv=UNDER,
                     rfun=wob)
            continue
        stalk_h = rnd.uniform(0.09, 0.12) if tall else rnd.uniform(0.008, 0.045)
        sr = max(0.0018, cap_r * rnd.uniform(0.16, 0.24))
        bend = Vector((rnd.gauss(0, 0.015), rnd.gauss(0, 0.015), 0.0))
        pts = [foot + lean * (stalk_h * s) + bend * (s * s) for s in (0.0, 0.33, 0.66, 1.0)]
        n0 = len(bm.verts)
        F.tube("stalk", pts, [sr * 1.25, sr, sr * 0.95, sr * 0.9], sides=6, mat_index=0, bm=bm, tile_m=1.0,
               cap_tip=False)
        _tag_new(bm, n0, col, STALK)
        top = pts[-1]
        ax = (pts[-1] - pts[-2]).normalized()
        R = cap_r
        dome = [(-R * 0.25, sr * 0.9), (-R * 0.18, R * 0.75), (-R * 0.05, R * 1.0), (R * 0.15, R * 0.92),
                (R * 0.35, R * 0.62), (R * 0.45, 0.0)]
        under = [(-R * 0.05, R * 0.99), (-R * 0.14, R * 0.6), (-R * 0.24, sr * 1.05)]
        lathe_bm(bm, uvl, dome, 10, top, ax, col=col, colv=TOP)
        lathe_bm(bm, uvl, under, 10, top, ax, col=col, colv=UNDER, flip=True)
    n0 = len(bm.verts)
    _soil_disc(bm, uvl, 0.2, soil_h, rnd, 1, rings=5, segs=20)
    _tag_new(bm, n0, col, STALK)
    obj = P.mesh_object(job.mesh, bm)
    obj.data.materials.append(m_fruit)
    obj.data.materials.append(m_silt)
    _scale_to_height([obj], job.height_m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.18, view=(0.35, -1.0, 0.5), zf=0.35)]})


# ─── Shared: borrowed-material relief, bands, the items module ───────

def add_relief(m, maps, tile_m, strength, uv="UVSrc"):
    """Chain a scan's normal map (UV `uv`, tiles of tile_m) under the
    material's existing bump chain, or straight into the BSDF."""
    nt = m.node_tree
    b = RM._principled(m)
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = uv
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0 / tile_m, 1.0 / tile_m, 1.0)
    nt.links.new(uvn.outputs["UV"], mp.inputs["Vector"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = uv
    nm.inputs["Strength"].default_value = strength
    nt.links.new(F._tex(nt, mp.outputs["Vector"], maps["nor_gl"], True, box=False).outputs["Color"],
                 nm.inputs["Color"])
    sock = b.inputs["Normal"]
    for _ in range(12):
        if not sock.is_linked:
            break
        n = sock.links[0].from_node
        if "Normal" not in n.inputs:
            return m
        sock = n.inputs["Normal"]
    if not sock.is_linked:
        nt.links.new(nm.outputs["Normal"], sock)
    return m


def _items():
    """The items builder (its Lattice Bulb / Mawcap / Nullmint geometry and
    materials): imported lazily, its material cache cleared so every job
    gets fresh materials in the freshly reset scene."""
    import qr_build_photoreal_items as IT
    IT._M.clear()
    return IT


def _uv_bands(m, period_v, rgb, amount=0.6, width=(0.82, 0.95), rough=None, seed=0.0, uv="UVSrc"):
    """Rings across a swept stalk (UV v = length in tiles): darker, glossier
    silica bands every period_v, their spacing wobbled by noise."""
    nt = m.node_tree
    b = RM._principled(m)
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = uv
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uvn.outputs["UV"], sep.inputs["Vector"])
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = RM._noise(nt, tc, 8.0 + seed, 2.0, 0.5)
    ph = RM._madd(nt, sep.outputs["Y"], 2 * math.pi / period_v, RM._math(nt, 'MULTIPLY', n.outputs["Fac"], 3.0))
    band = RM._math(nt, 'MULTIPLY', RM._mr(nt, RM._math(nt, 'SINE', ph), width[0], width[1], smooth=True), amount)
    nt.links.new(RM._mix_rgb(nt, band, RM._color_socket(nt, b), F.lin(rgb)), b.inputs["Base Color"])
    if rough is not None:
        nt.links.new(RM._mix_f(nt, band, RM._rough_socket(nt, b), rough), b.inputs["Roughness"])
    RM._chain_normal(nt, b, band, 0.2, distance=0.0003)
    return m


def _octa(bm, centre, size, rnd, mat_index):
    """An alum octahedron (8 tris), randomly oriented."""
    q = Euler((rnd.uniform(0, 6.3), rnd.uniform(0, 6.3), rnd.uniform(0, 6.3))).to_matrix()
    ax = [q @ Vector(v) * size for v in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1))]
    vs = [bm.verts.new(Vector(centre) + a) for a in ax]
    xp, xn, yp, yn, zp, zn = vs
    out = []
    for f in ((xp, yp, zp), (yp, xn, zp), (xn, yn, zp), (yn, xp, zp),
              (yp, xp, zn), (xn, yp, zn), (yn, xn, zn), (xp, yn, zn)):
        fc = bm.faces.new(f)
        fc.material_index = mat_index
        fc.smooth = False
        out.append(fc)
    return out


def _tear(L, R):
    """Tear-drop profile [(h, r)]: pointed at h = 0 (the stalk end), round far end."""
    return [(h * L, r * R) for h, r in ((0.0, 0.0), (0.03, 0.1), (0.12, 0.33), (0.27, 0.66), (0.44, 0.9),
                                         (0.61, 1.0), (0.77, 0.94), (0.89, 0.72), (0.97, 0.38), (1.0, 0.0))]


# ─── SM_NAT_SILKCYST_VINE ────────────────────────────────────────────

BRANCH_STRIP = ((0.635, 0.69), (0.05, 0.95))     # dry_branches_medium_01 atlas: a clean vertical bark strip


@builds("SM_NAT_SILKCYST_VINE")
def silkcyst_vine(job):
    """CanyonWebs Silk Cyst Vine: a 1.5 x 1.0 m tangle of dark 5-12 mm
    stems -- creeping runners on the ground plus self-supporting woody
    arches (no hidden support: it can sit on any ground) -- carrying
    12-20 smooth wet tear-drop cysts (4-10 cm), hanging under the arches
    or lying on the ground; 2-3 split cysts spill pearl filaments."""
    rnd = job.rnd
    st, cy, fi = job.part("stems"), job.part("cyst"), job.part("filament")
    bmaps = F.gltf_images(F.source(st["base"]))
    m_stem = strip_material("SilkStem", bmaps, BRANCH_STRIP, st["tint"], tile=1.0, rough=(0.38, 0.62), contrast=1.25)
    F.gloss(m_stem, st.get("gloss", "S1"))
    relief = job.src(cy["relief"][0])
    t = cy["tint"]
    pearl = fi["tint"]
    stops = [(0.0, pearl), (0.25, tuple(c * 0.9 for c in pearl)),          # filaments: pearl satin
             (0.35, (0.60, 0.58, 0.44)), (0.65, (0.50, 0.50, 0.33)),         # inner wall: pale olive-cream
             (0.75, tuple(c * 0.72 for c in t)), (1.0, tuple(min(1.0, c * 1.12) for c in t))]   # skin: wet olive
    m_cyst = _fungus_material("SilkCyst", cy, relief, stops, (0.6, 0.12),
                              dict(cy.get("features", [])).get("wet", {}).get("amount", 0.5))
    STEM, CYST = 0, 1
    FIL, INNER, SKIN = (0.0, 0, 0, 1), (0.5, 0, 0, 1), (1.0, 0, 0, 1)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    col = bm.verts.layers.float_color.new("QRPart")
    RX, RY = 0.72, 0.48
    hosts = []          # (point, radius, height-above-ground) cysts can hang from

    def hump(x, y):     # the ground under the tangle: a 3 cm rise of trapped litter
        q = (x / RX) ** 2 + (y / RY) ** 2
        return 0.03 * max(0.0, 1.0 - q) ** 1.5

    # creeping runners: random walks on the ground, looping a little off it
    for k in range(rnd.randint(8, 9)):
        a, rr = rnd.uniform(0, 2 * math.pi), rnd.uniform(0.0, 0.5)
        x, y = math.cos(a) * rr * RX, math.sin(a) * rr * RY
        hd, ph = rnd.uniform(0, 2 * math.pi), rnd.uniform(0, 6.3)
        r0 = rnd.uniform(0.0035, 0.0055)
        n = rnd.randint(14, 19)
        pts = []
        for i in range(n):
            if (x / 0.78) ** 2 + (y / 0.52) ** 2 > 1.0:
                hd = math.atan2(-y, -x) + rnd.uniform(-0.6, 0.6)
            r = r0 * (1.0 - 0.55 * i / (n - 1))
            lift = 0.014 * max(0.0, math.sin(0.8 * i + ph)) ** 2
            pts.append(Vector((x, y, hump(x, y) + r + lift)))
            hd += rnd.gauss(0, 0.35)
            x += math.cos(hd) * 0.055
            y += math.sin(hd) * 0.055
        radii = [r0 * (1.0 - 0.55 * i / (n - 1)) for i in range(n)]
        F.tube("runner", pts, radii, sides=5, mat_index=STEM, bm=bm, tile_m=0.12, u_wrap=1)
        for i in range(2, n - 2):
            hosts.append((pts[i], radii[i]))
    # self-supporting arches (bramble-like canes) rising to ~30 cm
    for k in range(rnd.randint(5, 6)):
        a = rnd.uniform(0, 2 * math.pi)
        s0 = Vector((math.cos(a) * rnd.uniform(0, 0.15), math.sin(a) * rnd.uniform(0, 0.12), 0.0))
        hd = a + rnd.uniform(-0.7, 0.7)
        D = rnd.uniform(0.4, 0.7)
        e = s0 + Vector((math.cos(hd) * D, math.sin(hd) * D * 0.75, 0.0))
        side = Vector((-math.sin(hd), math.cos(hd), 0.0))
        A = rnd.uniform(0.2, 0.31)
        r0 = rnd.uniform(0.005, 0.0065)
        n = 14
        pts, radii = [], []
        for i in range(n):
            s = i / (n - 1)
            p = s0.lerp(e, s) + side * (0.05 * math.sin(2 * math.pi * s + a))
            r = r0 * (1.0 - 0.45 * s)
            p.z = A * math.sin(math.pi * s) ** 0.85 + r + hump(p.x, p.y)
            pts.append(p)
            radii.append(r)
        F.tube("arch", pts, radii, sides=5, mat_index=STEM, bm=bm, tile_m=0.12, u_wrap=1)
        for i in range(2, n - 2):
            hosts.append((pts[i], radii[i]))
        # a thin tendril twining off the arch
        j = rnd.randint(3, n - 5)
        p0 = pts[j]
        dd = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), 0.0)).normalized()
        tp = [p0 + dd * (0.03 * i) + Vector((0, 0, -0.012 * i * i)) + side * (0.008 * math.sin(i * 1.7))
              for i in range(6)]
        for q in tp:
            q.z = max(q.z, hump(q.x, q.y) + 0.0015)
        F.tube("tendril", tp, [0.0022 * (1 - 0.6 * i / 5) for i in range(6)], sides=4, mat_index=STEM, bm=bm,
               tile_m=0.12, u_wrap=1)
    _tag_new(bm, 0, col, FIL)
    # cysts: hanging under the arches, or lying on the ground by the runners
    rnd.shuffle(hosts)
    n_cyst = rnd.randint(14, 17)
    n_split = rnd.randint(2, 3)
    used = []
    for p, r in hosts:
        if len(used) >= n_cyst:
            break
        if any((p - q).length < 0.07 for q in used):
            continue
        used.append(p)
        split = len(used) <= n_split
        L = rnd.uniform(0.045, 0.1)
        R = L * rnd.uniform(0.28, 0.34)
        if p.z > L + 0.04:                       # hangs from an arch
            ax = Vector((rnd.gauss(0, 0.2), rnd.gauss(0, 0.2), -1.0)).normalized()
            org = p + ax * (r + 0.004)
            up = Vector((ax.y, -ax.x, 0.0)).normalized() if abs(ax.z) < 0.99 else Vector((1, 0, 0))
        else:                                    # lies on the ground beside a runner
            hd = rnd.uniform(0, 2 * math.pi)
            ax = Vector((math.cos(hd), math.sin(hd), rnd.uniform(-0.05, 0.08))).normalized()
            org = Vector((p.x, p.y, hump(p.x, p.y) + R * 0.92)) + ax * 0.004
            up = Vector((0, 0, 1))
        # petiole from the stem to the cyst's pointed end
        F.tube("petiole", [p, p.lerp(org, 0.5) + Vector((0, 0, 0.002)), org], [r * 0.55, r * 0.45, R * 0.12],
               sides=4, mat_index=STEM, bm=bm, tile_m=0.12, u_wrap=1)
        n0 = len(bm.verts)
        wob_ph = rnd.uniform(0, 6.3)
        rings, faces = lathe_bm(bm, uvl, _tear(L, R), 10, org, ax, mat_index=CYST, col=col, colv=SKIN,
                                rfun=lambda i, th, ph=wob_ph: 1.0 + 0.04 * math.sin(3 * th + ph))
        if not split:
            continue
        # a split cyst: a torn slit along the top, the inner wall showing,
        # pearl filaments unspooling out of it and down to the ground
        upp = (up - ax * up.dot(ax)).normalized()

        def in_slit(c, org=org, ax=ax, upp=upp, L=L):
            h = (c - org).dot(ax) / L
            v = (c - org) - ax * ((c - org).dot(ax))
            return 0.28 < h < 0.86 and v.length > 1e-6 and v.normalized().dot(upp) > math.cos(0.6)

        cut = [f for f in faces if in_slit(f.calc_center_median())]
        inner_rings, inner = lathe_bm(bm, uvl, [(h, r_ * 0.9) for h, r_ in _tear(L, R)], 10, org, ax, mat_index=CYST,
                                      col=col, colv=INNER, flip=True,
                                      rfun=lambda i, th, ph=wob_ph: 1.0 + 0.04 * math.sin(3 * th + ph))
        cut += [f for f in inner if in_slit(f.calc_center_median())]
        bmesh.ops.delete(bm, geom=cut, context='FACES')
        mouth = org + ax * (0.58 * L) + upp * (R * 0.6)
        n0 = len(bm.verts)
        for j in range(rnd.randint(6, 9)):
            hd = rnd.uniform(0, 2 * math.pi)
            d = rnd.uniform(0.05, 0.2)
            end = Vector((mouth.x + math.cos(hd) * d, mouth.y + math.sin(hd) * d, 0.0))
            end.z = hump(end.x, end.y) + 0.001
            fp = []
            for i in range(8):
                s = i / 7
                q = mouth.lerp(end, s) + Vector((0, 0, 0.03 * math.sin(math.pi * s) * (1 - s)))
                q += Vector((rnd.gauss(0, 0.003), rnd.gauss(0, 0.003), 0.0)) * (0 < i < 7)
                q.z = max(q.z, hump(q.x, q.y) + 0.0009)
                fp.append(q)
            F.tube("filament", fp, [0.0009 - 0.0004 * i / 7 for i in range(8)], sides=3, mat_index=CYST, bm=bm,
                   tile_m=0.05, u_wrap=1)
        _tag_new(bm, n0, col, FIL)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    obj = P.mesh_object(job.mesh, bm)
    obj.data.materials.append(m_stem)
    obj.data.materials.append(m_cyst)
    _scale_to_height([obj], job.height_m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.16, view=(0.3, -1.0, 0.5), zf=0.3)]})


# ─── PLT_LATTICE_BULB ────────────────────────────────────────────────

@builds("PLT_LATTICE_BULB")
def lattice_bulb(job):
    """A loose Lattice Bulb patch: hollow faceted bulbs (the very
    SM_FOD_LATTICE_TUBER geometry + materials) hanging like lanterns at
    every height on wiry grey-green stalks from a half-buried knobbly
    crown; 2 old bulbs split open (dark ribs inside); papery husk litter
    and a dusty rock-ground collar. The bulb count is set by the 15k
    small-plant cap (each item bulb is ~800 tris)."""
    IT = _items()
    rnd = job.rnd
    sp, cr, hk, so = job.part("stalk"), job.part("crown"), job.part("husk_litter"), job.part("soil_collar")
    gmaps = F.gltf_images(F.source(sp["relief"][0]))
    m_stalk = strip_material("LatticeStalk", gmaps, GRASS_BLADE_UV, sp["tint"], tile=1.0, rough=(0.45, 0.7),
                             contrast=1.2)
    m_crown = IT.mat("lattice_root")
    add_relief(m_crown, F.gltf_images(F.source(cr["relief"][0])), 0.25, cr["relief"][1])
    m_husk = IT._proc("LatticeHusk", [(0.3, tuple(c * 0.78 for c in hk["tint"])), (0.7, hk["tint"])], scale=12.0,
                      rough=0.72, bump=0.2)
    m_soil = F.scan_dyed("LatticeSoil", job.src(so["base"]), tint_ramp(so["tint"], 0.55, 1.5), tile_m=0.5,
                         uv="UVSrc", rough=_ROUGH["S0"], contrast=1.2)
    cd = dict(so.get("features", [])).get("cavity_dust", {})
    cavity_dust(m_soil, cd.get("rgb", (0.62, 0.62, 0.6)), cd.get("amount", 0.5))
    STALK, CROWN, HUSK, SOIL = 0, 1, 2, 3
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    # crown: a knobbly half-buried tuber 25 cm across
    from mathutils import noise as _nz
    ico = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.12, calc_uvs=True)
    for v in ico["verts"]:
        v.co.z *= 0.42
        v.co *= 1.0 + 0.2 * _nz.noise(v.co * 16.0) + 0.08 * _nz.noise(v.co * 40.0)
        v.co.z = max(v.co.z + 0.008, 0.0)
    for f in {f for v in ico["verts"] for f in v.link_faces}:
        f.material_index = CROWN
        f.smooth = True
    # bulbs: count from the tri cap
    n_bulbs = max(8, min(18, int((job.tri_cap * 0.96 - 3000) / 840)))
    job.note("%d bulbs (tri cap %d)" % (n_bulbs, job.tri_cap))
    n_main = rnd.randint(4, 5)
    mains = []
    for k in range(n_main):
        az = 2 * math.pi * k / n_main + rnd.uniform(-0.4, 0.4)
        out = Vector((math.cos(az), math.sin(az), 0.0))
        L = rnd.uniform(0.4, 0.62)
        lean = math.radians(rnd.uniform(10, 26))
        base = out * 0.035 + Vector((0, 0, 0.035))
        pts = []
        for i in range(7):
            s = i / 6
            p = base + Vector((0, 0, L * s)) + out * (L * math.sin(lean) * s ** 1.3)
            p += Vector((rnd.gauss(0, 0.006), rnd.gauss(0, 0.006), 0.0)) * (i > 0)
            pts.append(p)
        F.tube("stalk", pts, [0.0045 * (1 - 0.55 * i / 6) for i in range(7)], sides=5, mat_index=STALK, bm=bm,
               tile_m=0.25, u_wrap=1)
        mains.append((pts, out))
    sizes = sorted([rnd.uniform(0.034, 0.045) for _ in range(n_bulbs - 3)] +
                   [rnd.uniform(0.028, 0.032), rnd.uniform(0.055, 0.066), rnd.uniform(0.05, 0.06)])
    rnd.shuffle(sizes)
    objs, split_left = [], 2
    for k, size in enumerate(sizes):
        pts, out = mains[k % n_main]
        # pedicel from a node on the main stalk (or straight from the crown), arching out and down
        lvl = (k // n_main) / max(1, (n_bulbs - 1) // n_main)
        if k >= n_main * 3:
            a0 = rnd.uniform(0, 2 * math.pi)
            p0 = Vector((math.cos(a0) * 0.05, math.sin(a0) * 0.05, 0.04))
            o2 = Vector((math.cos(a0), math.sin(a0), 0.0))
            rise = rnd.uniform(0.1, 0.2)
        else:
            u = 0.35 + 0.65 * (1.0 - lvl) if k < n_main else 0.3 + 0.55 * rnd.random()
            i = min(5, int(u * 6))
            p0 = pts[i].lerp(pts[i + 1], u * 6 - i)
            o2 = (out + Vector((rnd.gauss(0, 0.6), rnd.gauss(0, 0.6), 0.0))).normalized()
            rise = rnd.uniform(0.02, 0.06)
        reach = rnd.uniform(0.04, 0.1) + size
        tip = p0 + o2 * reach + Vector((0, 0, rise))
        mid = p0.lerp(tip, 0.5) + Vector((0, 0, 0.03 + rise * 0.3))
        F.tube("pedicel", [p0, mid, tip], [0.0026, 0.0021, 0.0017], sides=4, mat_index=STALK, bm=bm, tile_m=0.25,
               u_wrap=1)
        hang = Vector((rnd.uniform(-0.25, 0.25), rnd.uniform(-0.25, 0.25), 0.0))
        loc = tip - Vector((0, 0, size * 1.18))
        if loc.z - size * 1.22 < 0.03:
            loc.z = size * 1.22 + 0.03
        split = split_left > 0 and size > 0.036 and size < 0.05 and rnd.random() < 0.5
        bulb = IT._lattice_bulb((0.0, 0.0, 0.0), size, 300 + k * 7, tilt=(hang.x, hang.y, rnd.uniform(0, 6.3)),
                                stem=False)
        o = bulb[0]
        if split:
            split_left -= 1
            # an old bulb split open: solidify the shell (inner skin -> dark rib
            # slot), then cut a jagged opening through its side
            sd = o.modifiers.new("shell", 'SOLIDIFY')
            sd.thickness = size * 0.06
            sd.offset = -1.0
            sd.material_offset = 1
            sd.use_rim = True
            P.apply_all(o)
            bmo = bmesh.new()
            bmo.from_mesh(o.data)
            nrm = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.uniform(0.2, 0.8))).normalized()
            g = bmo.verts[:] + bmo.edges[:] + bmo.faces[:]
            bmesh.ops.bisect_plane(bmo, geom=g, plane_co=nrm * size * 0.35, plane_no=nrm, clear_outer=True)
            for v in bmo.verts:
                d = v.co.dot(nrm) - size * 0.35
                if abs(d) < size * 0.02:
                    v.co -= nrm * (size * 0.12 * abs(_nz.noise(v.co * 90.0)))
            bmo.to_mesh(o.data)
            bmo.free()
        o.data.transform(Matrix.Translation(loc))
        objs.append(o)
    # husk litter: curved papery shell fragments lying on the soil
    for k in range(rnd.randint(10, 13)):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(0.12, 0.38)
        c = Vector((math.cos(a) * d, math.sin(a) * d * 0.85, 0.0))
        R = rnd.uniform(0.035, 0.05)
        ang = rnd.uniform(0.35, 0.7)
        rot = Euler((rnd.uniform(-0.25, 0.25), rnd.uniform(-0.25, 0.25), rnd.uniform(0, 6.3))).to_matrix()
        ring = []
        sides = rnd.randint(5, 6)
        cen = None
        for layer in (0, 1):
            rr = R - 0.0012 * layer
            ctr = bm.verts.new(c + rot @ Vector((0, 0, rr - R + 0.004)))
            rv = []
            for s in range(sides):
                th = 2 * math.pi * s / sides + rnd.uniform(-0.25, 0.25)
                aa = ang * rnd.uniform(0.6, 1.0)
                lp = Vector((math.sin(aa) * math.cos(th), math.sin(aa) * math.sin(th), math.cos(aa))) * rr
                rv.append(bm.verts.new(c + rot @ (lp - Vector((0, 0, R - 0.004)))))
            ring.append(rv)
            if layer == 0:
                cen = ctr
            else:
                cen_b = ctr
        top, bot = ring
        fs = [bm.faces.new((cen, top[s], top[(s + 1) % sides])) for s in range(sides)]
        fs += [bm.faces.new((cen_b, bot[(s + 1) % sides], bot[s])) for s in range(sides)]
        fs += [bm.faces.new((top[s], bot[s], bot[(s + 1) % sides], top[(s + 1) % sides])) for s in range(sides)]
        for f in fs:
            f.material_index = HUSK
            f.smooth = True
            for lp in f.loops:
                lp[uvl].uv = (lp.vert.co.x * 4, lp.vert.co.y * 4)
    _soil_disc(bm, uvl, 0.32, 0.03, rnd, SOIL, rings=6, segs=24)
    base = P.mesh_object("LatticeBase", bm)
    for m in (m_stalk, m_crown, m_husk, m_soil):
        base.data.materials.append(m)
    obj = P.join([base] + objs, job.mesh)
    for p in obj.data.polygons:
        p.use_smooth = True
    _scale_to_height([obj], job.height_m)
    job.check_tris(obj)
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [_closeup(obj, 0.16, view=(0.35, -1.0, 0.4), zf=0.55)]})
