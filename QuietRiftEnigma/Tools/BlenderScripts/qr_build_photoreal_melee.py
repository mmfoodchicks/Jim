"""
Quiet Rift: Enigma -- photoreal melee, bows, shields and hand tools
(Blender 5.x headless).

Replaces the box-and-stick placeholders with real-size meshes that follow
the qr_pbr_pipeline contract (+X toward the business end, +Z up, origin
+ SOCKET_Grip where the hand closes; bows / crossbow add SOCKET_Muzzle at
the arrow rest / bolt tip; shields face +X).

Sources:
  Poly Haven CC0 photoscans (native UVs + maps):
    WPN_MACHETE          "machete"
    WPN_HATCHET          "wooden_axe_03"
    WPN_PICKAXE          "picke_dirty_01"
    EQP_HATCHET_T1/T2/T3 "wooden_axe" / "wooden_axe_02" / "hatchet"
    EQP_PICKAXE_T1       "picke_dirty_01"
  Modelled here with ambientCG CC0 scanned materials:
    WPN_<METAL>_SWORD/_AXE/_SPEAR for the seven planet metals
    WPN_DAGGER, WPN_BONE_KNIFE, WPN_STONE_AXE, WPN_STONE_SPEAR,
    WPN_WOOD_CLUB, WPN_KNUCKLE_DUSTER, WPN_SHORTBOW, WPN_RECURVE_BOW,
    WPN_CROSSBOW, WPN_SLING, WPN_WOOD_SHIELD, WPN_SCRAP_SHIELD,
    WPN_RIOT_SHIELD, WPN_PLASMA_SHIELD, EQP_PICKAXE_T2/T3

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
from mathutils import Matrix, Vector  # noqa: E402

WPN = "weapons_assets"
TOOLS = "items_handheld"
SRC = "qr_build_photoreal_melee.py"
PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")
G.PREVIEW_DIR = PREVIEW_DIR


# ─── Materials (ambientCG scans) ────────────────────────────────────

_M = {}


def mat(kind):
    if kind in _M:
        return _M[kind]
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
    elif kind == "obsidian":   # blackglass: knapped volcanic glass
        m = S("Blackglass", A("Rock035"), scale=9.0, tint=(0.09, 0.09, 0.1), rough=0.07, metal=0.0,
              normal_strength=0.35)
    elif kind == "frost":      # frostspark crystal: pale ice-blue
        m = S("Frostspark", A("Ice002"), scale=5.0, hue_sat_val=(0.5, 0.25, 1.25),
              tint=(0.72, 0.9, 1.05), rough=0.1, metal=0.0, normal_strength=0.4)
    elif kind == "amber":      # sparkstone: smoky amber energy crystal
        m = S("Sparkstone", A("Rock030"), scale=7.0, hue_sat_val=(0.5, 0.4, 2.2), tint=(1.0, 0.56, 0.16),
              rough=0.12, metal=0.0,
              normal_strength=0.35)
    elif kind == "flint":
        m = S("Flint", A("Rock030"), scale=8.0, tint=(0.82, 0.78, 0.72), rough_add=-0.15, metal=0.0)
    elif kind == "bone":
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
    elif kind == "sinew":
        m = S("Sinew", A("Rope001"), scale=50.0, tint=(0.62, 0.48, 0.34))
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


def lash(x0, x1, r, kind="sinew", z=0.0, turns=None, cord=0.0022, y=0.0):
    """Helical cord wrap around the X axis (bindings, grip wraps)."""
    turns = turns or max(3, int(abs(x1 - x0) / (cord * 2.1)))
    n = turns * 12
    pts = []
    for i in range(n + 1):
        u = i / n
        a = u * turns * 2 * math.pi
        pts.append((x0 + (x1 - x0) * u, y + math.cos(a) * r, z + math.sin(a) * r))
    o = P.tube_path("lash", pts, cord, 6)
    return part(o, kind, smooth=60)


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


def haft(x0, x1, r0, r1, kind="ash", bend=0.012, yscale=0.78, segs=16):
    """Slightly S-curved oval haft along X."""
    n = 14
    pts, radii = [], []
    for i in range(n + 1):
        u = i / n
        pts.append((x0 + (x1 - x0) * u, 0, bend * math.sin(u * math.pi * 1.6)))
        radii.append(r0 + (r1 - r0) * u + (0.003 if u < 0.06 else 0.0))   # swelled knob
    o = P.tube_path("haft", pts, r0, segs, radii=radii)
    o.scale = (1, yscale, 1)
    return part(o, kind, smooth=60)


# ─── Metal-tier blades ──────────────────────────────────────────────

METALS = {
    #  blade kind, fitting kind, grip kind, faceted?
    "FERRIC":     ("iron",     "dark_iron", "leather",      False),
    "BLACKGLASS": ("obsidian", "dark_iron", "leather_dark", True),
    "MAGNET":     ("magnet",   "magnet",    "leather_dark", False),
    "SUNWIRE":    ("copper",   "copper",    "leather",      False),
    "SPARKSTONE": ("amber",    "brass",     "leather",      True),
    "FROSTSPARK": ("frost",    "steel",     "leather_dark", True),
    "REMNANT":    ("alloy",    "alloy",     "polymer",      False),
}


def sword(metal):
    blade, fit, grip, facet = METALS[metal]
    _reset()
    parts = [blade_double(0.085, 0.74, 0.05, 0.0075, kind=blade, facet=facet, seed=len(metal))]
    # Crossguard: round bar with down-swept quillons + centre block
    guard = P.tube_path("guard", [(0.082, 0, 0.105), (0.076, 0, 0.06), (0.074, 0, 0.0),
                                  (0.076, 0, -0.06), (0.082, 0, -0.105)], 0.0075, 12,
                        radii=[0.006, 0.0075, 0.0085, 0.0075, 0.006])
    parts.append(part(guard, fit, smooth=50))
    parts.append(part(P.box("guard_block", (0.076, 0, 0), (0.02, 0.024, 0.04)), fit, 0.003, 2))
    # Grip: wrapped core + cord ridges, oval
    parts.append(lathe_x("grip", [(0, 0), (0, 0.0145), (0.15, 0.0155), (0.15, 0)], grip, x0=-0.08,
                         yscale=0.82, zscale=1.1))
    if metal == "SUNWIRE":
        parts.append(lash(-0.075, 0.06, 0.0158, "copper", cord=0.0012))
    else:
        for k in range(9):
            parts.append(P.torus("wrap", (-0.07 + k * 0.016, 0, 0), 0.0158, 0.0016, 'X', 32, 8))
            part(parts[-1], grip, smooth=60)
            parts[-1].scale = (1, 0.82, 1.1)
            P.apply_all(parts[-1])
    # Wheel pommel + peen
    parts.append(lathe_x("pommel", [(0, 0), (0, 0.016), (0.008, 0.026), (0.02, 0.026), (0.028, 0.016),
                                    (0.03, 0)], fit, x0=-0.11, yscale=0.62))
    if metal == "SPARKSTONE":   # the energy core set in the guard
        core = P.lathe("core", [(-0.012, 0), (-0.008, 0.009), (0.008, 0.009), (0.012, 0)], 6, axis='Y')
        core.location = (0.076, 0, 0)
        parts.append(part(core, "amber", flat=True))
    return finish(f"SM_WPN_{metal}_SWORD", parts)


def axe(metal):
    blade, fit, grip, facet = METALS[metal]
    _reset()
    parts = [haft(-0.08, 0.64, 0.0165, 0.0145)]
    parts.append(axe_head(0.57, blade, facet=facet, seed=len(metal) + 11))
    if facet:
        # Stone / crystal heads are set in a split haft and lashed.
        parts.append(lash(0.51, 0.545, 0.0165, "sinew"))
        parts.append(lash(0.6, 0.63, 0.016, "sinew"))
    else:
        parts.append(part(P.box("wedge", (0.645, 0, 0.0), (0.012, 0.004, 0.024)), fit, 0.001))
    # Leather grip wrap at the hand
    parts.append(lathe_x("grip", [(0, 0), (0, 0.0185), (0.13, 0.0182), (0.13, 0)], grip, x0=-0.06,
                         yscale=0.8))
    if metal == "SUNWIRE":
        parts.append(lash(0.1, 0.5, 0.0158, "copper", cord=0.0011, turns=40))
    return finish(f"SM_WPN_{metal}_AXE", parts)


def spear(metal):
    blade, fit, grip, facet = METALS[metal]
    _reset()
    parts = [P.cylinder_between("shaft", (-0.78, 0, 0), (1.14, 0, 0), 0.0145, 20, radius1=0.0135)]
    part(parts[0], "ash", smooth=60)
    parts.append(lathe_x("butt", [(0, 0), (0, 0.012), (0.004, 0.016), (0.05, 0.0155), (0.05, 0)],
                         fit, x0=-0.8))
    if facet:
        parts.append(leaf_head(1.12, 0.27, 0.058, 0.012, blade, facet=True, seed=len(metal)))
        parts.append(lash(1.08, 1.16, 0.0148, "sinew"))
    else:
        parts.append(lathe_x("socket", [(0, 0), (0, 0.0165), (0.09, 0.011), (0.105, 0.009), (0.105, 0)],
                             fit, x0=1.1))
        parts.append(leaf_head(1.19, 0.25, 0.052, 0.009, blade))
        parts.append(part(P.cylinder_between("rivet", (1.13, -0.018, 0), (1.13, 0.018, 0), 0.0025, 10),
                          fit, smooth=50))
    parts.append(lathe_x("grip", [(0, 0), (0, 0.0162), (0.22, 0.016), (0.22, 0)], grip, x0=-0.1))
    if metal == "SUNWIRE":
        parts.append(lash(0.2, 1.05, 0.0146, "copper", cord=0.0011, turns=60))
    return finish(f"SM_WPN_{metal}_SPEAR", parts)


# ─── Crude melee ────────────────────────────────────────────────────

def dagger():
    _reset()
    parts = [blade_double(0.055, 0.2, 0.036, 0.006, fuller=0.45, kind="steel")]
    parts.append(part(P.tube_path("guard", [(0.05, 0, 0.04), (0.047, 0, 0.0), (0.05, 0, -0.04)], 0.005, 10,
                                  radii=[0.0045, 0.006, 0.0045]), "brass", smooth=50))
    parts.append(lathe_x("grip", [(0, 0), (0, 0.0125), (0.05, 0.0138), (0.1, 0.0125), (0.1, 0)],
                         "leather_dark", x0=-0.052, yscale=0.8, zscale=1.1))
    parts.append(lathe_x("pommel", [(0, 0), (0, 0.012), (0.012, 0.016), (0.022, 0.0), ], "brass", x0=-0.072))
    return finish("SM_WPN_DAGGER", parts, res=1024)


def bone_knife():
    _reset()
    parts = [blade_single(0.05, 0.15, 0.03, 0.006, kind="bone")]
    parts.append(lathe_x("handle", [(0, 0), (0, 0.013), (0.1, 0.0125), (0.11, 0.009), (0.11, 0)], "bone",
                         x0=-0.06, yscale=0.85, zscale=1.15))
    parts.append(lash(-0.045, 0.045, 0.0138, "rope", cord=0.0018))
    return finish("SM_WPN_BONE_KNIFE", parts, res=1024)


def stone_axe():
    _reset()
    parts = [haft(-0.07, 0.48, 0.019, 0.022, kind="darkwood", bend=0.008, yscale=0.9)]
    head = P.profile_slab("flint_head", [(0.37, 0.04), (0.45, 0.045), (0.47, -0.01), (0.49, -0.08),
                                         (0.47, -0.135), (0.42, -0.15), (0.36, -0.13), (0.355, -0.07),
                                         (0.36, -0.01)],
                          lambda x, z: 0.0015 + 0.036 * max(0.0, min(1.0, (z + 0.145) / 0.18)) ** 1.5,
                          cuts=4, jitter=0.45, seed=21)
    parts.append(part(head, "flint", flat=True))
    for x0, x1 in ((0.34, 0.365), (0.475, 0.5)):
        parts.append(lash(x0, x1, 0.022, "sinew", cord=0.0025))
    return finish("SM_WPN_STONE_AXE", parts)


def stone_spear():
    _reset()
    parts = [P.cylinder_between("shaft", (-0.7, 0, 0), (1.05, 0, 0), 0.015, 16, radius1=0.013)]
    part(parts[0], "darkwood", smooth=60)
    parts.append(leaf_head(1.02, 0.2, 0.05, 0.013, "flint", facet=True, seed=33))
    parts.append(lash(0.98, 1.07, 0.0145, "sinew", cord=0.0024))
    return finish("SM_WPN_STONE_SPEAR", parts)


def wood_club():
    _reset()
    rnd = random.Random(9)
    prof = [(0, 0), (0, 0.017)]
    for i in range(1, 25):
        u = i / 24
        r = 0.017 + 0.03 * max(0.0, (u - 0.25) / 0.75) ** 1.3
        r += 0.003 * (rnd.random() - 0.5) * (u > 0.3)
        prof.append((u * 0.6, r))
    prof += [(0.61, 0.03), (0.615, 0)]
    club = P.lathe("club", [(a - 0.09, r) for a, r in prof], 24, axis='X')
    parts = [part(club, "darkwood", smooth=60)]
    for k in range(5):   # knots
        a = rnd.random() * 6.28
        x = 0.2 + rnd.random() * 0.25
        r = 0.017 + 0.03 * max(0.0, ((x + 0.09) / 0.6 - 0.25) / 0.75) ** 1.3
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.009, location=(x, math.cos(a) * r, math.sin(a) * r),
                                             segments=12, ring_count=8)
        k_obj = bpy.context.active_object
        k_obj.scale = (1.4, 1, 1)
        parts.append(part(k_obj, "darkwood", smooth=60))
    parts.append(lathe_x("grip", [(0, 0), (0, 0.0185), (0.12, 0.0185), (0.12, 0)], "leather", x0=-0.07))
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
    _reset()
    H = 0.62

    def xf(s):
        return -0.16 * s ** 1.8
    parts = _limbs(H, 0.05, xf, lambda s: 0.034 * (1 - 0.55 * s) + 0.006, lambda s: 0.016 * (1 - 0.45 * s),
                   "ash")
    parts.append(lathe_z("riser", [(0, 0), (0, 0.016), (0.03, 0.0175), (0.07, 0.0175), (0.1, 0.016),
                                   (0.1, 0)], "ash", x=0.0, z0=-0.05, xscale=1.0, yscale=1.2))
    parts.append(lathe_z("grip", [(0, 0), (0, 0.0192), (0.095, 0.0192), (0.095, 0)], "leather", z0=-0.06,
                         yscale=1.15))
    tip = xf(1.0)
    parts.append(part(P.cylinder_between("string", (tip + 0.004, 0, -H + 0.012), (tip + 0.004, 0, H - 0.012),
                                         0.0012, 8), "string", smooth=60))
    for sgn in (-1, 1):
        parts.append(lathe_z("nock", [(0, 0), (0, 0.006), (0.025, 0.004), (0.03, 0)], "bone",
                             x=tip, z0=(H - 0.03) if sgn > 0 else -H, segs=12))
    parts.append(part(P.box("rest", (0.0, 0.017, 0.045), (0.02, 0.006, 0.006)), "leather", 0.001))
    return finish("SM_WPN_SHORTBOW", parts, muzzle=(0.02, 0.0, 0.05), kind="bow")


def recurve_bow():
    _reset()
    H = 0.76

    def xf(s):
        return -0.13 * s ** 1.6 + 0.9 * max(0.0, s - 0.8) ** 2
    parts = _limbs(H, 0.2, xf, lambda s: 0.042 * (1 - 0.6 * s) + 0.008, lambda s: 0.012 * (1 - 0.4 * s),
                   "walnut")
    # Laminated riser with arrow shelf, sight window on the left
    riser = P.profile_extrude("riser", [(-0.02, -0.21), (0.03, -0.12), (0.035, -0.04), (0.04, 0.02),
                                        (0.01, 0.04), (0.012, 0.11), (0.035, 0.2), (-0.012, 0.21),
                                        (-0.03, 0.1), (-0.028, -0.05), (-0.03, -0.12)], 0.032)
    parts.append(part(riser, "darkwood", 0.006, 3))
    parts.append(lathe_z("grip", [(0, 0), (0, 0.0205), (0.085, 0.0205), (0.085, 0)], "leather_dark",
                         x=0.004, z0=-0.075, xscale=1.2, yscale=0.9))
    tip = xf(1.0)
    parts.append(part(P.cylinder_between("string", (tip - 0.004, 0, -H + 0.015), (tip - 0.004, 0, H - 0.015),
                                         0.0013, 8), "string", smooth=60))
    parts.append(part(P.box("rest", (0.012, 0.018, 0.045), (0.022, 0.006, 0.004)), "polymer", 0.001))
    return finish("SM_WPN_RECURVE_BOW", parts, muzzle=(0.02, 0.0, 0.05), kind="bow")


def crossbow():
    _reset()
    zb = 0.05
    stock = P.profile_extrude("stock", [(-0.38, zb - 0.1), (-0.38, zb + 0.02), (-0.2, zb + 0.022),
                                        (0.0, zb + 0.015), (0.34, zb + 0.012), (0.36, zb - 0.01),
                                        (0.34, zb - 0.028), (0.06, zb - 0.032), (0.04, zb - 0.045),
                                        (0.0, zb - 0.045), (-0.03, -0.075), (-0.06, -0.08),
                                        (-0.07, zb - 0.04), (-0.2, zb - 0.06)], 0.04)
    P.boolean_cut(stock, P.profile_extrude("hole", [(-0.03, zb - 0.06), (0.02, zb - 0.05), (-0.005, -0.05),
                                                    (-0.045, -0.06)], 0.08))
    parts = [part(stock, "walnut", 0.006, 3)]
    parts.append(part(P.box("rail", (0.12, 0, zb + 0.017), (0.48, 0.022, 0.008)), "dark_iron", 0.001))
    parts.append(part(P.box("buttpad", (-0.386, 0, zb - 0.04), (0.012, 0.042, 0.13)), "rubber", 0.003, 3))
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
                      "alloy", smooth=50))
    parts.append(lathe_x("bolt_tip", [(0, 0.0045), (0.025, 0.0055), (0.045, 0)], "steel", x0=0.40, z=zb + 0.026,
                         segs=4))
    for a in (90, 210, 330):
        v = P.profile_extrude("vane", [(0.045, 0), (0.1, 0), (0.1, 0.006), (0.07, 0.012)], 0.0008)
        v.rotation_euler.x = math.radians(a)
        v.location.z = zb + 0.026
        parts.append(part(v, "polymer", smooth=0))
    parts += G.trigger_group(-0.01, zb - 0.03)
    return finish("SM_WPN_CROSSBOW", parts, muzzle=(0.445, 0, zb + 0.026), kind="bow")


def sling():
    _reset()
    parts = []
    loop = P.torus("loop", (0, 0, 0), 0.012, 0.0028, 'Y', 24, 8)
    parts.append(part(loop, "rope", smooth=60))
    for sgn in (-1, 1):
        pts = [(0.0, 0, -0.012), (sgn * 0.008, 0.0, -0.15), (sgn * 0.02, 0.0, -0.3), (sgn * 0.03, 0, -0.42)]
        parts.append(part(P.tube_path("cord", pts, 0.0025, 8), "rope", smooth=60))
    pouch = P.profile_slab("pouch", [(-0.04, -0.42), (0.04, -0.42), (0.03, -0.47), (0.0, -0.485),
                                     (-0.03, -0.47)], lambda x, z: 0.004, cuts=3)
    pouch.rotation_euler.z = math.radians(90)
    P.apply_all(pouch)
    pouch.location.x = 0.0
    parts.append(part(pouch, "leather", smooth=40))
    stone = P.lathe("stone", [(-0.02, 0), (-0.016, 0.014), (0.0, 0.019), (0.016, 0.014), (0.02, 0)], 16, axis='X')
    stone.location = (0, 0, -0.46)
    parts.append(part(stone, "flint", smooth=60))
    return finish("SM_WPN_SLING", parts, res=1024)


# ─── Shields (face toward +X, grip at origin behind) ────────────────

def wood_shield():
    _reset()
    R = 0.31
    disk = P.lathe("disk", [(0.02, 0), (0.02, R), (0.034, R), (0.04, 0.0)], 64, axis='X')
    for k in range(-2, 3):   # plank seams
        P.boolean_cut(disk, P.box("seam", (0.037, k * 0.1, 0), (0.012, 0.003, 0.8)))
    parts = [part(disk, "walnut", smooth=30)]
    parts.append(part(P.torus("rim", (0.027, 0, 0), R, 0.007, 'X', 64, 10), "leather_dark", smooth=60))
    parts.append(lathe_x("boss", [(0, 0.085), (0.01, 0.085), (0.012, 0.075), (0.04, 0.05), (0.052, 0.0)],
                         "iron", x0=0.036, segs=40))
    for k in range(8):
        a = k * math.pi / 4
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.006, location=(0.046, math.cos(a) * 0.078, math.sin(a) * 0.078),
                                             segments=10, ring_count=6)
        parts.append(part(bpy.context.active_object, "iron", smooth=60))
    parts.append(part(P.cylinder_between("handle", (0.0, -0.06, 0), (0.0, 0.06, 0), 0.014, 16), "ash", smooth=60))
    for y in (-0.065, 0.065):
        parts.append(part(P.box("cleat", (0.01, y, 0), (0.022, 0.014, 0.03)), "ash", 0.003))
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
    parts.append(part(P.box("arm_strap", (0.045, -0.12, 0.0), (0.012, 0.03, 0.16)), "leather", 0.002))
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


# ─── Picks (modelled tiers) ─────────────────────────────────────────

def pick_modelled(name, handle_kind, head_kind, length=0.9):
    _reset()
    x1 = length - 0.25
    parts = [haft(-0.25, x1, 0.017, 0.019, kind=handle_kind, bend=0.0, yscale=0.8)]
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
    head = P.loft("head", secs, axis='Z')
    parts.append(part(head, head_kind, 0.002, 2, smooth=35))
    parts.append(part(P.box("eye", (x1 - 0.05, 0, 0), (0.06, 0.04, 0.05)), head_kind, 0.006, 3))
    if handle_kind == "polymer":   # fibreglass handle with rubber grip
        parts.append(lathe_x("grip", [(0, 0), (0, 0.0195), (0.2, 0.0195), (0.2, 0)], "rubber", x0=-0.24,
                             yscale=0.82))
    return finish(name, parts, folder=TOOLS)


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
    "WPN_HATCHET": lambda: scanned("SM_WPN_HATCHET", "wooden_axe_03", _AXE_MAP, 0.1, WPN),
    "WPN_PICKAXE": lambda: scanned("SM_WPN_PICKAXE", "picke_dirty_01", _PICK_MAP, 0.22, WPN),
    "EQP_HATCHET_T1": lambda: scanned("SM_EQP_HATCHET_T1", "wooden_axe", _AXE_MAP, 0.1, TOOLS),
    "EQP_HATCHET_T2": lambda: scanned("SM_EQP_HATCHET_T2", "wooden_axe_02", _AXE_MAP, 0.1, TOOLS),
    "EQP_HATCHET_T3": lambda: scanned("SM_EQP_HATCHET_T3", "hatchet", _AXE_MAP, 0.06, TOOLS),
    "EQP_PICKAXE_T1": lambda: scanned("SM_EQP_PICKAXE_T1", "picke_dirty_01", _PICK_MAP, 0.22, TOOLS),
    "EQP_PICKAXE_T2": lambda: pick_modelled("SM_EQP_PICKAXE_T2", "ash", "iron"),
    "EQP_PICKAXE_T3": lambda: pick_modelled("SM_EQP_PICKAXE_T3", "polymer", "steel"),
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
