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


def _V(*a):
    return Vector(a)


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


def _set_edge_attr(o, fn):
    """Per-vertex float attribute EDGE_ATTR = fn(vertex) (0..1)."""
    me = o.data
    at = me.attributes.get(EDGE_ATTR) or me.attributes.new(EDGE_ATTR, 'FLOAT', 'POINT')
    for v in me.vertices:
        at.data[v.index].value = float(fn(v))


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


def _fin(name, outline, thick_fn, m, mat, cuts=3):
    """Flat fin / vane: outline in local (x along, z across), thickness
    along local Y from thick_fn(x, z); placed with 4x4 m."""
    o = P.profile_slab(name, outline, thick_fn, cuts=cuts)
    _place(o, m)
    P.shade_smooth_auto(o, 50)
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


def _soft_skin(B, K, obj, bones):
    """Pre-weight a part with the core capsule solve over a bone subset."""
    P.apply_all(obj)
    names = set(bones)
    K.skin_weights(obj, [b for b in B.bones if b[0] in names])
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


def _face(B, K, hb, spec, face_mat, slit_mat):
    """Flat sensor plate + lateral slit nostrils + a mouth slit, rigid on
    the head bone. spec: plate=(offset, normal, a, b, depth),
    nostrils=(offset, len, half-gap) or None, mouth=(offset, half-width)."""
    off, nrm, a, b, dp = spec["plate"]
    pl = _plate("faceplate", a, b, dp, face_mat)
    _place(pl, _frame(nrm, (0, 0, 1), hb + Vector(off)))
    B.part(pl, "head")
    ns = spec.get("nostrils")
    if ns:
        o, ln, gap = ns
        for sd in (1, -1):
            c = hb + Vector((o[0], sd * gap, o[2]))
            B.part(K._blob(c, (ln, ln * 0.12, ln * 0.26), slit_mat, rot=(0, 0.15, -sd * 0.25)), "head")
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
    keep = R._mr(nt, brk.outputs["Fac"], 0.42, 0.5, 0.0, 1.0)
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
    f = R._math(nt, 'ADD', f, R._math(nt, 'MULTIPLY', wv.outputs["Fac"], 0.3))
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
    lift = max(0.0, math.pi / 2 - roll) + info.get("leg_lift", 0.25)
    pel = {}
    for fr, s in _DKEYS:
        pitch = -info.get("pitch", 0.14) * math.sin(math.pi * min(1.0, s * 1.25))
        pel[fr] = ((pitch, roll * s, 0), -drop * s)
        K._k(arm, "pelvis", fr, rot=pel[fr][0], loc=(0, 0, pel[fr][1]))
        K._k(arm, "spine_01", fr, rot=(0, 0.06 * s, -0.03 * s))
        K._k(arm, "spine_02", fr, rot=(-0.04 * s, 0.04 * s, 0))
        K._k(arm, "neck", fr, rot=(-info.get("neck_drop", 0.35) * s, 0, -info.get("neck_side", 0.3) * s))
        K._k(arm, "head", fr, rot=(-0.3 * s, 0, -0.2 * s))
        K._k(arm, "jaw", fr, rot=(-0.25 * s, 0, 0))
        for lg in info["legs"]:
            a, b, c = lg["names"]
            sd = 1.0 if lg["side"] >= 0 else -1.0
            if lg["splay"] and roll < 0.6:
                sl = info.get("splay_lift", 0.6)
                K._k(arm, a, fr, rot=(0, 0, sd * sl * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.35 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.25 * s))
            elif lg["splay"]:
                K._k(arm, a, fr, rot=(0, 0, info.get("splay_fold", 0.45) * s))
                K._k(arm, b, fr, rot=(0, 0, -sd * 0.5 * s))
                K._k(arm, c, fr, rot=(0, 0, -sd * 0.3 * s))
            else:
                k = 1.0 if lg["front"] else -1.0
                buck = math.sin(math.pi * min(1.0, s * 1.6)) * 0.35 if lg["front"] else 0.0
                dk = lg.get("dfold", (0.22, -0.45, -0.3))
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


def _animate(arm, info, p, K):
    g = p.get("gait", 1.0)
    K.anim_idle_walker(arm, info, p)
    extra = info.get("extra_anim")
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
    _ground_pass(arm, info, K, pel)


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

    B = K.Body(max(p["L"], p["H"]) / 120.0)
    _trunk(B, [
        (V(-0.55, 0, 1.33), (0.30 * sx, 0.19, 0.23)),       # haunch
        (V(-0.20, 0, 1.35), (0.28 * sx, 0.16, 0.18)),       # loin (tucked waist)
        (V(0.12, 0, 1.31), (0.30 * sx, 0.19, 0.23)),        # ribs
        (V(0.45, 0, 1.26), (0.30 * sx, 0.21, 0.29)),        # chest
        (V(0.42, 0, 1.09), (0.24 * sx, 0.13, 0.14)),        # keel
        (V(0.58, 0, 1.40), (0.18 * sx, 0.16, 0.18)),        # withers
    ])
    _spine(B, [V(-0.62, 0, 1.36), V(-0.05, 0, 1.37), V(0.32, 0, 1.36), V(0.66, 0, 1.40)], 0.25)
    if storm:     # predatory sprint posture: neck long and low, head forward
        npts = [V(0.62, 0, 1.40), V(0.9, 0, 1.47), V(1.13, 0, 1.52)]
    else:
        npts = [V(0.62, 0, 1.40), V(0.85, 0, 1.52), V(1.04, 0, 1.62)]
    _neck(B, npts, [0.15, 0.11, 0.085])
    hb = npts[-1]
    tilt = -0.12 if storm else 0.0
    B.ellipsoid(hb + Vector((0.08, 0, 0.01)), (0.15, 0.095, 0.10))
    B.ellipsoid(hb + Vector((0.24, 0, -0.03 + tilt * 0.2)), (0.13, 0.08, 0.085))
    hn = hb + Vector((0.38, 0, -0.06 + tilt * 0.3))
    B.bone("head", hb, hn, "neck", 0.11, 0.07)
    face = R.opal(sid + "_Face", (0.87, 0.85, 0.79), rough=0.28, coat=R.S2_HI, edge=0.45)
    _face(B, K, hb, dict(plate=((0.352, 0, -0.035 + tilt * 0.25), (1, 0, -0.28 + tilt), 0.105, 0.08, 0.022),
                         nostrils=((0.27, 0, 0.012), 0.045, 0.072),
                         mouth=((0.3, 0, -0.103 + tilt * 0.25), 0.05)), face, mats["slit"])
    bvh = _probe(B)
    nail = R.opal(sid + "_Nail", (0.2, 0.18, 0.16), rough=0.45, coat=R.S1, edge=0.2, sparkle_m=0.0)
    legs = []
    # spring forelegs: long, slender, J-curved blade feet
    legs += _pair(B, 0, [V(0.50, 0.12, 1.12), V(0.57, 0.14, 0.66), V(0.45, 0.14, 0.22), V(0.56, 0.14, 0.0)],
                  (0.07, 0.04, 0.028, 0.02), "spine_02", True, bend=(0.1, -0.85, 1.05, 0.3),
                  muscle=(V(0.52, 0.12, 0.98), (0.08, 0.065, 0.14)))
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
                  (0.10, 0.06, 0.04, 0.034), "pelvis", False,
                  muscle=(V(-0.47, 0.14, 1.04), (0.17 * sx, 0.11, 0.21)))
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
    _skin_seams(info["sid"], cell_m=0.13 * p["L"] / 2.6)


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
    edge = (0.88, 0.87, 0.83) if gale else (0.64, 0.62, 0.58)
    vmat = _scuffed(sid + "_Vane", (0.13, 0.13, 0.14), edge, edge=1.0 if gale else 0.8)
    vk = 1.35 if gale else 1.0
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
        vane.data.transform(Matrix.Translation(loc - Vector((0, 0, 0.012))))
        P.shade_smooth_auto(vane, 50)
        P.assign(vane, vmat)
        B.part(vane, _sbone(x, -0.02 * sx, 0.16 * sx))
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
    # ferric blade antlers: a swept main blade per side + three tines
    for sd in (1, -1):
        b0 = hb + Vector((0.02, sd * 0.075, 0.1))
        main = [b0, b0 + Vector((-0.12, sd * 0.2, 0.32)), b0 + Vector((-0.3, sd * 0.38, 0.62)),
                b0 + Vector((-0.36, sd * 0.5, 0.86)), b0 + Vector((-0.3, sd * 0.56, 1.02))]
        wd = [Vector((1, 0, 0.35)), Vector((1, -sd * 0.25, 0.4)), Vector((1, -sd * 0.35, 0.25)),
              Vector((1, -sd * 0.3, 0.1)), Vector((1, -sd * 0.2, 0.0))]
        B.part(_ribbon_blade("antler", main, [0.035, 0.055, 0.062, 0.05, 0.03], wd,
                             [0.03, 0.026, 0.02, 0.015, 0.01], blade), "head")
        for k, (t, ln, up) in enumerate(((0.3, 0.3, 0.7), (0.55, 0.36, 0.85), (0.8, 0.26, 1.0))):
            seg = min(int(t * 4), 3)
            u = t * 4 - seg
            a = main[seg].lerp(main[seg + 1], u)
            d = Vector((0.75, sd * 0.12, up)).normalized()
            tine = [a, a + d * ln * 0.45 + Vector((0.0, 0, 0.02)), a + d * ln]
            tw = [d.cross(Vector((0, 1, 0))).normalized()] * 3
            B.part(_ribbon_blade("tine", tine, [0.03, 0.026, 0.012], tw, [0.016, 0.012, 0.008], blade), "head")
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


PLANS = {
    "ANI_RIDGE_COURSER": plan_courser,
    "PRD_VANE_RIPPERS": plan_rippers,
    "PRD_IRONSTAG_STALKER": plan_ironstag,
}
HOOKS = {
    "ANI_RIDGE_COURSER": hook_courser,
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
    for sid, fn in HOOKS.items():
        K.FEATURE_HOOKS[sid] = fn
