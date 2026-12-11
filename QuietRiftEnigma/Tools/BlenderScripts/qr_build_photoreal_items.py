"""
Quiet Rift: Enigma -- photoreal items, food, clothing, rigs and packs
(Blender 5.x headless).

Replaces the identical-black-box placeholders in items_handheld,
food_assets, cosmetic_clothing and rigs_packs with real-size meshes:
  * Poly Haven CC0 photoscans where a real object matches (spray cans,
    bottles, tins, pliers multi-tool, gas mask, ammo can, ration cans,
    Remnant instrument, circuit board).
  * Everything else modelled here from archetypes (folded garments,
    footwear pairs, plate carriers, chest rigs, backpacks, sacks,
    pouches, gun components, consumables, meat cuts, bowls of food)
    with scanned fabric / leather / metal / wood textures (Poly Haven,
    ambientCG -- all CC0) or baked procedural shading where no scan
    exists (meat, porridge, native flora).
  * Gear made from the planet's own stock takes the native finishes from
    qr_rift_materials (PLANET_MATERIALS_SCIENCE.md): alum-tawed and boiled
    leather, rawhide, sinew, fibre cord / weave, Glassbark, Velvetspine,
    Slagroot and Asterbark wood, wax, resin; native flora follows the
    flora cards (Lattice Bulb, Mawcap, Nullmint). No fur anywhere.
Each mesh bakes to one BC / N / ORM atlas (or keeps the scan's own maps)
and lands in the manifest for qr_apply_pbr_manifest.py.

Run headless (regenerate_all_fbx.bat runs it after the old generators):
    blender --background --python qr_build_photoreal_items.py
    blender --background --python qr_build_photoreal_items.py -- FOD_RAW_MEAT
Env: QR_PREVIEW_DIR, QR_PREVIEW_ONLY, QR_PREVIEW_VIEW as for the guns.
"""

import bpy
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qr_pbr_pipeline as P  # noqa: E402
import qr_build_photoreal_guns as G  # noqa: E402
import qr_build_photoreal_melee as ML  # noqa: E402
import qr_build_photoreal_ammo_att as AM  # noqa: E402
import qr_rift_materials as RM  # noqa: E402
from mathutils import Vector  # noqa: E402

HAND = "items_handheld"
FOOD = "food_assets"
CLOTH = "cosmetic_clothing"
RIGS = "rigs_packs"
SRC = "qr_build_photoreal_items.py"
PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")
G.PREVIEW_DIR = PREVIEW_DIR

_M = {}


def _reset():
    P.reset_scene()
    _M.clear()
    ML._M.clear()
    AM._M.clear()
    RM.clear_cache()
    G._MATS.clear()


# ─── Materials ──────────────────────────────────────────────────────

def _proc(name, stops, scale=6.0, rough=0.5, bump=0.3, metal=0.0, stretch=(1, 1, 1), detail=6.0,
          spots=None, veins=None):
    """Baked-procedural material for surfaces no scan covers: noise ->
    colour ramp (stops = [(pos, rgb)]) + bump; spots = (rgb, threshold,
    scale) overlays a second noise mask; veins = (rgb, threshold, scale,
    distortion) overlays a thin wobbled Voronoi-edge network (meat marbling)."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = stretch
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nz = nt.nodes.new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value = scale
    nz.inputs["Detail"].default_value = detail
    nt.links.new(mp.outputs["Vector"], nz.inputs["Vector"])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = stops[0][0], (*stops[0][1], 1)
    els[1].position, els[1].color = stops[-1][0], (*stops[-1][1], 1)
    for pos, rgb in stops[1:-1]:
        e = els.new(pos)
        e.color = (*rgb, 1)
    nt.links.new(nz.outputs["Fac"], ramp.inputs["Fac"])
    col = ramp.outputs["Color"]
    if spots:
        rgb, thr, sc = spots
        n2 = nt.nodes.new("ShaderNodeTexNoise")
        n2.inputs["Scale"].default_value = sc
        nt.links.new(mp.outputs["Vector"], n2.inputs["Vector"])
        r2 = nt.nodes.new("ShaderNodeValToRGB")
        r2.color_ramp.elements[0].position = thr
        r2.color_ramp.elements[1].position = thr + 0.04
        nt.links.new(n2.outputs["Fac"], r2.inputs["Fac"])
        mx = nt.nodes.new("ShaderNodeMix")
        mx.data_type = 'RGBA'
        nt.links.new(r2.outputs["Color"], mx.inputs["Factor"])
        nt.links.new(col, mx.inputs[6])
        mx.inputs[7].default_value = (*rgb, 1)
        col = mx.outputs[2]
    if veins:
        # marbling = Voronoi cell edges (a sparse, connected network that
        # cannot flood a region the way noise iso-lines did), coords
        # wobbled by noise so the network reads organic, not cellular.
        rgb, width, sc, dist = veins
        n3 = nt.nodes.new("ShaderNodeTexNoise")
        n3.inputs["Scale"].default_value = sc * 0.5
        n3.inputs["Detail"].default_value = 3.0
        nt.links.new(mp.outputs["Vector"], n3.inputs["Vector"])
        off = nt.nodes.new("ShaderNodeVectorMath")
        off.operation = 'SUBTRACT'
        nt.links.new(n3.outputs["Color"], off.inputs[0])
        off.inputs[1].default_value = (0.5, 0.5, 0.5)
        scl = nt.nodes.new("ShaderNodeVectorMath")
        scl.operation = 'SCALE'
        nt.links.new(off.outputs[0], scl.inputs[0])
        scl.inputs["Scale"].default_value = dist / sc
        add = nt.nodes.new("ShaderNodeVectorMath")
        add.operation = 'ADD'
        nt.links.new(mp.outputs["Vector"], add.inputs[0])
        nt.links.new(scl.outputs[0], add.inputs[1])
        vo = nt.nodes.new("ShaderNodeTexVoronoi")
        vo.feature = 'DISTANCE_TO_EDGE'
        vo.inputs["Scale"].default_value = sc
        nt.links.new(add.outputs[0], vo.inputs["Vector"])
        mr = nt.nodes.new("ShaderNodeMapRange")
        mr.inputs["From Min"].default_value = width * 0.4
        mr.inputs["From Max"].default_value = width
        mr.inputs["To Min"].default_value = 1.0
        mr.inputs["To Max"].default_value = 0.0
        nt.links.new(vo.outputs["Distance"], mr.inputs["Value"])
        mv = nt.nodes.new("ShaderNodeMix")
        mv.data_type = 'RGBA'
        nt.links.new(mr.outputs["Result"], mv.inputs["Factor"])
        nt.links.new(col, mv.inputs[6])
        mv.inputs[7].default_value = (*rgb, 1)
        col = mv.outputs[2]
    nt.links.new(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if bump:
        bp = nt.nodes.new("ShaderNodeBump")
        bp.inputs["Strength"].default_value = bump
        bp.inputs["Distance"].default_value = 0.002
        nt.links.new(nz.outputs["Fac"], bp.inputs["Height"])
        nt.links.new(bp.outputs["Normal"], b.inputs["Normal"])
    return m


def _scan_mean(path):
    """Mean albedo (linear, per channel) of a colour map."""
    import numpy as np
    img = bpy.data.images.load(path, check_existing=True)
    px = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(px)
    rgb = px.reshape(-1, 4)[:, :3]
    if img.colorspace_settings.name.lower().startswith("srgb"):
        rgb = np.power(np.clip(rgb, 0, 1), 2.2)
    return [float(c) for c in rgb.mean(axis=0)]


def _dyed(name, maps, scale, srgb, rough_add=0.0):
    """A scanned surface re-dyed to an sRGB colour: the scan is greyed,
    its brightness normalised (so the scan's own hue -- blue linen, pink
    jersey -- never leaks), then multiplied by the dye. Keeps every
    weave / grain variation, only the colour comes from the dye."""
    grey = max(_scan_mean(maps["diff"]))
    v = 0.8 / max(grey, 1e-3)
    tint = tuple((c ** 2.2) / 0.8 for c in srgb)
    return P.scan_material(name, maps, scale=scale, hue_sat_val=(0.5, 0.0, v), tint=tint, metal=0.0,
                           rough_add=rough_add)


def _native_item(kind):
    """Planet-native finishes for gear and food (qr_rift_materials,
    PLANET_MATERIALS_SCIENCE.md; food palettes from the flora cards).
    None for every other kind."""
    if kind in ("tawed", "boiled", "rawhide", "cord", "fiberweave", "wax"):
        return {"tawed": RM.tawed_leather, "boiled": RM.boiled_leather, "rawhide": RM.rawhide,
                "cord": RM.fibre_cord, "fiberweave": RM.fibre_weave, "wax": RM.wax}[kind]()
    if kind == "fur":           # there is no fur on the Rift: the hair side is pebble-grain hide
        return RM.pebble_hide("Hide", tint=(0.46, 0.42, 0.36))
    if kind == "hide":          # scraped, dried flesh side
        return RM.rawhide("Flesh", tint=(0.74, 0.6, 0.42))
    if kind == "resin_leather":  # tawed leather hardened and sealed with hot resin
        m = RM.boiled_leather("Resined", tint=(0.4, 0.23, 0.08))
        return RM.glaze(m, (0.85, 0.07), ior=1.54)
    if kind == "grit_wax":      # Abrasive Pad: Clear Grit bound in Wax Clump
        return RM.sinter_sand("Pad", grade="clear", binder=(0.82, 0.75, 0.56))
    if kind == "slagroot":      # turned rootwood bowls and spoons
        return RM.native_wood("slagroot", "Bowl", axis='Y', pith=(0.04, 0.09))
    if kind == "asterbark_z":
        return RM.native_wood("asterbark", "Z", axis='Z', pith=(0.03, 0.02))
    if kind == "velvetspine_z":
        return RM.native_wood("velvetspine", "Z", axis='Z', pith=(0.02, 0.015))
    if kind == "lattice_skin":  # Lattice Bulb: frosted glass-white skin with smoky-grey haze
        m = _proc("LatticeSkin", [(0.25, (0.3, 0.315, 0.325)), (0.5, (0.52, 0.53, 0.535)),
                                  (0.8, (0.7, 0.71, 0.705))], scale=9.0, rough=0.45, bump=0.15)
        RM.glaze(m, (0.6, 0.12))
        return RM.sparkle(m, cell_m=0.0018, density=0.08, gloss=0.3, strength=0.15)
    if kind == "lattice_rib":   # black internal ribbing seen through the frosted skin: charcoal, softened
        m = _proc("LatticeRib", [(0.25, (0.025, 0.027, 0.029)), (0.5, (0.05, 0.053, 0.056)),
                                 (0.8, (0.11, 0.115, 0.12))], scale=55.0, rough=0.45, bump=0.08, detail=4.0,
                  stretch=(1, 1, 2))   # canon "black ribbing", softened by the frosted skin above it
        return RM.glaze(m, (0.6, 0.12))
    if kind == "lattice_flesh":  # cut bulb wall: pale starchy, faintly grey-translucent
        return _proc("LatticeFlesh", [(0.3, (0.55, 0.53, 0.45)), (0.7, (0.68, 0.66, 0.57))], scale=14.0, rough=0.42,
                     bump=0.15)
    if kind == "lattice_root":
        return _proc("LatticeRoot", [(0.3, (0.05, 0.045, 0.04)), (0.7, (0.12, 0.105, 0.09))], scale=30.0, rough=0.7,
                     bump=0.6, stretch=(1, 1, 6))
    if kind == "mawcap_top":    # rot green, mottled
        m = _proc("MawcapTop", [(0.2, (0.035, 0.045, 0.02)), (0.5, (0.09, 0.11, 0.045)),
                                (0.85, (0.17, 0.18, 0.09))], scale=14.0, rough=0.5, bump=0.8, detail=8.0,
                  spots=((0.1, 0.06, 0.07), 0.6, 7.0))
        return RM.glaze(m, (0.35, 0.22))
    if kind == "mawcap_lip":    # fleshy beige, wet
        m = _proc("MawcapLip", [(0.3, (0.42, 0.3, 0.21)), (0.7, (0.6, 0.46, 0.33))], scale=18.0, rough=0.32,
                  bump=0.3, stretch=(1, 1, 4))
        return RM.glaze(m, (0.9, 0.08), ior=1.36)
    if kind == "mawcap_under":  # bruised purple underside
        return _proc("MawcapUnder", [(0.25, (0.07, 0.025, 0.07)), (0.55, (0.17, 0.065, 0.14)),
                                     (0.85, (0.3, 0.15, 0.24))], scale=12.0, rough=0.5, bump=0.6)
    if kind == "mawcap_stalk":  # thick fleshy stalk, cut
        return _proc("MawcapStalk", [(0.3, (0.36, 0.3, 0.21)), (0.7, (0.52, 0.44, 0.32))], scale=20.0, rough=0.55,
                     bump=0.4, stretch=(1, 1, 6))
    if kind == "moss":          # Nullmint bed: black moss
        return _proc("BlackMoss", [(0.3, (0.01, 0.012, 0.009)), (0.7, (0.035, 0.04, 0.028))], scale=140.0, rough=0.9,
                     bump=1.0, detail=10.0)
    if kind == "mint_node":     # grey pebble nodules ("pebble-like"); the mint colour is only the vapour
        m = _proc("NullmintNode", [(0.25, (0.06, 0.064, 0.062)), (0.55, (0.11, 0.115, 0.11)),
                                   (0.8, (0.17, 0.175, 0.168))], scale=60.0, rough=0.78, bump=0.9, detail=8.0,
                  spots=((0.16, 0.21, 0.18), 0.72, 45.0))
        return RM.sparkle(m, cell_m=0.0012, density=0.05, gloss=0.4, strength=0.15)
    if kind == "gourd":         # Gourd Pouch: dried lignified rind, phytolith satin
        m = _proc("GourdRind", [(0.25, (0.2, 0.15, 0.085)), (0.55, (0.33, 0.26, 0.15)), (0.85, (0.43, 0.36, 0.22))],
                  scale=5.0, rough=0.42, bump=0.25, stretch=(1, 1, 5))
        RM.glaze(m, (0.55, 0.14))
        return RM.sparkle(m, cell_m=0.0018, density=0.04, gloss=0.4, strength=0.12)
    if kind == "rustcap":       # Rustcap Cap pieces in the stew
        return _proc("Rustcap", [(0.3, (0.17, 0.05, 0.018)), (0.7, (0.34, 0.12, 0.045))], scale=14.0, rough=0.45,
                     bump=0.3)
    return None


def mat(kind):
    if kind in _M:
        return _M[kind]
    m = _native_item(kind)
    if m is not None:
        _M[kind] = m
        return m
    S = P.scan_material
    PH = P.polyhaven_texture
    A = P.ambientcg
    fab = {   # kind: (polyhaven texture, scale, dye as sRGB or None = scan colour)
        "denim": ("denim_fabric", 8.0, None),
        "jersey_grey": ("cotton_jersey", 10.0, (0.5, 0.51, 0.53)),
        "jersey_white": ("cotton_jersey", 10.0, (0.88, 0.88, 0.86)),
        "jersey_black": ("cotton_jersey", 10.0, (0.13, 0.13, 0.14)),
        "jersey_navy": ("cotton_jersey", 10.0, (0.16, 0.2, 0.34)),
        "jersey_red": ("cotton_jersey", 10.0, (0.62, 0.13, 0.12)),
        "fleece_grey": ("knitted_fleece", 8.0, (0.48, 0.48, 0.49)),
        "fleece_olive": ("knitted_fleece", 8.0, (0.36, 0.37, 0.25)),
        "linen_olive": ("rough_linen", 8.0, (0.38, 0.39, 0.26)),
        "linen_khaki": ("rough_linen", 8.0, (0.66, 0.58, 0.43)),
        "linen_white": ("rough_linen", 8.0, (0.88, 0.87, 0.83)),
        "linen_blue": ("rough_linen", 8.0, (0.5, 0.62, 0.78)),
        "nylon_olive": ("rough_linen", 14.0, (0.3, 0.32, 0.21)),
        "nylon_coyote": ("rough_linen", 14.0, (0.52, 0.42, 0.29)),
        "nylon_black": ("rough_linen", 14.0, (0.12, 0.12, 0.13)),
        "nylon_grey": ("rough_linen", 14.0, (0.34, 0.35, 0.37)),
        "corduroy": ("ribbed_corduroy", 8.0, (0.55, 0.4, 0.26)),
        "hessian": ("hessian_230", 6.0, None),
        "waffle_white": ("waffle_pique_cotton", 10.0, (0.88, 0.88, 0.86)),
        "waffle_blue": ("waffle_pique_cotton", 10.0, (0.22, 0.34, 0.62)),
        "leather_brown": ("brown_leather", 6.0, None),
        "leather_black": ("brown_leather", 6.0, (0.18, 0.17, 0.17)),
        "terry": ("terry_cloth", 8.0, (0.84, 0.83, 0.79)),
    }
    if kind in fab:
        tex, sc, dye = fab[kind]
        if dye is None:
            m = S(kind, PH(tex, "1k"), scale=sc, metal=0.0)
        else:
            m = _dyed(kind, PH(tex, "1k"), sc, dye)
    elif kind == "sole":       # rubber outsole
        m = S("Sole", A("Rubber004"), scale=12.0, tint=(0.45, 0.45, 0.45))
    elif kind == "sole_white":
        m = _dyed("SoleWhite", A("Rubber004"), 12.0, (0.9, 0.9, 0.87), rough_add=0.1)
    elif kind == "webbing":
        m = _dyed("Webbing", A("Fabric030"), 30.0, (0.3, 0.31, 0.22))
    elif kind == "plastic_black":
        m = S("PlasticBlack", A("Plastic012B"), scale=8.0)
    elif kind == "plastic_white":
        m = _dyed("PlasticWhite", A("Plastic018B"), 8.0, (0.86, 0.86, 0.84))
    elif kind == "hdpe_red":   # moulded sled HDPE: smooth, faint flow marks, no scan tiling
        m = _proc("HDPERed", [(0.3, (0.42, 0.035, 0.02)), (0.7, (0.5, 0.05, 0.03))], scale=3.0, rough=0.42,
                  bump=0.05, stretch=(1, 4, 1))
    elif kind == "plastic_red":
        m = _dyed("PlasticRed", A("Plastic018B"), 8.0, (0.7, 0.12, 0.08))
    elif kind == "plastic_blue":
        m = _dyed("PlasticBlue", A("Plastic018B"), 8.0, (0.16, 0.36, 0.68))
    elif kind == "plastic_green":
        m = _dyed("PlasticGreen", A("Plastic018B"), 8.0, (0.25, 0.42, 0.22))
    elif kind == "foil":
        m = S("Foil", A("Metal050B"), scale=10.0, tint=(0.85, 0.85, 0.87), rough_add=-0.1)
    elif kind == "aluminum":
        m = S("Aluminum", A("Metal050B"), scale=8.0)
    elif kind == "glass":
        m = P.flat_material("ClearGlass", (0.72, 0.78, 0.76), rough=0.04, metal=0.0)
    elif kind == "sand":
        m = S("Sand", A("Ground054"), scale=6.0)
    elif kind == "scouring":
        m = _dyed("Scouring", A("Carpet016"), 10.0, (0.22, 0.42, 0.2))
    elif kind == "meat_raw":   # wet red muscle, fine marbling
        m = _proc("MeatRaw", [(0.3, (0.16, 0.012, 0.012)), (0.55, (0.3, 0.028, 0.026)), (0.8, (0.45, 0.07, 0.06))],
                  scale=9.0, rough=0.33, bump=0.2, stretch=(1, 3, 1), detail=8.0,
                  veins=((0.72, 0.6, 0.48), 0.035, 22.0, 2.5))
    elif kind == "meat_dark":  # dray: dark game meat, little fat
        m = _proc("MeatDark", [(0.3, (0.08, 0.008, 0.01)), (0.6, (0.18, 0.018, 0.02)), (0.85, (0.3, 0.04, 0.04))],
                  scale=9.0, rough=0.3, bump=0.2, stretch=(1, 3, 1), detail=8.0,
                  veins=((0.6, 0.5, 0.4), 0.025, 18.0, 2.5))
    elif kind == "meat_cooked":  # seared crust
        m = _proc("MeatCooked", [(0.3, (0.018, 0.007, 0.004)), (0.55, (0.08, 0.03, 0.011)), (0.8, (0.2, 0.09, 0.035))],
                  scale=25.0, rough=0.55, bump=1.0, detail=10.0)
    elif kind == "jerky":
        m = _proc("Jerky", [(0.3, (0.04, 0.01, 0.005)), (0.7, (0.13, 0.035, 0.015))], scale=10.0, rough=0.6,
                  bump=0.8, stretch=(1, 6, 6))
    elif kind == "fat":
        m = _proc("Fat", [(0.3, (0.7, 0.6, 0.47)), (0.8, (0.82, 0.74, 0.6))], scale=8.0, rough=0.4, bump=0.1)
    elif kind == "porridge":
        m = _proc("Porridge", [(0.3, (0.33, 0.25, 0.13)), (0.6, (0.45, 0.36, 0.2)), (0.85, (0.55, 0.45, 0.27))],
                  scale=40.0, rough=0.45, bump=0.8)
    elif kind == "reed_porridge":
        m = _proc("ReedPorridge", [(0.3, (0.18, 0.2, 0.08)), (0.7, (0.32, 0.32, 0.15))], scale=40.0, rough=0.45,
                  bump=0.8)
    elif kind == "stew":
        m = _proc("Stew", [(0.3, (0.1, 0.04, 0.015)), (0.7, (0.24, 0.1, 0.035))], scale=10.0, rough=0.3, bump=0.15)
    elif kind == "tuber_flesh":   # Lattice Bulb flesh chunks: pale, starchy (never sweet-potato orange)
        m = _proc("TuberFlesh", [(0.3, (0.52, 0.5, 0.42)), (0.7, (0.66, 0.64, 0.55))], scale=10.0, rough=0.4, bump=0.2)
    elif kind == "pod":
        m = _proc("AromaPod", [(0.3, (0.12, 0.3, 0.2)), (0.6, (0.25, 0.5, 0.32)), (0.85, (0.55, 0.35, 0.6))],
                  scale=7.0, rough=0.35, bump=0.4)
    elif kind == "pod_stalk":   # dried fibrous pedicel: plant tissue, not timber (no Earth woods)
        m = _proc("PodStalk", [(0.3, (0.15, 0.14, 0.075)), (0.7, (0.29, 0.26, 0.15))], scale=30.0, rough=0.62,
                  bump=0.3, stretch=(1, 25, 25))
    elif kind == "sinew_raw":
        m = _proc("SinewRaw", [(0.3, (0.72, 0.62, 0.48)), (0.7, (0.86, 0.78, 0.64))], scale=6.0, rough=0.5, bump=0.3,
                  stretch=(1, 20, 20))
    elif kind == "label_red":
        m = P.flat_material("LabelRed", (0.6, 0.06, 0.05), rough=0.55)
    elif kind == "label_yellow":
        m = P.flat_material("LabelYellow", (0.8, 0.6, 0.08), rough=0.55)
    elif kind == "duct":
        m = _dyed("Duct", A("Plastic018B"), 8.0, (0.55, 0.56, 0.58))
    elif kind in ("case", "nickel", "jacket", "lead", "primer", "hull_red", "card", "card_olive", "card_white",
                  "card_black", "tray"):
        m = AM.mat(kind)
    else:
        m = ML.mat(kind)
    _M[kind] = m
    return m


def part(obj, kind, bev=0.0, seg=2, angle=30, smooth=45, flat=False):
    if bev:
        P.bevel(obj, bev, seg, angle)
    P.apply_all(obj)
    if flat:
        P.shade_flat(obj)
    elif smooth:
        P.shade_smooth_auto(obj, smooth)
    P.assign(obj, mat(kind))
    return obj


def _lathe(name, prof, segs, axis, closed):
    """closed=True: the profile is a loop (tube walls, rings) -- revolve
    it uncapped and weld the seam instead of capping both ends."""
    if not closed:
        return P.lathe(name, prof, segs, axis=axis)
    import bmesh
    o = P.lathe(name, list(prof) + [prof[0]], segs, axis=axis, cap=False)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(o.data)
    bm.free()
    return o


def lathe_x(name, prof, kind, x0=0.0, y=0.0, z=0.0, segs=32, ys=1.0, zs=1.0, closed=False):
    o = _lathe(name, [(x0 + a, r) for a, r in prof], segs, 'X', closed)
    o.scale = (1, ys, zs)
    o.location = (0, y, z)
    return part(o, kind, smooth=50)


def lathe_z(name, prof, kind, x=0.0, y=0.0, z0=0.0, segs=32, xs=1.0, ys=1.0, closed=False):
    o = _lathe(name, [(z0 + a, r) for a, r in prof], segs, 'Z', closed)
    o.scale = (xs, ys, 1)
    o.location = (x, y, 0)
    return part(o, kind, smooth=50)


def soft_box(name, center, size, kind, bev=0.01, lump=0.0, seed=1, subdiv=2):
    """Rounded box, optionally subdivided + noise-displaced for soft goods."""
    o = P.box(name, center, size)
    P.bevel(o, bev, 4, 60)
    P.apply_all(o)
    if lump:
        m = o.modifiers.new("sub", 'SUBSURF')
        m.levels = subdiv
        P.apply_all(o)
        rnd = random.Random(seed)
        tex = bpy.data.textures.new(name + "_n", 'CLOUDS')
        tex.noise_scale = 0.08
        d = o.modifiers.new("disp", 'DISPLACE')
        d.texture = tex
        d.strength = lump
        d.mid_level = 0.5 + 0.05 * (rnd.random() - 0.5)
        P.apply_all(o)
    return part(o, kind, smooth=70)


def item(name, parts, folder=HAND, res=1024, grip=None, kind="item"):
    """Bake + export with the Grip socket at the item's bounds centre
    (or the given grip)."""
    parts = [p for p in parts if p is not None]
    if grip is None:
        mn, mx = P.bounds(parts)
        grip = tuple((mn + mx) / 2)
    return G.assemble(name, parts, grip=grip, res=res, folder=folder, kind=kind, source=SRC)


def scan_item(name, asset, folder=HAND, keep=None, drop_mats=(), rot=None, kind="item", crop_z=None, snap=()):
    """Poly Haven scan as-is (real scale); origin + Grip at bounds centre.
    crop_z drops every vertex below that height (e.g. a dangling hose);
    snap = [(point, normal)] bisects the scan and discards the +normal
    side of each plane (a broken-off fragment of a bigger object)."""
    _reset()
    objs = G._import_gltf(P.polyhaven_model(asset, "2k"))
    meshes = [o for o in objs.values() if o.type == 'MESH' and (keep is None or o.name in keep)]
    for o in objs.values():
        if o.type == 'MESH' and o not in meshes:
            bpy.data.objects.remove(o, do_unlink=True)
    obj = P.join(meshes, name) if len(meshes) > 1 else meshes[0]
    obj.name = name
    P.apply_all(obj)
    if drop_mats:
        import bmesh
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        idx = {i for i, s in enumerate(obj.material_slots) if s.material and s.material.name in drop_mats}
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index in idx], context='FACES')
        bm.to_mesh(obj.data)
        bm.free()
        for i in sorted(idx, reverse=True):
            obj.active_material_index = i
            P.set_active(obj)
            bpy.ops.object.material_slot_remove()
    if crop_z is not None:
        import bmesh
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < crop_z], context='VERTS')
        bm.to_mesh(obj.data)
        bm.free()
    if snap:
        import bmesh
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        for co, no in snap:
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=co, plane_no=no,
                                   clear_outer=True)
        bm.to_mesh(obj.data)
        bm.free()
    if rot:
        for ax, deg in rot:
            P.rotate(obj, ax, deg)
    mn, mx = P.bounds([obj])
    P.set_origin(obj, (mn + mx) / 2)
    if os.environ.get("QR_PREVIEW_ONLY"):
        if PREVIEW_DIR:
            view = tuple(float(v) for v in os.environ.get("QR_PREVIEW_VIEW", "0,-1,0").split(","))
            P.render_preview([obj], os.path.join(PREVIEW_DIR, name + ".png"), view=view, samples=24)
        return None
    slots = P.export_scan_textures(obj, name, folder, max_res=2048)
    rec = P.finish_static(obj, name, folder, slots, f"Poly Haven '{asset}' (CC0)",
                          [P.socket("Grip", (0, 0, 0))], collision='hull', extra={"kind": kind})
    if PREVIEW_DIR:
        P.render_preview([obj], os.path.join(PREVIEW_DIR, name + ".png"))
    return rec


# ─── Clothing ───────────────────────────────────────────────────────

def folded(name, fabric, w, d, h, collar=False, pocket=None, cuff=None, layers=3, folder=CLOTH, seed=3,
           trim=None):
    """Folded garment: soft stacked layers with rolled fold edges."""
    _reset()
    parts = []
    lh = h / layers
    for i in range(layers):
        inset = 0.004 * i
        parts.append(soft_box("layer", (0, 0, lh * (i + 0.5)), (w - inset, d - inset * 0.5, lh * 1.05), fabric,
                              bev=min(lh * 0.48, 0.012), lump=0.004, seed=seed + i))
    # front fold roll
    parts.append(part(P.cylinder_between("roll", (-w / 2 + 0.01, -d / 2 + lh * 0.5, h * 0.5),
                                         (w / 2 - 0.01, -d / 2 + lh * 0.5, h * 0.5), h * 0.5, 20), fabric, smooth=60))
    if collar:
        c = P.torus("collar", (0, d * 0.22, h + 0.0012), 0.055, 0.0045, 'Z', 48, 8)
        c.scale = (1.0, 0.75, 0.35)
        c.location.z = (h + 0.0012) * 0.65
        parts.append(part(c, trim or fabric, smooth=60))
    if pocket:
        parts.append(soft_box("pocket", (w * 0.22, -d * 0.1, h + 0.001), (w * 0.22, d * 0.22, 0.004), pocket,
                              bev=0.0015))
    if cuff:
        parts.append(soft_box("cuff", (0, d / 2 - 0.02, h * 0.5), (w * 0.92, 0.03, h * 1.02), cuff, bev=0.006))
    return item(name, parts, folder=folder, res=1024, kind="clothing")


def _shoe(sx, length, width, height, ankle, upper, sole, lace=None, toe=None, seed=0):
    """One shoe/boot along +X (toe), sole on z=0, at lateral offset sx.
    Upper = loft of superellipse sections (flat bottom, square sides,
    rounded top) under a heel->instep->toe-box height curve; the shaft
    gets a foot opening cut into it; tongue + laces over the instep."""
    parts = []
    L, W = length, width
    sole_t = 0.028 if ankle > height + 0.04 else 0.022

    def half_w(u):
        f = 0.8 + 0.2 * math.sin(math.pi * min(1.0, u / 0.72) * 0.5)
        if u > 0.82:
            f *= math.sqrt(max(0.0, 1.0 - ((u - 0.82) / 0.18) ** 2)) * 0.6 + 0.4
        return W / 2 * f

    def top(u):
        if u < 0.32:
            return ankle
        if u < 0.55:
            k = (u - 0.32) / 0.23
            return ankle + (height - ankle) * (0.5 - 0.5 * math.cos(math.pi * k))
        k = (u - 0.55) / 0.45
        return height - (height * 0.55) * k ** 1.4

    # Outsole: footprint of the upper's widths
    fp = []
    n = 28
    for i in range(n):
        a = 2 * math.pi * i / n
        u = 0.5 + 0.5 * math.cos(a)
        fp.append((-L / 2 + L * u, sx + math.sin(a) * (half_w(u) + 0.004)))
    sole_o = P.profile_extrude_z("sole", fp, sole_t)
    parts.append(part(sole_o, sole, 0.004, 3, smooth=40))
    # Upper
    secs = []
    m = 22
    zb = sole_t - 0.004
    for i in range(m + 1):
        u = 0.02 + 0.97 * i / m
        x = -L / 2 + L * u
        wv, zt = half_w(u) * 0.97, top(u)
        if u > 0.96:
            wv *= 0.75
        zc, hz = (zb + zt) / 2, (zt - zb) / 2
        pts = []
        for k in range(20):
            t = 2 * math.pi * k / 20
            c, si = math.cos(t), math.sin(t)
            y = sx + wv * math.copysign(abs(c) ** 0.6, c)
            z = zc + hz * math.copysign(abs(si) ** (0.6 if si > 0 else 0.25), si)
            pts.append((y, z))
        secs.append((x, pts))
    # rounded toe: close the loft on a single point instead of a flat cap
    u_tip = 1.0
    secs.append((-L / 2 + L * u_tip - 0.002, [(sx, zb + (top(0.99) - zb) * 0.45)]))
    up = P.loft("upper", secs)
    if ankle > height + 0.02:   # foot opening in the shaft
        op = P.cylinder_between("opening", (-L / 2 + L * 0.17, sx, ankle - 0.022), (-L / 2 + L * 0.17, sx, ankle + 0.1),
                                W * 0.34, 28)
        op.scale = (1.35, 1.0, 1.0)
        op.location.x = (-L / 2 + L * 0.17) * (1 - 1.35)
        P.boolean_cut(up, op)
    parts.append(part(up, upper, 0.002, 2, smooth=60))
    if toe:
        tc = P.loft("toecap", [(x, [(y * 1.03 + sx * -0.03, z * 1.0 + 0.0015) for y, z in pts])
                              for x, pts in secs[-7:-1]])
        parts.append(part(tc, toe, smooth=60))
    if lace:
        # tongue
        ux = [0.3, 0.42, 0.55, 0.62]
        tg = P.tube_path("tongue", [(-L / 2 + L * u, sx, top(u) + 0.004 + (0.012 if u == 0.3 else 0.0)) for u in ux],
                         W * 0.16, 10)
        tg.scale = (1, 1, 0.25)
        tg.location.z = sum(top(u) for u in ux) / len(ux) * 0.75
        P.apply_all(tg)
        parts.append(part(tg, upper, smooth=60))
        for k in range(6):
            u = 0.34 + k * 0.045
            x = -L / 2 + L * u
            z = top(u) + 0.004
            for sgn in (-1, 1):
                parts.append(part(P.cylinder_between("lace", (x, sx - sgn * W * 0.2, z), (x + L * 0.04, sx + sgn * W * 0.2, z),
                                                     0.0018, 6), lace, smooth=60))
    return parts


def footwear(name, length, width, height, ankle, upper, sole, lace="string", toe=None):
    _reset()
    parts = _shoe(-0.065, length, width, height, ankle, upper, sole, lace, toe)
    right = _shoe(0.065, length, width, height, ankle, upper, sole, lace, toe, seed=1)
    for o in right:   # second shoe turned a little
        o.rotation_euler.z = math.radians(6)
        o.location.x = 0.02
        P.apply_all(o)
    return item(name, parts + right, folder=CLOTH, res=1024, kind="clothing")


# ─── Body armour / rigs / packs ─────────────────────────────────────

def _panel(name, w, h, x0, bend, kind, thick=0.02, corner=0.04):
    o = ML._plate_yz(name, w, h, corner, thick, x0=x0, bend=bend)
    return part(o, kind, 0.004, 3, smooth=40)


def vest(name, shell, trim, webbing=True, plates=True, laced=False, folder=HAND):
    """Upright plate carrier / armour vest as if on a stand (+X front)."""
    _reset()
    parts = [_panel("front", 0.3, 0.38, 0.13, 1.1, shell, 0.025 if plates else 0.012),
             _panel("back", 0.32, 0.42, -0.105, -1.1, shell, 0.025 if plates else 0.012)]
    parts[1].location.z = 0.02
    P.apply_all(parts[1])
    for y in (-0.1, 0.1):   # shoulder straps arcing over
        pts = [(0.12, y, 0.17), (0.08, y, 0.25), (0.0, y, 0.27), (-0.09, y, 0.25), (-0.125, y, 0.2)]
        st = P.tube_path("strap", pts, 0.012, 8)
        st.scale = (1, 3.0, 0.5)
        st.location.y = -y * 2.0
        P.apply_all(st)
        parts.append(part(st, trim, smooth=60))
    for sgn in (-1, 1):     # cummerbund wrapping the sides
        pts = [(0.11, sgn * 0.15, -0.08), (0.06, sgn * 0.2, -0.08), (-0.03, sgn * 0.21, -0.08),
               (-0.1, sgn * 0.16, -0.08)]
        cb = P.tube_path("cummer", pts, 0.012, 8)
        cb.scale = (1, 1, 6.0)
        cb.location.z = 0.4
        P.apply_all(cb)
        parts.append(part(cb, trim, smooth=60))
    if webbing:
        for k in range(4):
            z = -0.14 + k * 0.035
            mo = ML._plate_yz("molle", 0.26, 0.012, 0.002, 0.003, x0=0.133, bend=1.1)
            mo.location.z = z
            parts.append(part(mo, "webbing", smooth=30))
    if laced:
        for k in range(6):
            z = -0.15 + k * 0.05
            parts.append(part(P.cylinder_between("lace", (0.135, -0.02, z), (0.135, 0.02, z + 0.025), 0.002, 6),
                              "sinew", smooth=60))
    return item(name, parts, folder=folder, res=2048, kind="armor")


def mag_pouch(x, y, z, kind, w=0.06, h=0.12, d=0.03):
    out = [soft_box("pouch", (x, y, z), (d, w, h), kind, bev=0.006)]
    out.append(soft_box("flap", (x + d / 2 - 0.002, y, z + h * 0.4), (0.008, w * 1.02, h * 0.3), kind, bev=0.003))
    return out


def chest_rig(name, kind, n_pouches=3, plate=False, folder=RIGS, strap="webbing"):
    _reset()
    parts = [_panel("panel", 0.3, 0.2 if not plate else 0.36, 0.1, 1.0, kind, 0.015, 0.03)]
    for i in range(n_pouches):
        y = -0.1 + 0.2 * i / max(1, n_pouches - 1)
        parts += mag_pouch(0.1 - 1.0 * y * y + 0.014, y, -0.02, kind)
    top = (0.2 if not plate else 0.36) / 2
    for sgn in (-1, 1):   # shoulder straps looped back and hanging behind the panel
        pts = [(0.095, 0.0, top - 0.02), (0.07, 0.0, top + 0.05), (0.0, 0.0, top + 0.07), (-0.05, 0.0, top + 0.03),
               (-0.06, 0.0, -top + 0.02)]
        h = P.tube_path("harness", pts, 0.003, 8)
        h.scale = (1, 6.5, 1)
        h.location.y = sgn * 0.1
        P.apply_all(h)
        parts.append(part(h, strap, smooth=60))
    belt = P.tube_path("belt", [(0.095 * math.cos(2 * math.pi * i / 32) + 0.0, 0.16 * math.sin(2 * math.pi * i / 32),
                                 -0.1) for i in range(33)], 0.006, 8)
    belt.scale = (1, 1, 4.0)
    belt.location.z = 0.3
    P.apply_all(belt)
    parts.append(part(belt, strap, smooth=60))
    return item(name, parts, folder=folder, res=2048, kind="rig")


def bandolier(name, folder=RIGS, kind="tawed"):
    """Raw Hide x3 tawed into a strap with five pockets, sinew-stitched."""
    _reset()
    pts = []
    for i in range(17):
        a = 2 * math.pi * i / 16
        pts.append((0.0 + 0.14 * math.cos(a), 0.0, 0.22 * math.sin(a) + 0.02 * math.sin(2 * a)))
    strap = P.tube_path("strap", pts, 0.012, 8)
    strap.scale = (1, 3.5, 1)
    P.apply_all(strap)
    parts = [part(strap, kind, smooth=60)]
    for k in range(5):
        a = math.radians(-60 + k * 22)
        parts.append(soft_box("pocket", (0.15 * math.cos(a) + 0.02, 0.0, 0.23 * math.sin(a)), (0.035, 0.07, 0.07),
                              kind, bev=0.008))
    return item(name, parts, folder=folder, res=1024, kind="rig")


def backpack(name, body, accent, w=0.32, d=0.2, h=0.5, frame=False, lid=True, side=True, drawstring=False,
             patch=None, back_panel=None, folder=RIGS, strap="webbing", buckle="plastic_black", cord="rope"):
    """Backpack standing on its base; harness side -X, front +X."""
    _reset()
    parts = [soft_box("body", (0, 0, h / 2), (d, w, h), body, bev=min(0.05, d * 0.3), lump=0.006, seed=len(name))]
    parts.append(soft_box("front_pocket", (d / 2 + 0.03, 0, h * 0.35), (0.06, w * 0.75, h * 0.42), accent or body,
                          bev=0.025, lump=0.003))
    if lid:
        parts.append(soft_box("lid", (0.02, 0, h + 0.03), (d * 1.05, w * 1.02, 0.08), accent or body, bev=0.03,
                              lump=0.003))
    if drawstring:
        # cinch cord drawn around the neck: each point snapped onto the
        # (rounded, lumpy) body so the cord lies on the leather instead of
        # floating as a hoop; the two ends hang from a knot at the front
        body, zc, rc = parts[0], h - 0.065, 0.0035
        ring = []
        for i in range(48):
            a = 2 * math.pi * i / 48
            _, loc, nrm, _ = body.closest_point_on_mesh(Vector((math.cos(a) * d * 0.6, math.sin(a) * w * 0.6, zc)))
            nrm.z = 0.0
            ring.append(tuple(loc + nrm.normalized() * rc * 0.8))
        parts.append(part(P.tube_path("drawstring", ring + [ring[0]], rc, 6), cord, smooth=60))
        xf = max(p[0] for p in ring) + rc
        bpy.ops.mesh.primitive_uv_sphere_add(radius=rc * 2.0, location=(xf, 0.0, zc), segments=12, ring_count=8)
        parts.append(part(bpy.context.active_object, cord, smooth=60))
        for s in (-1, 1):
            end = [(xf, s * 0.004, zc - 0.004), (xf + 0.006, s * 0.012, zc - 0.04), (xf + 0.008, s * 0.016, zc - 0.075)]
            parts.append(part(P.tube_path("drawstring_end", end, rc * 0.9, 6), cord, smooth=60))
    if side:
        for sgn in (-1, 1):
            parts.append(soft_box("side", (0.0, sgn * (w / 2 + 0.025), h * 0.3), (d * 0.6, 0.05, h * 0.3), accent or body,
                                  bev=0.02))
    for y in (-0.08, 0.08):   # shoulder straps on the back
        pts = [(-d / 2 - 0.005, y, h * 0.85), (-d / 2 - 0.04, y, h * 0.6), (-d / 2 - 0.035, y * 1.3, h * 0.2),
               (-d / 2 - 0.005, y * 1.5, h * 0.1)]
        st = P.tube_path("strap", pts, 0.014, 8)
        st.scale = (0.6, 1.0, 1.0)
        P.apply_all(st)
        parts.append(part(st, strap, smooth=60))
    for k in range(2):   # compression straps + buckles (first across the pocket, second above it)
        z = h * (0.35 + 0.3 * k)
        sx = d / 2 + (0.061 if k == 0 else 0.003)
        sw = w * (0.77 if k == 0 else 1.01)
        parts.append(part(P.box("comp", (sx, 0, z), (0.004, sw, 0.022)), strap, 0.001, smooth=0))
        parts.append(part(P.box("buckle", (sx + 0.006, sw * 0.3, z), (0.008, 0.03, 0.026)), buckle, 0.002))
    if patch:
        parts.append(soft_box("patch", (d / 2 + 0.002, -w * 0.25, h * 0.75), (0.006, w * 0.35, h * 0.2), patch,
                              bev=0.003))
    if back_panel:
        parts.append(_panel("backpanel", w * 0.95, h * 0.85, -d / 2 + 0.005, 0.2, back_panel, 0.012, 0.03))
        parts[-1].location.z = h * 0.5
        P.apply_all(parts[-1])
    if frame:
        for y in (-w / 2 + 0.03, w / 2 - 0.03):
            parts.append(part(P.cylinder_between("frame", (-d / 2 - 0.02, y, -0.02), (-d / 2 - 0.02, y, h + 0.12),
                                                 0.009, 12), "aluminum", smooth=50))
        for z in (0.05, h + 0.1):
            parts.append(part(P.cylinder_between("frame_x", (-d / 2 - 0.02, -w / 2 + 0.03, z),
                                                 (-d / 2 - 0.02, w / 2 - 0.03, z), 0.008, 12), "aluminum", smooth=50))
    return item(name, parts, folder=folder, res=2048, kind="pack")


# ─── Food ───────────────────────────────────────────────────────────

def meat_slab(name, kind, length, width, thick, bone=False, fat=True, seed=1, folder=FOOD):
    _reset()
    rnd = random.Random(seed)
    pts = []
    n = 16
    for i in range(n):
        a = 2 * math.pi * i / n
        r = 1.0 + 0.12 * (rnd.random() - 0.5)
        pts.append((math.cos(a) * length / 2 * r, math.sin(a) * width / 2 * r * (1.0 - 0.15 * math.cos(a))))
    slab = P.profile_slab("meat", [(x, y) for x, y in pts],
                          lambda x, z: thick * (0.75 + 0.25 * math.cos(x / length * math.pi)), cuts=4)
    P.rotate(slab, 'X', 90)    # XZ outline -> lying flat (XY)
    sub = slab.modifiers.new("sub", 'SUBSURF')
    sub.levels = 2
    P.apply_all(slab)
    parts = [part(slab, kind, smooth=80)]
    if fat:
        # fat cap rides the slab's -Y edge: follow the outline, half buried
        # (P.rotate X 90 maps outline y -> world -y)
        arc = [(x * 0.96, -y * 0.96, 0.0) for (x, y) in pts if y > width * 0.2]
        arc.sort(key=lambda q: q[0])
        lean = 0.6 if kind == "meat_dark" else 1.0     # game meat carries little fat
        rr = [thick * lean * (0.2 + 0.2 * math.sin(math.pi * (i + 0.5) / len(arc))) for i in range(len(arc))]
        f = P.tube_path("fatcap", arc, thick * 0.4, 12, radii=rr)
        parts.append(part(f, "fat" if kind != "meat_cooked" else "meat_cooked", smooth=60))
    if bone:
        # shank bone: shaft flaring into a two-lobed condyle, flattened like a real joint end
        x0, x1 = -length * 0.25, -length * 0.58
        b = P.tube_path("bone", [(x0, width * 0.05, 0), ((x0 + x1) / 2, width * 0.07, 0), (x1, width * 0.09, 0)],
                        0.009, 14, radii=[0.008, 0.0085, 0.012])
        parts.append(part(b, "bone", smooth=50))
        for dy in (-0.008, 0.008):
            bpy.ops.mesh.primitive_uv_sphere_add(radius=0.011, location=(x1 - 0.004, width * 0.09 + dy, 0),
                                                 segments=16, ring_count=10)
            k = bpy.context.active_object
            k.scale = (0.9, 0.85, 0.7)
            P.apply_all(k)
            parts.append(part(k, "bone", smooth=60))
    return item(name, parts, folder=folder, res=1024, kind="food")


def jerky(name="SM_FOD_JERKY_STRIP"):
    _reset()
    rnd = random.Random(4)
    parts = []
    for k in range(3):
        pts = [(-0.08 + 0.16 * i / 6, 0.02 * (k - 1) + 0.004 * math.sin(i * 1.7 + k),
                0.006 * k + 0.003 * math.sin(i * 1.3 + k)) for i in range(7)]
        s = P.tube_path("strip", pts, 0.008, 6, radii=[0.008 * (0.8 + 0.4 * rnd.random()) for _ in pts])
        s.scale = (1, 1.4, 0.3)
        P.apply_all(s)
        parts.append(part(s, "jerky", smooth=50))
    return item(name, parts, folder=FOOD, kind="food")


def bowl_of(name, fill, chunks=None):
    _reset()
    prof = [(0.0, 0.0), (0.0, 0.035), (0.006, 0.04), (0.03, 0.07), (0.06, 0.085), (0.062, 0.08), (0.033, 0.064),
            (0.012, 0.0)]
    bowl = P.lathe("bowl", prof, 48, axis='Z')
    parts = [part(bowl, "slagroot", smooth=50)]       # turned Slagroot rootwood
    surf = P.lathe("food", [(0.02, 0.0), (0.02, 0.045), (0.05, 0.072), (0.053, 0.0)], 40, axis='Z')
    disp = surf.modifiers.new("d", 'DISPLACE')
    disp.texture = bpy.data.textures.new("foodnoise", 'CLOUDS')
    disp.texture.noise_scale = 0.02
    disp.strength = 0.004
    parts.append(part(surf, fill, smooth=70))
    if chunks:
        rnd = random.Random(7)
        for k in range(9):
            a = rnd.random() * 6.28
            r = rnd.random() * 0.045
            kind = chunks[k % len(chunks)]
            zs = 0.053 - 0.003 * r / 0.072      # the broth surface at radius r
            sz = 0.85 + 0.35 * rnd.random()     # chunks ride half out of the broth
            # built at the origin, then tumbled and placed: P.box bakes its
            # centre into the vertices, so rotating it in place would swing
            # the chunk about the bowl's axis (into the floor / out the wall)
            c = P.box("chunk", (0.0, 0.0, 0.0), (0.016 * sz, 0.014 * sz, 0.011 * sz))
            c.rotation_euler = (rnd.uniform(-0.4, 0.4), rnd.uniform(-0.4, 0.4), rnd.random() * 6.28)
            c.location = (math.cos(a) * r, math.sin(a) * r, zs + 0.0012)
            parts.append(part(c, kind, 0.003, 2, smooth=50))
    spoon = P.lathe("spoon", [(-0.03, 0), (-0.03, 0.012), (-0.01, 0.018), (0.0, 0.0)], 20, axis='X')
    spoon.scale = (1, 1, 0.35)
    spoon.location = (0.03, 0.0, 0.06)
    spoon.rotation_euler.y = math.radians(-15)
    parts.append(part(spoon, "slagroot", smooth=50))
    parts.append(part(P.cylinder_between("spoon_handle", (0.03, 0, 0.065), (0.13, 0, 0.1), 0.004, 10), "slagroot",
                      smooth=50))
    return item(name, parts, folder=FOOD, kind="food")


def _lattice_bulb(loc, size, seed, tilt=(0.0, 0.0, 0.0), stem=True):
    """One Lattice Bulb (PLT_LATTICE_BULB: 'hollow polygon bulbs; frosted
    glass skin with dark internal ribs'): a faceted polyhedral bulb, the
    ribs showing dark along every facet edge, a short dark root-stem."""
    import bmesh
    rnd = random.Random(seed)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=size, location=(0, 0, 0))   # icosahedron
    o = bpy.context.active_object
    for v in o.data.vertices:
        v.co *= 1.0 + 0.1 * (rnd.random() - 0.5)
    bm = bmesh.new()
    bm.from_mesh(o.data)                  # flat grid inside each facet so it can pillow out
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=3, use_grid_fill=True)
    bm.to_mesh(o.data)
    bm.free()
    o.data.materials.append(mat("lattice_skin"))
    o.data.materials.append(mat("lattice_rib"))   # slot must exist before the bevel applies
    bv = P.bevel(o, size * 0.045, 2, 25)  # only the 30 facet creases pass the angle limit
    bv.material = 1                       # the bevel strips along every facet edge are the ribs
    P.apply_all(o)
    for v in o.data.vertices:             # hollow bulb under pressure: facets pillow, creases stay
        ln = v.co.length
        v.co *= (ln + 0.4 * (size - ln)) / ln
        v.co.z *= 1.22
    o.data.update()
    P.shade_smooth_auto(o, 30)
    out = [o]
    if stem:
        s = P.lathe("stem", [(size * 1.12, 0.0), (size * 1.12, size * 0.11), (size * 1.32, size * 0.07),
                             (size * 1.36, 0.0)], 8, axis='Z')
        out.append(part(s, "lattice_root", smooth=40))
    for p in out:
        p.rotation_euler = tilt
        p.location = loc
        P.apply_all(p)
    return out


def lattice_tuber():
    """FOD_LATTICE_TUBER: one harvested Lattice Bulb, ~9 cm tall."""
    _reset()
    return item("SM_FOD_LATTICE_TUBER", _lattice_bulb((0, 0, 0), 0.037, 4), folder=FOOD, kind="food")


def tuber_crate():
    """FOD_TUBER_CRATE: a slatted Glassbark-plank crate, two layers of
    Lattice Bulbs inside."""
    _reset()
    L, W, H, t = 0.56, 0.38, 0.27, 0.014
    parts = []
    for k, z in enumerate((0.03, 0.115, 0.2)):          # slats, gaps between
        for s in (-1, 1):
            parts.append(part(P.box("slat", (0, s * (W / 2 - t / 2), z + 0.035), (L, t, 0.07)), "glassbark", 0.0015))
            parts.append(part(P.box("slat", (s * (L / 2 - t / 2), 0, z + 0.035), (t, W - 2 * t, 0.07)), "glassbark_y",
                              0.0015))
    for sx in (-1, 1):                                   # corner posts
        for sy in (-1, 1):
            parts.append(part(P.box("post", (sx * (L / 2 - t * 1.5), sy * (W / 2 - t * 1.5), H / 2),
                                    (0.026, 0.026, H)), "glassbark_z", 0.002))
    for k in range(4):                                   # floor boards
        y = -W / 2 + W * (k + 0.5) / 4
        parts.append(part(P.box("floor", (0, y, 0.008), (L - 0.01, W / 4 - 0.006, 0.012)), "glassbark", 0.0015))
    rnd = random.Random(11)
    nx, ny = 5, 3
    for layer in range(2):
        for i in range(nx):
            for j in range(ny):
                if layer and rnd.random() < 0.35:
                    continue
                x = -L / 2 + 0.06 + (L - 0.12) * (i + 0.5 * layer) / (nx - 1 + 0.5 * layer)
                y = -W / 2 + 0.07 + (W - 0.14) * j / (ny - 1)
                z = 0.06 + 0.075 * layer + rnd.uniform(-0.006, 0.006)
                tilt = (rnd.uniform(-0.5, 0.5), rnd.uniform(1.0, 1.9), rnd.uniform(0, 6.28))
                parts += _lattice_bulb((x, y, z), 0.036 + rnd.uniform(-0.004, 0.004), 20 + i * 7 + j * 3 + layer,
                                       tilt=tilt, stem=rnd.random() < 0.6)
    return item("SM_FOD_TUBER_CRATE", parts, folder=FOOD, res=2048, kind="food")


def grain_sack(name="SM_FOD_GRAIN_SACK", fill="fiberweave", folder=FOOD, h=0.55, sand=False):
    _reset()
    prof = [(0.0, 0.0), (0.0, 0.17), (0.04, 0.2), (h * 0.55, 0.205), (h * 0.8, 0.17), (h * 0.9, 0.07), (h * 0.93, 0.035),
            (h * 1.05, 0.06), (h * 1.12, 0.045), (h * 1.1, 0.0)]
    if sand:
        prof = [(0.0, 0.0), (0.0, 0.1), (0.02, 0.115), (h * 0.7, 0.12), (h, 0.11), (h, 0.0)]
    s = P.lathe("sack", prof, 32, axis='Z')
    s.scale = (1.0, 0.75, 1.0)
    sub = s.modifiers.new("sub", 'SUBSURF')
    sub.levels = 1
    d = s.modifiers.new("d", 'DISPLACE')
    d.texture = bpy.data.textures.new("sacknoise", 'CLOUDS')
    d.texture.noise_scale = 0.12
    d.strength = 0.02
    parts = [part(s, fill, smooth=70)]
    if not sand:
        parts.append(part(P.torus("tie", (0, 0, h * 0.93), 0.038, 0.005, 'Z', 24, 6), "cord", smooth=60))
    else:
        top = P.lathe("sand", [(h - 0.004, 0.0), (h - 0.004, 0.105), (h + 0.012, 0.06), (h + 0.02, 0.0)], 32, axis='Z')
        top.scale = (1.0, 0.75, 1.0)
        parts.append(part(top, "sand", smooth=60))
    return item(name, parts, folder=folder, kind="food" if folder == FOOD else "item")


def mushroom(name="SM_FOD_MAWCAP_CAP"):
    """Mawcap Bloom cap (PLT_MAWCAP_BLOOM): a bulbous cap closed by a
    puckered, lip-like iris mouth -- rot-green dome, fleshy beige lips,
    bruised purple underside -- on a stub of the thick stalk."""
    _reset()
    folds = 7

    def pucker(o, z0, amp):
        for v in o.data.vertices:
            w = max(0.0, (v.co.z - z0) / 0.03)
            a = math.atan2(v.co.y, v.co.x)
            k = 1.0 + amp * min(1.0, w) * math.cos(folds * a)
            v.co.x *= k
            v.co.y *= k
        o.data.update()
        return o
    under = P.lathe("under", [(0.0, 0.0), (0.0, 0.024), (0.006, 0.042), (0.014, 0.056), (0.016, 0.0)], 56, axis='Z')
    parts = [part(under, "mawcap_under", smooth=60)]
    dome = P.lathe("dome", [(0.014, 0.056), (0.026, 0.062), (0.04, 0.059), (0.05, 0.05), (0.056, 0.04)], 56,
                   axis='Z', cap=False)
    parts.append(part(pucker(dome, 0.035, 0.07), "mawcap_top", smooth=60))
    lips = P.lathe("lips", [(0.054, 0.042), (0.062, 0.036), (0.068, 0.026), (0.069, 0.016), (0.066, 0.009),
                            (0.06, 0.005), (0.052, 0.002), (0.048, 0.0)], 56, axis='Z', cap=False)
    parts.append(part(pucker(lips, 0.04, 0.16), "mawcap_lip", smooth=60))
    stalk = P.lathe("stalk", [(-0.03, 0.0), (-0.03, 0.019), (-0.012, 0.021), (0.002, 0.024), (0.002, 0.0)], 32, axis='Z')
    parts.append(part(stalk, "mawcap_stalk", smooth=50))
    return item(name, parts, folder=FOOD, kind="food")


def pod(name="SM_FOD_AROMA_POD"):
    _reset()
    prof = [(0.0, 0.0)] + [(0.11 * i / 12, 0.034 * math.sin(math.pi * i / 12) ** 0.8 + 0.002) for i in range(1, 12)] + [(0.11, 0.0)]
    o = P.lathe("pod", prof, 72, axis='X')
    for v in o.data.vertices:   # three carpels (a seed-pod's lobes) + fine longitudinal ribs, not a smooth lemon
        th = math.atan2(v.co.z, v.co.y)
        f = 1.0 + 0.07 * math.cos(3 * th) + 0.012 * math.cos(18 * th)
        v.co.y *= f
        v.co.z *= f
    o.data.update()
    parts = [part(o, "pod", smooth=35)]
    parts.append(part(P.cylinder_between("stalk", (-0.03, 0, 0), (0.002, 0, 0), 0.004, 8), "pod_stalk", smooth=50))
    return item(name, parts, folder=FOOD, kind="food")


def nullmint(name="SM_FOD_NULLMINT_NODE"):
    """Nullmint Nodes: grey pebble nodules bedded in a clump of black
    moss (the pale mint is only the vapour released when crushed)."""
    _reset()
    rnd = random.Random(5)
    bed = P.lathe("moss", [(0.0, 0.0), (0.0, 0.034), (0.008, 0.036), (0.018, 0.028), (0.024, 0.012), (0.026, 0.0)],
                  28, axis='Z')
    sub = bed.modifiers.new("sub", 'SUBSURF')
    sub.levels = 2
    d = bed.modifiers.new("d", 'DISPLACE')
    d.texture = bpy.data.textures.new("mossnoise", 'CLOUDS')
    d.texture.noise_scale = 0.012
    d.strength = 0.004
    parts = [part(bed, "moss", smooth=70)]
    for k in range(5):
        a = k * 2 * math.pi / 5 + rnd.random() * 0.4
        r = 0.006 + 0.012 * (k % 2) + rnd.random() * 0.004
        s = 0.008 + rnd.random() * 0.004
        bpy.ops.mesh.primitive_uv_sphere_add(radius=s, location=(math.cos(a) * r, math.sin(a) * r,
                                                                 0.02 - 0.3 * r + s * 0.4), segments=16, ring_count=10)
        n = bpy.context.active_object
        n.scale = (1.0, 0.85 + rnd.random() * 0.2, 0.75)
        for v in n.data.vertices:              # knobbly pebble, not a bead
            v.co *= 1.0 + 0.12 * math.sin(v.co.x * 900 + k) * math.sin(v.co.y * 700 + 2 * k) + 0.06 * rnd.random()
        parts.append(part(n, "mint_node", smooth=60))
    return item(name, parts, folder=FOOD, kind="food")


# ─── Handheld: gun components / consumables / materials / tech ──────

def baffle_core():
    _reset()
    parts = []
    for k in range(7):
        x = k * 0.022
        parts.append(lathe_x("baffle", [(0.0, 0.016), (0.004, 0.016), (0.02, 0.006), (0.022, 0.006), (0.022, 0.0045),
                                        (0.004, 0.0045), (0.0, 0.0045)], "steel", x0=x, segs=32, closed=True))
        P.boolean_cut(parts[-1], P.box("scallop", (x + 0.014, 0, 0.009), (0.008, 0.012, 0.01)))
    parts.append(lathe_x("tube", [(0, 0.0165), (0.16, 0.0165), (0.16, 0.0175), (0, 0.0175)], "coat", x0=-0.004, segs=40,
                         closed=True))
    P.boolean_cut(parts[-1], P.box("window", (0.075, -0.02, 0), (0.12, 0.02, 0.03)))
    return item("SM_CMP_BAFFLE_CORE", parts)


def barrel_assembly(blank=False):
    _reset()
    if blank:
        parts = [lathe_x("blank", [(0, 0), (0, 0.016), (0.5, 0.016), (0.5, 0)], "steel", x0=-0.25, segs=32)]
        for x in (-0.25, 0.248):
            parts.append(lathe_x("scale", [(0, 0), (0, 0.0162), (0.004, 0.0162), (0.004, 0)], "dark_iron", x0=x, segs=32))
        return item("SM_CMP_BARREL_BLANK", parts)
    parts = G.barrel(-0.2, 0.22, 0.0, 0.0145, 0.0095)
    parts.append(lathe_x("ext", [(0, 0), (0, 0.017), (0.03, 0.017), (0.03, 0)], "dark_iron", x0=-0.22, segs=32))
    parts.append(G.part(P.box("gas_block", (0.02, 0, 0.004), (0.02, 0.026, 0.034)), "dark", 0.002))
    parts.append(lathe_x("threads", [(0, 0.0085), (0.012, 0.0085), (0.012, 0.0), (0, 0.0)], "dark_iron", x0=0.22, segs=24))
    return item("SM_CMP_BARREL_ASSEMBLY", parts)


def bolt_group():
    _reset()
    parts = [lathe_x("carrier", [(0, 0), (0, 0.0125), (0.13, 0.0125), (0.13, 0)], "dark", segs=32)]
    P.boolean_cut(parts[0], P.box("cam_slot", (0.07, 0.012, 0), (0.03, 0.01, 0.008)))
    parts.append(G.part(P.box("gas_key", (0.06, 0, 0.016), (0.05, 0.01, 0.01)), "dark", 0.001))
    parts.append(lathe_x("bolt", [(0, 0), (0, 0.0075), (0.03, 0.0075), (0.03, 0)], "steel", x0=0.13, segs=24))
    for k in range(7):
        a = k * 2 * math.pi / 7
        parts.append(G.part(P.box("lug", (0.158, math.cos(a) * 0.008, math.sin(a) * 0.008), (0.005, 0.004, 0.004)),
                            "steel", 0.0005))
    return item("SM_CMP_BOLT_GROUP", parts)


def mag_body():
    _reset()
    parts = G.mag_curved(-0.03, 0.03, 0.08, 0.17, 0.05, w=0.023, kind="coat", ribs=True)
    bpy.data.objects.remove(parts[1], do_unlink=True)   # no floorplate: an empty shell
    parts = parts[:1] + parts[2:]
    return item("SM_CMP_MAG_BODY", parts)


def receiver_frame():
    _reset()
    lower = P.profile_extrude("lower", [(-0.075, 0.022), (-0.075, 0.066), (0.105, 0.066), (0.105, 0.03),
                                        (0.09, 0.0), (0.028, 0.0), (0.02, 0.022)], 0.032)
    P.boolean_cut(lower, P.box("magwell", (0.06, 0, 0.03), (0.062, 0.024, 0.08)))
    P.boolean_cut(lower, P.box("fcg", (-0.02, 0, 0.05), (0.06, 0.02, 0.04)))
    parts = [G.part(lower, "coat", 0.0015)]
    parts.append(G.part(P.cylinder_between("buffer_ring", (-0.075, 0, 0.06), (-0.085, 0, 0.06), 0.017, 24), "coat", 0.001))
    return item("SM_CMP_RECEIVER_FRAME", parts)


def trigger_group_part():
    _reset()
    parts = G.trigger_group(0.0, 0.0)
    parts.append(G.part(P.profile_extrude("hammer", [(-0.03, 0.0), (-0.02, 0.0), (-0.012, 0.03), (-0.022, 0.034)], 0.008),
                        "steel", 0.001))
    for x in (-0.025, 0.0):
        parts.append(G.part(P.cylinder_between("pin", (x, -0.012, 0.004), (x, 0.012, 0.004), 0.0022, 10), "steel", 0))
    spring = []
    for i in range(41):
        a = i * 0.6
        spring.append((-0.025 + 0.005 * math.cos(a), -0.008 + 0.016 * i / 40, 0.004 + 0.005 * math.sin(a)))
    parts.append(G.part(P.tube_path("spring", spring, 0.0007, 6), "steel", 0))
    return item("SM_CMP_TRIGGER_GROUP", parts)


def casing_set(name, cal=None, hull=False, n=12):
    _reset()
    rnd = random.Random(len(name))
    parts = []
    for k in range(n):
        x, y = (rnd.random() - 0.5) * 0.09, (rnd.random() - 0.5) * 0.06
        if hull:
            sh = AM.shell_12ga(0, 0, 0)
            for o in sh:
                o.rotation_euler = (math.radians(90), 0, rnd.random() * 6.28)
                o.location = (x, y, 0.011)
                P.apply_all(o)
            parts += sh
            continue
        cs, bullet = AM.cartridge(cal, 0, 0, 0)     # empty brass: drop the bullet
        bpy.data.objects.remove(bullet, do_unlink=True)
        cs.rotation_euler = (math.radians(90), 0, rnd.random() * 6.28)
        cs.location = (x, y, CALIBERS_R(cal))
        P.apply_all(cs)
        parts.append(cs)
    return item(name, parts)


def CALIBERS_R(cal):
    return AM.CALIBERS[cal][0]


def gourd():
    """Gourd Pouch: a dried native gourd (lignified rind, phytolith
    satin), a Velvetspine plug sealed with wax, a fibre-cord carry loop."""
    _reset()
    keys = [(0.0, 0.016), (0.006, 0.04), (0.02, 0.056), (0.045, 0.063), (0.07, 0.057), (0.092, 0.04), (0.106, 0.03),
            (0.122, 0.033), (0.14, 0.03), (0.158, 0.02), (0.172, 0.0135), (0.18, 0.0125)]
    prof = [(0.0, 0.0)]
    for i in range(len(keys) - 1):             # Catmull-Rom through the keys: a grown, not turned, outline
        p0, p1, p2, p3 = keys[max(i - 1, 0)], keys[i], keys[i + 1], keys[min(i + 2, len(keys) - 1)]
        for k in range(4):
            t = k / 4
            prof.append(tuple(0.5 * (2 * p1[j] + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t * t
                                     + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t ** 3) for j in range(2)))
    prof += [keys[-1], (0.18, 0.0)]
    g = P.lathe("gourd", prof, 40, axis='Z')
    rnd = random.Random(8)
    for v in g.data.vertices:                  # slightly lopsided, as grown
        a = math.atan2(v.co.y, v.co.x)
        k = 1.0 + 0.035 * math.sin(a * 2 + 0.7) * min(1.0, v.co.z / 0.06) + 0.015 * math.sin(a * 5 + rnd.random())
        v.co.x *= k
        v.co.y *= k
    parts = [part(g, "gourd", smooth=60)]
    parts.append(lathe_z("plug", [(0.172, 0.0), (0.172, 0.0118), (0.196, 0.0126), (0.198, 0.0)], "velvetspine_z"))
    parts.append(lathe_z("seal", [(0.168, 0.0), (0.168, 0.0152), (0.176, 0.0158), (0.184, 0.0136), (0.186, 0.0)],
                         "wax"))
    parts.append(part(P.torus("cord", (0, 0, 0.105), 0.031, 0.003, 'Z', 24, 6), "cord", smooth=60))
    return item("SM_CMP_GOURD_POUCH", parts)


def pouch(name, kind, w=0.1, h=0.12, tie=True, folder=HAND, tie_kind="cord"):
    _reset()
    prof = [(0.0, 0.0), (0.0, w * 0.4), (0.01, w * 0.5), (h * 0.7, w * 0.48), (h * 0.85, w * 0.28), (h, w * 0.35),
            (h * 1.05, 0.0)]
    o = P.lathe("pouch", prof, 24, axis='Z')
    o.scale = (1.0, 0.7, 1.0)
    d = o.modifiers.new("d", 'DISPLACE')
    d.texture = bpy.data.textures.new("pn", 'CLOUDS')
    d.texture.noise_scale = 0.05
    d.strength = 0.006
    parts = [part(o, kind, smooth=70)]
    if tie:
        parts.append(part(P.torus("tie", (0, 0, h * 0.85), w * 0.29, 0.0025, 'Z', 24, 6), tie_kind, smooth=60))
    return item(name, parts, folder=folder)


def plastic_tub():
    """Scuffed open storage tub: tapered rounded-rect walls + floor."""
    _reset()

    def section(s_):
        hw, hd, r = 0.12 * s_, 0.09 * s_, 0.025
        pts = []
        for k in range(32):
            t = 2 * math.pi * k / 32
            pts.append((math.copysign(hw - r, math.cos(t)) + r * math.cos(t),
                        math.copysign(hd - r, math.sin(t)) + r * math.sin(t)))
        return pts

    secs = [(0.12 * i / 8, section(1.0 + 0.1 * i / 8)) for i in range(9)]
    tub = P.loft("tub", secs, axis='Z', cap=False)
    sol = tub.modifiers.new("sol", 'SOLIDIFY')
    sol.thickness = 0.003
    sol.offset = -1.0
    parts = [part(tub, "plastic_white", smooth=40)]
    floor = P.profile_extrude_z("floor", section(1.0), 0.003)
    parts.append(part(floor, "plastic_white", smooth=40))
    lip = P.tube_path("lip", [(x, y, 0.12) for x, y in section(1.1)] + [(*section(1.1)[0], 0.12)], 0.003, 8)
    parts.append(part(lip, "plastic_white", smooth=60))
    return item("SM_CMP_SCRAP_PLASTIC_TUB", parts)


def battery():
    _reset()
    parts = [lathe_z("cell", [(0.0, 0.0), (0.0, 0.0088), (0.0005, 0.009), (0.0645, 0.009), (0.065, 0.0085), (0.065, 0.0)],
                     "plastic_blue")]
    parts.append(lathe_z("cap", [(0.065, 0.0), (0.065, 0.004), (0.0665, 0.0035), (0.0665, 0.0)], "aluminum"))
    parts.append(lathe_z("base", [(-0.0005, 0.0), (-0.0005, 0.0085), (0.0005, 0.0085), (0.0005, 0.0)], "aluminum"))
    return item("SM_CON_BATTERY_CELL", parts)


def tape_roll(name, outer, inner, width, kind, core="card"):
    _reset()
    parts = [lathe_z("tape", [(0.0, inner), (0.0, outer), (width, outer), (width, inner)], kind, segs=48, closed=True)]
    parts.append(lathe_z("core", [(0.0, inner * 0.88), (0.0, inner), (width, inner), (width, inner * 0.88)], core,
                         segs=48, closed=True))
    tail = P.box("tail", (outer + 0.0003, -outer * 0.6, width / 2), (0.0006, outer * 1.2, width))
    parts.append(part(tail, kind, smooth=0))
    return item(name, parts)


def filter_insert():
    _reset()
    parts = []
    for k in range(36):
        a = 2 * math.pi * k / 36
        pl = P.box("pleat", (0.028, 0.0, 0.047), (0.012, 0.0012, 0.082))
        P.rotate(pl, 'Z', math.degrees(a))
        parts.append(part(pl, "linen_white", smooth=0))
    for z in (0.0, 0.088):
        parts.append(lathe_z("endcap", [(z, 0.012), (z, 0.036), (z + 0.006, 0.036), (z + 0.006, 0.012)], "plastic_blue",
                             closed=True))
    parts.append(lathe_z("core", [(0.0, 0.01), (0.094, 0.01), (0.094, 0.011), (0.0, 0.011)], "plastic_black", closed=True))
    return item("SM_CON_FILTER_INSERT", parts)


def membrane():
    _reset()
    parts = [lathe_z("ring", [(0.0, 0.035), (0.0, 0.04), (0.004, 0.04), (0.004, 0.035)], "plastic_black", segs=48,
                     closed=True)]
    parts.append(lathe_z("membrane", [(0.0015, 0.0), (0.0015, 0.0352), (0.0025, 0.0352), (0.0025, 0.0)], "linen_white",
                         segs=48))
    return item("SM_CON_FILTER_MEMBRANE", parts)


def fuse():
    _reset()
    parts = [lathe_x("glass", [(0.0, 0.0), (0.0, 0.0028), (0.022, 0.0028), (0.022, 0.0)], "glass", x0=-0.011, segs=24)]
    for x in (-0.016, 0.011):
        parts.append(lathe_x("capm", [(0.0, 0.0), (0.0, 0.003), (0.005, 0.003), (0.005, 0.0)], "aluminum", x0=x, segs=24))
    parts.append(part(P.cylinder_between("element", (-0.011, 0, 0), (0.011, 0, 0), 0.0004, 6), "copper", smooth=0))
    return item("SM_CON_FUSE_LINK", parts)


def packet(name, kind, w=0.06, d=0.04):
    _reset()
    o = soft_box("packet", (0, 0, 0.003), (w, d, 0.006), kind, bev=0.0028, lump=0.0008)
    parts = [o]
    for x in (-w / 2, w / 2):   # crimped seals
        parts.append(part(P.box("seal", (x, 0, 0.003), (0.006, d, 0.0014)), kind, smooth=0))
    return item(name, parts)


def squeeze_tube(name, body, cap):
    _reset()
    secs = []
    for i in range(11):
        u = i / 10
        x = -0.06 + 0.12 * u
        a, b = 0.014 + 0.012 * u, 0.014 * (1 - u) + 0.0015
        secs.append((x, [(math.cos(2 * math.pi * k / 16) * a, math.sin(2 * math.pi * k / 16) * b) for k in range(16)]))
    t = P.loft("tube", secs)
    parts = [part(t, body, smooth=60)]
    parts.append(lathe_x("cap", [(0.0, 0.0), (0.0, 0.01), (0.018, 0.0095), (0.018, 0.0)], cap, x0=-0.078, segs=20))
    return item(name, parts)


def vial(name, body, cap, h=0.05, r=0.011):
    _reset()
    parts = [lathe_z("vial", [(0.0, 0.0), (0.0, r), (h * 0.75, r), (h * 0.85, r * 0.5), (h * 0.9, r * 0.5), (h * 0.9, 0.0)],
                     body)]
    parts.append(lathe_z("cap", [(h * 0.85, 0.0), (h * 0.85, r * 0.62), (h * 1.25, r * 0.3), (h * 1.3, 0.0)], cap))
    return item(name, parts)


def wipes():
    _reset()
    parts = []
    for k in range(5):
        parts.append(soft_box("wipe", (0, 0, 0.006 * k + 0.003), (0.14 - k * 0.004, 0.1, 0.006), "terry", bev=0.0028,
                              lump=0.0015, seed=k))
    tie = [(0.0, 0.052 * math.cos(2 * math.pi * i / 32), 0.0155 + 0.0165 * math.sin(2 * math.pi * i / 32))
           for i in range(33)]
    parts.append(part(P.tube_path("tie", tie, 0.0015, 6), "string", smooth=60))
    return item("SM_CON_CLOTH_WIPES_BUNDLE", parts)


def patch_strip():
    _reset()
    parts = [soft_box("strip", (0, 0, 0.001), (0.15, 0.04, 0.002), "nylon_olive", bev=0.0009)]
    parts.append(soft_box("backing", (0, 0, -0.0004), (0.152, 0.042, 0.0008), "linen_white", bev=0.0003))
    return item("SM_CON_PATCH_STRIP", parts)


def glass_tube():
    _reset()
    return item("SM_MAT_GLASS_TUBE", [lathe_x("tube", [(0.0, 0.006), (0.25, 0.006), (0.25, 0.0075), (0.0, 0.0075)],
                                              "glass", x0=-0.125, closed=True)])


def polymer_sheet():
    _reset()
    parts = []
    for k in range(4):
        s = P.box("sheet", (0, 0, 0.0025 * k), (0.4, 0.3, 0.002))
        sub = s.modifiers.new("sub", 'SUBSURF')
        sub.levels = 2
        sub.subdivision_type = 'SIMPLE'
        P.apply_all(s)
        for v in s.data.vertices:
            v.co.z += 0.012 * math.sin(v.co.x * 6 + k) * (abs(v.co.y) / 0.15)
        parts.append(part(s, "plastic_white" if k % 2 else "plastic_black", smooth=50))
    return item("SM_MAT_POLYMER_SHEET", parts)


def raw_hide():
    _reset()
    rnd = random.Random(3)
    pts = []
    for i in range(20):
        a = 2 * math.pi * i / 20
        r = 1.0 + 0.25 * (rnd.random() - 0.5) + (0.25 if i % 5 == 0 else 0.0)
        pts.append((math.cos(a) * 0.45 * r, math.sin(a) * 0.32 * r))
    hide = P.profile_slab("hide", pts, lambda x, z: 0.006, cuts=4)
    P.rotate(hide, 'X', 90)
    for v in hide.data.vertices:
        v.co.z += 0.025 * math.sin(v.co.x * 9) * math.cos(v.co.y * 7)
    parts = [part(hide, "hide", smooth=60)]
    fur = hide.copy()
    fur.data = hide.data.copy()
    bpy.context.collection.objects.link(fur)
    fur.location.z = 0.006
    fur.scale = (0.96, 0.96, 1.0)
    parts.append(part(fur, "fur", smooth=60))
    return item("SM_MAT_RAW_HIDE", parts, res=2048)


def sinew_bundle():
    _reset()
    rnd = random.Random(8)
    parts = []
    for k in range(10):
        y, z = (rnd.random() - 0.5) * 0.012, (rnd.random() - 0.5) * 0.012
        pts = [(-0.12 + 0.24 * i / 8, y + 0.003 * math.sin(i + k), z + 0.003 * math.cos(i * 1.3 + k)) for i in range(9)]
        parts.append(part(P.tube_path("fibre", pts, 0.0016, 6), "sinew_raw", smooth=60))
    parts.append(part(P.torus("tie", (0, 0, 0), 0.01, 0.0015, 'X', 16, 6), "rope", smooth=60))
    return item("SM_MAT_SINEW_STRAND", parts)


def data_core():
    _reset()
    parts = [lathe_z("housing", [(0.0, 0.0), (0.0, 0.03), (0.01, 0.032), (0.11, 0.032), (0.12, 0.028), (0.12, 0.0)], "alloy")]
    for k in range(4):
        a = k * math.pi / 2
        P.boolean_cut(parts[0], P.box("window", (math.cos(a) * 0.03, math.sin(a) * 0.03, 0.06), (0.03, 0.03, 0.07)))
    parts.append(lathe_z("crystal", [(0.012, 0.0), (0.02, 0.018), (0.1, 0.018), (0.108, 0.0)], "elbaite_z", segs=6))
    for z in (0.003, 0.117):   # retaining rings (not end discs: a solid black cap read as a hole)
        parts.append(lathe_z("band", [(z - 0.003, 0.0332), (z + 0.003, 0.0332), (z + 0.003, 0.026),
                                      (z - 0.003, 0.026)], "dark_iron", closed=True))
    return item("SM_TEC_DATA_CORE", parts)


def seal_stamp():
    _reset()
    parts = [lathe_z("die", [(0.0, 0.0), (0.0, 0.02), (0.012, 0.02), (0.016, 0.009), (0.05, 0.0075), (0.06, 0.012),
                             (0.07, 0.0)], "brass")]
    parts.append(lathe_z("handle", [(0.055, 0.0), (0.055, 0.011), (0.075, 0.016), (0.1, 0.012), (0.1, 0.0)],
                         "asterbark_z"))
    for k in range(8):
        a = 2 * math.pi * k / 8
        parts.append(part(P.box("relief", (math.cos(a) * 0.012, math.sin(a) * 0.012, -0.0008), (0.004, 0.0015, 0.0016)),
                          "brass", smooth=0))
    return item("SM_LDR_DOCTRINE_SEAL", parts)


def token():
    _reset()
    parts = [lathe_z("coin", [(0.0, 0.0), (0.0, 0.019), (0.0005, 0.02), (0.0025, 0.02), (0.003, 0.019), (0.003, 0.0)], "brass",
                     segs=48)]
    parts.append(part(P.torus("rim", (0, 0, 0.003), 0.017, 0.0008, 'Z', 48, 6), "brass", smooth=60))
    parts.append(lathe_z("boss", [(0.0025, 0.0), (0.0025, 0.007), (0.0036, 0.0055), (0.0036, 0.0)], "elbaite_z",
                         segs=6))
    return item("SM_LDR_PROOF_TOKEN", parts)


def sewing_kit():
    _reset()
    parts = [soft_box("roll", (0, 0, 0.02), (0.16, 0.06, 0.04), "fiberweave", bev=0.018)]   # Cloth Patch roll
    strap = [(0.0, 0.032 * math.cos(2 * math.pi * i / 32), 0.02 + 0.0215 * math.sin(2 * math.pi * i / 32))
             for i in range(33)]
    st = P.tube_path("strap", strap, 0.003, 8)
    st.scale = (3.0, 1, 1)
    P.apply_all(st)
    parts.append(part(st, "cord", smooth=60))
    for k in range(3):
        parts.append(part(P.cylinder_between("needle", (-0.05 + k * 0.012, -0.031, 0.025), (-0.01 + k * 0.012, -0.031, 0.03),
                                             0.0006, 6), "steel", smooth=0))
    parts.append(lathe_x("spool", [(0.0, 0.006), (0.0, 0.01), (0.004, 0.01), (0.004, 0.008), (0.02, 0.008), (0.02, 0.01),
                                   (0.024, 0.01), (0.024, 0.006)], "glassbark", x0=0.03, y=-0.035, z=0.012,
                          closed=True))
    return item("SM_EQP_SEWING_KIT", parts)


def water_filter():
    _reset()
    parts = [lathe_z("body", [(0.0, 0.0), (0.0, 0.019), (0.12, 0.019), (0.13, 0.012), (0.13, 0.0)], "plastic_blue")]
    parts.append(lathe_z("grip", [(0.02, 0.0195), (0.09, 0.0195), (0.09, 0.0), (0.02, 0.0)], "plastic_black"))
    parts.append(lathe_z("cap", [(0.128, 0.0), (0.128, 0.011), (0.15, 0.009), (0.155, 0.0)], "plastic_white"))
    parts.append(lathe_z("inlet", [(-0.012, 0.0), (-0.012, 0.012), (0.002, 0.015), (0.002, 0.0)], "plastic_white"))
    return item("SM_EQP_WATER_FILTER", parts)


def drag_sled():
    """Plank toboggan (Tier 0 drag-haul): Glassbark planks steamed and
    bent up into a curl at the front, Glassbark crossbars, fibre-cord
    side rails and towline."""
    _reset()

    def lift(x):
        return 0.24 * max(0.0, (x - 0.3) / 0.32) ** 2

    def slope(x):
        return 0.48 * max(0.0, x - 0.3) / 0.32 ** 2

    t, pw, n = 0.012, 0.142, 26
    parts = []
    for k in range(4):
        y0 = -0.29 + k * (pw + 0.0047) + pw / 2
        secs = []
        for i in range(n):
            x = -0.62 + 1.24 * i / (n - 1)
            secs.append((x, [(-pw / 2, 0.0), (pw / 2, 0.0), (pw / 2, t), (-pw / 2, t)]))
        pl = P.loft("plank", secs)
        for v in pl.data.vertices:      # bend along the curl, thickness kept normal to it
            x, h = v.co.x, v.co.z
            k = 1.0 / math.sqrt(1.0 + slope(x) ** 2)
            v.co.y += y0
            v.co.x = x - h * slope(x) * k
            v.co.z = lift(x) + h * k
        pl.data.update()
        parts.append(part(pl, "glassbark", 0.002, 2, smooth=40))
    for x in (-0.5, -0.12, 0.24):
        z = lift(x) + t + 0.011
        parts.append(part(P.box("crossbar", (x, 0, z), (0.035, 0.6, 0.022)), "glassbark_y", 0.003, 2))
    for s in (-1, 1):
        pts = [(-0.58, s * 0.3, lift(-0.58) + 0.03), (-0.12, s * 0.302, 0.036), (0.24, s * 0.302, lift(0.24) + 0.036),
               (0.5, s * 0.3, lift(0.5) + 0.03), (0.6, s * 0.29, lift(0.6) + 0.02)]
        parts.append(part(P.tube_path("rail", pts, 0.0045, 8), "cord", smooth=60))
    zl = lift(0.62)
    pts = [(0.6, -0.24, zl), (0.75, -0.16, zl - 0.08), (1.0, 0.0, 0.06), (0.75, 0.16, zl - 0.08), (0.6, 0.24, zl)]
    parts.append(part(P.tube_path("towline", pts, 0.006, 8), "cord", smooth=60))
    return item("SM_EQP_DRAG_SLED", parts, res=2048, kind="tool")


def travois():
    """Travois: two Glassbark poles crossed at the harness end, Glassbark
    crossbars lashed with sinew, a rawhide bed."""
    _reset()
    parts = []
    for y in (-0.35, 0.35):
        parts.append(part(P.cylinder_between("pole", (-1.2, y * 1.6, 0.03), (1.4, y * 0.15, 0.6), 0.025, 12,
                                             radius1=0.02), "glassbark", smooth=60))
    for k, x in enumerate((-0.9, -0.5, -0.1)):
        t = (x + 1.2) / 2.6
        yy = 0.35 * 1.6 * (1 - t) + 0.35 * 0.15 * t
        z = 0.03 + 0.57 * t
        parts.append(part(P.cylinder_between("cross", (x, -yy, z), (x, yy, z), 0.018, 10), "glassbark_y", smooth=60))
        parts.append(ML.lash(x - 0.02, x + 0.02, 0.022, "sinew", y=-yy, z=z))
        parts.append(ML.lash(x - 0.02, x + 0.02, 0.022, "sinew", y=yy, z=z))
    hide = P.profile_slab("bed", [(-0.95, -0.42), (-0.05, -0.28), (-0.05, 0.28), (-0.95, 0.42)], lambda x, z: 0.005, cuts=3)
    P.rotate(hide, 'X', 90)
    hide.rotation_euler.y = math.radians(-12.4)
    hide.location.z = 0.18
    P.apply_all(hide)
    parts.append(part(hide, "rawhide", smooth=40))
    return item("SM_EQP_TRAVOIS", parts, res=2048, kind="tool")


def barding():
    _reset()
    parts = []
    for k, (x, w) in enumerate(((-0.35, 0.9), (0.0, 1.0), (0.35, 0.9))):
        secs = []
        for i in range(13):
            a = math.pi * (0.15 + 0.7 * i / 12)
            secs.append((math.cos(a) * 0.45 * w, math.sin(a) * 0.4))
        pts = []
        for i in range(13):
            ax = math.pi * (0.15 + 0.7 * i / 12)
            pts.append((x - 0.16 + 0.32 * 0, math.cos(ax) * 0.45 * w, math.sin(ax) * 0.4))
        plate_secs = []
        for j, dx in enumerate((-0.17, 0.17)):
            outer = [(math.cos(math.pi * (0.15 + 0.7 * i / 12)) * 0.45 * w, math.sin(math.pi * (0.15 + 0.7 * i / 12)) * 0.4)
                     for i in range(13)]
            inner = [(a * 0.96, b * 0.96) for a, b in reversed(outer)]
            plate_secs.append((x + dx, outer + inner))
        pl = P.loft("plate", plate_secs)
        parts.append(part(pl, "iron" if k == 1 else "boiled", 0.004, 2, smooth=40))
    for k in range(10):
        a = math.pi * (0.2 + 0.6 * k / 9)
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.008, location=(0.0, math.cos(a) * 0.452, math.sin(a) * 0.402),
                                             segments=10, ring_count=6)
        parts.append(part(bpy.context.active_object, "brass", smooth=60))
    return item("SM_EQP_HEAVY_BARDING", parts, res=2048, kind="armor")


def militia_kit():
    return scan_item("SM_KIT_MILITIA_BASIC", "ammo_box")


# ─── Registry ───────────────────────────────────────────────────────

B = {}
# Clothing (folded garments + footwear)
B.update({
    "COS_SHIRT_TSHIRT": lambda: folded("SM_COS_SHIRT_TSHIRT", "jersey_grey", 0.3, 0.24, 0.035, collar=True),
    "COS_SHIRT_LONGSLEEVE": lambda: folded("SM_COS_SHIRT_LONGSLEEVE", "jersey_navy", 0.3, 0.25, 0.04, collar=True),
    "COS_SHIRT_SLEEVELESS": lambda: folded("SM_COS_SHIRT_SLEEVELESS", "jersey_white", 0.28, 0.22, 0.025),
    "COS_SHIRT_BUTTONUP": lambda: folded("SM_COS_SHIRT_BUTTONUP", "linen_blue", 0.3, 0.25, 0.035, collar=True,
                                         pocket="linen_blue"),
    "COS_HOODIE": lambda: folded("SM_COS_HOODIE", "fleece_grey", 0.34, 0.28, 0.07, collar=True, pocket="fleece_grey",
                                 layers=4),
    "COS_JACKET_BOMBER": lambda: folded("SM_COS_JACKET_BOMBER", "nylon_olive", 0.35, 0.3, 0.07, collar=True,
                                        cuff="jersey_black", layers=4),
    "COS_JACKET_DENIM": lambda: folded("SM_COS_JACKET_DENIM", "denim", 0.35, 0.3, 0.06, collar=True, pocket="denim",
                                       layers=4),
    "COS_PANTS_CARGO": lambda: folded("SM_COS_PANTS_CARGO", "linen_khaki", 0.36, 0.26, 0.06, pocket="linen_khaki", layers=4),
    "COS_PANTS_JEANS": lambda: folded("SM_COS_PANTS_JEANS", "denim", 0.36, 0.26, 0.055, layers=4),
    "COS_SHORTS_ATHLETIC": lambda: folded("SM_COS_SHORTS_ATHLETIC", "jersey_black", 0.26, 0.2, 0.025, cuff="jersey_white"),
    "COS_SHORTS_CARGO": lambda: folded("SM_COS_SHORTS_CARGO", "linen_khaki", 0.28, 0.22, 0.035, pocket="linen_khaki"),
    "COS_UNDERWEAR_BOXERS": lambda: folded("SM_COS_UNDERWEAR_BOXERS", "jersey_navy", 0.2, 0.16, 0.018, cuff="jersey_white",
                                           layers=2),
    "COS_UNDERWEAR_BRIEFS": lambda: folded("SM_COS_UNDERWEAR_BRIEFS", "jersey_white", 0.16, 0.13, 0.014, layers=2),
    "COS_UNDERWEAR_PANTIES": lambda: folded("SM_COS_UNDERWEAR_PANTIES", "jersey_red", 0.14, 0.12, 0.012, layers=2),
    "COS_BRA_SPORTS": lambda: folded("SM_COS_BRA_SPORTS", "jersey_black", 0.2, 0.15, 0.02, cuff="jersey_grey", layers=2),
    "COS_BOOTS_HIKING": lambda: footwear("SM_COS_BOOTS_HIKING", 0.3, 0.11, 0.11, 0.17, "leather_brown", "sole"),
    "COS_BOOTS_TACTICAL": lambda: footwear("SM_COS_BOOTS_TACTICAL", 0.3, 0.105, 0.11, 0.22, "leather_black", "sole",
                                           toe="nylon_black"),
    "COS_SHOES_RUNNING": lambda: footwear("SM_COS_SHOES_RUNNING", 0.29, 0.105, 0.085, 0.095, "waffle_blue", "sole_white"),
    "COS_SHOES_TENNIS": lambda: footwear("SM_COS_SHOES_TENNIS", 0.29, 0.1, 0.075, 0.085, "linen_white", "sole_white",
                                         toe="sole_white"),
})
# Armour / rigs / packs
B.update({
    "EQP_BOILED_LEATHER_VEST": lambda: vest("SM_EQP_BOILED_LEATHER_VEST", "boiled", "tawed",
                                            webbing=False, plates=False, laced=True),
    "EQP_COMPOSITE_VEST": lambda: vest("SM_EQP_COMPOSITE_VEST", "nylon_coyote", "nylon_coyote"),
    "EQP_LIGHT_ARMOR_VEST": lambda: vest("SM_EQP_LIGHT_ARMOR_VEST", "nylon_black", "nylon_black", plates=False),
    "EQP_SCAVENGER_COMPOSITE_VEST": lambda: vest("SM_EQP_SCAVENGER_COMPOSITE_VEST", "nylon_olive", "leather_brown"),
    "RIG_RECON_PLATE": lambda: vest("SM_RIG_RECON_PLATE", "nylon_olive", "nylon_olive", folder=RIGS),
    "RIG_PATROL": lambda: chest_rig("SM_RIG_PATROL", "nylon_coyote", 3),
    "RIG_FIBERWEAVE": lambda: chest_rig("SM_RIG_FIBERWEAVE", "fiberweave", 2, strap="fiberweave"),
    "RIG_SCAVENGER": lambda: chest_rig("SM_RIG_SCAVENGER", "nylon_grey", 3),
    "RIG_LEATHER_BANDOLIER": lambda: bandolier("SM_RIG_LEATHER_BANDOLIER"),
    "PACK_FIELD_SATCHEL": lambda: backpack("SM_PACK_FIELD_SATCHEL", "fiberweave", "tawed", w=0.3, d=0.1, h=0.24,
                                           lid=True, side=False, strap="tawed", buckle="dark_iron"),
    "PACK_LEATHER_KNAPSACK": lambda: backpack("SM_PACK_LEATHER_KNAPSACK", "boiled", None, w=0.3, d=0.16, h=0.38,
                                              lid=False, side=False, drawstring=True, strap="tawed",
                                              buckle="dark_iron", cord="sinew"),
    "PACK_SCRAP_BACKPACK": lambda: backpack("SM_PACK_SCRAP_BACKPACK", "nylon_grey", "denim", w=0.3, d=0.18, h=0.42,
                                            patch="hessian"),
    "PACK_PATROL_RUCKSACK": lambda: backpack("SM_PACK_PATROL_RUCKSACK", "nylon_olive", "nylon_olive", w=0.34, d=0.22, h=0.5),
    "PACK_OUTPOST_HAULER": lambda: backpack("SM_PACK_OUTPOST_HAULER", "nylon_coyote", "nylon_coyote", w=0.38, d=0.26, h=0.6),
    "PACK_VANGUARD_ASSAULT": lambda: backpack("SM_PACK_VANGUARD_ASSAULT", "nylon_black", "nylon_grey", w=0.33, d=0.22,
                                              h=0.5, back_panel="plastic_black"),
    "PACK_EXPEDITION_LONGHAUL": lambda: backpack("SM_PACK_EXPEDITION_LONGHAUL", "nylon_olive", "nylon_coyote", w=0.36,
                                                 d=0.26, h=0.72, frame=True),
})
# Food
B.update({
    "FOD_RAW_MEAT": lambda: meat_slab("SM_FOD_RAW_MEAT", "meat_raw", 0.2, 0.13, 0.035, seed=1),
    "FOD_COURSER_MEAT": lambda: meat_slab("SM_FOD_COURSER_MEAT", "meat_raw", 0.22, 0.12, 0.045, bone=True, seed=2),
    "FOD_DRAY_MEAT": lambda: meat_slab("SM_FOD_DRAY_MEAT", "meat_dark", 0.32, 0.2, 0.06, seed=3),
    "FOD_COOKED_MEAT": lambda: meat_slab("SM_FOD_COOKED_MEAT", "meat_cooked", 0.19, 0.12, 0.03, bone=True, seed=4),
    "FOD_JERKY_STRIP": jerky,
    "FOD_LATTICE_TUBER": lattice_tuber,
    "FOD_TUBER_CRATE": tuber_crate,
    "FOD_FIELD_RATION": lambda: scan_item("SM_FOD_FIELD_RATION", "long_life_food", FOOD,
                                          keep={"long_life_food_beans"}, kind="food"),
    "FOD_GRAIN_SACK": grain_sack,
    "FOD_HOT_PORRIDGE": lambda: bowl_of("SM_FOD_HOT_PORRIDGE", "porridge"),
    "FOD_REED_PORRIDGE": lambda: bowl_of("SM_FOD_REED_PORRIDGE", "reed_porridge"),
    "FOD_TUBER_STEW": lambda: bowl_of("SM_FOD_TUBER_STEW", "stew", chunks=["tuber_flesh", "rustcap"]),
    "FOD_MAWCAP_CAP": mushroom,
    "FOD_AROMA_POD": pod,
    "FOD_NULLMINT_NODE": nullmint,
})
# Handheld
B.update({
    "CMP_BAFFLE_CORE": baffle_core,
    "CMP_BARREL_ASSEMBLY": barrel_assembly,
    "CMP_BARREL_BLANK": lambda: barrel_assembly(blank=True),
    "CMP_BOLT_GROUP": bolt_group,
    "CMP_MAG_BODY": mag_body,
    "CMP_RECEIVER_FRAME": receiver_frame,
    "CMP_TRIGGER_GROUP": trigger_group_part,
    "CMP_PISTOL_CASING_SET": lambda: casing_set("SM_CMP_PISTOL_CASING_SET", "9mm"),
    "CMP_RIFLE_CASING_SET": lambda: casing_set("SM_CMP_RIFLE_CASING_SET", "556"),
    "CMP_SNIPER_CASING_SET": lambda: casing_set("SM_CMP_SNIPER_CASING_SET", "338", n=6),
    "CMP_SHOT_HULL_SET": lambda: casing_set("SM_CMP_SHOT_HULL_SET", hull=True, n=6),
    "CMP_GOURD_POUCH": gourd,
    "CMP_RESIN_POUCH": lambda: pouch("SM_CMP_RESIN_POUCH", "resin_leather", tie_kind="sinew"),
    "CMP_SCRAP_PLASTIC_TUB": plastic_tub,
    "CON_ABRASIVE_GRIT_BAG": lambda: pouch("SM_CON_ABRASIVE_GRIT_BAG", "fiberweave", w=0.12, h=0.16),
    "CON_ABRASIVE_PAD": lambda: (_reset(), item("SM_CON_ABRASIVE_PAD",
                                                [soft_box("pad", (0, 0, 0.006), (0.15, 0.1, 0.012), "grit_wax",
                                                          bev=0.003, lump=0.001)]))[1],
    "CON_BATTERY_CELL": battery,
    "CON_CLOTH_WIPES_BUNDLE": wipes,
    "CON_CONTACT_CLEANER_CAN": lambda: scan_item("SM_CON_CONTACT_CLEANER_CAN", "lubricant_spray"),
    "CON_DEGREASER_SPRAY": lambda: scan_item("SM_CON_DEGREASER_SPRAY", "multi_cleaner_bottle"),
    "CON_SOLVENT_BOTTLE": lambda: scan_item("SM_CON_SOLVENT_BOTTLE", "bleach_bottle"),
    "CON_POLISH_PASTE": lambda: scan_item("SM_CON_POLISH_PASTE", "cleaner_tin_01"),
    "CON_FIBER_TAPE_ROLL": lambda: tape_roll("SM_CON_FIBER_TAPE_ROLL", 0.055, 0.038, 0.048, "duct"),
    "CON_SEAL_TAPE_ROLL": lambda: tape_roll("SM_CON_SEAL_TAPE_ROLL", 0.018, 0.011, 0.012, "plastic_white",
                                            core="plastic_white"),
    "CON_FILTER_INSERT": filter_insert,
    "CON_FILTER_MEMBRANE": membrane,
    "CON_FILTER_PELLETS_POUCH": lambda: pouch("SM_CON_FILTER_PELLETS_POUCH", "nylon_olive", w=0.08, h=0.1),
    "CON_FUSE_LINK": fuse,
    "CON_LUBE_PACKET": lambda: packet("SM_CON_LUBE_PACKET", "foil"),
    "CON_LUBE_TUBE": lambda: squeeze_tube("SM_CON_LUBE_TUBE", "aluminum", "plastic_red"),
    "CON_PATCH_STRIP": patch_strip,
    "CON_THREADLOCK_VIAL": lambda: vial("SM_CON_THREADLOCK_VIAL", "plastic_white", "plastic_red"),
    "EQP_MULTI_TOOL": lambda: scan_item("SM_EQP_MULTI_TOOL", "pliers", rot=[('Y', 90)], kind="tool"),
    "EQP_RESPIRATOR": lambda: scan_item("SM_EQP_RESPIRATOR", "old_gas_mask", kind="armor", crop_z=-0.2),
    "EQP_BEAST_RESPIRATOR": lambda: scan_item("SM_EQP_BEAST_RESPIRATOR", "old_gas_mask", kind="armor", crop_z=-0.2),
    "EQP_SEWING_KIT": sewing_kit,
    "EQP_THERMAL_UNDERLAYER": lambda: folded("SM_EQP_THERMAL_UNDERLAYER", "fleece_olive", 0.3, 0.25, 0.05, collar=True,
                                             folder=HAND, layers=3),
    "EQP_FIELD_JACKET": lambda: folded("SM_EQP_FIELD_JACKET", "linen_olive", 0.36, 0.3, 0.075, collar=True,
                                       pocket="linen_olive", folder=HAND, layers=4),
    "EQP_WATER_FILTER": water_filter,
    "EQP_DRAG_SLED": drag_sled,
    "EQP_TRAVOIS": travois,
    "EQP_HEAVY_BARDING": barding,
    "KIT_MILITIA_BASIC": militia_kit,
    "LDR_DOCTRINE_SEAL": seal_stamp,
    "LDR_PROOF_TOKEN": token,
    # every MAT_* raw material (SM_MAT_*) is built by qr_build_photoreal_materials.py
    "TEC_DATA_CORE": data_core,
    # a snapped-off corner of a scanned mainboard (memory chips + caps)
    "TEC_INTEL_FRAGMENT": lambda: scan_item("SM_TEC_INTEL_FRAGMENT", "circuit_board", kind="tech",
                                            snap=[((0.0, 0.01, 0.0), (-0.25, 1.0, 0.0)),
                                                  ((0.04, 0.0, 0.0), (1.0, 0.3, 0.0)),
                                                  ((0.0, -0.05, 0.0), (0.7, 0.7, 0.0))]),
    "TEC_REMNANT_MODULE": lambda: scan_item("SM_TEC_REMNANT_MODULE", "vintage_spacecraft_instrument", kind="tech"),
})
BUILDERS = B


def main(only=None):
    for k, fn in BUILDERS.items():
        if only and k not in only:
            continue
        print(f"[photoreal items] {k}")
        try:
            fn()
        except Exception as e:   # keep the batch going; report at the end
            import traceback
            traceback.print_exc()
            print(f"[photoreal items] FAILED {k}: {e}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    main(set(argv) or None)
