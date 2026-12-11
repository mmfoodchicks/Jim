"""
Quiet Rift: Enigma -- creature plug-in: heavy and herd walkers (group C3).

Loaded by qr_build_photoreal_creatures.py through register(K). Body plans
follow the Visual World & Ecology Bible v1.5 fauna table and
PLANET_MATERIALS_SCIENCE.md section 7 (one signature material cue per
species; bodies stay matte, the cue gets the S2/S3 shine):

  ANI_PILLARBACK_HAULER (+ elite ANI_PILLARBACK_TITAN)
      Tall, pillar-legged quadruped, neck carried high. A dorsal row of
      stacked vertebral columns (basalt-dark mineralised drums, waisted
      like real centra, irregular like columnar-jointed rock, faint
      mineral glints, opal core on the worn tops) whose lateral fossae hold milky opal
      nodules -- pneumatic-vertebra anatomy (sauropod pleurocoels) filled
      the way opal fills vesicles in basalt. Lean frame, mostly hollow
      mineral column: why it yields only 95 kg of meat.
      Titan: taller stacks (more, larger drums) and amber biotic glow in
      the cavities; the base animal has no glow.
  ANI_VAULTBACK_DRAY (+ elite ANI_VAULTBACK_DRAY_BASTION)
      Massive oval body on four stump legs plus two rear brace-limbs
      (kick-stands that plant at rest and fold when walking). A CONCAVE
      dorsal vault pressed into the back between raised rims, crossed by
      five ceramic harness ribs whose ends hook down over the rims. Flank
      skin layered like tyre tread; magnetite flecks (iron-ground
      animal); breath vents.
      Bastion: deeper vault, heavy hide armour-fold ridges girdling the
      shoulders and haunches, thicker tread, broader stance.
  ANI_TETHERBACK_PACKGRAZER
      Massive, calm, flat-backed oval on stocky legs. Four CONVEX
      transverse hide ridges across the back, each studded with five
      ceramic knuckles (larger at the ends) a load can be lashed between.
  ANI_SHARDBACK_GRAZER
      Low-slung hexapod under seven imbricate bands (each anterior band
      overlaps the next, pangolin fashion), every band a row of rounded
      bone-white ceramic scutes with dark joint tissue in the seams: a
      moving armoured stone. Tri-lobed scraping mouth under the shield.
  ANI_MILKBLADDER_HERDLING
      Low six-limbed crawler (knees out, feet wide) with a pendulous pale
      ventral milk sac (lipid-protein gel behind a smooth membrane) on
      its own swinging bone; blunt grazing face with a hard scraping lip.
  ANI_SILT_STRIDER
      Tripod on three Z-folded spring limbs with webbed marsh feet;
      rayed, cambered lateral and caudal stabiliser fins; a teal GAS sac under the body
      (haemocyanin-laced walls) on its own bone.

Everything is in metres. Only data for these ids (and their elites) is
touched in K.DESIGN.
"""

import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

P = None   # qr_pbr_pipeline, bound in register()
R = None   # qr_rift_materials, bound in register()
_CUR = [""]   # species id of the plan being built


# ─── Proportion overrides ────────────────────────────────────────────
# Canon proportions for these species (also written to K.DESIGN in
# register()). Applied here too because the core computes p before it
# loads plug-ins, so the first species of a batch would miss them.
_OVER = {
    "ANI_VAULTBACK_DRAY": dict(leg_h=1.0, H=2.8),          # four thick STUMP legs
    "ANI_SHARDBACK_GRAZER": dict(leg_h=0.24),              # low-slung armoured stones
    "ANI_MILKBLADDER_HERDLING": dict(leg_h=0.27, H=0.76),  # a crawler, clearance for the sac
    "ANI_TETHERBACK_PACKGRAZER": dict(leg_h=0.72),         # massive calm oval
}


def _dims(sid, p):
    for base, o in _OVER.items():
        if sid == base or sid.startswith(base + "_"):
            return dict(p, **o)
    return p


# ─── Body with negative (carving) ellipsoids ─────────────────────────

_CLS = {}


def _build_hollow(B, name, target_tris, lump, lump_scale):
    """K.Body.build_mesh plus negative ellipsoids (same steps, same
    smoothing / lump / decimation, so the skin matches the stock bodies)."""
    mb = bpy.data.metaballs.new(name)
    mb.resolution = B.res
    mb.render_resolution = B.res
    mb.threshold = 0.6
    ob = bpy.data.objects.new(name, mb)
    bpy.context.collection.objects.link(ob)
    for t, co, r, size, quat in B.elems:
        e = mb.elements.new(type=t)
        e.co = co
        e.radius = r
        e.stiffness = 2.0
        if size:
            e.size_x, e.size_y, e.size_z = size
        if quat is not None:
            e.rotation = quat
    for co, size, quat in B.hollows:
        e = mb.elements.new(type='ELLIPSOID')
        e.co = co
        e.radius = 1.0
        e.stiffness = 2.0
        e.size_x, e.size_y, e.size_z = size
        if quat is not None:
            e.rotation = quat
        e.use_negative = True
    bpy.context.view_layer.update()
    for o in bpy.context.scene.objects:
        o.select_set(False)
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.convert(target='MESH')
    body = bpy.context.active_object
    body.name = name
    for (cx, cy, ax, ay, depth, zmin, zfade) in B.dents:
        # press a smooth dish into the upper skin: (1-u)^1.6 falloff in
        # plan, faded in over zfade above zmin so flanks never tear
        for v in body.data.vertices:
            c = v.co
            if c.z <= zmin:
                continue
            u = ((c.x - cx) / ax) ** 2 + ((c.y - cy) / ay) ** 2
            if u >= 1.0:
                continue
            t = min(1.0, (c.z - zmin) / zfade)
            c.z -= depth * (1.0 - u) ** 1.6 * t * t * (3.0 - 2.0 * t)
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
    for v in body.data.vertices:      # load-bearing soles flatten on the ground
        if v.co.z < 0.0:
            v.co.z = 0.0
    for p_ in body.data.polygons:
        p_.use_smooth = True
    return body


def _body(K, res):
    cls = _CLS.get(id(K))
    if cls is None:
        class HBody(K.Body):
            """K.Body + hollow(): negative ellipsoids that carve smooth
            depressions (the Dray's dorsal vault)."""

            def __init__(self, res_):
                K.Body.__init__(self, res_)
                self.hollows = []
                self.dents = []

            def hollow(self, co, semi, quat=None):
                self.hollows.append((Vector(co), tuple(s / 0.573 for s in semi), quat))

            def dent(self, cx, cy, ax, ay, depth, zmin, zfade):
                self.dents.append((cx, cy, ax, ay, depth, zmin, zfade))

            def build_mesh(self, name, target_tris, lump=0.0, lump_scale=1.0):
                return _build_hollow(self, name, target_tris, lump, lump_scale)

        cls = _CLS[id(K)] = HBody
    return cls(res)


# ─── Surface probe: place hard parts exactly on the skin ─────────────

def _probe(B):
    """Polygonise the elements added so far (torso only, by call order)
    and return a BVH of that surface. Same smoothing as the final skin;
    no lump / decimation."""
    ob = B.build_mesh("QRProbeC3", 1 << 30)
    me = ob.data
    vs = [v.co.copy() for v in me.vertices]
    fs = [tuple(pl.vertices) for pl in me.polygons]
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.meshes.remove(me)
    return BVHTree.FromPolygons(vs, fs)


def _ray(bvh, origin, direction, far=60.0):
    d = Vector(direction).normalized()
    loc, nrm, _i, _d = bvh.ray_cast(Vector(origin), d, far)
    if loc is None:
        return None, None
    nrm = nrm.normalized()
    if nrm.dot(d) > 0:
        nrm = -nrm
    return loc, nrm


def _down(bvh, x, y):
    return _ray(bvh, (x, y, 40.0), (0, 0, -1), 80.0)


def _inward(bvh, x, z, side):
    return _ray(bvh, (x, side * 30.0, z), (0, -side, 0), 60.0)


def _radial(bvh, x, cy, cz, ang, reach=10.0):
    d = Vector((0.0, math.sin(ang), math.cos(ang)))
    return _ray(bvh, Vector((x, cy, cz)) + d * reach, -d, reach * 2)


# ─── Skeleton helpers ────────────────────────────────────────────────

def _spine(B, xr, xf, z_r, z_m, z_f, rz):
    """pelvis -> spine_01 -> spine_02 along the torso centre line."""
    zm1 = z_m + (z_f - z_m) * 0.55
    B.bone("pelvis", (xr * 0.6, 0, z_r), (0.0, 0, z_m), "root", rz * 0.95)
    B.bone("spine_01", (0.0, 0, z_m), (xf * 0.55, 0, zm1), "pelvis", rz)
    B.bone("spine_02", (xf * 0.55, 0, zm1), (xf, 0, z_f), "spine_01", rz * 0.95)


def _sbone(x, xf):
    return "pelvis" if x < 0 else ("spine_01" if x < xf * 0.55 else "spine_02")


def _leg(B, i, joints, radii, parent, side, front, splay=False, bend=None, pad=None):
    """Three-bone leg (metaball tubes + bones). joints = hip, knee, ankle,
    toe (toe on the ground). Same dict shape as plan_walker's legs."""
    names = [f"leg_{i:02d}_{c}" for c in "abc"]
    js = [Vector(j) for j in joints]
    toe = js[3].copy()
    js[3] = toe + Vector((0, 0, radii[3] * 1.05))
    for k in range(3):
        B.tube(js[k], js[k + 1], radii[k], radii[k + 1])
        B.bone(names[k], js[k], js[k + 1], parent if k == 0 else names[k - 1], radii[k], radii[k + 1])
    if pad:
        sx, sy, sz = pad
        B.ellipsoid((toe.x + radii[3] * 0.1, toe.y, sz * 1.2), (sx, sy, sz))
    lg = dict(names=names, side=side, front=front, x=js[0].x, splay=splay, toe=js[3], r=radii[3], r0=radii[0])
    if bend:
        lg["bend"] = bend
    return lg


def _head(B, K, mats, n0, hb, rh, kind, rn0, parent="spine_02", lip=False):
    """Neck tube + a SHORT, broad head whose whole front is one flat
    sensor plate grown on the skin (no muzzle, no snout, no eyes): the
    stock face_parts disc on a long rounded head read as a pig snout.
    kind: 'blunt' (broad grazer / hauler face) | 'plate' | 'trilobe'
    (Shardback's tri-lobed scraping mouth under the plate). lip: a hard
    ceramic scraping lip (Milkbladder)."""
    B.tube(n0, hb, rn0, rh * 0.82)
    if kind == "blunt":
        # short head whose face block FLARES wider and deeper than the neck
        # (a shovel / hammer face): a tube ending in a disc reads as a snout
        # The face block sits LOW under an overhanging brow and the shield
        # faces forward-DOWN (a wedge / shovel face): a vertical disc on the
        # end of a round head read as a pig's nose from three-quarter view.
        masses = [((rh * 0.05, 0, rh * 0.12), (rh * 0.85, rh * 1.0, rh * 0.74)),        # cranium
                  ((rh * 0.5, 0, -rh * 0.3), (rh * 0.42, rh * 1.35, rh * 0.76)),        # low flared face block
                  ((rh * 0.48, 0, rh * 0.46), (rh * 0.38, rh * 1.25, rh * 0.26))]       # overhanging brow shelf
        plate = ((rh * 0.38, 0, -rh * 0.22), (1.0, 0.0, -0.55), math.radians(64), math.radians(80))
    else:
        masses = [((rh * 0.2, 0, 0), (rh * 0.85, rh * 0.75, rh * 0.68)),
                  ((rh * 0.6, 0, -rh * 0.1), (rh * 0.34, rh * 0.98, rh * 0.74))]
        plate = ((rh * 0.5, 0, -rh * 0.06), (1.0, 0.0, -0.28), math.radians(58), math.radians(76))
    for off, semi in masses:
        B.ellipsoid(hb + Vector(off), semi)
    hn = hb + Vector((rh * 1.5, 0, -rh * 0.35))
    B.bone("neck", n0, hb, parent, rn0, rh * 0.85)
    B.bone("head", hb, hn, "neck", rh, rh * 0.5)
    _face_plate(B, K, mats, hb, rh, kind, masses, plate, lip)
    return hn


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


def _face_mat(K, mats):
    """Sensor shield (S1-S2): a horn-dark, desaturated version of the hide.
    A pale disc on a protruding head reads as a pig's nose; a dark
    keratinous shield reads as an armoured face."""
    sid = _CUR[0]
    base = K.ELITES[sid]["base"] if sid in K.ELITES else sid
    d = dict(K.DESIGN.get(base, {}), **(K.ELITES[sid].get("design", {}) if sid in K.ELITES else {}))
    back = d.get("back") or (0.4, 0.37, 0.33)
    g = sum(back) / 3.0
    tint = tuple(max(0.05, (c * 0.4 + g * 0.6) * 0.72) for c in back)
    return R.ceramic_plate("C3Face_" + sid, tint, grime=(0.1, 0.09, 0.08), rough=0.5, coat=(0.3, 0.25))


def _face_plate(B, K, mats, hb, rh, kind, masses, plate, lip):
    """The whole front of the head is ONE sensor shield grown on the skin:
    a spherical-cap projection from inside the face block, so the plate
    wraps the front and cheeks like an armadillo's head shield (thick in
    the middle, feathered rim, sunk a little into the skin). Long lateral
    slit nostrils sit low behind the rim (never at eye height), and the
    mouth is underneath: a slit, a ceramic scraping lip, or the tri-lobed
    scraper."""
    # probe the WHOLE body so far (neck tube + torso included): the neck's
    # metaball field swells the back of the head, and a head-only probe
    # let that skin poke through the shield rim in patches
    bvh = _probe(B)
    c0, nrm, th_v, th_l = plate
    c0 = hb + Vector(c0)
    n = Vector(nrm).normalized()
    up = Vector((0, 0, 1)) - n * n.z
    up.normalize()
    side = n.cross(up).normalized()
    far = rh * 4.0

    def surf(theta, phi):
        ax = (up * math.cos(phi) + side * math.sin(phi))
        d = (n * math.cos(theta) + ax * math.sin(theta)).normalized()
        hit, hn_ = _ray(bvh, c0 + d * far, -d, far * 1.5)
        if hit is None:
            hit, hn_ = c0 + d * rh, d
        return hit, hn_

    rings, segs, thick = 7, 32, rh * 0.075
    face_m = _face_mat(K, mats)
    bm = bmesh.new()
    top, bot = [], []
    for i in range(rings + 1):
        t = i / rings
        rt, rb = [], []
        for j in range(1 if i == 0 else segs):
            phi = math.tau * j / segs
            tmax = 1.0 / math.sqrt((math.cos(phi) / th_v) ** 2 + (math.sin(phi) / th_l) ** 2)
            hit, hn_ = surf(t * tmax, phi)
            h = thick * (1.0 - 0.5 * t ** 3)
            rt.append(bm.verts.new(hit + hn_ * h))
            rb.append(bm.verts.new(hit - hn_ * rh * 0.025))
        top.append(rt)
        bot.append(rb)
    for lay, flip in ((top, False), (bot, True)):
        for j in range(segs):
            fc = (lay[0][0], lay[1][j], lay[1][(j + 1) % segs])
            bm.faces.new(fc[::-1] if flip else fc)
        for i in range(1, rings):
            for j in range(segs):
                k = (j + 1) % segs
                fc = (lay[i][j], lay[i + 1][j], lay[i + 1][k], lay[i][k])
                bm.faces.new(fc[::-1] if flip else fc)
    for j in range(segs):
        k = (j + 1) % segs
        bm.faces.new((top[rings][j], bot[rings][j], bot[rings][k], top[rings][k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    po = P.mesh_object("faceplate", bm)
    P.shade_smooth_auto(po, 50)
    P.assign(po, face_m)
    B.part(po, "head")
    # long lateral slit nostrils, low on the cheeks just behind the rim
    for sd in (1, -1):
        phi = sd * math.radians(118)
        tmax = 1.0 / math.sqrt((math.cos(phi) / th_v) ** 2 + (math.sin(phi) / th_l) ** 2)
        hit, hn_ = surf(tmax * 1.12, phi)
        B.part(_slit(K, bvh, hit, hn_, (0.5, 0.0, 1.0), (rh * 0.03, rh * 0.03, rh * 0.2), mats["slit"]), "head")
    lo, _hn = _ray(bvh, c0 + Vector((rh * 0.15, 0, -far)), (0, 0, 1), far * 1.5)
    m = (lo if lo is not None else c0 + Vector((rh * 0.15, 0, -rh * 0.7))) + Vector((0, 0, rh * 0.02))
    if kind == "trilobe":       # tri-lobed scraping mouth under the plate
        for ang in (90, 210, 330):
            r = math.radians(ang)
            B.part(K._blob(m + Vector((0, math.cos(r) * rh * 0.2, math.sin(r) * rh * 0.12 - rh * 0.04)),
                           (rh * 0.15, rh * 0.14, rh * 0.11), face_m), "head")
        B.part(K._blob(m + Vector((rh * 0.04, 0, -rh * 0.04)), (rh * 0.09, rh * 0.09, rh * 0.08), mats["slit"]),
               "head")
    else:
        B.part(K._blob(m, (rh * 0.12, rh * 0.46, rh * 0.03), mats["slit"]), "head")
        if lip:                 # hard ceramic scraping lip
            B.part(K._blob(m + Vector((rh * 0.06, 0, -rh * 0.05)), (rh * 0.12, rh * 0.5, rh * 0.055),
                           face_m), "head")


def _tail(B, t0, length, r0, droop=0.3, parent="pelvis"):
    t0 = Vector(t0)
    pts = [t0 + Vector((-length * k / 3, 0, -length * droop * (k / 3) ** 1.5)) for k in range(4)]
    rr = [r0, r0 * 0.66, r0 * 0.4, r0 * 0.16]
    for k in range(3):
        B.tube(pts[k], pts[k + 1], rr[k], rr[k + 1])
        B.bone(f"tail_{k + 1:02d}", pts[k], pts[k + 1], parent if k == 0 else f"tail_{k:02d}", rr[k], rr[k + 1])
    return pts


# ─── Hard-part builders ──────────────────────────────────────────────

def _ico(pos, rad, rnd, mat, squash=(1.0, 1.0, 1.0), sub=1):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    for v in bm.verts:
        k = rad * rnd.uniform(0.9, 1.1)
        v.co = Vector((v.co.x * squash[0] * k, v.co.y * squash[1] * k, v.co.z * squash[2] * k)) + Vector(pos)
    o = P.mesh_object("nodule", bm)
    P.shade_smooth_auto(o, 75)
    P.assign(o, mat)
    return o


def _hex_drum(r, h, bev=0.1, pockets=(), depth=0.42, margin=0.15, rnd=None):
    """Hexagonal vertebral drum (axis +Z, base at z=0). pockets: +1 / -1
    open a lateral fossa in the +Y / -Y face. Returns (obj, fossae) with
    fossae = [(floor_centre, outward_normal)] in drum space. Plain drums
    are waisted like a real vertebral centrum (flared articular rims);
    rnd makes the polygon irregular, as columnar-jointed rock is."""
    if pockets:
        prof = [(0.0, 0.0), (0.0, r * 0.84), (h * bev, r), (h * (1 - bev), r), (h, r * 0.84), (h, 0.0)]
    else:
        prof = [(0.0, 0.0), (0.0, r * 0.8), (h * 0.13, r * 0.99), (h * 0.5, r * 0.88), (h * 0.87, r * 0.99),
                (h, r * 0.8), (h, 0.0)]
    o = P.lathe("drum", prof, 6, axis='Z')
    if rnd is not None:
        sx, sy = rnd.uniform(0.9, 1.08), rnd.uniform(0.9, 1.08)
        jit = {}
        for v in o.data.vertices:
            key = (round(v.co.x, 5), round(v.co.y, 5))
            if key not in jit:
                jit[key] = rnd.uniform(0.95, 1.05)
            v.co.x *= sx * jit[key]
            v.co.y *= sy * jit[key]
    fossae = []
    if pockets:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.normal_update()
        targets = []
        for fc in bm.faces:
            n = fc.normal
            for sd in pockets:
                if abs(n.z) < 0.05 and n.y * sd > 0.95:
                    targets.append(fc)
        for fc in targets:
            nn = fc.normal.copy()
            bmesh.ops.inset_individual(bm, faces=[fc], thickness=r * margin, depth=-r * depth, use_even_offset=True)
            fossae.append((fc.calc_center_median(), nn))
        bm.to_mesh(o.data)
        bm.free()
    return o, fossae


def _column(M, r, h, rnd, col_mat, joint_mat, core_mat, nod_mat=None, cavities=0, pitch=1.05):
    """A stack of hexagonal drums (the 'stacked column-like vertebrae'),
    darker intervertebral joints between them, an opal core showing on
    the worn top, and -- for cavity columns -- lateral fossae holding
    opal nodules. M places the column base (axis +Z). Returns objects."""
    n = max(2, int(round(h / (r * pitch))))
    gap = 0.11
    weights = [1.0] * n
    pockets = set()
    if cavities:
        pockets.add(max(0, n - 2))
        if cavities > 1 and n >= 5:
            pockets.add(n - 4)
    for k in pockets:
        weights[k] = 1.45            # fossa drums are taller
    unit = h / sum(weights)
    drums, joints, nods = [], [], []
    z = 0.0
    for k in range(n):
        dh = unit * weights[k]
        rk = r * (1.0 - 0.16 * k / max(1, n - 1)) * rnd.uniform(0.95, 1.04)
        hk = dh * (1 - gap)
        o, fos = _hex_drum(rk, hk, pockets=(1, -1) if k in pockets else (),
                           rnd=None if k in pockets else rnd)
        T = M @ Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.radians(rnd.uniform(-8, 8)), 4, 'Z')
        o.data.transform(T)
        drums.append(o)
        rot3 = T.to_3x3()
        for c, nn in fos:
            nw = (rot3 @ nn).normalized()
            cw = T @ c
            t1 = nw.cross(Vector((0, 0, 1)))
            t1 = t1.normalized() if t1.length > 1e-4 else Vector((1, 0, 0))
            t2 = nw.cross(t1).normalized()
            for q in range(rnd.choice((2, 3))):
                rad = rk * rnd.uniform(0.15, 0.21)
                pos = cw + nw * rad * 0.7 + t1 * rnd.uniform(-0.2, 0.2) * rk + t2 * rnd.uniform(-0.12, 0.12) * hk
                nods.append(_ico(pos, rad, rnd, nod_mat, squash=(1.0, 0.85, 1.0)))
        if k < n - 1:
            jh = dh * gap + unit * 0.06
            j = P.lathe("joint", [(0.0, 0.0), (0.0, rk * 0.8), (jh, rk * 0.78), (jh, 0.0)], 6, axis='Z')
            j.data.transform(M @ Matrix.Translation((0, 0, z + hk - unit * 0.03)) @
                             Matrix.Rotation(math.radians(30), 4, 'Z'))
            joints.append(j)
        z += dh
    # worn top: the opal core of the vertebra shows through
    # (an irregular, worn, slightly sunken patch: a regular hex disc on a hex
    # drum reads as a machined bolt head)
    cap = P.lathe("core", [(0.0, 0.0), (0.0, r * 0.4), (r * 0.04, r * 0.37), (r * 0.07, r * 0.2), (r * 0.075, 0.0)],
                  11, axis='Z')
    jit = {}
    for v in cap.data.vertices:
        if abs(v.co.x) + abs(v.co.y) < 1e-6:
            continue
        key = round(math.atan2(v.co.y, v.co.x), 3)
        if key not in jit:
            jit[key] = rnd.uniform(0.72, 1.12)
        v.co.x *= jit[key]
        v.co.y *= jit[key]
    cap.data.transform(M @ Matrix.Translation((0, 0, z - unit * gap - r * 0.06)) @
                       Matrix.Rotation(rnd.uniform(0, math.tau), 4, 'Z'))
    out = []
    dj = P.join(drums, "col_drums")
    P.shade_smooth_auto(dj, 64)        # hex facets soften: weathered rock, not machined
    P.assign(dj, col_mat)
    out.append(dj)
    if joints:
        jj = P.join(joints, "col_joints")
        P.shade_smooth_auto(jj, 40)
        P.assign(jj, joint_mat)
        out.append(jj)
    P.shade_smooth_auto(cap, 40)
    P.assign(cap, core_mat)
    out.append(cap)
    if nods:
        nj = P.join(nods, "col_nodules")
        out.append(nj)
    return out


def _shell_plate(name, bvh, cy, cz, x_front, x_rear, a0, a1, nu, nv, gap, lift, t0, flare=0.0,
                 rnd=None, jitter=0.0, crown=0.5, taper=0.0):
    """Thick arched plate on the torso surface between x_front..x_rear and
    polar angles a0..a1 (radians from +Z toward +Y about the axis
    (y=cy, z=cz)). Bottom face sits gap off the skin at the front edge and
    `lift` higher at the rear edge (imbricate overlap). Edges chamfered,
    rim lightly chipped."""
    top, bot = [], []
    for i in range(nu):
        u = i / (nu - 1)
        rt, rb = [], []
        for j in range(nv):
            v = j / (nv - 1)
            x = x_front + (x_rear - x_front) * u * (1.0 - taper * abs(2 * v - 1) ** 2)
            a = a0 + (a1 - a0) * v
            loc, nrm = _radial(bvh, x, cy, cz, a)
            d = Vector((0.0, math.sin(a), math.cos(a)))
            if loc is None:
                loc, nrm = Vector((x, cy, cz)) + d * 0.1, d
            n = (nrm * 0.65 + d * 0.35).normalized()
            e = abs(2 * v - 1)
            off = gap + lift * u + flare * max(0.0, e - 0.7) / 0.3
            t = t0 * (1.0 - 0.35 * u) * (1.0 + crown * (1.0 - e ** 2) * (0.55 + 0.45 * math.sin(math.pi * u))) \
                * (0.65 + 0.35 * (1 - e ** 6))
            border = i in (0, nu - 1) or j in (0, nv - 1)
            if border:
                if rnd is not None and jitter:
                    off += rnd.uniform(-0.5, 0.5) * jitter * t
                rb.append(loc + n * (off + t * 0.12))
                rt.append(loc + n * (off + t * 0.8))
            else:
                rb.append(loc + n * off)
                rt.append(loc + n * (off + t))
        top.append(rt)
        bot.append(rb)
    bm = bmesh.new()
    T = [[bm.verts.new(c) for c in row] for row in top]
    Bv = [[bm.verts.new(c) for c in row] for row in bot]
    for i in range(nu - 1):
        for j in range(nv - 1):
            bm.faces.new((T[i][j], T[i + 1][j], T[i + 1][j + 1], T[i][j + 1]))
            bm.faces.new((Bv[i][j], Bv[i][j + 1], Bv[i + 1][j + 1], Bv[i + 1][j]))
    ring = ([(0, j) for j in range(nv)] + [(i, nv - 1) for i in range(1, nu)] +
            [(nu - 1, j) for j in range(nv - 2, -1, -1)] + [(i, 0) for i in range(nu - 2, 0, -1)])
    for k in range(len(ring)):
        (a_i, a_j), (b_i, b_j) = ring[k], ring[(k + 1) % len(ring)]
        bm.faces.new((T[a_i][a_j], T[b_i][b_j], Bv[b_i][b_j], Bv[a_i][a_j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object(name, bm)
    P.shade_smooth_auto(o, 48)
    return o


def _band(bvh, side, xs, z, bh, lip, thick):
    """Samples for one tread / fold band on a flank: per x, the embedded
    top edge T, the lifted lower lip O and its inner edge I. The lip
    tapers to nothing at both ends so the band melts into the skin."""
    rows = []
    n = len(xs)
    for i, x in enumerate(xs):
        pt, nt = _inward(bvh, x, z + bh * 0.5, side)
        pb, nb = _inward(bvh, x, z - bh * 0.5, side)
        if pt is None or pb is None:
            continue
        w = math.sin(math.pi * (i + 0.5) / n) ** 0.5
        o = pb + nb * lip * w
        rows.append((x, pt - nt * thick * 0.7, o, o - nb * thick))
    return rows


def _strip(name, rows, mat):
    bm = bmesh.new()
    vt = [(bm.verts.new(t), bm.verts.new(o), bm.verts.new(i)) for _x, t, o, i in rows]
    for (t0, o0, i0), (t1, o1, i1) in zip(vt, vt[1:]):
        bm.faces.new((t0, t1, o1, o0))
        bm.faces.new((o0, o1, i1, i0))
        bm.faces.new((i0, i1, t1, t0))
    bm.faces.new(vt[0])
    bm.faces.new(vt[-1][::-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = P.mesh_object(name, bm)
    P.shade_smooth_auto(o, 40)
    P.assign(o, mat)
    return o


def _bands_on_bones(B, bvh, side, xs, z, bh, lip, thick, mat, xf, tag):
    """One band per flank, split where it crosses a spine-bone boundary
    (each piece rides its own bone rigidly; pieces share an end sample)."""
    rows = _band(bvh, side, xs, z, bh, lip, thick)
    groups = []
    for r in rows:
        b = _sbone(r[0], xf)
        if groups and groups[-1][0] == b:
            groups[-1][1].append(r)
        else:
            if groups:
                groups[-1][1].append(r)       # overlap one sample: no gap
            groups.append((b, [r]))
    for k, (b, g) in enumerate(groups):
        if len(g) >= 2:
            B.part(_strip(f"{tag}_{k}", g, mat), b)


def _cleat(K, base, axis, h, rb, mat, sides=12):
    """Waisted bollard knuckle (rope lashes round the waist)."""
    prof = [(0.0, 0.0), (0.0, rb), (h * 0.22, rb * 0.84), (h * 0.42, rb * 0.58), (h * 0.62, rb * 0.58),
            (h * 0.8, rb * 0.94), (h * 0.94, rb * 0.8), (h, 0.0)]
    o = P.lathe("cleat", prof, sides, axis='Z')
    K._orient(o, base, axis)
    P.shade_smooth_auto(o, 50)
    P.assign(o, mat)
    return o


def _fan(c0, c1, smax, scallops=4, skew=0.35, npts=28):
    """Fin outline: straight root chord c0..c1 at span 0, a rounded outer
    edge peaking at `skew` along the chord, scalloped between rays."""
    pts = [(c0, 0.0)]
    for k in range(1, npts):
        t = k / npts
        base = math.sin(math.pi * min(1.0, t / (2 * skew)) * 0.5) if t < skew else \
            math.cos(0.5 * math.pi * (t - skew) / (1 - skew)) ** 0.8
        sc_ = 1.0 - 0.07 * abs(math.sin(math.pi * scallops * t)) ** 0.5
        pts.append((c0 + (c1 - c0) * t, smax * max(0.05, base) * sc_))
    pts.append((c1, 0.0))
    return pts


def _fin(name, outline, root, span_dir, along, thick, mat, camber=0.0, rays=0, ray_mat=None):
    """Thin membrane fin. outline: (chord, span) points; chord runs along
    `along`, span along `span_dir`; thickness tapers toward the tip.
    camber bows the membrane (a real fin is never a flat card); rays adds
    stiffening fin rays (thin skin-covered rods) from root to rim.
    Returns the fin, or [fin, rays] when rays are asked for."""
    smax = max(s for _c, s in outline)
    cmin, cmax = min(c for c, _s in outline), max(c for c, _s in outline)
    o = P.profile_slab(name, outline, lambda x, z: max(thick * (1.0 - 0.8 * max(0.0, z) / smax), 0.0015), cuts=4)

    def bow(c, z):
        return camber * math.sin(math.pi * (c - cmin) / (cmax - cmin)) * max(0.0, z) / smax

    if camber:
        for v in o.data.vertices:
            v.co.y += bow(v.co.x, v.co.z)
    sd, al = Vector(span_dir).normalized(), Vector(along).normalized()
    nrm = al.cross(sd).normalized()
    al = sd.cross(nrm).normalized()
    # slab axes: X = chord, Y = thickness, Z = span
    m = Matrix((al, nrm, sd)).transposed().to_4x4()
    T = Matrix.Translation(Vector(root)) @ m
    o.data.transform(T)
    P.shade_smooth_auto(o, 50)
    P.assign(o, mat)
    if not rays:
        return o
    out = [o]
    poly = list(outline) + [outline[0]]
    for k in range(rays):
        c = cmin + (cmax - cmin) * (0.15 + 0.7 * k / max(1, rays - 1))
        top = 0.0
        for (c0, s0), (c1, s1) in zip(poly, poly[1:]):
            if (c0 - c) * (c1 - c) <= 0 and c0 != c1:
                top = max(top, s0 + (s1 - s0) * (c - c0) / (c1 - c0))
        if top <= 0.0:
            continue
        pts = []
        for q in range(5):
            z = top * 0.92 * q / 4
            cc = c - 0.12 * z
            pts.append(T @ Vector((cc, bow(cc, z), z)))
        r = P.tube_path(f"{name}_ray", pts, thick * 0.9, 6, radii=[thick * 1.1, thick * 0.95, thick * 0.8,
                                                                    thick * 0.6, thick * 0.4])
        P.shade_smooth_auto(r, 50)
        P.assign(r, ray_mat or mat)
        out.append(r)
    return [out[0], P.join(out[1:], name + "_rays")] if len(out) > 1 else out[0]


# ─── Animation ───────────────────────────────────────────────────────

def _gait(arm, info, p, K, name, cycle, run):
    """Stock anim_walker with knobs for heavy animals: stride scale,
    damped spine sway, bob count / size, per-leg bend signs
    (lg['bend'] = (thigh, shank, foot, push))."""
    K._new_action(arm, name, cycle + 1)
    legs = info["legs"]
    ph = K._phases(legs, run)
    duty = 0.45 if run else 0.62
    A = (0.42 if run else 0.3) * info.get("stride", 1.0)
    Bk = 1.0 if run else 0.75
    sp = info.get("spine", 1.0)
    nb = info.get("bobs", 2)
    bob = (0.035 if run else 0.015) * (p["H"] - p.get("leg_h", 0)) * info.get("bob", 1.0)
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
                K._k(arm, a, fr, rot=(swing * 0.9, 0, sd * info.get("splay_step", 0.5) * bend))
                K._k(arm, b, fr, rot=(0, 0, sd * 0.3 * bend))
                K._k(arm, c, fr, rot=(0, 0, sd * 0.2 * bend))
            else:
                sa, sb, sc, spp = lg.get("bend") or ((0.0, 0.25, -1.3, -0.35) if lg["front"] else
                                                      (0.0, -0.7, 1.1, 0.3))
                k = 1.0 if lg["front"] else 0.9
                K._k(arm, a, fr, rot=(swing * k + sa * bend, 0, 0))
                K._k(arm, b, fr, rot=(sb * bend, 0, 0))
                K._k(arm, c, fr, rot=(sc * bend + spp * push, 0, 0))
        t = 2 * math.pi * u
        K._k(arm, "pelvis", fr, loc=(0, 0, -abs(math.cos(t * nb / 2)) * bob + bob * 0.5),
             rot=(0, math.sin(t) * (0.05 if run else 0.025) * sp, 0))
        K._k(arm, "spine_01", fr, rot=(math.sin(2 * t) * (0.04 if run else 0.015) * sp, 0, math.sin(t) * 0.03 * sp))
        K._k(arm, "spine_02", fr, rot=(-math.sin(2 * t) * (0.03 if run else 0.01) * sp, 0, -math.sin(t) * 0.02 * sp))
        K._k(arm, "neck", fr, rot=(math.sin(2 * t + 0.6) * (0.06 if run else 0.03), 0, 0))
        K._k(arm, "head", fr, rot=(-math.sin(2 * t + 0.6) * (0.05 if run else 0.025), 0, math.sin(t) * 0.03))
        for kk, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            K._k(arm, tb, fr, rot=(math.sin(2 * t - kk * 0.8) * 0.06, 0,
                                   math.sin(t - kk * 0.9) * (0.18 if run else 0.12)))


def _death(arm, info, p, K):
    """Collapse: front buckles first (nose dips), the body drops and rolls
    `roll` rad onto its right flank (lowest point lands on the ground),
    legs rise toward the up side so none sink in, head and neck slump
    to the ground. Holds the pose from frame 28 to 41."""
    K._new_action(arm, "A_Death", 41)
    bz, ry, rz = info["body_z"], info["ry"], info["rz"]
    roll = info.get("roll", 1.3)
    rest = math.hypot(ry * math.sin(roll), rz * math.cos(roll)) + info.get("rest_pad", 0.0)
    drop = max(0.0, bz - rest)
    lift = max(0.0, math.pi / 2 - roll) + info.get("leg_lift", 0.25)
    keys = [(1, 0.0), (4, 0.02), (7, 0.08), (10, 0.17), (13, 0.29), (16, 0.43), (19, 0.6), (22, 0.76),
            (25, 0.9), (28, 1.0), (33, 0.985), (41, 1.0)]
    pel = {}
    for fr, s in keys:
        pitch = -info.get("pitch", 0.14) * math.sin(math.pi * min(1.0, s * 1.25))
        pel[fr] = ((pitch, roll * s, 0), -drop * s)
        K._k(arm, "pelvis", fr, rot=pel[fr][0], loc=(0, 0, pel[fr][1]))
        K._k(arm, "spine_01", fr, rot=(0, 0.06 * s, -0.03 * s))
        K._k(arm, "neck", fr, rot=(-info.get("neck_drop", 0.35) * s, 0, -info.get("neck_side", 0.3) * s))
        K._k(arm, "head", fr, rot=(-0.3 * s, 0, -0.2 * s))
        K._k(arm, "jaw", fr, rot=(-0.25 * s, 0, 0))
        for lg in info["legs"]:
            a, b, c = lg["names"]
            sd = 1.0 if lg["side"] >= 0 else -1.0
            if lg["splay"] and roll < 0.6:      # settles flat: legs splay out
                sl = info.get("splay_lift", 0.6)
                K._k(arm, a, fr, rot=(0, 0, sd * sl * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.3 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.25 * s))
            elif lg["splay"]:                   # on its side: legs fold up
                K._k(arm, a, fr, rot=(0, 0, info.get("splay_lift", 0.45) * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.5 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.3 * s))
            else:
                k = 1.0 if lg["front"] else -1.0
                buck = math.sin(math.pi * min(1.0, s * 1.6)) * 0.35 if lg["front"] else 0.0
                K._k(arm, a, fr, rot=(0.22 * k * s - buck, 0, lift * s))
                K._k(arm, b, fr, rot=(-0.45 * k * s + buck * 1.6, 0, 0))
                K._k(arm, c, fr, rot=(-0.3 * k * s, 0, 0))
        for kk, tb in enumerate(("tail_01", "tail_02", "tail_03")):
            K._k(arm, tb, fr, rot=(-0.12 * s, 0, -0.12 * s))
    return pel


def _ground_pass(arm, info, K, pel):
    """Evaluate each death key and raise the pelvis by however far the
    lowest foot / head / tail tip has gone below the ground, so a
    rolling body never drives its legs through the terrain."""
    pb = arm.pose.bones
    probes = [(lg["names"][2], lg["r"] * 1.05) for lg in info["legs"]]
    probes += [(lg["names"][k], lg["r"] * f) for lg in info["legs"] for k, f in ((0, 1.3), (1, 1.15))]
    probes += [(n, b.get("r", 0.05)) for b in info.get("braces", ()) for n in b["names"]]
    probes += [(n, 0.02) for n in info.get("fins", ())]
    probes += [(n, r) for n, r in (("tail_03", 0.02),) if n in pb]
    probes = [(n, r) for n, r in probes if n in pb]
    # the torso: a ring of rest-pose points round each spine bone, carried
    # rigidly by that bone (slightly inside the skin: a carcass settles)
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
    # the head: points just inside the underside of the cranium and face
    # block, carried by the head bone. (A sphere on the head bone's TAIL --
    # out past the face plate and below it -- floated the whole carcass:
    # the Shardback ended its death 11 cm off the ground.)
    if "head" in pb and info.get("hb") is not None:
        bl = pb["head"].bone
        inv = bl.matrix_local.inverted()
        hb, rh = Vector(info["hb"]), info.get("rh", 0.1)
        for off in ((0.1, 0.0, -0.62), (0.55, 0.0, -0.78), (0.55, 0.45, -0.62), (0.55, -0.45, -0.62)):
            ring.append(("head", inv @ (hb + Vector(off) * rh), 0.0))
    for lg in info["legs"]:            # hip and mid-thigh spheres
        n = lg["names"][0]
        if n in pb:
            bl = pb[n].bone
            inv = bl.matrix_local.inverted()
            for t in (0.0, 0.5):
                ring.append((n, inv @ bl.head_local.lerp(bl.tail_local, t),
                             max(lg["r"] * 1.35, lg.get("r0", 0.0) * info.get("hip_k", 1.12))))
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
        if fr >= 28:                       # the held pose: one constant lift
            lift = max(lift, lift_prev)
        if lift > 1e-4:
            rot, z = pel[fr]
            K._k(arm, "pelvis", fr, rot=rot, loc=(0, 0, z + lift))
        lift_prev = lift
    scn.frame_set(keep)


def _anim_std(arm, info, p, K):
    g = p.get("gait", 1.0)
    extra = info.get("extra_anim")
    K.anim_idle_walker(arm, info, p)
    if extra:
        extra(arm, info, p, K, "A_Idle", 97)
    for name, cyc, run in (("A_Walk", max(16, int(round(36 / g))), False),
                           ("A_Run", max(10, int(round(20 / g))), True)):
        _gait(arm, info, p, K, name, cyc, run)
        if extra:
            extra(arm, info, p, K, name, cyc + 1)
    pel = _death(arm, info, p, K)
    if extra:
        extra(arm, info, p, K, "A_Death", 41)
    _ground_pass(arm, info, K, pel)       # after the extras: braces / fins count


def _anim_braces(arm, info, p, K, name, frames):
    """Dray brace-limbs: planted at rest, folded up while walking / running
    (+X lifts the strut back-up, -X on the lower segment tucks the pad),
    splayed loose in death."""
    for fr in range(1, frames + 1):
        u = (fr - 1) / max(1, frames - 1)
        t = 2 * math.pi * u
        for br in info["braces"]:
            a, b = br["names"]
            ph = 0.0 if br["side"] > 0 else math.pi
            if name == "A_Idle":
                ra, rb = 0.015 * math.sin(t + ph), 0.0
            elif name == "A_Death":
                s = min(1.0, u * 1.5)
                ra, rb = 0.55 * s, -0.35 * s
            else:
                up = 0.62 if name == "A_Walk" else 0.8
                ra = up + 0.04 * math.sin(t * 2 + ph)
                rb = -0.85 if name == "A_Walk" else -1.0
            K._k(arm, a, fr, rot=(ra, 0, 0))
            K._k(arm, b, fr, rot=(rb, 0, 0))


def _anim_sac(arm, info, p, K, name, frames):
    """Sac on its own bone (near-vertical: +X swings it fore-aft, Z sways
    it sideways): lagging pendulum on each bob, sags in death. Strider
    fins flutter and fold."""
    nb = info.get("bobs", 2)
    for fr in range(1, frames + 1):
        u = (fr - 1) / max(1, frames - 1)
        t = 2 * math.pi * u
        if name == "A_Idle":
            rot = (math.sin(t) * 0.02, 0, math.sin(2 * t) * 0.015)
            fin = math.sin(2 * t) * 0.04
        elif name == "A_Death":
            s = min(1.0, u * 1.5)
            rot = (0.1 * s, 0, -0.45 * s)
            fin = None
        else:
            amp = 0.07 if name == "A_Walk" else 0.12
            rot = (math.sin(t * nb - 1.0) * amp, 0, math.sin(t - 0.6) * amp * 0.5)
            fin = math.sin(t * nb - 0.4) * (0.08 if name == "A_Walk" else 0.14)
        K._k(arm, "sac", fr, rot=rot)
        for fb in info.get("fins", ()):
            if fin is None:   # death: down-side (right) fin folds up, left one droops
                s = min(1.0, u * 1.5)
                K._k(arm, fb, fr, rot=((1.5 if fb.endswith("_r") else -0.3) * s, 0, 0))
            else:
                K._k(arm, fb, fr, rot=(fin, 0, 0))


def _elite_feats(sid, f, K):
    """Plan feats plus the elite's own feats_add. (K.species() merges an
    elite's feats_add into the design dict only, not into p['feats'], so
    without this the elite feature tags never reach the plan.)"""
    out = dict(f)
    for t in K.ELITES.get(sid, {}).get("design", {}).get("feats_add", []):
        k, _, v = t.partition(":")
        out.setdefault(k, int(v) if v else True)
    return out


# ─── Plans ───────────────────────────────────────────────────────────

def plan_pillarback(sid, p, f, mats, K):
    p = _dims(sid, p)
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    f = _elite_feats(sid, f, K)
    titan = "cavity_glow" in f
    rnd = random.Random(sid)
    B = _body(K, max(L, H) / 85.0)
    D = 0.19 * L                      # torso depth over the withers
    rz = D * 0.5
    bz = lh + rz
    ry = min(W * 0.27, rz * 1.15)
    xr, xf = -L * 0.28, L * 0.2
    slope = D * 0.14                  # hips sit lower than the withers
    # lean, deep-chested torso: a tall browser, not a barrel
    B.ellipsoid((xr * 0.78, 0, bz - slope), (L * 0.13, ry * 0.88, rz * 0.86))
    B.ellipsoid((xr * 0.2, 0, bz - slope * 0.55 - rz * 0.05), (L * 0.2, ry, rz * 0.9))
    B.ellipsoid((xf * 0.7, 0, bz + rz * 0.04), (L * 0.13, ry * 0.95, rz * 1.04))
    bvh = _probe(B)
    _spine(B, xr, xf, bz - slope * 0.9, bz - slope * 0.45, bz + rz * 0.08, rz)

    # ── dorsal vertebral columns ──
    ncol = f.get("vertebra_columns", 6)
    ncav = f.get("mineral_cavities", 5)
    prof = [0.92, 1.0, 0.9, 0.76, 0.6, 0.47, 0.38, 0.3][:ncol]
    col_max = max(H - (bz + rz), 0.12 * L) * (1.3 if titan else 1.0)
    r_col = 0.043 * L
    # basalt-dark mineralised bone, dust in the joints, faint glints
    col_mat = R.ceramic_plate("PillarCol_" + sid, (0.05, 0.047, 0.043), grime=(0.2, 0.18, 0.14), rough=0.6,
                              coat=R.S1)
    R.thin_edges(col_mat, (0.33, 0.3, 0.25), amount=0.35, lo=0.5, hi=0.6)
    R.sparkle(col_mat, cell_m=0.004, density=0.06, gloss=0.25, strength=0.18)
    nod_mat = mats["glow"] if (titan and "glow" in mats) else mats["shell"]
    x0, x1 = xf * 0.98, xr * 0.86
    for i in range(ncol):
        x = x0 + (x1 - x0) * i / max(1, ncol - 1)
        hit, _n = _down(bvh, x, 0.0)
        ztop = hit.z if hit is not None else bz + rz
        r = r_col * (0.8 + 0.2 * prof[i])
        h = col_max * prof[i]
        embed = r * 0.7
        lean = math.radians(4 + 2.5 * i + rnd.uniform(-2, 2))
        tilt = math.radians(rnd.uniform(-2.5, 2.5))
        M = (Matrix.Translation((x, 0, ztop - embed)) @ Matrix.Rotation(-lean, 4, 'Y') @
             Matrix.Rotation(tilt, 4, 'X'))
        for o in _column(M, r, h + embed, rnd, col_mat, mats["skin"], mats["shell"], nod_mat,
                         cavities=(2 if titan else 1) if i < ncav else 0, pitch=1.0 if titan else 0.95):
            B.part(o, _sbone(x, xf))
        B.ellipsoid((x, 0, ztop - r * 0.2), (r * 1.6, r * 1.45, r * 0.7))     # skin collar

    # ── legs: graviportal pillars, broad round pads ──
    legs = []
    hy = ry * 0.6
    r0 = 0.05 * L
    for i, (front, s) in enumerate(((True, 1), (True, -1), (False, 1), (False, -1))):
        if front:
            x, zh = xf * 0.72, bz - rz * 0.45
            js = [(x, s * hy, zh), (x - 0.008 * L, s * (hy + 0.012 * L), zh * 0.5),
                  (x + 0.005 * L, s * (hy + 0.02 * L), zh * 0.15), (x + 0.01 * L, s * (hy + 0.022 * L), 0.0)]
            rr = (r0, r0 * 0.8, r0 * 0.72, r0 * 0.78)
            bend = (0.0, -0.55, 0.25, -0.1)
        else:
            x, zh = xr * 0.72, bz - slope - rz * 0.4
            js = [(x, s * hy, zh), (x + 0.018 * L, s * (hy + 0.012 * L), zh * 0.55),
                  (x - 0.008 * L, s * (hy + 0.02 * L), zh * 0.15), (x, s * (hy + 0.022 * L), 0.0)]
            rr = (r0 * 1.05, r0 * 0.8, r0 * 0.72, r0 * 0.78)
            bend = (0.15, -0.6, 0.35, 0.1)
        legs.append(_leg(B, i, js, rr, "spine_02" if front else "pelvis", s, front, bend=bend,
                         pad=(rr[3] * 1.3, rr[3] * 1.2, rr[3] * 0.5)))

    # ── neck + blunt head; low cervical stubs continue the column row ──
    rh = 0.062 * L
    rn0 = rz * 0.48
    n0 = Vector((xf * 1.05, 0, bz + rz * 0.3))
    hb = Vector((xf + L * 0.27, 0, bz + rz * 1.55))      # neck carried high: a tall browser
    hn = _head(B, K, mats, n0, hb, rh, "blunt", rn0)
    for k, t in enumerate((0.22, 0.45, 0.68)):
        c = n0.lerp(hb, t)
        rn = rn0 + (rh * 0.82 - rn0) * t
        rc = r_col * 0.5
        M = Matrix.Translation(c + Vector((0, 0, rn * 0.75))) @ Matrix.Rotation(math.radians(-30), 4, 'Y')
        for o in _column(M, rc, rc * (2.6 - 0.8 * k), rnd, col_mat, mats["skin"], mats["shell"]):
            B.part(o, "neck")
    _tail(B, (xr * 1.02, 0, bz - slope - rz * 0.05), L * 0.15, rz * 0.4, droop=0.6)

    info = dict(body_z=bz - slope * 0.5, rz=rz, ry=ry, xr=xr, xf=xf, hb=hb, hn=hn, rh=rh, head="blunt",
                legs=legs, stride=0.7, spine=0.45, roll=1.25, animate=_anim_std)
    return B, info


def plan_dray(sid, p, f, mats, K):
    p = _dims(sid, p)
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    f = _elite_feats(sid, f, K)
    bast = "armor_folds" in f
    rnd = random.Random(sid)
    B = _body(K, max(L, H) / 85.0)
    D = H - lh
    rz = D * 0.46
    bz = lh + D * 0.47
    ry = W * 0.46 if not bast else W * 0.43
    xr, xf = -L * 0.34, L * 0.3
    sc = L / 5.0
    # massive oval freight body
    B.ellipsoid((-L * 0.02, 0, bz), (L * 0.37, ry, rz))
    B.ellipsoid((xf * 0.72, 0, bz + rz * 0.2), (L * 0.14, ry * 0.86, rz * 0.8))     # shoulder
    B.ellipsoid((xr * 0.72, 0, bz + rz * 0.16), (L * 0.15, ry * 0.9, rz * 0.8))     # haunch
    vd = 1.4 if bast else 1.0
    for s in (1, -1):                                                               # vault rims
        B.ellipsoid((-L * 0.04, s * ry * 0.68, bz + rz * (0.8 + 0.1 * (vd - 1))), (L * 0.28, ry * 0.28, rz * 0.34))
    # the vault: a smooth concave saddle pressed into the back
    B.dent(-L * 0.05, 0.0, L * 0.28, ry * 0.6, rz * 0.55 * vd, bz + rz * 0.2, rz * 0.45)
    bvh = _probe(B)
    _spine(B, xr, xf, bz, bz, bz + rz * 0.12, rz)

    # ── harness ribs across the vault, anchor hooks at the rims ──
    rib_mat = mats["crystal"]
    nr = f.get("harness_ribs", 5)
    xa, xb = -L * 0.05 + L * 0.25 * 0.74, -L * 0.05 - L * 0.25 * 0.74
    rr = 0.014 * L
    for i in range(nr):
        x = xa + (xb - xa) * i / max(1, nr - 1)
        pts, nrms = [], []
        for j in range(15):
            y = -ry * 0.9 + 1.8 * ry * j / 14
            hit, n = _down(bvh, x, y)
            if hit is None:
                continue
            pts.append(hit + n * rr * 0.4)
            nrms.append(n)
        if len(pts) < 4:
            continue
        m = len(pts)
        rib = P.tube_path(f"rib{i}", pts, rr, 8, radii=[rr * (1.0 + 0.35 * abs(2 * j / (m - 1) - 1) ** 3)
                                                       for j in range(m)])
        P.shade_smooth_auto(rib, 50)
        P.assign(rib, rib_mat)
        bone = _sbone(x, xf)
        B.part(rib, bone)
        for e, n, s in ((pts[0], nrms[0], -1), (pts[-1], nrms[-1], 1)):
            out = Vector((0, s, 0))
            dn = Vector((0, 0, -1))
            hp = [e, e + out * rr * 0.9 + dn * rr * 1.4, e + out * rr * 1.5 + dn * rr * 3.0,
                  e + out * rr * 0.9 + dn * rr * 4.2]
            hk = P.tube_path("hook", hp, rr, 8, radii=[rr * 1.35, rr * 1.25, rr * 1.05, rr * 0.8])
            P.shade_smooth_auto(hk, 50)
            P.assign(hk, rib_mat)
            B.part(hk, bone)
            B.part(_ico(hp[-1], rr * 0.8, rnd, rib_mat), bone)

    # ── tread-layered flank skin (Bastion: heavy armour folds) ──
    xs = [xr * 0.95 + (xf * 0.92 - xr * 0.95) * k / 23 for k in range(24)]
    if bast:
        bands = [(bz - rz * 0.3, 0.24 * sc, 0.06 * sc, 0.045 * sc), (bz + rz * 0.05, 0.24 * sc, 0.06 * sc, 0.045 * sc),
                 (bz + rz * 0.4, 0.2 * sc, 0.05 * sc, 0.04 * sc)]
        band_mat = mats["skin"]
    else:
        bands = [(bz - rz * 0.28 + rz * 0.24 * k, 0.17 * sc, 0.03 * sc, 0.022 * sc) for k in range(4)]
        band_mat = mats["skin"]
    for s in (1, -1):
        for k, (z, bh, lip, th) in enumerate(bands):
            _bands_on_bones(B, bvh, s, xs, z, bh, lip, th, band_mat, xf, f"tread{s}{k}")
    if bast:   # heavy armour folds: thick hide ridges girdling shoulder and haunch
        rf = 0.03 * L
        for s in (1, -1):
            for xx in (xf * 0.42, xf * 0.62, xr * 0.4, xr * 0.62):
                pts = []
                for k in range(9):
                    zz = bz + rz * (0.78 - 1.4 * k / 8)
                    hit, n = _inward(bvh, xx, zz, s)
                    if hit is not None:
                        pts.append(hit - n * rf * 0.25)
                for k in range(len(pts) - 1):
                    w = 0.75 + 0.25 * math.sin(math.pi * (k + 0.5) / max(1, len(pts) - 1))
                    B.tube(pts[k], pts[k + 1], rf * w, rf * w)

    # ── four stump legs ──
    legs = []
    hy = ry * (0.7 if bast else 0.6)
    spl = 0.05 * W if bast else 0.0
    r0 = W * (0.15 if not bast else 0.13)
    zh = bz - rz * 0.4
    for i, (front, s) in enumerate(((True, 1), (True, -1), (False, 1), (False, -1))):
        x = xf * 0.7 if front else xr * 0.68
        js = [(x, s * hy, zh), (x + (0.0 if front else 0.01 * L), s * (hy + spl * 0.5), zh * 0.52),
              (x, s * (hy + spl * 0.85), zh * 0.16), (x + 0.008 * L, s * (hy + spl), 0.0)]
        rr_ = (r0, r0 * 0.86, r0 * 0.8, r0 * 0.84)
        legs.append(_leg(B, i, js, rr_, "spine_02" if front else "pelvis", s, front,
                         bend=(0.0, -0.5, 0.2, -0.1) if front else (0.15, -0.5, 0.3, 0.1),
                         pad=(rr_[3] * 1.25, rr_[3] * 1.2, rr_[3] * 0.5)))

    # ── two rear brace-limbs (planted kick-stands) ──
    braces = []
    rb = r0 * 0.66
    for k, s in enumerate((1, -1)):
        j0 = Vector((xr * 0.98, s * ry * 0.4, bz - rz * 0.25))
        j1 = Vector((xr * 1.2, s * ry * 0.46, lh * 0.55))
        j2 = Vector((xr * 1.3, s * ry * 0.5, rb * 0.9))
        B.tube(j0, j1, rb * 1.1, rb * 0.85)
        B.tube(j1, j2, rb * 0.85, rb * 0.78)
        B.ellipsoid((j2.x - rb * 0.3, j2.y, rb * 0.55), (rb * 1.6, rb * 1.25, rb * 0.45))     # sled pad
        names = (f"brace_{k}_a", f"brace_{k}_b")
        B.bone(names[0], j0, j1, "pelvis", rb, rb * 0.8)
        B.bone(names[1], j1, j2, names[0], rb * 0.8, rb * 0.72)
        braces.append(dict(names=names, side=s, r=rb * 0.8))

    # ── short thick neck, blunt head, breath vents ──
    rh = 0.08 * L           # big, broad head: as wide as the neck, no snout taper
    rn0 = rz * 0.6
    n0 = Vector((xf * 0.95, 0, bz + rz * 0.12))
    hb = Vector((xf + L * 0.1, 0, bz - rz * 0.14))
    hn = _head(B, K, mats, n0, hb, rh, "blunt", rn0)
    for t in (0.3, 0.46, 0.62):
        c = n0.lerp(hb, t)
        rn = rn0 + (rh * 0.82 - rn0) * t
        for s in (1, -1):
            B.part(K._blob(c + Vector((0, s * rn * 0.93, rn * 0.12)), (rn * 0.05, rn * 0.05, rn * 0.34),
                           mats["slit"], rot=(0, 0.3, 0)), "neck")

    info = dict(body_z=bz, rz=rz, ry=ry, xr=xr, xf=xf, hb=hb, hn=hn, rh=rh, head="blunt", legs=legs,
                braces=braces, stride=0.65, spine=0.4, roll=1.2, extra_anim=_anim_braces, animate=_anim_std)
    return B, info


def plan_tetherback(sid, p, f, mats, K):
    p = _dims(sid, p)
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    rnd = random.Random(sid)
    B = _body(K, max(L, H) / 85.0)
    D = (H - lh) * 0.84
    rz = D * 0.5
    bz = lh + rz
    ry = W * 0.45
    xr, xf = -L * 0.32, L * 0.25
    sc = L / 3.3
    B.ellipsoid((-L * 0.03, 0, bz), (L * 0.35, ry, rz))
    B.ellipsoid((-L * 0.04, 0, bz + rz * 0.42), (L * 0.29, ry * 0.9, rz * 0.58))     # broad flat back
    B.ellipsoid((xf * 0.72, 0, bz + rz * 0.1), (L * 0.14, ry * 0.82, rz * 0.88))
    B.ellipsoid((xr * 0.72, 0, bz + rz * 0.02), (L * 0.15, ry * 0.88, rz * 0.9))
    bvh = _probe(B)
    _spine(B, xr, xf, bz, bz, bz + rz * 0.1, rz)

    # ── convex anchor ridges: raised hide + ceramic bollard knuckles ──
    nr = f.get("anchor_ridges", 4)
    rr = 0.036 * L
    # weathered ceramic bollards (S2 satin, rope-worn pale rims), not cream beads
    knob = R.ceramic_plate("Knuckle_" + sid, (0.47, 0.43, 0.36), grime=(0.16, 0.14, 0.11), rough=0.55, coat=R.S2)
    R.thin_edges(knob, (0.72, 0.68, 0.6), amount=0.4, lo=0.5, hi=0.58)
    for i in range(nr):
        x = xf * 0.66 + (xr * 0.66 - xf * 0.66) * i / max(1, nr - 1)
        samp = []
        for j in range(11):
            y = -ry * 0.8 + 1.6 * ry * j / 10
            hit, n = _down(bvh, x, y)
            if hit is not None:
                samp.append((hit, n))
        for j in range(len(samp) - 1):
            (p0, n0_), (p1, n1_) = samp[j], samp[j + 1]
            w0 = 0.7 + 0.3 * math.sin(math.pi * j / (len(samp) - 1))
            w1 = 0.7 + 0.3 * math.sin(math.pi * (j + 1) / (len(samp) - 1))
            B.tube(p0 - n0_ * rr * 0.2, p1 - n1_ * rr * 0.2, rr * w0, rr * w1)
        bone = _sbone(x, xf)
        # ceramic knuckles on the ridge crest: a lashing passes between them
        for jj in (1, 3, len(samp) // 2, len(samp) - 4, len(samp) - 2):
            e, n = samp[jj]
            big = 1.25 if jj in (1, len(samp) - 2) else 1.0
            kr = rr * 0.62 * big
            B.part(_ico(e + n * (rr * 0.55 + kr * 0.45), kr, rnd, knob, squash=(0.8, 1.0, 0.62), sub=2), bone)

    # ── four thick legs ──
    legs = []
    hy = ry * 0.6
    r0 = W * 0.14
    zh = bz - rz * 0.4
    for i, (front, s) in enumerate(((True, 1), (True, -1), (False, 1), (False, -1))):
        x = xf * 0.72 if front else xr * 0.7
        if front:
            js = [(x, s * hy, zh), (x - 0.01 * L, s * (hy + 0.01 * L), zh * 0.5), (x + 0.012 * L, s * (hy + 0.015 * L), zh * 0.14),
                  (x + 0.02 * L, s * (hy + 0.016 * L), 0.0)]
        else:
            js = [(x, s * hy, zh), (x + 0.025 * L, s * (hy + 0.01 * L), zh * 0.55), (x - 0.012 * L, s * (hy + 0.015 * L), zh * 0.15),
                  (x - 0.004 * L, s * (hy + 0.016 * L), 0.0)]
        rr_ = (r0, r0 * 0.78, r0 * 0.68, r0 * 0.72)
        legs.append(_leg(B, i, js, rr_, "spine_02" if front else "pelvis", s, front,
                         bend=(0.0, -0.6, 0.3, -0.15) if front else (0.15, -0.65, 0.45, 0.15),
                         pad=(rr_[3] * 1.3, rr_[3] * 1.2, rr_[3] * 0.5)))

    # ── low-carried blunt grazing head, short tail ──
    rh = 0.085 * L
    rn0 = rz * 0.58
    n0 = Vector((xf * 0.95, 0, bz + rz * 0.1))
    hb = Vector((xf + L * 0.14, 0, bz - rz * 0.5))
    hn = _head(B, K, mats, n0, hb, rh, "blunt", rn0)
    _tail(B, (xr * 1.0, 0, bz + rz * 0.1), L * 0.17, rz * 0.34, droop=0.7)
    info = dict(body_z=bz, rz=rz, ry=ry, xr=xr, xf=xf, hb=hb, hn=hn, rh=rh, head="blunt", legs=legs,
                stride=0.85, spine=0.6, roll=1.3, hip_k=1.3, animate=_anim_std)
    return B, info


def plan_shardback(sid, p, f, mats, K):
    p = _dims(sid, p)
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    rnd = random.Random(sid)
    B = _body(K, max(L, H) / 85.0)
    D = (H - lh) * 0.62
    rz = D * 0.5
    bz = lh + rz * 0.95
    ry = W * 0.46
    xr, xf = -L * 0.32, L * 0.27
    sc = L / 2.3
    B.ellipsoid((-L * 0.02, 0, bz), (L * 0.36, ry, rz))
    B.ellipsoid((xf * 0.72, 0, bz + rz * 0.04), (L * 0.13, ry * 0.88, rz * 0.94))
    B.ellipsoid((xr * 0.72, 0, bz), (L * 0.15, ry * 0.92, rz * 0.95))
    bvh = _probe(B)
    _spine(B, xr, xf, bz, bz, bz + rz * 0.05, rz)

    # ── seven imbricate ceramic plates: anterior overlaps posterior ──
    n = f.get("imbricate_plates", 7)
    xa, xb = xf * 1.12, xr * 1.04
    step = (xa - xb) / (n - 1)
    plen = step * 1.55
    # opal-protein ceramic: opaque bone white, muted tan dust, matte
    pmat = R.ceramic_plate("Shard_" + sid, (0.42, 0.39, 0.33), grime=(0.2, 0.17, 0.13), rough=0.7, coat=R.S1)
    R.thin_edges(pmat, (0.8, 0.76, 0.68), amount=0.35, lo=0.5, hi=0.56)
    for i in range(n):
        c = xa - step * i
        mid = abs(i - (n - 1) / 2) / ((n - 1) / 2)
        span = math.radians(114 - 14 * mid ** 2)     # skirts come down over the legs
        # each band is a row of rounded ceramic scutes, dark joint tissue
        # showing in the seams: a herd reads as moving armoured stones
        k, g = 5, math.radians(2.5)
        w = (2 * span - (k - 1) * g) / k
        tiles = []
        for t in range(k):
            a0 = -span + t * (w + g)
            edge = abs(t - (k - 1) / 2) / ((k - 1) / 2)
            tiles.append(_shell_plate(f"plate{i}_{t}", bvh, 0.0, bz - rz * 0.1, c + plen * 0.5,
                                      c - plen * 0.5 * rnd.uniform(0.9, 1.0), a0, a0 + w, 6, 7,
                                      gap=0.006 * sc, lift=0.07 * sc, t0=0.055 * sc,
                                      flare=0.0, rnd=rnd, jitter=0.25, crown=0.3, taper=0.12))
            if edge > 0.9:   # skirt scutes flare out over the legs
                for v in tiles[-1].data.vertices:
                    v.co.y *= 1.0 + 0.04 * max(0.0, (bz - v.co.z) / rz)
        pl = P.join(tiles, f"plate{i}")
        P.assign(pl, pmat)
        B.part(pl, _sbone(c, xf))

    # ── six short semi-sprawled legs, tucked under the plate skirts ──
    legs = []
    hy = ry * 0.55
    r0 = 0.037 * L
    stations = (xf * 0.82, (xf + xr) * 0.05, xr * 0.78)
    i = 0
    for x in stations:
        for s in (1, -1):
            js = [(x, s * hy, bz - rz * 0.35), (x + 0.012 * L, s * (hy + 0.1 * L), lh * 0.88),
                  (x, s * (hy + 0.135 * L), lh * 0.2), (x + 0.01 * L, s * (hy + 0.14 * L), 0.0)]
            rr_ = (r0, r0 * 0.78, r0 * 0.6, r0 * 0.6)
            legs.append(_leg(B, i, js, rr_, "pelvis", s, x > 0, splay=True,
                             pad=(rr_[3] * 1.5, rr_[3] * 1.3, rr_[3] * 0.55)))
            i += 1

    # ── head low under the shield plate; tri-lobed scraping mouth ──
    rh = min(W * 0.17, rz * 0.8)
    n0 = Vector((xf * 0.9, 0, bz - rz * 0.1))
    hb = Vector((xf + L * 0.1, 0, bz - rz * 0.45))
    hn = _head(B, K, mats, n0, hb, rh, "trilobe", rz * 0.62)
    _tail(B, (xr * 0.98, 0, bz - rz * 0.05), L * 0.12, rz * 0.4, droop=0.8)
    info = dict(body_z=bz, rz=rz, ry=ry, xr=xr, xf=xf, hb=hb, hn=hn, rh=rh, head="trilobe", legs=legs,
                stride=1.0, spine=0.7, roll=0.22, splay_lift=0.85, pitch=0.08, neck_drop=0.45, neck_side=0.1,
                animate=_anim_std)
    return B, info


def plan_milkbladder(sid, p, f, mats, K):
    p = _dims(sid, p)
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    B = _body(K, max(L, H) / 85.0)
    D = (H - lh) * 0.8
    rz = D * 0.5
    bz = lh + rz
    ry = W * 0.38
    xr, xf = -L * 0.34, L * 0.28
    # low crawler: three soft, broad, flattish body masses with faint waists
    B.ellipsoid((xf * 0.62, 0, bz + rz * 0.04), (L * 0.16, ry * 0.92, rz * 0.92))
    B.ellipsoid((0.0, 0, bz), (L * 0.2, ry, rz))
    B.ellipsoid((xr * 0.66, 0, bz - rz * 0.02), (L * 0.18, ry * 0.95, rz * 0.95))
    _spine(B, xr, xf, bz, bz, bz + rz * 0.05, rz)

    # ── ventral milk sac (pale veined membrane over lipid-protein gel) ──
    xs_ = xr * 0.18
    zt, zb = bz - rz * 0.35, 0.05 * (L / 1.3)
    hs = zt - zb
    rs = ry * 0.74
    # pendulous bag: narrow neck at the belly, heavy rounded bottom
    prof = [(zt, 0.0)]
    for k in range(19):       # narrow neck at the belly, full rounded bottom
        t = k / 18
        r = rs * (0.55 + 0.45 * math.sin(math.pi * 0.5 * min(1.0, t / 0.66)) ** 1.2)
        if t > 0.66:
            r = rs * math.sqrt(max(0.0, 1.0 - ((t - 0.66) / 0.34) ** 2))
        prof.append((zt - hs * t, r))
    prof[-1] = (zb, 0.0)
    sac = P.lathe("milk_sac", prof, 40, axis='Z')
    sac.data.transform(Matrix.Translation((xs_, 0, 0)) @ Matrix.Diagonal((1.35, 1.0, 1.0, 1.0)))
    P.shade_smooth_auto(sac, 60)
    # cream, not paper white: an emulsion seen through a living membrane
    milk = R.membrane("Milk_" + sid, (0.76, 0.72, 0.62), veins=False, rough=0.3)
    R.glaze(milk, R.S2)
    P.assign(sac, milk)
    B.bone("sac", (xs_, 0, zt), (xs_, 0, zb), "pelvis", 0.01, 0.01)
    B.part(sac, "sac")

    # ── six sprawled crawler legs, clear of the sac ──
    legs = []
    hy = ry * 0.78
    r0 = 0.055 * L
    i = 0
    for x in (xf * 0.98, xf * 0.05, xr * 0.9):     # spaced: no web between neighbours
        for s in (1, -1):
            # sprawled: the knee rides above the hip, the foot lands well out
            js = [(x, s * hy, bz - rz * 0.3), (x + 0.01 * L, s * (hy + 0.17 * L), bz - rz * 0.05),
                  (x, s * (hy + 0.29 * L), lh * 0.4), (x + 0.012 * L, s * (hy + 0.32 * L), 0.0)]
            rr_ = (r0, r0 * 0.75, r0 * 0.6, r0 * 0.6)
            legs.append(_leg(B, i, js, rr_, "pelvis", s, x > 0, splay=True,
                             pad=(rr_[3] * 1.6, rr_[3] * 1.35, rr_[3] * 0.55)))
            i += 1

    # ── blunt grazing face with a hard scraping lip ──
    rh = 0.1 * L
    n0 = Vector((xf * 0.88, 0, bz + rz * 0.05))
    hb = Vector((xf + L * 0.08, 0, bz - rz * 0.25))
    hn = _head(B, K, mats, n0, hb, rh, "blunt", rz * 0.66, lip=True)
    _tail(B, (xr * 0.98, 0, bz), L * 0.14, rz * 0.45, droop=0.5)
    info = dict(body_z=bz, rz=rz, ry=ry, xr=xr, xf=xf, hb=hb, hn=hn, rh=rh, head="blunt", legs=legs,
                stride=0.6, spine=0.8, roll=1.3, splay_lift=0.4, splay_step=0.26, extra_anim=_anim_sac,
                animate=_anim_std)
    return B, info


def plan_strider(sid, p, f, mats, K):
    p = _dims(sid, p)
    L, W, H, lh = p["L"], p["W"], p["H"], p["leg_h"]
    B = _body(K, max(L, H) / 85.0)
    D = (H - lh) * 0.78
    rz = D * 0.5
    bz = lh + rz * 1.1
    ry = W * 0.3
    xr, xf = -L * 0.3, L * 0.22
    B.ellipsoid((-L * 0.02, 0, bz), (L * 0.25, ry, rz))
    B.ellipsoid((xf * 0.6, 0, bz + rz * 0.12), (L * 0.13, ry * 0.88, rz * 0.9))
    B.ellipsoid((xr * 0.8, 0, bz + rz * 0.08), (L * 0.15, ry * 0.72, rz * 0.72))
    bvh = _probe(B)
    _spine(B, xr, xf, bz, bz, bz + rz * 0.12, rz)

    # ── teal buoyant GAS sac (haemocyanin-laced walls) under the body ──
    xs_ = -L * 0.06
    sx, sy, szh = L * 0.2, ry * 1.2, rz * 1.0
    cz = bz - rz * 0.62 - szh * 0.38
    sac = P.lathe("gas_sac", [(cz + szh, 0.0), (cz + szh * 0.96, sy * 0.4), (cz + szh * 0.8, sy * 0.72),
                              (cz + szh * 0.45, sy * 0.94), (cz, sy), (cz - szh * 0.4, sy * 0.95),
                              (cz - szh * 0.72, sy * 0.75), (cz - szh * 0.92, sy * 0.42), (cz - szh, 0.0)], 40,
                  axis='Z')
    sac.data.transform(Matrix.Translation((xs_, 0, 0)) @ Matrix.Diagonal((sx / sy, 1.0, 1.0, 1.0)))
    P.shade_smooth_auto(sac, 60)
    P.assign(sac, mats["membrane"])
    B.bone("sac", (xs_, 0, bz - rz * 0.6), (xs_, 0, cz - szh), "pelvis", 0.01, 0.01)
    B.part(sac, "sac")

    # ── stabiliser fins: two lateral, one caudal ──
    # thin, pale, faintly translucent fin membrane between darker rays
    fin_mat = R.membrane("Fin_" + sid, (0.56, 0.48, 0.38), veins=True, vein_rgb=(0.42, 0.34, 0.26), rough=0.45)
    R.glaze(fin_mat, (0.25, 0.25))
    fins = []
    fo = _fan(0.1 * L, -0.17 * L, 0.23 * L, scallops=4, skew=0.4)
    for s, tag in ((1, "fin_l"), (-1, "fin_r")):
        hit, n = _inward(bvh, -L * 0.02, bz - rz * 0.05, s)
        root = (hit - n * 0.01) if hit is not None else Vector((-L * 0.02, s * ry * 0.9, bz))
        span = Vector((0, s * math.cos(math.radians(25)), -math.sin(math.radians(25))))
        for o in _fin(tag, fo, root, span, (1, 0, 0), 0.008 * L, fin_mat, camber=0.03 * L * s, rays=5,
                      ray_mat=mats["skin"]):
            B.part(o, tag)
        B.bone(tag, root, root + span * 0.18 * L, "spine_01", 0.01, 0.01)
        fins.append(tag)
    tp = _tail(B, (xr * 1.02, 0, bz + rz * 0.15), L * 0.12, rz * 0.38, droop=0.2)
    co = _fan(0.02 * L, -0.2 * L, 0.18 * L, scallops=3, skew=0.6)
    for o in _fin("fin_c", co, tp[1] + Vector((0, 0, rz * 0.1)), (0, 0, 1), (1, 0, 0), 0.007 * L, fin_mat,
                  camber=0.02 * L, rays=4, ray_mat=mats["skin"]):
        B.part(o, "tail_02")

    # ── three Z-folded spring limbs with webbed marsh feet ──
    legs = []
    r0 = 0.05 * L

    def foot(toe, k_):
        for a in (-38, 0, 38):
            d = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0.0))
            tip = toe + d * 0.08 * L + Vector((0, 0, 0.012 * L))
            B.tube(toe + Vector((0, 0, 0.018 * L)), tip, 0.016 * L, 0.011 * L)
        B.ellipsoid(toe + Vector((0.035 * L, 0, 0.012 * L)), (0.06 * L, 0.055 * L, 0.012 * L))

    for i, s in enumerate((1, -1)):
        x = xf * 0.78
        js = [(x, s * ry * 0.7, bz - rz * 0.45), (x + 0.14 * L, s * ry * 0.88, lh * 0.76),
              (x - 0.02 * L, s * ry * 1.05, lh * 0.3), (x + 0.04 * L, s * ry * 1.1, 0.0)]
        legs.append(_leg(B, i, js, (r0, r0 * 0.72, r0 * 0.55, r0 * 0.5), "spine_02", s, True,
                         bend=(0.35, -0.95, 0.85, -0.2)))
        foot(Vector(js[3]), i)
    xrl = xr * 0.98
    js = [(xrl, 0, bz - rz * 0.25), (xrl - 0.15 * L, 0, lh * 0.8), (xrl + 0.01 * L, 0, lh * 0.32), (xrl - 0.05 * L, 0, 0.0)]
    legs.append(_leg(B, 2, js, (r0 * 1.05, r0 * 0.75, r0 * 0.56, r0 * 0.5), "pelvis", 0, False,
                     bend=(-0.35, 0.95, -0.85, 0.2)))
    foot(Vector(js[3]), 2)

    # ── small raised head, flat sensor plate ──
    rh = 0.065 * L
    n0 = Vector((xf * 0.9, 0, bz + rz * 0.3))
    hb = Vector((xf + L * 0.12, 0, bz + rz * 0.42))
    hn = _head(B, K, mats, n0, hb, rh, "plate", rz * 0.5)
    info = dict(body_z=bz, rz=rz, ry=ry, xr=xr, xf=xf, hb=hb, hn=hn, rh=rh, head="plate", legs=legs, fins=fins,
                stride=1.0, spine=0.8, bobs=3, bob=2.2, roll=1.3, extra_anim=_anim_sac, animate=_anim_std)
    return B, info


# ─── Registration ────────────────────────────────────────────────────

PLANS = {
    "ANI_PILLARBACK_HAULER": plan_pillarback,
    "ANI_VAULTBACK_DRAY": plan_dray,
    "ANI_TETHERBACK_PACKGRAZER": plan_tetherback,
    "ANI_SHARDBACK_GRAZER": plan_shardback,
    "ANI_MILKBLADDER_HERDLING": plan_milkbladder,
    "ANI_SILT_STRIDER": plan_strider,
}


def _wrap(fn):
    def plan(sid, p, f, mats, K):
        _CUR[0] = sid
        return fn(sid, p, f, mats, K)
    plan.__name__ = fn.__name__
    plan.__doc__ = fn.__doc__
    return plan


def register(K):
    global P, R
    P, R = K.P, K.R
    for sid, fn in PLANS.items():
        K.CUSTOM_PLANS[sid] = _wrap(fn)
    D = K.DESIGN
    # Dray: "four thick STUMP legs" under a massive oval -- shorter legs,
    # deeper body (vault rims ~2.8 m, a ridden freight platform).
    for sid_, o in _OVER.items():
        if sid_ in D:
            D[sid_]["over"] = dict(D[sid_].get("over", {}), **o)
    # Silt Strider: a fen wader -- mud staining on the legs and belly.
    if "ANI_SILT_STRIDER" in D:
        sk = dict(D["ANI_SILT_STRIDER"].get("skin", {}))
        sk["stain"] = ((0.27, 0.21, 0.14), 0.12)
        D["ANI_SILT_STRIDER"]["skin"] = sk
    if "ANI_PILLARBACK_HAULER" in D:
        D["ANI_PILLARBACK_HAULER"]["cue"] = ("stacked hexagonal vertebral columns (opal-cored drums) whose "
                                            "lateral fossae hold milky opal nodules")
