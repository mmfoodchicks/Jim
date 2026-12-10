"""
Quiet Rift: Enigma -- photoreal ammunition + weapon attachments
(Blender 5.x headless).

Ammo items are batches, so each AMO_* mesh is an open carton of real-
dimension cartridges (brass cases, copper / lead projectiles, plastic
shotgun hulls) -- readable on the ground and in the inventory, true size
in the hand. Attachments are modelled at real size on the same parts
library as the guns (qr_build_photoreal_guns). Everything bakes to one
BC / N / ORM atlas per mesh via qr_pbr_pipeline and lands in
Content/Meshes/attachments_ammo.

Run headless (regenerate_all_fbx.bat runs it after the old generators):
    blender --background --python qr_build_photoreal_ammo_att.py
    blender --background --python qr_build_photoreal_ammo_att.py -- AMO_RIFLE
Env: QR_PREVIEW_DIR, QR_PREVIEW_ONLY, QR_PREVIEW_VIEW as for the guns.
"""

import bpy
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qr_pbr_pipeline as P  # noqa: E402
import qr_build_photoreal_guns as G  # noqa: E402

FOLDER = "attachments_ammo"
SRC = "qr_build_photoreal_ammo_att.py"
G.PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")

_M = {}


def _reset():
    P.reset_scene()
    _M.clear()
    G._MATS.clear()


def mat(kind):
    if kind in _M:
        return _M[kind]
    A = P.ambientcg
    S = P.scan_material
    if kind == "case":         # cartridge brass
        m = S("CaseBrass", A("Metal048A"), scale=20.0, hue_sat_val=(0.5, 0.8, 1.0), tint=(0.9, 0.74, 0.46),
              rough_add=0.02)
    elif kind == "nickel":
        m = S("Nickel", A("Metal050B"), scale=20.0, tint=(0.85, 0.85, 0.86))
    elif kind == "jacket":     # copper FMJ jacket
        m = S("Jacket", A("Metal047A"), scale=20.0, tint=(1.0, 0.8, 0.62))
    elif kind == "lead":
        m = P.flat_material("Lead", (0.32, 0.33, 0.35), rough=0.5, metal=0.85)
    elif kind == "primer":
        m = P.flat_material("Primer", (0.75, 0.72, 0.66), rough=0.3, metal=1.0)
    elif kind == "hull_red":
        m = S("HullRed", A("Plastic018B"), scale=12.0, tint=(0.78, 0.09, 0.07), rough_add=0.05)
    elif kind == "card":
        m = S("Carton", A("Cardboard002"), scale=6.0)
    elif kind == "card_olive":
        m = S("CartonOlive", A("Cardboard002"), scale=6.0, hue_sat_val=(0.62, 0.6, 0.8),
              tint=(0.62, 0.66, 0.48))
    elif kind == "card_white":
        m = S("CartonWhite", A("Cardboard002"), scale=6.0, hue_sat_val=(0.5, 0.15, 1.35))
    elif kind == "card_black":
        m = S("CartonBlack", A("Cardboard002"), scale=6.0, hue_sat_val=(0.5, 0.2, 0.25))
    elif kind == "band_red":
        m = P.flat_material("BandRed", (0.55, 0.06, 0.05), rough=0.6)
    elif kind == "band_blue":
        m = P.flat_material("BandBlue", (0.06, 0.16, 0.42), rough=0.6)
    elif kind == "band_yellow":
        m = P.flat_material("BandYellow", (0.75, 0.55, 0.06), rough=0.6)
    elif kind == "tray":       # moulded plastic cartridge tray
        m = S("Tray", A("Plastic018B"), scale=10.0, tint=(0.9, 0.9, 0.88))
    else:
        return G.mat(kind)
    _M[kind] = m
    return m


def part(obj, kind, bev=0.0, seg=2, angle=30, smooth=45):
    if bev:
        P.bevel(obj, bev, seg, angle)
    P.apply_all(obj)
    if smooth:
        P.shade_smooth_auto(obj, smooth)
    P.assign(obj, mat(kind))
    return obj


def lathe_z(name, prof, kind, x=0.0, y=0.0, z0=0.0, segs=24):
    o = P.lathe(name, [(z0 + a, r) for a, r in prof], segs, axis='Z')
    o.location = (x, y, 0)
    return part(o, kind, smooth=50)


# ─── Cartridges (standing, base at z0; metres) ──────────────────────

# (rim_r, case_len, body_r0, body_r1, shoulder_z, neck_z, neck_r, bullet_r, oal, tip)
CALIBERS = {
    "9mm":   (0.00495, 0.01915, 0.0049, 0.00483, None, None, 0.00483, 0.00451, 0.0297, "round"),
    "45acp": (0.0060, 0.0228, 0.00602, 0.00598, None, None, 0.00598, 0.00573, 0.0324, "flat"),
    "556":   (0.00478, 0.0447, 0.00480, 0.00450, 0.0365, 0.0388, 0.00320, 0.00285, 0.0574, "spitzer"),
    "762":   (0.00601, 0.0512, 0.00597, 0.00568, 0.0396, 0.0436, 0.00434, 0.00391, 0.0710, "spitzer"),
    "338":   (0.00745, 0.0692, 0.00741, 0.00710, 0.0540, 0.0600, 0.00490, 0.00430, 0.0935, "spitzer"),
}


def cartridge(cal, x, y, z0=0.0, bullet_kind="jacket", case_kind="case", segs=20):
    rim, L, b0, b1, sh, nk, nr, br, oal, tip = CALIBERS[cal]
    groove = 0.0012 if sh else 0.0009
    prof = [(0.0, 0.0), (0.0, rim), (0.0012, rim), (0.0016, rim * 0.82), (0.0016 + groove, rim * 0.82),
            (0.0016 + groove + 0.0008, b0)]
    if sh:
        prof += [(sh, b1), (nk, nr), (L, nr), (L, br * 0.9), (L - 0.001, 0.0)]
    else:
        prof += [(L, b1), (L, br * 0.92), (L - 0.001, 0.0)]
    out = [lathe_z("case", prof, case_kind, x, y, z0, segs)]
    # projectile from inside the mouth to the tip
    blen = oal - L
    seat = 0.004 if sh else 0.003
    bp = [(L - seat, 0.0), (L - seat, br)]
    ogive = blen * (0.75 if tip == "spitzer" else 0.55)
    bp.append((L + blen - ogive, br))
    n = 8
    for i in range(1, n + 1):
        u = i / n
        if tip == "flat" and u > 0.85:
            r = br * 0.45
        else:
            r = br * math.sqrt(max(0.0, 1.0 - u * u)) if tip != "spitzer" else br * (1.0 - u) ** 0.65
            r = max(r, br * (0.1 if tip == "spitzer" else 0.3))
        bp.append((L + blen - ogive + ogive * u, r))
    bp.append((oal, 0.0))
    out.append(lathe_z("bullet", bp, bullet_kind, x, y, z0, segs))
    return out


def shell_12ga(x, y, z0=0.0, segs=24):
    out = [lathe_z("head", [(0, 0), (0, 0.0112), (0.0015, 0.0112), (0.0015, 0.0105), (0.012, 0.0104),
                            (0.012, 0.0)], "case", x, y, z0, segs)]
    out.append(lathe_z("hull", [(0.0115, 0.0), (0.0115, 0.01025), (0.066, 0.0101), (0.069, 0.0094),
                                (0.0695, 0.004), (0.0675, 0.0)], "hull_red", x, y, z0, segs))
    out.append(lathe_z("primer", [(-0.0002, 0), (-0.0002, 0.0028), (0.0004, 0.0028), (0.0004, 0)], "primer",
                       x, y, z0, 16))
    return out


def carton(name, nx, ny, pitch, round_fn, box_h, card, band, lid=True, res=1024):
    """Open carton of rounds standing in a moulded tray."""
    _reset()
    wx, wy = nx * pitch + 0.006, ny * pitch + 0.006
    wall = 0.0012
    parts = []
    # Box: bottom + 4 walls (cardboard)
    parts.append(part(P.box("bottom", (0, 0, wall / 2), (wx, wy, wall)), card, smooth=0))
    for sx in (-1, 1):
        parts.append(part(P.box("wall", (sx * (wx / 2 - wall / 2), 0, box_h / 2), (wall, wy, box_h)), card, smooth=0))
    for sy in (-1, 1):
        parts.append(part(P.box("wall", (0, sy * (wy / 2 - wall / 2), box_h / 2), (wx, wall, box_h)), card,
                          smooth=0))
    # Printed band round the box
    for sy in (-1, 1):
        parts.append(part(P.box("band", (0, sy * (wy / 2 + 0.0002), box_h * 0.55), (wx * 0.999, 0.0006, box_h * 0.32)),
                          band, smooth=0))
    if lid:   # lid hinged on the back (+Y) top edge, opened past vertical
        lid_o = P.box("lid", (0, 0, wy / 2), (wx, wall, wy))
        lid_o.rotation_euler.x = math.radians(-18)
        lid_o.location = (0, wy / 2, box_h)
        parts.append(part(lid_o, card, smooth=0))
    # Tray + rounds
    parts.append(part(P.box("tray", (0, 0, box_h * 0.45), (wx - 2 * wall, wy - 2 * wall, 0.0015)), "tray", smooth=0))
    for i in range(nx):
        for j in range(ny):
            x = -nx * pitch / 2 + pitch * (i + 0.5)
            y = -ny * pitch / 2 + pitch * (j + 0.5)
            parts += round_fn(x, y, wall)
    return G.assemble(name, parts, grip=(0, 0, box_h * 0.5), res=res, folder=FOLDER, kind="ammo", source=SRC)


# ─── Attachments ────────────────────────────────────────────────────

def suppressor():
    _reset()
    L, r = 0.175, 0.019
    prof = [(0, 0), (0, 0.0125), (0.012, 0.0125), (0.012, 0.0165), (0.03, 0.0165), (0.034, r), (L - 0.006, r),
            (L, r - 0.004), (L, 0.006), (L - 0.003, 0.005), (L - 0.003, 0)]
    can = G.lathe_part("can", prof, "coat", 0.0, -0.03, 40)
    parts = [can]
    for k in range(14):   # knurled mount collar
        a = k * math.pi / 7
        rib = P.box("knurl", (-0.009, math.cos(a) * 0.0166, math.sin(a) * 0.0166), (0.016, 0.0016, 0.0016))
        rib.rotation_euler.x = a
        P.apply_all(rib)
        parts.append(part(rib, "dark", smooth=0))
    for k in range(6):   # wrench flats
        a = k * math.pi / 3
        parts.append(part(P.box("flat", (-0.024, math.cos(a) * 0.0128, math.sin(a) * 0.0128), (0.008, 0.004, 0.004)),
                          "dark", smooth=0))
    return G.assemble("SM_ATT_SUPPRESSOR", parts, grip=(0, 0, 0), muzzle=(L - 0.03, 0, 0), res=1024,
                      folder=FOLDER, kind="attachment", source=SRC)


def compensator():
    _reset()
    parts = G.muzzle_brake(0.0, 0.0, 0.0115, 0.058, "dark", ports=3)
    for k in range(3):   # top relief ports
        P.boolean_cut(parts[0], P.cylinder_between("top_port", (0.012 + k * 0.014, 0, 0.004), (0.012 + k * 0.014, 0, 0.02),
                                                   0.0028, 16))
    parts.append(G.lathe_part("jam_nut", [(0, 0), (0, 0.0125), (0.006, 0.0125), (0.006, 0)], "coat", 0.0, -0.006, 6))
    return G.assemble("SM_ATT_COMPENSATOR", parts, muzzle=(0.058, 0, 0), res=1024, folder=FOLDER,
                      kind="attachment", source=SRC)


def vertical_grip():
    _reset()
    parts = [G.pistol_grip("polymer", top=(0.005, -0.012), angle_deg=4, length=0.095, w=0.03)]
    parts.append(G.part(P.box("clamp", (0.0, 0, -0.004), (0.05, 0.03, 0.014)), "polymer", 0.002))
    parts += G.rail(-0.024, 0.024, 0.003)   # mating rail section (reads as the clamp jaws)
    parts.append(G.part(P.cylinder_between("knob", (0.0, 0.015, -0.006), (0.0, 0.024, -0.006), 0.0065, 20), "dark",
                        0.0008))
    return G.assemble("SM_ATT_VERTICAL_GRIP", parts, grip=(0.0, 0, -0.05), res=1024, folder=FOLDER,
                      kind="attachment", source=SRC)


def stock_pad():
    _reset()
    pad = P.profile_extrude("pad", [(0, 0.06), (0.022, 0.062), (0.026, 0.03), (0.026, -0.03), (0.022, -0.068),
                                    (0, -0.07)], 0.045)
    parts = [G.part(pad, "rubber", 0.006, 3)]
    for k in range(9):
        parts.append(G.part(P.box("rib", (0.027, 0, -0.055 + k * 0.0135), (0.003, 0.04, 0.004)), "rubber", 0.001))
    sleeve = P.profile_extrude("sleeve", [(-0.04, 0.055), (0.002, 0.057), (0.002, -0.062), (-0.04, -0.055)], 0.047)
    P.boolean_cut(sleeve, P.box("inner", (-0.03, 0, -0.003), (0.06, 0.04, 0.1)))
    parts.append(G.part(sleeve, "rubber", 0.003, 2))
    return G.assemble("SM_ATT_STOCK_PAD", parts, grip=(0.0, 0, 0), res=1024, folder=FOLDER,
                      kind="attachment", source=SRC)


def ext_mag():
    _reset()
    parts = G.mag_curved(-0.03, 0.035, 0.0, 0.235, 0.075, w=0.024, kind="polymer", ribs=True)
    parts.append(G.part(P.box("lips", (0.002, 0, 0.004), (0.05, 0.02, 0.008)), "dark", 0.001))
    parts.append(G.part(P.box("round", (0.004, 0, 0.0095), (0.045, 0.0085, 0.006)), "brass", 0.002))
    return G.assemble("SM_ATT_EXT_MAG", parts, grip=(0.0, 0, -0.06), res=1024, folder=FOLDER,
                      kind="attachment", source=SRC)


def red_dot():
    _reset()
    z = 0.042
    parts = G.scope(-0.06, 0.12, z, tube_r=0.016, obj_r=0.018, eye_r=0.018, kind="coat", turrets=False)
    for d, y in (((0, 0, 1), 0.0), ((0, -1, 0), 0.0)):
        parts.append(G.part(P.box("turret", (0.0, -0.02 if d[1] else 0.0, z + (0.02 if d[2] else 0.0)),
                                  (0.018, 0.012 if d[1] else 0.018, 0.012 if d[2] else 0.018)), "coat", 0.002))
    parts.append(G.part(P.box("mount", (0.0, 0, 0.012), (0.06, 0.03, 0.02)), "dark", 0.002))
    parts.append(G.part(P.box("riser", (0.0, 0, 0.024), (0.04, 0.02, 0.012)), "dark", 0.002))
    parts.append(G.part(P.cylinder_between("lever", (0.0, -0.016, 0.008), (0.0, -0.024, 0.006), 0.004, 12), "dark", 0.0005))
    pip = P.cylinder_between("emitter", (-0.0585, 0, z - 0.004), (-0.0575, 0, z - 0.004), 0.0012, 12)
    parts.append(G.part(pip, "red", 0))
    return G.assemble("SM_ATT_RED_DOT", parts, grip=(0.0, 0, 0.0), res=1024, folder=FOLDER,
                      kind="attachment", source=SRC)


def scope_att(name, length, obj_r, shade=0.0):
    _reset()
    z = 0.048
    parts = G.scope(-length * 0.45, length, z, tube_r=0.015, obj_r=obj_r, eye_r=0.02)
    if shade:
        parts.append(G.lathe_part("sunshade", [(0, obj_r), (shade, obj_r), (shade, obj_r - 0.0015), (0, obj_r - 0.0015)],
                                  "coat", z, -length * 0.45 + length, 36))
    parts += G.scope_rings([-length * 0.12, length * 0.2], 0.0, z, 0.015)
    parts.append(G.part(P.box("base", (length * 0.04, 0, 0.003), (length * 0.55, 0.022, 0.006)), "dark", 0.001))
    return G.assemble(name, parts, grip=(0.0, 0, 0.0), res=2048, folder=FOLDER, kind="attachment", source=SRC)


BUILDERS = {
    "AMO_PISTOL": lambda: carton("SM_AMO_PISTOL", 10, 5, 0.0108,
                                 lambda x, y, z: cartridge("9mm", x, y, z), 0.024, "card_white", "band_blue"),
    "AMO_SMG": lambda: carton("SM_AMO_SMG", 10, 5, 0.0108,
                              lambda x, y, z: cartridge("9mm", x, y, z), 0.024, "card_olive", "band_yellow"),
    "AMO_SUBSONIC_PISTOL": lambda: carton("SM_AMO_SUBSONIC_PISTOL", 5, 4, 0.0128,
                                          lambda x, y, z: cartridge("45acp", x, y, z, bullet_kind="lead",
                                                                    case_kind="nickel"),
                                          0.026, "card_black", "band_blue"),
    "AMO_RIFLE": lambda: carton("SM_AMO_RIFLE", 10, 2, 0.0106,
                                lambda x, y, z: cartridge("556", x, y, z), 0.042, "card_olive", "band_yellow"),
    "AMO_DMR": lambda: carton("SM_AMO_DMR", 10, 2, 0.0132,
                              lambda x, y, z: cartridge("762", x, y, z), 0.05, "card", "band_red"),
    "AMO_SNIPER": lambda: carton("SM_AMO_SNIPER", 5, 2, 0.0162,
                                 lambda x, y, z: cartridge("338", x, y, z, case_kind="case"), 0.066, "card_black",
                                 "band_red"),
    "AMO_SHOTGUN": lambda: carton("SM_AMO_SHOTGUN", 5, 5, 0.0232, lambda x, y, z: shell_12ga(x, y, z), 0.05, "card",
                                  "band_red"),
    "ATT_SUPPRESSOR": suppressor,
    "ATT_COMPENSATOR": compensator,
    "ATT_VERTICAL_GRIP": vertical_grip,
    "ATT_STOCK_PAD": stock_pad,
    "ATT_EXT_MAG": ext_mag,
    "ATT_RED_DOT": red_dot,
    "ATT_4X_SCOPE": lambda: scope_att("SM_ATT_4X_SCOPE", 0.27, 0.021),
    "ATT_8X_SCOPE": lambda: scope_att("SM_ATT_8X_SCOPE", 0.33, 0.027),
    "ATT_16X_SCOPE": lambda: scope_att("SM_ATT_16X_SCOPE", 0.40, 0.032, shade=0.06),
}


def main(only=None):
    for k, fn in BUILDERS.items():
        if only and k not in only:
            continue
        print(f"[photoreal ammo/att] {k}")
        fn()


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    main(set(argv) or None)
