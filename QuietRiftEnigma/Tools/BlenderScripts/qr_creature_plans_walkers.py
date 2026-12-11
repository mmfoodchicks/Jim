"""
Quiet Rift: Enigma -- creature plug-in: runners, pack hunters, the
Ironstag and the ten legacy walkers (group C4).

Loaded by qr_build_photoreal_creatures.py through register(K). Every
species here gets its own body plan (K.CUSTOM_PLANS); elites reuse their
base's plan and read their own feats from K.ELITES. Body plans follow the
Visual World & Ecology Bible v1.5 fauna table and PLANET_MATERIALS_
SCIENCE.md section 7: no fur, no hooves, no muzzles, no eyeballs (faces
are flat sensor plates, scraper lips, hook mandibles); ONE signature
material cue per species carries the S2/S3 shine, bodies stay matte.

  ANI_RIDGE_COURSER (+ ANI_RIDGE_COURSER_STORMLINE)
      Long lean runner on six limbs with three roles: long J-curved
      spring forelegs (blade feet), heavy drive hindlegs (thigh mass,
      padded feet), slim splayed stabiliser outriggers at mid-body. Flat
      pale opal sensor-plate face with lateral slit nostrils; stiff
      counterbalance tail carrying a vertical vane. Matte pebble-grain
      skin with reflective seams (a sparse seam network in the skin
      material: paler, coated lines). Stormline: longer body and vane
      tail, straight stiff outriggers held rigid in the gait, head
      carried low and forward, bright pale opal vane edges.
  PRD_VANE_RIPPERS (+ PRD_VANE_RIPPERS_GALEPACK)
      Knife-thin (laterally compressed) pack hunter on four long legs,
      head low and forward. Three swept dorsal steering vanes of dark
      opal, sand-scuffed matte with bright worn edges; flat pale sensor
      face. Galepack: larger vanes with paler, brighter edges.
  PRD_IRONSTAG_STALKER
      Tall, deep-chested four-legged hunter, neck carried high. Ferric
      blade antlers: flat knife-section blades (goethite-haematite body,
      magnetite cutting edges via a per-vertex edge attribute) in a
      swept crown with forward tines. Rigid magnetite chest plate with
      rust rims. Iron-red hide with magnetite flecks.
  Legacy ANM_ walkers (project-only species; same rules):
      RidgebackGrazer  hexapod grazer, staggered frosted opal ridge plates
      GlasshornRunner  gracile runner, clear light-pipe horn, lit tip
      AshbackBoar      wedge-bodied rooter, ash-grey crust tiles, ceramic tusks
      HookjawStalker   low stalker, pale opal lateral hook mandibles
      ThornhideDray    hunched scavenger, ruff of frosted opal thorns
      MireOx           six broad-padded legs for mud, wet mud-caked hide,
                       ceramic horns off a bony brow shield
      IronmantleBeetle hexapod under overlapping iron (magnetite) mantle plates
      PaleRafter       gaunt cave glider, translucent light-pipe-veined
                       membranes slung between fore- and hindlimbs
      StonebellyTortoise hexapod under a dome of opal-apatite ceramic scutes
      EmbermaneAlpha   heavy predator, fire-opal mane spikes with far-red
                       glow at the roots

Everything is in metres (X forward, Y left, Z up, ground at z = 0).
Materials are built here from K.R helpers, keyed by species id.
"""

import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

P = None   # qr_pbr_pipeline, bound in register()
R = None   # qr_rift_materials, bound in register()
_CUR = [""]       # species id of the plan being built (for hooks)
SOFT = "_soft"   # dummy group: pre-weighted parts (the armature ignores it)
EDGE_ATTR = "qr_edge"
_DEBUG = bool(__import__("os").environ.get("QR_C4_DEBUG"))


def _mir(v):
    return Vector((v.x, -v.y, v.z))


def _sm(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3 - 2 * t)


# ─── Elite helpers ───────────────────────────────────────────────────

def _base(sid, K):
    return K.ELITES[sid]["base"] if sid in K.ELITES else sid


def _efeats(sid, f, K):
    """Plan feats plus the elite's own feats_add (the core merges an
    elite's feats_add into its design dict only, not into p['feats'])."""
    out = dict(f)
    for t in K.ELITES.get(sid, {}).get("design", {}).get("feats_add", []):
        k, _, v = t.partition(":")
        out.setdefault(k, int(v) if v else True)
    return out


# ─── Geometry helpers ────────────────────────────────────────────────

def _frame(zdir, xhint, origin=(0, 0, 0)):
    """4x4 with local Z -> zdir, local X -> xhint (orthogonalised)."""
    z = Vector(zdir).normalized()
    x = Vector(xhint) - z * Vector(xhint).dot(z)
    if x.length < 1e-6:
        x = z.orthogonal()
    x.normalize()
    y = z.cross(x)
    m = Matrix((x, y, z)).transposed().to_4x4()
    m.translation = Vector(origin)
    return m


def _place(o, m):
    o.data.transform(m)
    o.data.update()
    return o


def _thorn(K, base, direction, length, radius, mat, sides=9):
    """Organic spine: a continuous taper from a flared root to a sharp
    tip, smooth-shaded (K.shard's straight hex shaft + cone tip reads as a
    pencil). Root sunk below `base` so it grows out of the skin."""
    L, r = length, radius
    o = P.lathe("thorn", [(-r * 0.6, 0.0), (-r * 0.6, r * 1.05), (0.0, r), (L * 0.2, r * 0.8), (L * 0.45, r * 0.55),
                          (L * 0.7, r * 0.3), (L * 0.9, r * 0.1), (L, 0.0)], sides, axis='Z')
    K._orient(o, base, direction)
    P.shade_smooth_auto(o, 70)
    P.assign(o, mat)
    return o


def _probe(B, tag="QRProbeC4"):
    """Polygonise the elements added so far and return a BVH of that
    surface (same smoothing as the final skin, no lump / decimation)."""
    ob = B.build_mesh(tag, 1 << 30)
    me = ob.data
    vs = [v.co.copy() for v in me.vertices]
    fs = [tuple(pl.vertices) for pl in me.polygons]
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.meshes.remove(me)
    return BVHTree.FromPolygons(vs, fs)


def _ray(bvh, origin, direction, far=40.0):
    d = Vector(direction).normalized()
    loc, nrm, _i, _d = bvh.ray_cast(Vector(origin), d, far)
    if loc is None:
        return None, None
    nrm = nrm.normalized()
    if nrm.dot(d) > 0:
        nrm = -nrm
    return loc, nrm


def _down(bvh, x, y, top=20.0):
    return _ray(bvh, (x, y, top), (0, 0, -1), top * 2)


def _toward(bvh, origin, target):
    """Ray from origin toward target; the first skin hit."""
    o, t = Vector(origin), Vector(target)
    return _ray(bvh, o, t - o, (t - o).length * 1.5 + 1.0)


def _plate(name, a, b, depth, mat, segs=24, rim=0.82):
    """Flat sensor plate / shield: a low lens, flat face at z = depth,
    bevelled rim, base at z = 0; semi-axes a (local X) and b (local Y)."""
    o = P.lathe(name, [(0.0, 0.0), (0.0, 1.0), (depth * 0.45, 0.985), (depth * 0.85, rim + 0.1),
                       (depth, rim), (depth, 0.0)], segs, axis='Z')
    o.scale = (a, b, 1.0)
    P.apply_all(o)
    P.shade_smooth_auto(o, 50)
    P.assign(o, mat)
    return o


def _dish(name, a, b, depth, thick, mat, segs=28, rings=6):
    """Curved shield: a spherical-cap shell (convex toward +Z), semi-axes
    a, b, sagitta `depth`, shell `thick`, rolled rim."""
    prof = []
    for i in range(rings + 1):
        t = i / rings
        prof.append((depth * (1 - t * t), t))
    outer = prof
    inner = [(z - thick, r * 0.97) for z, r in reversed(prof)]
    o = P.lathe(name, outer + inner, segs, axis='Z')
    o.scale = (a, b, 1.0)
    P.apply_all(o)
    P.shade_smooth_auto(o, 45)
    P.assign(o, mat)
    return o


def _tile(name, rx, ry, thick, mat, rnd, sides=7, irregular=0.18, bend=0.0, dome=0.55):
    """Irregular polygon plate (crust tile, scute, mantle plate): base at
    z = 0, domed top up to `thick`, base curved by radius `bend` (> 0
    follows a convex body). rx / ry semi-axes along local X / Y."""
    bm = bmesh.new()
    ang0 = rnd.uniform(0, math.tau)
    outline = []
    for k in range(sides):
        a = ang0 + math.tau * k / sides + rnd.uniform(-0.25, 0.25) * math.tau / sides
        f = 1.0 + rnd.uniform(-irregular, irregular)
        outline.append((math.cos(a) * rx * f, math.sin(a) * ry * f))
    top_c = bm.verts.new((0.0, 0.0, thick))
    mid = [bm.verts.new((x * 0.62, y * 0.62, thick * (1.0 - 0.3 * dome))) for x, y in outline]
    rim_t = [bm.verts.new((x, y, thick * (1.0 - dome))) for x, y in outline]
    rim_b = [bm.verts.new((x * 0.97, y * 0.97, 0.0)) for x, y in outline]
    bot_c = bm.verts.new((0.0, 0.0, -thick * 0.15))
    n = sides
    for k in range(n):
        j = (k + 1) % n
        bm.faces.new((top_c, mid[k], mid[j]))
        bm.faces.new((mid[k], rim_t[k], rim_t[j], mid[j]))
        bm.faces.new((rim_t[k], rim_b[k], rim_b[j], rim_t[j]))
        bm.faces.new((rim_b[j], rim_b[k], bot_c))
    if bend > 0:
        for v in bm.verts:
            v.co.z -= (v.co.x ** 2 + v.co.y ** 2) / (2.0 * bend)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object(name, bm)
    P.shade_smooth_auto(o, 40)
    P.assign(o, mat)
    return o


def _band(name, x0, hl, ry, rz, zc, t_max, thick, lap, mat, nt=18):
    """Transverse armour band: an elliptic arch (semi-axes ry, rz about
    height zc, from -t_max to +t_max rad off the top) swept from x0 - hl
    to x0 + hl, rear rim raised by `lap` * length (shingle overlap),
    shell `thick` thick with a rolled rear lip."""
    bm = bmesh.new()
    xs = (x0 + hl, x0 + hl * 0.3, x0 - hl * 0.4, x0 - hl)
    outer, inner = [], []
    for i, x in enumerate(xs):
        u = (x0 + hl - x) / (2 * hl)                 # 0 front -> 1 rear
        g = 1.0 + 0.06 * u + lap * u * u * 0.5       # rear rim stands proud
        ro, ri = [], []
        for j in range(nt + 1):
            t = -t_max + 2 * t_max * j / nt
            y, z = ry * g * math.sin(t), rz * g * math.cos(t)
            nrm = Vector((0.0, math.sin(t) / ry, math.cos(t) / rz)).normalized()
            p0 = Vector((x, y, zc + z))
            ro.append(bm.verts.new(p0))
            ri.append(bm.verts.new(p0 - nrm * thick * (1.6 if i == len(xs) - 1 else 1.0)))
        outer.append(ro)
        inner.append(ri)
    for i in range(len(xs) - 1):
        for j in range(nt):
            bm.faces.new((outer[i][j], outer[i + 1][j], outer[i + 1][j + 1], outer[i][j + 1]))
            bm.faces.new((inner[i][j + 1], inner[i + 1][j + 1], inner[i + 1][j], inner[i][j]))
    for i in (0, len(xs) - 1):
        for j in range(nt):
            bm.faces.new((outer[i][j], outer[i][j + 1], inner[i][j + 1], inner[i][j]))
    for j in (0, nt):
        for i in range(len(xs) - 1):
            bm.faces.new((outer[i][j], inner[i][j], inner[i + 1][j], outer[i + 1][j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object(name, bm)
    P.shade_smooth_auto(o, 40)
    P.assign(o, mat)
    return o


def _ribbon_blade(name, pts, widths, wdirs, thick, mat, tip=True):
    """Flat knife-section blade swept along a 3D polyline. Section: two
    sharp edges at +-width (EDGE_ATTR = 1), full thickness across the
    middle. wdirs: per point, the in-plane width direction (orthogonalised
    against the tangent). Pointed tip when tip=True."""
    pts = [Vector(p) for p in pts]
    sec = [(1.0, 0.0, 1.0), (0.78, 0.35, 0.0), (0.25, 1.0, 0.0), (-0.25, 1.0, 0.0), (-0.78, 0.35, 0.0),
           (-1.0, 0.0, 1.0), (-0.78, -0.35, 0.0), (-0.25, -1.0, 0.0), (0.25, -1.0, 0.0), (0.78, -0.35, 0.0)]
    bm = bmesh.new()
    lay = bm.verts.layers.float.new(EDGE_ATTR)
    rings = []
    n = len(pts)
    last = n - 1 if tip else n
    for i in range(last):
        if i == 0:
            t = (pts[1] - pts[0]).normalized()
        elif i == n - 1:
            t = (pts[-1] - pts[-2]).normalized()
        else:
            t = ((pts[i + 1] - pts[i]).normalized() + (pts[i] - pts[i - 1]).normalized()).normalized()
        w = Vector(wdirs[i]) - t * Vector(wdirs[i]).dot(t)
        w.normalize()
        nn = t.cross(w).normalized()
        ring = []
        for sw, st, e in sec:
            v = bm.verts.new(pts[i] + w * (sw * widths[i]) + nn * (st * thick[i] * 0.5))
            v[lay] = e
            ring.append(v)
        rings.append(ring)
    m = len(sec)
    for r0, r1 in zip(rings, rings[1:]):
        for s in range(m):
            q = (s + 1) % m
            bm.faces.new((r0[s], r0[q], r1[q], r1[s]))
    bm.faces.new(rings[0][::-1])
    if tip:
        tv = bm.verts.new(pts[-1])
        tv[lay] = 1.0
        for s in range(m):
            bm.faces.new((rings[-1][s], rings[-1][(s + 1) % m], tv))
    else:
        bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = P.link(bpy.data.objects.new(name, me))
    # bmesh float layer -> mesh attribute of the same name
    P.shade_smooth_auto(o, 55)
    P.assign(o, mat)
    return o


def _soft_fn(B, obj, fn):
    """Pre-weight a part from its rest position: fn(co) -> {bone: w}."""
    P.apply_all(obj)
    groups = {}
    for v in obj.data.vertices:
        for n, w in fn(v.co).items():
            if w <= 1e-4:
                continue
            if n not in groups:
                groups[n] = obj.vertex_groups.new(name=n)
            groups[n].add([v.index], w, 'REPLACE')
    B.part(obj, SOFT)
    return obj


def _blend_x(xs, names):
    """Weights blending along X between bone stations: xs ascending
    breakpoints between consecutive names (len(names) = len(xs) + 1),
    names ordered from -X to +X."""
    def fn(co, xs=xs, names=names):
        for k, xb in enumerate(xs):
            if co.x < xb - 0.04:
                return {names[k]: 1.0}
            if co.x < xb + 0.04:
                t = _sm((co.x - (xb - 0.04)) / 0.08)
                return {names[k]: 1.0 - t, names[k + 1]: t}
        return {names[-1]: 1.0}
    return fn


# ─── Skeleton helpers ────────────────────────────────────────────────

def _trunk(B, segs):
    for c, semi in segs:
        B.ellipsoid(c, semi)


def _spine(B, pts, rz):
    """pts = 4 points: pelvis tail-end .. spine_02 tip (ascending x)."""
    p0, p1, p2, p3 = [Vector(q) for q in pts]
    B.bone("pelvis", p0, p1, "root", rz * 0.95)
    B.bone("spine_01", p1, p2, "pelvis", rz)
    B.bone("spine_02", p2, p3, "spine_01", rz * 0.95)


def _sbone(x, x1, x2):
    return "pelvis" if x < x1 else ("spine_01" if x < x2 else "spine_02")


def _neck(B, pts, radii, parent="spine_02"):
    pts = [Vector(q) for q in pts]
    for k in range(len(pts) - 1):
        B.tube(pts[k], pts[k + 1], radii[k], radii[k + 1])
    B.bone("neck", pts[0], pts[-1], parent, radii[0], radii[-1])


def _tail(B, pts, radii, parent="pelvis"):
    pts = [Vector(q) for q in pts]
    for k in range(3):
        B.tube(pts[k], pts[k + 1], radii[k], radii[k + 1])
        B.bone(f"tail_{k + 1:02d}", pts[k], pts[k + 1], parent if k == 0 else f"tail_{k:02d}", radii[k], radii[k + 1])
    return pts


def _leg(B, i, joints, radii, parent, side, front, splay=False, bend=None, amp=1.0, lift=0.5, muscle=None):
    """Three-bone leg (metaball tubes + bones). joints = hip, knee, ankle,
    toe (toe on the ground). Same dict shape as plan_walker's legs, plus
    gait knobs (bend = (thigh, shank, foot, push) per unit of swing
    flexion; amp = stride scale; lift = sideways lift of splay legs)."""
    names = [f"leg_{i:02d}_{c}" for c in "abc"]
    js = [Vector(j) for j in joints]
    js[3] = js[3] + Vector((0, 0, radii[3] * 1.05))
    for k in range(3):
        B.tube(js[k], js[k + 1], radii[k], radii[k + 1])
        B.bone(names[k], js[k], js[k + 1], parent if k == 0 else names[k - 1], radii[k], radii[k + 1])
    if muscle:
        c, semi = muscle
        B.ellipsoid(c, semi)
    lg = dict(names=names, side=side, front=front, x=js[0].x, splay=splay, toe=js[3], r=radii[3],
              r0=radii[0], amp=amp, lift=lift, joints=js)
    if bend:
        lg["bend"] = bend
    return lg


def _pair(B, i0, joints, radii, parent, front, **kw):
    """Left leg from `joints` (+Y side) and its mirror; returns 2 dicts."""
    js = [Vector(j) for j in joints]
    mus = kw.pop("muscle", None)
    out = []
    for k, sd in enumerate((1, -1)):
        jj = js if sd > 0 else [_mir(j) for j in js]
        mm = None
        if mus:
            mm = (Vector(mus[0]) if sd > 0 else _mir(Vector(mus[0])), mus[1])
        out.append(_leg(B, i0 + k, jj, radii, parent, sd, front, muscle=mm, **kw))
    return out


# ─── Feet, faces ─────────────────────────────────────────────────────

def _foot(B, K, lg, kind, mat=None, scale=1.0):
    """Non-hoof feet. 'pad': broad sole pad; 'claws': pad + 3 short
    claws; 'blade': spring-leg sole elongated forward + toe cap;
    'spike': stilt tip; 'column': round weight-bearing pad with nail
    plates round the front."""
    toe, r = lg["toe"], lg["r"] * scale
    c = lg["names"][2]
    fwd = 1.0
    if kind in ("pad", "claws", "column"):
        k = 1.5 if kind == "column" else 1.25
        B.ellipsoid((toe.x + r * 0.25, toe.y, r * 0.55), (r * k * 1.25, r * k, r * 0.55))
    if kind == "claws" and mat is not None:
        for s in (-1, 0, 1):
            base = Vector((toe.x + r * 1.2, toe.y + s * r * 0.6, r * 0.45))
            B.part(K.shard(base, (fwd, s * 0.25, -0.45), r * 1.15, r * 0.28, mat, sides=6, flat=0.7), c)
    elif kind == "blade":
        B.ellipsoid((toe.x + r * 0.9, toe.y, r * 0.45), (r * 2.2, r * 1.05, r * 0.45))
        if mat is not None:
            B.part(K.shard(Vector((toe.x + r * 2.2, toe.y, r * 0.5)), (1, 0, -0.35), r * 1.2, r * 0.6, mat,
                           sides=6, flat=0.55), c)
    elif kind == "spike" and mat is not None:
        B.part(K.shard(toe + Vector((0, 0, r * 0.3)), (0, 0, -1), r * 1.6, r * 0.75, mat, sides=6), c)
    elif kind == "column" and mat is not None:
        for s in (-1.0, -0.4, 0.4, 1.0):
            a = s * 0.9
            base = Vector((toe.x + math.cos(a) * r * 1.55, toe.y + math.sin(a) * r * 1.45, r * 0.35))
            nail = P.lathe("nail", [(0.0, 0.0), (0.0, r * 0.42), (r * 0.25, r * 0.36), (r * 0.32, 0.0)], 8, axis='Z')
            nail.scale = (0.6, 1.0, 1.0)
            P.apply_all(nail)
            _place(nail, _frame((math.cos(a), math.sin(a), -0.25), (0, 0, 1), base))
            P.shade_smooth_auto(nail, 50)
            P.assign(nail, mat)
            B.part(nail, c)


def _shell_plate(name, bvh, center, normal, a, b, thick, mat, rings=6, segs=24):
    """Plate grown ON the skin: an elliptical patch (semi-axes a along
    the up hint, b sideways) projected onto the probe surface along
    -normal, thickest in the middle, feathered to a thin rim, its
    underside sunk a little into the skin -- an integrated shield, not a
    lens stuck on."""
    n = Vector(normal).normalized()
    F = _frame(n, (0, 0, 1), center)
    deep = max(a, b) * 1.1   # a hit deeper than this grazed past the head (neck / chest behind)

    def proj(t, ang, sh):
        q = F @ Vector((a * t * sh * math.cos(ang), b * t * sh * math.sin(ang), 0.0))
        hit, hn = _ray(bvh, q + n * 0.3, -n, 0.8)
        if hit is not None and (q - hit).dot(n) > deep:
            hit = None
        return q, hit, hn

    # off the silhouette the rim pulls in: one pull-in per angle, smoothed
    # round the rim (per-vertex pull-ins left a sawtooth edge)
    shs = []
    for j in range(segs):
        s_ = 0.4
        for sh in (1.0, 0.92, 0.84, 0.76, 0.68, 0.6, 0.5, 0.4):
            if proj(1.0, math.tau * j / segs, sh)[1] is not None:
                s_ = sh
                break
        shs.append(s_)
    shs = [min(shs[j - 1], shs[j], shs[(j + 1) % segs]) for j in range(segs)]
    shs = [(shs[j - 1] + 2.0 * shs[j] + shs[(j + 1) % segs]) * 0.25 for j in range(segs)]
    bm = bmesh.new()
    top, bot = [], []
    for i in range(rings + 1):
        t = i / rings
        rt, rb = [], []
        for j in range(1 if i == 0 else segs):
            ang = math.tau * j / segs
            q, hit, hn = proj(t, ang, shs[j])
            if hit is None:
                for sh in (0.84, 0.68, 0.5, 0.3):
                    q, hit, hn = proj(t, ang, shs[j] * sh)
                    if hit is not None:
                        break
            if hit is None:
                hit, hn = q, n
            h = thick * (1.0 - 0.75 * t ** 4)
            rt.append(bm.verts.new(hit + hn * h))
            rb.append(bm.verts.new(hit - hn * 0.004))
        top.append(rt)
        bot.append(rb)
    for lay, flip in ((top, False), (bot, True)):
        for j in range(segs):
            f = (lay[0][0], lay[1][j], lay[1][(j + 1) % segs])
            bm.faces.new(f[::-1] if flip else f)
        for i in range(1, rings):
            for j in range(segs):
                k = (j + 1) % segs
                f = (lay[i][j], lay[i + 1][j], lay[i + 1][k], lay[i][k])
                bm.faces.new(f[::-1] if flip else f)
    for j in range(segs):
        k = (j + 1) % segs
        bm.faces.new((top[rings][j], bot[rings][j], bot[rings][k], top[rings][k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object(name, bm)
    P.shade_smooth_auto(o, 50)
    P.assign(o, mat)
    return o


# Canon gives a PALE sensor faceplate only to the Courser and the Vane
# Rippers; elsewhere a pale disc at the tip of the head reads as a pig's
# nose, so the other species get a horn-dark shield.
_PALE_FACE = ("ANI_RIDGE_COURSER", "PRD_VANE_RIPPERS")


def _dark_face(K, sid):
    base = _base(sid, K)
    d = dict(K.DESIGN.get(base, {}), **(K.ELITES[sid].get("design", {}) if sid in K.ELITES else {}))
    back = d.get("back") or (0.4, 0.37, 0.33)
    g = sum(back) / 3.0
    tint = tuple(max(0.05, (c * 0.4 + g * 0.6) * 0.72) for c in back)
    return R.ceramic_plate(sid + "_FaceShield", tint, grime=(0.1, 0.09, 0.08), rough=0.5, coat=(0.3, 0.25))


def _slit(K, bvh, c, n, along, semi, mat):
    """A slit lying IN the skin at c (outward normal n): the long axis
    follows the surface tangent nearest `along`, and the slit sinks by the
    head's curvature under its ends, so neither end stands proud. A long
    blob tilted by a fixed Euler angle pokes out of a curved head like a
    thorn. semi = (depth, width, half-length)."""
    n = Vector(n).normalized()
    t = Vector(along) - n * Vector(along).dot(n)
    if t.length < 1e-6:
        t = n.orthogonal()
    t.normalize()
    s = t.cross(n)
    sink = 0.0
    for e in (1.0, -1.0):
        q = Vector(c) + t * semi[2] * e * 0.85
        hit, _hn = _ray(bvh, q + n * semi[2], -n, semi[2] * 3.0)
        if hit is not None:
            sink = max(sink, (q - hit).dot(n))
    sink = min(sink, semi[0] * 0.75) + semi[0] * 0.2
    o = K._blob((0, 0, 0), semi, mat)
    m = Matrix((n, s, t)).transposed().to_4x4()
    m.translation = Vector(c) - n * sink
    o.data.transform(m)
    return o


def _face(B, K, hb, spec, face_mat, slit_mat, conform=None):
    """Flat sensor plate + lateral slit nostrils + a mouth slit, rigid on
    the head bone. spec: plate=(offset, normal, a, b, depth),
    nostrils=(offset, len, half-gap) or None, mouth=(offset, half-width).
    The plate is always grown ON the head (projected onto a probe of the
    body so far) and sized to cover the whole front of the head: a small
    lens on the tip of a tapered head reads as a snout. Nostrils are
    long, near-vertical slits LOW on the sides of the face, behind the
    plate rim -- a horizontal slit high on the head reads as an eye."""
    off, nrm, a, b, dp = spec["plate"]
    bvh = conform if conform is not None else _probe(B, "QRFaceProbeC4")
    sid = _CUR[0]
    if not any(sid.startswith(k) for k in _PALE_FACE):
        face_mat = _dark_face(K, sid)
    pl = _shell_plate("faceplate", bvh, hb + Vector(off), nrm, a * 1.3, b * 1.25, dp, face_mat)
    B.part(pl, "head")
    ns = spec.get("nostrils")
    if ns:
        o, ln, gap = ns
        for sd in (1, -1):
            tgt = hb + Vector((o[0] + ln * 0.5, 0.0, o[2] - ln * 1.3))
            hit, hn = _ray(bvh, tgt + Vector((0, sd * (gap + 2.0), 0)), (0, -sd, 0), gap + 4.0)
            if hit is None:
                hit, hn = hb + Vector((o[0], sd * gap, o[2] - ln * 1.3)), Vector((0, sd, 0))
            B.part(_slit(K, bvh, hit, hn, (0.55, 0.0, 1.0), (ln * 0.09, ln * 0.07, ln * 0.7), slit_mat), "head")
    mo = spec.get("mouth")
    if mo:
        o, hw = mo
        B.part(K._blob(hb + Vector(o), (hw * 0.4, hw, hw * 0.09), slit_mat), "head")


# ─── Materials ───────────────────────────────────────────────────────

def _skin_seams(sid, cell_m=0.14, width_m=0.0035, pale=0.28, coat=(0.6, 0.12), stretch=2.2):
    """'Pebble-grain with reflective seams' (Courser hide canon): a sparse,
    broken network of fine seams between skin panels -- paler, smoother
    and clear-coated (silica-cuticle seams), slightly grooved. Edits the
    species' own baked skin material (Skin_<sid>), so it bakes into BC /
    ORM (coat weight -> ORM alpha) like the rest of the hide."""
    m = bpy.data.materials.get("Skin_" + sid)
    if m is None:
        return
    nt = m.node_tree
    b = R._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0 / stretch, 1.0, 1.0)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.feature = 'DISTANCE_TO_EDGE'
    vo.inputs["Scale"].default_value = 1.0 / cell_m
    vo.inputs["Randomness"].default_value = 0.85
    nt.links.new(mp.outputs["Vector"], vo.inputs["Vector"])
    w = width_m / cell_m
    line = R._mr(nt, vo.outputs["Distance"], w, 0.0, 0.0, 1.0)
    brk = R._noise(nt, tc, 1.0 / (cell_m * 2.5), 2.0, 0.5)
    keep = R._mr(nt, brk.outputs["Fac"], 0.47, 0.55, 0.0, 1.0)
    mask = R._math(nt, 'MULTIPLY', line, keep, clamp=True)
    col = R._color_socket(nt, b)
    pal = R._mix_rgb(nt, 1.0, col, (1.0 + pale, 1.0 + pale, 1.0 + pale * 0.9), 'MULTIPLY')
    nt.links.new(R._mix_rgb(nt, mask, col, pal), b.inputs["Base Color"])
    r0 = R._rough_socket(nt, b)
    nt.links.new(R._mix_f(nt, mask, r0, 0.22), b.inputs["Roughness"])
    cw0 = b.inputs["Coat Weight"].default_value
    nt.links.new(R._mix_f(nt, mask, cw0, coat[0]), b.inputs["Coat Weight"])
    b.inputs["Coat Roughness"].default_value = min(b.inputs["Coat Roughness"].default_value, coat[1] * 2.0)
    groove = R._math(nt, 'MULTIPLY', mask, -1.0)
    R._chain_normal(nt, b, groove, 0.25, distance=width_m * 0.6)


def _edge_metal(m, rgb=(0.47, 0.47, 0.5), rough=0.28, attr=EDGE_ATTR, lo=0.12, hi=0.55):
    """Magnetite cutting edge (chiton-tooth chemistry) from the blade's
    per-vertex edge attribute: dark grey metallic band, lower roughness."""
    nt = m.node_tree
    b = R._principled(m)
    at = nt.nodes.new("ShaderNodeAttribute")
    at.attribute_name = attr
    at.attribute_type = 'GEOMETRY'
    mask = R._mr(nt, at.outputs["Fac"], lo, hi, 0.0, 1.0, smooth=True)
    col = R._color_socket(nt, b)
    nt.links.new(R._mix_rgb(nt, mask, col, R.lin(rgb)), b.inputs["Base Color"])
    met = b.inputs["Metallic"].default_value
    nt.links.new(R._mix_f(nt, mask, met, 1.0), b.inputs["Metallic"])
    r0 = R._rough_socket(nt, b)
    nt.links.new(R._mix_f(nt, mask, r0, rough), b.inputs["Roughness"])
    return m


def _ferric(key):
    """Ironstag blade tissue: goethite-haematite composite (earthy
    dielectric, dark iron-red to rust-brown, growth banding along the
    blade, specular haematite glints) with magnetite cutting edges."""
    k = ("c4_ferric", key)
    if k in R._M:
        return R._M[k]
    m, nt, b, tc = R._new("Ferric_" + key)
    n = R._noise(nt, tc, 14.0, 6.0, 0.6)
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'BANDS'
    wv.inputs["Scale"].default_value = 9.0
    wv.inputs["Distortion"].default_value = 6.0
    wv.inputs["Detail"].default_value = 3.0
    nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
    f = R._math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.7)
    f.node.inputs[2].default_value = 0.0
    f = R._math(nt, 'ADD', f, R._math(nt, 'MULTIPLY', wv.outputs["Fac"], 0.14))   # faint banding, not wood grain
    col = R._ramp(nt, f, [(0.25, R.lin((0.16, 0.06, 0.045))), (0.5, R.lin((0.3, 0.1, 0.06))),
                          (0.75, R.lin((0.42, 0.19, 0.08)))])
    nt.links.new(col, b.inputs["Base Color"])
    rr = R._math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.2)
    rr.node.inputs[2].default_value = 0.42
    nt.links.new(rr, b.inputs["Roughness"])
    b.inputs["Metallic"].default_value = 0.0
    R._chain_normal(nt, b, wv.outputs["Fac"], 0.06, distance=0.002)
    R._flecks(m, 0.0025, 0.08, (0.55, 0.55, 0.58), rough=0.18, tilt=0.6, metal=1.0)
    _edge_metal(m)
    R._M[k] = m
    return m


def _scuffed(key, tint, edge_rgb, edge=0.8, streak=0.25):
    """Sand-scuffed dark opal vane: matte faces with fine wind-scour
    streaks along the chord, bright worn edges (thin opal edges abraded
    paler), a faint silica coat."""
    k = ("c4_scuffed", key)
    if k in R._M:
        return R._M[k]
    m = R.opal("Scuffed" + key, tint, rough=0.6, coat=(0.18, 0.3), edge=0.0, sparkle_m=0.0)
    nt = m.node_tree
    b = R._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (2.0, 60.0, 60.0)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    sn = nt.nodes.new("ShaderNodeTexNoise")
    sn.inputs["Scale"].default_value = 6.0
    sn.inputs["Detail"].default_value = 3.0
    nt.links.new(mp.outputs["Vector"], sn.inputs["Vector"])
    sc = R._mr(nt, sn.outputs["Fac"], 0.55, 0.7, 0.0, 1.0)
    col = R._color_socket(nt, b)
    nt.links.new(R._mix_rgb(nt, R._math(nt, 'MULTIPLY', sc, streak), col, R.lin(edge_rgb)), b.inputs["Base Color"])
    r0 = R._rough_socket(nt, b)
    nt.links.new(R._mix_f(nt, R._math(nt, 'MULTIPLY', sc, 0.5), r0, 0.78), b.inputs["Roughness"])
    R.thin_edges(m, edge_rgb, amount=edge, lo=0.5, hi=0.555)
    R._M[k] = m
    return m


def _tip_glow(m, tip, direction, length, rgb, strength=3.0):
    """Light-pipe tip: emission masked to the last `length` metres of a
    straight part ending at `tip` along `direction` (object space)."""
    nt = m.node_tree
    b = R._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sub = nt.nodes.new("ShaderNodeVectorMath")
    sub.operation = 'SUBTRACT'
    nt.links.new(tc.outputs["Object"], sub.inputs[0])
    sub.inputs[1].default_value = tuple(tip)
    dot = nt.nodes.new("ShaderNodeVectorMath")
    dot.operation = 'DOT_PRODUCT'
    nt.links.new(sub.outputs[0], dot.inputs[0])
    dot.inputs[1].default_value = tuple(-Vector(direction).normalized())
    g = R._mr(nt, dot.outputs["Value"], length, 0.0, 0.0, 1.0, smooth=True)
    g = R._math(nt, 'POWER', g, 1.6)
    em = R._mix_rgb(nt, g, (0.0, 0.0, 0.0), R.lin(rgb))
    nt.links.new(em, b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = strength
    return m


def _root_glow(sid, rgb, strength=3.0):
    """Glowing root tissue (spike sockets): dark, slightly wet flesh whose
    emission (glow colour from DESIGN) is masked brightest at the inner
    collar. Emission Strength stays unlinked (the bake's e_ref)."""
    k = ("c4_rootglow", sid)
    if k in R._M:
        return R._M[k]
    m, nt, b, tc = R._new("RootGlow_" + sid)
    n = R._noise(nt, tc, 40.0, 3.0)
    nt.links.new(R._ramp(nt, n.outputs["Fac"], [(0.3, R.lin((0.09, 0.035, 0.025))), (0.7, R.lin((0.16, 0.06, 0.035)))]),
                 b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.32
    em = R._ramp(nt, n.outputs["Fac"], [(0.25, tuple(c * 0.6 for c in R.lin(rgb))), (0.75, R.lin(rgb))])
    nt.links.new(em, b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = strength
    R.glaze(m, R.S1)
    R._M[k] = m
    return m


def _mud_cake(sid, z_lo, z_hi, mud=(0.3, 0.25, 0.18), dry=(0.4, 0.34, 0.25)):
    """Wet, mud-caked hide (MireOx cue): the species' wet skin keeps its
    gloss up top; legs and belly are caked in drying wetland mud --
    matte, paler where dry, cracked -- with splash spatter above the
    line. Edits Skin_<sid> so it bakes into BC / ORM / N."""
    m = bpy.data.materials.get("Skin_" + sid)
    if m is None:
        return
    nt = m.node_tree
    b = R._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    n = R._noise(nt, tc, 2.2, 5.0, 0.6)
    zz = R._math(nt, 'ADD', sep.outputs["Z"], R._math(nt, 'MULTIPLY', R._math(nt, 'SUBTRACT', n.outputs["Fac"], 0.5),
                                                       (z_hi - z_lo) * 0.9))
    line = R._mr(nt, zz, z_hi, z_lo, 0.0, 1.0, smooth=True)            # 1 low on the body
    sp = R._noise(nt, tc, 14.0, 3.0, 0.7)
    spat = R._mr(nt, sp.outputs["Fac"], 0.6, 0.68, 0.0, 1.0)              # splash flecks
    spat = R._math(nt, 'MULTIPLY', spat, R._mr(nt, sep.outputs["Z"], z_hi + 0.5, z_hi, 0.0, 1.0))
    mask = R._math(nt, 'MAXIMUM', line, spat)
    # dry/wet mud colour and cracks (Voronoi edges)
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.feature = 'DISTANCE_TO_EDGE'
    vo.inputs["Scale"].default_value = 11.0
    nt.links.new(tc.outputs["Object"], vo.inputs["Vector"])
    crack = R._mr(nt, vo.outputs["Distance"], 0.0, 0.035, 1.0, 0.0)
    dryf = R._mr(nt, n.outputs["Fac"], 0.42, 0.6, 0.0, 1.0)
    mcol = R._mix_rgb(nt, dryf, R.lin(mud), R.lin(dry))
    mcol = R._mix_rgb(nt, R._math(nt, 'MULTIPLY', crack, 0.65), mcol, R.lin(tuple(c * 0.45 for c in mud)))
    nt.links.new(R._mix_rgb(nt, mask, R._color_socket(nt, b), mcol), b.inputs["Base Color"])
    nt.links.new(R._mix_f(nt, mask, R._rough_socket(nt, b), R._mix_f(nt, dryf, 0.62, 0.9)), b.inputs["Roughness"])
    cw = b.inputs["Coat Weight"]
    cw_src = cw.links[0].from_socket if cw.is_linked else cw.default_value
    nt.links.new(R._mix_f(nt, mask, cw_src, R._math(nt, 'MULTIPLY', R._math(nt, 'SUBTRACT', 1.0, dryf), 0.25)),
                 cw)
    R._chain_normal(nt, b, R._math(nt, 'MULTIPLY', mask, R._math(nt, 'SUBTRACT', 1.0, crack)), 0.35, distance=0.004)


def _glide_membrane(sid, root=(0.0, 1.0)):
    """Pale Rafter patagium: thin translucent-looking grey-pearl sheet
    (darker than the body: you see the cave through it) carrying
    branching pale light-pipe veins that run from the flank out to the
    trailing edge (stretched ridge noise along Z), thin pale rim."""
    k = ("c4_glide", sid)
    if k in R._M:
        return R._M[k]
    m, nt, b, tc = R._new("Glide_" + sid)
    n = R._noise(nt, tc, 9.0, 3.0)
    base = R._ramp(nt, n.outputs["Fac"], [(0.3, R.lin((0.36, 0.37, 0.37))), (0.75, R.lin((0.5, 0.5, 0.49)))])
    # light-pipe veins fan out from the shoulder like wing fingers: bands
    # of the angle about the membrane's root, wobbled by noise
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs[0])
    ang = R._math(nt, 'ARCTAN2', R._math(nt, 'SUBTRACT', sep.outputs["Z"], root[1]),
                  R._math(nt, 'SUBTRACT', sep.outputs["X"], root[0]))
    wob = R._math(nt, 'MULTIPLY', R._math(nt, 'SUBTRACT', n.outputs["Fac"], 0.5), 0.09)
    wave = R._math(nt, 'COSINE', R._math(nt, 'MULTIPLY', R._math(nt, 'ADD', ang, wob), 30.0))
    vein = R._mr(nt, wave, 0.8, 0.97, 0.0, 1.0, smooth=True)
    col = R._mix_rgb(nt, R._math(nt, 'MULTIPLY', vein, 0.85), base, R.lin((0.93, 0.93, 0.9)))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(R._mix_f(nt, vein, 0.38, 0.25), b.inputs["Roughness"])
    R._chain_normal(nt, b, vein, 0.3, distance=0.0015)
    R.glaze(m, (0.45, 0.12))
    R.thin_edges(m, (0.86, 0.86, 0.83), amount=0.6)
    R._M[k] = m
    return m


def hook_mireox(B, info, p, f, mats, K):
    _mud_cake(info["sid"], 0.55 * p["H"] / 1.9, 0.95 * p["H"] / 1.9)


# ─── Animation ───────────────────────────────────────────────────────

def _gait(arm, info, p, K, name, cycle, run):
    """Stock walker gait with per-leg knobs: bend (thigh, shank, foot,
    push) multipliers, stride amp, splay lift; body knobs: stride, spine,
    bob, head, tail."""
    K._new_action(arm, name, cycle + 1)
    legs = info["legs"]
    ph = K._phases(legs, run)
    duty = 0.42 if run else 0.62
    A0 = (0.42 if run else 0.3) * info.get("stride", 1.0)
    Bk = 1.0 if run else 0.75
    sp = info.get("spine", 1.0)
    hd = info.get("head", 1.0)
    ta = info.get("tail", 1.0)
    bob = (0.035 if run else 0.015) * info.get("bob_h", p["H"] - p.get("leg_h", 0)) * info.get("bob", 1.0)
    for fr in range(1, cycle + 2):
        u = (fr - 1) / cycle
        for lg, phi in zip(legs, ph):
            q = (u + phi) % 1.0
            A = A0 * lg.get("amp", 1.0)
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
                lf = lg.get("lift", 0.5)
                fx = lg.get("flex", 1.0)
                K._k(arm, a, fr, rot=(swing * 0.9, 0, sd * lf * bend))
                K._k(arm, b, fr, rot=(0, 0, sd * 0.3 * bend * fx))
                K._k(arm, c, fr, rot=(0, 0, sd * 0.2 * bend * fx))
            else:
                sa, sb, sc, spp = lg.get("bend") or ((0.0, 0.25, -1.3, -0.35) if lg["front"] else
                                                      (0.0, -0.7, 1.1, 0.3))
                K._k(arm, a, fr, rot=(swing + sa * bend, 0, 0))
                K._k(arm, b, fr, rot=(sb * bend, 0, 0))
                K._k(arm, c, fr, rot=(sc * bend + spp * push, 0, 0))
        t = 2 * math.pi * u
        K._k(arm, "pelvis", fr, loc=(0, 0, -abs(math.cos(t)) * bob + bob * 0.5),
             rot=(0, math.sin(t) * (0.05 if run else 0.025) * sp, 0))
        K._k(arm, "spine_01", fr, rot=(math.sin(2 * t) * (0.04 if run else 0.015) * sp, 0, math.sin(t) * 0.03 * sp))
        K._k(arm, "spine_02", fr, rot=(-math.sin(2 * t) * (0.03 if run else 0.01) * sp, 0, -math.sin(t) * 0.02 * sp))
        K._k(arm, "neck", fr, rot=(math.sin(2 * t + 0.6) * (0.06 if run else 0.03) * hd, 0, 0))
        K._k(arm, "head", fr, rot=(-math.sin(2 * t + 0.6) * (0.05 if run else 0.025) * hd, 0, math.sin(t) * 0.03 * hd))
        for kk, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            K._k(arm, tb, fr, rot=(math.sin(2 * t - kk * 0.8) * 0.06 * ta, 0,
                                   math.sin(t - kk * 0.9) * (0.18 if run else 0.12) * ta))
        K._k(arm, "jaw", fr, rot=(-abs(math.sin(t)) * (0.08 if run else 0.02), 0, 0))


_DKEYS = [(1, 0.0), (4, 0.02), (7, 0.08), (10, 0.17), (13, 0.29), (16, 0.43), (19, 0.6), (22, 0.76),
          (25, 0.9), (28, 1.0), (33, 0.985), (41, 1.0)]


def _death(arm, info, p, K):
    """Collapse: the front buckles (nose dips), the body drops and rolls
    `roll` rad onto its right flank, legs swing toward the up side so
    none sink, neck and head slump. Holds from frame 28 to 41."""
    K._new_action(arm, "A_Death", 41)
    bz, ry, rz = info["body_z"], info["ry"], info["rz"]
    roll = info.get("roll", 1.3)
    rest = math.hypot(ry * math.sin(roll), rz * math.cos(roll))
    drop = max(0.0, bz - rest)
    lift_dn = max(0.0, math.pi / 2 - roll) + info.get("leg_lift", 0.12)
    lift_up = max(0.0, math.pi / 2 - roll) - info.get("leg_droop", 0.12)
    pel = {}
    for fr, s in _DKEYS:
        pitch = -info.get("pitch", 0.14) * math.sin(math.pi * min(1.0, s * 1.25))
        pel[fr] = ((pitch, roll * s, 0), -drop * s)
        K._k(arm, "pelvis", fr, rot=pel[fr][0], loc=(0, 0, pel[fr][1]))
        K._k(arm, "spine_01", fr, rot=(0, 0.06 * s, -0.03 * s))
        K._k(arm, "spine_02", fr, rot=(-0.04 * s, 0.04 * s, 0))
        K._k(arm, "neck", fr, rot=(-info.get("neck_drop", 0.35) * s, info.get("neck_twist", 0.0) * s,
                                   -info.get("neck_side", 0.3) * s))
        K._k(arm, "head", fr, rot=(-info.get("head_drop", 0.3) * s, info.get("head_twist", 0.0) * s, -0.2 * s))
        K._k(arm, "jaw", fr, rot=(-0.25 * s, 0, 0))
        for lg in info["legs"]:
            a, b, c = lg["names"]
            sd = 1.0 if lg["side"] >= 0 else -1.0
            if info.get("flip_death"):     # on its back, legs curled in over the belly
                K._k(arm, a, fr, rot=(0, 0, -sd * 0.3 * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.95 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.75 * s))
            elif lg["splay"] and roll < 0.6:
                sl = info.get("splay_lift", 0.6)
                K._k(arm, a, fr, rot=(0, 0, sd * sl * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.35 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.25 * s))
            elif lg["splay"]:
                fold = info.get("splay_fold", 0.45) if sd > 0 else lift_dn + 0.55
                K._k(arm, a, fr, rot=(0, 0, fold * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.5 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.3 * s))
            else:
                k = 1.0 if lg["front"] else -1.0
                buck = math.sin(math.pi * min(1.0, s * 1.6)) * 0.35 if lg["front"] else 0.0
                dk = lg.get("dfold", (0.22, -0.45, -0.3))
                lift = lift_up if sd > 0 else lift_dn
                K._k(arm, a, fr, rot=(dk[0] * k * s - buck, 0, lift * s))
                K._k(arm, b, fr, rot=(dk[1] * k * s + buck * 1.6, 0, 0))
                K._k(arm, c, fr, rot=(dk[2] * k * s, 0, 0))
        for kk, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            K._k(arm, tb, fr, rot=(-0.12 * s * info.get("tail_droop", 1.0), 0, -0.12 * s))
    return pel


def _ground_pass(arm, info, K, pel):
    """Evaluate each death key and raise the pelvis by however far the
    lowest foot / joint / head / tail tip / torso point has gone below
    the ground, so the rolled carcass rests ON the ground."""
    pb = arm.pose.bones
    probes = [(lg["names"][2], lg["r"] * 1.05) for lg in info["legs"]]
    probes += [(lg["names"][k], lg["r"] * f) for lg in info["legs"] for k, f in ((0, 1.3), (1, 1.15))]
    probes += [(n, r) for n, r in info.get("probes", ())]
    probes += [(n, r) for n, r in (("head", info.get("rh", 0.1) * 0.55), ("tail_03", 0.02)) if n in pb]
    probes = [(n, r) for n, r in probes if n in pb]
    ry, rz = info["ry"], info["rz"]
    ring = []
    for n in ("pelvis", "spine_01", "spine_02"):
        if n not in pb:
            continue
        bl = pb[n].bone
        inv = bl.matrix_local.inverted()
        for pos in (bl.head_local, bl.tail_local):
            for k in range(12):
                a = 2.0 * math.pi * k / 12
                ring.append((n, inv @ Vector((pos.x, ry * 0.88 * math.sin(a), pos.z + rz * 0.88 * math.cos(a))), 0.0))
    for lg in info["legs"]:
        n = lg["names"][0]
        if n in pb:
            bl = pb[n].bone
            inv = bl.matrix_local.inverted()
            for t in (0.0, 0.5):
                ring.append((n, inv @ bl.head_local.lerp(bl.tail_local, t), lg.get("r0", lg["r"]) * 1.1))
    for n, pt, r in info.get("ring_extra", ()):
        if n in pb:
            ring.append((n, pb[n].bone.matrix_local.inverted() @ Vector(pt), r))
    scn = bpy.context.scene
    keep = scn.frame_current
    lift_prev = 0.0
    for fr in sorted(pel):
        scn.frame_set(fr)
        bpy.context.view_layer.update()
        mw = arm.matrix_world
        low = min((mw @ pb[n].tail).z - r for n, r in probes)
        if ring:
            low = min(low, min((mw @ pb[n].matrix @ q).z - r for n, q, r in ring))
        lift = max(0.0, -low)
        if fr >= 28:
            lift = max(lift, lift_prev)
        if lift > 1e-4:
            rot, z = pel[fr]
            K._k(arm, "pelvis", fr, rot=rot, loc=(0, 0, z + lift))
        lift_prev = lift
    scn.frame_set(keep)


def _skin_of(arm):
    """The skinned body mesh (the object whose Armature modifier drives
    from `arm`); core attaches it before animate() in both the export
    and the preview path."""
    for o in bpy.data.objects:
        if o.type == 'MESH' and any(m.type == 'ARMATURE' and m.object == arm for m in o.modifiers):
            return o
    return None


def _leg_verts(obj, info, bones=None):
    """Indices of the vertices whose strongest real bone is a leg bone
    (or one of `bones`)."""
    import numpy as np
    legs = set(bones) if bones else {n for lg in info["legs"] for n in lg["names"]}
    names = [g.name for g in obj.vertex_groups]
    keep = []
    for v in obj.data.vertices:
        best, bw = None, 0.0
        for g in v.groups:
            n = names[g.group]
            if n != SOFT and g.weight > bw:
                best, bw = n, g.weight
        if best in legs:
            keep.append(v.index)
    return np.array(keep, dtype=np.int64)


def _zmin(obj, idx=None):
    import numpy as np
    dg = bpy.context.evaluated_depsgraph_get()
    eo = obj.evaluated_get(dg)
    me = eo.to_mesh()
    co = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", co)
    eo.to_mesh_clear()
    co = co.reshape(-1, 3)
    if idx is not None and len(idx):
        co = co[idx]
    m = np.array(obj.matrix_world)
    return float((co @ m[2, :3] + m[2, 3]).min())


def _floor_pass(arm, K, act, frames, obj, idx, mode, hold_from=None):
    """Re-key the pelvis height per key frame from the EVALUATED skin:
    'contact' puts the lowest vertex exactly on z = 0 (walk: a stance
    foot always carries the body; death from `hold_from` on: the carcass
    rests on the ground), 'raise' only lifts out of the ground (run has
    flight phases; idle; the start of the death fall)."""
    a = bpy.data.actions.get(act)
    if a is None or obj is None:
        return
    arm.animation_data.action = a
    pb = arm.pose.bones["pelvis"]
    scn = bpy.context.scene
    keep = scn.frame_current
    for fr in frames:
        for b in arm.pose.bones:   # unkeyed channels read as bind pose, as in UE
            b.rotation_euler = (0, 0, 0)
            b.location = (0, 0, 0)
        scn.frame_set(fr)
        z = _zmin(obj, idx)
        contact = mode == "contact" or (hold_from is not None and fr >= hold_from)
        lift = -z if contact else max(0.0, -z)
        if _DEBUG and act == "A_Death" and fr in (28, 41):
            print(f"[c4 floor] {act}@{fr}: lift {lift:+.3f}")
        if abs(lift) > 2e-4:
            loc = Vector(pb.location)
            loc.z += lift
            rot = tuple(pb.rotation_euler) if act != "A_Idle" else None
            K._k(arm, "pelvis", fr, rot=rot, loc=tuple(loc))
    scn.frame_set(keep)


def _tune_death(arm, info, p, K, obj):
    """Pick the neck slump / twist and the down-side leg lift that let
    the rolled carcass rest its FLANK on the ground (not propped up on
    the head, antlers or a leg): a small grid over the death knobs,
    scored on the final pose by how far the torso hangs above the
    lowest point of the evaluated skin."""
    torso = _leg_verts(obj, info, ("pelvis", "spine_01", "spine_02"))
    if not len(torso):
        return
    scn = bpy.context.scene
    base = {k: info.get(k) for k in ("neck_side", "neck_twist", "leg_lift", "head_twist")}
    ns0 = info.get("neck_side", 0.3)
    best = None
    for ns in (ns0, ns0 - 0.4, ns0 + 0.4, -0.5, 0.8):
        for tw in (0.0, -0.6, 0.6):
            for ll in (0.12, 0.45):
                info.update(neck_side=ns, neck_twist=tw, head_twist=tw * 0.5, leg_lift=ll)
                old = bpy.data.actions.get("A_Death")
                if old is not None:
                    bpy.data.actions.remove(old)
                _death(arm, info, p, K)
                for b in arm.pose.bones:
                    b.rotation_euler = (0, 0, 0)
                    b.location = (0, 0, 0)
                scn.frame_set(41)
                gap = _zmin(obj, torso) - _zmin(obj)
                score = gap + 0.02 * (abs(ns - ns0) + abs(tw) + (ll - 0.12))   # prefer the authored knobs on ties
                if best is None or score < best[0]:
                    best = (score, ns, tw, ll, gap)
    old = bpy.data.actions.get("A_Death")
    if old is not None:
        bpy.data.actions.remove(old)
    for k, v in base.items():
        if v is None:
            info.pop(k, None)
        else:
            info[k] = v
    _, ns, tw, ll, gap = best
    info.update(neck_side=ns, neck_twist=tw, head_twist=tw * 0.5, leg_lift=ll)
    if _DEBUG:
        print(f"[c4 death] {info.get('sid')}: neck_side {ns:+.2f} twist {tw:+.2f} leg_lift {ll:.2f} "
              f"torso gap {gap:.3f}")


def _animate(arm, info, p, K):
    g = p.get("gait", 1.0)
    K.anim_idle_walker(arm, info, p)
    extra = info.get("extra_anim")
    if extra:
        extra(arm, info, p, K, "A_Idle", 97)
    cycles = {}
    for name, cyc, run in (("A_Walk", max(16, int(round(36 / g))), False),
                           ("A_Run", max(10, int(round(20 / g))), True)):
        _gait(arm, info, p, K, name, cyc, run)
        cycles[name] = cyc
        if extra:
            extra(arm, info, p, K, name, cyc + 1)
    obj = _skin_of(arm)
    if obj is not None and not info.get("no_death_search"):
        _tune_death(arm, info, p, K, obj)
    pel = _death(arm, info, p, K)
    if extra:
        extra(arm, info, p, K, "A_Death", 41)
    if obj is None:
        _ground_pass(arm, info, K, pel)
    else:
        legs = _leg_verts(obj, info)
        _floor_pass(arm, K, "A_Idle", range(1, 98, 2), obj, legs, "raise")
        _floor_pass(arm, K, "A_Walk", range(1, cycles["A_Walk"] + 2), obj, legs, "contact")
        _floor_pass(arm, K, "A_Run", range(1, cycles["A_Run"] + 2), obj, legs, "raise")
        _floor_pass(arm, K, "A_Death", [fr for fr, _ in _DKEYS], obj, None, "raise", hold_from=28)
        if _DEBUG:
            bpy.context.scene.frame_set(41)
            print(f"[c4 floor] torso clearance at rest {_zmin(obj, _leg_verts(obj, info, ('pelvis', 'spine_01', 'spine_02'))):.3f}")
    for b in arm.pose.bones:
        b.rotation_euler = (0, 0, 0)
        b.location = (0, 0, 0)


def _info(B, body_z, rz, ry, legs, hb, hn, rh, **kw):
    d = dict(sid=_CUR[0], body_z=body_z, rz=rz, ry=ry, legs=legs, hb=hb, hn=hn, rh=rh, xr=-1.0, xf=1.0, animate=_animate)
    d.update(kw)
    return d


# ═════════════════════════════════════════════════════════════════════
#  Ridge Courser (+ Stormline)
# ═════════════════════════════════════════════════════════════════════

def plan_courser(sid, p, f, mats, K):
    f = _efeats(sid, f, K)
    storm = "long_vane_tail" in f
    sx = p["L"] / 2.6
    sz = p["H"] / 1.8

    def V(x, y, z):
        return Vector((x * sx, y, z * sz))

    B = K.Body(max(p["L"], p["H"]) / 125.0)
    _trunk(B, [
        (V(-0.55, 0, 1.33), (0.30 * sx, 0.19, 0.23)),       # haunch
        (V(-0.20, 0, 1.36), (0.28 * sx, 0.155, 0.17)),      # loin (tucked waist)
        (V(0.12, 0, 1.31), (0.30 * sx, 0.19, 0.24)),        # ribs
        (V(0.45, 0, 1.25), (0.30 * sx, 0.21, 0.31)),        # chest
        (V(0.42, 0, 1.06), (0.25 * sx, 0.13, 0.15)),        # keel
        (V(0.58, 0, 1.40), (0.18 * sx, 0.16, 0.18)),        # withers
    ])
    for sd in (1, -1):        # scapulae, hip points, ribcage flare
        B.ellipsoid(V(0.48, sd * 0.13, 1.36), (0.17 * sx, 0.07, 0.16))
        B.ellipsoid(V(-0.5, sd * 0.13, 1.46), (0.1 * sx, 0.07, 0.07))
        B.ellipsoid(V(0.15, sd * 0.06, 1.25), (0.22 * sx, 0.15, 0.17))
    _spine(B, [V(-0.62, 0, 1.36), V(-0.05, 0, 1.37), V(0.32, 0, 1.36), V(0.66, 0, 1.40)], 0.25)
    if storm:     # predatory sprint posture: neck long and low, head forward
        npts = [V(0.62, 0, 1.40), V(0.9, 0, 1.47), V(1.13, 0, 1.52)]
    else:
        npts = [V(0.62, 0, 1.40), V(0.85, 0, 1.52), V(1.04, 0, 1.62)]
    _neck(B, npts, [0.17, 0.115, 0.088])
    B.tube(npts[0] + Vector((0.02, 0, -0.1)), npts[1] + Vector((0, 0, -0.05)), 0.12, 0.07)   # ventral neck
    hb = npts[-1]
    tilt = -0.12 if storm else 0.0
    B.ellipsoid(hb + Vector((0.08, 0, 0.01)), (0.15, 0.1, 0.105))
    B.ellipsoid(hb + Vector((0.23, 0, -0.03 + tilt * 0.2)), (0.13, 0.095, 0.1))
    hn = hb + Vector((0.38, 0, -0.06 + tilt * 0.3))
    B.bone("head", hb, hn, "neck", 0.11, 0.07)
    face = R.opal(sid + "_Face", (0.87, 0.85, 0.79), rough=0.28, coat=R.S2_HI, edge=0.45)
    bvh = _probe(B)
    _face(B, K, hb, dict(plate=((0.3, 0, -0.03 + tilt * 0.25), (1, 0, -0.28 + tilt), 0.13, 0.1, 0.014),
                         nostrils=((0.2, 0, 0.055), 0.05, 0.08),
                         mouth=((0.27, 0, -0.118 + tilt * 0.25), 0.06)), face, mats["slit"], conform=bvh)
    nail = R.opal(sid + "_Nail", (0.2, 0.18, 0.16), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    # spring forelegs: long, slender, J-curved blade feet
    legs += _pair(B, 0, [V(0.50, 0.12, 1.12), V(0.6, 0.14, 0.68), V(0.44, 0.14, 0.2), V(0.6, 0.14, 0.0)],
                  (0.082, 0.045, 0.03, 0.022), "spine_02", True, bend=(0.1, -0.85, 1.05, 0.3),
                  muscle=(V(0.53, 0.12, 0.98), (0.095, 0.075, 0.17)))
    # stabiliser outriggers: slim, splayed, light ground contact
    if storm:   # stiff: nearly straight, longer reach, barely flex
        oj = [V(0.10, 0.16, 1.14), V(0.07, 0.52, 0.80), V(0.03, 0.74, 0.3), V(0.03, 0.78, 0.0)]
        legs += _pair(B, 2, oj, (0.044, 0.03, 0.021, 0.016), "spine_01", False, splay=True, amp=0.25, lift=0.12)
    else:
        oj = [V(0.10, 0.16, 1.14), V(0.06, 0.46, 0.92), V(0.02, 0.62, 0.34), V(0.04, 0.66, 0.0)]
        legs += _pair(B, 2, oj, (0.042, 0.028, 0.02, 0.016), "spine_01", False, splay=True, amp=0.5, lift=0.45)
    for lg in legs[2:]:
        lg["flex"] = 0.2 if storm else 1.0
    # drive hindlegs: heavy thigh, padded clawed feet
    legs += _pair(B, 4, [V(-0.56, 0.14, 1.2), V(-0.33, 0.16, 0.8), V(-0.68, 0.16, 0.3), V(-0.57, 0.16, 0.0)],
                  (0.11, 0.062, 0.042, 0.035), "pelvis", False,
                  muscle=(V(-0.46, 0.14, 1.05), (0.2 * sx, 0.125, 0.24)))
    for lg in legs[0:2]:
        _foot(B, K, lg, "blade", nail)
    for lg in legs[2:4]:
        _foot(B, K, lg, "spike", nail, scale=0.9)
    for lg in legs[4:6]:
        _foot(B, K, lg, "claws", nail)
    # stiff counterbalance tail + vertical vane
    tl = 1.35 if storm else 1.0
    t0 = V(-0.80, 0, 1.40)
    tp = [t0, t0 + Vector((-0.35 * tl * sx, 0, 0.03)), t0 + Vector((-0.72 * tl * sx, 0, 0.01)),
          t0 + Vector((-1.15 * tl * sx, 0, -0.04))]
    _tail(B, tp, [0.08, 0.05, 0.03, 0.012])
    vh = 1.25 if storm else 1.0
    x0, x1 = tp[1].x + 0.05, tp[3].x - 0.06
    span = x0 - x1
    out = []
    for k in range(13):          # upper edge, tip -> root
        u = k / 12
        x = x1 + span * u
        out.append((x, 0.17 * vh * math.sin(math.pi * (1 - u) ** 0.8) ** 0.9 + 0.012))
    for k in range(13):          # lower edge, root -> tip
        u = 1 - k / 12
        x = x1 + span * u
        out.append((x, -0.10 * vh * math.sin(math.pi * (1 - u) ** 0.75) ** 0.9 - 0.012))

    def zl(x):   # tail centre-line height at x
        for a_, b_ in zip(tp, tp[1:]):
            if b_.x <= x <= a_.x:
                return a_.z + (b_.z - a_.z) * (a_.x - x) / max(a_.x - b_.x, 1e-6)
        return tp[-1].z
    outline = [(x, z + zl(x)) for x, z in out]

    def vt(x, z):
        return max(0.003, 0.016 * (1.0 - min(1.0, abs(z - zl(x)) / (0.17 * vh))) ** 1.5)
    vane = P.profile_slab("vane", outline, vt, cuts=3)
    P.shade_smooth_auto(vane, 50)
    P.assign(vane, mats["skin"])
    wfn = _blend_x([(tp[2].x)], ["tail_03", "tail_02"])
    _soft_fn(B, vane, wfn)
    if storm:   # bright pale vane edges (pale opal rim, S2)
        edge = R.opal(sid + "_VaneEdge", (0.9, 0.89, 0.85), rough=0.3, coat=R.S2, edge=0.3, sparkle_m=0.0)
        rim = [Vector((x, 0, z)) for x, z in outline]
        strip = P.tube_path("vane_edge", rim + [rim[0]], 0.006, 6)
        P.assign(strip, edge)
        _soft_fn(B, strip, wfn)
    info = _info(B, 1.32 * sz, 0.27, 0.2, legs, hb, hn, 0.11, stride=1.1, tail=0.25, spine=0.8,
                 roll=1.32, neck_drop=0.45, probes=[("tail_02", 0.04)])
    return B, info


def hook_courser(B, info, p, f, mats, K):
    _skin_seams(info["sid"], cell_m=0.17 * p["L"] / 2.6, width_m=0.003, stretch=3.0)


# ═════════════════════════════════════════════════════════════════════
#  Vane Rippers (+ Galepack)
# ═════════════════════════════════════════════════════════════════════

def plan_rippers(sid, p, f, mats, K):
    f = _efeats(sid, f, K)
    gale = "big_vanes" in f
    sx = p["L"] / 1.3
    sz = p["H"] / 1.0

    def V(x, y, z):
        return Vector((x * sx, y, z * sz))

    B = K.Body(max(p["L"], p["H"]) / 130.0)
    _trunk(B, [
        (V(-0.30, 0, 0.70), (0.17 * sx, 0.072, 0.125)),
        (V(-0.05, 0, 0.70), (0.20 * sx, 0.066, 0.13)),
        (V(0.19, 0, 0.67), (0.18 * sx, 0.08, 0.17)),
        (V(0.22, 0, 0.56), (0.12 * sx, 0.055, 0.08)),       # knife keel
    ])
    _spine(B, [V(-0.34, 0, 0.71), V(-0.02, 0, 0.71), V(0.16, 0, 0.71), V(0.32, 0, 0.73)], 0.13)
    npts = [V(0.30, 0, 0.74), V(0.42, 0, 0.77), V(0.53, 0, 0.78)]
    _neck(B, npts, [0.075, 0.058, 0.05])
    hb = npts[-1]
    B.ellipsoid(hb + Vector((0.06, 0, 0.0)), (0.11, 0.048, 0.062))
    B.ellipsoid(hb + Vector((0.16, 0, -0.012)), (0.075, 0.042, 0.058))
    hn = hb + Vector((0.24, 0, -0.025))
    B.bone("head", hb, hn, "neck", 0.06, 0.04)
    face = R.ceramic_plate(sid + "_Face", (0.8, 0.78, 0.74), coat=(0.15, 0.3))
    _face(B, K, hb, dict(plate=((0.226, 0, -0.012), (1, 0, -0.08), 0.064, 0.04, 0.012),
                         nostrils=((0.17, 0, 0.012), 0.03, 0.04),
                         mouth=((0.19, 0, -0.055), 0.03)), face, mats["slit"])
    bvh = _probe(B)
    nail = R.opal(sid + "_Nail", (0.12, 0.11, 0.11), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.20, 0.055, 0.6), V(0.15, 0.065, 0.36), V(0.205, 0.065, 0.1), V(0.27, 0.065, 0.0)],
                  (0.042, 0.026, 0.019, 0.015), "spine_02", True,
                  muscle=(V(0.19, 0.055, 0.52), (0.05, 0.035, 0.09)))
    legs += _pair(B, 2, [V(-0.32, 0.055, 0.63), V(-0.17, 0.07, 0.4), V(-0.37, 0.07, 0.14), V(-0.3, 0.07, 0.0)],
                  (0.055, 0.032, 0.022, 0.018), "pelvis", False,
                  muscle=(V(-0.27, 0.055, 0.56), (0.1 * sx, 0.05, 0.12)))
    for lg in legs:
        _foot(B, K, lg, "claws", nail)
    tp = [V(-0.42, 0, 0.72), V(-0.58, 0, 0.7), V(-0.73, 0, 0.67), V(-0.9, 0, 0.62)]
    _tail(B, tp, [0.045, 0.028, 0.017, 0.006])
    # dorsal steering vanes: knife-thin, swept back
    edge = (0.9, 0.89, 0.85) if gale else (0.7, 0.68, 0.63)
    vmat = _scuffed(sid + "_Vane", (0.13, 0.13, 0.14), edge, edge=1.0 if gale else 0.8)
    # the free rim of every vane is sand-polished: a bright worn bead
    # (S2) that reads at range; Galepack's is paler and wider
    emat = R.opal(sid + "_VaneEdge", edge, rough=0.3, coat=R.S2, edge=0.3, sparkle_m=0.0)
    vk = 1.55 if gale else 1.0
    for i, (x, h, c) in enumerate(((0.12, 0.3, 0.17), (-0.09, 0.24, 0.15), (-0.27, 0.15, 0.12))):
        x *= sx
        loc, nrm = _down(bvh, x, 0.0)
        if loc is None:
            continue
        h *= vk
        c *= vk ** 0.6
        sweep = 0.75 * h
        outline = [(c * 0.5, -0.02), (c * 0.38, 0.3 * h), (c * 0.05 - sweep * 0.55, 0.82 * h),
                   (-sweep, h), (-sweep * 0.82 - c * 0.08, 0.86 * h), (-c * 0.35 - sweep * 0.3, 0.35 * h),
                   (-c * 0.5, -0.02)]

        def th(xx, zz, h=h):
            return max(0.0012, 0.007 * (1.0 - min(1.0, zz / h)) ** 1.2 + 0.0012)
        vane = P.profile_slab("vane", outline, th, cuts=3)   # XZ outline, Y thickness
        off = loc - Vector((0, 0, 0.012))
        vane.data.transform(Matrix.Translation(off))
        P.shade_smooth_auto(vane, 50)
        P.assign(vane, vmat)
        bn = _sbone(x, -0.02 * sx, 0.16 * sx)
        B.part(vane, bn)
        pts, rad = [], []
        for a_, b_ in zip(outline[:-1], outline[1:]):
            for k in range(4):
                u = k / 4
                px, pz = a_[0] + (b_[0] - a_[0]) * u, a_[1] + (b_[1] - a_[1]) * u
                pts.append(off + Vector((px, 0.0, max(pz, 0.004))))
                rad.append(0.5 * th(px, max(pz, 0.0)) + (0.0022 if gale else 0.0012))
        pts.append(off + Vector((outline[-1][0], 0.0, 0.004)))
        rad.append(rad[-1])
        rim = P.tube_path("vane_edge", pts, rad[0], 6, rad)
        P.shade_smooth_auto(rim, 60)
        P.assign(rim, emat)
        B.part(rim, bn)
    info = _info(B, 0.69 * sz, 0.15, 0.08, legs, hb, hn, 0.06, stride=1.1, spine=1.0, head=0.6, roll=1.35,
                 neck_drop=0.3)
    return B, info


# ═════════════════════════════════════════════════════════════════════
#  Ironstag Stalker
# ═════════════════════════════════════════════════════════════════════

def plan_ironstag(sid, p, f, mats, K):
    sx = p["L"] / 3.2
    sz = p["H"] / 2.3

    def V(x, y, z):
        return Vector((x * sx, y, z * sz))

    B = K.Body(max(p["L"], p["H"]) / 120.0)
    _trunk(B, [
        (V(-0.68, 0, 1.56), (0.33 * sx, 0.24, 0.27)),
        (V(-0.22, 0, 1.55), (0.36 * sx, 0.23, 0.25)),
        (V(0.36, 0, 1.52), (0.36 * sx, 0.27, 0.35)),
        (V(0.42, 0, 1.28), (0.25 * sx, 0.16, 0.17)),
        (V(0.52, 0, 1.75), (0.24 * sx, 0.18, 0.17)),
    ])
    _spine(B, [V(-0.76, 0, 1.6), V(-0.1, 0, 1.6), V(0.3, 0, 1.63), V(0.68, 0, 1.72)], 0.3)
    npts = [V(0.62, 0, 1.72), V(0.84, 0, 1.98), V(0.98, 0, 2.17)]
    _neck(B, npts, [0.2, 0.14, 0.105])
    hb = npts[-1]
    B.ellipsoid(hb + Vector((0.1, 0, 0.0)), (0.18, 0.11, 0.12))
    B.ellipsoid(hb + Vector((0.3, 0, -0.07)), (0.17, 0.085, 0.09))
    hn = hb + Vector((0.48, 0, -0.13))
    B.bone("head", hb, hn, "neck", 0.12, 0.08)
    face = R.ceramic_plate(sid + "_Face", (0.24, 0.12, 0.09), coat=(0.15, 0.3))
    _face(B, K, hb, dict(plate=((0.452, 0, -0.112), (1, 0, -0.55), 0.085, 0.065, 0.016),
                         nostrils=((0.36, 0, -0.03), 0.06, 0.07),
                         mouth=((0.38, 0, -0.16), 0.055)), face, mats["slit"])
    bvh = _probe(B)
    blade = _ferric(sid)
    # ferric blade antlers: per side a swept main beam (flat faces outward,
    # cutting edges fore and aft) carrying a forward brow blade and three
    # rising blade tines -- "antler-like ferric blade growths", knife
    # sections not round tines. A broad paddle with stub tines read as a
    # pair of rabbit ears; the tines must out-reach the beam's width.
    for sd in (1, -1):
        b0 = hb + Vector((0.0, sd * 0.07, 0.1))
        main = [b0, b0 + Vector((-0.1, sd * 0.2, 0.28)), b0 + Vector((-0.28, sd * 0.42, 0.55)),
                b0 + Vector((-0.44, sd * 0.58, 0.78)), b0 + Vector((-0.5, sd * 0.66, 0.96))]
        wd = [Vector((1, -sd * 0.1, 0.25)), Vector((1, -sd * 0.25, 0.3)), Vector((1, -sd * 0.3, 0.2)),
              Vector((1, -sd * 0.3, 0.05)), Vector((1, -sd * 0.2, -0.1))]
        B.part(_ribbon_blade("antler", main, [0.05, 0.085, 0.1, 0.085, 0.04], wd,
                             [0.034, 0.028, 0.022, 0.016, 0.01], blade), "head")
        for k, (t, ln, up, fw) in enumerate(((0.1, 0.26, 0.12, 1.0), (0.36, 0.32, 0.55, 0.9),
                                             (0.6, 0.36, 0.8, 0.65), (0.84, 0.28, 0.95, 0.35))):
            seg = min(int(t * 4), 3)
            u = t * 4 - seg
            a_ = main[seg].lerp(main[seg + 1], u)
            d = Vector((fw, sd * 0.1, up)).normalized()
            tine = [a_ - d * 0.02, a_ + d * ln * 0.5 + Vector((0.0, 0, 0.015)), a_ + d * ln]
            tw = [d.cross(Vector((0, 1, 0))).normalized()] * 3
            B.part(_ribbon_blade("tine", tine, [0.062, 0.045, 0.016], tw, [0.017, 0.012, 0.007], blade), "head")
    # rigid spark-catching chest plate (magnetite, rust rims)
    plate_m = R.magnetite(sid + "_Chest", (0.4, 0.4, 0.42), rough=0.38)
    R.rust_edges(plate_m, amount=0.7)
    loc, nrm = _toward(bvh, V(1.4, 0, 1.45), V(0.3, 0, 1.45))
    if loc is not None:
        cp = _dish("chest_plate", 0.2, 0.26, 0.05, 0.018, plate_m)
        _place(cp, _frame((nrm + Vector((0.25, 0, -0.1))).normalized(), (0, 0, 1), loc - nrm * 0.035))
        B.part(cp, "spine_02")
    nail = R.opal(sid + "_Nail", (0.08, 0.06, 0.055), rough=0.4, coat=R.S1, edge=0.15, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.45, 0.17, 1.32), V(0.37, 0.19, 0.82), V(0.46, 0.19, 0.18), V(0.53, 0.19, 0.0)],
                  (0.11, 0.06, 0.042, 0.034), "spine_02", True,
                  muscle=(V(0.43, 0.17, 1.15), (0.12, 0.1, 0.2)))
    legs += _pair(B, 2, [V(-0.72, 0.18, 1.45), V(-0.46, 0.2, 0.95), V(-0.85, 0.2, 0.36), V(-0.75, 0.2, 0.0)],
                  (0.14, 0.075, 0.05, 0.04), "pelvis", False,
                  muscle=(V(-0.62, 0.17, 1.28), (0.2 * sx, 0.14, 0.27)))
    for lg in legs:
        _foot(B, K, lg, "claws", nail)
    tp = [V(-1.0, 0, 1.62), V(-1.25, 0, 1.5), V(-1.45, 0, 1.3), V(-1.58, 0, 1.08)]
    _tail(B, tp, [0.09, 0.06, 0.04, 0.015])
    info = _info(B, 1.55 * sz, 0.32, 0.25, legs, hb, hn, 0.12, stride=1.0, head=0.7, roll=1.3, neck_drop=0.55,
                 neck_side=0.45)
    return B, info


# ═════════════════════════════════════════════════════════════════════
#  Legacy ANM_ walkers
# ═════════════════════════════════════════════════════════════════════

def _scaler(p, L0, H0):
    sx, sz = p["L"] / L0, p["H"] / H0

    def V(x, y, z):
        return Vector((x * sx, y, z * sz))
    return V, sx, sz


def _head(B, hb, masses, hn, r0, r1):
    for off, semi in masses:
        B.ellipsoid(hb + Vector(off), semi)
    B.bone("head", hb, hn, "neck", r0, r1)


def _slab_plate(outline, thick_fn, mat, m):
    o = P.profile_slab("plate", outline, thick_fn, cuts=2)
    _place(o, m)
    P.shade_smooth_auto(o, 50)
    P.assign(o, mat)
    return o


def _radial_hits(bvh, c, angs, axis_x=True):
    """Skin points around a body cross-section centred at c: angles in
    degrees from straight up, positive toward +Y."""
    out = []
    for a in angs:
        r = math.radians(a)
        d = Vector((0.0, math.sin(r), math.cos(r)))
        loc, nrm = _toward(bvh, Vector(c) + d * 3.0, c)
        if loc is not None:
            out.append((a, loc, nrm))
    return out


def plan_ridgeback(sid, p, f, mats, K):
    """Hexapod herd grazer: deep barrel on six columnar legs, neck carried
    low to graze, blunt scraper face; a dorsal ridge of FROSTED OPAL
    plates in two staggered rows (the cue), tallest over the mid-back."""
    V, sx, sz = _scaler(p, 2.2, 1.5)
    B = K.Body(max(p["L"], p["H"]) / 115.0)
    _trunk(B, [
        (V(-0.6, 0, 1.0), (0.32 * sx, 0.3, 0.27)),
        (V(-0.1, 0, 0.98), (0.45 * sx, 0.34, 0.31)),
        (V(0.45, 0, 1.0), (0.32 * sx, 0.31, 0.3)),
        (V(-0.05, 0, 0.82), (0.38 * sx, 0.27, 0.18)),
        (V(0.4, 0, 1.15), (0.25 * sx, 0.22, 0.15)),
    ])
    _spine(B, [V(-0.7, 0, 1.05), V(-0.15, 0, 1.07), V(0.25, 0, 1.1), V(0.62, 0, 1.12)], 0.3)
    npts = [V(0.6, 0, 1.08), V(0.84, 0, 1.0), V(1.04, 0, 0.88)]
    _neck(B, npts, [0.22, 0.165, 0.13])
    hb = npts[-1]
    hn = hb + Vector((0.33, 0, -0.06))
    _head(B, hb, [((0.1, 0, 0.0), (0.17, 0.14, 0.13)), ((0.24, 0, -0.05), (0.1, 0.13, 0.11))], hn, 0.14, 0.1)
    face = R.ceramic_plate(sid + "_Face", (0.62, 0.56, 0.46), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.31, 0, -0.03), (1, 0, -0.3), 0.105, 0.115, 0.02),
                         nostrils=((0.22, 0, 0.05), 0.06, 0.12), mouth=None), face, mats["slit"])
    B.part(K._blob(hb + Vector((0.3, 0, -0.145)), (0.045, 0.1, 0.026), face), "head")    # scraper lip
    bvh = _probe(B)
    nail = R.ceramic_plate(sid + "_Nail", (0.36, 0.32, 0.27), coat=(0.2, 0.3))
    legs = []
    legs += _pair(B, 0, [V(0.45, 0.2, 0.85), V(0.4, 0.24, 0.45), V(0.47, 0.24, 0.12), V(0.52, 0.24, 0.0)],
                  (0.1, 0.065, 0.05, 0.045), "spine_02", True, muscle=(V(0.44, 0.2, 0.75), (0.11, 0.09, 0.16)))
    legs += _pair(B, 2, [V(-0.05, 0.22, 0.8), V(-0.1, 0.27, 0.42), V(-0.04, 0.27, 0.12), V(0.0, 0.27, 0.0)],
                  (0.09, 0.06, 0.048, 0.043), "spine_01", True)
    legs += _pair(B, 4, [V(-0.55, 0.21, 0.9), V(-0.38, 0.24, 0.5), V(-0.6, 0.24, 0.15), V(-0.54, 0.24, 0.0)],
                  (0.12, 0.07, 0.05, 0.045), "pelvis", False, muscle=(V(-0.5, 0.2, 0.78), (0.17 * sx, 0.11, 0.2)))
    for lg in legs:
        _foot(B, K, lg, "column", nail)
    _tail(B, [V(-0.9, 0, 1.05), V(-1.1, 0, 0.98), V(-1.25, 0, 0.88), V(-1.35, 0, 0.76)], [0.1, 0.07, 0.045, 0.02])
    # frosted opal ridge plates (S2: satin, milky thin edges)
    # (a grey-milky body and real thickness: near-white thin slabs read as paper cards)
    plate = R.opal(sid + "_Ridge", (0.6, 0.62, 0.6), rough=0.3, coat=R.S2, edge=0.6, milk=(0.9, 0.91, 0.88))
    rnd = random.Random(sid)
    n = 11
    for i in range(n):
        u = i / (n - 1)
        x = (0.58 - 1.45 * u) * sx
        sd = 1 if i % 2 == 0 else -1
        y = sd * 0.04
        h = (0.1 + 0.26 * math.sin(math.pi * (0.15 + 0.75 * u)) ** 1.3) * sz * rnd.uniform(0.9, 1.08)
        c = 0.17 * (0.75 + 0.5 * math.sin(math.pi * (0.15 + 0.75 * u))) * sx
        loc, nrm = _down(bvh, x, y)
        if loc is None:
            continue
        lean = rnd.uniform(-0.12, -0.04)
        outline = [(c * 0.5, -0.04), (c * 0.48, 0.42 * h), (c * 0.18, 0.9 * h), (-c * 0.12, h),
                   (-c * 0.4, 0.72 * h), (-c * 0.5, -0.04)]

        def th(xx, zz, h=h):
            return max(0.012, 0.075 * (1.0 - min(1.0, max(zz, 0.0) / h)) ** 0.7 + 0.008)
        m = Matrix.Translation(loc - Vector((0, 0, 0.025))) @ Matrix.Rotation(-sd * (0.12 + lean), 4, 'X') \
            @ Matrix.Rotation(rnd.uniform(-0.08, 0.08), 4, 'Z')
        B.part(_slab_plate(outline, th, plate, m), _sbone(x, -0.15 * sx, 0.25 * sx))
    return B, _info(B, 0.98 * sz, 0.3, 0.32, legs, hb, hn, 0.14, stride=0.85, spine=0.6, roll=1.25,
                    neck_drop=0.3, probes=[("neck", 0.12)])


def plan_glasshorn(sid, p, f, mats, K):
    """Gracile fast runner, long spring hindlegs, small sensor-plate head;
    ONE clear, lens-grade light-pipe horn (sponge-spicule silica bundle)
    whose tip carries a faint piped glow."""
    V, sx, sz = _scaler(p, 1.3, 1.0)
    B = K.Body(max(p["L"], p["H"]) / 125.0)
    _trunk(B, [
        (V(-0.28, 0, 0.72), (0.17 * sx, 0.105, 0.13)),
        (V(-0.05, 0, 0.73), (0.16 * sx, 0.085, 0.1)),
        (V(0.18, 0, 0.7), (0.17 * sx, 0.105, 0.15)),
        (V(0.2, 0, 0.6), (0.11 * sx, 0.07, 0.07)),
    ])
    _spine(B, [V(-0.32, 0, 0.74), V(-0.05, 0, 0.75), V(0.12, 0, 0.74), V(0.3, 0, 0.77)], 0.13)
    npts = [V(0.27, 0, 0.78), V(0.37, 0, 0.88), V(0.44, 0, 0.96)]
    _neck(B, npts, [0.07, 0.05, 0.04])
    hb = npts[-1]
    hn = hb + Vector((0.2, 0, -0.04))
    _head(B, hb, [((0.05, 0, 0.0), (0.08, 0.05, 0.055)), ((0.13, 0, -0.025), (0.06, 0.042, 0.042))], hn, 0.05, 0.03)
    face = R.ceramic_plate(sid + "_Face", (0.66, 0.6, 0.5), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.178, 0, -0.03), (1, 0, -0.4), 0.044, 0.036, 0.01),
                         nostrils=((0.13, 0, 0.0), 0.025, 0.04), mouth=((0.15, 0, -0.06), 0.025)), face,
          mats["slit"])
    # the horn: optical-grade biosilica light-pipe, clear with fibre lines
    hbase = hb + Vector((0.07, 0, 0.04))
    hdir = Vector((0.5, 0, 0.86)).normalized()
    hl = 0.42 * sz
    horn_m = R.glass(sid + "_Horn", (0.5, 0.56, 0.58), rough=0.03, edge_rgb=(0.86, 0.95, 0.98), edge=0.65, ior=1.46)
    nt = horn_m.node_tree
    hbsdf = R._principled(horn_m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.vector_type = 'TEXTURE'          # inverse transform: into the horn's frame, then stretch
    rot = Vector((0, 0, 1)).rotation_difference(hdir).to_euler()
    mp.inputs["Rotation"].default_value = rot
    mp.inputs["Scale"].default_value = (1 / 90.0, 1 / 90.0, 0.5)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    fib = nt.nodes.new("ShaderNodeTexNoise")
    fib.inputs["Scale"].default_value = 3.0
    fib.inputs["Detail"].default_value = 2.0
    nt.links.new(mp.outputs["Vector"], fib.inputs["Vector"])
    fl = R._mr(nt, fib.outputs["Fac"], 0.5, 0.68, 0.0, 1.0)
    nt.links.new(R._mix_rgb(nt, R._math(nt, 'MULTIPLY', fl, 0.35), R._color_socket(nt, hbsdf),
                            R.lin((0.85, 0.93, 0.96))), hbsdf.inputs["Base Color"])
    glow = (0.55, 0.85, 1.0)
    _tip_glow(horn_m, hbase + hdir * hl, hdir, 0.05 * sz, glow, strength=3.0)
    horn = P.lathe("horn", [(0.0, 0.0), (0.0, 0.024), (hl * 0.08, 0.023), (hl * 0.5, 0.016), (hl * 0.9, 0.007),
                            (hl, 0.0025), (hl * 1.01, 0.0)], 16, axis='Z')
    _place(horn, _frame(hdir, (1, 0, 0), hbase))
    P.shade_smooth_auto(horn, 60)
    P.assign(horn, horn_m)
    B.part(horn, "head")
    bvh = _probe(B)
    nail = R.opal(sid + "_Nail", (0.24, 0.21, 0.18), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.2, 0.06, 0.62), V(0.16, 0.07, 0.38), V(0.21, 0.07, 0.1), V(0.26, 0.07, 0.0)],
                  (0.04, 0.024, 0.017, 0.014), "spine_02", True, muscle=(V(0.2, 0.06, 0.56), (0.045, 0.035, 0.08)))
    legs += _pair(B, 2, [V(-0.3, 0.07, 0.68), V(-0.15, 0.085, 0.45), V(-0.4, 0.085, 0.17), V(-0.31, 0.085, 0.0)],
                  (0.055, 0.032, 0.02, 0.016), "pelvis", False, muscle=(V(-0.25, 0.07, 0.6), (0.1 * sx, 0.06, 0.13)))
    for lg in legs[:2]:
        _foot(B, K, lg, "pad", nail)
    for lg in legs[2:]:
        _foot(B, K, lg, "blade", nail)
    _tail(B, [V(-0.42, 0, 0.76), V(-0.52, 0, 0.74), V(-0.6, 0, 0.7), V(-0.66, 0, 0.64)], [0.035, 0.025, 0.015, 0.006])
    return B, _info(B, 0.72 * sz, 0.14, 0.1, legs, hb, hn, 0.05, stride=1.15, head=0.6, roll=1.35,
                    neck_drop=0.4, probes=[("head", 0.05)])


def plan_ashback(sid, p, f, mats, K):
    """Wedge-bodied rooting scavenger: high armoured shoulders, low rump,
    broad shovel face with a wide sensor band; ASH-GREY CRUST TILES over
    the back (opal-ash sinter crust) and two ceramic rooting tusks."""
    V, sx, sz = _scaler(p, 1.4, 0.9)
    B = K.Body(max(p["L"], p["H"]) / 115.0)
    _trunk(B, [
        (V(-0.38, 0, 0.6), (0.22 * sx, 0.22, 0.2)),
        (V(-0.05, 0, 0.62), (0.3 * sx, 0.26, 0.24)),
        (V(0.28, 0, 0.66), (0.24 * sx, 0.28, 0.28)),
        (V(0.22, 0, 0.82), (0.2 * sx, 0.2, 0.14)),
    ])
    _spine(B, [V(-0.45, 0, 0.66), V(-0.1, 0, 0.68), V(0.15, 0, 0.74), V(0.38, 0, 0.76)], 0.24)
    npts = [V(0.36, 0, 0.72), V(0.46, 0, 0.64), V(0.54, 0, 0.56)]
    _neck(B, npts, [0.2, 0.16, 0.13])
    hb = npts[-1]
    hn = hb + Vector((0.3, 0, -0.06))
    _head(B, hb, [((0.06, 0, 0.02), (0.13, 0.13, 0.1)), ((0.18, 0, -0.06), (0.11, 0.14, 0.065))], hn, 0.12, 0.08)
    face = R.ceramic_plate(sid + "_Face", (0.3, 0.28, 0.26), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.268, 0, -0.05), (1, 0, -0.12), 0.05, 0.115, 0.014),
                         nostrils=((0.17, 0, 0.04), 0.04, 0.11), mouth=((0.22, 0, -0.115), 0.07)), face, mats["slit"])
    tusk = R.ceramic_plate(sid + "_Tusk", (0.75, 0.7, 0.6), coat=R.S2)
    jb = hb + Vector((0.12, 0, -0.08))
    B.bone("jaw", jb, hb + Vector((0.3, 0, -0.1)), "head", 0.06)
    for sd in (1, -1):
        b0 = hb + Vector((0.18, sd * 0.1, -0.1))
        K.horn(B, "jaw", [b0, b0 + Vector((0.08, sd * 0.03, 0.0)), b0 + Vector((0.16, sd * 0.06, 0.05)),
                          b0 + Vector((0.2, sd * 0.07, 0.13))], 0.024, tusk)
    bvh = _probe(B)
    crust = R.ceramic_plate(sid + "_Crust", (0.47, 0.46, 0.44), grime=(0.1, 0.095, 0.09), rough=0.66, coat=(0.2, 0.3))
    rnd = random.Random(sid)
    rows = [0.4, 0.29, 0.18, 0.07, -0.04, -0.15, -0.26, -0.37, -0.47]
    for i, x0 in enumerate(rows):
        x = x0 * sx
        zc = (0.7 + 0.08 * max(0.0, x0)) * sz
        angs = (-72, -43, -14, 14, 43, 72) if i % 2 == 0 else (-58, -29, 0, 29, 58)
        for a, loc, nrm in _radial_hits(bvh, Vector((x, 0, zc - 0.05)), angs):
            t = _tile("crust", 0.075 * sx * rnd.uniform(0.85, 1.15), 0.07 * rnd.uniform(0.85, 1.15),
                      0.03, crust, rnd, sides=rnd.choice((5, 6, 7)), irregular=0.25, bend=0.3)
            _place(t, _frame(nrm, (1, 0, 0), loc - nrm * 0.006))
            B.part(t, _sbone(x, -0.1 * sx, 0.15 * sx))
    nail = R.opal(sid + "_Nail", (0.2, 0.19, 0.18), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.28, 0.17, 0.55), V(0.24, 0.2, 0.3), V(0.29, 0.2, 0.08), V(0.33, 0.2, 0.0)],
                  (0.08, 0.055, 0.04, 0.035), "spine_02", True, muscle=(V(0.27, 0.17, 0.48), (0.09, 0.08, 0.12)))
    legs += _pair(B, 2, [V(-0.38, 0.16, 0.55), V(-0.27, 0.19, 0.32), V(-0.42, 0.19, 0.1), V(-0.37, 0.19, 0.0)],
                  (0.085, 0.055, 0.04, 0.035), "pelvis", False)
    for lg in legs:
        _foot(B, K, lg, "claws", nail)
    _tail(B, [V(-0.58, 0, 0.66), V(-0.66, 0, 0.62), V(-0.72, 0, 0.57), V(-0.76, 0, 0.52)], [0.05, 0.035, 0.02, 0.008])
    return B, _info(B, 0.63 * sz, 0.26, 0.27, legs, hb, hn, 0.12, stride=0.9, roll=1.25, neck_drop=0.2)


def plan_hookjaw(sid, p, f, mats, K):
    """Low, long, near-silent stalker: head carried low and forward, long
    narrow skull with a small dark sensor plate; two big PALE OPAL HOOK
    MANDIBLES that close sideways (the cue), padded feet, long tail."""
    V, sx, sz = _scaler(p, 1.8, 1.1)
    B = K.Body(max(p["L"], p["H"]) / 125.0)
    _trunk(B, [
        (V(-0.42, 0, 0.72), (0.22 * sx, 0.15, 0.15)),
        (V(-0.1, 0, 0.72), (0.25 * sx, 0.13, 0.13)),
        (V(0.25, 0, 0.68), (0.24 * sx, 0.16, 0.19)),
        (V(0.35, 0, 0.8), (0.15 * sx, 0.14, 0.12)),
    ])
    _spine(B, [V(-0.5, 0, 0.74), V(-0.08, 0, 0.74), V(0.18, 0, 0.74), V(0.45, 0, 0.76)], 0.16)
    npts = [V(0.42, 0, 0.76), V(0.58, 0, 0.72), V(0.72, 0, 0.66)]
    _neck(B, npts, [0.12, 0.09, 0.075])
    hb = npts[-1]
    hn = hb + Vector((0.36, 0, -0.02))
    _head(B, hb, [((0.12, 0, 0.0), (0.18, 0.07, 0.07)), ((0.28, 0, -0.01), (0.08, 0.06, 0.055))], hn, 0.08, 0.05)
    face = R.ceramic_plate(sid + "_Face", (0.22, 0.15, 0.14), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.348, 0, -0.008), (1, 0, -0.05), 0.048, 0.044, 0.01),
                         nostrils=((0.25, 0, 0.035), 0.04, 0.05), mouth=None), face, mats["slit"])
    jaw_m = R.opal(sid + "_Hook", (0.84, 0.8, 0.72), rough=0.22, coat=R.S2_HI, edge=0.55)
    jb = hb + Vector((0.18, 0, -0.05))
    B.bone("jaw", jb, hb + Vector((0.42, 0, -0.05)), "head", 0.05)
    for sd in (1, -1):
        b0 = hb + Vector((0.2, sd * 0.06, -0.04))
        K.horn(B, "jaw", [b0, b0 + Vector((0.1, sd * 0.13, -0.02)), b0 + Vector((0.24, sd * 0.16, -0.01)),
                          b0 + Vector((0.36, sd * 0.1, 0.0)), b0 + Vector((0.4, -sd * 0.02, 0.02))], 0.034, jaw_m)
    bvh = _probe(B)
    nail = R.opal(sid + "_Nail", (0.14, 0.1, 0.09), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.3, 0.12, 0.62), V(0.24, 0.16, 0.36), V(0.32, 0.17, 0.09), V(0.38, 0.17, 0.0)],
                  (0.065, 0.04, 0.028, 0.024), "spine_02", True, muscle=(V(0.3, 0.12, 0.55), (0.07, 0.06, 0.11)))
    legs += _pair(B, 2, [V(-0.45, 0.12, 0.66), V(-0.28, 0.16, 0.42), V(-0.5, 0.16, 0.14), V(-0.42, 0.16, 0.0)],
                  (0.08, 0.045, 0.03, 0.025), "pelvis", False, muscle=(V(-0.4, 0.12, 0.58), (0.13 * sx, 0.08, 0.14)))
    for lg in legs:
        _foot(B, K, lg, "pad", nail)
    _tail(B, [V(-0.62, 0, 0.74), V(-0.9, 0, 0.68), V(-1.15, 0, 0.58), V(-1.35, 0, 0.48)], [0.06, 0.04, 0.025, 0.008])
    return B, _info(B, 0.71 * sz, 0.17, 0.15, legs, hb, hn, 0.08, stride=1.05, head=0.5, roll=1.35, neck_drop=0.2)


def plan_thornhide(sid, p, f, mats, K):
    """Small hunched carrion scavenger: high shoulders, sloping back, head
    low; a RUFF OF FROSTED OPAL THORNS round the shoulder girdle (ten
    long, seven short behind), pointing out and back."""
    V, sx, sz = _scaler(p, 1.0, 0.7)
    B = K.Body(max(p["L"], p["H"]) / 120.0)
    _trunk(B, [
        (V(-0.25, 0, 0.45), (0.15 * sx, 0.13, 0.13)),
        (V(-0.02, 0, 0.5), (0.2 * sx, 0.15, 0.15)),
        (V(0.18, 0, 0.55), (0.15 * sx, 0.16, 0.17)),
    ])
    _spine(B, [V(-0.3, 0, 0.48), V(-0.05, 0, 0.52), V(0.1, 0, 0.57), V(0.25, 0, 0.58)], 0.15)
    npts = [V(0.24, 0, 0.58), V(0.33, 0, 0.5), V(0.4, 0, 0.42)]
    _neck(B, npts, [0.1, 0.075, 0.06])
    hb = npts[-1]
    hn = hb + Vector((0.18, 0, -0.03))
    _head(B, hb, [((0.05, 0, 0.0), (0.08, 0.06, 0.055)), ((0.12, 0, -0.02), (0.05, 0.05, 0.045))], hn, 0.06, 0.04)
    face = R.ceramic_plate(sid + "_Face", (0.4, 0.33, 0.25), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.158, 0, -0.022), (1, 0, -0.3), 0.04, 0.036, 0.009),
                         nostrils=((0.11, 0, 0.012), 0.024, 0.045), mouth=((0.13, 0, -0.058), 0.03)), face,
          mats["slit"])
    bvh = _probe(B)
    thorn = R.opal(sid + "_Thorn", (0.82, 0.78, 0.66), rough=0.34, coat=R.S2, edge=0.55, milk=(0.94, 0.92, 0.86))
    rnd = random.Random(sid)
    for ring, (x0, angs, ln, rr) in enumerate(((0.16, [-100 + 200 * k / 9 for k in range(10)], 0.2, 0.017),
                                               (0.04, [-80 + 160 * k / 6 for k in range(7)], 0.11, 0.012))):
        x = x0 * sx
        for a, loc, nrm in _radial_hits(bvh, Vector((x, 0, 0.5 * sz)), angs):
            d = (nrm + Vector((-0.75, 0, 0.1))).normalized()
            L_ = ln * sz * rnd.uniform(0.85, 1.15) * (1.0 - 0.25 * abs(a) / 100)
            B.part(_thorn(K, loc - nrm * 0.01, d, L_, rr, thorn), _sbone(x, -0.05 * sx, 0.1 * sx))
    nail = R.opal(sid + "_Nail", (0.2, 0.16, 0.12), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.18, 0.1, 0.42), V(0.15, 0.12, 0.24), V(0.19, 0.12, 0.06), V(0.23, 0.12, 0.0)],
                  (0.045, 0.03, 0.022, 0.019), "spine_02", True)
    legs += _pair(B, 2, [V(-0.26, 0.1, 0.42), V(-0.17, 0.12, 0.25), V(-0.3, 0.12, 0.09), V(-0.25, 0.12, 0.0)],
                  (0.05, 0.032, 0.022, 0.019), "pelvis", False, muscle=(V(-0.23, 0.1, 0.37), (0.07 * sx, 0.05, 0.08)))
    for lg in legs:
        _foot(B, K, lg, "claws", nail)
    _tail(B, [V(-0.36, 0, 0.48), V(-0.46, 0, 0.44), V(-0.54, 0, 0.38), V(-0.6, 0, 0.32)], [0.035, 0.025, 0.015, 0.006])
    return B, _info(B, 0.5 * sz, 0.15, 0.15, legs, hb, hn, 0.06, roll=1.3, neck_drop=0.25)


def plan_mireox(sid, p, f, mats, K):
    """350 kg wetland grazer on SIX broad-padded legs (lower ground
    pressure on mud), massive barrel, short low neck, broad flat face
    with a scraper lip; a bony brow shield carrying two CERAMIC HORNS;
    wet, mud-caked hide (DESIGN stain + wet coat)."""
    V, sx, sz = _scaler(p, 3.4, 1.9)
    B = K.Body(max(p["L"], p["H"]) / 110.0)
    _trunk(B, [
        (V(-0.9, 0, 1.28), (0.5 * sx, 0.55, 0.45)),
        (V(-0.15, 0, 1.25), (0.7 * sx, 0.62, 0.5)),
        (V(0.65, 0, 1.3), (0.5 * sx, 0.58, 0.5)),
        (V(-0.1, 0, 1.0), (0.6 * sx, 0.5, 0.3)),
        (V(0.55, 0, 1.58), (0.4 * sx, 0.38, 0.22)),
    ])
    _spine(B, [V(-1.05, 0, 1.35), V(-0.2, 0, 1.38), V(0.4, 0, 1.45), V(0.95, 0, 1.48)], 0.5)
    npts = [V(0.92, 0, 1.45), V(1.18, 0, 1.32), V(1.38, 0, 1.18)]
    _neck(B, npts, [0.36, 0.3, 0.25])
    hb = npts[-1]
    hn = hb + Vector((0.5, 0, -0.12))
    _head(B, hb, [((0.12, 0, 0.02), (0.26, 0.26, 0.2)), ((0.32, 0, -0.1), (0.14, 0.24, 0.16))], hn, 0.25, 0.16)
    face = R.ceramic_plate(sid + "_Face", (0.32, 0.27, 0.2), coat=(0.25, 0.25))
    _face(B, K, hb, dict(plate=((0.44, 0, -0.1), (1, 0, -0.3), 0.13, 0.19, 0.022),
                         nostrils=((0.34, 0, 0.0), 0.08, 0.22), mouth=None), face, mats["slit"])
    horn = R.ceramic_plate(sid + "_Horn", (0.64, 0.6, 0.52), coat=R.S2)
    B.part(K._blob(hb + Vector((0.42, 0, -0.27)), (0.07, 0.2, 0.04), horn), "head")           # scraper lip
    shield = _dish("brow", 0.22, 0.34, 0.08, 0.035, horn)
    _place(shield, _frame((0.55, 0, 0.83), (0, 0, 1), hb + Vector((0.2, 0, 0.14))))
    B.part(shield, "head")
    for sd in (1, -1):
        b0 = hb + Vector((0.14, sd * 0.26, 0.16))
        K.horn(B, "head", [b0, b0 + Vector((-0.04, sd * 0.3, -0.02)), b0 + Vector((-0.06, sd * 0.6, 0.06)),
                           b0 + Vector((0.02, sd * 0.78, 0.3)), b0 + Vector((0.14, sd * 0.76, 0.5))], 0.1, horn)
    bvh = _probe(B)
    nail = R.ceramic_plate(sid + "_Nail", (0.3, 0.26, 0.2), coat=(0.25, 0.25))
    legs = []
    legs += _pair(B, 0, [V(0.65, 0.36, 1.05), V(0.6, 0.42, 0.55), V(0.68, 0.44, 0.16), V(0.72, 0.44, 0.0)],
                  (0.2, 0.14, 0.11, 0.1), "spine_02", True)
    legs += _pair(B, 2, [V(-0.1, 0.4, 1.0), V(-0.15, 0.46, 0.52), V(-0.08, 0.48, 0.15), V(-0.04, 0.48, 0.0)],
                  (0.19, 0.13, 0.1, 0.095), "spine_01", True)
    legs += _pair(B, 4, [V(-0.85, 0.38, 1.12), V(-0.65, 0.44, 0.62), V(-0.88, 0.46, 0.18), V(-0.8, 0.46, 0.0)],
                  (0.22, 0.14, 0.11, 0.1), "pelvis", False, muscle=(V(-0.8, 0.36, 1.0), (0.3 * sx, 0.18, 0.32)))
    for lg in legs:
        _foot(B, K, lg, "column", nail, scale=1.15)
    _tail(B, [V(-1.35, 0, 1.35), V(-1.6, 0, 1.2), V(-1.78, 0, 1.0), V(-1.88, 0, 0.8)], [0.13, 0.09, 0.06, 0.025])
    return B, _info(B, 1.25 * sz, 0.52, 0.6, legs, hb, hn, 0.25, stride=0.8, spine=0.5, bob=0.8, roll=1.15,
                    neck_drop=0.25, pitch=0.08, probes=[("neck", 0.3)])


def plan_ironmantle(sid, p, f, mats, K):
    """Low hexapod under an IRON MANTLE: a pronotum shield and four
    overlapping transverse plates of magnetite (metallic, chiton-tooth
    chemistry) with goethite rust in the rims; six splayed legs, short
    iron mandibles under the shield."""
    V, sx, sz = _scaler(p, 1.0, 0.45)
    B = K.Body(max(p["L"], p["H"]) / 140.0)
    _trunk(B, [
        (V(-0.18, 0, 0.28), (0.26 * sx, 0.22, 0.12)),
        (V(0.14, 0, 0.27), (0.14 * sx, 0.18, 0.11)),
    ])
    _spine(B, [V(-0.4, 0, 0.28), V(-0.05, 0, 0.28), V(0.12, 0, 0.28), V(0.24, 0, 0.27)], 0.12)
    npts = [V(0.24, 0, 0.27), V(0.3, 0, 0.25)]
    _neck(B, npts, [0.08, 0.07])
    hb = npts[-1]
    hn = hb + Vector((0.1, 0, -0.02))
    _head(B, hb, [((0.04, 0, -0.01), (0.07, 0.09, 0.06))], hn, 0.07, 0.05)
    face = R.ceramic_plate(sid + "_Face", (0.2, 0.19, 0.19), coat=(0.15, 0.3))
    _face(B, K, hb, dict(plate=((0.095, 0, -0.012), (1, 0, -0.2), 0.035, 0.06, 0.008), nostrils=None, mouth=None),
          face, mats["slit"])
    iron = R.magnetite(sid + "_Mantle", (0.44, 0.44, 0.46), rough=0.32)
    R.rust_edges(iron, amount=0.4, rgb=(0.3, 0.16, 0.08))
    jb = hb + Vector((0.06, 0, -0.03))
    B.bone("jaw", jb, hb + Vector((0.16, 0, -0.03)), "head", 0.03)
    for sd in (1, -1):
        b0 = hb + Vector((0.07, sd * 0.04, -0.035))
        K.horn(B, "jaw", [b0, b0 + Vector((0.04, sd * 0.03, 0.0)), b0 + Vector((0.08, sd * 0.01, 0.005)),
                          b0 + Vector((0.095, -sd * 0.02, 0.008))], 0.012, iron)
    bvh = _probe(B)
    # transverse mantle bands (chiton / pill-bug plates): arched across
    # the body and down over the leg roots, flat fore-aft, each rear rim
    # lifted to lap over the next plate like shingles
    zmid = 0.27 * sz
    for i, (x0, hl) in enumerate(((0.21, 0.085), (0.09, 0.08), (-0.03, 0.08), (-0.15, 0.08), (-0.27, 0.08),
                                  (-0.38, 0.065))):
        x = x0 * sx
        top, _n = _down(bvh, x, 0.0)
        side, _n2 = _toward(bvh, Vector((x, 3.0, zmid)), Vector((x, 0.0, zmid)))
        if top is None or side is None:
            continue
        ry, rz = side.y + 0.06, top.z - zmid + 0.012
        B.part(_band("mantle", x, hl * sx, ry, rz, zmid, 1.5, 0.012, 0.22, iron), _sbone(x, -0.05 * sx, 0.12 * sx))
    leg_m = R.opal(sid + "_Leg", (0.16, 0.15, 0.15), rough=0.42, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    for i, (hx, kx, ax) in enumerate(((0.14, 0.22, 0.27), (0.0, 0.01, 0.0), (-0.13, -0.2, -0.28))):
        legs += _pair(B, 2 * i, [V(hx, 0.12, 0.2), V(kx, 0.27, 0.27), V(ax, 0.34, 0.06), V(ax * 1.04, 0.36, 0.0)],
                      (0.04, 0.03, 0.021, 0.015), "spine_02" if i == 0 else ("spine_01" if i == 1 else "pelvis"),
                      i == 0, splay=True, lift=0.6)
    for lg in legs:
        _foot(B, K, lg, "spike", leg_m)
    return B, _info(B, 0.28 * sz, 0.12, 0.22, legs, hb, hn, 0.07, stride=0.9, spine=0.3, roll=math.pi - 0.2,
                    flip_death=True, neck_drop=0.1, pitch=0.05, no_death_search=True)


def plan_palerafter(sid, p, f, mats, K):
    """Gaunt pale cave predator that drops from ceilings and glides: tall
    on long splayed limbs, TRANSLUCENT GLIDE MEMBRANES with light-pipe
    veins slung from the flank to fore- and hindlimb (pre-weighted to
    spine and leg bones so they stretch with the gait), small pale opal
    hook jaws."""
    V, sx, sz = _scaler(p, 1.2, 1.7)
    B = K.Body(max(p["L"], p["H"]) / 130.0)
    _trunk(B, [
        (V(-0.25, 0, 1.08), (0.14 * sx, 0.12, 0.13)),
        (V(0.0, 0, 1.12), (0.2 * sx, 0.11, 0.13)),
        (V(0.22, 0, 1.15), (0.15 * sx, 0.13, 0.17)),
    ])
    _spine(B, [V(-0.3, 0, 1.1), V(0.0, 0, 1.12), V(0.15, 0, 1.16), V(0.32, 0, 1.22)], 0.14)
    npts = [V(0.3, 0, 1.22), V(0.4, 0, 1.38), V(0.46, 0, 1.52)]
    _neck(B, npts, [0.07, 0.055, 0.045])
    hb = npts[-1]
    hn = hb + Vector((0.2, 0, -0.04))
    _head(B, hb, [((0.06, 0, 0.0), (0.09, 0.06, 0.065)), ((0.15, 0, -0.03), (0.06, 0.045, 0.05))], hn, 0.06, 0.04)
    face = R.ceramic_plate(sid + "_Face", (0.8, 0.78, 0.72), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.198, 0, -0.04), (1, 0, -0.35), 0.045, 0.035, 0.009),
                         nostrils=((0.15, 0, 0.0), 0.025, 0.045), mouth=None), face, mats["slit"])
    jaw_m = R.opal(sid + "_Hook", (0.8, 0.78, 0.72), rough=0.3, coat=R.S1, edge=0.4)
    jb = hb + Vector((0.1, 0, -0.06))
    B.bone("jaw", jb, hb + Vector((0.22, 0, -0.07)), "head", 0.03)
    for sd in (1, -1):
        b0 = hb + Vector((0.13, sd * 0.035, -0.07))
        K.horn(B, "jaw", [b0, b0 + Vector((0.05, sd * 0.02, -0.01)), b0 + Vector((0.09, sd * 0.01, 0.0)),
                          b0 + Vector((0.11, -sd * 0.015, 0.01))], 0.011, jaw_m)
    bvh = _probe(B)
    nail = R.opal(sid + "_Nail", (0.5, 0.48, 0.44), rough=0.4, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.22, 0.09, 1.0), V(0.27, 0.3, 0.68), V(0.25, 0.46, 0.18), V(0.31, 0.49, 0.0)],
                  (0.05, 0.03, 0.022, 0.017), "spine_02", True)
    legs += _pair(B, 2, [V(-0.26, 0.09, 1.02), V(-0.14, 0.3, 0.7), V(-0.32, 0.46, 0.22), V(-0.26, 0.49, 0.0)],
                  (0.06, 0.034, 0.024, 0.018), "pelvis", False, muscle=(V(-0.22, 0.09, 0.92), (0.08 * sx, 0.06, 0.12)))
    for lg in legs:
        _foot(B, K, lg, "claws", nail)
    _tail(B, [V(-0.36, 0, 1.1), V(-0.55, 0, 1.0), V(-0.7, 0, 0.85), V(-0.8, 0, 0.68)], [0.04, 0.025, 0.015, 0.005])
    # glide membranes (patagia): flank -> forelimb / hindlimb, slack edge
    mem = _glide_membrane(sid, root=(0.2 * sx, 1.04 * sz))
    for k, sd in enumerate((1, -1)):
        fl, hl = legs[k], legs[2 + k]
        A = V(0.2, sd * 0.1, 1.04)
        Bt = V(-0.22, sd * 0.1, 1.03)
        Df = fl["joints"][1].lerp(fl["joints"][2], 0.45)
        Ch = hl["joints"][1].lerp(hl["joints"][2], 0.5)
        nu, nv = 14, 8
        bm = bmesh.new()
        grid = []
        wts = []
        for j in range(nv + 1):
            v = j / nv
            row = []
            for i in range(nu + 1):
                u = i / nu
                top = A.lerp(Bt, u)
                bot = Df.lerp(Ch, u) + Vector((0, 0, 0.07 * sz * math.sin(math.pi * u)))   # trailing edge
                q = top.lerp(bot, v)
                q.y += sd * 0.035 * math.sin(math.pi * u) * math.sin(math.pi * v)          # billow
                q.z -= 0.015 * math.sin(math.pi * u) * math.sin(math.pi * v)
                row.append(bm.verts.new(q))
                w = {}
                top_w = (1 - v) ** 1.5
                w["spine_02" if u < 0.35 else ("spine_01" if u < 0.65 else "pelvis")] = top_w
                lw = 1 - top_w
                fa, fb = fl["names"][0], fl["names"][1]
                ha, hb_ = hl["names"][0], hl["names"][1]
                w[fa] = w.get(fa, 0) + lw * (1 - u) * (1 - v * 0.6)
                w[fb] = w.get(fb, 0) + lw * (1 - u) * v * 0.6
                w[ha] = w.get(ha, 0) + lw * u * (1 - v * 0.6)
                w[hb_] = w.get(hb_, 0) + lw * u * v * 0.6
                wts.append(w)
            grid.append(row)
        for j in range(nv):
            for i in range(nu):
                bm.faces.new((grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]))
        bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=0.003)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new("glide")
        n0 = len(wts)
        bm.to_mesh(me)
        bm.free()
        o = P.link(bpy.data.objects.new("glide", me))
        P.shade_smooth_auto(o, 60)
        P.assign(o, mem)
        groups = {}
        for vtx in o.data.vertices:
            w = wts[vtx.index % n0]
            for nm_, val in w.items():
                if val <= 1e-4:
                    continue
                if nm_ not in groups:
                    groups[nm_] = o.vertex_groups.new(name=nm_)
                groups[nm_].add([vtx.index], val, 'REPLACE')
        B.part(o, SOFT)
    return B, _info(B, 1.12 * sz, 0.15, 0.12, legs, hb, hn, 0.06, stride=1.0, head=0.6, roll=1.35,
                    neck_drop=0.5, probes=[("head", 0.06)])


def plan_stonebelly(sid, p, f, mats, K):
    """Hexapod shell-bearer: a high dome of OPAL-APATITE CERAMIC SCUTES
    (hexagonal tiles in rings, dark seams between) over a flat stone
    plastron; short columnar legs with nail plates, flat sensor-plate
    head on a short thick neck (no beak)."""
    V, sx, sz = _scaler(p, 1.5, 0.8)
    B = K.Body(max(p["L"], p["H"]) / 110.0)
    _trunk(B, [(V(0.0, 0, 0.42), (0.6 * sx, 0.46, 0.22)), (V(0.38, 0, 0.42), (0.18 * sx, 0.24, 0.13))])
    _spine(B, [V(-0.5, 0, 0.44), V(-0.1, 0, 0.45), V(0.2, 0, 0.45), V(0.5, 0, 0.43)], 0.2)
    npts = [V(0.48, 0, 0.42), V(0.66, 0, 0.43), V(0.8, 0, 0.45)]
    _neck(B, npts, [0.12, 0.1, 0.09])
    hb = npts[-1]
    hn = hb + Vector((0.2, 0, -0.02))
    _head(B, hb, [((0.06, 0, 0.0), (0.12, 0.1, 0.09)), ((0.14, 0, -0.01), (0.06, 0.085, 0.07))], hn, 0.09, 0.06)
    face = R.ceramic_plate(sid + "_Face", (0.36, 0.34, 0.31), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.188, 0, -0.012), (1, 0, -0.12), 0.06, 0.07, 0.012),
                         nostrils=((0.12, 0, 0.04), 0.035, 0.08), mouth=((0.16, 0, -0.07), 0.05)), face, mats["slit"])
    scute = R.ceramic_plate(sid + "_Scute", (0.55, 0.51, 0.44), grime=(0.2, 0.17, 0.13), rough=0.48, coat=R.S2)
    seam = R.ceramic_plate(sid + "_Seam", (0.27, 0.24, 0.2), coat=(0.1, 0.4))
    A_, Bw, C_, zb = 0.68 * sx, 0.56, 0.48 * sz, 0.3 * sz
    dome = P.lathe("dome", [(C_, 0.0)] + [(C_ * math.cos(math.radians(t)), math.sin(math.radians(t)))
                                           for t in range(12, 96, 12)] + [(-0.03, 0.98), (-0.03, 0.0)], 40, axis='Z')
    dome.scale = (A_, Bw, 1.0)
    P.apply_all(dome)
    dome.data.transform(Matrix.Translation((0, 0, zb)))
    P.shade_smooth_auto(dome, 60)
    P.assign(dome, seam)
    B.part(dome, "spine_01")
    rnd = random.Random(sid)

    def surf(th, ph):
        t, f_ = math.radians(th), math.radians(ph)
        q = Vector((A_ * math.sin(t) * math.cos(f_), Bw * math.sin(t) * math.sin(f_), zb + C_ * math.cos(t)))
        n_ = Vector((q.x / A_ ** 2, q.y / Bw ** 2, (q.z - zb) / C_ ** 2)).normalized()
        return q, n_
    for th, cnt, size in ((0, 1, 0.15), (30, 6, 0.155), (58, 11, 0.14), (82, 18, 0.11)):
        for k in range(cnt):
            ph = 360.0 * (k + 0.5 * (th == 58)) / cnt
            q, n_ = surf(th, ph)
            t = _tile("scute", size * sx * 1.05, size * 1.05, 0.035 * sz, scute, rnd, sides=6, irregular=0.06,
                      bend=0.6, dome=0.4)
            _place(t, _frame(n_, (1, 0, 0), q - n_ * 0.01))
            B.part(t, "spine_01")
    plast = _plate("plastron", 0.56 * sx, 0.42, 0.03, scute, segs=28)
    _place(plast, _frame((0, 0, -1), (1, 0, 0), V(0.0, 0, 0.3)))
    B.part(plast, "spine_01")
    nail = R.ceramic_plate(sid + "_Nail", (0.3, 0.28, 0.25), coat=(0.2, 0.3))
    legs = []
    for i, (hx, sd_x) in enumerate(((0.38, 1.0), (0.0, 0.0), (-0.38, -1.0))):
        legs += _pair(B, 2 * i, [V(hx, 0.3, 0.38), V(hx + 0.08 * sd_x, 0.52, 0.28), V(hx + 0.1 * sd_x, 0.58, 0.1),
                                 V(hx + 0.12 * sd_x, 0.6, 0.0)],
                      (0.085, 0.075, 0.068, 0.062), "spine_02" if i == 0 else ("spine_01" if i == 1 else "pelvis"),
                      i < 2, bend=(0.0, -0.3, 0.4, 0.1))
    for lg in legs:
        _foot(B, K, lg, "column", nail)
    _tail(B, [V(-0.6, 0, 0.38), V(-0.68, 0, 0.34), V(-0.74, 0, 0.3), V(-0.78, 0, 0.26)], [0.06, 0.04, 0.025, 0.01])
    return B, _info(B, 0.45 * sz, 0.4, 0.5, legs, hb, hn, 0.09, stride=0.6, spine=0.15, head=0.6, bob=0.6,
                    roll=0.35, neck_drop=0.3, pitch=0.05, probes=[("neck", 0.1)])


def plan_embermane(sid, p, f, mats, K):
    """Heavy burn-zone predator: massive forequarters, thick forward neck,
    heavy plate-faced head with a wide mouth slit, big claws; a MANE OF
    FIRE-OPAL SPIKES (Fe3+-tinted opal) over neck and shoulders, each
    rooted in a socket of tissue that glows (DESIGN glow, ~30 cd/m2)."""
    V, sx, sz = _scaler(p, 3.4, 2.3)
    B = K.Body(max(p["L"], p["H"]) / 115.0)
    _trunk(B, [
        (V(-0.85, 0, 1.55), (0.42 * sx, 0.32, 0.35)),
        (V(-0.3, 0, 1.55), (0.42 * sx, 0.3, 0.32)),
        (V(0.45, 0, 1.58), (0.45 * sx, 0.38, 0.45)),
        (V(0.45, 0, 1.25), (0.32 * sx, 0.25, 0.22)),
        (V(0.55, 0, 1.85), (0.32 * sx, 0.3, 0.22)),
    ])
    _spine(B, [V(-0.95, 0, 1.62), V(-0.15, 0, 1.65), V(0.35, 0, 1.75), V(0.82, 0, 1.85)], 0.4)
    npts = [V(0.8, 0, 1.85), V(1.08, 0, 1.88), V(1.32, 0, 1.82)]
    _neck(B, npts, [0.32, 0.25, 0.2])
    hb = npts[-1]
    hn = hb + Vector((0.56, 0, -0.08))
    _head(B, hb, [((0.12, 0, 0.02), (0.26, 0.2, 0.19)), ((0.36, 0, -0.06), (0.18, 0.16, 0.14))], hn, 0.2, 0.12)
    face = R.ceramic_plate(sid + "_Face", (0.2, 0.13, 0.11), coat=(0.12, 0.35))
    _face(B, K, hb, dict(plate=((0.5, 0, -0.06), (1, 0, -0.25), 0.12, 0.11, 0.02),
                         nostrils=((0.38, 0, 0.05), 0.08, 0.15), mouth=((0.4, 0, -0.2), 0.14)), face, mats["slit"])
    B.bone("jaw", hb + Vector((0.2, 0, -0.12)), hb + Vector((0.5, 0, -0.18)), "head", 0.1)
    bvh = _probe(B)
    # fire opal: Fe3+-tinted, deep orange-red body, paler where thin (S3)
    spike = R.opal(sid + "_Spike", (0.78, 0.27, 0.07), rough=0.1, coat=R.S3, edge=0.55, milk=(0.98, 0.6, 0.28))
    glow = _root_glow(sid, K.DESIGN.get(_base(sid, K), {}).get("glow") or (1.0, 0.28, 0.08))
    rnd = random.Random(sid)
    # the mane: rows of fire-opal spikes over the nape, withers and
    # shoulders, longest on the dorsal line, swept back; each root sits in
    # a raised collar of glowing tissue (the far-red root glow)
    for x0, angs, ln in ((0.45, (-62, -31, 0, 31, 62), 0.42), (0.62, (-74, -46, -16, 16, 46, 74), 0.56),
                         (0.79, (-66, -36, -8, 22, 52), 0.6), (0.96, (-58, -27, 5, 35), 0.52),
                         (1.12, (-40, -12, 18, 45), 0.4), (1.26, (-22, 10), 0.28)):
        x = x0 * sx
        zc = (1.66 + 0.18 * max(0.0, x0 - 0.6)) * sz
        for a, loc, nrm in _radial_hits(bvh, Vector((x, 0, zc)), angs):
            d = (nrm * 0.75 + Vector((-0.85, 0, 0.3))).normalized()
            L_ = ln * sz * rnd.uniform(0.85, 1.12) * (1.0 - 0.45 * (abs(a) / 80) ** 1.5)
            bn = "neck" if x0 > 0.75 else "spine_02"
            B.part(_thorn(K, loc - nrm * 0.02, d, L_, 0.042 * (0.7 + 0.3 * L_ / (0.6 * sz)), spike), bn)
            # a low, round rim of tissue (a tall 10-sided collar read as a washer)
            col = P.lathe("socket", [(0.0, 0.0), (0.0, 0.052), (0.008, 0.047), (0.015, 0.034), (0.018, 0.0)], 16,
                          axis='Z')
            _place(col, _frame(nrm, (1, 0, 0), loc - nrm * 0.012))
            P.shade_smooth_auto(col, 60)
            P.assign(col, glow)
            B.part(col, bn)
    claw = R.opal(sid + "_Claw", (0.3, 0.22, 0.2), rough=0.3, coat=R.S1, edge=0.3, sparkle_m=0.0)
    legs = []
    legs += _pair(B, 0, [V(0.55, 0.24, 1.42), V(0.45, 0.28, 0.85), V(0.55, 0.28, 0.2), V(0.65, 0.28, 0.0)],
                  (0.2, 0.13, 0.095, 0.08), "spine_02", True, muscle=(V(0.52, 0.24, 1.2), (0.22, 0.17, 0.34)))
    legs += _pair(B, 2, [V(-0.85, 0.24, 1.5), V(-0.55, 0.28, 1.0), V(-0.98, 0.28, 0.38), V(-0.86, 0.28, 0.0)],
                  (0.22, 0.13, 0.09, 0.075), "pelvis", False, muscle=(V(-0.75, 0.22, 1.3), (0.3 * sx, 0.2, 0.36)))
    for lg in legs:
        _foot(B, K, lg, "claws", claw, scale=1.2)
    _tail(B, [V(-1.25, 0, 1.65), V(-1.6, 0, 1.55), V(-1.95, 0, 1.35), V(-2.2, 0, 1.1)], [0.14, 0.09, 0.06, 0.02])
    return B, _info(B, 1.55 * sz, 0.42, 0.34, legs, hb, hn, 0.2, stride=1.0, head=0.7, roll=1.3, neck_drop=0.45,
                    probes=[("neck", 0.25)])


PLANS = {
    "ANI_RIDGE_COURSER": plan_courser,
    "PRD_VANE_RIPPERS": plan_rippers,
    "PRD_IRONSTAG_STALKER": plan_ironstag,
    "ANM_RidgebackGrazer": plan_ridgeback,
    "ANM_GlasshornRunner": plan_glasshorn,
    "ANM_AshbackBoar": plan_ashback,
    "ANM_HookjawStalker": plan_hookjaw,
    "ANM_ThornhideDray": plan_thornhide,
    "ANM_MireOx": plan_mireox,
    "ANM_IronmantleBeetle": plan_ironmantle,
    "ANM_PaleRafter": plan_palerafter,
    "ANM_StonebellyTortoise": plan_stonebelly,
    "ANM_EmbermaneAlpha": plan_embermane,
}
HOOKS = {
    "ANI_RIDGE_COURSER": hook_courser,
    "ANM_MireOx": hook_mireox,
}


def _wrap(fn):
    def plan(sid, p, f, mats, K):
        _CUR[0] = sid
        return fn(sid, p, f, mats, K)
    plan.__name__ = fn.__name__
    plan.__doc__ = fn.__doc__
    return plan


# DESIGN notes for this group (in place, own species only): limb counts
# of the six-limbed plans (documentation: the custom plans build the
# legs) and cue wording that matches what the plans now build.
_DESIGN = {
    "ANI_RIDGE_COURSER": dict(over=dict(legs=6)),
    "ANM_RidgebackGrazer": dict(over=dict(legs=6)),
    "ANM_MireOx": dict(over=dict(legs=6)),
    "ANM_StonebellyTortoise": dict(over=dict(legs=6)),
    "ANM_IronmantleBeetle": dict(over=dict(legs=6),
                                 cue="iron-mineralised mantle bands (magnetite, goethite-rusted rims)"),
    "ANM_AshbackBoar": dict(cue="ash-grey sinter-crust tiles over the back; ceramic rooting tusks"),
}


def register(K):
    global P, R
    P, R = K.P, K.R
    for sid, fn in PLANS.items():
        K.CUSTOM_PLANS[sid] = _wrap(fn)
    for sid, fn in HOOKS.items():
        K.FEATURE_HOOKS[sid] = fn
    for sid, upd in _DESIGN.items():
        d = K.DESIGN.get(sid)
        if d is None:
            continue
        for k, v in upd.items():
            d[k] = dict(d.get(k, {}), **v) if isinstance(v, dict) else v
