"""
Quiet Rift: Enigma -- photoreal melee, bows, shields and hand tools
(Blender 5.x headless).

Replaces the box-and-stick placeholders with real-size meshes that follow
the qr_pbr_pipeline contract (+X toward the business end, +Z up, origin
+ SOCKET_Grip where the hand closes; bows / crossbow add SOCKET_Muzzle at
the arrow rest / bolt tip; shields face +X).

Sources:
  Poly Haven CC0 photoscan (native UVs + maps):
    WPN_MACHETE          "machete" (salvaged Earth steel)
  Modelled here; planet-native finishes from qr_rift_materials
  (PLANET_MATERIALS_SCIENCE.md: Glassbark / Velvetspine wood, basalt,
  Blackglass, marcasite, elbaite, bloom iron, native copper, opal bone,
  tawed leather, sinew, fibre cord, pitch) and ambientCG CC0 scans for
  salvaged Earth metal, brass, polymer and rubber:
    WPN_<METAL>_SWORD/_AXE/_SPEAR for the seven crude-arsenal tiers
    WPN_DAGGER, WPN_BONE_KNIFE, WPN_STONE_AXE, WPN_STONE_SPEAR,
    WPN_WOOD_CLUB, WPN_KNUCKLE_DUSTER, WPN_SHORTBOW, WPN_RECURVE_BOW,
    WPN_CROSSBOW, WPN_SLING, WPN_WOOD_SHIELD, WPN_SCRAP_SHIELD,
    WPN_RIOT_SHIELD, WPN_PLASMA_SHIELD, WPN_HATCHET, WPN_PICKAXE,
    EQP_HATCHET_T1/T2/T3, EQP_PICKAXE_T1/T2/T3
  Materials follow the DT_Recipes inputs (Glassbark Log hafts, Fiber
  Bundle wraps, Velvetspine tool handles, Sinew lashings, Stone Block =
  basalt, Bone = opal-A bone, Leather Roll = alum-tawed leather).

Edge convention: blades lie in the XZ plane with the cutting edge toward
-Z (axes, single-edged knives) so a hafted tool held pitched-up shows its
edge forward.

Run headless (regenerate_all_fbx.bat runs it after the old generators):
    blender --background --python qr_build_photoreal_melee.py
    blender --background --python qr_build_photoreal_melee.py -- WPN_DAGGER
Env: QR_PREVIEW_DIR=<dir> writes review renders; QR_PREVIEW_ONLY=1 skips
bake + export (look-dev).
"""

import bpy
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qr_pbr_pipeline as P  # noqa: E402
import qr_build_photoreal_guns as G  # noqa: E402
import qr_rift_materials as RM  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402

WPN = "weapons_assets"
TOOLS = "items_handheld"
SRC = "qr_build_photoreal_melee.py"
PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")
G.PREVIEW_DIR = PREVIEW_DIR


# ─── Materials (planet-native + ambientCG scans) ────────────────────

_M = {}


def _native(kind):
    """Planet-native finishes (qr_rift_materials, PLANET_MATERIALS_SCIENCE.md):
    the four Rift timbers, knapped / ground stone, the glass family, ores
    and the hide / sinew / fibre goods. None for every other kind."""
    if kind == "glassbark":          # hafts, shafts, stocks: grain along X
        return RM.native_wood("glassbark")
    if kind == "glassbark_z":        # bow staves, shield planks: grain along Z
        return RM.native_wood("glassbark", "Z", axis='Z', pith=(0.09, 0.05))
    if kind == "glassbark_y":        # shield handles / cleats across Y
        return RM.native_wood("glassbark", "Y", axis='Y', pith=(0.08, 0.06))
    if kind == "glassbark_bark":     # bark left on (the club head)
        return RM.native_bark("glassbark", axis='X')
    if kind == "velvetspine":        # the tool-handle wood, oiled
        return RM.native_wood("velvetspine", pith=(0.1, 0.05))
    if kind == "velvetspine_varnish":   # T3 "polish": sap-silica varnish, S2
        return RM.native_wood("velvetspine", "Polished", pith=(0.1, 0.05), varnish=True)
    if kind == "basalt":             # knapped / pecked Stone Block
        return RM.basalt("Tool", vesicles=0.02)
    if kind == "basalt_ground":      # ground and polished celt
        return RM.basalt("Celt", polish=0.85, vesicles=0.01)
    if kind == "basalt_pebble":      # stream-rounded sling stone
        return RM.basalt("Pebble", polish=0.35, vesicles=0.01, weather=0.25)
    if kind == "razorstone":
        return RM.chert()
    if kind == "flint":
        return RM.flint()
    if kind == "marcasite":          # Sparkstone
        return RM.marcasite()
    if kind == "elbaite":            # Frostspark, c-axis along X
        return RM.elbaite()
    if kind == "elbaite_z":          # c-axis down Z (axe bits, edge segments)
        return RM.elbaite("FrostsparkZ", axis='Z')
    if kind == "tachylite":          # Darkglass
        return RM.tachylite()
    if kind == "blackglass":         # sawn + lapped plate
        return RM.blackglass()
    if kind == "blackglass_mirror":  # Remnant-lathe lap: near mirror
        return RM.blackglass("Mirror")
    if kind == "bloom_iron":         # Magnet Ingot, forged
        return RM.bloom_iron()
    if kind == "sunwire":            # worked native copper, light patina
        return RM.native_copper("Worked", tarnish=0.4, verdigris=0.04)
    if kind == "sunwire_wire":       # drawn wire wrap, more tarnish
        return RM.native_copper("Wire", tarnish=0.55, verdigris=0.08)
    if kind == "opal_bone":
        return RM.opal_bone()
    if kind == "tawed":
        return RM.tawed_leather()
    if kind == "sinew":
        return RM.sinew()
    if kind == "sinew_z":
        return RM.sinew("String", axis='Z')
    if kind == "cord":               # Fiber Bundle / Binding Rope
        return RM.fibre_cord()
    if kind == "pitch":              # hafting glue
        return RM.tar()
    return None


def mat(kind):
    """Kinds: the planet-native ones in _native(); the legacy scan kinds
    below stay for salvaged Earth goods and for other builders that
    import this module (the creature builder uses frost / obsidian /
    amber / bone)."""
    if kind in _M:
        return _M[kind]
    m = _native(kind)
    if m is not None:
        _M[kind] = m
        return m
    A = P.ambientcg
    S = P.scan_material
    bright = ((0.78, 0.78, 0.8), 0.55)
    if kind == "steel":        # polished-then-used blade steel
        m = S("BladeSteel", A("Metal038"), scale=6.0, tint=(0.8, 0.8, 0.82), rough_add=-0.05,
              edge_wear=bright, wear_dist=0.0015)
    elif kind == "iron":       # hand-forged iron, ferric antler alloy
        m = S("ForgedIron", A("Metal054A"), scale=5.0, rough_add=0.05,
              edge_wear=((0.62, 0.6, 0.58), 0.5), wear_dist=0.0015)
    elif kind == "dark_iron":
        m = S("DarkIron", A("Metal046B"), scale=7.0, rough_add=0.08,
              edge_wear=((0.45, 0.45, 0.45), 0.3), wear_dist=0.001)
    elif kind == "brass":
        m = S("Brass", A("Metal048A"), scale=8.0, hue_sat_val=(0.5, 0.75, 0.95), tint=(0.85, 0.72, 0.5),
              rough_add=0.14,
              edge_wear=((0.9, 0.78, 0.55), 0.35), wear_dist=0.0015)
    elif kind == "copper":     # sunwire: drawn conductive copper-gold
        m = S("Sunwire", A("Metal047A"), scale=7.0, tint=(1.0, 0.82, 0.62),
              edge_wear=((0.95, 0.7, 0.5), 0.4), wear_dist=0.0015)
    elif kind == "magnet":     # magnet alloy: blue-black, satin
        m = S("MagnetAlloy", A("Metal038"), scale=6.0, tint=(0.42, 0.47, 0.62), rough_add=-0.05,
              edge_wear=((0.6, 0.65, 0.75), 0.45), wear_dist=0.0015)
    elif kind == "alloy":      # Remnant alloy: pale titanium
        m = S("RemnantAlloy", A("Metal050B"), scale=6.0, tint=(0.6, 0.62, 0.68), rough_add=0.08,
              edge_wear=((0.92, 0.93, 0.96), 0.3), wear_dist=0.0015)
    elif kind == "obsidian":   # legacy scan glass (creature builder); gear uses "blackglass"
        m = S("Blackglass", A("Rock035"), scale=9.0, tint=(0.09, 0.09, 0.1), rough=0.07, metal=0.0,
              normal_strength=0.35)
    elif kind == "frost":      # legacy scan ice (creature builder); gear uses "elbaite"
        m = S("Frostspark", A("Ice002"), scale=5.0, hue_sat_val=(0.5, 0.25, 1.25),
              tint=(0.72, 0.9, 1.05), rough=0.1, metal=0.0, normal_strength=0.4)
    elif kind == "amber":      # legacy scan (creature builder); Sparkstone gear is "marcasite"
        m = S("Sparkstone", A("Rock030"), scale=7.0, hue_sat_val=(0.5, 0.4, 2.2), tint=(1.0, 0.56, 0.16),
              rough=0.12, metal=0.0,
              normal_strength=0.35)
    elif kind == "bone":       # legacy scan ivory (creature builder); gear uses "opal_bone"
        m = S("Bone", A("Ivory001A"), scale=6.0, tint=(0.92, 0.88, 0.78), metal=0.0)
    elif kind == "ash":        # light ash / hickory hafts and shafts
        m = S("Ash", A("Wood049"), scale=3.0, rough_add=0.05)
    elif kind == "walnut":
        m = S("Walnut", A("Wood067"), scale=2.5, rough_add=0.08)
    elif kind == "darkwood":
        m = S("DarkWood", A("Wood051"), scale=3.0, rough_add=0.1)
    elif kind == "leather":
        m = S("Leather", A("Leather014"), scale=8.0)
    elif kind == "leather_dark":
        m = S("LeatherDark", A("Leather037"), scale=8.0, tint=(0.45, 0.4, 0.38))
    elif kind == "rope":
        m = S("Cord", A("Rope001"), scale=40.0)
    elif kind == "string":     # bowstring: waxed polyester
        m = P.flat_material("Bowstring", (0.62, 0.58, 0.5), rough=0.55)
    elif kind == "polymer":
        m = S("Polymer", A("Plastic012B"), scale=5.0, rough_add=0.05)
    elif kind == "rubber":
        m = S("Rubber", A("Rubber004"), scale=10.0)
    elif kind == "corrugated":
        m = S("Corrugated", A("CorrugatedSteel007A"), scale=3.0)
    elif kind == "painted":
        m = S("PaintedScrap", A("PaintedMetal006"), scale=3.0)
    elif kind == "rust":
        m = S("Rust", A("Rust009"), scale=4.0)
    elif kind == "glass_dark":
        m = P.flat_material("ViewGlass", (0.03, 0.04, 0.045), rough=0.04, metal=0.5)
    elif kind == "hardlight":
        m = P.flat_material("HardLight", (0.42, 0.78, 0.98), rough=0.05,
                            emission=(0.35, 0.75, 1.0), strength=1.5)
    else:
        return G.mat(kind)
    _M[kind] = m
    return m


def _reset():
    P.reset_scene()
    _M.clear()
    RM.clear_cache()
    G._MATS.clear()


def part(obj, kind, bev=0.0, seg=2, angle=30, smooth=40, flat=False):
    if bev:
        P.bevel(obj, bev, seg, angle)
    P.apply_all(obj)
    if flat:
        P.shade_flat(obj)
    elif smooth:
        P.shade_smooth_auto(obj, smooth)
    P.assign(obj, mat(kind))
    return obj


def lathe_x(name, prof, kind, x0=0.0, z=0.0, segs=32, yscale=1.0, zscale=1.0):
    o = P.lathe(name, [(x0 + a, r) for a, r in prof], segs, axis='X')
    o.scale = (1, yscale, zscale)
    o.location.z = z
    return part(o, kind, smooth=50)


def lathe_z(name, prof, kind, x=0.0, z0=0.0, segs=32, xscale=1.0, yscale=1.0):
    o = P.lathe(name, [(z0 + a, r) for a, r in prof], segs, axis='Z')
    o.scale = (xscale, yscale, 1)
    o.location.x = x
    return part(o, kind, smooth=50)


def lash(x0, x1, r, kind="sinew", z=0.0, turns=None, cord=0.0022, y=0.0, yscale=1.0, bed=True):
    """Helical cord wrap around the X axis (bindings, grip wraps), turns
    laid edge to edge over a bed of the same material so the wrap reads
    as one tight binding, not a coil spring. A sparse wrap (turns given,
    e.g. wire) skips the bed."""
    dense = turns is None
    turns = turns or max(3, int(abs(x1 - x0) / (cord * 1.85)))
    n = turns * 12
    pts = []
    for i in range(n + 1):
        u = i / n
        a = u * turns * 2 * math.pi
        pts.append((x0 + (x1 - x0) * u, y + math.cos(a) * r * yscale, z + math.sin(a) * r))
    o = part(P.tube_path("lash", pts, cord, 6), kind, smooth=60)
    if not (bed and dense and y == 0.0):
        return o
    # Sinew is laid on wet and shrinks into a flat, glue-set sheath: the
    # bed rides high so only shallow ridges show. Cord keeps deep grooves.
    off = cord * (0.4 if kind.startswith("sinew") else -0.25)
    rb = r + off
    b = lathe_x("lash_bed", [(0, 0), (0, rb), (x1 - x0, rb), (x1 - x0, 0)], kind, x0=x0, z=z,
                yscale=(r * yscale + off) / rb)
    return P.join([o, b], "lash")


def lash_z(z0, z1, r, kind="sinew", x=0.0, cord=0.0022, xscale=1.0, yscale=1.0):
    """Helical wrap around the Z axis (bow grips)."""
    turns = max(3, int(abs(z1 - z0) / (cord * 2.1)))
    n = turns * 12
    pts = []
    for i in range(n + 1):
        u = i / n
        a = u * turns * 2 * math.pi
        pts.append((x + math.cos(a) * r * xscale, math.sin(a) * r * yscale, z0 + (z1 - z0) * u))
    return part(P.tube_path("lash", pts, cord, 6), kind, smooth=60)


def pitch_band(x0, x1, r, yscale=1.0, z=0.0):
    """Pitch (dry-distilled tar) smeared over a hafting joint before the
    lashing goes on: a thin glossy black collar that bulges slightly.
    r must clear the haft radius at x0..x1 (ends sit at 0.99 r)."""
    xm = (x0 + x1) / 2
    prof = [(0, 0), (0, r * 0.99), (0.25 * (x1 - x0), r * 1.025), (xm - x0, r * 1.04),
            (0.75 * (x1 - x0), r * 1.025), (x1 - x0, r * 0.99), (x1 - x0, 0)]
    return lathe_x("pitch", prof, "pitch", x0=x0, z=z, yscale=yscale)


def finish(name, parts, grip=(0, 0, 0), folder=WPN, res=2048, muzzle=None, kind="melee",
           extra_sockets=()):
    return G.assemble(name, parts, grip=grip, muzzle=muzzle, res=res, folder=folder,
                      kind=kind, source=SRC, extra_sockets=extra_sockets)


# ─── Blade / head primitives ────────────────────────────────────────

def blade_double(x0, length, w0, t0, fuller=0.55, n=26, taper_start=0.82, kind="steel",
                 facet=False, seed=3):
    """Double-edged blade along +X: lenticular section with a fuller,
    width w0 / thickness t0 at the base, point at x0+length."""
    rnd = random.Random(seed)
    secs = []
    for i in range(n):
        u = i / (n - 1)
        if i == n - 1:
            break
        k = min(1.0, (1.0 - u) / (1.0 - taper_start))
        w = w0 * (1.0 - 0.22 * u) * (k ** 0.75)
        t = t0 * (1.0 - 0.45 * u) * (k ** 0.5) + 0.0006
        f = 1.0 if u < fuller else max(0.0, 1.0 - (u - fuller) / 0.1)
        h, tt = w / 2, t / 2
        g = tt - tt * 0.4 * f
        pts = [(0, h), (-tt * 0.45, h * 0.72), (-tt, h * 0.45), (-g, h * 0.16), (-g, -h * 0.16),
               (-tt, -h * 0.45), (-tt * 0.45, -h * 0.72), (0, -h), (tt * 0.45, -h * 0.72),
               (tt, -h * 0.45), (g, -h * 0.16), (g, h * 0.16), (tt, h * 0.45), (tt * 0.45, h * 0.72)]
        if facet:
            pts = [(a * (1 + 0.25 * (rnd.random() - 0.5)), b) if a else (a, b) for a, b in pts]
        secs.append((x0 + u * length, pts))
    secs.append((x0 + length, [(0, 0)]))
    o = P.loft("blade", secs)
    return part(o, kind, smooth=0 if facet else 28, flat=facet)


def blade_single(x0, length, w0, t0, n=22, kind="steel", belly=0.35, clip=0.25):
    """Single-edged knife blade: straight spine at +Z, edge at -Z with a
    belly sweeping up to the point."""
    secs = []
    z_tip = 0.12 * w0
    for i in range(n - 1):
        u = i / (n - 1)
        top = w0 * 0.5
        if u > 1.0 - clip:      # clipped spine drops toward the point
            top -= (w0 * 0.5 - z_tip) * ((u - (1.0 - clip)) / clip) ** 1.4
        bot = -w0 * 0.5
        if u > 1.0 - belly:     # belly sweeps up to the point
            bot += (z_tip + w0 * 0.5) * ((u - (1.0 - belly)) / belly) ** 2.0
        t = t0 * (1.0 - 0.5 * u) + 0.0005
        tt = t / 2
        mid = (top + bot) / 2
        pts = [(0, top), (-tt, top - 0.0015), (-tt, mid), (-tt * 0.15, bot + 0.0006), (0, bot),
               (tt * 0.15, bot + 0.0006), (tt, mid), (tt, top - 0.0015)]
        secs.append((x0 + u * length, pts))
    secs.append((x0 + length, [(0, z_tip)]))
    o = P.loft("blade", secs)
    return part(o, kind, smooth=28)


def leaf_head(x0, length, w0, t0, kind="steel", n=18, facet=False, seed=5):
    """Spear head: leaf outline, diamond section with a midrib."""
    rnd = random.Random(seed)
    secs = []
    for i in range(n - 1):
        u = i / (n - 1)
        if u < 0.35:
            w = w0 * (0.3 + 0.7 * math.sin(math.pi * 0.5 * u / 0.35))
        else:
            w = w0 * (1.0 - ((u - 0.35) / 0.65) ** 1.3)
        t = t0 * (1.0 - 0.7 * u) + 0.0008
        h, tt = w / 2, t / 2
        pts = [(0, h), (-tt * 0.35, h * 0.5), (-tt, 0), (-tt * 0.35, -h * 0.5), (0, -h),
               (tt * 0.35, -h * 0.5), (tt, 0), (tt * 0.35, h * 0.5)]
        if facet:
            pts = [(a * (1 + 0.3 * (rnd.random() - 0.5)), b * (1 + 0.06 * (rnd.random() - 0.5)))
                   for a, b in pts]
        secs.append((x0 + u * length, pts))
    secs.append((x0 + length, [(0, 0)]))
    o = P.loft("spearhead", secs)
    return part(o, kind, smooth=0 if facet else 30, flat=facet)


def axe_head(x_eye, kind="steel", facet=False, scale=1.0, beard=True, seed=7):
    """Bearded axe head; eye centred on the haft at x_eye, edge toward -Z."""
    s = scale
    if beard:
        pts = [(-0.035, 0.035), (0.035, 0.035), (0.04, -0.015), (0.055, -0.06), (0.095, -0.115),
               (0.1, -0.135), (0.075, -0.16), (0.035, -0.172), (-0.01, -0.17), (-0.05, -0.155),
               (-0.075, -0.13), (-0.07, -0.115), (-0.045, -0.1), (-0.035, -0.06)]
    else:   # felling / wedge head
        pts = [(-0.035, 0.035), (0.035, 0.035), (0.04, -0.03), (0.06, -0.1), (0.07, -0.14),
               (0.03, -0.155), (-0.03, -0.155), (-0.07, -0.14), (-0.06, -0.1), (-0.04, -0.03)]
    pts = [(x_eye + x * s, z * s) for x, z in pts]
    z_edge = -0.16 * s

    def thick(x, z):
        u = max(0.0, min(1.0, (z - z_edge) / (0.17 * s)))
        return (0.0012 + 0.031 * u ** 1.7) * s

    o = P.profile_slab("axehead", pts, thick, cuts=3, jitter=0.35 if facet else 0.0, seed=seed)
    return part(o, kind, smooth=0 if facet else 55, flat=facet)


def haft(x0, x1, r0, r1, kind="glassbark", bend=0.012, yscale=0.78, segs=16):
    """Slightly S-curved oval haft along X. The curve lives in the middle
    of the haft; the grip end and the eye end run straight on the X axis
    so grip wraps, lashings and heads (all built at z=0) sit centred."""
    n = 20
    pts, radii = [], []
    for i in range(n + 1):
        u = i / n
        t = (u - 0.18) / 0.58
        zc = 0.75 * bend * math.sin(2 * math.pi * t) * math.sin(math.pi * t) if 0.0 < t < 1.0 else 0.0
        pts.append((x0 + (x1 - x0) * u, 0, zc))
        radii.append(r0 + (r1 - r0) * u + (0.003 if u < 0.06 else 0.0))   # swelled knob
    o = P.tube_path("haft", pts, r0, segs, radii=radii)
    o.scale = (1, yscale, 1)
    return part(o, kind, smooth=60)


# ─── Metal-tier and mineral-tier weapons ────────────────────────────

# Per DT_Recipes: every crude-arsenal weapon is <material> x2 + a
# Glassbark Log haft + a Fiber Bundle (+ rivets for the metals). Metals
# are forged and socketed; the three minerals cannot be forged, so they
# are hafted the stone-age way (PLANET_MATERIALS_SCIENCE.md 5): set in a
# split Glassbark haft with pitch and sinew lashing, and the swords are
# edge-set -- a Glassbark blade with mineral segments glued into both
# edges (the macuahuitl construction). Blackglass is sawn and lapped,
# never flaked; Sparkstone (marcasite) is cobbed; Frostspark (elbaite)
# is a split, ground prism. Remnant gear is one-piece lapped Blackglass
# from the Remnant lathe with alloy fittings.
METALS = {
    #  head / blade         fittings      grip wrap       construction
    "FERRIC":     ("iron",              "dark_iron",  "cord",         "forged"),
    "BLACKGLASS": ("blackglass",        None,         "cord",         "hafted"),
    "MAGNET":     ("bloom_iron",        "bloom_iron", "cord",         "forged"),
    "SUNWIRE":    ("sunwire",           "sunwire",    "sunwire_wire", "forged"),
    "SPARKSTONE": ("marcasite",         None,         "cord",         "hafted"),
    "FROSTSPARK": ("elbaite",           None,         "cord",         "hafted"),
    "REMNANT":    ("blackglass_mirror", "alloy",      "cord",         "forged"),
}


def grip_wrap(x0, x1, r, wrap, yscale=1.0, zscale=1.0, core="glassbark", cord=None):
    """Glassbark grip core with a helical wrap (Fiber Bundle cord, or
    drawn Sunwire on the copper tier)."""
    cord = cord or (0.0011 if wrap == "sunwire_wire" else 0.0017)
    core_o = lathe_x("grip", [(0, 0), (0, r), (x1 - x0, r * 1.03), (x1 - x0, 0)], core, x0=x0,
                     yscale=yscale, zscale=zscale)
    rz = r * 1.03 * zscale + cord * 0.6
    return [core_o, lash(x0 + 0.004, x1 - 0.004, rz, wrap, cord=cord, yscale=(r * 1.03 * yscale + cord * 0.6) / rz)]


def _edge_z(x, xc, z_mid, z_corner, half):
    """Curved cutting edge: z at x for an edge from z_mid (centre) up to
    z_corner at +-half."""
    return z_mid + (z_corner - z_mid) * ((x - xc) / half) ** 2


def _flake_scars(o, seed, n=14, radius=(0.01, 0.024), depth=(0.0018, 0.0036), min_half=0.00015):
    """Cobbing scars on a profile_slab (faces at +-Y): n shallow dished
    removals per face, the deepest one winning at each vertex, so
    neighbouring scars meet in crisp ridges -- the scalloped fracture of a
    hammer-dressed nodule, instead of per-vertex noise (which reads as a
    low-poly triangle soup). Thin regions bottom out at min_half, which
    leaves a sharp working edge."""
    rnd = random.Random(seed * 7919 + 3)
    vs = o.data.vertices
    for side in (1.0, -1.0):
        face = [v for v in vs if v.co.y * side > 0.0]
        scars = []
        for _ in range(n):
            c = rnd.choice(face).co
            scars.append((c.x, c.z, rnd.uniform(*radius), rnd.uniform(*depth)))
        for v in face:
            cut = 0.0
            for cx, cz, r, d in scars:
                q = ((v.co.x - cx) ** 2 + (v.co.z - cz) ** 2) / (r * r)
                if q < 1.0:
                    cut = max(cut, d * (1.0 - q))
            v.co.y = side * max(abs(v.co.y) - cut, min_half)
    o.data.update()


def mineral_head(kind, x_eye, seed=7):
    """A mineral axe head that passes through a slot in the haft (edge
    toward -Z). blackglass: sawn plate, flat lapped faces, long ground
    bevel. marcasite: cobbed lens, rough facets. elbaite: a split prism,
    crisp facets."""
    if kind == "blackglass":
        out = [(-0.027, 0.034), (0.027, 0.034), (0.031, -0.04), (0.043, -0.125), (0.032, -0.148),
               (0.0, -0.156), (-0.032, -0.148), (-0.043, -0.125), (-0.031, -0.04)]
        out = [(x_eye + x, z) for x, z in reversed(out)]

        def th(x, z):
            return min(0.011, 0.0009 + 0.26 * max(0.0, z - _edge_z(x, x_eye, -0.156, -0.125, 0.043)))
        o = P.profile_slab("bit", out, th, cuts=4)
        return part(o, kind, 0.0006, 1, smooth=25)
    if kind == "marcasite":
        out = [(-0.024, 0.03), (0.022, 0.034), (0.033, -0.03), (0.046, -0.11), (0.03, -0.142),
               (0.0, -0.15), (-0.034, -0.14), (-0.044, -0.1), (-0.03, -0.03)]
        out = [(x_eye + x, z) for x, z in reversed(out)]

        def th(x, z):
            u = max(0.0, min(1.0, (z - _edge_z(x, x_eye, -0.15, -0.11, 0.046)) / 0.11))
            return 0.0022 + 0.03 * u ** 0.9
        o = P.profile_slab("cobble", out, th, cuts=8, seed=seed)
        _flake_scars(o, seed)
        return part(o, kind, smooth=15)
    # elbaite: the c-axis runs down the head (Z)
    out = [(-0.022, 0.034), (0.022, 0.034), (0.026, -0.06), (0.036, -0.13), (0.02, -0.148),
           (-0.004, -0.152), (-0.028, -0.142), (-0.036, -0.12), (-0.026, -0.06)]
    out = [(x_eye + x, z) for x, z in reversed(out)]

    def th(x, z):
        u = max(0.0, min(1.0, (z - _edge_z(x, x_eye, -0.152, -0.13, 0.036)) / 0.09))
        return 0.0012 + 0.022 * u ** 0.8
    o = P.profile_slab("prism_bit", out, th, cuts=3, jitter=0.18, seed=seed)
    return part(o, "elbaite_z", flat=True)


def prism_point(x0, length, r, kind="elbaite", term=0.3):
    """Natural ditrigonal prism (elbaite) with a pyramidal termination,
    along +X -- the Frostspark spear point."""
    secs = []
    n = 12
    for i in range(n):
        u = i / n
        k = 1.0 if u < 1.0 - term else (1.0 - (u - (1.0 - term)) / term)
        rr = r * max(k, 0.03)
        pts = []
        for j in range(6):
            a = math.radians(90 + 60 * j)
            rad = rr * (1.0 if j % 2 == 0 else 0.8)
            pts.append((math.cos(a) * rad, math.sin(a) * rad))
        secs.append((x0 + u * length, pts))
    secs.append((x0 + length, [(0, 0)]))
    return part(P.loft("prism", secs), kind, flat=True)


def edge_set_sword(metal):
    """Glassbark blade with mineral segments set into both edges in a
    pitch-filled groove (macuahuitl), plain Glassbark grip, cord wrap."""
    insert = METALS[metal][0]
    _reset()
    rnd = random.Random(len(metal) * 7)
    x0, L, W, T = 0.065, 0.72, 0.07, 0.014
    Lb = L - W * 0.45

    def hw(u):
        return W / 2 * (0.86 + 0.14 * math.sin(math.pi * min(1.0, u * 0.9)))
    R = hw(1.0)
    out = [(x0 + Lb * i / 16, -hw(i / 16)) for i in range(17)]
    out += [(x0 + Lb + R * math.cos(-math.pi / 2 + math.pi * k / 8), R * math.sin(-math.pi / 2 + math.pi * k / 8))
            for k in range(1, 8)]
    out += [(x0 + Lb * i / 16, hw(i / 16)) for i in range(16, -1, -1)]
    paddle = P.profile_slab("paddle", out, lambda x, z: T * (1.0 - 0.32 * min(1.0, abs(z) / (W / 2)) ** 2), cuts=3)
    parts = [part(paddle, "glassbark", 0.0012, 2, smooth=30)]
    e, p, c = 0.007, 0.01, 0.029
    jit = {"blackglass": 0.0, "marcasite": 0.45, "elbaite": 0.15}[insert]
    for s in (1, -1):
        x = x0 + 0.022
        while x + c < x0 + Lb - 0.004:
            h = hw((x + c / 2 - x0) / Lb)
            pr = p * (0.85 + 0.3 * rnd.random())
            # a prismatic blade segment: straight, slightly raked cutting edge
            pts = [(x, h - e), (x + c, h - e), (x + c, h + pr * 0.82), (x + c * 0.5, h + pr * 0.95),
                   (x + 0.0015, h + pr)]
            if s < 0:
                pts = [(a, -b) for a, b in reversed(pts)]

            def th(px, pz, h=h, pr=pr):
                u = max(0.0, min(1.0, (abs(pz) - (h - e)) / (e + pr)))
                return max(0.0008, 0.0085 * (1.0 - u ** 1.3))
            o = P.profile_slab("segment", pts, th, cuts=2, jitter=jit, seed=int(x * 1000) + s)
            parts.append(part(o, "elbaite_z" if insert == "elbaite" else insert,
                              flat=insert != "blackglass", smooth=0 if insert != "blackglass" else 25))
            x += c + 0.0018
        bead = [(x0 + 0.015 + (Lb - 0.02) * i / 20, s * hw((0.015 + (Lb - 0.02) * i / 20) / Lb)) for i in range(21)]
        pb = P.tube_path("pitch", [(a, 0.0, b) for a, b in bead], 0.003, 8)
        pb.scale = (1.0, 1.75, 1.0)      # the glue line shows on both faces
        P.apply_all(pb)
        parts.append(part(pb, "pitch", smooth=60))
    parts += grip_wrap(-0.1, x0 + 0.002, 0.0145, "cord", yscale=0.8, zscale=1.1)
    parts.append(lathe_x("knob", [(0, 0), (0, 0.012), (0.01, 0.019), (0.022, 0.017), (0.026, 0)], "glassbark",
                         x0=-0.125, yscale=0.8, zscale=1.1))
    return finish(f"SM_WPN_{metal}_SWORD", parts)


def sword(metal):
    blade, fit, wrap, how = METALS[metal]
    if how == "hafted":
        return edge_set_sword(metal)
    _reset()
    parts = [blade_double(0.085, 0.74, 0.05, 0.0068 if metal == "REMNANT" else 0.0075, kind=blade,
                          seed=len(metal))]
    # Crossguard: round bar with down-swept quillons + centre block
    guard = P.tube_path("guard", [(0.082, 0, 0.105), (0.076, 0, 0.06), (0.074, 0, 0.0),
                                  (0.076, 0, -0.06), (0.082, 0, -0.105)], 0.0075, 12,
                        radii=[0.006, 0.0075, 0.0085, 0.0075, 0.006])
    parts.append(part(guard, fit, smooth=50))
    parts.append(part(P.box("guard_block", (0.076, 0, 0), (0.02, 0.024, 0.04)), fit, 0.003, 2))
    parts += grip_wrap(-0.08, 0.066, 0.0145, wrap, yscale=0.82, zscale=1.1)
    # Wheel pommel + peen
    parts.append(lathe_x("pommel", [(0, 0), (0, 0.016), (0.008, 0.026), (0.02, 0.026), (0.028, 0.016),
                                    (0.03, 0)], fit, x0=-0.11, yscale=0.62))
    return finish(f"SM_WPN_{metal}_SWORD", parts)


def axe(metal):
    blade, fit, wrap, how = METALS[metal]
    _reset()
    parts = [haft(-0.08, 0.64, 0.0165, 0.0145)]
    yr = 0.78
    if how == "hafted":
        parts.append(mineral_head(blade, 0.57, seed=len(metal) + 11))
        parts.append(pitch_band(0.535, 0.605, 0.0153, yscale=yr))
        parts.append(lash(0.505, 0.535, 0.0166, "sinew", cord=0.0019, yscale=yr))
        parts.append(lash(0.605, 0.633, 0.0162, "sinew", cord=0.0019, yscale=yr))
    else:
        parts.append(axe_head(0.57, blade, seed=len(metal) + 11))
        parts.append(part(P.box("wedge", (0.645, 0, 0.0), (0.012, 0.004, 0.024)), fit, 0.001))
    parts.append(lash(-0.065, 0.07, 0.0192, wrap, cord=0.0017, yscale=yr))
    if metal == "SUNWIRE":      # drawn-wire collar below the eye (the curved mid-haft stays bare)
        parts.append(lash(0.47, 0.52, 0.0155, "sunwire_wire", cord=0.0011, yscale=yr))
    return finish(f"SM_WPN_{metal}_AXE", parts)


def spear(metal):
    blade, fit, wrap, how = METALS[metal]
    _reset()
    parts = [P.cylinder_between("shaft", (-0.78, 0, 0), (1.14, 0, 0), 0.0145, 20, radius1=0.0135)]
    part(parts[0], "glassbark", smooth=60)
    if how == "hafted":
        parts.append(lathe_x("heel", [(0, 0), (0, 0.0135), (0.006, 0.0148), (0.012, 0.0147), (0.012, 0)],
                             "glassbark", x0=-0.79))
        if blade == "elbaite":
            parts.append(prism_point(1.095, 0.2, 0.0105))
        elif blade == "blackglass":   # lapped bifacial point, not flaked
            parts.append(leaf_head(1.1, 0.27, 0.056, 0.011, blade))
        else:
            parts.append(leaf_head(1.1, 0.25, 0.058, 0.013, blade, facet=True, seed=len(metal)))
        parts.append(pitch_band(1.1, 1.145, 0.0141))
        parts.append(lash(1.07, 1.15, 0.0157, "sinew", cord=0.0019))
    else:
        parts.append(lathe_x("butt", [(0, 0), (0, 0.012), (0.004, 0.016), (0.05, 0.0155), (0.05, 0)],
                             fit, x0=-0.8))
        parts.append(lathe_x("socket", [(0, 0), (0, 0.0165), (0.09, 0.011), (0.105, 0.009), (0.105, 0)],
                             fit, x0=1.1))
        parts.append(leaf_head(1.19, 0.25, 0.052, 0.009, blade))
        parts.append(part(P.cylinder_between("rivet", (1.13, -0.018, 0), (1.13, 0.018, 0), 0.0025, 10),
                          fit, smooth=50))
    parts.append(lash(-0.1, 0.12, 0.0161, wrap, cord=0.0017))
    if metal == "SUNWIRE":
        parts.append(lash(0.2, 1.05, 0.0146, "sunwire_wire", cord=0.0011, turns=60))
    return finish(f"SM_WPN_{metal}_SPEAR", parts)


# ─── Crude melee ────────────────────────────────────────────────────

def dagger():
    """Scrap Metal blade, Bone (Medium) grip, Fiber Bundle wrap."""
    _reset()
    parts = [blade_double(0.055, 0.2, 0.036, 0.006, fuller=0.45, kind="steel")]
    parts.append(part(P.tube_path("guard", [(0.05, 0, 0.04), (0.047, 0, 0.0), (0.05, 0, -0.04)], 0.005, 10,
                                  radii=[0.0045, 0.006, 0.0045]), "dark_iron", smooth=50))
    parts.append(lathe_x("grip", [(0, 0), (0, 0.0125), (0.05, 0.0138), (0.1, 0.0125), (0.1, 0)],
                         "opal_bone", x0=-0.052, yscale=0.8, zscale=1.1))
    parts.append(lash(0.018, 0.044, 0.0148, "cord", cord=0.0015, yscale=0.75))
    parts.append(lathe_x("pommel", [(0, 0), (0, 0.009), (0.008, 0.011), (0.016, 0.0), ], "dark_iron", x0=-0.066))
    return finish("SM_WPN_DAGGER", parts, res=1024)


def bone_knife():
    """Dense Bone ground to an edge (opal-A laminae take a keen edge),
    bone handle, Fiber Bundle wrap."""
    _reset()
    parts = [blade_single(0.05, 0.15, 0.03, 0.006, kind="opal_bone")]
    parts.append(lathe_x("handle", [(0, 0), (0, 0.013), (0.1, 0.0125), (0.11, 0.009), (0.11, 0)], "opal_bone",
                         x0=-0.06, yscale=0.85, zscale=1.15))
    parts.append(lash(-0.045, 0.045, 0.0158, "cord", cord=0.0018, yscale=0.85 / 1.15))
    return finish("SM_WPN_BONE_KNIFE", parts, res=1024)


def stone_axe():
    """Stone Block = basalt: a pecked and ground celt (basalt is too
    coarse to knap into an axe; it is pecked, then ground on sandstone),
    through a mortise in a swelling Glassbark haft, pitch + sinew."""
    _reset()
    parts = [haft(-0.07, 0.48, 0.019, 0.024, kind="glassbark", bend=0.008, yscale=0.9)]
    cx = 0.42
    out = [(cx, -0.152), (cx + 0.03, -0.147), (cx + 0.038, -0.128), (cx + 0.032, -0.06), (cx + 0.022, 0.0),
           (cx + 0.016, 0.045), (cx, 0.055), (cx - 0.016, 0.045), (cx - 0.022, 0.0), (cx - 0.032, -0.06),
           (cx - 0.038, -0.128), (cx - 0.03, -0.147)]

    def th(x, z):
        u = max(0.0, min(1.0, (z + 0.152) / 0.11)) ** 0.75
        butt = 1.0 - 0.3 * max(0.0, min(1.0, z / 0.055))
        side = 0.55 + 0.45 * math.sqrt(max(0.0, 1.0 - ((x - cx) / 0.04) ** 2))
        return 0.0016 + 0.034 * u * butt * side
    head = P.profile_slab("celt", out, th, cuts=4)
    parts.append(part(head, "basalt_ground", smooth=60))
    parts.append(pitch_band(0.392, 0.448, 0.0242, yscale=0.9))
    for x0, x1 in ((0.364, 0.392), (0.448, 0.476)):
        parts.append(lash(x0, x1, 0.0262, "sinew", cord=0.0022, yscale=0.9))
    return finish("SM_WPN_STONE_AXE", parts)


def stone_spear():
    """Knapped basalt point (percussion-flaked, coarse facets) in a
    split Glassbark shaft, pitch + sinew."""
    _reset()
    parts = [P.cylinder_between("shaft", (-0.7, 0, 0), (1.05, 0, 0), 0.015, 16, radius1=0.013)]
    part(parts[0], "glassbark", smooth=60)
    parts.append(leaf_head(1.02, 0.2, 0.05, 0.014, "basalt", facet=True, seed=33))
    parts.append(pitch_band(1.02, 1.056, 0.0137))
    parts.append(lash(0.985, 1.06, 0.0154, "sinew", cord=0.0021))
    return finish("SM_WPN_STONE_SPEAR", parts)


def wood_club():
    """A Glassbark log: frosted opal bark left on the striking head, the
    handle stripped to grey wood and cord-wrapped."""
    _reset()
    rnd = random.Random(9)

    def rad(u):
        r = 0.017 + 0.03 * max(0.0, (u - 0.25) / 0.75) ** 1.3
        return r + 0.003 * (rnd.random() - 0.5) * (u > 0.3)
    split = 0.33
    hprof = [(0, 0), (0, 0.017)] + [(u * 0.6, rad(u)) for u in [i / 24 for i in range(1, 25) if i / 24 <= split]]
    hprof += [(split * 0.6 + 0.004, rad(split)), (split * 0.6 + 0.004, 0)]
    handle = P.lathe("club_wood", [(a - 0.09, r) for a, r in hprof], 24, axis='X')
    parts = [part(handle, "glassbark", smooth=60)]
    bprof = [(split * 0.6, 0)]
    for i in range(0, 25):
        u = split + (1.0 - split) * i / 24
        bprof.append((u * 0.6, rad(u) + 0.0022 * min(1.0, i / 2.0)))
    bprof += [(0.61, 0.031), (0.615, 0)]
    bark = P.lathe("club_bark", [(a - 0.09, r) for a, r in bprof], 24, axis='X')
    parts.append(part(bark, "glassbark_bark", smooth=60))
    for k in range(5):   # knots
        a = rnd.random() * 6.28
        x = 0.2 + rnd.random() * 0.25
        r = 0.016 + 0.03 * max(0.0, ((x + 0.09) / 0.6 - 0.25) / 0.75) ** 1.3
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.0075, location=(x, math.cos(a) * r, math.sin(a) * r),
                                             segments=12, ring_count=8)
        k_obj = bpy.context.active_object
        k_obj.scale = (1.4, 1, 1)
        parts.append(part(k_obj, "glassbark_bark", smooth=60))
    parts.append(lash(-0.072, 0.05, 0.0188, "cord", cord=0.0017))
    return finish("SM_WPN_WOOD_CLUB", parts)


def knuckle_duster():
    """One flat brass casting: four merged finger rings (axis Z, side by
    side along Y, striking face +X) and a palm bar behind."""
    _reset()
    th = 0.009
    body = P.cylinder_between("ring", (0.004, -0.0375, -th / 2), (0.004, -0.0375, th / 2), 0.0178, 32)
    for y in (-0.0125, 0.0125, 0.0375):
        P.boolean_union(body, P.cylinder_between("ring", (0.004, y, -th / 2), (0.004, y, th / 2), 0.0178, 32))
    palm = P.profile_extrude_z("palm", [(-0.006, -0.05), (-0.006, 0.05), (-0.03, 0.044), (-0.036, 0.02),
                                        (-0.037, -0.02), (-0.03, -0.044)], th, z0=-th / 2)
    P.boolean_union(body, palm)
    for y in (-0.0375, -0.0125, 0.0125, 0.0375):
        P.boolean_cut(body, P.cylinder_between("hole", (0.004, y, -0.02), (0.004, y, 0.02), 0.0108, 32))
    P.boolean_cut(body, P.profile_extrude_z("slot", [(-0.012, -0.036), (-0.012, 0.036), (-0.025, 0.032),
                                                     (-0.027, -0.032)], 0.04, z0=-0.02))
    parts = [part(body, "brass", 0.0016, 3, smooth=40)]
    return finish("SM_WPN_KNUCKLE_DUSTER", parts, grip=(0.004, 0.0, 0.0), res=1024)


# ─── Bows / drawn ───────────────────────────────────────────────────

def _limbs(half_len, riser, x_fn, w_fn, t_fn, kind):
    """Both limbs as one loft along Z; x_fn(s) belly offset, w/t width /
    thickness at s in [0,1] from the grip outward."""
    secs = []
    n = 30
    for i in range(-n, n + 1):
        s = abs(i) / n
        z = math.copysign(s * half_len, i) if i else 0.0
        if abs(z) < riser:
            continue
        xc = x_fn(s)
        w, t = w_fn(s) / 2, t_fn(s) / 2
        pts = [(xc + t, -w * 0.7), (xc + t, w * 0.7), (xc + t * 0.4, w), (xc - t, w * 0.6),
               (xc - t, -w * 0.6), (xc + t * 0.4, -w)]
        secs.append((z, pts))
    lower = [sc for sc in secs if sc[0] < 0]
    upper = [sc for sc in secs if sc[0] > 0]
    out = []
    for grp in (lower, upper):
        o = P.loft("limb", grp, axis='Z')
        out.append(part(o, kind, smooth=50))
    return out


def shortbow():
    """Glassbark self-bow (Glassbark Log), Fiber Bundle grip wrap, Sinew
    Strand string, opal-bone nock caps."""
    _reset()
    H = 0.62

    def xf(s):
        return -0.16 * s ** 1.8
    parts = _limbs(H, 0.05, xf, lambda s: 0.034 * (1 - 0.55 * s) + 0.006, lambda s: 0.016 * (1 - 0.45 * s),
                   "glassbark_z")
    parts.append(lathe_z("riser", [(0, 0), (0, 0.0105), (0.03, 0.016), (0.05, 0.0175), (0.09, 0.0175),
                                   (0.11, 0.016), (0.14, 0.0105), (0.14, 0)], "glassbark_z", x=0.0, z0=-0.07,
                         xscale=1.0, yscale=1.2))
    parts.append(lash_z(-0.055, 0.04, 0.0182, "cord", cord=0.0017, yscale=1.2))
    tip = xf(1.0)
    parts.append(part(P.cylinder_between("string", (tip + 0.004, 0, -H + 0.012), (tip + 0.004, 0, H - 0.012),
                                         0.0012, 8), "sinew_z", smooth=60))
    for sgn in (-1, 1):
        parts.append(lathe_z("nock", [(0, 0), (0, 0.006), (0.025, 0.004), (0.03, 0)], "opal_bone",
                             x=tip, z0=(H - 0.03) if sgn > 0 else -H, segs=12))
    return finish("SM_WPN_SHORTBOW", parts, muzzle=(0.02, 0.0, 0.05), kind="bow")


def recurve_bow():
    """Composite recurve: Glassbark limbs backed with glued Sinew (the
    sinew takes the tension, the springy Glassbark the compression),
    Glassbark riser, Leather Roll (tawed) grip and rest, sinew string."""
    _reset()
    H = 0.76

    def xf(s):
        return -0.13 * s ** 1.6 + 0.9 * max(0.0, s - 0.8) ** 2

    def tf(s):
        return 0.012 * (1 - 0.4 * s)

    def wf(s):
        return 0.042 * (1 - 0.6 * s) + 0.008
    parts = _limbs(H, 0.2, xf, wf, tf, "glassbark_z")
    parts += _limbs(H, 0.2, lambda s: xf(s) + tf(s) / 2 + 0.0007, lambda s: wf(s) * 0.9, lambda s: 0.0014,
                    "sinew_z")
    # Riser with arrow shelf, sight window on the left
    riser = P.profile_extrude("riser", [(-0.02, -0.21), (0.03, -0.12), (0.035, -0.04), (0.04, 0.02),
                                        (0.01, 0.04), (0.012, 0.11), (0.035, 0.2), (-0.012, 0.21),
                                        (-0.03, 0.1), (-0.028, -0.05), (-0.03, -0.12)], 0.032)
    parts.append(part(riser, "glassbark_z", 0.006, 3))
    parts.append(lathe_z("grip", [(0, 0), (0, 0.0205), (0.085, 0.0205), (0.085, 0)], "tawed",
                         x=0.004, z0=-0.075, xscale=1.2, yscale=0.9))
    tip = xf(1.0)
    parts.append(part(P.cylinder_between("string", (tip - 0.004, 0, -H + 0.015), (tip - 0.004, 0, H - 0.015),
                                         0.0013, 8), "sinew_z", smooth=60))
    parts.append(part(P.box("rest", (0.012, 0.018, 0.045), (0.022, 0.006, 0.004)), "tawed", 0.001))
    return finish("SM_WPN_RECURVE_BOW", parts, muzzle=(0.02, 0.0, 0.05), kind="bow")


def crossbow():
    """Glassbark stock, scrap-iron rail / nut / stirrup / butt plate, a
    salvaged spring-steel prod and string; Glassbark bolt."""
    _reset()
    zb = 0.05
    stock = P.profile_extrude("stock", [(-0.38, zb - 0.1), (-0.38, zb + 0.02), (-0.2, zb + 0.022),
                                        (0.0, zb + 0.015), (0.34, zb + 0.012), (0.36, zb - 0.01),
                                        (0.34, zb - 0.028), (0.06, zb - 0.032), (0.04, zb - 0.045),
                                        (0.0, zb - 0.045), (-0.03, -0.075), (-0.06, -0.08),
                                        (-0.07, zb - 0.04), (-0.2, zb - 0.06)], 0.04)
    P.boolean_cut(stock, P.profile_extrude("hole", [(-0.03, zb - 0.06), (0.02, zb - 0.05), (-0.005, -0.05),
                                                    (-0.045, -0.06)], 0.08))
    parts = [part(stock, "glassbark", 0.006, 3)]
    parts.append(part(P.box("rail", (0.12, 0, zb + 0.017), (0.48, 0.022, 0.008)), "dark_iron", 0.001))
    parts.append(part(P.box("buttplate", (-0.383, 0, zb - 0.04), (0.005, 0.041, 0.126)), "dark_iron", 0.0015, 2))
    # Prod: two steel limbs swept back, string drawn to the nut
    prod = []
    for sgn in (-1, 1):
        pts, radii = [], []
        for i in range(13):
            u = i / 12
            pts.append((0.335 - 0.085 * u ** 1.7, sgn * (0.02 + 0.31 * u), zb + 0.012))
            radii.append(0.009 * (1 - 0.45 * u))
        o = P.tube_path("limb", pts, 0.009, 10, radii=radii)
        o.scale = (1, 1, 0.55)
        P.apply_all(o)
        prod.append(part(o, "steel", smooth=50))
    parts += prod
    tipx = 0.335 - 0.085
    for sgn in (-1, 1):
        parts.append(part(P.cylinder_between("string", (tipx, sgn * 0.33, zb + 0.012), (0.03, sgn * 0.004, zb + 0.024),
                                             0.0016, 8), "string", smooth=60))
    parts.append(part(P.box("nut", (0.03, 0, zb + 0.026), (0.02, 0.026, 0.014)), "dark_iron", 0.002))
    # Stirrup + bolt on the rail
    stir = P.tube_path("stirrup", [(0.34, -0.05, zb), (0.42, -0.05, zb - 0.01), (0.44, 0, zb - 0.012),
                                   (0.42, 0.05, zb - 0.01), (0.34, 0.05, zb)], 0.005, 10)
    parts.append(part(stir, "dark_iron", smooth=50))
    parts.append(part(P.cylinder_between("bolt", (0.04, 0, zb + 0.026), (0.40, 0, zb + 0.026), 0.0045, 12),
                      "glassbark", smooth=50))
    parts.append(lathe_x("bolt_tip", [(0, 0.0045), (0.025, 0.0055), (0.045, 0)], "steel", x0=0.40, z=zb + 0.026,
                         segs=4))
    for a in (90, 210, 330):
        v = P.profile_extrude("vane", [(0.045, 0), (0.1, 0), (0.1, 0.006), (0.07, 0.012)], 0.0008)
        v.rotation_euler.x = math.radians(a)
        v.location.z = zb + 0.026
        parts.append(part(v, "polymer", smooth=0))
    parts += G.trigger_group(-0.01, zb - 0.03)
    return finish("SM_WPN_CROSSBOW", parts, muzzle=(0.445, 0, zb + 0.026), kind="bow")


def _sling_cradle(half_len=0.034, z_tab=-0.418, z_belly=-0.482, half_w=0.024, cup=0.018, t=0.0025,
                  nu=24, nv=10):
    """The sling pouch: a leather pad hanging in a U between the two cord
    ends (tabs at x = +-half_len), wide at the belly, its sides curled up
    around the stone. Built as a sheet (top surface) plus a parallel lower
    surface t below, so it reads as one piece of leather."""
    import bmesh
    bm = bmesh.new()

    def surf(u, v, dz):
        x = u * half_len
        z = z_belly + (z_tab - z_belly) * abs(u) ** 3
        w = half_w * (1.0 - 0.72 * abs(u) ** 1.6)          # narrow tabs, wide belly
        return (x, v * w, z + cup * v * v * (1.0 - u * u) - dz)

    grid = [[[bm.verts.new(surf(-1 + 2 * i / nu, -1 + 2 * j / nv, dz)) for j in range(nv + 1)]
             for i in range(nu + 1)] for dz in (0.0, t)]
    top, bot = grid
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((top[i][j], top[i + 1][j], top[i + 1][j + 1], top[i][j + 1]))
            bm.faces.new((bot[i][j], bot[i][j + 1], bot[i + 1][j + 1], bot[i + 1][j]))
    rim = ([(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] +
           [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)])
    for k, (i, j) in enumerate(rim):
        i2, j2 = rim[(k + 1) % len(rim)]
        bm.faces.new((top[i][j], bot[i][j], bot[i2][j2], top[i2][j2]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return P.mesh_object("pouch", bm)


def sling():
    """Leather Roll (tawed) pouch on two Fiber Bundle cords, a
    stream-rounded basalt stone in the pouch."""
    _reset()
    parts = []
    loop = P.torus("loop", (0, 0, 0), 0.012, 0.0028, 'Y', 24, 8)
    parts.append(part(loop, "cord", smooth=60))
    for sgn in (-1, 1):
        pts = [(0.0, 0, -0.012), (sgn * 0.008, 0.0, -0.15), (sgn * 0.02, 0.0, -0.3), (sgn * 0.031, 0, -0.41),
               (sgn * 0.0325, 0, -0.424)]      # threaded through the pouch tab
        parts.append(part(P.tube_path("cord", pts, 0.0025, 8), "cord", smooth=60))
    parts.append(part(_sling_cradle(), "tawed", smooth=40))
    stone = P.lathe("stone", [(-0.02, 0), (-0.016, 0.014), (0.0, 0.019), (0.016, 0.014), (0.02, 0)], 16, axis='X')
    stone.location = (0, 0, -0.459)
    parts.append(part(stone, "basalt_pebble", smooth=60))
    return finish("SM_WPN_SLING", parts, res=1024)


# ─── Shields (face toward +X, grip at origin behind) ────────────────

def wood_shield():
    _reset()
    R = 0.31
    disk = P.lathe("disk", [(0.02, 0), (0.02, R), (0.034, R), (0.04, 0.0)], 64, axis='X')
    for k in range(-2, 3):   # plank seams
        P.boolean_cut(disk, P.box("seam", (0.037, k * 0.1, 0), (0.012, 0.003, 0.8)))
    parts = [part(disk, "glassbark_z", smooth=30)]     # Glassbark planks, grain vertical
    parts.append(part(P.torus("rim", (0.027, 0, 0), R, 0.007, 'X', 64, 10), "cord", smooth=60))
    parts.append(lathe_x("boss", [(0, 0.085), (0.01, 0.085), (0.012, 0.075), (0.04, 0.05), (0.052, 0.0)],
                         "iron", x0=0.036, segs=40))
    for k in range(8):
        a = k * math.pi / 4
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.006, location=(0.046, math.cos(a) * 0.078, math.sin(a) * 0.078),
                                             segments=10, ring_count=6)
        parts.append(part(bpy.context.active_object, "iron", smooth=60))
    parts.append(part(P.cylinder_between("handle", (0.0, -0.06, 0), (0.0, 0.06, 0), 0.014, 16), "glassbark_y",
                      smooth=60))
    for y in (-0.065, 0.065):
        parts.append(part(P.box("cleat", (0.01, y, 0), (0.022, 0.014, 0.03)), "glassbark_y", 0.003))
    return finish("SM_WPN_WOOD_SHIELD", parts, kind="shield")


def _plate_yz(name, w, h, corner, thick, x0=0.0, bend=0.0, n=24):
    """Rounded-rectangle plate in the YZ plane (curved around Z by
    bend: x = -bend * y^2), front at x0, thickness along -X."""
    secs = []
    for i in range(n + 1):
        z = -h / 2 + h * i / n
        dz = max(0.0, abs(z) - (h / 2 - corner))
        half = w / 2 - (corner - math.sqrt(max(0.0, corner ** 2 - dz ** 2)))
        half = max(half, 0.002)
        ys = [-half + 2 * half * k / 10 for k in range(11)]
        front = [(x0 - bend * y * y, y) for y in ys]
        back = [(x0 - thick - bend * y * y, y) for y in reversed(ys)]
        secs.append((z, front + back))
    return P.loft(name, secs, axis='Z')


def scrap_shield():
    _reset()
    base = _plate_yz("base", 0.56, 0.76, 0.06, 0.004, x0=0.06, bend=0.25)
    parts = [part(base, "corrugated", smooth=30)]
    patch = _plate_yz("patch", 0.3, 0.26, 0.02, 0.003, x0=0.064, bend=0.25)
    patch.location = (0.0, 0.0, 0.14)
    parts.append(part(patch, "painted", smooth=30))
    for z in (-0.24, 0.0, 0.24):
        strap = _plate_yz("strap", 0.56, 0.035, 0.005, 0.003, x0=0.064, bend=0.25)
        strap.location.z = z
        parts.append(part(strap, "rust", smooth=30))
        for y in (-0.24, -0.08, 0.08, 0.24):
            bpy.ops.mesh.primitive_uv_sphere_add(radius=0.0045, location=(0.066 - 0.25 * y * y, y, z),
                                                 segments=10, ring_count=6)
            parts.append(part(bpy.context.active_object, "rust", smooth=60))
    parts.append(part(P.cylinder_between("handle", (0.0, 0, -0.07), (0.0, 0, 0.07), 0.013, 16), "rust", smooth=60))
    for z in (-0.075, 0.075):
        parts.append(part(P.cylinder_between("standoff", (0.0, 0, z), (0.056, 0, z), 0.008, 12), "rust", smooth=60))
    parts.append(part(P.box("arm_strap", (0.045, -0.12, 0.0), (0.012, 0.03, 0.16)), "tawed", 0.002))
    return finish("SM_WPN_SCRAP_SHIELD", parts, kind="shield")


def riot_shield(plasma=False):
    _reset()
    body_kind = "hardlight" if plasma else "polymer"
    plate = _plate_yz("plate", 0.52, 0.92, 0.05, 0.01 if not plasma else 0.006, x0=0.08, bend=0.3)
    if not plasma:
        P.boolean_cut(plate, P.box("port", (0.08, 0, 0.3), (0.1, 0.24, 0.07)))
    parts = [part(plate, body_kind, smooth=30)]
    if not plasma:
        parts.append(part(P.box("viewport", (0.074, 0, 0.3), (0.012, 0.25, 0.075)), "glass_dark", 0.002))
        edge = []
        for z in (-0.46, 0.46):
            edge.append(part(P.cylinder_between("edge", (0.075 - 0.3 * 0.0676, -0.26, z), (0.075, 0, z), 0.007, 10),
                             "rubber", smooth=60))
            edge.append(part(P.cylinder_between("edge", (0.075, 0, z), (0.075 - 0.3 * 0.0676, 0.26, z), 0.007, 10),
                             "rubber", smooth=60))
        parts += edge
    else:
        # Emitter frame: alloy rails along both long edges + base emitter
        for y in (-0.26, 0.26):
            parts.append(part(P.cylinder_between("rail", (0.08 - 0.3 * y * y, y, -0.44), (0.08 - 0.3 * y * y, y, 0.44),
                                                 0.009, 12), "alloy", smooth=50))
        parts.append(part(P.box("emitter", (0.03, 0, -0.05), (0.05, 0.08, 0.16)), "alloy", 0.008, 3))
        parts.append(part(P.box("emitter_glow", (0.056, 0, -0.05), (0.004, 0.05, 0.12)), "hardlight", 0.001))
    parts.append(part(P.cylinder_between("handle", (0.0, 0, -0.06), (0.0, 0, 0.06), 0.014, 16), "rubber", smooth=60))
    for z in (-0.07, 0.07):
        parts.append(part(P.box("mount", (0.035, 0, z), (0.07, 0.03, 0.02)), "dark_iron" if not plasma else "alloy",
                          0.003))
    parts.append(part(P.box("arm_pad", (0.06, -0.12, 0.0), (0.02, 0.06, 0.14)), "polymer", 0.006, 3))
    name = "SM_WPN_PLASMA_SHIELD" if plasma else "SM_WPN_RIOT_SHIELD"
    return finish(name, parts, kind="shield")


# ─── Hand tools (modelled tiers, DT_Recipes ladder) ─────────────────

# tier: (haft, head, lashing). WPN_* = Scrap Metal on a Glassbark haft
# with Fiber Bundle; EQP T1 = Scrap Metal + Velvetspine Plank + Binding
# Rope (+ screw); T2 = Magnet Ingot (bloom iron) + Velvetspine + Sinew x2
# over a bracket set (langets); T3 = Magnet Ingot body with a sawn and
# lapped Blackglass bit clamped by screws, polished (sap-silica varnish)
# Velvetspine.
_TOOL = {
    "wpn": ("glassbark", "iron", "cord"),
    "t1": ("velvetspine", "iron", "cord"),
    "t2": ("velvetspine", "bloom_iron", "sinew"),
    "t3": ("velvetspine_varnish", "bloom_iron", "sinew"),
}


def _langets(x0, x1, r, ys, kind):
    """Bracket-set langets: two iron straps down the haft cheeks (+-Y)."""
    out = []
    for s in (-1, 1):
        o = P.box("langet", ((x0 + x1) / 2, s * (r * ys + 0.0011), 0.0), (x1 - x0, 0.0022, r * 0.85))
        out.append(part(o, kind, 0.0008, 1))
        for x in (x0 + 0.012, x1 - 0.012):
            out.append(part(P.cylinder_between("rivet", (x, s * (r * ys + 0.0022), 0.0),
                                               (x, s * (r * ys + 0.0032), 0.0), 0.0022, 10), kind, smooth=50))
    return out


def _screw(p, axis, kind="dark_iron", r=0.0028, sign=1.0):
    """Screw head sitting on a face: a short cylinder from p outward
    along +-axis."""
    q = list(p)
    q["XYZ".index(axis)] += 0.0015 * sign
    o = P.cylinder_between("screw", p, tuple(q), r, 12)
    return part(o, kind, 0.0005, 1, smooth=40)


def hatchet(name, tier, folder):
    hk, head, lk = _TOOL[tier]
    _reset()
    xe, sc, ys = 0.325, 0.68, 0.74
    parts = [haft(-0.09, 0.355, 0.0155, 0.0138, kind=hk, bend=0.006, yscale=ys)]
    parts.append(axe_head(xe, head, scale=sc, beard=(tier != "t3"), seed=len(name)))
    # forged eye: the head wraps the haft (a small hatchet's cheeks are
    # thinner than the haft)
    hw = 0.035 * sc
    parts.append(lathe_x("eye", [(0, 0), (0, 0.0176), (0.004, 0.0186), (2 * hw - 0.004, 0.0186), (2 * hw, 0.0176),
                                 (2 * hw, 0)], head, x0=xe - hw, yscale=ys + 0.12))
    parts.append(part(P.box("wedge", (0.356, 0, 0.0), (0.004, 0.0025, 0.02)),
                      "bloom_iron" if head == "bloom_iron" else "dark_iron", 0.0005))
    r = 0.0141
    if tier in ("wpn", "t1"):
        parts.append(lash(0.268, 0.296, r + 0.0018, lk, cord=0.0018, yscale=ys))
        if tier == "t1":
            parts.append(_screw((0.358, 0.0, 0.006), 'X'))
    else:
        parts += _langets(0.205, 0.3, r, ys, head)
        ysl = (r * ys + 0.0024) / (r + 0.0019)
        for x0, x1 in ((0.222, 0.246), (0.262, 0.286)):
            parts.append(lash(x0, x1, r + 0.0019, lk, cord=0.0017, yscale=ysl))
    if tier == "t3":
        half, ze = 0.07 * sc, -0.155 * sc
        out = [(xe - half * 0.92, -0.085), (xe + half * 0.92, -0.085), (xe + half, ze - 0.004 + 0.012),
               (xe + half * 0.6, ze - 0.004), (xe, ze - 0.007), (xe - half * 0.6, ze - 0.004),
               (xe - half, ze - 0.004 + 0.012)]

        def th(x, z):
            zedge = ze - 0.007 + 0.019 * ((x - xe) / half) ** 2
            return min(0.0062, 0.0008 + 0.3 * max(0.0, z - zedge))
        parts.append(part(P.profile_slab("bit", out, th, cuts=3), "blackglass", 0.0004, 1, smooth=25))
        for x in (xe - 0.022, xe + 0.022):
            for s in (-1, 1):
                parts.append(_screw((x, s * 0.0031, -0.091), 'Y', kind="steel", r=0.0024, sign=s))
        parts.append(lathe_x("ferrule", [(0, 0), (0, 0.0162), (0.022, 0.0162), (0.022, 0)], "bloom_iron",
                             x0=-0.092, yscale=ys))
    return finish(name, parts, folder=folder)


def pick(name, tier, folder, length=0.9):
    hk, head, lk = _TOOL[tier]
    _reset()
    x1 = length - 0.25
    ys = 0.8
    parts = [haft(-0.25, x1, 0.017, 0.019, kind=hk, bend=0.0, yscale=ys)]
    # Forged head across Z: pointed pick (+Z) and chisel adze (-Z)
    secs = []
    n = 16
    for i in range(n + 1):
        u = i / n
        z = -0.28 + 0.56 * u
        a = abs(z) / 0.28
        h = 0.016 * (1 - 0.8 * a ** 1.2) + 0.002
        w = 0.014 * (1 - 0.85 * a) + 0.0015 if z > 0 else 0.016 * (1 - 0.2 * a) + 0.004
        xo = x1 - 0.05 - 0.05 * a ** 2
        secs.append((z, [(xo + h, -w), (xo + h, w), (xo - h, w), (xo - h, -w)]))
    parts.append(part(P.loft("head", secs, axis='Z'), head, 0.002, 2, smooth=35))
    parts.append(part(P.box("eye", (x1 - 0.05, 0, 0), (0.06, 0.04, 0.05)), head, 0.006, 3))
    r = 0.0188
    if tier in ("wpn", "t1"):
        parts.append(lash(x1 - 0.13, x1 - 0.095, r + 0.0018, lk, cord=0.0019, yscale=ys))
    else:
        parts += _langets(x1 - 0.2, x1 - 0.075, r, ys, head)
        ysl = (r * ys + 0.0024) / (r + 0.0019)
        for xa, xb in ((x1 - 0.185, x1 - 0.16), (x1 - 0.125, x1 - 0.1)):
            parts.append(lash(xa, xb, r + 0.0019, lk, cord=0.0017, yscale=ysl))
    if tier == "wpn":
        parts.append(lash(-0.24, -0.09, 0.0205, "cord", cord=0.0017, yscale=ys))
    if tier == "t3":
        # lapped Blackglass chisel bit capping the adze, clamped by screws
        xo = x1 - 0.05 - 0.05 * (0.27 / 0.28) ** 2
        out = [(xo - 0.0062, -0.268), (xo + 0.0062, -0.268), (xo + 0.0062, -0.284), (xo + 0.0, -0.297),
               (xo - 0.0062, -0.284)]
        bit = P.profile_slab("bit", [(a, b) for a, b in out], lambda x, z: 0.04, cuts=2)
        parts.append(part(bit, "blackglass", 0.0008, 1, smooth=25))
        for y in (-0.011, 0.011):
            parts.append(_screw((xo + 0.0062, y, -0.276), 'X', kind="steel", r=0.0022))
        parts.append(lathe_x("ferrule", [(0, 0), (0, 0.0205), (0.025, 0.0205), (0.025, 0)], "bloom_iron",
                             x0=-0.253, yscale=ys))
    return finish(name, parts, folder=folder)


# ─── Scanned tools (Poly Haven) ─────────────────────────────────────

# Axis maps from the scans' Blender frame (handle along +Z, head up):
#   axe / machete: edge at -Y  ->  X'=Z, Y'=X, Z'=Y
#   pick:          head along X -> X'=Z, Y'=-Y, Z'=X
_AXE_MAP = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
_PICK_MAP = Matrix(((0, 0, 1, 0), (0, -1, 0, 0), (1, 0, 0, 0), (0, 0, 0, 1)))


def scanned(mesh_name, asset, axis_map, grip_from_butt, folder, flip_edge=False):
    _reset()
    objs = G._import_gltf(P.polyhaven_model(asset, "2k"))
    meshes = [o for o in objs.values() if o.type == 'MESH']
    for o in meshes:
        o.select_set(False)
    obj = P.join(meshes, mesh_name) if len(meshes) > 1 else meshes[0]
    obj.name = mesh_name
    P.apply_all(obj)
    m = axis_map
    if flip_edge:   # rotate 180 about X so the edge faces -Z
        m = Matrix.Rotation(math.pi, 4, 'X') @ m
    obj.data.transform(m)
    obj.data.update()
    xs = [v.co.x for v in obj.data.vertices]
    xg = min(xs) + grip_from_butt
    grip = G._centroid(obj, lambda p: abs(p.x - xg) < 0.015)
    P.set_origin(obj, grip)
    if os.environ.get("QR_PREVIEW_ONLY"):     # look-dev: never write FBX, textures or the manifest
        if PREVIEW_DIR:
            view = tuple(float(v) for v in os.environ.get("QR_PREVIEW_VIEW", "0,-1,0").split(","))
            P.render_preview([obj], os.path.join(PREVIEW_DIR, mesh_name + ".png"), view=view, samples=24)
        return None
    slots = P.export_scan_textures(obj, mesh_name, folder, max_res=2048)
    rec = P.finish_static(obj, mesh_name, folder, slots,
                          f"Poly Haven '{asset}' (CC0)", [P.socket("Grip", (0, 0, 0))],
                          collision='hull', extra={"kind": "melee"})
    if PREVIEW_DIR:
        P.render_preview([obj], os.path.join(PREVIEW_DIR, mesh_name + ".png"))
    return rec


BUILDERS = {}
for _m in METALS:
    BUILDERS[f"WPN_{_m}_SWORD"] = (lambda m=_m: sword(m))
    BUILDERS[f"WPN_{_m}_AXE"] = (lambda m=_m: axe(m))
    BUILDERS[f"WPN_{_m}_SPEAR"] = (lambda m=_m: spear(m))
BUILDERS.update({
    "WPN_DAGGER": dagger,
    "WPN_BONE_KNIFE": bone_knife,
    "WPN_STONE_AXE": stone_axe,
    "WPN_STONE_SPEAR": stone_spear,
    "WPN_WOOD_CLUB": wood_club,
    "WPN_KNUCKLE_DUSTER": knuckle_duster,
    "WPN_SHORTBOW": shortbow,
    "WPN_RECURVE_BOW": recurve_bow,
    "WPN_CROSSBOW": crossbow,
    "WPN_SLING": sling,
    "WPN_WOOD_SHIELD": wood_shield,
    "WPN_SCRAP_SHIELD": scrap_shield,
    "WPN_RIOT_SHIELD": lambda: riot_shield(False),
    "WPN_PLASMA_SHIELD": lambda: riot_shield(True),
    "WPN_MACHETE": lambda: scanned("SM_WPN_MACHETE", "machete", _AXE_MAP, 0.06, WPN),
    "WPN_HATCHET": lambda: hatchet("SM_WPN_HATCHET", "wpn", WPN),
    "WPN_PICKAXE": lambda: pick("SM_WPN_PICKAXE", "wpn", WPN),
    "EQP_HATCHET_T1": lambda: hatchet("SM_EQP_HATCHET_T1", "t1", TOOLS),
    "EQP_HATCHET_T2": lambda: hatchet("SM_EQP_HATCHET_T2", "t2", TOOLS),
    "EQP_HATCHET_T3": lambda: hatchet("SM_EQP_HATCHET_T3", "t3", TOOLS),
    "EQP_PICKAXE_T1": lambda: pick("SM_EQP_PICKAXE_T1", "t1", TOOLS),
    "EQP_PICKAXE_T2": lambda: pick("SM_EQP_PICKAXE_T2", "t2", TOOLS),
    "EQP_PICKAXE_T3": lambda: pick("SM_EQP_PICKAXE_T3", "t3", TOOLS),
})


def main(only=None):
    for wid, fn in BUILDERS.items():
        if only and wid not in only:
            continue
        print(f"[photoreal melee] {wid}")
        fn()


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    main(set(argv) or None)
