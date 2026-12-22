"""
ATLAS field terminal, hero model for the first-person view (Blender 5.x, headless).

    python qr_build_atlas_terminal.py                bake and export
    QR_PREVIEW_ONLY=1 QR_PREVIEW_DIR=<dir> python qr_build_atlas_terminal.py
                                                     save the unbaked scene only

Layout measured from the approved concept, Docs/UI/ATLAS/ATLAS_Concept.png.
Millimetres here, metres in the FBX. Front +Z, up +Y, origin at the display
centre on the bezel plane. 300 x 181 x 20 mm; the display is 256 x 144.

Meshes (Content/Meshes/items_handheld):
  SM_ATLAS_Body     everything that doesn't move
  SM_ATLAS_Display  the 16:9 panel, UV0 0..1, drawn by the game
  SM_ATLAS_Wheel    thumb wheel, pivot on its axle (turns about X)
  SM_ATLAS_Wake     wake key, pivot at its seat (moves along Z)
PIVOTS repeats the offsets the game code uses.

Status 2026-12-22: parked, unbaked, nothing in the game uses it yet; the
viewport journal stays. Shape, logo, label, rails and screws match the concept.
Still off: moulding grain too strong up close (cut the 0.24 and 0.17 bump),
beads across the rubber ribs don't show, tan chips and flecks too sparse, metal
slightly blue, display should be teal navy. Then bake, gloves, hand poses.
"""
import bpy, bmesh, json, math, os, random, sys
import numpy as np
from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import qr_pbr_pipeline as P  # noqa: E402

FOLDER = "items_handheld"
MM = 0.001
HX, HY = 150.0, 90.4           # body half size
RC = 18.0                      # body corner radius
BACK = -20.0
WINDOW = (267.6, 153.6)        # screen recess
SCREEN = (256.0, 144.0)
DISPLAY_Z = -2.1
WHEEL_AT = (142.9, 24.1, -9.0)
WHEEL_R = 12.6
WAKE_AT = (116.4, 82.0, 0.6)
LOGO_AT, WORD_AT, STICKER_AT = (-116.6, 83.8), (-93.7, 83.7), (74.6, 83.3)
CAMERA_Y = 83.7
SCREWS_METAL = [(-135.8, 78.5), (135.4, 78.5), (-137.9, -77.6), (137.2, -77.6)]
SCREWS_RAIL = [(-144.0, -64.1), (143.6, -51.7), (-144.0, 52.0)]
WAKE_SCREW, WAKE_PIN = (104.9, 86.2), (104.4, 81.3)
PIVOTS = {"SM_ATLAS_Display": (0, 0, DISPLAY_Z), "SM_ATLAS_Wheel": WHEEL_AT, "SM_ATLAS_Wake": WAKE_AT}
PREVIEW = os.environ.get("QR_PREVIEW_ONLY") == "1"
PDIR = os.environ.get("QR_PREVIEW_DIR", os.path.join(P.CACHE, "derived"))
RES = int(os.environ.get("QR_ATLAS_RES", "4096"))


# ── Shapes ───────────────────────────────────────────────────────────
def smooth01(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def rounded(pts, r, seg=6):
    """Polygon with its corners filleted. r: one radius, or one per corner."""
    n = len(pts)
    out = []
    for i in range(n):
        a, b, c = (np.array(pts[(i + k) % n], float) for k in (-1, 0, 1))
        rr = r[i] if hasattr(r, "__len__") else r
        u, v = a - b, c - b
        lu, lv = np.linalg.norm(u), np.linalg.norm(v)
        u, v = u / lu, v / lv
        ang = math.acos(max(-1, min(1, float(u @ v))))
        if rr <= 0 or ang > math.pi - 1e-3:
            out.append(tuple(b))
            continue
        t = min(rr / math.tan(ang / 2), lu * .49, lv * .49)
        rr = t * math.tan(ang / 2)
        p0, p1 = b + u * t, b + v * t
        cen = b + (u + v) / np.linalg.norm(u + v) * (rr / math.sin(ang / 2))
        a0, a1 = math.atan2(*(p0 - cen)[::-1]), math.atan2(*(p1 - cen)[::-1])
        d = (a1 - a0 + math.pi) % (2 * math.pi) - math.pi
        for k in range(seg + 1):
            q = a0 + d * k / seg
            out.append((cen[0] + rr * math.cos(q), cen[1] + rr * math.sin(q)))
    return out


def rect(w, h, cx=0, cy=0):
    return [(cx + w / 2, cy + h / 2), (cx - w / 2, cy + h / 2), (cx - w / 2, cy - h / 2), (cx + w / 2, cy - h / 2)]


def octagon(w, h, c, r=1.6, seg=4):
    """The screen window: a rectangle with its corners cut at 45 degrees."""
    x, y = w / 2, h / 2
    return rounded([(x, y - c), (x - c, y), (-x + c, y), (-x, y - c), (-x, -y + c), (-x + c, -y), (x - c, -y), (x, -y + c)], r, seg)


def normals2(o):
    p = np.asarray(o, float)
    t = np.roll(p, -1, 0) - np.roll(p, 1, 0)
    n = np.stack([t[:, 1], -t[:, 0]], 1)
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    area = np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1])
    return p, n if area > 0 else -n


def loft(name, rings, cap=(True, True)):
    """rings: [(outline, z), ...], z a number or one per point. Bottom to top."""
    bm = bmesh.new()
    vs = []
    for o, z in rings:
        zz = z if hasattr(z, "__len__") else [z] * len(o)
        vs.append([bm.verts.new((p[0], p[1], q)) for p, q in zip(o, zz)])
    n = len(vs[0])
    for a, b in zip(vs, vs[1:]):
        for i in range(n):
            bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    if cap[0]:
        bm.faces.new(list(reversed(vs[0])))
    if cap[1]:
        bm.faces.new(vs[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return P.mesh_object(name, bm)


def slab(name, outline, z0, z1):
    return loft(name, [(outline, z0), (outline, z1)])


def cut(o, *cutters):
    for c in cutters:
        what = c.name
        P.boolean_cut(o, c)
        bm = bmesh.new()
        bm.from_mesh(o.data)
        leaks = sum(1 for e in bm.edges if not e.is_manifold)
        bm.free()
        if leaks or not o.data.polygons:
            raise RuntimeError(f"cutting {what} left {o.name} open ({leaks} edges)")
    return o


def soften(o, w, seg=3, ang=28, smooth=32):
    P.bevel(o, w, seg, ang)
    P.shade_smooth_auto(o, smooth)
    P.apply_all(o)
    return o


def grid(name, pts, closed_u=False):
    nu, nv = len(pts), len(pts[0])
    f = []
    for i in range(nu if closed_u else nu - 1):
        for j in range(nv - 1):
            a, b = i, (i + 1) % nu
            f.append((a * nv + j, b * nv + j, b * nv + j + 1, a * nv + j + 1))
    me = bpy.data.meshes.new(name)
    me.from_pydata(np.asarray(pts, float).reshape(-1, 3).tolist(), [], f)
    me.update()
    return P.link(bpy.data.objects.new(name, me))


def fix_normals(o, caps=()):
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.verts.ensure_lookup_table()
    for c in caps:
        bm.faces.new([bm.verts[i] for i in c])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(o.data)
    bm.free()
    return o


def screw(x, y, z, r=2.25):
    """Pan head with a deep cross, low in its counterbore."""
    prof = [(r, -1.2), (r, -.12), (r * .95, .16), (r * .78, .38), (r * .45, .48)]
    seg = 36
    o = loft("screw", [([(q * math.cos(2 * math.pi * i / seg), q * math.sin(2 * math.pi * i / seg)) for i in range(seg)], zz) for q, zz in prof])
    arm, w = r * .66, r * .20
    cross = [(arm, w), (w * 1.5, w * 1.5), (w, arm), (-w, arm), (-w * 1.5, w * 1.5), (-arm, w), (-arm, -w), (-w * 1.5, -w * 1.5), (-w, -arm), (w, -arm), (w * 1.5, -w * 1.5), (arm, -w)]
    cut(o, loft("x", [([(p[0] * .55, p[1] * .55) for p in cross], -.95), (cross, .8)]))
    P.shade_smooth_auto(o, 40)
    o.rotation_euler.z = random.uniform(0, math.pi)
    o.location = (x, y, z)
    P.apply_all(o)
    return o


def bore(x, y, depth, r=2.95):
    c = [(math.cos(2 * math.pi * i / 36), math.sin(2 * math.pi * i / 36)) for i in range(36)]
    ring = lambda q: [(x + a * q, y + b * q) for a, b in c]
    return loft("bore", [(ring(r), -depth), (ring(r), -.22), (ring(r + .32), .1), (ring(r + .32), 3)])


# ── Corner bumpers ───────────────────────────────────────────────────
def bumper(sx, sy):
    """Ribbed rubber boot that hugs one corner. Built at the top right."""
    cx, cy = HX - RC, HY - RC
    before, after = 1.6, 6.5
    arc = RC * math.pi / 2
    total = before + arc + after
    ribs, pts, rib = 29, [], []
    a, b = 1.0, total - 1.2                                # smooth lips at both ends
    step = (b - a) / ribs
    path = [(0, 0), (a * .5, 0)] + [(a + step * (i + f), q) for i in range(ribs) for f, q in ((0, 1), (.24, .16), (.5, 0), (.76, .16))] + [(b, 1), (b + .6, 0), (total, 0)]
    nu = len(path) - 1
    for s, groove in path:
        if s < before:
            c, n = np.array([cx - before + s, HY]), np.array([0, 1.])
        elif s < before + arc:
            t = math.pi / 2 - (s - before) / RC
            n = np.array([math.cos(t), math.sin(t)])
            c = np.array([cx, cy]) + n * RC
        else:
            c, n = np.array([HX, cy - (s - before - arc)]), np.array([1., 0])
        low = smooth01(0, 9.5, total - s)                 # tapers away down the side
        start = smooth01(0, 1.1, s)
        f = 1.0 + 3.6 * low * (.86 + .14 * start)          # reach over the front face
        g = (.9 + 3.3 * low) * (.80 + .20 * start)         # proud of the body
        top = .35 + 1.75 * low * (.75 + .25 * start)
        er, zb = min(3.0, g + f - .6), BACK - 1.4 * low
        sec = [(-f, top - 1.6), (-f + .15, top - .55), (-f + .7, top - .08)]
        for k in range(1, 8):
            sec.append((-f + .7 + (f - .7 + g - er) * k / 7, top + .10 * math.sin(math.pi * k / 7)))
        for k in range(1, 9):
            a = math.pi / 2 * k / 8
            sec.append((g - er + er * math.sin(a), top - er + er * math.cos(a)))
        for k in range(1, 9):
            sec.append((g, top - er + (zb + er - top + er) * k / 8))
        for k in range(1, 7):
            a = math.pi / 2 * k / 6
            sec.append((g - er + er * math.cos(a), zb + er - er * math.sin(a)))
        sec.append((-f, zb))
        d = np.array(sec)
        v = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(d, axis=0), axis=1))])
        t = np.gradient(d, axis=0)
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        fade = np.array([smooth01(1.7, 2.6, q) * (1 - smooth01(v[-1] - 5.0, v[-1] - 3.2, q)) for q in v])
        d = d - np.stack([-t[:, 1], t[:, 0]], 1) * (.52 * groove * low * fade)[:, None]
        pts.append([(c[0] + n[0] * q[0], c[1] + n[1] * q[0], q[1]) for q in d])
        # concentric rows on the face, so the cords follow the corner
        rib.append([((s - a) / step, w, min(s - a, b - s)) for w in v])
    o = grid("bumper", pts)
    a = o.data.attributes.new("rib", 'FLOAT_VECTOR', 'POINT')
    a.data.foreach_set("vector", np.asarray(rib, 'f').ravel())
    nv = len(pts[0])
    o.scale = (sx, sy, 1)
    P.apply_all(o)
    fix_normals(o, [[i * nv + j for j in range(nv)] for i in (0, nu)])
    P.shade_smooth_auto(o, 50)
    return o


def clip(sx, sy):
    """Metal lug that pins the end of a bumper."""
    x = HX - RC - 1.0
    o = slab("clip", rounded([(x, HY - 1.5), (x, HY + 2.9), (x - 1.5, HY + 3.2), (x - 5.4, HY + .1), (x - 5.4, HY - 1.5)], [0, .4, .8, .5, 0], 4), -16.5, -1.4)
    o.scale = (sx, sy, 1)
    P.apply_all(o)
    return soften(fix_normals(o), .3, 2)


# ── Body ─────────────────────────────────────────────────────────────
def outline(seg=16):
    return rounded(rect(2 * HX, 2 * HY), RC, seg)


def rail_polygon(gap=0.0, beyond=False):
    x, k = 136.2 + gap, .62
    top, low = 70.0 - gap, -69.4 + gap
    if beyond:
        return [(x, top), (x, low), (170, low - (170 - x) * k), (170, top + (170 - x) * k)]
    xo = 149.7
    return [(x, top), (x, low), (xo, low - (xo - x) * k), (xo, top + (xo - x) * k)]


def mirror(pts, s):
    return pts if s > 0 else [(-x, y) for x, y in reversed(pts)]


def chassis():
    p, n = normals2(outline())
    chin = np.array([smooth01(.2, .95, -q[1]) for q in n])       # deep chamfer along the foot
    ins, drop = 1.4 + 2.6 * chin, -1.4 - 3.1 * chin
    o = loft("chassis", [(p - n * 2.2, BACK), (p, BACK + 2.6), (p, drop.tolist()), (p - n * ins[:, None], 0.0)])
    w, h = WINDOW
    tools = [loft("window", [(octagon(w - .6, h - .6, 4.6), -9), (octagon(w - .6, h - .6, 4.6), -2.9), (octagon(w, h, 4.8), -.85), (octagon(w + 1.7, h + 1.7, 5.3), .02), (octagon(w + 1.7, h + 1.7, 5.3), 2)]),
             slab("cam", rounded(rect(26.4, 8.4, 0, CAMERA_Y), 4.15, 12), -1.6, 3),
             slab("notch", [(-103, -99), (-98.6, -88.7), (121.4, -88.7), (125.8, -99)], -26, 3)]
    for s in (-1, 1):
        tools.append(slab("rail", mirror(rounded(rail_polygon(beyond=True), [1.4, 1.4, 0, 0], 5), s), BACK + .8, 4))
    tools += [bore(x, y, 1.9) for x, y in SCREWS_METAL]
    return soften(cut(o, *tools), .28, 2)


def window_frame():
    """Second, darker step inside the recess: groove, bead, then the glass."""
    w, h = WINDOW
    sizes = [(-.8, -6.0), (-.8, -2.05), (-2.6, -2.05), (-3.0, -1.35), (-3.5, -1.2), (-4.3, -1.25), (-6.0, -2.35), (-6.0, -4.0)]
    o = loft("frame", [(octagon(w + d, h + d, 4.6 + d * .3), z) for d, z in sizes], cap=(False, False))
    P.shade_smooth_auto(o, 25)
    return o


def wake_housing():
    out = rounded([(100.1, 87.4), (103.5, 91.0), (128.6, 91.0), (130.6, 88.9), (127.9, 85.6), (127.9, 78.4), (125.6, 75.8), (105.3, 75.8), (100.1, 80.9)][::-1], .7, 3)
    p, n = normals2(out)
    o = loft("housing", [(p, -4.2), (p, 1.35), (p - n * .55, 1.95)])
    x, y = WAKE_AT[:2]
    key = rounded(rect(19.2, 10.2, x, y), 2.2, 6)
    q, m = normals2(key)
    cut(o, loft("well", [(key, .15), (key, 1.35), (q + m * .8, 2.2), (q + m * .8, 5)]),
        loft("b", [([(WAKE_SCREW[0] + 2.75 * math.cos(a), WAKE_SCREW[1] + 2.75 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 36, endpoint=False)], z) for z in (.6, 4)]),
        P.cylinder_between("pin", (*WAKE_PIN, .3), (*WAKE_PIN, 4), .78, 20))
    return soften(o, .22, 2)


def ribbon(name, line, w, z0, z1):
    """A narrow slot that follows a polyline."""
    p = np.asarray(line, float)
    t = np.gradient(p, axis=0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    n = np.stack([-t[:, 1], t[:, 0]], 1) * w / 2
    return slab(name, [tuple(q) for q in p + n] + [tuple(q) for q in (p - n)[::-1]], z0, z1)


def rail(s):
    """Cream grip with angled ends, inset in the frame."""
    p, n = normals2(rounded(rail_polygon(.35), [1.3, 1.3, 3.6, 3.6], 7))
    out = np.array([smooth01(.4, .95, q[0]) for q in n])
    ring = lambda a, b: p - n * (a + (b - a) * out)[:, None]
    o = loft("rail", [(p, BACK + 1.2), (p, (-1.6 - 2.6 * out).tolist()), (ring(.12, .55), (-.55 - 1.5 * out).tolist()), (ring(.45, 1.5), (-.02 - .45 * out).tolist()), (ring(.95, 2.6), .22)])
    x, y = WHEEL_AT[:2]
    tools = [slab("slot", rounded([(147.9, 48.6), (156, 46.2), (156, 64.8), (147.9, 62.4)], [.7, 0, 0, .7], 3), -30, 6)]
    tools += [bore(abs(a), b, 1.7) for a, b in SCREWS_RAIL if a * s > 0]
    y0, y1, y2 = (40.5, -3.0, -34.0) if s < 0 else (6.5, -16.0, -41.0)
    tools += [ribbon("strip", [(153, y0 + 1.6), (148.1, y0), (147.6, y0 - 1.4), (147.6, y1 + 1.0), (148.0, y1 - .6), (153, y1 - 4.6)], .55, BACK + 3, 2),
              ribbon("strip2", [(148.35, y1 - 1.4), (148.35, y2 + 1.0), (148.7, y2 - .4), (153, y2 - 3.6)], .5, BACK + 3, 2)]
    if s > 0:
        w, h = 9.0, 27.8
        pocket = [(rounded([(x + w / 2, y + h / 2 - 1.6), (x + w / 2 - 1.6, y + h / 2), (x - w / 2 + 1.6, y + h / 2), (x - w / 2, y + h / 2 - 1.6), (x - w / 2, y - h / 2 + 1.6), (x - w / 2 + 1.6, y - h / 2), (x + w / 2 - 1.6, y - h / 2), (x + w / 2, y - h / 2 + 1.6)], .7, 3))]
        a, b = normals2(pocket[0])
        tools.append(loft("pocket", [(a, -26), (a, -1.1), (a + b * .2, -.35), (a + b * .7, .24), (a + b * .7, 4)]))
    o = soften(cut(o, *tools), .20, 2)
    if s < 0:
        o.scale = (-1, 1, 1)
        P.apply_all(o)
        fix_normals(o)
        P.shade_smooth_auto(o, 32)
    return o


def back_plate():
    """Removable cover, vents and quarter-turn fasteners."""
    parts, turns = [], []
    base = slab("back", rounded(rect(268, 162), 11, 6), BACK - .5, BACK + 1.5)
    tools = [slab("p", rounded(rect(168, 124), 9, 6), BACK - 2, BACK + .7)]
    for s in (-1, 1):
        tools += [slab("v", rounded(rect(30, 2.6, s * 108, -24 + i * 6), 1.2, 3), BACK - 2, BACK + .8) for i in range(9)]
    parts.append(soften(cut(base, *tools), .4, 2))
    plate = slab("plate", rounded(rect(165.4, 121.4), 8, 6), BACK - 1.1, BACK + 1.0)
    cut(plate, *[P.cylinder_between("s", (x, y, BACK - 3), (x, y, BACK - .3), 6.2, 32) for x in (-72, 72) for y in (-50, 50)],
        slab("h", rounded(rect(44, 13, 0, -44), 6, 6), BACK - 3, BACK - .2))
    parts.append(soften(plate, .4, 2))
    for x in (-72, 72):
        for y in (-50, 50):
            c = P.cylinder_between("q", (x, y, BACK - .95), (x, y, BACK + .4), 5.6, 32)
            turns.append(soften(cut(c, slab("sl", rounded(rect(9.2, 1.7, x, y), .5, 2), BACK - 3, BACK - .25)), .22, 2))
    return parts, turns


def lens(x):
    ring = P.lathe("ring", [(-.4, 2.85), (.55, 2.85), (.78, 2.62), (.78, 2.3), (.25, 1.95), (-.4, 1.9)], 40, axis='Z', cap=False)
    dome = P.lathe("dome", [(.05, 2.05), (.2, 1.7), (.33, 1.15), (.40, .5), (.42, .001)], 32, axis='Z', cap=False)
    for o in (ring, dome):
        o.location = (x, CAMERA_Y, -1.1)
        P.apply_all(o)
        P.shade_smooth_auto(o, 40)
    return ring, dome


def wheel_mesh():
    teeth, per = 60, 8
    n = teeth * per
    prof = [(-3.25, .74, 0), (-3.2, .945, .15), (-2.85, .988, .7), (-2.5, 1.0, 1), (2.5, 1.0, 1), (2.85, .988, .7), (3.2, .945, .15), (3.25, .74, 0)]
    rows = []
    for i in range(n):
        a = 2 * math.pi * i / n
        w = (1 + math.cos(teeth * a)) / 2
        dip = (1 - smooth01(.12, .62, w)) * .62
        rows.append([(x, (WHEEL_R * s - dip * k) * math.sin(a), (WHEEL_R * s - dip * k) * math.cos(a)) for x, s, k in prof])
    o = grid("wheel", rows, closed_u=True)
    m = len(prof)
    fix_normals(o, [[i * m + j for i in range(n)] for j in (0, m - 1)])
    P.shade_smooth_auto(o, 38)
    return o


def wake_mesh():
    """Faceted key with the legend moulded in."""
    r = lambda w, h, q: rounded(rect(w, h), q, 4)
    o = loft("wake", [(r(17.2, 8.2, 1.7), -.4), (r(17.2, 8.2, 1.7), 1.25), (r(14.6, 5.9, 1.0), 2.55)])
    return soften(o, .3, 3)


# ── Printed and engraved marks, projected from the front ─────────────
MASK_PX = 24                    # drawn at 24 px/mm, stored at 12


def font(size, *names):
    from PIL import ImageFont
    for n in names:
        for d in ("/usr/share/fonts/opentype/inter", "/usr/share/fonts/truetype/dejavu", "C:/Windows/Fonts"):
            if os.path.exists(os.path.join(d, n)):
                return ImageFont.truetype(os.path.join(d, n), int(size))
    return ImageFont.load_default(int(size))


def word(text, fnt, wmm, hmm, track=0.0):
    """Text fitted to an exact size in millimetres."""
    from PIL import Image, ImageDraw
    k = MASK_PX
    im = Image.new("L", (int(fnt.size * len(text) * 1.6) + 200, int(fnt.size * 2)), 0)
    d = ImageDraw.Draw(im)
    x = 40
    for ch in text:
        d.text((x, fnt.size * .3), ch, font=fnt, fill=255)
        x += d.textlength(ch, font=fnt) + track * fnt.size
    im = im.crop(im.getbbox())
    return im.resize((int(wmm * k), int(hmm * k)), Image.LANCZOS)


def draw_masks(path):
    """R = engraved, G = sticker paper, B = printed ink. Covers 320 x 200 mm."""
    from PIL import Image, ImageDraw
    k = MASK_PX
    W, H = 320 * k, 200 * k
    eng, paper, ink = (Image.new("L", (W, H), 0) for _ in range(3))
    X, Y = (lambda x: (x + 160) * k), (lambda y: (100 - y) * k)

    def put(im, w, cx, cy):
        im.paste(w, (int(X(cx) - w.width / 2), int(Y(cy) - w.height / 2)), w)
    d = ImageDraw.Draw(eng)
    lx, ly = LOGO_AT
    arch = [(5.1 * math.cos(t), -3.5 + 3.0 * math.sin(t)) for t in np.linspace(0, math.pi, 40)]
    mark = [(-1.05, 3.55), (1.05, 3.55), (5.1, -3.5)] + arch + [(-5.1, -3.5)]
    d.polygon([(X(lx + a), Y(ly + b)) for a, b in mark], fill=255)
    d.polygon([(X(lx + a), Y(ly + b)) for a, b in [(0, 2.5), (-2.15, -.62), (0, .1), (2.15, -.62)]], fill=120)
    put(eng, word("ATLAS", font(300, "Inter-ExtraBold.otf", "DejaVuSans-Bold.ttf", "arialbd.ttf"), 29.0, 4.0, .07), *WORD_AT)
    put(eng, word("FIELD SYSTEMS / A-07", font(200, "Inter-Medium.otf", "DejaVuSans.ttf", "arial.ttf"), 25.0, 1.55, .12).point(lambda v: v * .45), 0, -82.2)

    sx, sy = STICKER_AT
    sw, sh = 27.4, 8.9
    rng = random.Random(48732)
    edge = []
    base = rounded(rect(sw - .5, sh - .5, sx, sy), 1.2, 6)
    for i in range(len(base)):
        a, b = np.array(base[i]), np.array(base[(i + 1) % len(base)])
        for t in np.linspace(0, 1, max(2, int(np.linalg.norm(b - a) / .22)), endpoint=False):
            q = a + (b - a) * t
            corner = max(0, 1 - (sw / 2 - abs(q[0] - sx)) / 2.6) * max(0, 1 - (sh / 2 - abs(q[1] - sy)) / 2.6)
            bite = rng.random() ** 3 * (.16 + 1.1 * corner)
            edge.append(tuple(q + (np.array([sx, sy]) - q) / max(np.linalg.norm(q - [sx, sy]), 1e-6) * bite))
    ImageDraw.Draw(paper).polygon([(X(a), Y(b)) for a, b in edge], fill=255)
    di = ImageDraw.Draw(ink)
    x = sx - 11.2
    while x < sx + 11.0:
        w = rng.choice([.16, .16, .32, .48])
        di.rectangle([X(x), Y(sy + 3.35), X(x + w), Y(sy - .35)], fill=255)
        x += w + rng.choice([.17, .24, .32])
    put(ink, word("INV-048732", font(300, "Inter-SemiBold.otf", "DejaVuSans-Bold.ttf", "arialbd.ttf"), 16.4, 2.15, .05), sx, sy - 2.15)
    put(ink, word("WAKE", font(300, "Inter-Medium.otf", "DejaVuSans.ttf", "arial.ttf"), 10.6, 3.0, .06), WAKE_AT[0], WAKE_AT[1])
    Image.merge("RGB", (eng, paper, ink)).resize((W // 2, H // 2), Image.LANCZOS).save(path)


# ── Surfaces ─────────────────────────────────────────────────────────
class G:
    """Small node-graph builder so the materials below stay readable."""
    def __init__(self, name):
        self.mat = bpy.data.materials.new(name)
        self.nt = self.mat.node_tree
        self.b = self.nt.nodes["Principled BSDF"]
        self.obj = self.node("ShaderNodeTexCoord").outputs["Object"]

    def node(self, t, **kw):
        n = self.nt.nodes.new(t)
        for k, v in kw.items():
            setattr(n, k, v)
        return n

    def put(self, sock, v):
        if isinstance(v, bpy.types.NodeSocket):
            self.nt.links.new(v, sock)
        elif hasattr(sock.default_value, "__len__"):
            n = len(sock.default_value)
            sock.default_value = ((*v, 1)[:n] if hasattr(v, "__len__") else (v, v, v, 1)[:n])
        else:
            sock.default_value = v

    def m(self, op, a, b=None, c=None, clamp=False):
        n = self.node("ShaderNodeMath", operation=op, use_clamp=clamp)
        for i, v in enumerate((a, b, c)):
            if v is not None:
                self.put(n.inputs[i], v)
        return n.outputs[0]

    def add(self, *v):
        r = v[0]
        for q in v[1:]:
            r = self.m('ADD', r, q)
        return r

    def mul(self, *v):
        r = v[0]
        for q in v[1:]:
            r = self.m('MULTIPLY', r, q)
        return r

    def inv(self, a):
        return self.m('SUBTRACT', 1.0, a, clamp=True)

    def off(self, a, k):
        """Noise centred on zero, times k."""
        return self.mul(self.m('SUBTRACT', a, .5), k)

    def step(self, x, lo, hi):
        n = self.node("ShaderNodeMapRange", interpolation_type='SMOOTHSTEP')
        for i, v in enumerate((x, lo, hi, 0.0, 1.0)):
            self.put(n.inputs[i], v)
        return n.outputs[0]

    def mix(self, f, a, b):
        n = self.node("ShaderNodeMix", data_type='RGBA')
        self.put(n.inputs["Factor"], f)
        self.put(n.inputs[6], a)
        self.put(n.inputs[7], b)
        return n.outputs[2]

    def lerp(self, f, a, b):
        n = self.node("ShaderNodeMix", data_type='FLOAT')
        self.put(n.inputs["Factor"], f)
        self.put(n.inputs[2], a)
        self.put(n.inputs[3], b)
        return n.outputs[0]

    def scale(self, s, vec=None):
        n = self.node("ShaderNodeMapping")
        n.inputs["Scale"].default_value = s if hasattr(s, "__len__") else (s, s, s)
        self.nt.links.new(vec or self.obj, n.inputs["Vector"])
        return n.outputs[0]

    def noise(self, per_mm, detail=5, rough=.55, vec=None, dist=0.0, seed=0.0):
        n = self.node("ShaderNodeTexNoise", noise_dimensions='4D')
        self.nt.links.new(vec or self.obj, n.inputs["Vector"])
        for k, v in (("Scale", per_mm * 1000), ("Detail", detail), ("Roughness", rough), ("Distortion", dist), ("W", seed)):
            n.inputs[k].default_value = v
        return n.outputs[0]

    def chips(self, per_mm, cover, seed, detail=5):
        """Flakes: none at cover 0, a tenth of the area at .1, half at .2."""
        return self.step(self.add(self.noise(per_mm, detail, .62, seed=seed), cover), .705, .735)

    def cracks(self, per_mm, seed, lo=.015, hi=.085):
        n = self.node("ShaderNodeTexVoronoi", feature='DISTANCE_TO_EDGE', voronoi_dimensions='4D')
        w = self.node("ShaderNodeVectorMath", operation='MULTIPLY_ADD')
        q = self.node("ShaderNodeTexNoise")
        self.nt.links.new(self.obj, q.inputs["Vector"])
        q.inputs["Scale"].default_value = per_mm * 1400
        self.nt.links.new(q.outputs["Color"], w.inputs[0])
        w.inputs[1].default_value = (.55 / (per_mm * 1000),) * 3
        self.nt.links.new(self.obj, w.inputs[2])
        self.nt.links.new(w.outputs[0], n.inputs["Vector"])
        n.inputs["Scale"].default_value, n.inputs["W"].default_value = per_mm * 1000, seed
        return self.inv(self.step(n.outputs["Distance"], lo, hi))

    def facing(self):
        """1 on surfaces that look at the reader: marks stay off the back."""
        s = self.node("ShaderNodeSeparateXYZ")
        self.nt.links.new(self.node("ShaderNodeTexCoord").outputs["Normal"], s.inputs[0])
        return self.step(s.outputs[2], .45, .75)

    def axis(self, k):
        """One object coordinate, in millimetres."""
        s = self.node("ShaderNodeSeparateXYZ")
        self.nt.links.new(self.obj, s.inputs[0])
        return self.mul(s.outputs[k], 1000.0)

    def image(self, path, per_m=None, front=False, turn=0.0):
        n = self.node("ShaderNodeTexImage", image=P._img(path, True))
        if front:
            v = self.node("ShaderNodeMapping")
            v.inputs["Scale"].default_value = (1 / .320, 1 / .200, 0)
            v.inputs["Location"].default_value = (.5, .5, 0)
            self.nt.links.new(self.obj, v.inputs["Vector"])
            self.nt.links.new(v.outputs[0], n.inputs["Vector"])
            n.extension = 'CLIP'
        else:
            n.projection, n.projection_blend = 'BOX', .3
            v = self.node("ShaderNodeMapping")
            v.inputs["Scale"].default_value = (per_m,) * 3
            v.inputs["Rotation"].default_value = (turn, turn, turn)
            v.inputs["Location"].default_value = (turn * 1.7, turn * .9, turn * 2.3)
            self.nt.links.new(self.obj, v.inputs["Vector"])
            self.nt.links.new(v.outputs[0], n.inputs["Vector"])
        return n.outputs["Color"]

    def scan(self, asset, key, per_m, turn=0.0):
        """One channel of a scanned surface: disp, diff or rough."""
        return self.rgb(self.image(P.ambientcg(asset, "2K")[key], per_m, turn=turn))[0]

    def rgb(self, col):
        n = self.node("ShaderNodeSeparateColor")
        self.nt.links.new(col, n.inputs[0])
        return n.outputs[0], n.outputs[1], n.outputs[2]

    def attr(self, name):
        n = self.node("ShaderNodeAttribute", attribute_name=name)
        s = self.node("ShaderNodeSeparateXYZ")
        self.nt.links.new(n.outputs["Vector"], s.inputs[0])
        return s.outputs[0], s.outputs[1], s.outputs[2]

    def _ao(self, mm, inside):
        n = self.node("ShaderNodeAmbientOcclusion", inside=inside, only_local=inside, samples=16)
        n.inputs["Distance"].default_value = mm * MM
        return self.m('SUBTRACT', 1.0, n.outputs["AO"])

    def convex(self, mm):
        return self._ao(mm, True)

    def crevice(self, mm):
        return self._ao(mm, False)

    def done(self, col, rough, metal, height=None):
        self.put(self.b.inputs["Base Color"], col)
        self.put(self.b.inputs["Roughness"], rough)
        self.put(self.b.inputs["Metallic"], metal)
        if height is not None:                              # height in millimetres
            n = self.node("ShaderNodeBump")
            n.inputs["Distance"].default_value = MM
            self.put(n.inputs["Height"], height)
            self.nt.links.new(n.outputs[0], self.b.inputs["Normal"])
        return self.mat


DIRT = (.088, .062, .040)
DUST = (.30, .25, .19)
PRIMER = (.50, .385, .270)
CAST, CLOUD = "Plastic018B", "Metal046B"        # ambientCG scans: moulding grain with real scratches, worn dark metal


def mat_metal(mask, tone=1.0, wear=1.0, name="ATLAS_Metal", marks=True):
    """Cast gunmetal paint over tan primer, on two scanned surfaces. Chips
    crowd the edges, the foot and a few worn patches; the sharpest corners are
    bare metal. The debossed wordmark and the paper inventory label are part
    of this surface."""
    g = G(name)
    T = lambda *c: tuple(tone * v for v in c)
    grain, tint, sheen = (g.scan(CAST, k, 5.0) for k in ("disp", "diff", "rough"))
    cloud, pits = g.scan(CLOUD, "diff", 5.2, 1.1), g.scan(CLOUD, "rough", 9.0, .6)
    blot, mid, fine = g.noise(.05, 6, .62), g.noise(.32, 6, .66, seed=1), g.noise(1.1, 5, .62, seed=2)
    near, wide = g.convex(.8), g.convex(3.2)
    low = g.step(g.axis(1), -58, -88)
    crowd = g.step(g.noise(.030, 5, .66, seed=21), .52, .70)
    cover = g.mul(g.add(g.mul(near, .33), g.mul(wide, .09), g.mul(crowd, .075), g.mul(low, .035), g.off(g.noise(.018, 4, .55, seed=3), .16)), wear)
    fleck = g.chips(1.9, g.mul(g.add(.016, g.mul(crowd, .060), g.mul(low, .045), g.mul(near, .16)), wear), 6, 3)
    flake = g.chips(.46, g.mul(cover, .92), 5)
    chip = g.m('MAXIMUM', flake, fleck)
    core = g.mul(g.step(g.add(g.mul(near, 1.15), g.off(fine, .7), g.off(mid, .7)), .40, .50), .55 + .45 * wear)
    paint = g.mix(g.step(cloud, .19, .31), T(.074, .0705, .0680), T(.118, .1125, .1080))
    paint = g.mix(g.mul(g.step(tint, .47, .38), .60), paint, T(.042, .0400, .0385))
    paint = g.mix(g.mul(g.step(tint, .47, .57), .75), paint, T(.225, .215, .203))
    rusty = g.step(fine, .32, .68)
    col = g.mix(chip, paint, g.mix(rusty, tuple(.50 * v for v in PRIMER), tuple(1.10 * v for v in PRIMER)))
    col = g.mix(core, col, g.mix(fine, (.42, .405, .385), (.66, .64, .61)))
    halo = g.mul(g.m('SUBTRACT', g.chips(.46, g.add(g.mul(cover, .92), .020), 5), flake, clamp=True), .5)
    col = g.mix(halo, col, T(.030, .027, .025))
    grime = g.mul(g.step(g.crevice(2.2), .30, .80), g.step(mid, .34, .62))
    film = g.mul(g.step(g.noise(.016, 6, .66, seed=9), .50, .68), g.step(fine, .30, .60))
    rust = g.mul(g.step(g.noise(.030, 5, .7, dist=1.2, seed=4), .62, .68), g.step(wide, .10, .40), wear)
    col = g.mix(g.mul(rust, .5), col, g.mix(fine, (.17, .075, .030), (.30, .165, .085)))
    r = g.add(g.lerp(g.step(sheen, .28, .62), .38, .60), g.off(pits, .5))
    r = g.lerp(chip, r, .66)
    r = g.lerp(core, r, .30)
    metal = g.lerp(core, g.mul(g.inv(chip), .35), .95)
    h = g.add(g.mul(grain, .24), g.mul(mid, .05))
    h = g.m('SUBTRACT', h, g.add(g.mul(chip, .10), g.mul(core, .04)))
    if marks:
        eng, paper, ink = (g.mul(c, g.facing()) for c in g.rgb(g.image(mask, front=True)))
        paper = g.step(paper, .4, .6)
        col = g.mix(g.mul(eng, .84), col, (.017, .0165, .0165))
        h = g.m('SUBTRACT', h, g.mul(eng, .62))
        metal, r = g.mul(metal, g.inv(eng)), g.lerp(eng, r, .70)
        # label: aged paper, print rubbed through, scratched and grubby at the rim
        rub = g.m('MAXIMUM', g.chips(1.1, g.add(.022, g.off(blot, .35)), 31), g.mul(g.step(g.scan(CAST, "diff", 9.0, 2.1), .53, .60), .8))
        page = g.mix(g.step(mid, .34, .66), (.40, .380, .345), (.62, .595, .545))
        page = g.mix(g.mul(ink, g.inv(g.mul(rub, .8))), page, (.020, .019, .018))
        page = g.mix(g.mul(rub, .55), page, (.255, .225, .190))
        page = g.mix(g.mul(g.chips(.5, .030, 33), .75), page, (.105, .095, .085))
        col, r, metal = g.mix(paper, col, page), g.lerp(paper, r, g.lerp(rub, .50, .78)), g.mul(metal, g.inv(paper))
        h = g.lerp(paper, h, g.add(.20, g.mul(fine, .05), g.mul(rub, -.05)))
    col = g.mix(g.mul(grime, .80), col, DIRT)
    col = g.mix(g.mul(film, .20), col, DUST)
    dirty = g.m('MAXIMUM', g.m('MAXIMUM', grime, g.mul(rust, .8)), g.mul(film, .5))
    return g.done(col, g.lerp(dirty, r, .86), g.mul(metal, g.inv(dirty)), h)


def mat_rail():
    """Sand polymer with a moulded grain: scuffs, small brown nicks, stains
    where hands hold it, a little crazing."""
    g = G("ATLAS_Rail")
    grain, tint, sheen = (g.scan(CAST, k, 6.6, .45) for k in ("disp", "diff", "rough"))
    blot, mid, fine = g.noise(.03, 6, .6), g.noise(.30, 6, .64, seed=1), g.noise(1.4, 5, .6, seed=2)
    near, wide = g.convex(1.0), g.convex(3.4)
    crowd = g.step(g.noise(.045, 5, .66, seed=14), .52, .70)
    nick = g.m('MAXIMUM', g.chips(1.0, g.add(g.mul(crowd, .050), g.mul(near, .15), g.off(blot, .10)), 41, 3), g.chips(2.4, g.add(.006, g.mul(crowd, .035)), 42, 3))
    rim = g.step(g.add(near, g.off(fine, .5)), .26, .46)
    base = g.mix(g.step(blot, .30, .70), (.345, .272, .194), (.455, .374, .280))
    base = g.mix(g.mul(g.step(tint, .47, .38), .30), base, (.225, .172, .118))
    base = g.mix(g.mul(g.step(tint, .48, .57), .35), base, (.560, .480, .380))
    craze = g.mul(g.cracks(.55, 3.0, .01, .05), g.step(g.noise(.040, 5, .6, seed=15), .60, .70))
    smear = g.mul(g.step(g.noise(.024, 7, .7, dist=.8, seed=4), .52, .72), g.step(mid, .30, .64))
    stain = g.mul(g.step(g.noise(.090, 6, .74, dist=1.8, seed=11), .615, .69), g.step(fine, .34, .60))
    grime = g.mul(g.step(g.crevice(2.4), .25, .78), g.lerp(mid, .55, 1.0))
    scuff = g.step(g.scan(CAST, "rough", 2.7, 1.3), .58, .74)
    col = g.mix(g.mul(smear, .42), base, (.190, .140, .092))
    col = g.mix(g.mul(stain, .62), col, (.100, .064, .038))
    col = g.mix(g.mul(scuff, .40), col, (.250, .196, .140))
    col = g.mix(g.mul(rim, .40), col, (.560, .485, .385))
    col = g.mix(g.mul(nick, .88), col, g.mix(fine, (.045, .033, .024), (.130, .092, .062)))
    col = g.mix(g.mul(craze, .45), col, (.110, .078, .050))
    col = g.mix(g.mul(grime, .85), col, DIRT)
    r = g.lerp(g.m('MAXIMUM', smear, stain), g.lerp(g.step(sheen, .28, .62), .48, .66), .78)
    r = g.lerp(g.m('MAXIMUM', grime, nick), r, .84)
    h = g.add(g.mul(grain, .17), g.mul(mid, .06))
    h = g.m('SUBTRACT', h, g.add(g.mul(nick, .16), g.mul(craze, .08), g.mul(scuff, .02)))
    return g.done(col, r, 0.0, h)


def mat_rubber(name="ATLAS_Rubber", tone=1.0, beads=False):
    g = G(name)
    blot, mid, fine = g.noise(.05, 6, .6), g.noise(.45, 5, .6, seed=1), g.noise(3.0, 3, .5, seed=2)
    h = g.add(g.mul(fine, .035), g.mul(mid, .05))
    top = g.step(g.convex(.5), .30, .75)
    low = g.step(g.crevice(1.2), .22, .75)
    if beads:
        s, v, end = g.attr("rib")
        gap = lambda x: g.m('ABSOLUTE', g.m('SUBTRACT', g.m('FRACT', g.add(x, .5)), .5))      # 0 in a groove, .5 on top
        n = g.node("ShaderNodeTexWhiteNoise", noise_dimensions='1D')
        g.put(n.inputs["W"], g.m('FLOOR', s))
        row = g.add(g.mul(v, 1 / 1.34), g.mul(n.outputs["Value"], .55), g.off(g.noise(.5, 2, .5, seed=5), .5))
        body = g.mul(g.step(v, 2.0, 2.9), g.step(end, .05, .5))
        nub = g.mul(g.lerp(.35, 1.0, g.step(gap(s), .04, .30)), g.lerp(.12, 1.0, g.step(gap(row), .03, .30)))
        h = g.add(h, g.mul(body, nub, .46))
        top = g.mul(g.step(nub, .70, .98), g.step(g.convex(.7), .10, .55), body)
        low = g.mul(g.inv(g.step(nub, .16, .55)), body)
    grime = g.mul(low, g.step(blot, .36, .66))
    film = g.mul(g.step(g.noise(.03, 6, .65, seed=3), .52, .72), g.step(mid, .35, .62))
    col = g.mix(blot, tuple(.0105 * tone * v for v in (1, .99, .98)), tuple(.022 * tone * v for v in (1.02, 1, .97)))
    col = g.mix(g.mul(top, .62), col, (.112, .109, .105))
    col = g.mix(g.mul(grime, .30), col, (.070, .055, .038))
    col = g.mix(g.mul(film, .10), col, DUST)
    r = g.lerp(top, g.lerp(blot, .60, .74), .48)
    r = g.lerp(g.m('MAXIMUM', grime, film), r, .90)
    return g.done(col, r, 0.0, h)


def mat_steel(name, tint=(.40, .398, .395), rough=.28, dirt=.55):
    g = G(name)
    blot, fine = g.noise(.25, 5, .6), g.noise(2.4, 4, .6)
    grime = g.mul(g.step(g.crevice(.9), .35, .85), g.lerp(blot, .5, 1.0))
    edge = g.step(g.convex(.3), .3, .8)
    col = g.mix(fine, tuple(v * .74 for v in tint), tint)
    col = g.mix(g.mul(edge, .5), col, (.70, .69, .67))
    col = g.mix(g.mul(grime, dirt), col, (.026, .021, .017))
    return g.done(col, g.lerp(grime, g.lerp(fine, rough - .06, rough + .13), .8), g.m('SUBTRACT', .97, g.mul(grime, .8), clamp=True), g.mul(fine, .05))


def mat_wake(mask):
    """Safety orange, thumbed darker, its legend cut in and half filled."""
    g = G("ATLAS_WakeKey")
    _, _, ink = g.rgb(g.image(mask, front=True))
    blot, fine = g.noise(.16, 5, .6), g.noise(1.6, 5, .6)
    near = g.convex(.8)
    worn = g.step(g.add(g.mul(near, 1.1), g.off(fine, 1.5)), .56, .78)
    col = g.mix(blot, (.375, .080, .009), (.560, .148, .018))
    col = g.mix(g.mul(worn, .45), col, (.72, .33, .115))
    col = g.mix(g.mul(g.step(g.crevice(1.5), .3, .8), .8), col, (.070, .024, .009))
    col = g.mix(g.mul(g.step(g.noise(.35, 5, .7, dist=1.0, seed=3), .57, .67), .6), col, (.100, .032, .011))
    col = g.mix(g.mul(g.step(g.scan(CAST, "rough", 14.0, .8), .56, .74), .4), col, (.62, .30, .13))
    col = g.mix(g.chips(1.3, .025, 9), col, (.090, .050, .030))
    col = g.mix(g.mul(ink, .95), col, (.020, .012, .009))
    return g.done(col, g.lerp(fine, .36, .58), 0.0, g.m('SUBTRACT', g.mul(fine, .08), g.mul(ink, .30)))


def mat_plain(name, col, rough):
    return P.flat_material(name, col, rough, 0.0)


# ── Assembly ─────────────────────────────────────────────────────────
def build():
    random.seed(2042)
    cache = os.path.join(P.CACHE, "derived")
    os.makedirs(cache, exist_ok=True)
    mask = os.path.join(cache, "atlas_masks.png")
    draw_masks(mask)
    M = dict(metal=mat_metal(mask), frame=mat_metal(mask, .52, .10, "ATLAS_Frame", marks=False),
             housing=mat_metal(mask, .74, .42, "ATLAS_Housing", marks=False), rail=mat_rail(),
             rubber=mat_rubber(beads=True), plain=mat_rubber("ATLAS_WheelRubber", 1.0), steel=mat_steel("ATLAS_Steel"),
             clip=mat_steel("ATLAS_Clip", (.42, .405, .385), .42, .7), brass=mat_steel("ATLAS_LensRing", (.27, .215, .14), .38, .5),
             wake=mat_wake(mask), black=mat_plain("ATLAS_Black", (.0032, .0036, .0044), .22),
             optic=mat_plain("ATLAS_Optic", (.005, .009, .015), .05), inlay=mat_plain("ATLAS_Inlay", (.030, .029, .030), .55),
             gasket=mat_plain("ATLAS_Gasket", (.006, .006, .007), .75))
    parts = []

    def add(o, mat):
        P.assign(o, M[mat])
        parts.append(o)

    add(chassis(), "metal")
    add(window_frame(), "frame")
    add(wake_housing(), "housing")
    for s in (-1, 1):
        add(rail(s), "rail")
        add(soften(slab("bar", rounded(rect(2.0, 15.4, s * 147.6, 55.5), .5, 2), -15.5, -2.2), .3, 2), "frame")
        for t in (-1, 1):
            add(bumper(s, t), "rubber")
            add(clip(s, t), "clip")
    plates, turns = back_plate()
    for o in plates:
        add(o, "metal")
    for o in turns:
        add(o, "steel")
    for x, y in SCREWS_METAL:
        add(screw(x, y, -1.0), "steel")
    for x, y in SCREWS_RAIL:
        add(screw(x, y, -.75), "steel")
    add(screw(*WAKE_SCREW, 1.35, 2.15), "steel")
    w, h = WINDOW
    add(slab("glass", octagon(w - 5.4, h - 5.4, 3.0), -3.2, DISPLAY_Z - .1), "black")
    add(slab("camglass", rounded(rect(25.6, 7.6, 0, CAMERA_Y), 3.75, 12), -1.55, -1.05), "black")
    for x in (-6.3, 6.3):
        ring, dome = lens(x)
        add(ring, "brass")
        add(dome, "optic")
    x, y = WHEEL_AT[:2]
    add(slab("wheelwell", rounded(rect(8.8, 27.6, x, y), 1.5, 4), -24.5, -17.5), "gasket")
    for k in (1, -1):
        c = y + k * 17.8
        add(slab("inlay", rounded([(x - .3 + 1.9, c - k * 1.6), (x - .3, c + k * 1.7), (x - .3 - 1.9, c - k * 1.6)][::k], .2, 2), -.5, .235), "inlay")

    wheel, key = wheel_mesh(), wake_mesh()
    P.assign(wheel, M["plain"])
    P.assign(key, M["wake"])
    key.data.transform(Matrix.Translation(Vector(WAKE_AT)))        # the legend projects in body space
    me = bpy.data.meshes.new("display")
    a, b = SCREEN[0] / 2, SCREEN[1] / 2
    me.from_pydata([(-a, -b, 0), (a, -b, 0), (a, b, 0), (-a, b, 0)], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new(name="UVMap")
    for lp, c in zip(uv.data, ((0, 0), (1, 0), (1, 1), (0, 1))):
        lp.uv = c
    disp = P.link(bpy.data.objects.new("display", me))
    P.assign(disp, mat_plain("ATLAS_Display", (.004, .012, .016), .34))
    body = P.join(parts, "SM_ATLAS_Body")
    for o, name in ((body, "SM_ATLAS_Body"), (wheel, "SM_ATLAS_Wheel"), (key, "SM_ATLAS_Wake"), (disp, "SM_ATLAS_Display")):
        o.data.transform(Matrix.Scale(MM, 4))
        o.data.update()
        o.name = o.data.name = name
    return body, wheel, key, disp


def main():
    P.reset_scene()
    body, wheel, key, disp = build()
    print("tris", {o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in (body, wheel, key, disp)}, flush=True)
    if PREVIEW:
        wheel.location = Vector(WHEEL_AT) * MM
        disp.location = Vector(PIVOTS["SM_ATLAS_Display"]) * MM
        os.makedirs(PDIR, exist_ok=True)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(PDIR, "atlas_terminal.blend"))
        return
    for o, res in ((body, RES), (wheel, 512), (key, 512)):
        slot = P.bake_pbr_atlas(o, o.name, FOLDER, res=res, ao_samples=48)
        if o is key:
            o.data.transform(Matrix.Translation(-Vector(WAKE_AT) * MM))
        P.finish_static(o, o.name, FOLDER, [slot], "modelled, procedural wear (own work)")
    P.finish_static(disp, disp.name, FOLDER, [{"slot": "ATLAS_Display", "runtime": True}], "modelled; drawn by the game", collision=None)
    print(json.dumps({"pivots_mm": PIVOTS}))


if __name__ == "__main__":
    main()
