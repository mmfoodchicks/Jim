"""
Quiet Rift: Enigma -- photoreal firearms (Blender 5.x headless).

Replaces the box-and-stick placeholder guns in Content/Meshes/weapons_assets
with real-size, PBR-textured models that follow the qr_pbr_pipeline
contract (+X muzzle, +Z up, origin + SOCKET_Grip at the firing hand,
SOCKET_Muzzle at the bore exit).

Sources:
  WPN_SERVICE_PISTOL   Poly Haven "service_pistol" (CC0 photoscan-grade)
  WPN_BOLT_SNIPER      Poly Haven "bolt_action_rifle_7_62" (CC0)
  WPN_SMG_COMPACT      modelled here, ambientCG scanned finishes
  WPN_CARBINE          modelled here
  WPN_DMR              modelled here
  WPN_PUMP_SHOTGUN     modelled here
  WPN_LONGRANGE_SNIPER modelled here

Run headless (regenerate_all_fbx.bat runs it after the old generators):
    blender --background --python qr_build_photoreal_guns.py
    blender --background --python qr_build_photoreal_guns.py -- WPN_DMR   (one gun)
"""

import bpy
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qr_pbr_pipeline as P  # noqa: E402
from mathutils import Vector  # noqa: E402

FOLDER = "weapons_assets"
PREVIEW_DIR = os.environ.get("QR_PREVIEW_DIR")   # optional review renders


# ─── Scanned guns ───────────────────────────────────────────────────

def _import_gltf(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    for o in new:
        o.select_set(False)
    return {o.name: o for o in new}


def _centroid(obj, pred):
    pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    sel = [p for p in pts if pred(p)]
    if not sel:
        return None
    return sum(sel, Vector()) / len(sel)


def _finish_scan(obj, mesh_name, grip, muzzle, source, keep_names):
    P.set_origin(obj, grip)
    muzzle = Vector(muzzle) - Vector(grip)
    slots = P.export_scan_textures(obj, mesh_name, FOLDER, max_res=2048)
    sockets = [P.socket("Grip", (0, 0, 0)), P.socket("Muzzle", muzzle)]
    rec = P.finish_static(obj, mesh_name, FOLDER, slots, source, sockets, collision='hull',
                          extra={"kind": "firearm"})
    if PREVIEW_DIR:
        P.render_preview([obj], os.path.join(PREVIEW_DIR, mesh_name + ".png"))
    return rec


def build_service_pistol():
    P.reset_scene()
    objs = _import_gltf(P.polyhaven_model("service_pistol", "2k"))
    keep = ["service_pistol_pistol_a", "service_pistol_slide_a",
            "service_pistol_hammer_a", "service_pistol_trigger_a"]
    for n, o in objs.items():
        if o.type == 'MESH' and n not in keep:
            bpy.data.objects.remove(o, do_unlink=True)
    parts = [objs[n] for n in keep]
    for o in parts:
        o.parent = None
    gun = P.join(parts, "SM_WPN_SERVICE_PISTOL")
    P.apply_all(gun)
    for o in list(bpy.data.objects):
        if o.type == 'EMPTY':
            bpy.data.objects.remove(o, do_unlink=True)
    mn, mx = P.bounds([gun])
    # Grip = centre of the stock panel area below the slide, behind the
    # trigger guard; muzzle = front face of the barrel on the bore line.
    grip = _centroid(gun, lambda p: p.z < mn.z + 0.06 and p.x < mn.x + 0.07) or Vector((0, 0, 0))
    grip.y = 0.0
    bore = _centroid(gun, lambda p: p.x > mx.x - 0.004)
    muzzle = Vector((mx.x, 0.0, bore.z if bore else mx.z - 0.015))
    return _finish_scan(gun, "SM_WPN_SERVICE_PISTOL", grip, muzzle,
                        "Poly Haven 'Service Pistol' by Mateusz Sadek (CC0)", keep)


def build_bolt_sniper():
    P.reset_scene()
    objs = _import_gltf(P.polyhaven_model("bolt_action_rifle_7_62", "2k"))
    keep = ["bolt_action_rifle_7_62", "bolt_action_rifle_7_62_bolt_a",
            "bolt_action_rifle_7_62_trigger", "bolt_action_rifle_7_62_scope",
            "bolt_action_rifle_7_62_wrap"]
    for n, o in objs.items():
        if o.type == 'MESH' and n not in keep:
            bpy.data.objects.remove(o, do_unlink=True)
    parts = [objs[n] for n in keep]
    for o in parts:
        o.parent = None
    gun = P.join(parts, "SM_WPN_BOLT_SNIPER")
    P.apply_all(gun)
    for o in list(bpy.data.objects):
        if o.type == 'EMPTY':
            bpy.data.objects.remove(o, do_unlink=True)
    mn, mx = P.bounds([gun])
    trig = Vector((-0.29, 0, -0.01))
    grip = _centroid(gun, lambda p: trig.x - 0.10 < p.x < trig.x - 0.03 and p.z < -0.01) or trig
    grip.y = 0.0
    bore = _centroid(gun, lambda p: p.x > mx.x - 0.004)
    muzzle = Vector((mx.x, 0.0, bore.z if bore else 0.05))
    return _finish_scan(gun, "SM_WPN_BOLT_SNIPER", grip, muzzle,
                        "Poly Haven 'Bolt Action Rifle 7.62' (CC0)", keep)


# ─── Finishes (ambientCG scans) ─────────────────────────────────────

_MATS = {}


def mat(kind):
    """Shared scanned finishes. Box-projected in object space, baked to
    one atlas per gun by the pipeline."""
    if kind in _MATS:
        return _MATS[kind]
    if kind == "coat":        # matte black Cerakote / powder coat receivers
        m = P.scan_material("Coat", P.ambientcg("Metal027"), scale=6.0, rough_add=0.15,
                            edge_wear=((0.42, 0.42, 0.44), 0.55))
    elif kind == "steel":     # parkerized / blued barrel steel
        m = P.scan_material("Steel", P.ambientcg("Metal038"), scale=5.0, tint=(0.55, 0.55, 0.57),
                            edge_wear=((0.7, 0.7, 0.72), 0.4))
    elif kind == "dark":      # dirty black oxide small parts
        m = P.scan_material("Dark", P.ambientcg("Metal046B"), scale=8.0, rough_add=0.1,
                            edge_wear=((0.45, 0.45, 0.45), 0.3), wear_dist=0.001)
    elif kind == "coat_tan":  # flat-dark-earth Cerakote chassis / furniture
        m = P.scan_material("CoatTan", P.ambientcg("Plastic018B"), scale=6.0, rough_add=0.1,
                            tint=(1.0, 0.8, 0.55), edge_wear=((0.3, 0.29, 0.27), 0.45))
    elif kind == "polymer":
        m = P.scan_material("Polymer", P.ambientcg("Plastic012B"), scale=5.0, rough_add=0.05)
    elif kind == "polymer_tan":
        m = P.scan_material("PolymerTan", P.ambientcg("Plastic018B"), scale=5.0,
                            tint=(0.78, 0.66, 0.48), rough_add=0.05)
    elif kind == "rubber":
        m = P.scan_material("Rubber", P.ambientcg("Rubber004"), scale=10.0)
    elif kind == "wood":
        m = P.scan_material("Wood", P.ambientcg("Wood067"), scale=2.5, rough_add=0.08)
    elif kind == "brass":
        m = P.scan_material("Brass", P.ambientcg("Metal048A"), scale=8.0, tint=(0.95, 0.78, 0.5),
                            rough_add=0.12)
    elif kind == "glass":     # optic lens: dark coated glass
        m = P.flat_material("Lens", (0.02, 0.05, 0.06), rough=0.03, metal=0.6)
    elif kind == "red":       # red-dot emitter / fibre pip
        m = P.flat_material("RedPip", (0.8, 0.05, 0.03), rough=0.3, emission=(1, 0.1, 0.05), strength=2.0)
    else:
        raise KeyError(kind)
    _MATS[kind] = m
    return m


def part(obj, kind, bev=0.0012, seg=2, angle=30):
    if bev:
        P.bevel(obj, bev, seg, angle)
    P.apply_all(obj)
    P.assign(obj, mat(kind))
    return obj


def lathe_part(name, prof, kind, z, x0=0.0, segs=32):
    o = P.lathe(name, [(x0 + a, r) for a, r in prof], segs, axis='X')
    o.location.z = z
    P.apply_all(o)
    P.shade_smooth_auto(o, 40)
    P.assign(o, mat(kind))
    return o


# ─── Parts library (metres; X fwd, Z up, grip palm at origin) ───────

def rail(x0, x1, z, width=0.021, kind="coat"):
    """Picatinny: base + crossbar teeth every 10 mm."""
    out = [part(P.box("rail_base", ((x0 + x1) / 2, 0, z + 0.003), (x1 - x0, width, 0.006)), kind, 0.0008)]
    x = x0 + 0.004
    while x < x1 - 0.004:
        out.append(part(P.box("rail_tooth", (x + 0.0026, 0, z + 0.0075), (0.0052, width, 0.003)), kind, 0.0005, 1))
        x += 0.01
    return out


def pistol_grip(kind="polymer", top=(-0.012, 0.028), angle_deg=20, length=0.105, w=0.03):
    """Ergonomic AR-style grip; top = (x, z) of the receiver joint."""
    a = math.radians(angle_deg)
    d = Vector((-math.sin(a), 0, -math.cos(a)))     # down-back axis
    f = Vector((math.cos(a), 0, -math.sin(a)))      # forward normal
    t = Vector((top[0], 0, top[1]))
    pts = []
    # front edge with finger grooves, back edge with beaver tail
    for i in range(9):
        u = i / 8
        bulge = 0.004 * math.sin(u * math.pi * 3) if 0.15 < u < 0.85 else 0
        p = t + d * (u * length) + f * (0.018 + bulge + 0.002 * u)
        pts.append((p.x, p.z))
    for i in range(9):
        u = 1 - i / 8
        p = t + d * (u * length) - f * (0.020 + 0.003 * math.sin(u * math.pi))
        pts.append((p.x, p.z))
    o = P.profile_extrude("grip", pts, w)
    P.bevel(o, 0.006, 4, 25)
    return part(o, kind, 0)


def trigger_group(x=0.012, z=0.012, kind="dark"):
    """Trigger guard loop + curved trigger blade."""
    guard = P.tube_path("guard", [(x - 0.025, 0, z + 0.018), (x - 0.022, 0, z - 0.006),
                                  (x - 0.008, 0, z - 0.016), (x + 0.025, 0, z - 0.016),
                                  (x + 0.04, 0, z - 0.004), (x + 0.045, 0, z + 0.018)],
                        0.0028, 10)
    P.shade_smooth_auto(guard, 60)
    P.assign(guard, mat(kind))
    trig = P.tube_path("trigger", [(x + 0.004, 0, z + 0.016), (x + 0.008, 0, z + 0.004),
                                   (x + 0.006, 0, z - 0.006)], 0.0026, 8,
                       radii=[0.0024, 0.0026, 0.0022])
    P.shade_smooth_auto(trig, 60)
    P.assign(trig, mat(kind))
    return [guard, trig]


def mag_curved(x_front, x_back, z_top, length, curve, w=0.023, kind="coat", ribs=True):
    """Curved box magazine hanging below z_top."""
    pts = []
    n = 10
    for i in range(n + 1):
        u = i / n
        dx = curve * u * u
        pts.append((x_front + dx, z_top - u * length))
    for i in range(n, -1, -1):
        u = i / n
        dx = curve * u * u
        pts.append((x_back + dx * 0.9, z_top - u * length))
    o = P.profile_extrude("mag", pts, w)
    out = [part(o, kind, 0.0015)]
    # floorplate
    fx = (x_front + x_back) / 2 + curve * 0.95
    out.append(part(P.box("floor", (fx, 0, z_top - length - 0.002), (abs(x_front - x_back) + 0.008, w + 0.004, 0.008)),
                    "polymer", 0.002))
    if ribs:
        for k in range(3):
            u = 0.25 + k * 0.22
            out.append(part(P.box("rib", (x_front + curve * u * u - 0.001 + (x_back - x_front) / 2,
                                          0, z_top - u * length), (abs(x_back - x_front) * 0.8, w + 0.002, 0.004)),
                            kind, 0.0008))
    return out


def barrel(x0, x1, z, r_chamber, r_muzzle, kind="steel", flutes=False):
    prof = [(0, 0), (0, r_chamber), (0.06 * (x1 - x0), r_chamber), (0.12 * (x1 - x0), r_muzzle * 1.1),
            (x1 - x0, r_muzzle), (x1 - x0, r_muzzle * 0.45), (x1 - x0 - 0.002, r_muzzle * 0.4), (x1 - x0 - 0.002, 0)]
    b = lathe_part("barrel", prof, kind, z, x0, 28)
    return [b]


def muzzle_brake(x0, z, r, length, kind="dark", ports=3):
    prof = [(0, 0), (0, r * 0.95), (0.004, r), (length - 0.003, r), (length, r * 0.85), (length, r * 0.35), (length - 0.002, 0)]
    mb = lathe_part("brake", prof, kind, z, x0, 28)
    for k in range(ports):
        px = x0 + length * (0.22 + 0.25 * k)
        cut = P.box("port", (px, 0, z), (length * 0.12, r * 3, r * 1.1))
        P.boolean_cut(mb, cut)
    return [mb]


def scope(x0, length, z, tube_r=0.015, obj_r=0.028, eye_r=0.022, kind="coat", turrets=True):
    L = length
    prof = [(0, 0), (0, eye_r * 0.8), (0.004, eye_r), (0.07, eye_r), (0.11, tube_r * 1.25), (0.13, tube_r),
            (L - 0.14, tube_r), (L - 0.09, obj_r * 0.95), (L - 0.004, obj_r), (L, obj_r * 0.85), (L, 0)]
    body = lathe_part("scope", prof, kind, z, x0, 36)
    out = [body]
    # lenses (slightly recessed discs)
    for xx, rr in ((x0 + 0.002, eye_r * 0.72), (x0 + L - 0.002, obj_r * 0.75)):
        lens = P.cylinder_between("lens", (xx - 0.001, 0, z), (xx + 0.001, 0, z), rr, 32)
        P.assign(lens, mat("glass"))
        out.append(lens)
    if turrets:
        tx = x0 + L * 0.48
        for d in ((0, 0, 1), (0, -1, 0)):
            p0 = Vector((tx, 0, z)) + Vector(d) * tube_r * 0.8
            p1 = Vector((tx, 0, z)) + Vector(d) * (tube_r + 0.018)
            t = P.cylinder_between("turret", p0, p1, 0.012, 24)
            P.apply_all(t)
            P.shade_smooth_auto(t, 40)
            P.assign(t, mat(kind))
            out.append(t)
            cap = P.cylinder_between("turret_cap", p1, p1 + Vector(d) * 0.006, 0.0135, 24)
            P.shade_smooth_auto(cap, 40)
            P.assign(cap, mat("dark"))
            out.append(cap)
    return out


def scope_rings(x_list, z_rail, z_scope, tube_r, kind="dark"):
    out = []
    for x in x_list:
        base = part(P.box("ring_base", (x, 0, z_rail + 0.006), (0.018, 0.028, 0.012)), kind, 0.001)
        out.append(base)
        ring = P.lathe("ring", [(-0.008, tube_r + 0.004), (0.008, tube_r + 0.004), (0.008, tube_r),
                                (-0.008, tube_r), (-0.008, tube_r + 0.004)], 32, axis='X', cap=False)
        ring.location = (x, 0, z_scope)
        P.apply_all(ring)
        P.assign(ring, mat(kind))
        out.append(ring)
        post = part(P.box("ring_post", (x, 0, (z_rail + 0.012 + z_scope - tube_r) / 2),
                          (0.016, 0.012, max(0.002, z_scope - tube_r - z_rail - 0.012))), kind, 0.0008)
        out.append(post)
    return out


def iron_sight(x, z, kind="dark", front=True):
    out = [part(P.box("sight_base", (x, 0, z + 0.006), (0.02, 0.02, 0.012)), kind, 0.001)]
    if front:
        out.append(part(P.box("post", (x, 0, z + 0.019), (0.003, 0.003, 0.016)), kind, 0.0004, 1))
        for s in (-1, 1):
            out.append(part(P.box("ear", (x, s * 0.008, z + 0.018), (0.012, 0.003, 0.016)), kind, 0.0006))
    else:
        ap = part(P.box("aperture", (x, 0, z + 0.02), (0.006, 0.018, 0.018)), kind, 0.001)
        out.append(ap)
    return out


def sling_swivel(x, z, kind="dark"):
    o = P.lathe("swivel", [(-0.0015, 0.008), (0.0015, 0.008), (0.0015, 0.005), (-0.0015, 0.005), (-0.0015, 0.008)],
                16, axis='Y', cap=False)
    o.location = (x, 0, z)
    P.apply_all(o)
    P.assign(o, mat(kind))
    return [o]


def assemble(name, parts, grip=(0, 0, 0), muzzle=None, res=2048, folder=FOLDER,
             kind="firearm", source="qr_build_photoreal_guns.py", extra_sockets=()):
    """Join parts, bake one PBR atlas, add sockets, export + manifest.
    Shared by the melee / ammo / item builders (folder, kind, source)."""
    parts = [p for p in parts if p is not None]
    gun = P.join(parts, name)
    P.apply_all(gun)
    P.set_origin(gun, grip)
    if os.environ.get("QR_PREVIEW_ONLY"):
        # Fast look-dev: render the unbaked shading, export nothing.
        if PREVIEW_DIR:
            view = tuple(float(v) for v in os.environ.get("QR_PREVIEW_VIEW", "0,-1,0").split(","))
            P.render_preview([gun], os.path.join(PREVIEW_DIR, name + ".png"), view=view, samples=24)
        return None
    slots = [P.bake_pbr_atlas(gun, name, folder, res=res, ao_samples=24)]
    socks = [P.socket("Grip", (0, 0, 0))]
    if muzzle is not None:
        socks.append(P.socket("Muzzle", Vector(muzzle) - Vector(grip)))
    for sname, sloc in extra_sockets:
        socks.append(P.socket(sname, Vector(sloc) - Vector(grip)))
    rec = P.finish_static(gun, name, folder, slots,
                          "Modelled in " + source + "; ambientCG CC0 scanned finishes",
                          socks, collision='hull', extra={"kind": kind})
    if PREVIEW_DIR:
        P.render_preview([gun], os.path.join(PREVIEW_DIR, name + ".png"))
    return rec


# ─── Modelled guns ──────────────────────────────────────────────────

def ar_stock(zb, kind="polymer"):
    """Collapsible carbine stock riding the buffer tube."""
    housing = P.profile_extrude("stock_housing", [
        (-0.172, zb + 0.021), (-0.300, zb + 0.030), (-0.300, zb - 0.030), (-0.172, zb - 0.024)], 0.036)
    butt = P.profile_extrude("stock_butt", [
        (-0.285, zb + 0.030), (-0.312, zb + 0.032), (-0.312, zb - 0.105), (-0.288, zb - 0.105),
        (-0.262, zb - 0.045), (-0.262, zb - 0.026)], 0.039)
    hole = P.profile_extrude("stock_hole", [(-0.296, zb - 0.040), (-0.277, zb - 0.040), (-0.296, zb - 0.088)], 0.06)
    P.boolean_cut(butt, hole)
    lever = P.box("stock_lever", (-0.215, 0, zb - 0.03), (0.05, 0.012, 0.008))
    out = [part(housing, kind, 0.004, 3), part(butt, kind, 0.004, 3), part(lever, "dark", 0.001)]
    out.append(part(P.box("buttpad", (-0.317, 0, zb - 0.036), (0.01, 0.041, 0.14)), "rubber", 0.003, 3))
    out.append(part(P.box("sling_loop", (-0.29, 0, zb - 0.108), (0.016, 0.012, 0.006)), "dark", 0.001))
    return out


def _ar_lower_upper(x_back=-0.075, x_front=0.105, z_low=0.022, z_mid=0.066, z_top=0.108, mag_x=(0.028, 0.092)):
    parts = []
    # Lower receiver: body + magazine well (flared) + rear takedown lug
    lower = P.profile_extrude("lower", [
        (x_back, z_mid), (x_back, z_low + 0.018), (x_back + 0.03, z_low), (mag_x[0] - 0.004, z_low),
        (mag_x[0] - 0.006, z_low - 0.026), (mag_x[1] + 0.006, z_low - 0.03), (mag_x[1] + 0.004, z_low + 0.004),
        (x_front - 0.012, z_low + 0.012), (x_front - 0.008, z_mid)], 0.026)
    parts.append(part(lower, "coat", 0.0018))
    # Upper receiver with brass-deflector bump + forward assist housing
    upper = P.profile_extrude("upper", [
        (x_back + 0.004, z_mid), (x_back + 0.004, z_top - 0.006), (x_front + 0.02, z_top - 0.006),
        (x_front + 0.02, z_mid + 0.006), (x_front - 0.01, z_mid)], 0.028)
    parts.append(part(upper, "coat", 0.0018))
    fa = P.cylinder_between("fwd_assist", (x_back + 0.03, 0.012, z_mid + 0.025), (x_back + 0.012, 0.022, z_mid + 0.025), 0.007, 20)
    parts.append(part(fa, "coat", 0.0008))
    # Ejection port cover on the right (-Y) side
    parts.append(part(P.box("port_cover", (0.03, -0.0145, z_mid + 0.022), (0.05, 0.002, 0.016)), "dark", 0.0006))
    # Charging handle (T at rear)
    parts.append(part(P.box("charging", (x_back - 0.006, 0, z_top - 0.012), (0.02, 0.05, 0.008)), "dark", 0.001))
    # Mag release + bolt catch nubs
    parts.append(part(P.box("mag_rel", (mag_x[0] - 0.006, -0.015, z_low + 0.006), (0.01, 0.006, 0.01)), "dark", 0.0008))
    parts.append(part(P.box("bolt_catch", (x_back + 0.02, 0.015, z_low + 0.02), (0.015, 0.004, 0.02)), "dark", 0.0008))
    # Safety selector (left)
    parts.append(part(P.cylinder_between("selector", (-0.02, 0.013, z_low + 0.012), (-0.02, 0.019, z_low + 0.012), 0.006, 16), "dark", 0.0005))
    # Pins
    for px in (x_back + 0.012, x_front - 0.02):
        parts.append(part(P.cylinder_between("pin", (px, -0.0145, z_mid - 0.006), (px, 0.0145, z_mid - 0.006), 0.0025, 12), "steel", 0))
    parts += rail(x_back + 0.004, x_front + 0.018, z_top - 0.006)
    return parts


def build_carbine():
    """WPN_CARBINE: 14.5-inch AR-pattern carbine, M-LOK handguard,
    collapsible stock, curved 30-round magazine, flip-up irons."""
    P.reset_scene()
    _MATS.clear()
    zb = 0.087                       # bore axis
    parts = _ar_lower_upper()
    parts += [pistol_grip("polymer", top=(-0.012, 0.03))]
    parts += trigger_group(0.004, 0.016)
    parts += mag_curved(0.031, 0.089, 0.004, 0.152, 0.05, kind="polymer")
    # Free-float handguard: rounded square tube with M-LOK slots
    hg_x0, hg_x1 = 0.125, 0.40
    hg = P.lathe("handguard", [(0, 0), (0, 0.022), (hg_x1 - hg_x0, 0.022), (hg_x1 - hg_x0, 0)], 8, axis='X')
    hg.location = (hg_x0, 0, zb)
    hg.rotation_euler.x = math.radians(22.5)
    P.apply_all(hg)
    P.bevel(hg, 0.004, 3, 30)
    P.apply_all(hg)
    for k in range(5):
        for side in (-1, 1):
            cut = P.box("mlok", (hg_x0 + 0.04 + k * 0.05, side * 0.022, zb), (0.032, 0.012, 0.008))
            P.boolean_cut(hg, cut)
        cut = P.box("mlok_b", (hg_x0 + 0.04 + k * 0.05, 0, zb - 0.022), (0.032, 0.008, 0.012))
        P.boolean_cut(hg, cut)
    P.assign(hg, mat("coat"))
    parts.append(hg)
    parts += rail(hg_x0, hg_x1, zb + 0.021)
    # Barrel nut gap, barrel, gas block hidden; birdcage flash hider
    parts += barrel(0.10, 0.47, zb, 0.012, 0.0078)
    parts += muzzle_brake(0.47, zb, 0.0105, 0.055, "dark", ports=3)
    # Buffer tube + collapsible stock
    parts.append(lathe_part("buffer", [(0, 0), (0, 0.0145), (0.2, 0.0145), (0.2, 0)], "coat", zb - 0.008, -0.27, 24))
    parts += ar_stock(zb)
    parts += iron_sight(hg_x1 - 0.02, zb + 0.027, front=True)
    parts += iron_sight(-0.06, 0.102, front=False)
    return assemble("SM_WPN_CARBINE", parts, muzzle=(0.525, 0, zb))




def build_smg():
    """WPN_SMG_COMPACT: polymer-receiver 9 mm SMG, side-folding
    skeleton stock, near-straight 30-round magazine."""
    P.reset_scene()
    _MATS.clear()
    zb = 0.072
    parts = []
    rx0, rx1 = -0.115, 0.175
    recv = P.profile_extrude("receiver", [
        (rx0, zb - 0.028), (rx0, zb + 0.026), (rx0 + 0.01, zb + 0.032), (rx1 - 0.02, zb + 0.032),
        (rx1, zb + 0.018), (rx1, zb - 0.024), (0.135, zb - 0.034), (0.11, zb - 0.034),
        (0.10, zb - 0.048), (0.03, zb - 0.048), (0.025, zb - 0.034), (rx0 + 0.02, zb - 0.034)], 0.046)
    parts.append(part(recv, "polymer", 0.005, 3))
    # Ribbed front grip area on the receiver sides
    for k in range(6):
        for side in (-1, 1):
            parts.append(part(P.box("rib", (0.125 + k * 0.008, side * 0.0235, zb - 0.006), (0.004, 0.003, 0.03)), "polymer", 0.001))
    parts += rail(rx0 + 0.015, rx1 - 0.02, zb + 0.032)
    # Cocking tube + handle (left, forward)
    parts.append(lathe_part("cock_tube", [(0, 0), (0, 0.009), (0.12, 0.009), (0.12, 0)], "dark", zb + 0.012, 0.04, 20))
    parts.append(part(P.cylinder_between("cock_handle", (0.15, 0.02, zb + 0.016), (0.15, 0.04, zb + 0.02), 0.0055, 14), "dark", 0.0008))
    parts += barrel(rx1 - 0.01, 0.235, zb, 0.011, 0.0085)
    parts.append(lathe_part("thread_cap", [(0, 0), (0, 0.011), (0.022, 0.011), (0.022, 0.004), (0.02, 0)], "dark", zb, 0.235, 24))
    parts += [pistol_grip("polymer", top=(-0.008, zb - 0.028), angle_deg=16, length=0.1, w=0.032)]
    parts += trigger_group(0.006, zb - 0.046)
    parts += mag_curved(0.036, 0.074, zb - 0.044, 0.175, 0.018, w=0.024, kind="coat", ribs=True)
    # Mag release paddle + selector
    parts.append(part(P.box("mag_paddle", (0.088, 0, zb - 0.052), (0.012, 0.02, 0.006)), "dark", 0.001))
    parts.append(part(P.cylinder_between("selector", (-0.03, 0.023, zb - 0.012), (-0.03, 0.029, zb - 0.012), 0.007, 16), "dark", 0.0006))
    # Side-folding skeleton stock (extended)
    for zz in (zb + 0.012, zb - 0.022):
        parts.append(part(P.cylinder_between("stock_rod", (rx0 - 0.005, 0, zz), (rx0 - 0.20, 0, zz - 0.006), 0.0065, 16), "coat", 0))
    plate = P.profile_extrude("stock_plate", [
        (rx0 - 0.195, zb + 0.022), (rx0 - 0.215, zb + 0.022), (rx0 - 0.215, zb - 0.095),
        (rx0 - 0.195, zb - 0.095), (rx0 - 0.188, zb - 0.04)], 0.036)
    parts.append(part(plate, "polymer", 0.004, 3))
    parts.append(part(P.box("buttpad", (rx0 - 0.219, 0, zb - 0.036), (0.008, 0.038, 0.12)), "rubber", 0.003, 3))
    parts.append(part(P.box("hinge", (rx0 - 0.008, 0, zb - 0.004), (0.018, 0.05, 0.05)), "coat", 0.003))
    parts += iron_sight(rx1 - 0.025, zb + 0.040, front=True)
    parts += iron_sight(rx0 + 0.03, zb + 0.040, front=False)
    return assemble("SM_WPN_SMG_COMPACT", parts, muzzle=(0.257, 0, zb))


def build_pump_shotgun():
    """WPN_PUMP_SHOTGUN: 12-gauge pump, walnut stock + ribbed forend,
    vent rib with bead, tube magazine."""
    P.reset_scene()
    _MATS.clear()
    zb = 0.088
    parts = []
    rx0, rx1 = -0.085, 0.135
    recv = P.profile_extrude("receiver", [
        (rx0, 0.035), (rx0, zb + 0.016), (rx0 + 0.02, zb + 0.024), (rx1, zb + 0.024),
        (rx1, 0.04), (rx1 - 0.03, 0.032), (rx0 + 0.02, 0.03)], 0.036)
    port = P.box("eject_port", (0.04, -0.02, zb + 0.004), (0.065, 0.02, 0.022))
    P.boolean_cut(recv, port)
    parts.append(part(recv, "steel", 0.0025, 2))
    parts.append(part(P.box("bolt_face", (0.04, -0.012, zb + 0.004), (0.06, 0.004, 0.018)), "dark", 0.001))
    parts.append(part(P.cylinder_between("safety", (-0.06, -0.022, 0.045), (-0.06, 0.022, 0.045), 0.0045, 14), "dark", 0.0005))
    parts += barrel(rx1 - 0.01, 0.66, zb, 0.0135, 0.0118)
    # Vent rib + bead
    parts.append(part(P.box("rib", (0.40, 0, zb + 0.016), (0.52, 0.008, 0.003)), "dark", 0.0006))
    for k in range(18):
        parts.append(part(P.box("rib_post", (0.15 + k * 0.028, 0, zb + 0.0135), (0.005, 0.006, 0.004)), "dark", 0.0004, 1))
    parts.append(lathe_part("bead", [(-0.002, 0), (-0.002, 0.0022), (0.002, 0.0022), (0.002, 0)], "brass", zb + 0.020, 0.65, 16))
    # Magazine tube + cap + barrel clamp
    parts.append(lathe_part("mag_tube", [(0, 0), (0, 0.0105), (0.44, 0.0105), (0.44, 0)], "steel", 0.06, rx1 - 0.005, 24))
    parts.append(lathe_part("mag_cap", [(0, 0), (0, 0.0128), (0.03, 0.0128), (0.034, 0.009), (0.034, 0)], "steel", 0.06, 0.566, 24))
    clamp = P.profile_extrude("clamp", [(0.54, 0.05), (0.555, 0.05), (0.555, zb + 0.012), (0.54, zb + 0.012)], 0.03)
    parts.append(part(clamp, "dark", 0.002))
    # Ribbed walnut forend (pump)
    prof = [(0, 0), (0, 0.016)]
    for k in range(10):
        x = 0.012 + k * 0.017
        prof += [(x, 0.0205), (x + 0.010, 0.0205), (x + 0.0125, 0.0185), (x + 0.017, 0.0185)]
    prof += [(0.19, 0.016), (0.19, 0)]
    fe = lathe_part("forend", prof, "wood", 0.064, 0.20, 32)
    fe.scale = (1, 0.92, 1.05)
    P.apply_all(fe)
    parts.append(fe)
    # Walnut stock with semi-pistol grip
    stock = P.profile_extrude("stock", [
        (rx0 + 0.004, zb + 0.016), (-0.2, zb + 0.012), (-0.40, zb + 0.004), (-0.412, zb - 0.01),
        (-0.425, -0.075), (-0.41, -0.082), (-0.26, -0.03), (-0.12, -0.03), (-0.07, -0.055),
        (-0.035, -0.06), (-0.012, -0.03), (-0.02, 0.02), (rx0 + 0.004, 0.032)], 0.042)
    P.bevel(stock, 0.012, 4, 25)
    parts.append(part(stock, "wood", 0))
    parts.append(part(P.profile_extrude("recoil_pad", [
        (-0.405, zb + 0.008), (-0.428, zb + 0.008), (-0.442, -0.082), (-0.418, -0.086)], 0.044), "rubber", 0.004, 3))
    parts += trigger_group(0.0, 0.022)
    # Loading port underside detail + sling swivels
    parts += sling_swivel(-0.36, -0.07)
    return assemble("SM_WPN_PUMP_SHOTGUN", parts, muzzle=(0.66, 0, zb))


def build_dmr():
    """WPN_DMR: 7.62 AR-10-pattern marksman rifle, 18-inch barrel,
    3-9x scope, tan precision stock, 20-round straight mag, folded bipod."""
    P.reset_scene()
    _MATS.clear()
    zb = 0.094
    parts = _ar_lower_upper(x_back=-0.085, x_front=0.12, z_low=0.022, z_mid=0.072, z_top=0.118, mag_x=(0.026, 0.105))
    parts += [pistol_grip("coat_tan", top=(-0.012, 0.03))]
    parts += trigger_group(0.004, 0.016)
    parts += mag_curved(0.029, 0.102, 0.004, 0.13, 0.012, w=0.026, kind="coat")
    hg_x0, hg_x1 = 0.14, 0.50
    hg = P.lathe("handguard", [(0, 0), (0, 0.025), (hg_x1 - hg_x0, 0.025), (hg_x1 - hg_x0, 0)], 8, axis='X')
    hg.location = (hg_x0, 0, zb)
    hg.rotation_euler.x = math.radians(22.5)
    P.apply_all(hg)
    P.bevel(hg, 0.004, 3, 30)
    P.apply_all(hg)
    for k in range(7):
        for side in (-1, 1):
            P.boolean_cut(hg, P.box("mlok", (hg_x0 + 0.04 + k * 0.047, side * 0.025, zb), (0.032, 0.012, 0.008)))
    P.assign(hg, mat("coat"))
    parts.append(hg)
    parts += rail(hg_x0, hg_x1, zb + 0.024)
    parts += barrel(0.11, 0.64, zb, 0.013, 0.0095)
    parts += muzzle_brake(0.64, zb, 0.0125, 0.06, "dark", ports=3)
    # Precision stock: fixed, cheek riser, tan
    stock = P.profile_extrude("stock", [
        (-0.075, zb + 0.022), (-0.20, zb + 0.026), (-0.215, zb + 0.048), (-0.34, zb + 0.048),
        (-0.36, zb + 0.026), (-0.36, zb - 0.105), (-0.335, zb - 0.108), (-0.30, zb - 0.07),
        (-0.22, zb - 0.045), (-0.075, zb - 0.03)], 0.042)
    P.boolean_cut(stock, P.profile_extrude("hole", [(-0.31, zb - 0.035), (-0.26, zb - 0.03), (-0.31, zb - 0.075)], 0.08))
    P.bevel(stock, 0.006, 3, 25)
    parts.append(part(stock, "coat_tan", 0))
    parts.append(part(P.box("buttpad", (-0.366, 0, zb - 0.04), (0.012, 0.044, 0.14)), "rubber", 0.003, 3))
    # Scope + rings
    sz = zb + 0.062
    parts += scope(-0.07, 0.33, sz, tube_r=0.015, obj_r=0.026, eye_r=0.02)
    parts += scope_rings([0.02, 0.15], 0.118 + 0.003, sz, 0.015)
    # Folded bipod under the handguard
    parts.append(part(P.box("bipod_mount", (0.46, 0, zb - 0.028), (0.034, 0.03, 0.016)), "dark", 0.001))
    parts.append(part(P.cylinder_between("bipod_pivot", (0.452, -0.017, zb - 0.033), (0.452, 0.017, zb - 0.033), 0.004, 12), "steel", 0))
    for side in (-1, 1):
        parts.append(part(P.cylinder_between("bipod_leg", (0.455, side * 0.009, zb - 0.034), (0.25, side * 0.009, zb - 0.032), 0.0055, 12), "dark", 0))
        parts.append(part(P.box("bipod_foot", (0.25, side * 0.009, zb - 0.032), (0.016, 0.012, 0.012)), "rubber", 0.002))
    return assemble("SM_WPN_DMR", parts, muzzle=(0.70, 0, zb))


def build_longrange():
    """WPN_LONGRANGE_SNIPER: .338 chassis bolt rifle, 26-inch fluted
    barrel, big brake, 5-25x scope, folding skeleton stock."""
    P.reset_scene()
    _MATS.clear()
    zb = 0.088
    parts = []
    # Round action + bolt
    parts.append(lathe_part("action", [(0, 0), (0, 0.019), (0.23, 0.019), (0.23, 0)], "coat", zb, -0.10, 32))
    parts.append(part(P.box("eject_port", (0.03, -0.0185, zb + 0.006), (0.07, 0.003, 0.018)), "dark", 0.001))
    parts.append(part(P.cylinder_between("bolt_shroud", (-0.10, 0, zb), (-0.13, 0, zb), 0.014, 24), "dark", 0.001))
    parts.append(part(P.cylinder_between("bolt_handle", (-0.06, -0.012, zb), (-0.068, -0.06, zb - 0.03), 0.0045, 12), "steel", 0))
    knob = P.lathe("bolt_knob", [(-0.012, 0), (-0.012, 0.007), (0.0, 0.0105), (0.012, 0.007), (0.012, 0)], 24, axis='Y')
    knob.location = (-0.069, -0.064, zb - 0.032)
    P.apply_all(knob)
    P.shade_smooth_auto(knob, 50)
    P.assign(knob, mat("dark"))
    parts.append(knob)
    parts += rail(-0.10, 0.14, zb + 0.016)
    # Chassis + forend tube
    chassis = P.profile_extrude("chassis", [
        (-0.12, zb - 0.012), (-0.12, zb - 0.035), (0.0, zb - 0.045), (0.12, zb - 0.045),
        (0.15, zb - 0.03), (0.15, zb - 0.012)], 0.052)
    parts.append(part(chassis, "coat_tan", 0.004, 3))
    fe = P.lathe("forend", [(0, 0), (0, 0.028), (0.32, 0.028), (0.32, 0)], 8, axis='X')
    fe.location = (0.14, 0, zb - 0.004)
    fe.rotation_euler.x = math.radians(22.5)
    P.apply_all(fe)
    P.bevel(fe, 0.005, 3, 30)
    P.apply_all(fe)
    for k in range(6):
        for side in (-1, 1):
            P.boolean_cut(fe, P.box("slot", (0.18 + k * 0.045, side * 0.027, zb - 0.004), (0.028, 0.012, 0.01)))
    P.assign(fe, mat("coat_tan"))
    parts.append(fe)
    # Heavy fluted barrel + brake
    b = barrel(0.12, 0.98, zb, 0.016, 0.0125)[0]
    for k in range(6):
        a = k * math.pi / 3
        cut = P.box("flute", (0.70, 0, 0), (0.42, 0.005, 0.004))
        cut.location = (0, math.cos(a) * 0.0135, zb + math.sin(a) * 0.0135)
        cut.rotation_euler.x = a
        P.apply_all(cut)
        P.boolean_cut(b, cut)
    parts.append(b)
    parts += muzzle_brake(0.98, zb, 0.02, 0.085, "dark", ports=3)
    parts += [pistol_grip("polymer", top=(-0.008, 0.028), angle_deg=12, length=0.11, w=0.032)]
    parts += trigger_group(0.004, 0.02)
    parts += mag_curved(0.035, 0.125, zb - 0.04, 0.085, 0.0, w=0.034, kind="coat", ribs=False)
    # Folding skeleton stock with cheek riser + monopod
    for zz, z2 in ((zb + 0.004, zb + 0.012), (zb - 0.03, zb - 0.07)):
        parts.append(part(P.cylinder_between("stock_bar", (-0.13, 0, zz), (-0.43, 0, z2), 0.009, 16), "coat", 0))
    parts.append(part(P.box("cheek", (-0.29, 0, zb + 0.035), (0.14, 0.03, 0.03)), "coat_tan", 0.006, 3))
    for px in (-0.33, -0.25):
        parts.append(part(P.cylinder_between("riser_post", (px, 0, zb + 0.024), (px, 0, zb + 0.004), 0.0065, 12), "dark", 0))
    butt = P.profile_extrude("butt", [(-0.42, zb + 0.03), (-0.445, zb + 0.03), (-0.445, zb - 0.115),
                                      (-0.42, zb - 0.115), (-0.41, zb - 0.04)], 0.044)
    parts.append(part(butt, "coat", 0.004, 3))
    parts.append(part(P.box("buttpad", (-0.45, 0, zb - 0.042), (0.012, 0.046, 0.15)), "rubber", 0.003, 3))
    parts.append(part(P.cylinder_between("monopod", (-0.34, 0, zb - 0.06), (-0.34, 0, zb - 0.105), 0.008, 16), "dark", 0.001))
    parts.append(part(P.box("hinge", (-0.13, 0, zb - 0.012), (0.02, 0.055, 0.055)), "coat", 0.003))
    # 5-25x scope with big objective + rings
    sz = zb + 0.068
    parts += scope(-0.085, 0.42, sz, tube_r=0.017, obj_r=0.032, eye_r=0.022)
    parts += scope_rings([-0.01, 0.12], zb + 0.016 + 0.003, sz, 0.017)
    # Folded bipod
    parts.append(part(P.box("bipod_mount", (0.43, 0, zb - 0.034), (0.04, 0.036, 0.018)), "dark", 0.001))
    parts.append(part(P.cylinder_between("bipod_pivot", (0.42, -0.021, zb - 0.04), (0.42, 0.021, zb - 0.04), 0.0048, 12), "steel", 0))
    for side in (-1, 1):
        parts.append(part(P.cylinder_between("bipod_leg", (0.42, side * 0.012, zb - 0.042), (0.18, side * 0.012, zb - 0.04), 0.0065, 12), "dark", 0))
        parts.append(part(P.box("bipod_foot", (0.18, side * 0.012, zb - 0.04), (0.02, 0.014, 0.014)), "rubber", 0.002))
    return assemble("SM_WPN_LONGRANGE_SNIPER", parts, muzzle=(1.065, 0, zb))


BUILDERS = {
    "WPN_SERVICE_PISTOL": build_service_pistol,
    "WPN_BOLT_SNIPER": build_bolt_sniper,
    "WPN_CARBINE": build_carbine,
    "WPN_SMG_COMPACT": build_smg,
    "WPN_PUMP_SHOTGUN": build_pump_shotgun,
    "WPN_DMR": build_dmr,
    "WPN_LONGRANGE_SNIPER": build_longrange,
}


def main(only=None):
    for wid, fn in BUILDERS.items():
        if only and wid not in only:
            continue
        print(f"[photoreal guns] {wid}")
        fn()


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    main(set(argv) or None)
