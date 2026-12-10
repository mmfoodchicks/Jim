"""
Quiet Rift: Enigma -- creature plug-in C2: floaters, swarms and flat /
sled animals. Loaded by qr_build_photoreal_creatures.py (register(K),
K = that module); see the plug-in registry comment there.

Body plans follow the Visual World Bible fauna table and the canon
review; materials follow PLANET_MATERIALS_SCIENCE.md (opal-A skeleton,
ONE signature material cue per species, bodies matte, glow only where
the species design gives it, baked at ~30 cd/m2).

Lift at 1 g comes from hydrogen (about 1.1 g of lift per litre in N2/O2
air), so the true floaters are mostly bladder with a tiny body. The
others fly with wings, balloon on silk, glide, swim or skate.

  ANI_BONE_LANTERN        0.68 m ivory H2 bladder (~190 L, ~0.2 kg of
                          lift) over an 11 cm body; a ring of six
                          photophores under the collar and lure beads on
                          seven nematocyst-banded tendrils; cold blue
                          (~480 nm) glow seen through the bladder wall.
                          Death: the bag vents and slumps, the body
                          settles on its splayed tendrils.
  PRD_CARRION_CHOIR       flock of eight lumpy, veined, sickly-beige H2
                          bladders (0.32-0.46 m); each body carries a pair
                          of cold blue resonator sacs that swell in
                          staggered rhythm (the layered low calls).
                          Death: they drop one by one, keel over, the
                          vented bags lying flat beside the bodies.
  PRD_FOGLEECH_SWARM      forty 6-8 cm grey-black leeches on rippled
                          smoky lateral flight membranes, packed loose
                          into a drifting stain; faint GFP-green (~509
                          nm) photophore dots in the skin.
  ANI_NESTWEAVER_DRIFTER  living kite: soft flat body, four cream
                          membrane fins on honey-opal light-pipe spars,
                          three dorsal gas sacs squeezed in bursts (they
                          vent for thrust; it glides, it does not float),
                          a streamer tail, a sensor plate, weaving palps.
  PRD_GLASSJAW_CLUSTER    sixteen jaw pods in a branching chain on the
                          ground: fleshy foot under two hinged, ribbed,
                          glassy opal valves with interlocking teeth and
                          a wet pink interior; pink collagen tendon cords
                          between pods; the snap runs down the chain.
  ANM_LanternMiteSwarm    thirty-two 1.2 cm mites with glowing GFP-green
                          opisthosomas, ballooning on silk draglines
                          (a real dispersal mode of mites and spiders).
  PRD_SUTURE_WISP         grounded 2.6 m ribbon hunter: a lofted,
  (+ _PRIME elite)        knife-flat trunk twisting up from a hip disc on
                          four splayed jointed legs (IK gait), a crook
                          head with a sensor plate, oil-sheen ribbon
                          fronds, filaments on the ground behind. Thin-
                          film colour: oil-slick drift and violet edges,
                          REFLECTED (no emission). Prime: 3.2 m, laminae
                          either side of the trunk (denser ribbon), ten
                          fronds, harder violet, a raised barbed tail.
  PRD_SILT_HOUNDS         one hound of the pack: flat lens swimmer 1.3 m
                          with a rippling fin fringe and tail paddle,
                          four stabbing limbs (IK gait), three pairs of
                          dorsal breathing slits with teal gill
                          lamellae, sensor plate, ventral slit mouth;
                          haemocyanin teal on thin margins and vessels.
  PRD_DRIFT_STALKER       living land yacht 2.4 m: low sled hull on two
                          keeled runners with curled prows, five smoked-
                          glass vent vanes trimmed like sails, red (~620
                          nm) light in the vent slits only, heat-pit
                          prow, four punting limbs. Run = heeled over,
                          skimming on one runner.

Rig conventions: every plan keeps a "pelvis" bone (for swarms a dummy
at the swarm centre). Accessory bones carry a zero or negative capsule
radius and body-chain capsules are wider than the body, so the core
skin solve gives body vertices to the body chain. Swarm members hang
off the armature root, so the core's parent blend never ties a member
to the swarm centre. "Soft" parts (tendrils, cords, fins, ribbons,
tails) are separate meshes pre-weighted here (the core skin solve over
a bone subset, or a function of the rest position); they enter B.parts
under a dummy group name ("_soft") that no bone has, so the core's
rigid weight is ignored by the armature and the FBX export.
"""

import math
import random

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector

X = Vector((1, 0, 0))
Y = Vector((0, 1, 0))
Z = Vector((0, 0, 1))
QI = Quaternion()
TAU = 2 * math.pi

SIDS = ("ANI_BONE_LANTERN", "PRD_CARRION_CHOIR", "PRD_FOGLEECH_SWARM", "ANI_NESTWEAVER_DRIFTER",
        "PRD_GLASSJAW_CLUSTER", "ANM_LanternMiteSwarm", "PRD_SUTURE_WISP", "PRD_SILT_HOUNDS",
        "PRD_DRIFT_STALKER")
SOFT = "_soft"


# ─── small math ─────────────────────────────────────────────────────

def _lin(c):
    return tuple(max(0.0, x) ** 2.2 for x in c)


def _ease(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def _qa(axis, ang):
    ax = Vector(axis)
    if ax.length < 1e-9 or abs(ang) < 1e-12:
        return Quaternion()
    return Quaternion(ax.normalized(), ang)


def _resolved(sid, p, f, K):
    """The spec as it stands once every plug-in has registered (the core
    resolves the first species of a batch before plug-ins load), plus an
    elite's own feats_add (the core puts those in DESIGN, not p)."""
    p2, _d = K.species(sid)
    p = dict(p, L=p2["L"], W=p2["W"], H=p2["H"], hover=p2.get("hover", p.get("hover", 0.0)))
    f = dict(f)
    e = getattr(K, "ELITES", {}).get(sid)
    for x in (e or {}).get("design", {}).get("feats_add", []):
        k, _, v = x.partition(":")
        f[k] = int(v) if v else True
    return p, f


def ik2(hip, l1, l2, target, pole):
    """Two-segment IK: knee position for a leg of lengths l1 / l2 from
    hip toward target, bending toward pole. Target clamped into reach."""
    d = target - hip
    dist = min(max(d.length, abs(l1 - l2) + 1e-5), l1 + l2 - 1e-5)
    dn = d.normalized()
    a = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist)
    h = math.sqrt(max(l1 * l1 - a * a, 0.0))
    pv = pole - dn * pole.dot(dn)
    if pv.length < 1e-9:
        pv = Z - dn * Z.dot(dn)
    pv.normalize()
    return hip + dn * a + pv * h, hip + dn * dist


# ─── body (metaball) with a cm-scale path and capped decimation ─────

_MB_MIN_RES = 0.006     # Blender clamps MetaBall.resolution near 0.005 m


def _body(K, res, max_tris=None, lump_cap=None):
    """K.Body subclass (local; the core class is untouched). Below the
    metaball resolution floor the pass runs scaled up and the mesh is
    scaled back; max_tris caps the decimation target; lump_cap caps the
    core's cloud displacement (which it sizes from the animal's rz)."""

    class _Body(K.Body):
        def build_mesh(self, name, target_tris, lump=0.0, lump_scale=1.0):
            if max_tris is not None:
                target_tris = min(target_tris, max_tris)
            if lump_cap is not None:
                lump = min(lump, lump_cap)
            if self.res >= _MB_MIN_RES:
                return K.Body.build_mesh(self, name, target_tris, lump, lump_scale)
            F = _MB_MIN_RES / self.res
            saved = (self.elems, self.res)
            self.elems = [(t, co * F, r * F, size, q) for t, co, r, size, q in self.elems]
            self.res = self.res * F
            try:
                ob = K.Body.build_mesh(self, name, target_tris, lump * F, lump_scale * F)
            finally:
                self.elems, self.res = saved
            ob.data.transform(Matrix.Scale(1.0 / F, 4))
            ob.data.update()
            return ob

    return _Body(res)


def _soft(B, K, obj, bones):
    """Skin a separate mesh smoothly over a subset of B's bones (the core
    capsule solve, run on this mesh alone) and hand it to the core as a
    part under a dummy group the armature ignores."""
    K.P.apply_all(obj)
    names = set(bones)
    sub = [b for b in B.bones if b[0] in names]
    K.skin_weights(obj, sub)
    B.part(obj, SOFT)
    return obj


def _soft_fn(B, obj, fn):
    """Weights from a function of the rest position: fn(co) -> {bone: w}."""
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


def _carrier(B, name, body_bone="pelvis", eps=1e-4):
    """A still child of the body bone that carries its animated accessory
    bones (fins, palps, sacs). The core skin solve blends a body bone's
    distal vertices up to 50/50 with its nearest child bone; with the
    accessories parented here, that child is this bone (same capsule,
    radius a hair smaller: never primary, always the nearest child), so
    the body no longer swings with a palp or a fin. Never keyed. Add it
    before the accessories."""
    for b in B.bones:
        if b[0] == body_bone:
            B.bone(name, b[1], b[2], body_bone, b[4] - eps, b[5] - eps)
            return name
    raise KeyError(body_bone)


# ─── animation helper ───────────────────────────────────────────────

class Anim:
    """Keys rotations given in WORLD axes relative to the parent's posed
    frame (Q_child_total = Q_parent_total @ q), offsets in world axes of
    the parent's rest frame, and bone scales (across, along, across)."""

    def __init__(self, K, arm):
        self.K, self.arm = K, arm
        self.rest = {b.name: b.matrix_local.to_3x3() for b in arm.data.bones}
        self.head = {b.name: b.head_local.copy() for b in arm.data.bones}
        self.vec = {b.name: (b.tail_local - b.head_local) for b in arm.data.bones}
        self.prev = {}
        self.scaled = set()

    def action(self, name, frames):
        self.K._new_action(self.arm, name, frames)
        self.prev = {}
        self.frames = frames
        # a bone scaled in any action is keyed (1,1,1) in every action, so
        # switching actions never inherits a stale scale
        for bn in self.scaled:
            self.scale(bn, 1, 1.0, 1.0)
            self.scale(bn, frames, 1.0, 1.0)

    def key(self, bone, fr, q=None, dw=None):
        if bone not in self.arm.pose.bones:
            return
        rot = loc = None
        if q is not None:
            M = self.rest[bone]
            ql = (M.transposed() @ q.to_matrix() @ M).to_quaternion()
            pe = self.prev.get(bone)
            e = ql.to_euler('XYZ', pe) if pe is not None else ql.to_euler('XYZ')
            self.prev[bone] = e
            rot = tuple(e)
        if dw is not None:
            loc = tuple(self.rest[bone].transposed() @ Vector(dw))
        self.K._k(self.arm, bone, fr, rot=rot, loc=loc)

    def scale(self, bone, fr, across, along):
        if bone not in self.arm.pose.bones:
            return
        self.scaled.add(bone)
        pb = self.arm.pose.bones[bone]
        pb.scale = (across, along, across)
        pb.keyframe_insert("scale", frame=fr)

    def scale3(self, bone, fr, sx, sy, sz):
        """Bone-local scale (Y = along the bone)."""
        if bone not in self.arm.pose.bones:
            return
        self.scaled.add(bone)
        pb = self.arm.pose.bones[bone]
        pb.scale = (sx, sy, sz)
        pb.keyframe_insert("scale", frame=fr)

    def world(self, Qp, tp, pivot, x):
        return pivot + tp + Qp @ (Vector(x) - pivot)


def _anim_order(A, fns):
    """Declare scaled bones up front so every action keys them."""
    for bn in fns:
        A.scaled.add(bn)


# ─── geometry helpers ───────────────────────────────────────────────

def _tube(K, pts, radii, mat, seg=8, name="tube", smooth=70):
    o = K.P.tube_path(name, [Vector(v) for v in pts], radii[0], seg, radii=list(radii))
    K.P.shade_smooth_auto(o, smooth)
    K.P.assign(o, mat)
    return o


def _ell(K, c, semi, mat, seg=12, rings=8, rot=None, name="ell"):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=1.0, location=(0, 0, 0), segments=seg, ring_count=rings)
    o = bpy.context.active_object
    o.name = name
    o.data.transform(Matrix.Diagonal((*semi, 1.0)))
    if rot is not None:
        o.data.transform(rot.to_matrix().to_4x4())
    o.data.transform(Matrix.Translation(Vector(c)))
    K.P.shade_smooth_auto(o, 70)
    K.P.assign(o, mat)
    return o


def _grid(K, fn, nu, nv, mat, closed_v=False, thick=0.0, offset=0.0, name="grid", smooth=70):
    """Surface from fn(u, v) -> Vector over u in [0,1] (nu steps) and v in
    [0,1] (nv steps, wrapped when closed_v); optional solidify."""
    bm = bmesh.new()
    nvv = nv if closed_v else nv + 1
    rows = [[bm.verts.new(fn(i / nu, j / nv)) for j in range(nvv)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            j1 = (j + 1) % nv if closed_v else j + 1
            bm.faces.new((rows[i][j], rows[i + 1][j], rows[i + 1][j1], rows[i][j1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = K.P.mesh_object(name, bm)
    if thick:
        so = o.modifiers.new("so", 'SOLIDIFY')
        so.thickness = thick
        so.offset = offset
        K.P.apply_all(o)
    K.P.shade_smooth_auto(o, smooth)
    K.P.assign(o, mat)
    return o


def _strip(K, pts, widths, udirs, thick, mat, nv=2, name="strip", thin_edge=0.35):
    """Flat ribbon along a polyline: width vector udirs[i] * widths[i]
    across, thickness `thick` (thinning to thin_edge x at the margins)."""
    pts = [Vector(v) for v in pts]
    n = len(pts)
    bm = bmesh.new()
    top, bot = [], []
    for i, c in enumerate(pts):
        t = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
        u = Vector(udirs[i])
        u = (u - t * u.dot(t)).normalized()
        nrm = t.cross(u).normalized()
        rt, rb = [], []
        for j in range(nv + 1):
            s = -1.0 + 2.0 * j / nv
            h = thick * 0.5 * (thin_edge + (1 - thin_edge) * (1 - s * s))
            base = c + u * (s * widths[i] * 0.5)
            rt.append(bm.verts.new(base + nrm * h))
            rb.append(bm.verts.new(base - nrm * h))
        top.append(rt)
        bot.append(rb)
    for i in range(n - 1):
        for j in range(nv):
            bm.faces.new((top[i][j], top[i + 1][j], top[i + 1][j + 1], top[i][j + 1]))
            bm.faces.new((bot[i][j + 1], bot[i + 1][j + 1], bot[i + 1][j], bot[i][j]))
        bm.faces.new((top[i][0], bot[i][0], bot[i + 1][0], top[i + 1][0]))
        bm.faces.new((top[i + 1][nv], bot[i + 1][nv], bot[i][nv], top[i][nv]))
    for k in (0, n - 1):
        for j in range(nv):
            bm.faces.new((top[k][j], top[k][j + 1], bot[k][j + 1], bot[k][j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = K.P.mesh_object(name, bm)
    K.P.shade_smooth_auto(o, 75)
    K.P.assign(o, mat)
    return o


def _membrane_sheet(K, outline, z_fn, thick, mat, nu=8, nv=10, name="fin"):
    """Fin / sail membrane from a closed-ish outline in XY given as a
    function outline(v) -> (root(v), tip(v)): u runs root -> free edge.
    z_fn(u, v, p) lifts points (camber / droop)."""
    def fn(u, v):
        r0, r1 = outline(v)
        p = Vector(r0).lerp(Vector(r1), u)
        p.z += z_fn(u, v, p)
        return p
    return _grid(K, fn, nu, nv, mat, thick=thick, offset=0.0, name=name, smooth=80)


def _lathe(K, prof, seg, mat, name="lathe", smooth=60):
    o = K.P.lathe(name, prof, seg, axis='Z')
    K.P.shade_smooth_auto(o, smooth)
    K.P.assign(o, mat)
    return o


def _frame_to(o, base, zdir, xdir=None):
    """Move a mesh built around the origin / +Z so +Z -> zdir at base."""
    zd = Vector(zdir).normalized()
    if xdir is None:
        rot = Z.rotation_difference(zd).to_matrix()
    else:
        xd = Vector(xdir)
        xd = (xd - zd * xd.dot(zd)).normalized()
        yd = zd.cross(xd)
        rot = Matrix((xd, yd, zd)).transposed()
    o.data.transform(Matrix.Translation(Vector(base)) @ rot.to_4x4())
    return o


# ─── materials (built per build from K.R helpers; no core changes) ───

def _tissue(K, key, tint, rough=0.42, coat=(0.35, 0.18), bands=0.0, band_m=0.03, var=0.12,
            edge_rgb=None, edge=0.3):
    """Pale soft tissue (tendrils, palps, cords): noise-varied tint,
    optional fine bands (nematocyst batteries, collagen crimp)."""
    R = K.R
    m, nt, b, tc = R._new("Tissue_" + key)
    n = R._noise(nt, tc, 1.0 / max(band_m * 3, 1e-3), 4.0, 0.55)
    col = R._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * (1 - var) for c in _lin(tint))),
                                        (0.75, tuple(min(1.0, c * (1 + var)) for c in _lin(tint)))])
    if bands:
        wv = nt.nodes.new("ShaderNodeTexWave")
        wv.wave_type = 'BANDS'
        wv.bands_direction = 'Z'
        wv.inputs["Scale"].default_value = 1.0 / max(band_m, 1e-4)
        wv.inputs["Distortion"].default_value = 1.5
        nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
        bnd = R._math(nt, 'MULTIPLY_ADD', wv.outputs["Fac"], bands)
        bnd.node.inputs[2].default_value = 1.0 - bands
        cc = nt.nodes.new("ShaderNodeCombineColor")
        for ch in ("Red", "Green", "Blue"):
            nt.links.new(bnd, cc.inputs[ch])
        col = R._mix_rgb(nt, 1.0, col, cc.outputs["Color"], 'MULTIPLY')
    nt.links.new(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    b.inputs["IOR"].default_value = 1.4
    R.glaze(m, coat, ior=1.4)
    if edge_rgb:
        R.thin_edges(m, edge_rgb, amount=edge)
    return m


def _glow(K, key, glow_rgb, body, strength=3.0):
    """Photophore / light organ (luciferin + O2 -> oxyluciferin*): the
    core biolum recipe with a species body tint."""
    return K.R.biolum(key, glow_rgb, strength=strength, body=body)


def _isoline(K, nt, tc, scale, width, detail=3.0, distortion=0.4, seed_off=0.0, stretch=None):
    """Meandering line field: 1 on the n = 0.5 contour of an fBm noise,
    falling to 0 at `width` (in noise units) -- vessel-like wandering
    lines, unlike the cell polygons of a Voronoi edge. stretch=(sx, sy,
    sz) scales the lookup (sz < 1 runs the lines along Z)."""
    R = K.R
    n = R._node(nt, "ShaderNodeTexNoise", Scale=scale, Detail=detail, Roughness=0.5, Distortion=distortion)
    if seed_off:
        n.noise_dimensions = '4D'
        n.inputs["W"].default_value = seed_off
    if stretch:
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = stretch
        nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], n.inputs["Vector"])
    else:
        nt.links.new(tc.outputs["Object"], n.inputs["Vector"])
    d = R._math(nt, 'ABSOLUTE', R._math(nt, 'SUBTRACT', n.outputs["Fac"], 0.5))
    mr = R._node(nt, "ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.0
    mr.inputs["From Max"].default_value = width
    mr.inputs["To Min"].default_value = 1.0
    mr.inputs["To Max"].default_value = 0.0
    nt.links.new(d, mr.inputs["Value"])
    return mr.outputs["Result"]


def _vessels(K, nt, tc, vein_m, stretch=None):
    """Two-scale vessel net: main vessels + a fainter capillary net."""
    R = K.R
    v1 = _isoline(K, nt, tc, 1.0 / max(vein_m, 1e-4), 0.022, stretch=stretch)
    v2 = _isoline(K, nt, tc, 2.6 / max(vein_m, 1e-4), 0.018, detail=2.0, seed_off=3.7)
    return R._math(nt, 'MAXIMUM', v1, R._math(nt, 'MULTIPLY', v2, 0.45))


def _gas_bladder_mat(K, key, tint, vein_rgb, glow_rgb=None, glow_strength=1.0, z_lo=0.0, z_hi=1.0,
                     vein_m=0.09, blotch=None, coat=(0.5, 0.12), rough=0.32, stretch=None):
    """Thin protein / polysaccharide gas-bladder wall: pale, taut, faintly
    wet; a branching vessel net (Voronoi edges), mottling, optional sick
    blotches; optional internal glow seen through the wall (emission
    strongest low in the bladder, where the light organ sits, and along
    the vessels that pipe it)."""
    R = K.R
    m, nt, b, tc = R._new("Bladder_" + key)
    n = R._noise(nt, tc, 1.0 / max(vein_m * 1.4, 1e-3), 5.0, 0.55)
    col = R._ramp(nt, n.outputs["Fac"], [(0.28, tuple(c * 0.86 for c in _lin(tint))),
                                        (0.72, tuple(min(1.0, c * 1.06) for c in _lin(tint)))])
    veins = _vessels(K, nt, tc, vein_m, stretch)
    col = R._mix_rgb(nt, R._math(nt, 'MULTIPLY', veins, 0.55), col, _lin(vein_rgb))
    if blotch:
        n3 = R._noise(nt, tc, 1.0 / max(vein_m * 0.8, 1e-3), 3.0, 0.6)
        bm_ = R._ramp(nt, n3.outputs["Fac"], [(0.5, (0, 0, 0)), (0.68, (1, 1, 1))])
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(bm_, sep.inputs["Color"])
        col = R._mix_rgb(nt, R._math(nt, 'MULTIPLY', sep.outputs["Red"], 0.6), col, _lin(blotch))
    nt.links.new(col, b.inputs["Base Color"])
    R._chain_normal(nt, b, veins, 0.18, distance=0.002)
    b.inputs["Roughness"].default_value = rough
    b.inputs["IOR"].default_value = 1.38
    if glow_rgb:
        sxyz = nt.nodes.new("ShaderNodeSeparateXYZ")
        nt.links.new(tc.outputs["Object"], sxyz.inputs["Vector"])
        hz = R._node(nt, "ShaderNodeMapRange")
        hz.inputs["From Min"].default_value = z_lo
        hz.inputs["From Max"].default_value = z_hi
        hz.inputs["To Min"].default_value = 1.0
        hz.inputs["To Max"].default_value = 0.0
        nt.links.new(sxyz.outputs["Z"], hz.inputs["Value"])
        hz2 = R._math(nt, 'POWER', hz.outputs["Result"], 1.6)
        mod = R._math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.6)
        mod.node.inputs[2].default_value = 0.55
        g = R._math(nt, 'ADD', R._math(nt, 'MULTIPLY', hz2, mod), 0.06)
        # vessels pipe a little of it up the wall (light-pipe tissue)
        vw = R._math(nt, 'MULTIPLY_ADD', hz.outputs["Result"], 0.25)
        vw.node.inputs[2].default_value = 0.06
        g = R._math(nt, 'ADD', g, R._math(nt, 'MULTIPLY', veins, vw), clamp=True)
        em = R._mix_rgb(nt, g, (0, 0, 0), _lin(glow_rgb))
        nt.links.new(em, b.inputs["Emission Color"])
        b.inputs["Emission Strength"].default_value = glow_strength
    R.glaze(m, coat, ior=1.38)
    return m


def _dark(K, key, rgb, rough=0.5, coat=(0.15, 0.3)):
    R = K.R
    m, nt, b, tc = R._new("Dark_" + key)
    n = R._noise(nt, tc, 300.0, 4.0, 0.5)
    nt.links.new(R._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.8 for c in _lin(rgb))),
                                               (0.7, tuple(min(1.0, c * 1.15) for c in _lin(rgb)))]),
                 b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    R.glaze(m, coat)
    return m


def _skin_mod(sid):
    return bpy.data.materials.get(f"Skin_{sid}")


def _dry_skin(sid, rough_mul=0.8, rough_add=0.2):
    """The core makes floater skins wet (scan roughness x0.6 + 0.05);
    put a dry-ground animal back to the normal x0.8 + 0.2 response."""
    m = _skin_mod(sid)
    if m is None:
        return
    for n in m.node_tree.nodes:
        if n.type == 'MATH' and n.operation == 'MULTIPLY_ADD' and not n.inputs[1].is_linked and \
                abs(n.inputs[1].default_value - 0.6) < 1e-6 and abs(n.inputs[2].default_value - 0.05) < 1e-6:
            n.inputs[1].default_value = rough_mul
            n.inputs[2].default_value = rough_add


def _skin_relief_scale(sid, tiles_per_m):
    """The core box-projects the hide scan at <= 60 tiles/m; cm-scale
    animals need the true (finer) scale."""
    m = _skin_mod(sid)
    if m is None:
        return
    for n in m.node_tree.nodes:
        if n.type == 'MAPPING':
            n.inputs["Scale"].default_value = (tiles_per_m,) * 3


# ════════════════════════════════════════════════════════════════════
#  ANI_BONE_LANTERN
# ════════════════════════════════════════════════════════════════════

_BL_GLOW = (0.3, 0.62, 1.0)


def _catmull(pts, x):
    """Catmull-Rom through (x, y) points sorted by x."""
    if x <= pts[0][0]:
        return pts[0][1]
    if x >= pts[-1][0]:
        return pts[-1][1]
    for i in range(len(pts) - 1):
        if pts[i][0] <= x <= pts[i + 1][0]:
            break
    p0 = pts[max(i - 1, 0)][1]
    p1, p2 = pts[i][1], pts[i + 1][1]
    p3 = pts[min(i + 2, len(pts) - 1)][1]
    u = (x - pts[i][0]) / max(pts[i + 1][0] - pts[i][0], 1e-9)
    return 0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u +
                  (-p0 + 3 * p1 - 3 * p2 + p3) * u ** 3)


# a balloon under load: narrow at the hanging collar, widest high up,
# a round crown (the natural shape of a gas bag carrying a weight)
_BL_PROF = [(0.0, 0.1), (0.05, 0.3), (0.14, 0.58), (0.28, 0.83), (0.43, 0.96), (0.58, 1.0), (0.71, 0.97),
            (0.81, 0.88), (0.89, 0.73), (0.95, 0.52), (0.985, 0.28), (1.0, 0.0)]


def _bl_r(t):
    """Bladder radius profile (t = 0 base collar .. 1 crown)."""
    return 0.336 * max(_catmull(_BL_PROF, t), 0.0)


def plan_bone_lantern(sid, p, f, mats, K):
    """Pneumatophore-like hydrogen float over a tiny body. 0.68 m across:
    ~190 L of H2 lifts ~0.2 kg (0.15 kg of meat + wall + tendrils)."""
    P = K.P
    zb, zt = 1.585, 2.33                 # bladder base / crown
    zc = 1.52                            # body centre
    B = _body(K, 0.0045, max_tris=3500, lump_cap=0.0008)
    # body: small gondola, a collar into the float, ring-mouth lobes
    B.ellipsoid((0, 0, zc), (0.05, 0.045, 0.055))
    B.ellipsoid((0.006, 0, zc + 0.02), (0.042, 0.038, 0.04))
    B.ball((0, 0, zb - 0.004), 0.036)
    for k in range(6):
        a = TAU * k / 6
        B.ball((math.cos(a) * 0.024, math.sin(a) * 0.024, zc - 0.05), 0.012)
    B.bone("pelvis", (0, 0, zc - 0.058), (0, 0, zb), "root", 0.07)
    B.bone("bladder", (0, 0, zb), (0, 0, zt), "pelvis", 0.0)
    mouth = K._blob((0, 0, zc - 0.062), (0.013, 0.013, 0.004), mats["slit"])
    B.part(mouth, "pelvis")

    # the float: a lathe with eight faint meridional tension bands
    prof = [(zb + (zt - zb) * (i / 28), _bl_r(i / 28)) for i in range(29)]
    blad_mat = _gas_bladder_mat(K, sid, (0.8, 0.76, 0.66), (0.55, 0.47, 0.37), glow_rgb=_BL_GLOW,
                                glow_strength=1.3, z_lo=zb + 0.05, z_hi=zb + 0.45, vein_m=0.1,
                                stretch=(1.0, 1.0, 0.4))
    bl = P.lathe("bladder", prof, 48, axis='Z')
    for v in bl.data.vertices:
        t = min(max((v.co.z - zb) / (zt - zb), 0.0), 1.0)
        a = math.atan2(v.co.y, v.co.x)
        k = 1.0 + 0.012 * math.cos(8 * a) * math.sin(math.pi * t)
        v.co.x *= k
        v.co.y *= k * 0.97
    P.shade_smooth_auto(bl, 60)
    P.assign(bl, blad_mat)
    B.part(bl, "bladder")

    # six photophores ringing the collar, aimed down and out over the
    # tendrils: the lantern that draws microfauna (and lights the float
    # from below, so the whole bladder glows cold blue at night)
    glow = _glow(K, "BL_" + sid, _BL_GLOW, (0.72, 0.84, 0.95), strength=3.0)
    for k in range(6):
        a = TAU * k / 6 + math.pi / 6
        radial = Vector((math.cos(a), math.sin(a), 0))
        nrm = (radial * 0.75 - Z * 0.66).normalized()
        base = radial * 0.036 + Vector((0, 0, zb - 0.012))
        lens = P.lathe("photophore", [(0.0, 0.0105), (0.004, 0.0095), (0.0075, 0.0055), (0.009, 0.0)], 12,
                       axis='Z')
        _frame_to(lens, base - nrm * 0.003, nrm)
        P.shade_smooth_auto(lens, 70)
        P.assign(lens, glow)
        B.part(lens, "pelvis")

    # tendrils: nematocyst-banded, lure beads on four tips
    tmat = _tissue(K, "BLt_" + sid, (0.84, 0.82, 0.76), rough=0.32, coat=(0.5, 0.1), bands=0.16,
                   band_m=0.022, edge_rgb=(0.92, 0.92, 0.9), edge=0.2)
    lure = _glow(K, "BLl_" + sid, _BL_GLOW, (0.75, 0.86, 0.96), strength=2.2)
    rnd = random.Random(7)
    tendrils = []
    nt_ = 7
    for k in range(nt_):
        a = TAU * k / nt_ + 0.3
        ln = 0.58 + 0.38 * ((k * 0.618) % 1.0)
        d = Vector((math.cos(a), math.sin(a), 0))
        ph = rnd.uniform(0, TAU)
        pts, radii = [], []
        for i in range(13):
            u = i / 12
            off = 0.026 + 0.07 * u + 0.012 * math.sin(3.0 * u + ph)
            side = Vector((-d.y, d.x, 0)) * 0.02 * math.sin(2.2 * u + ph)
            pts.append(d * off + side + Vector((0, 0, zc - 0.045 - ln * u)))
            radii.append(0.0045 * (1 - u) + 0.0012 * u)
        tb = _tube(K, pts, radii, tmat, seg=7, name="tendril")
        chain = []
        prev = "pelvis"
        for j in range(4):
            name = f"tendril_{k}_{j}"
            B.bone(name, pts[j * 3], pts[j * 3 + 3], prev, 0.004)
            chain.append(name)
            prev = name
        _soft(B, K, tb, ["pelvis"] + chain)
        if k % 2 == 0:
            tip = pts[-1]
            bead = _ell(K, tip + Vector((0, 0, 0.004)), (0.0055, 0.0055, 0.011), lure, seg=10, rings=6,
                        name="lure")
            B.part(bead, chain[-1])
        tendrils.append(chain)

    info = dict(body_z=zc, rz=0.06, ry=0.05, legs=[], floater=True, tendrils=tendrils, zb=zb, zt=zt,
                z_bottom=zc - 0.058, animate=anim_bone_lantern)
    return B, info


def _tendril_keys(A, fr, chains, t, amp, trail, speed=1.0, droop=None):
    """Pendulum sway with phase lag down each chain; `trail` swings the
    chains back (-X) as drag would; droop(j) overrides per-joint pitch."""
    for k, ch in enumerate(chains):
        ph = k * 1.7
        for j, bn in enumerate(ch):
            g = 1.0 + 0.6 * j
            ax = amp * g * math.sin(speed * t - 0.8 * j + ph)
            ay = amp * g * math.cos(speed * t - 0.7 * j + ph * 1.3)
            q = _qa(X, ax) @ _qa(Y, ay + (trail * (1.0 if j == 0 else 0.35)))
            if droop is not None:
                q = droop(k, j) @ q
            A.key(bn, fr, q=q)


def anim_bone_lantern(arm, info, p, K):
    A = Anim(K, arm)
    _anim_order(A, ["bladder"])
    ch = info["tendrils"]
    # idle: slow bob and yaw, the float breathes, tendrils sway
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = TAU * (fr - 1) / 96
        A.key("pelvis", fr, q=_qa(Z, 0.08 * math.sin(t)) @ _qa(X, 0.025 * math.sin(t + 0.5)),
              dw=(0.012 * math.sin(t), 0.01 * math.sin(t + 1.0), 0.02 * math.sin(2 * t)))
        A.key("bladder", fr, q=_qa(Y, 0.02 * math.sin(t + 1.2)))
        A.scale("bladder", fr, 1.0 + 0.01 * math.sin(2 * t), 1.0 - 0.012 * math.sin(2 * t))
        _tendril_keys(A, fr, ch, t, 0.035, 0.0)
    # drift: leans into the drift, tendrils trail and ripple
    for name, cyc, lean, trail, amp, sp in (("A_Walk", 80, 0.1, 0.32, 0.05, 1.0),
                                            ("A_Run", 48, 0.2, 0.7, 0.07, 2.0)):
        A.action(name, cyc + 1)
        for fr in range(1, cyc + 2):
            t = TAU * (fr - 1) / cyc
            A.key("pelvis", fr, q=_qa(Y, lean + 0.03 * math.sin(t)) @ _qa(X, 0.03 * math.sin(t + 0.7)),
                  dw=(0.0, 0.0, 0.03 * math.sin(2 * t)))
            A.key("bladder", fr, q=_qa(Y, -0.03 * math.sin(t + 0.4)))
            sq = 0.02 * math.sin(2 * t) * sp
            A.scale("bladder", fr, 1.0 + sq * 0.6, 1.0 - sq)
            _tendril_keys(A, fr, ch, t * (2 if sp > 1 else 1), amp, trail, speed=1.0)
    # death: the float vents and slumps onto the body like an emptied
    # bag; the body drops and the tendrils splay flat around it
    A.action("A_Death", 41)
    # the tendril roots (pelvis-weighted) hang ~6 cm under the gondola:
    # the body comes to rest propped on them, not through the ground
    drop = info["z_bottom"] - 0.07
    bag_sink = (info["zb"] - drop) - 0.02        # bag base from the gondola top to ~2 cm
    for fr in (1, 4, 8, 12, 16, 20, 24, 28, 32, 36, 41):
        u = (fr - 1) / 40
        s = _ease(u * 1.25)
        sag = _ease((fr - 3) / 26)
        shake = 0.06 * math.sin(fr * 1.9) * (1 - _ease((fr - 1) / 14))
        Qp = _qa(X, 0.08 * sag + shake) @ _qa(Y, 0.06 * sag)
        A.key("pelvis", fr, q=Qp, dw=(0.04 * s, 0.02 * s, -drop * s))
        # vented: the empty wall spreads out thin (a 0.68 m bag lies ~0.9 m
        # across) and settles over the body onto the ground, a flat sheet
        # with the gondola as the hump under it
        A.key("bladder", fr, q=_qa(Y, 0.07 * sag) @ _qa(X, -0.05 * sag), dw=(0.0, 0.0, -bag_sink * sag))
        A.scale("bladder", fr, 1.0 + 0.3 * sag, 1.0 - 0.78 * sag)
        for k, chn in enumerate(ch):
            a = TAU * k / len(ch) + 0.3
            out = Vector((math.cos(a), math.sin(a), -0.045)).normalized()
            D = A.vec[chn[0]].normalized().rotation_difference(out)
            tgt = Qp.inverted() @ D
            wob = 0.05 * (1 - s) * math.sin(u * 9 + k)
            A.key(chn[0], fr, q=QI.slerp(tgt, s) @ _qa(X, wob))
            for j, bn in enumerate(chn[1:]):
                A.key(bn, fr, q=_qa(Z, (0.14 if k % 2 else -0.14) * s) @ _qa(Y, wob * (j + 1)))


# ════════════════════════════════════════════════════════════════════
#  shared swarm helpers
# ════════════════════════════════════════════════════════════════════

def _scatter(n, center, radii, min_sep, seed):
    """n points in an ellipsoid, no two closer than min_sep."""
    rnd = random.Random(seed)
    pts = []
    tries = 0
    while len(pts) < n and tries < 40000:
        tries += 1
        v = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1)))
        if v.length > 1.0:
            continue
        q = Vector(center) + Vector((v.x * radii[0], v.y * radii[1], v.z * radii[2]))
        if all((q - o).length >= min_sep for o in pts):
            pts.append(q)
    return pts


def _frame_q(fwd, up_hint=Z):
    """Quaternion taking local X -> fwd, Z -> as close to up_hint as fits."""
    fwd = Vector(fwd).normalized()
    side = Vector(up_hint).cross(fwd)
    if side.length < 1e-6:
        side = Y.copy()
    side.normalize()
    up = fwd.cross(side).normalized()
    return Matrix((fwd, side, up)).transposed().to_quaternion(), side, up


def _lumpy_lathe(K, prof, base, height, radius, seg, rings, mat, lump, seed, name="bladder"):
    """Gas bag from a radius profile, with low-frequency lumps (a bag that
    is not quite full: wrinkles where the wall sags)."""
    from mathutils import noise
    base = Vector(base)
    pr = [(height * i / rings, radius * max(_catmull(prof, i / rings), 0.0)) for i in range(rings + 1)]
    o = K.P.lathe(name, pr, seg, axis='Z')
    off = Vector((seed * 3.1, seed * 1.7 + 0.3, seed * 2.3 + 0.7))
    for v in o.data.vertices:
        t = min(max(v.co.z / height, 0.0), 1.0)
        w = math.sin(math.pi * t) ** 0.7
        nv = noise.noise(Vector((v.co.x, v.co.y, v.co.z)) * (2.4 / radius) + off)
        k = 1.0 + lump * nv * w
        v.co.x *= k
        v.co.y *= k
        v.co.z += lump * 0.35 * radius * nv * w
    o.data.transform(Matrix.Translation(base))
    K.P.shade_smooth_auto(o, 60)
    K.P.assign(o, mat)
    return o


def _skin_dots(sid, K, rgb, cell_m, frac, size, strength):
    """Scattered photophore dots in the species skin (Voronoi cells, a
    random fraction lit): emission only, the hide stays as built."""
    m = _skin_mod(sid)
    if m is None:
        return
    R = K.R
    nt = m.node_tree
    b = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if b is None:
        return
    tc = next((n for n in nt.nodes if n.type == 'TEX_COORD'), None) or nt.nodes.new("ShaderNodeTexCoord")
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.feature = 'F1'
    vo.inputs["Scale"].default_value = 1.0 / cell_m
    nt.links.new(tc.outputs["Object"], vo.inputs["Vector"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vo.outputs["Color"], sep.inputs["Color"])
    keep = R._math(nt, 'GREATER_THAN', sep.outputs["Red"], 1.0 - frac)
    mr = R._node(nt, "ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = size * 0.5
    mr.inputs["From Max"].default_value = size
    mr.inputs["To Min"].default_value = 1.0
    mr.inputs["To Max"].default_value = 0.0
    nt.links.new(vo.outputs["Distance"], mr.inputs["Value"])
    mask = R._math(nt, 'MULTIPLY', keep, mr.outputs["Result"])
    nt.links.new(R._mix_rgb(nt, mask, (0, 0, 0), _lin(rgb)), b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = strength


def _splay_keys(A, fr, chains, centre_dirs, Qparent, s, z_slope=-0.045, wob=0.0):
    """Lay tendril chains out flat around a fallen body: first bone turned
    to the outward direction (in world), the rest curled a little."""
    for k, chn in enumerate(chains):
        out = Vector(centre_dirs[k])
        out = Vector((out.x, out.y, 0.0)).normalized()
        out = Vector((out.x, out.y, z_slope)).normalized()
        D = A.vec[chn[0]].normalized().rotation_difference(out)
        tgt = Qparent.inverted() @ D
        A.key(chn[0], fr, q=QI.slerp(tgt, s) @ _qa(X, wob * math.sin(k + fr * 0.4)))
        for j, bn in enumerate(chn[1:]):
            A.key(bn, fr, q=_qa(Z, (0.16 if k % 2 else -0.16) * s))


# ════════════════════════════════════════════════════════════════════
#  PRD_CARRION_CHOIR
# ════════════════════════════════════════════════════════════════════

_CC_GLOW = (0.3, 0.6, 1.0)
# a smaller, slacker bag than the Bone Lantern's: rounder, shorter
_CC_PROF = [(0.0, 0.11), (0.06, 0.42), (0.18, 0.78), (0.36, 0.96), (0.55, 1.0), (0.72, 0.93), (0.86, 0.74),
            (0.95, 0.44), (1.0, 0.0)]


def plan_carrion_choir(sid, p, f, mats, K):
    """A flock of small H2 bladders (0.38-0.55 m; ~30-80 L, 35-90 g of
    lift each) over 8 cm spongy bodies (~0.25 L at Bone Lantern density,
    ~50 g). Each body carries a pair of cold blue resonator sacs:
    inflatable air sacs like a frog's vocal sacs, the animals' layered
    low calls, lit from inside."""
    P = K.P
    n = int(f.get("bladder_flock", 8))
    rnd = random.Random(11)
    zc = 1.55
    cols = _scatter(n, (0, 0, zc), (1.2, 1.0, 0.32), 0.64, 5)
    B = _body(K, 0.004, max_tris=3600, lump_cap=0.0008)
    B.bone("pelvis", (0, 0, zc - 0.08), (0, 0, zc + 0.08), "root", -0.05)
    blad = _gas_bladder_mat(K, sid, (0.76, 0.72, 0.58), (0.5, 0.43, 0.3), vein_m=0.06, blotch=(0.6, 0.58, 0.38),
                            coat=(0.4, 0.15), rough=0.36)
    sac = _glow(K, "CC_" + sid, _CC_GLOW, (0.6, 0.72, 0.86), strength=1.6)
    tmat = _tissue(K, "CCt_" + sid, (0.74, 0.7, 0.6), rough=0.4, coat=(0.4, 0.14), bands=0.1, band_m=0.018)
    members = []
    for i, c in enumerate(cols):
        sc = rnd.uniform(0.8, 1.15)
        r = 0.24 * sc
        bs = 0.8 * sc       # body scale: the body stays small under the bag
        hb = 1.75 * r
        yaw = rnd.uniform(0, TAU)
        side = Vector((math.cos(yaw), math.sin(yaw), 0))
        B.ellipsoid(c + Vector((0, 0, -0.05 * bs)), (0.042 * bs, 0.038 * bs, 0.05 * bs))
        B.ball(c + Vector((0, 0, -0.004)), 0.03 * bs)
        for k in range(5):
            a = TAU * k / 5 + yaw
            B.ball(c + Vector((math.cos(a) * 0.018 * bs, math.sin(a) * 0.018 * bs, -0.097 * bs)), 0.009 * bs)
        mb = f"m{i}"
        B.bone(mb, c + Vector((0, 0, -0.105 * bs)), c, "root", 0.06 * bs)
        B.bone(mb + "_bl", c, c + Vector((0, 0, hb)), mb, 0.0)
        B.bone(mb + "_sac", c + Vector((0, 0, -0.02 * bs)), c + Vector((0, 0, -0.075 * bs)), mb, -0.03)
        mouth = K._blob(c + Vector((0, 0, -0.106 * bs)), (0.01 * bs, 0.01 * bs, 0.003 * bs), mats["slit"])
        B.part(mouth, mb)
        bl = _lumpy_lathe(K, _CC_PROF, c, hb, r, 26, 15, blad, 0.07, i + 1)
        B.part(bl, mb + "_bl")
        for sg in (-1, 1):
            o = _ell(K, c + side * (sg * 0.05 * bs) + Vector((0, 0, -0.046 * bs)),
                     (0.036 * bs, 0.03 * bs, 0.034 * bs), sac, seg=12, rings=8, rot=_qa(Z, yaw), name="sac")
            B.part(o, mb + "_sac")
        chains, dirs = [], []
        for a_ in range(3):
            a = yaw + TAU * a_ / 3 + 0.4
            ln = (0.22 + 0.16 * rnd.random()) * sc
            d = Vector((math.cos(a), math.sin(a), 0))
            ph = rnd.uniform(0, TAU)
            pts, radii = [], []
            for j in range(9):
                u = j / 8
                pts.append(c + d * (0.02 + 0.03 * u) * bs + Vector((-d.y, d.x, 0)) * 0.01 * math.sin(3 * u + ph) +
                           Vector((0, 0, -0.09 * bs - ln * u)))
                radii.append((0.0032 * (1 - u) + 0.0009 * u) * bs)
            tb = _tube(K, pts, radii, tmat, seg=6, name="tendril")
            ch = [f"{mb}_t{a_}_0", f"{mb}_t{a_}_1"]
            B.bone(ch[0], pts[0], pts[4], mb, 0.003)
            B.bone(ch[1], pts[4], pts[8], ch[0], 0.003)
            _soft(B, K, tb, [mb] + ch)
            chains.append(ch)
            dirs.append(d)
        members.append(dict(bone=mb, c=c.copy(), s=bs, hb=hb, chains=chains, dirs=dirs, low=c.z - 0.105 * bs,
                            ph=rnd.uniform(0, TAU), rate=2 + i % 3, st=rnd.randint(0, 9),
                            tilt=(rnd.uniform(-0.4, 0.4), 0.0), fall=rnd.choice((-1, 1)) * rnd.uniform(1.3, 1.45),
                            slide=(rnd.uniform(-0.08, 0.08), rnd.uniform(-0.08, 0.08))))
    info = dict(body_z=zc, rz=0.35, ry=0.3, legs=[], floater=True, members=members, animate=anim_carrion_choir)
    return B, info


def anim_carrion_choir(arm, info, p, K):
    A = Anim(K, arm)
    mem = info["members"]
    _anim_order(A, [m["bone"] + "_bl" for m in mem] + [m["bone"] + "_sac" for m in mem])

    def sac(t, m):
        x = math.sin(m["rate"] * t + m["ph"])
        return 1.0 + 0.26 * max(0.0, x) ** 3

    # idle: each bladder bobs and turns on its own; the sacs swell in
    # staggered rhythms (2, 3 and 4 calls per loop: the layered chord)
    for name, n, lean, trail, k in (("A_Idle", 96, 0.0, 0.0, 1), ("A_Walk", 80, 0.12, 0.3, 1),
                                    ("A_Run", 48, 0.22, 0.65, 2)):
        A.action(name, n + 1)
        for fr in range(1, n + 2, 2):
            t = TAU * (fr - 1) / n
            for m in mem:
                b, ph = m["bone"], m["ph"]
                A.key(b, fr, q=_qa(Z, 0.1 * math.sin(k * t + ph)) @ _qa(Y, lean + 0.04 * math.sin(k * t + ph * 0.7)) @
                      _qa(X, 0.04 * math.sin(k * t + ph * 1.3)),
                      dw=(0.03 * math.sin(k * t + ph), 0.025 * math.cos(k * t + ph * 1.1),
                          0.04 * math.sin(2 * k * t + ph)))
                A.scale(b + "_bl", fr, 1.0 + 0.012 * math.sin(2 * k * t + ph), 1.0 - 0.015 * math.sin(2 * k * t + ph))
                A.scale(b + "_sac", fr, sac(t, m), 1.0)
                _tendril_keys(A, fr, m["chains"], k * t + ph, 0.06, trail)
    # death: the flock drops out of the air one by one; each animal
    # keels over and its vented bag lies flat on the ground beside it,
    # tendrils splayed
    A.action("A_Death", 41)
    for m in mem:
        b, st, sc = m["bone"], m["st"], m["s"]
        drop = m["low"] - 0.046 * sc
        th = m["fall"]
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / max(30 - st, 1), 0.0), 1.0)
            s_ = _ease(u)
            sag = _ease(min(u * 1.4, 1.0))
            Qm = _qa(Z, m["tilt"][0] * s_) @ _qa(X, th * _ease(min(u * 1.15, 1.0)))
            A.key(b, fr, q=Qm, dw=(m["slide"][0] * s_, m["slide"][1] * s_, -drop * s_))
            A.key(b + "_bl", fr, q=_qa(Y, 0.08 * sag))
            # bone-local X ends up vertical once the animal lies on its side
            A.scale3(b + "_bl", fr, 1.0 - 0.72 * sag, 1.0 - 0.12 * sag, 1.0 + 0.28 * sag)
            A.scale(b + "_sac", fr, 1.0 - 0.35 * sag, 1.0)
            _splay_keys(A, fr, m["chains"], m["dirs"], Qm, s_, wob=0.04 * (1 - s_))


# ════════════════════════════════════════════════════════════════════
#  PRD_FOGLEECH_SWARM
# ════════════════════════════════════════════════════════════════════

_FL_GLOW = (0.4, 1.0, 0.5)
# (x along the body / length, width k, thickness k): narrow oral end,
# broad rear, then the posterior sucker
_FL_PROF = [(-0.5, 0.8, 0.9), (-0.36, 0.96, 1.0), (-0.2, 1.0, 1.0), (-0.04, 0.96, 0.95), (0.12, 0.86, 0.9),
            (0.27, 0.7, 0.8), (0.4, 0.5, 0.65), (0.49, 0.32, 0.5)]


def plan_fogleech(sid, p, f, mats, K):
    """Forty thumb-sized (6-8 cm) flattened leeches, each on a pair of
    smoky lateral flight membranes, packed loose enough to read as a
    drifting stain. Faint green photophore dots in the skin (hook)."""
    n = max(int(f.get("leech_swarm", 16)), 40)
    rnd = random.Random(23)
    zc = 1.0
    pts = _scatter(n, (0, 0, zc), (0.55, 0.45, 0.26), 0.075, 9)
    B = _body(K, 0.0012, max_tris=9000, lump_cap=0.0002)
    B.bone("pelvis", (0, 0, zc - 0.05), (0, 0, zc + 0.05), "root", -0.05)
    wing = K.R.membrane("FLw_" + sid, (0.15, 0.15, 0.16), veins=True, vein_rgb=(0.08, 0.08, 0.09), rough=0.35)
    leeches = []
    for i, c in enumerate(pts):
        ln = rnd.uniform(0.06, 0.08)
        wd = ln * 0.27
        th = ln * 0.15
        yaw = rnd.gauss(0.0, 0.6)
        pit = rnd.uniform(-0.25, 0.25)
        fwd = Vector((math.cos(yaw) * math.cos(pit), math.sin(yaw) * math.cos(pit), math.sin(pit)))
        q, side, up = _frame_q(fwd)
        for x, wk, tk in _FL_PROF:
            B.ellipsoid(c + fwd * (x * ln), (ln * 0.11, wd * 0.5 * wk, th * 0.5 * tk), q)
        B.ellipsoid(c - fwd * (0.5 * ln) - up * (th * 0.15), (ln * 0.08, wd * 0.6, th * 0.28), q)
        lb = f"l{i}"
        # a short root bone at mid-body with head and tail halves
        # hanging off it (each member parented to the armature root, so
        # the core skin blend never ties a leech to the swarm centre)
        B.bone(lb, c - fwd * (0.06 * ln), c + fwd * (0.06 * ln), "root", th * 0.9)
        B.bone(lb + "_h", c + fwd * (0.06 * ln), c + fwd * (0.52 * ln), lb, th * 0.9)
        B.bone(lb + "_t", c - fwd * (0.06 * ln), c - fwd * (0.56 * ln), lb, th * 0.9)
        for sg, nm in ((1, "_wl"), (-1, "_wr")):
            # an oval, rippled lateral fringe (cuttlefish-fin-like), not a
            # bird wing: it beats in a wave along its length
            root = c + fwd * (-0.04 * ln) + up * (th * 0.2) + side * (sg * wd * 0.38)
            span = ln * 0.3
            chord = ln * 0.78

            def wfn(u, v, root=root, sg=sg, span=span, chord=chord, fwd=fwd, side=side, up=up):
                cu = chord * (max(1.0 - u ** 2, 0.0) ** 0.5 * 0.94 + 0.06)
                ripple = 0.07 * span * math.sin(TAU * v * 1.5 + 2.0 * u) * u
                return root + fwd * (cu * (0.5 - v)) + side * (sg * span * u) + up * (0.1 * span * u * u + ripple)
            o = _grid(K, wfn, 3, 5, wing, thick=0.0004, name="wing")
            B.bone(lb + nm, root, root + side * (sg * span), lb, -0.02)
            B.part(o, lb + nm)
        fl = Vector((fwd.x, fwd.y, 0.0)).normalized()
        leeches.append(dict(bone=lb, c=c.copy(), fwd=fwd, side=side, up=up, th=th, fl=fl,
                            ph=rnd.uniform(0, TAU), st=rnd.randint(0, 12), roll=rnd.uniform(-0.15, 0.15),
                            curl=rnd.choice((-1, 1)) * rnd.uniform(0.5, 1.0),
                            slide=(rnd.uniform(-0.15, 0.15), rnd.uniform(-0.15, 0.15))))
    info = dict(body_z=zc, rz=0.3, ry=0.25, legs=[], floater=True, leeches=leeches, sid=sid,
                animate=anim_fogleech)
    return B, info


def hook_fogleech(B, info, p, f, mats, K):
    _skin_dots(info.get("sid", "PRD_FOGLEECH_SWARM"), K, _FL_GLOW, 0.0055, 0.5, 0.22, 1.5)


def anim_fogleech(arm, info, p, K):
    A = Anim(K, arm)
    L = info["leeches"]
    # flight: each leech wanders a small loop, rear half undulating, the
    # flight membranes flicker (4-frame beat)
    for name, n, amp, orb, lean, k in (("A_Idle", 96, 0.55, 0.035, 0.0, 1), ("A_Walk", 48, 0.65, 0.05, 0.15, 1),
                                       ("A_Run", 32, 0.8, 0.06, 0.3, 1)):
        A.action(name, n + 1)
        for fr in range(1, n + 2):
            t = TAU * (fr - 1) / n
            fl = amp * math.cos(TAU * (fr - 1) / 4)
            for l in L:
                b, ph = l["bone"], l["ph"]
                if fr % 2 == 1:
                    A.key(b, fr, q=_qa(Z, 0.25 * math.sin(k * t + ph)) @
                          _qa(l["side"], -lean + 0.15 * math.sin(k * t + ph * 0.5)),
                          dw=(orb * math.sin(k * t + ph), orb * 0.8 * math.cos(k * t + ph * 1.3),
                              orb * 0.6 * math.sin(2 * k * t + ph)))
                    A.key(b + "_t", fr, q=_qa(l["up"], 0.35 * math.sin(2 * k * t + ph)))
                    A.key(b + "_h", fr, q=_qa(l["up"], 0.12 * math.sin(2 * k * t + ph + 2.2)))
                A.key(b + "_wl", fr, q=_qa(l["fwd"], fl))
                A.key(b + "_wr", fr, q=_qa(l["fwd"], -fl))
    # death: they drop out of the bank one after another, land flat,
    # curl, membranes splayed
    A.action("A_Death", 41)
    for l in L:
        b, st = l["bone"], l["st"]
        drop = l["c"].z - l["th"] * 0.5 - 0.0035
        D = _qa(l["fl"], l["roll"]) @ l["fwd"].rotation_difference(l["fl"])
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / max(28 - st, 1), 0.0), 1.0)
            s_ = u * u * (2.0 - u)
            tw = 0.5 * math.sin(fr * 1.3 + l["ph"]) * (1 - s_) * (u > 0)
            A.key(b, fr, q=QI.slerp(D, s_) @ _qa(l["up"], tw),
                  dw=(l["slide"][0] * s_, l["slide"][1] * s_, -drop * s_))
            A.key(b + "_t", fr, q=_qa(l["up"], l["curl"] * _ease(u * 1.2)))
            A.key(b + "_h", fr, q=_qa(l["up"], -0.6 * l["curl"] * _ease(u * 1.2)))
            fl = 0.5 * math.cos(fr * 1.6) * (1 - s_)
            A.key(b + "_wl", fr, q=_qa(l["fwd"], fl - 0.1 * s_))
            A.key(b + "_wr", fr, q=_qa(l["fwd"], -fl + 0.1 * s_))


# ════════════════════════════════════════════════════════════════════
#  ANM_LanternMiteSwarm
# ════════════════════════════════════════════════════════════════════

_LM_GLOW = (0.35, 1.0, 0.45)


def plan_lantern_mites(sid, p, f, mats, K):
    """Thirty-two 1.2 cm mites ballooning on silk draglines (spiders and
    mites really disperse this way, lifted by air and the atmospheric
    electric field). The swollen opisthosoma is the lantern: a
    GFP-like (~509 nm) light organ, the bait crafters harvest."""
    P = K.P
    n = 32
    rnd = random.Random(31)
    zc = 1.05
    pts = _scatter(n, (0, 0, zc), (0.62, 0.62, 0.48), 0.1, 13)
    B = _body(K, 0.0007, max_tris=4000, lump_cap=0.00005)
    B.bone("pelvis", (0, 0, zc - 0.05), (0, 0, zc + 0.05), "root", -0.05)
    glow = _glow(K, "LM_" + sid, _LM_GLOW, (0.72, 0.86, 0.62), strength=2.0)
    legm = _dark(K, "LMl_" + sid, (0.17, 0.16, 0.12), rough=0.5)
    silk = _tissue(K, "LMs_" + sid, (0.88, 0.88, 0.84), rough=0.3, coat=(0.6, 0.08), var=0.04)
    mites = []
    for i, c in enumerate(pts):
        s = rnd.uniform(0.85, 1.15)
        yaw = rnd.uniform(0, TAU)
        fwd = Vector((math.cos(yaw), math.sin(yaw), 0.0))
        q, side, up = _frame_q(fwd)
        B.ellipsoid(c + fwd * (0.0032 * s), (0.0034 * s, 0.003 * s, 0.002 * s), q)
        B.ellipsoid(c + fwd * (0.0066 * s) - Z * 0.0003, (0.0013 * s, 0.0011 * s, 0.0009 * s), q)
        mb = f"m{i}"
        B.bone(mb, c - fwd * (0.006 * s), c + fwd * (0.0075 * s), "root", 0.0045 * s)
        ab = _ell(K, c - fwd * (0.0026 * s) + Z * (0.0007 * s), (0.0048 * s, 0.0041 * s, 0.0037 * s), glow,
                  seg=10, rings=6, rot=q, name="lantern")
        B.part(ab, mb)
        for k in range(4):
            ax = (0.0052 - 0.0021 * k) * s
            ang = 0.55 + 0.62 * k
            for sg in (-1, 1):
                out = (fwd * math.cos(ang) + side * (sg * math.sin(ang))).normalized()
                a0 = c + fwd * ax + side * (sg * 0.0022 * s) - Z * 0.0004
                kn = a0 + out * (0.0042 * s) + Z * (0.0017 * s)
                ft = a0 + out * (0.0088 * s) - Z * (0.0024 * s)
                lg = _tube(K, [a0, kn, ft], [0.00036 * s, 0.0003 * s, 0.0002 * s], legm, seg=4, name="leg")
                B.part(lg, mb)
        sp = c - fwd * (0.0064 * s) + Z * (0.0032 * s)
        sdir = (Z + fwd * -0.25).normalized()
        B.bone(mb + "_s", sp, sp + sdir * 0.1, mb, -0.01)
        for sg in (-1, 1):
            ln = rnd.uniform(0.1, 0.2)
            dv = (Z + fwd * -0.25 + side * (sg * rnd.uniform(0.15, 0.4))).normalized()
            bend = side * (sg * 0.02) + fwd * -0.02
            spts = [sp + dv * (ln * u) + bend * (u * u) for u in (0.0, 0.25, 0.5, 0.75, 1.0)]
            th = _tube(K, spts, [0.00028] * 5, silk, seg=4, name="silk")
            B.part(th, mb + "_s")
        mites.append(dict(bone=mb, c=c.copy(), s=s, fwd=fwd, side=side, sdir=sdir, ph=rnd.uniform(0, TAU),
                          st=rnd.randint(0, 10), lay=rnd.uniform(0, TAU),
                          slide=(rnd.uniform(-0.12, 0.12), rnd.uniform(-0.12, 0.12))))
    info = dict(body_z=zc, rz=0.3, ry=0.3, legs=[], floater=True, mites=mites, animate=anim_lantern_mites)
    return B, info


def anim_lantern_mites(arm, info, p, K):
    A = Anim(K, arm)
    M = info["mites"]
    for name, n, amp, lean, k in (("A_Idle", 96, 0.015, 0.0, 1), ("A_Walk", 64, 0.02, 0.25, 1),
                                  ("A_Run", 40, 0.025, 0.5, 1)):
        A.action(name, n + 1)
        for fr in range(1, n + 2, 2):
            t = TAU * (fr - 1) / n
            for m in M:
                b, ph = m["bone"], m["ph"]
                A.key(b, fr, q=_qa(Z, 0.3 * math.sin(k * t + ph)) @ _qa(X, 0.12 * math.sin(k * t + ph * 1.7)),
                      dw=(amp * math.sin(k * t + ph), amp * math.cos(k * t + ph * 0.8),
                          amp * 1.4 * math.sin(2 * k * t + ph)))
                A.key(b + "_s", fr, q=_qa(Y, -lean + 0.1 * math.sin(k * t + ph + 1.0)) @
                      _qa(X, 0.1 * math.cos(k * t + ph)))
    # death: the lines go slack and the mites rain down; silk lies on
    # the ground beside them
    A.action("A_Death", 41)
    for m in M:
        b, st, s = m["bone"], m["st"], m["s"]
        drop = m["c"].z - 0.0026 * s
        # the silk fan settles flat: its plane (draglines + spread) turns
        # horizontal, the slight bow of the lines arching up
        lay = Vector((math.cos(m["lay"]), math.sin(m["lay"]), -0.02)).normalized()
        nrm = m["sdir"].cross(m["side"]).normalized()
        if nrm.dot(-m["fwd"]) < 0:
            nrm = -nrm
        r0 = Matrix((m["sdir"], nrm.cross(m["sdir"]), nrm)).transposed()
        zt = (Z - lay * Z.dot(lay)).normalized()
        r1 = Matrix((lay, zt.cross(lay), zt)).transposed()
        D = (r1 @ r0.transposed()).to_quaternion()
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / max(26 - st, 1), 0.0), 1.0)
            s_ = u * u * (2.0 - u)
            A.key(b, fr, q=_qa(Z, 0.6 * s_ * math.sin(m["ph"])),
                  dw=(m["slide"][0] * s_, m["slide"][1] * s_, -drop * s_))
            Qp = _qa(Z, 0.6 * s_ * math.sin(m["ph"]))
            A.key(b + "_s", fr, q=QI.slerp(Qp.inverted() @ D, _ease(u * 1.15)))


# ════════════════════════════════════════════════════════════════════
#  PRD_GLASSJAW_CLUSTER
# ════════════════════════════════════════════════════════════════════

def _gj_layout(n, rnd):
    """A main chain with two side branches: [pos, heading, parent]."""
    pods = []
    main = min(n, 10)
    pos = Vector((-0.72, -0.12, 0.0))
    hd = 0.25
    for i in range(main):
        if i:
            hd += rnd.uniform(-0.45, 0.45)
            pos = pos + Vector((math.cos(hd), math.sin(hd), 0.0)) * rnd.uniform(0.15, 0.18)
        pods.append([pos.copy(), hd, i - 1])
    k = main
    for bi, sg in ((3, 1), (6, -1)):
        par, hd, pos = bi, pods[bi][1] + sg * 1.25, pods[bi][0].copy()
        for _j in range(3):
            if k >= n:
                break
            hd += rnd.uniform(-0.3, 0.3)
            pos = pos + Vector((math.cos(hd), math.sin(hd), 0.0)) * rnd.uniform(0.14, 0.17)
            pods.append([pos.copy(), hd, par])
            par = k
            k += 1
    return pods


def _gj_valve(K, upper, s, mat, z0, ntooth_seg=24):
    """One opal valve: an elliptical bowl (lower) or dome (upper) whose
    front rim carries interlocking teeth, then a thin solidified wall.
    Built at the origin, +X forward."""
    a, b = 0.062 * s, 0.05 * s
    if upper:
        prof = [(z0 + 0.004 * s, 1.0), (z0 + 0.014 * s, 0.93), (z0 + 0.025 * s, 0.74), (z0 + 0.032 * s, 0.44),
                (z0 + 0.035 * s, 0.0)]
    else:
        prof = [(z0, 1.0), (z0 - 0.008 * s, 0.92), (z0 - 0.015 * s, 0.66), (z0 - 0.018 * s, 0.0)]
    o = K.P.lathe("valve", prof, ntooth_seg, axis='Z')
    rim_z = prof[0][0]
    rnd = random.Random(int(s * 1000) + (7 if upper else 3))
    th = [0.7 + 0.6 * rnd.random() for _ in range(ntooth_seg)]
    for v in o.data.vertices:
        r = math.hypot(v.co.x, v.co.y)
        if r < 1e-6:
            continue
        ang = math.atan2(v.co.y, v.co.x)
        j = int(round(ang / TAU * ntooth_seg)) % ntooth_seg
        # radial ribs (as on a cockle) that end in the rim teeth
        rib = (1.0 if j % 2 == (0 if upper else 1) else -1.0) * r
        k = 1.0 + 0.028 * rib
        v.co.x *= a * k
        v.co.y *= b * k
        v.co.z += (1.0 if upper else -1.0) * 0.0012 * s * rib
        if abs(r - 1.0) < 1e-4 and abs(v.co.z - rim_z) < 0.002 * s:
            front = max(0.0, (math.cos(ang) + 0.25) / 1.25)
            tooth = th[j] if (j % 2 == (0 if upper else 1)) else -0.15
            v.co.z += (-1.0 if upper else 1.0) * 0.011 * s * front * tooth
    so = o.modifiers.new("so", 'SOLIDIFY')
    so.thickness = 0.0026 * s
    so.offset = -1.0 if upper else 1.0
    K.P.apply_all(o)
    K.P.shade_smooth_auto(o, 50)
    K.P.assign(o, mat)
    return o


def plan_glassjaw(sid, p, f, mats, K):
    """Sixteen 12-15 cm jaw pods on the ground, linked by pink collagen
    tendon cords. Each pod is a fleshy foot under two hinged opal valves
    (glassy, translucent beige, serrated rims). The cords are the
    colony's shared tendons: a snap in one pod tugs the next."""
    P = K.P
    n = int(f.get("jaw_pods", 16))
    rnd = random.Random(41)
    lay = _gj_layout(n, rnd)
    B = _body(K, 0.004, max_tris=4200, lump_cap=0.0006)
    B.bone("pelvis", (0, 0, 0.02), (0, 0, 0.12), "root", -0.05)
    cord_mat = K.R.membrane("GJc_" + sid, (0.86, 0.52, 0.56), veins=False, rough=0.3)
    K.R.glaze(cord_mat, (0.6, 0.08))
    gut = _tissue(K, "GJm_" + sid, (0.74, 0.4, 0.42), rough=0.3, coat=(0.85, 0.04), var=0.2)
    pods = []
    for i, (pos, hd, par) in enumerate(lay):
        s = rnd.uniform(0.9, 1.15)
        z0 = 0.034 * s
        fwd = Vector((math.cos(hd), math.sin(hd), 0.0))
        q, side, up = _frame_q(fwd)
        rot = q.to_matrix().to_4x4()
        c = Vector((pos.x, pos.y, 0.0))
        # fleshy foot + hinge hub
        B.ellipsoid(c + fwd * (-0.006 * s) + Z * (0.017 * s), (0.052 * s, 0.04 * s, 0.017 * s), q)
        B.ball(c - fwd * (0.05 * s) + Z * (0.032 * s), 0.019 * s)
        pb = f"pod{i}"
        B.bone(pb, c - fwd * (0.058 * s) + Z * z0, c + fwd * (0.06 * s) + Z * z0, "root", 0.05 * s)
        hinge = c - fwd * (0.056 * s) + Z * (z0 + 0.006 * s)
        B.bone(pb + "_j", hinge, hinge + fwd * (0.11 * s) + Z * (0.012 * s), pb, -0.03)
        lo = _gj_valve(K, False, s, mats["crystal"], z0)
        up_ = _gj_valve(K, True, s, mats["crystal"], z0)
        # the bind pose holds the jaw a little agape (teeth and the wet
        # interior show even without animation)
        hl = Vector((-0.056 * s, 0.0, z0 + 0.006 * s))
        up_.data.transform(Matrix.Translation(hl) @ Matrix.Rotation(-0.2, 4, 'Y') @ Matrix.Translation(-hl))
        for o in (lo, up_):
            o.data.transform(Matrix.Translation(c) @ rot)
        B.part(lo, pb)
        B.part(up_, pb + "_j")
        inner = _ell(K, c + fwd * (0.006 * s) + Z * (z0 + 0.002 * s), (0.05 * s, 0.038 * s, 0.006 * s),
                     gut, seg=12, rings=6, rot=q, name="mouth")
        B.part(inner, pb)
        pods.append(dict(bone=pb, c=c, s=s, fwd=fwd, side=side, par=par, z0=z0, hinge=hinge,
                         ph=rnd.uniform(0, TAU), roll=rnd.choice((-1, 1)) * rnd.uniform(0.22, 0.34),
                         yaw=rnd.uniform(-0.25, 0.25)))
    # tendon cords: two per link, from hub to hub, sagging to the ground
    for i, pd in enumerate(pods):
        if pd["par"] < 0:
            continue
        pa = pods[pd["par"]]
        A0 = pa["c"] - pa["fwd"] * (0.03 * pa["s"]) + Z * 0.024
        B0 = pd["c"] - pd["fwd"] * (0.055 * pd["s"]) + Z * 0.028
        for k, off in enumerate((-0.012, 0.012)):
            sd = (B0 - A0).cross(Z).normalized() * off
            pts = []
            for j in range(9):
                u = j / 8
                pp = A0.lerp(B0, u) + sd * math.sin(math.pi * u) * 0.6 + sd * 0.4
                pp.z -= 0.016 * math.sin(math.pi * u)
                pts.append(pp)
            rad = [0.0042 - 0.0012 * math.sin(math.pi * j / 8) for j in range(9)]
            cd = _tube(K, pts, rad, cord_mat, seg=6, name="cord")
            ab = B0 - A0
            ll = max(ab.length_squared, 1e-9)
            na, nb_ = pa["bone"], pd["bone"]

            def wfn(co, A0=A0, ab=ab, ll=ll, na=na, nb_=nb_):
                u = min(max((Vector(co) - A0).dot(ab) / ll, 0.0), 1.0)
                w = _ease(u)
                return {na: 1.0 - w, nb_: w}
            _soft_fn(B, cd, wfn)
    # chain depth for the snap wave
    for pd in pods:
        d, j = 0, pd
        while j["par"] >= 0:
            d += 1
            j = pods[j["par"]]
        pd["depth"] = d
    md = max(pd["depth"] for pd in pods) or 1
    for pd in pods:
        pd["phase"] = pd["depth"] / (md + 1)
    info = dict(body_z=0.035, rz=0.04, ry=0.05, legs=[], floater=False, pods=pods, animate=anim_glassjaw)
    return B, info


def _snap(x):
    """Jaw gape over one cycle (x in 0..1): slow open, hard snap shut."""
    x = x % 1.0
    if x < 0.55:
        return _ease(x / 0.55)
    if x < 0.62:
        return 1.0 - (x - 0.55) / 0.07
    return 0.0


def anim_glassjaw(arm, info, p, K):
    A = Anim(K, arm)
    pods = info["pods"]
    # idle: a slow snap wave runs down the chain; pods breathe
    # walk / run: each pod hops in turn as the snap reaches it (the chain
    # reaction the bestiary describes), nose up, landing on its foot
    for name, n, gape, hop, wave in (("A_Idle", 96, 0.32, 0.0, 1), ("A_Walk", 40, 0.5, 0.032, 1),
                                     ("A_Run", 24, 0.62, 0.05, 1)):
        A.action(name, n + 1)
        for fr in range(1, n + 2):
            x = (fr - 1) / n
            for pd in pods:
                b, s = pd["bone"], pd["s"]
                ph = x * wave - pd["phase"]
                g = _snap(ph)
                if name == "A_Idle":
                    g *= 0.5 + 0.5 * math.sin(TAU * ph * 2 + pd["ph"]) ** 2
                    A.key(b, fr, dw=(0.0, 0.0, 0.0015 * math.sin(TAU * x * 2 + pd["ph"])))
                else:
                    hz = ph % 1.0
                    hv = math.sin(math.pi * min(max((hz - 0.55) / 0.3, 0.0), 1.0))
                    A.key(b, fr, q=_qa(pd["side"], -0.22 * hv), dw=(pd["fwd"] * (0.01 * s * hv) + Z * (hop * s * hv))[:])
                A.key(b + "_j", fr, q=_qa(pd["side"], -gape * g))
    # death: the jaws fall open and the pods slump onto their sides
    A.action("A_Death", 41)
    for pd in pods:
        b, s = pd["bone"], pd["s"]
        st = int(pd["phase"] * 12)
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / 22.0, 0.0), 1.0)
            s_ = _ease(u)
            spasm = 0.25 * math.sin(fr * 1.4 + pd["ph"]) * (1 - s_) * (u > 0)
            Q = _qa(Z, pd["yaw"] * s_) @ _qa(pd["fwd"], pd["roll"] * s_)
            A.key(b, fr, q=Q, dw=(0.0, 0.0, 0.0065 * s * abs(math.sin(pd["roll"])) * s_ / 0.3))
            A.key(b + "_j", fr, q=_qa(pd["side"], -(0.75 * s_ + spasm)))


# ════════════════════════════════════════════════════════════════════
#  ANI_NESTWEAVER_DRIFTER
# ════════════════════════════════════════════════════════════════════

def _span_w(root, sdir, span, names):
    """Weights along a fin span: names = (body, inner, outer)."""
    def fn(co):
        u = min(max((Vector(co) - root).dot(sdir) / span, 0.0), 1.0)
        wb = min(max(1.0 - u / 0.16, 0.0), 1.0)
        wo = min(max((u - 0.4) / 0.22, 0.0), 1.0)
        wi = max(0.0, 1.0 - wb - wo)
        return {names[0]: wb, names[1]: wi, names[2]: wo}
    return fn


def _chain_w(pts, names, parent=None):
    """Weights along a polyline of joints pts[0..n] for bones names[0..n-1]
    (segment i -> names[i]), blended across the joints; `parent` takes a
    share at the root of the first segment."""
    def fn(co):
        co = Vector(co)
        best, bi, bu = 1e9, 0, 0.0
        for i in range(len(pts) - 1):
            a, b = pts[i], pts[i + 1]
            ab = b - a
            u = min(max((co - a).dot(ab) / max(ab.length_squared, 1e-12), 0.0), 1.0)
            d = (a + ab * u - co).length
            if d < best:
                best, bi, bu = d, i, u
        w = {names[bi]: 1.0}
        if bu > 0.75 and bi + 1 < len(names):
            k = 0.5 * (bu - 0.75) / 0.25
            w = {names[bi]: 1.0 - k, names[bi + 1]: k}
        elif bu < 0.25 and (bi > 0 or parent):
            k = 0.5 * (0.25 - bu) / 0.25
            w = {names[bi]: 1.0 - k, (names[bi - 1] if bi > 0 else parent): k}
        return w
    return fn


def plan_nestweaver(sid, p, f, mats, K):
    """Living kite (1.5 kg): a soft flat body under four cream membrane
    fins held out on opal light-pipe spars. It hangs in canyon updrafts
    like a kite and makes headway with short gas bursts from three
    dorsal sacs; a long streamer tail steadies it. The sacs vent, they
    are not lifting gas (1.5 kg would need 1.4 m3 of hydrogen)."""
    P = K.P
    zc = 0.95
    B = _body(K, 0.005, max_tris=5000, lump_cap=0.0008)
    # body: flat lens, a blunt head lobe, tapering tail stock
    B.ellipsoid((0.0, 0, zc), (0.19, 0.075, 0.038))
    B.ellipsoid((0.15, 0, zc + 0.002), (0.07, 0.055, 0.03))
    B.ellipsoid((-0.15, 0, zc), (0.09, 0.05, 0.028))
    B.ellipsoid((0.0, 0, zc - 0.018), (0.15, 0.06, 0.03))     # warm belly keel
    B.tube((-0.22, 0, zc), (-0.34, 0, zc + 0.004), 0.022, 0.012)
    B.bone("pelvis", (-0.2, 0, zc), (0.22, 0, zc), "root", 0.085)
    trim = _carrier(B, "trim")
    tail_pts = [Vector((-0.2, 0, zc)), Vector((-0.34, 0, zc + 0.004)), Vector((-0.52, 0, zc - 0.01)),
                Vector((-0.72, 0, zc - 0.03)), Vector((-0.92, 0, zc - 0.06))]
    tails = []
    prev = "pelvis"
    for k in range(4):
        nm = f"tail_{k}"
        B.bone(nm, tail_pts[k], tail_pts[k + 1], prev, 0.024 if k == 0 else -0.02)
        tails.append(nm)
        prev = nm
    # head: flat sensor plate and two weaving palps
    plate = P.lathe("face", [(0.0, 0.0), (0.0, 0.034), (0.004, 0.03), (0.006, 0.0)], 14, axis='Z')
    plate.data.transform(Matrix.Diagonal((1.0, 1.25, 1.0, 1.0)))
    _frame_to(plate, Vector((0.205, 0, zc + 0.006)), Vector((0.85, 0, 0.53)))
    P.shade_smooth_auto(plate, 50)
    P.assign(plate, mats["face"])
    B.part(plate, "pelvis")
    tmat = _tissue(K, "NWp_" + sid, (0.8, 0.72, 0.62), rough=0.45, coat=(0.3, 0.2), bands=0.08, band_m=0.01)
    palps = []
    for sg in (1, -1):
        base = Vector((0.18, sg * 0.028, zc - 0.022))
        pts = [base + Vector((0.03 * u + 0.025 * math.sin(2.4 * u), sg * 0.02 * u, -0.07 * u + 0.02 * u * u))
               for u in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0)]
        tb = _tube(K, pts, [0.0042, 0.0038, 0.0032, 0.0026, 0.0019, 0.0011], tmat, seg=7, name="palp")
        names = [f"palp{'L' if sg > 0 else 'R'}_{j}" for j in range(2)]
        B.bone(names[0], pts[0], pts[3], trim, -0.02)
        B.bone(names[1], pts[3], pts[5], names[0], -0.02)
        _soft_fn(B, tb, _chain_w([pts[0], pts[3], pts[5]], names))
        palps.append(names)
    # three dorsal gas sacs (squeezed in bursts)
    smat = _gas_bladder_mat(K, "NWs_" + sid, (0.74, 0.68, 0.6), (0.5, 0.4, 0.33), vein_m=0.03, coat=(0.6, 0.1),
                            rough=0.3)
    sacs = []
    for k, (x, r) in enumerate(((0.08, 0.042), (-0.015, 0.05), (-0.105, 0.038))):
        o = _ell(K, (x, 0, zc + 0.03 + r * 0.55), (r * 1.15, r, r * 0.8), smat, seg=16, rings=10, name="sac")
        B.bone(f"sac{k}", (x, 0, zc + 0.02), (x, 0, zc + 0.03 + r * 1.3), trim, -0.03)
        B.part(o, f"sac{k}")
        sacs.append(f"sac{k}")
    # four kite fins: cream membrane with pale light-pipe veins, an opal
    # leading-edge spar and two rays each
    fin = K.R.membrane("NWf_" + sid, (0.92, 0.88, 0.78), veins=True, vein_rgb=(0.74, 0.68, 0.55), rough=0.38)
    spar = K.R.opal("NWr_" + sid, (0.74, 0.66, 0.5), rough=0.25)
    fins = []
    for tag, rf, cr, tipx, span, dz, bil in (("F", 0.12, 0.2, 0.0, 0.43, 0.05, 0.018),
                                            ("H", -0.09, 0.12, -0.2, 0.25, 0.03, 0.01)):
        for sg in (1, -1):
            side = "L" if sg > 0 else "R"
            root = Vector((rf, sg * (0.068 if tag == "F" else 0.058), zc + 0.008))
            tip = Vector((tipx, sg * (0.068 + span), zc + 0.008 + dz))

            def ffn(u, v, root=root, tip=tip, cr=cr, bil=bil):
                le = root.lerp(tip, u) + Vector((-0.025 * math.sin(math.pi * u), 0, 0))
                c = cr * max(1.0 - u ** 2.2, 0.0) ** 0.55 + 0.012
                return le + Vector((-v * c, 0, bil * math.sin(math.pi * v) * math.sin(math.pi * u) ** 0.8))
            o = _grid(K, ffn, 8, 6, fin, thick=0.0015, name="fin")
            names = [f"fin{tag}{side}_{j}" for j in range(2)]
            sdir = (tip - root)
            sdir = Vector((0, sdir.y, sdir.z)).normalized()
            spn = (tip - root).dot(sdir)
            mid = ffn(0.5, 0.0)
            B.bone(names[0], root, mid, trim, -0.03)
            B.bone(names[1], mid, ffn(1.0, 0.0), names[0], -0.03)
            wfn = _span_w(root, sdir, spn, ["pelvis"] + names)
            _soft_fn(B, o, wfn)
            le_pts = [ffn(u, 0.0) + Vector((0, 0, 0.0015)) for u in (0.0, 0.2, 0.4, 0.6, 0.8, 0.97)]
            sp = _tube(K, le_pts, [0.0035, 0.0032, 0.0028, 0.0023, 0.0017, 0.001], spar, seg=6, name="spar")
            _soft_fn(B, sp, wfn)
            for (u0, v0, u1, v1) in ((0.0, 0.35, 0.82, 0.8), (0.0, 0.7, 0.55, 1.0)):
                rp = [ffn(u0 + (u1 - u0) * t, v0 + (v1 - v0) * t) + Vector((0, 0, 0.0012)) for t in (0, 0.33, 0.66, 1.0)]
                ry = _tube(K, rp, [0.0022, 0.0019, 0.0015, 0.0009], spar, seg=5, name="ray")
                _soft_fn(B, ry, wfn)
            fins.append(dict(names=names, sg=sg, tag=tag))
    # streamer: a thin membrane ribbon off the tail (the kite tail)
    st_pts = [tail_pts[1] + (tail_pts[4] - tail_pts[1]) * (i / 10) for i in range(11)]
    for i, q in enumerate(st_pts):
        q.z += -0.012 * math.sin(math.pi * i / 10) + 0.008 * math.sin(i * 0.9)
    widths = [0.018 + 0.014 * math.sin(math.pi * min(i / 10 * 1.3, 1.0)) for i in range(11)]
    rib = _strip(K, st_pts, widths, [Y] * 11, 0.0016, fin, nv=2, name="streamer")
    _soft_fn(B, rib, _chain_w(tail_pts, tails, "pelvis"))
    tail_tb = _tube(K, tail_pts[1:], [0.012, 0.006, 0.0035, 0.0015], tmat, seg=7, name="tailcord")
    _soft_fn(B, tail_tb, _chain_w(tail_pts, tails, "pelvis"))
    info = dict(body_z=zc, rz=0.04, ry=0.075, legs=[], floater=True, fins=fins, sacs=sacs, tails=tails,
                palps=palps, zc=zc, animate=anim_nestweaver)
    return B, info


def anim_nestweaver(arm, info, p, K):
    A = Anim(K, arm)
    _anim_order(A, info["sacs"])
    fins, tails, palps, sacs = info["fins"], info["tails"], info["palps"], info["sacs"]

    def fin_keys(fr, lift_in, lift_out):
        for fd in fins:
            k = 1.0 if fd["tag"] == "F" else 0.7
            A.key(fd["names"][0], fr, q=_qa(X, fd["sg"] * lift_in * k))
            A.key(fd["names"][1], fr, q=_qa(X, fd["sg"] * lift_out * k))

    def tail_keys(fr, t, amp, lag=0.9):
        for k, bn in enumerate(tails):
            A.key(bn, fr, q=_qa(Z, amp * (0.6 + 0.4 * k) * math.sin(t - lag * k)) @
                  _qa(Y, 0.4 * amp * math.sin(t - lag * k + 1.1)))

    def palp_keys(fr, t):
        for i, ch in enumerate(palps):
            sg = 1 if i == 0 else -1
            A.key(ch[0], fr, q=_qa(Z, 0.3 * math.sin(t + sg * 1.57)) @ _qa(Y, 0.18 * math.sin(t + 0.8)))
            A.key(ch[1], fr, q=_qa(Z, 0.35 * math.sin(t + sg * 1.57 - 0.8)))

    # idle: hangs in the updraft, rocking; fins trim, tail streams
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = TAU * (fr - 1) / 96
        A.key("pelvis", fr, q=_qa(X, 0.06 * math.sin(t)) @ _qa(Y, -0.04 * math.sin(t + 1.0)) @
              _qa(Z, 0.05 * math.sin(t + 2.0)), dw=(0.0, 0.01 * math.sin(t), 0.02 * math.sin(2 * t)))
        fin_keys(fr, 0.05 * math.sin(2 * t), 0.06 * math.sin(2 * t - 0.6))
        tail_keys(fr, 2 * t, 0.12)
        palp_keys(fr, 2 * t)
        for k, sn in enumerate(sacs):
            A.scale(sn, fr, 1.0 + 0.03 * math.sin(2 * t + k), 1.0 - 0.02 * math.sin(2 * t + k))
    # glide: a gas burst per cycle (sacs squeeze, the body surges, the
    # fins sweep down), then the long recovery while it soars
    for name, n, amp in (("A_Walk", 60, 1.0), ("A_Run", 36, 1.5)):
        A.action(name, n + 1)
        for fr in range(1, n + 2):
            x = (fr - 1) / n
            t = TAU * x
            burst = math.exp(-((x - 0.08) / 0.05) ** 2) + math.exp(-((x - 1.08) / 0.05) ** 2)
            surge = (math.sin(t - 0.6) * 0.5 + 0.5) ** 3
            stroke = -0.28 * amp * math.sin(min(max((x - 0.04) / 0.3, 0.0), 1.0) * math.pi) + \
                0.06 * amp * math.sin(t)
            A.key("pelvis", fr, q=_qa(Y, -0.08 * amp * surge + 0.03) @ _qa(X, 0.03 * math.sin(t)),
                  dw=(0.035 * amp * surge, 0.0, 0.025 * amp * surge))
            fin_keys(fr, stroke, stroke * 0.6 + 0.05 * math.sin(t - 1.0))
            tail_keys(fr, t, 0.16 * amp, lag=1.1)
            palp_keys(fr, t)
            for k, sn in enumerate(sacs):
                sq = burst * 0.24 * amp
                A.scale(sn, fr, 1.0 - sq, 1.0 - sq * 0.6)
    # death: it stalls and falls; lands flat with the fins spread on the
    # ground, the sacs slack, the streamer in a heap
    A.action("A_Death", 41)
    drop = info["zc"] - 0.058
    for fr in range(1, 42, 2):
        u = (fr - 1) / 40
        s_ = min(1.0, (u / 0.6) ** 2)
        wob = 0.25 * math.sin(fr * 0.9) * (1 - s_)
        Qp = _qa(X, 0.03 * s_ + wob) @ _qa(Y, 0.03 * s_)
        A.key("pelvis", fr, q=Qp, dw=(0.05 * s_, 0.02 * s_, -drop * s_))
        fin_keys(fr, (0.25 * math.sin(fr * 0.7)) * (1 - s_) - 0.1 * s_, -0.05 * s_)
        for k, bn in enumerate(tails):
            A.key(bn, fr, q=_qa(Y, (0.12 if k == 0 else 0.03) * s_) @ _qa(Z, (0.35 if k % 2 else -0.3) * s_))
        for i, ch in enumerate(palps):
            A.key(ch[0], fr, q=_qa(Y, -0.6 * s_))
            A.key(ch[1], fr, q=_qa(Y, -0.5 * s_))
        for sn in sacs:
            A.scale(sn, fr, 1.0 + 0.15 * s_, 1.0 - 0.45 * s_)


# ════════════════════════════════════════════════════════════════════
#  PRD_SUTURE_WISP (+ PRD_SUTURE_WISP_PRIME)
# ════════════════════════════════════════════════════════════════════

_SW_LEGS = (("FL", 1, 1), ("FR", 1, -1), ("HL", -1, 1), ("HR", -1, -1))


def _sw_axis(z, z0, z1, lean):
    """Trunk centre line: a slow S-curve (x) up the height."""
    t = (z - z0) / max(z1 - z0, 1e-6)
    return Vector((lean * math.sin(t * 2.4) - 0.03 * t, 0.025 * math.sin(t * 5.0), z))


def plan_suture_wisp(sid, p, f, mats, K):
    """A grounded ambush hunter 2.6 m tall (Prime 3.2 m): a knife-flat,
    twisted ribbon trunk standing on a low hip disc and four splayed,
    jointed legs; a crook head with a flat sensor plate; ribbon fronds
    that hang off the trunk edges and break the outline; filaments on
    the ground behind it (the binding tail). Its black is guanine-film
    structural colour: an oil-slick drift and violet edges, reflected
    light only."""
    P = K.P
    p, f = _resolved(sid, p, f, K)
    prime = "dense_ribbon" in f or sid.endswith("_PRIME")
    H = p["H"]
    k = H / 2.6
    z0, z1 = 0.5 * k, H - 0.32 * k            # trunk base / neck
    lean = 0.09 * k
    B = _body(K, 0.008 if not prime else 0.009, max_tris=9000 if not prime else 11000, lump_cap=0.002)
    # hip disc
    B.ellipsoid((0, 0, z0 - 0.03 * k), (0.2 * k, 0.16 * k, 0.09 * k))
    B.ellipsoid((-0.08 * k, 0, z0 - 0.05 * k), (0.14 * k, 0.12 * k, 0.07 * k))
    # trunk: a lofted knife-flat lens section along the S, its flat plane
    # twisting a quarter turn up the height (an explicit mesh: metaball
    # fields would swell a 3 cm blade into a club)
    wmul = 1.3 if prime else 1.0

    def trunk_w(t):
        return (0.2 + 0.1 * math.sin(math.pi * min(t * 1.4, 1.0)) - 0.13 * t) * k * wmul

    def trunk_th(t):
        return (0.036 - 0.016 * t) * k * (1.15 if prime else 1.0)

    def tfn(u, v, lam=1.0, off=0.0, dpsi=0.0):
        t = u
        z = (z0 - 0.06 * k) + (z1 + 0.03 * k - (z0 - 0.06 * k)) * t
        c = _sw_axis(z, z0, z1, lean)
        psi = 0.95 * min(max((z - z0) / (z1 - z0), 0.0), 1.0) + dpsi
        a = TAU * v
        w = trunk_w(min(max((z - z0) / (z1 - z0), 0.0), 1.0)) * 0.5 * lam
        th = trunk_th(min(max((z - z0) / (z1 - z0), 0.0), 1.0)) * 0.5 * lam
        # lens: thickest on the midline, thin at both edges
        y = th * math.sin(a) * (0.35 + 0.65 * abs(math.cos(a * 0.5)) ** 0.0)
        x = w * math.cos(a)
        y *= max(1.0 - abs(math.cos(a)) ** 6, 0.12)
        cp, sp_ = math.cos(psi), math.sin(psi)
        nrm = Vector((-sp_, cp, 0.0))
        return c + Vector((x * cp - y * sp_, x * sp_ + y * cp, 0.0)) + nrm * off
    trunk = _grid(K, tfn, 30, 14, mats["skin"], closed_v=True, name="trunk", smooth=80)
    laminae = []
    if prime:
        # the dense ribbon: two extra laminae standing off the trunk
        for sg in (1, -1):
            o = _grid(K, lambda u, v, sg=sg: tfn(0.15 + 0.7 * u, v, lam=0.8, off=sg * 0.03 * k, dpsi=0.1 * sg),
                      18, 10, mats["skin"], closed_v=True, name="lamina", smooth=80)
            laminae.append(o)
        # crook head: the neck arches forward and down into the sensor plate
    hc = _sw_axis(z1, z0, z1, lean)
    arc = []
    R0 = 0.17 * k
    for j in range(9):
        a = math.pi - (math.pi * 0.82) * j / 8
        arc.append(hc + Vector((R0 + R0 * math.cos(a), 0, R0 * math.sin(a) * 0.9)))
    for j, c in enumerate(arc):
        w = (0.12 - 0.035 * j / 8) * k
        B.ellipsoid(c, (0.05 * k, 0.025 * k, 0.05 * k), _qa(Z, 0.95) @ _qa(Y, -0.3 * j))
        if j > 4:
            B.ellipsoid(c, (w * 0.45, 0.028 * k, 0.035 * k), _qa(Z, 0.0))
    # bones: pelvis (hip disc), four spine bones, head
    B.bone("pelvis", (-0.12 * k, 0, z0 - 0.04 * k), (0.12 * k, 0, z0 - 0.04 * k), "root", 0.17 * k)
    sp = [z0 + (z1 - z0) * t for t in (0.0, 0.26, 0.52, 0.76, 1.0)]
    spine = []
    prev = "pelvis"
    for j in range(4):
        nm = f"spine_{j}"
        B.bone(nm, _sw_axis(sp[j], z0, z1, lean), _sw_axis(sp[j + 1], z0, z1, lean), prev, 0.16 * k * wmul)
        spine.append(nm)
        prev = nm
    B.bone("head", arc[0], arc[-1], "spine_3", 0.07 * k)
    for o in [trunk] + laminae:
        _soft(B, K, o, ["pelvis"] + spine + ["head"])
    # sensor plate (flat, no eyes) + slit mouth under the hook
    hd = (arc[-1] - arc[-2]).normalized()
    plate = P.lathe("face", [(0.0, 0.0), (0.0, 0.05 * k), (0.006 * k, 0.045 * k), (0.009 * k, 0.0)], 14, axis='Z')
    plate.data.transform(Matrix.Diagonal((1.0, 0.6, 1.0, 1.0)))
    _frame_to(plate, arc[-1] + hd * 0.02 * k, hd, X)
    P.shade_smooth_auto(plate, 50)
    P.assign(plate, mats["face"])
    B.part(plate, "head")
    mouth = K._blob(arc[-3] + Vector((0.03 * k, 0, -0.03 * k)), (0.035 * k, 0.012 * k, 0.004 * k), mats["slit"],
                    rot=(0, -1.0, 0))
    B.part(mouth, "head")
    # legs: splayed, jointed, matte (the sheen belongs to the ribbon)
    legm = _dark(K, "SWl_" + sid, (0.035, 0.03, 0.04), rough=0.55, coat=(0.1, 0.35))
    claw = K.R.opal("SWc_" + sid, (0.16, 0.14, 0.16), rough=0.3)
    legs = []
    l1, l2 = 0.52 * k, 0.66 * k
    for nm, fx, sy in _SW_LEGS:
        hip = Vector((0.1 * fx * k, 0.08 * sy * k, z0 - 0.04 * k))
        foot = Vector((0.55 * fx * k, 0.52 * sy * k, 0.006))
        out = Vector((fx * 0.6, sy * 0.8, 0.0)).normalized()
        pole = hip + out * 0.5 + Z * 0.9
        knee, foot = ik2(hip, l1, l2, foot, pole)
        b0, b1 = f"leg{nm}_0", f"leg{nm}_1"
        B.bone(b0, hip, knee, "pelvis", -0.05)
        B.bone(b1, knee, foot, b0, -0.05)
        th = _tube(K, [hip, hip.lerp(knee, 0.5) + Z * 0.02 * k, knee], [0.03 * k, 0.026 * k, 0.021 * k], legm, seg=9,
                   name="thigh")
        B.part(th, b0)
        kn = _ell(K, knee, (0.026 * k,) * 3, legm, seg=10, rings=6, name="knee")
        B.part(kn, b0)
        mid = knee.lerp(foot, 0.55) + out * 0.03 * k
        sh = _tube(K, [knee, mid, foot + Z * 0.035 * k], [0.02 * k, 0.014 * k, 0.008 * k], legm, seg=8, name="shin")
        B.part(sh, b1)
        cl = _tube(K, [foot + Z * 0.04 * k, foot + Z * 0.012 + out * 0.008, foot + out * 0.03 * k],
                   [0.008 * k, 0.005 * k, 0.0012], claw, seg=6, name="claw")
        B.part(cl, b1)
        legs.append(dict(name=nm, b0=b0, b1=b1, hip=hip, knee=knee, foot=foot, pole=pole, l1=l1, l2=l2,
                         fx=fx, sy=sy))
    # ribbon fronds off the trunk edges (oil-sheen guanine film)
    film = mats.get("guanine") or K.R.guanine_sheen("SW_" + sid, (0.05, 0.04, 0.06))
    rnd = random.Random(53)
    nfr = 10 if prime else 6
    fronds = []
    for i in range(nfr):
        t = 0.35 + 0.55 * (i + rnd.random() * 0.6) / nfr
        z = z0 + (z1 - z0) * t
        c = _sw_axis(z, z0, z1, lean)
        psi = 0.95 * t
        w = (0.2 + 0.1 * math.sin(math.pi * min(t * 1.4, 1.0)) - 0.12 * t) * k * wmul
        edge = Vector((math.cos(psi), math.sin(psi), 0)) * (w * 0.45 * (1 if i % 2 else -1))
        a0 = c + edge
        out = Vector((edge.x, edge.y, 0)).normalized()
        ln = min((0.75 + 0.55 * rnd.random()) * k * (1.15 if prime else 1.0), z - 0.25 * k)
        wd = (0.075 + 0.035 * rnd.random()) * k * (1.2 if prime else 1.0)
        pts = []
        for j in range(9):
            u = j / 8
            pts.append(a0 + out * (0.24 * k * math.sin(u * 1.4)) + Vector((-0.1 * u * k, 0, 0)) +
                       Vector((0, 0, -ln * u)) + Vector((-out.y, out.x, 0)) * (0.03 * k * math.sin(3 * u + i)))
        udirs = [Vector((-out.y, out.x, 0.0)) for _ in pts]
        widths = [wd * (0.55 + 0.45 * math.sin(math.pi * min(0.15 + u_ / 8 * 1.1, 1.0))) * (1 - 0.6 * (u_ / 8) ** 2)
                  for u_ in range(9)]
        rb = _strip(K, pts, widths, udirs, 0.004 * k, film, nv=2, name="frond", thin_edge=0.3)
        sb = spine[min(int(t * 4), 3)]
        names = [f"frond_{i}_0", f"frond_{i}_1"]
        B.bone(names[0], pts[0], pts[4], sb, -0.05)
        B.bone(names[1], pts[4], pts[8], names[0], -0.05)
        _soft_fn(B, rb, _chain_w([pts[0], pts[4], pts[8]], names))
        fronds.append(names)
    # filament tail: base filaments on the ground behind (Prime: raised,
    # coiled, barbed)
    nfil = 5 if prime else 3
    tail_root = Vector((-0.2 * k, 0, z0 - 0.06 * k))
    if prime:
        tp = [tail_root, Vector((-0.45 * k, 0, z0 + 0.12 * k)), Vector((-0.75 * k, 0.1 * k, z0 + 0.3 * k)),
              Vector((-1.0 * k, -0.05 * k, z0 + 0.12 * k)), Vector((-1.15 * k, 0.12 * k, z0 + 0.32 * k))]
    else:
        tp = [tail_root, Vector((-0.45 * k, 0, 0.12 * k)), Vector((-0.8 * k, 0.05 * k, 0.015)),
              Vector((-1.25 * k, -0.04 * k, 0.012)), Vector((-1.7 * k, 0.06 * k, 0.01))]
    tails = []
    prev = "pelvis"
    for j in range(4):
        nm = f"tail_{j}"
        B.bone(nm, tp[j], tp[j + 1], prev, -0.05)
        tails.append(nm)
        prev = nm
    fil = _tissue(K, "SWf_" + sid, (0.1, 0.09, 0.11), rough=0.3, coat=(0.7, 0.06), edge_rgb=(0.4, 0.3, 0.6), edge=0.5)
    for i in range(nfil):
        a = (i - (nfil - 1) / 2) * 0.12
        pts = []
        for j in range(17):
            u = j / 16
            seg = min(int(u * 4), 3)
            lu = u * 4 - seg
            q0 = tp[seg].lerp(tp[seg + 1], lu)
            spread = Vector((0, math.sin(a) * u * 0.45 * k + 0.02 * math.sin(7 * u + i), 0))
            q0 = q0 + spread
            if not prime:
                q0.z = max(q0.z, 0.006)
            pts.append(q0)
        rad = [0.007 * k * (1 - u_ / 16) + 0.0015 for u_ in range(17)]
        tb = _tube(K, pts, rad, fil, seg=6, name="filament")
        _soft_fn(B, tb, _chain_w(tp, tails, "pelvis"))
        if prime:
            for j in (6, 9, 12, 15):
                d = (pts[j + 1] - pts[j]).normalized()
                nrm = d.cross(Z).normalized()
                bb = _tube(K, [pts[j], pts[j] + nrm * 0.022 * k - d * 0.012 * k], [0.004 * k, 0.0008], claw, seg=5,
                           name="barb")
                _soft_fn(B, bb, _chain_w(tp, tails, "pelvis"))
    info = dict(body_z=z0 + (z1 - z0) * 0.5, rz=(z1 - z0) * 0.5, ry=0.15 * k, legs=[], floater=False,
                sw_legs=legs, spine=spine, fronds=fronds, tails=tails, z0=z0, z1=z1, k=k, prime=prime, sid=sid,
                animate=anim_suture_wisp)
    return B, info


def hook_suture_wisp(B, info, p, f, mats, K):
    """Thin-film (guanine multilayer) structural colour on the hide: an
    oil-slick drift laid into the base colour (the angle dependence
    cannot bake) and violet thin edges. Reflected colour, no emission."""
    m = _skin_mod(info["sid"])
    if m is None:
        return
    R = K.R
    nt = m.node_tree
    b = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    tc = next((n for n in nt.nodes if n.type == 'TEX_COORD'), None) or nt.nodes.new("ShaderNodeTexCoord")
    prime = info.get("prime")
    n = R._noise(nt, tc, 2.2, 3.0, 0.5)
    film = R._ramp(nt, n.outputs["Fac"], [(0.2, _lin((0.32, 0.18, 0.55))), (0.45, _lin((0.12, 0.38, 0.42))),
                                          (0.7, _lin((0.45, 0.38, 0.18))), (0.9, _lin((0.42, 0.18, 0.38)))])
    link = b.inputs["Base Color"].links[0] if b.inputs["Base Color"].is_linked else None
    if link is not None:
        old = link.from_socket
        col = R._mix_rgb(nt, 0.16 if prime else 0.11, old, film, 'SCREEN')
        nt.links.new(col, b.inputs["Base Color"])
    R.thin_edges(m, (0.42, 0.26, 0.78) if prime else (0.3, 0.2, 0.52), amount=0.85 if prime else 0.6, lo=0.52,
                 hi=0.58)


def anim_suture_wisp(arm, info, p, K):
    A = Anim(K, arm)
    legs, spine, fronds, tails = info["sw_legs"], info["spine"], info["fronds"], info["tails"]
    k, z0 = info["k"], info["z0"]
    piv = Vector((-0.12 * k, 0, z0 - 0.04 * k))

    def legs_ik(fr, Qp, tp, feet):
        for lg, ft in zip(legs, feet):
            hip = A.world(Qp, tp, piv, lg["hip"])
            pole = A.world(Qp, tp, piv, lg["pole"])
            knee, foot = ik2(hip, lg["l1"], lg["l2"], ft, pole)
            D0 = (lg["knee"] - lg["hip"]).normalized().rotation_difference((knee - hip).normalized())
            D1 = (lg["foot"] - lg["knee"]).normalized().rotation_difference((foot - knee).normalized())
            A.key(lg["b0"], fr, q=Qp.inverted() @ D0)
            A.key(lg["b1"], fr, q=D0.inverted() @ D1)

    def upper(fr, t, sway, lean, flut, look=0.0):
        for j, bn in enumerate(spine):
            A.key(bn, fr, q=_qa(Y, lean / 4 + sway * 0.4 * math.sin(t - 0.5 * j)) @
                  _qa(X, sway * math.sin(t * 0.5 - 0.6 * j)) @ _qa(Z, 0.05 * math.sin(t * 0.5 - 0.4 * j)))
        A.key("head", fr, q=_qa(Z, look) @ _qa(Y, 0.08 * math.sin(t + 0.6)))
        for i, ch in enumerate(fronds):
            for j, bn in enumerate(ch):
                A.key(bn, fr, q=_qa(X, flut * (1 + j) * math.sin(t * 1.0 - 0.9 * j + i * 1.3)) @
                      _qa(Y, flut * 0.6 * (1 + j) * math.sin(t * 1.5 - 0.7 * j + i)))
        for j, bn in enumerate(tails):
            A.key(bn, fr, q=_qa(Z, 0.05 * (1 + j) * math.sin(t * 0.5 - 0.8 * j)))

    # idle: still as a post, the ribbon breathing, fronds lifting
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = TAU * (fr - 1) / 96
        Qp, tp = QI, Vector((0, 0, 0.006 * math.sin(2 * t)))
        A.key("pelvis", fr, dw=tp[:])
        legs_ik(fr, Qp, tp, [lg["foot"] for lg in legs])
        # upper() runs its slow terms at t/2 and the frond flutter at 1.5 t:
        # fed 2t, every term closes on the loop (t alone left a seam)
        upper(fr, 2 * t, 0.03, 0.0, 0.08, look=0.25 * math.sin(t))
    # walk / run (stalk / lunge): lateral-sequence gait, feet planted
    for name, n, stride, duty, lift, lean, sway in (("A_Walk", 48, 0.45, 0.72, 0.1, 0.06, 0.04),
                                                     ("A_Run", 28, 0.85, 0.52, 0.16, 0.22, 0.07)):
        A.action(name, n + 1)
        phase = {"HL": 0.0, "FL": 0.25, "HR": 0.5, "FR": 0.75}
        for fr in range(1, n + 2):
            x = (fr - 1) / n
            t = TAU * x
            Qp = _qa(X, 0.03 * math.sin(t)) @ _qa(Y, 0.02 * math.sin(2 * t))
            tp = Vector((0.0, 0.02 * math.sin(t), 0.01 * k * (1.0 + math.cos(2 * t))))
            A.key("pelvis", fr, q=Qp, dw=tp[:])
            feet = []
            for lg in legs:
                ph = (x - phase[lg["name"]]) % 1.0
                if ph < duty:
                    dx = stride * k * (0.5 - ph / duty)
                    dz = 0.0
                else:
                    qq = (ph - duty) / (1 - duty)
                    dx = stride * k * (-0.5 + _ease(qq))
                    dz = lift * k * math.sin(math.pi * qq)
                feet.append(lg["foot"] + Vector((dx, 0, dz)))
            legs_ik(fr, Qp, tp, feet)
            upper(fr, 2 * t, sway, lean, 0.12 + lean * 0.4)
    # death: the legs fold, the hip disc drops, the ribbon topples
    # sideways and lies flat, fronds and filaments spread
    A.action("A_Death", 41)
    drop = z0 - 0.3 * k
    for fr in range(1, 42, 2):
        u = (fr - 1) / 40
        s_ = _ease(min(u * 1.6, 1.0))
        fall = _ease(min(max((u - 0.1) / 0.6, 0.0), 1.0)) ** 1.6
        Qp = _qa(X, 0.12 * s_)
        tp = Vector((0, 0.02 * s_, -drop * (0.35 * s_ + 0.65 * fall)))
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        feet = [lg["foot"] + Vector((lg["fx"] * 0.12, lg["sy"] * 0.12, 0)) * (k * s_) for lg in legs]
        legs_ik(fr, Qp, tp, feet)
        for j, bn in enumerate(spine):
            A.key(bn, fr, q=_qa(X, (1.28 if j == 0 else 0.05) * fall) @ _qa(Y, 0.03 * j * fall))
        A.key("head", fr, q=_qa(X, -0.2 * fall) @ _qa(Z, 0.3 * fall))
        # fronds go limp and lie out to either side of the fallen trunk
        tots, tot = {}, Qp
        for j, bn in enumerate(spine):
            tot = tot @ _qa(X, (1.28 if j == 0 else 0.05) * fall) @ _qa(Y, 0.03 * j * fall)
            tots[bn] = tot
        for i, ch in enumerate(fronds):
            par = arm.data.bones[ch[0]].parent.name
            want = Vector(((0.9 if i % 2 else -0.9), 0.25, -0.1)).normalized()
            D = A.vec[ch[0]].normalized().rotation_difference(want)
            A.key(ch[0], fr, q=QI.slerp(tots[par].inverted() @ D, fall))
            A.key(ch[1], fr, q=_qa(Z, 0.2 * fall))
        # the filaments settle flat on the ground behind the fallen body
        tot = Qp
        head = A.world(Qp, tp, piv, A.head[tails[0]])
        for j, bn in enumerate(tails):
            tr = A.head[bn] + A.vec[bn]
            L = A.vec[bn].length
            hz = Vector((tr.x - head.x, tr.y + 0.12 * (1 if j % 2 else -1) * k - head.y, 0.0))
            dz = min(max((0.05 if info["prime"] else 0.016) - head.z, -0.95 * L), 0.95 * L)
            hz = hz.normalized() * math.sqrt(max(L * L - dz * dz, 1e-9))
            D = A.vec[bn].normalized().rotation_difference(Vector((hz.x, hz.y, dz)).normalized())
            qf = tot.inverted() @ D
            q = QI.slerp(qf, s_)
            if (head + (tot @ q) @ A.vec[bn]).z < 0.016:
                q = qf          # never let a filament run through the ground
            A.key(bn, fr, q=q)
            tot = tot @ q
            head = head + tot @ A.vec[bn]


# ════════════════════════════════════════════════════════════════════
#  shared: two-segment IK legs and a planted-foot gait
# ════════════════════════════════════════════════════════════════════

def _legs_ik(A, fr, legs, Qp, tp, piv, feet, pole_lift=0.0):
    """Key leg bones so each foot reaches its target (knee toward the
    rest pole, carried with the body; pole_lift raises it)."""
    for lg, ft in zip(legs, feet):
        hip = A.world(Qp, tp, piv, lg["hip"])
        pole = A.world(Qp, tp, piv, lg["pole"]) + Z * pole_lift
        knee, foot = ik2(hip, lg["l1"], lg["l2"], ft, pole)
        D0 = (lg["knee"] - lg["hip"]).normalized().rotation_difference((knee - hip).normalized())
        D1 = (lg["foot"] - lg["knee"]).normalized().rotation_difference((foot - knee).normalized())
        A.key(lg["b0"], fr, q=Qp.inverted() @ D0)
        A.key(lg["b1"], fr, q=D0.inverted() @ D1)


def _gait_feet(legs, x, phase, stride, duty, lift):
    feet = []
    for lg in legs:
        ph = (x - phase[lg["name"]]) % 1.0
        if ph < duty:
            dx, dz = stride * (0.5 - ph / duty), 0.0
        else:
            qq = (ph - duty) / (1 - duty)
            dx, dz = stride * (-0.5 + _ease(qq)), lift * math.sin(math.pi * qq)
        feet.append(lg["foot"] + Vector((dx, 0, dz)))
    return feet


# ════════════════════════════════════════════════════════════════════
#  PRD_SILT_HOUNDS
# ════════════════════════════════════════════════════════════════════

def plan_silt_hound(sid, p, f, mats, K):
    """One hound of the pack: a flat lens-shaped swimmer 1.3 m long with
    a rippling fin fringe, four retractable stabbing limbs, three pairs
    of dorsal breathing slits (teal gill lamellae inside) that skim the
    waterline, a flat sensor plate and a ventral slit mouth. Mud-black
    hide; haemocyanin teal shows wet through thin skin (hook)."""
    P = K.P
    zc = 0.25
    B = _body(K, 0.008, max_tris=6500, lump_cap=0.002)
    B.ellipsoid((0.02, 0, zc), (0.46, 0.3, 0.068))
    B.ellipsoid((0.05, 0, zc + 0.025), (0.3, 0.16, 0.05))
    B.ellipsoid((0.38, 0, zc - 0.004), (0.15, 0.18, 0.05))
    B.ellipsoid((-0.32, 0, zc), (0.2, 0.18, 0.055))
    for i in range(7):
        u = i / 6
        B.ellipsoid((-0.45 - 0.42 * u, 0, zc + 0.006 * u), (0.07, 0.08 * (1 - u) + 0.022, 0.034 * (1 - u) + 0.012))
    B.bone("pelvis", (-0.3, 0, zc), (0.3, 0, zc), "root", 0.3)
    B.bone("head", (0.3, 0, zc), (0.54, 0, zc), "pelvis", 0.17)
    tail_pts = [Vector((-0.3, 0, zc)), Vector((-0.55, 0, zc + 0.003)), Vector((-0.74, 0, zc + 0.005)),
                Vector((-0.95, 0, zc + 0.006))]
    tails = []
    prev = "pelvis"
    for j in range(3):
        nm = f"tail_{j}"
        B.bone(nm, tail_pts[j], tail_pts[j + 1], prev, (0.16, 0.06, 0.035)[j])
        tails.append(nm)
        prev = nm
    # tail paddle
    pad = _strip(K, [Vector((-0.78, 0, zc + 0.005)), Vector((-0.88, 0, zc + 0.006)), Vector((-0.99, 0, zc + 0.006))],
                 [0.1, 0.16, 0.06], [Y] * 3, 0.006, mats["skin"], nv=4, name="paddle", thin_edge=0.2)
    _soft_fn(B, pad, _chain_w(tail_pts, tails, "pelvis"))
    # sensor plate on the leading edge, ventral slit mouth
    plate = P.lathe("face", [(0.0, 0.0), (0.0, 0.07), (0.005, 0.064), (0.008, 0.0)], 16, axis='Z')
    plate.data.transform(Matrix.Diagonal((0.42, 1.3, 1.0, 1.0)))
    _frame_to(plate, Vector((0.515, 0, zc + 0.006)), Vector((0.95, 0, 0.3)))
    P.shade_smooth_auto(plate, 50)
    P.assign(plate, mats["face"])
    B.part(plate, "head")
    B.part(K._blob((0.44, 0, zc - 0.048), (0.025, 0.085, 0.006), mats["slit"]), "head")
    # dorsal breathing slits with teal gill lamellae
    gill = _tissue(K, "SHg_" + sid, (0.09, 0.42, 0.42), rough=0.25, coat=(0.85, 0.05), var=0.18,
                   bands=0.25, band_m=0.004)
    for x in (0.24, 0.16, 0.08):
        for sg in (1, -1):
            yy = sg * (0.115 + (0.24 - x) * 0.15)
            zt = zc + 0.062 + 0.018 * (1 - abs(x - 0.05) / 0.3)
            rot = (0.0, 0.08 * sg, 0.35 * sg)
            B.part(K._blob((x, yy, zt), (0.012, 0.05, 0.006), mats["slit"], rot=rot), "pelvis")
            B.part(K._blob((x - 0.004, yy, zt - 0.002), (0.009, 0.042, 0.006), gill, rot=rot), "pelvis")
    # fin fringe: rippling margin skirt on ray bones
    def margin(x):
        return 0.3 * math.sqrt(max(1.0 - ((x - 0.02) / 0.5) ** 2, 0.0))
    xs_r = [0.42, 0.22, 0.02, -0.18, -0.36]
    rays = {}
    for sg, side in ((1, "L"), (-1, "R")):
        names = []
        for i, x in enumerate(xs_r):
            nm = f"fringe{side}_{i}"
            m_ = margin(x)
            B.bone(nm, (x, sg * (m_ - 0.04), zc - 0.008), (x, sg * (m_ + 0.07), zc - 0.008), "pelvis", -0.05)
            names.append(nm)
        rays[side] = names
        pts, ud = [], []
        n = 22
        for i in range(n + 1):
            x = 0.48 - 0.92 * i / n
            m_ = margin(x)
            dmdx = (margin(x + 0.01) - margin(x - 0.01)) / 0.02
            out = Vector((-dmdx * sg, sg * 1.0, 0.0)).normalized()
            pts.append(Vector((x, 0, zc - 0.008)) + Vector((0, sg * m_, 0)) + out * 0.022)
            ud.append(out)
        widths = [0.085 * math.sin(math.pi * min(0.06 + i / n * 0.94, 1.0)) ** 0.5 + 0.01 for i in range(n + 1)]
        fr_ = _strip(K, pts, widths, ud, 0.006, mats["skin"], nv=3, name="fringe", thin_edge=0.2)

        def wfn(co, names=names):
            x = co[0]
            if x >= xs_r[0]:
                return {names[0]: 1.0}
            if x <= xs_r[-1]:
                return {names[-1]: 1.0}
            for i in range(len(xs_r) - 1):
                if xs_r[i] >= x >= xs_r[i + 1]:
                    u = (xs_r[i] - x) / (xs_r[i] - xs_r[i + 1])
                    return {names[i]: 1.0 - u, names[i + 1]: u}
            return {names[0]: 1.0}
        _soft_fn(B, fr_, wfn)
    # four stabbing limbs (silicified cuticle), retractable under the disc
    legs = []
    l1, l2 = 0.3, 0.33
    for nm, fx, sy in (("FL", 1, 1), ("FR", 1, -1), ("HL", -1, 1), ("HR", -1, -1)):
        hip = Vector((0.24 * fx, 0.17 * sy, zc - 0.04))
        foot = Vector((0.42 * fx, 0.47 * sy, 0.0))
        out = Vector((fx * 0.4, sy * 1.0, 0.0)).normalized()
        pole = hip + out * 1.0 - Z * 0.05       # sprawled: knees out, not up
        knee, foot = ik2(hip, l1, l2, foot, pole)
        b0, b1 = f"leg{nm}_0", f"leg{nm}_1"
        B.bone(b0, hip, knee, "pelvis", -0.05)
        B.bone(b1, knee, foot, b0, -0.05)
        B.part(_tube(K, [hip, hip.lerp(knee, 0.5) + Z * 0.01, knee], [0.03, 0.025, 0.021], mats["chitin"], seg=9,
                     name="femur"), b0)
        B.part(_ell(K, knee, (0.023,) * 3, mats["chitin"], seg=10, rings=6, name="knee"), b0)
        sh = [knee, knee.lerp(foot, 0.55) + out * 0.02, foot + Z * 0.004]
        B.part(_tube(K, sh, [0.02, 0.013, 0.0025], mats["chitin"], seg=8, name="spike"), b1)
        legs.append(dict(name=nm, b0=b0, b1=b1, hip=hip, knee=knee, foot=foot, pole=pole, l1=l1, l2=l2,
                         fx=fx, sy=sy))
    info = dict(body_z=zc, rz=0.07, ry=0.3, legs=[], floater=False, sh_legs=legs, tails=tails, rays=rays, zc=zc,
                sid=sid, animate=anim_silt_hound)
    return B, info


def hook_silt_hound(B, info, p, f, mats, K):
    """Haemocyanin teal through thin skin: margins (fringe, paddle) and a
    branching vessel net take a teal cast; the hide stays mud black."""
    m = _skin_mod(info["sid"])
    if m is None:
        return
    R = K.R
    nt = m.node_tree
    b = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    tc = next((n for n in nt.nodes if n.type == 'TEX_COORD'), None) or nt.nodes.new("ShaderNodeTexCoord")
    if b.inputs["Base Color"].is_linked:
        old = b.inputs["Base Color"].links[0].from_socket
        veins = _vessels(K, nt, tc, 0.05)
        col = R._mix_rgb(nt, R._math(nt, 'MULTIPLY', veins, 0.55), old, _lin((0.05, 0.27, 0.27)))
        nt.links.new(col, b.inputs["Base Color"])
    R.thin_edges(m, (0.07, 0.34, 0.33), amount=0.8, lo=0.5, hi=0.56)


def anim_silt_hound(arm, info, p, K):
    A = Anim(K, arm)
    legs, tails, rays = info["sh_legs"], info["tails"], info["rays"]
    piv = Vector((-0.3, 0, info["zc"]))

    def fringe(fr, t, amp, waves=1.5, droop=0.0):
        for side, names in rays.items():
            sg = 1 if side == "L" else -1
            for i, nm in enumerate(names):
                a = amp * math.sin(t - waves * TAU * i / len(names)) - droop
                A.key(nm, fr, q=_qa(X, sg * a))

    def tail(fr, t, amp):
        for j, bn in enumerate(tails):
            A.key(bn, fr, q=_qa(Z, amp * (0.6 + 0.4 * j) * math.sin(t - 0.9 * j)))

    # idle: crouched low, slits breathing, fringe rippling slowly
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = TAU * (fr - 1) / 96
        tp = Vector((0, 0, -0.05 + 0.006 * math.sin(2 * t)))
        Qp = _qa(Y, 0.02 * math.sin(2 * t))
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        _legs_ik(A, fr, legs, Qp, tp, piv, [lg["foot"] for lg in legs])
        A.key("head", fr, q=_qa(Z, 0.12 * math.sin(t)) @ _qa(Y, 0.04 * math.sin(t + 1)))
        fringe(fr, 2 * t, 0.12)
        tail(fr, t, 0.12)
    # walk / run: low crawl on the stabbing limbs, fringe wave racing back
    for name, n, stride, duty, lift, phase in (
            ("A_Walk", 40, 0.36, 0.7, 0.07, {"HL": 0.0, "FL": 0.25, "HR": 0.5, "FR": 0.75}),
            ("A_Run", 24, 0.62, 0.5, 0.11, {"FL": 0.0, "HR": 0.0, "FR": 0.5, "HL": 0.5})):
        A.action(name, n + 1)
        for fr in range(1, n + 2):
            x = (fr - 1) / n
            t = TAU * x
            Qp = _qa(X, 0.03 * math.sin(t)) @ _qa(Z, 0.04 * math.sin(t))
            tp = Vector((0, 0.01 * math.sin(t), 0.012 * math.cos(2 * t) - 0.01))
            A.key("pelvis", fr, q=Qp, dw=tp[:])
            _legs_ik(A, fr, legs, Qp, tp, piv, _gait_feet(legs, x, phase, stride, duty, lift))
            A.key("head", fr, q=_qa(Z, -0.05 * math.sin(t)))
            fringe(fr, 2 * t, 0.2 if name == "A_Walk" else 0.28)
            tail(fr, t, 0.22 if name == "A_Walk" else 0.3)
    # death: the limbs give, the disc drops flat, fringe and tail go limp
    A.action("A_Death", 41)
    drop = info["zc"] - 0.072
    for fr in range(1, 42, 2):
        u = (fr - 1) / 40
        s_ = _ease(min(u * 1.5, 1.0))
        shake = 0.08 * math.sin(fr * 1.7) * (1 - s_)
        Qp = _qa(X, 0.05 * s_ + shake) @ _qa(Y, -0.03 * s_)
        tp = Vector((0, 0, -drop * s_))
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        feet = [lg["foot"] + Vector((lg["fx"] * 0.1, lg["sy"] * 0.12, 0.0)) * s_ for lg in legs]
        _legs_ik(A, fr, legs, Qp, tp, piv, feet, pole_lift=0.8 * s_)
        A.key("head", fr, q=_qa(Y, 0.06 * s_))
        fringe(fr, fr * 0.5, 0.1 * (1 - s_), droop=0.35 * s_)
        for j, bn in enumerate(tails):
            A.key(bn, fr, q=_qa(Z, 0.3 * s_ * (1 if j else 0.5)))


# ════════════════════════════════════════════════════════════════════
#  PRD_DRIFT_STALKER
# ════════════════════════════════════════════════════════════════════

_DS_GLOW = (1.0, 0.3, 0.1)
# (x, height, chord) of the five vanes, prow to stern
_DS_VANES = ((0.56, 0.4, 0.22), (0.27, 0.6, 0.27), (-0.03, 0.7, 0.29), (-0.33, 0.58, 0.26), (-0.62, 0.4, 0.21))


def plan_drift_stalker(sid, p, f, mats, K):
    """A living land yacht, 2.4 m: a low sled hull on two keeled runners
    with curled prows, five smoked-glass vent vanes it trims like sails
    to surf gusts, red (~620 nm, a colour most prey cannot see) light
    in the vent slits at the vane roots only, a heat-pit prow and four
    punting limbs (sickle hooks in front)."""
    P = K.P
    zc = 0.3
    B = _body(K, 0.012, max_tris=7000, lump_cap=0.003)
    # hull: a long flattened lens, prow lifting like a sled's curl
    n = 14
    for i in range(n + 1):
        u = i / n
        x = -1.0 + 2.1 * u
        wk = math.sin(math.pi * min(0.12 + u * 0.92, 1.0)) ** 0.6
        zz = zc + 0.05 * max(0.0, (u - 0.8) / 0.2) ** 2
        B.ellipsoid((x, 0, zz), (0.12, 0.33 * wk + 0.04, 0.12 * wk + 0.03))
    B.ellipsoid((-0.1, 0, zc + 0.05), (0.75, 0.2, 0.07))         # dorsal ridge under the vanes
    for x in (0.7, 0.0, -0.7):
        for sg in (1, -1):
            B.tube((x, sg * 0.2, zc - 0.07), (x, sg * 0.27, 0.075), 0.032, 0.026)
    B.bone("pelvis", (-0.9, 0, zc), (0.8, 0, zc), "root", 0.4)
    B.bone("head", (0.8, 0, zc), (1.15, 0, zc + 0.05), "pelvis", 0.25)
    # keeled runners (silicified cuticle), prows curled up
    for sg in (1, -1):
        pts = []
        for i in range(15):
            u = i / 14
            x = -0.95 + 2.1 * u
            z = 0.03 + 0.22 * max(0.0, (u - 0.82) / 0.18) ** 2
            pts.append(Vector((x, sg * 0.27, z)))
        pts.append(Vector((1.2, sg * 0.27, 0.3)))
        ud = [Z] * len(pts)
        widths = [0.06] * len(pts)
        kl = _strip(K, pts, widths, ud, 0.022, mats["chitin"], nv=2, name="runner", thin_edge=0.25)
        B.part(kl, "pelvis")
    # heat-pit prow (pits read as dark dimples, not eyes) + slit mouth
    for sg in (1, -1):
        for j in range(4):
            x = 1.02 - 0.07 * j
            B.part(K._blob((x, sg * (0.13 + 0.03 * j), zc + 0.06), (0.016, 0.009, 0.006), mats["slit"],
                           rot=(0.0, 0.0, sg * 0.5)), "head")
    B.part(K._blob((1.08, 0, zc - 0.07), (0.05, 0.11, 0.008), mats["slit"]), "head")
    # vanes: smoked glass, raked back, own bones; red vent slits at roots
    glow = _glow(K, "DS_" + sid, _DS_GLOW, (0.32, 0.2, 0.16), strength=2.5)
    vanes = []
    for i, (x, h, ch) in enumerate(_DS_VANES):
        root_z = zc + 0.115
        bn = f"vane_{i}"

        def vfn(u, v, x=x, h=h, ch=ch, root_z=root_z):
            # u: root -> tip, v: leading -> trailing edge; raked back,
            # rounded tip, a faint camber
            c = ch * (max(1.0 - u ** 2.5, 0.0) ** 0.5 * 0.9 + 0.1)
            le = x + ch * 0.45 - 0.28 * h * u
            return Vector((le - v * c, 0.012 * math.sin(math.pi * v) * u, root_z + h * u))
        o = _grid(K, vfn, 7, 5, mats["crystal"], thick=0.011, name="vane", smooth=60)
        B.bone(bn, (x, 0, root_z - 0.02), (x - 0.28 * h * 0.5, 0, root_z + h * 0.5), "pelvis", -0.1)
        B.part(o, bn)
        for sg in (1, -1):
            B.part(K._blob((x, sg * 0.03, root_z + 0.004), (ch * 0.36, 0.005, 0.011), glow), "pelvis")
        vanes.append(bn)
    # punting limbs: front sickle hooks, rear spikes
    legs = []
    for nm, fx, sy in (("FL", 1, 1), ("FR", 1, -1), ("HL", -1, 1), ("HR", -1, -1)):
        hx = 0.62 if fx > 0 else -0.55
        hip = Vector((hx, 0.3 * sy, zc - 0.04))
        foot = Vector((hx + 0.16 * fx, 0.66 * sy, 0.0))
        out = Vector((0.2 * fx, sy, 0)).normalized()
        pole = hip + out * 0.6 + Z * 0.4
        l1, l2 = 0.34, 0.36
        knee, foot = ik2(hip, l1, l2, foot, pole)
        b0, b1 = f"leg{nm}_0", f"leg{nm}_1"
        B.bone(b0, hip, knee, "pelvis", -0.1)
        B.bone(b1, knee, foot, b0, -0.1)
        B.part(_tube(K, [hip, hip.lerp(knee, 0.5) + Z * 0.015, knee], [0.034, 0.028, 0.022], mats["chitin"], seg=9,
                     name="femur"), b0)
        B.part(_ell(K, knee, (0.025,) * 3, mats["chitin"], seg=10, rings=6, name="knee"), b0)
        if fx > 0:
            pts = [knee, knee.lerp(foot, 0.6) + out * 0.04, foot + Z * 0.03, foot + out * 0.05 + Z * 0.004]
            rad = [0.021, 0.015, 0.008, 0.002]
        else:
            pts = [knee, knee.lerp(foot, 0.55), foot + Z * 0.004]
            rad = [0.021, 0.014, 0.004]
        B.part(_tube(K, pts, rad, mats["chitin"], seg=8, name="hook"), b1)
        legs.append(dict(name=nm, b0=b0, b1=b1, hip=hip, knee=knee, foot=foot, pole=pole, l1=l1, l2=l2,
                         fx=fx, sy=sy))
    info = dict(body_z=zc, rz=0.13, ry=0.35, legs=[], floater=False, ds_legs=legs, vanes=vanes, zc=zc, sid=sid,
                animate=anim_drift_stalker)
    return B, info


def hook_drift_stalker(B, info, p, f, mats, K):
    """Dry ground animal: undo the core's wet floater skin response."""
    _dry_skin(info["sid"])


def anim_drift_stalker(arm, info, p, K):
    A = Anim(K, arm)
    legs, vanes = info["ds_legs"], info["vanes"]
    piv = Vector((-0.9, 0, info["zc"]))
    keel = [Vector((x, sg * 0.27, 0.0)) for x in (-0.95, 0.0, 0.95) for sg in (1, -1)]

    def ride(Qp, dz=0.0):
        """Body offset that keeps the lowest runner point on the ground."""
        low = min((piv + Qp @ (c - piv)).z for c in keel)
        return Vector((0, 0, -low + dz))

    def vane_keys(fr, yaw, rake, t, flut=0.02):
        for i, bn in enumerate(vanes):
            A.key(bn, fr, q=_qa(Z, yaw + flut * math.sin(t * 2 + i * 0.9)) @ _qa(Y, -rake))

    # idle: resting on the runners, vanes trimming to the breeze
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = TAU * (fr - 1) / 96
        Qp = _qa(X, 0.015 * math.sin(t))
        tp = ride(Qp)
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        _legs_ik(A, fr, legs, Qp, tp, piv, [lg["foot"] for lg in legs])
        A.key("head", fr, q=_qa(Z, 0.1 * math.sin(t)) @ _qa(Y, 0.03 * math.sin(2 * t)))
        vane_keys(fr, 0.08 * math.sin(t), 0.0, t)
    # walk: punting along, pairs of limbs pushing back, vanes trimmed
    A.action("A_Walk", 49)
    phase = {"FL": 0.0, "FR": 0.0, "HL": 0.5, "HR": 0.5}
    for fr in range(1, 50):
        x = (fr - 1) / 48
        t = TAU * x
        surge = 0.02 * math.sin(2 * t)
        Qp = _qa(X, 0.02 * math.sin(t)) @ _qa(Y, 0.01 * math.sin(2 * t))
        tp = ride(Qp) + Vector((surge, 0, 0.0))
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        _legs_ik(A, fr, legs, Qp, tp, piv, _gait_feet(legs, x, phase, 0.42, 0.6, 0.09))
        A.key("head", fr, q=_qa(Z, 0.05 * math.sin(t)))
        vane_keys(fr, 0.22, 0.05, t, 0.03)
    # run: heeled over and skimming on one runner, vanes hard over,
    # limbs tucked
    A.action("A_Run", 31)
    for fr in range(1, 32):
        x = (fr - 1) / 30
        t = TAU * x
        heel = 0.17 + 0.02 * math.sin(2 * t)
        Qp = _qa(X, heel) @ _qa(Y, -0.03)
        tp = ride(Qp, 0.012 * math.sin(2 * t) ** 2)      # skimming on the low runner
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        feet = [A.world(Qp, tp, piv, lg["hip"] + Vector((-0.12 * lg["fx"], 0.12 * lg["sy"], -0.14)))
                for lg in legs]
        _legs_ik(A, fr, legs, Qp, tp, piv, feet)
        A.key("head", fr, q=_qa(Y, 0.04))
        vane_keys(fr, 0.38, 0.12, t, 0.05)
    # death: the vanes collapse back along the spine in a fan, the hull
    # settles and lists, the limbs curl in
    A.action("A_Death", 41)
    for fr in range(1, 42, 2):
        u = (fr - 1) / 40
        s_ = _ease(min(u * 1.4, 1.0))
        Qp = _qa(X, 0.08 * s_) @ _qa(Y, 0.02 * s_)
        tp = ride(Qp)
        A.key("pelvis", fr, q=Qp, dw=tp[:])
        feet = [lg["foot"] + Vector((-0.08 * lg["fx"], 0.12 * lg["sy"], 0.0)) * s_ for lg in legs]
        _legs_ik(A, fr, legs, Qp, tp, piv, feet)
        A.key("head", fr, q=_qa(Y, 0.08 * s_) @ _qa(Z, 0.12 * s_))
        for i, bn in enumerate(vanes):
            si = _ease(min(max((u - 0.04 * i) * 1.5, 0.0), 1.0))
            A.key(bn, fr, q=_qa(X, (0.3 if i % 2 else -0.3) * si) @ _qa(Y, -1.38 * si))


# ════════════════════════════════════════════════════════════════════
#  registry
# ════════════════════════════════════════════════════════════════════

def _design(K, sid, **kw):
    d = K.DESIGN.get(sid)
    if d is None:
        return None
    for k, v in kw.items():
        if k == "over":
            d.setdefault("over", {}).update(v)
        else:
            d[k] = v
    return d


def register(K):
    K.CUSTOM_PLANS["ANI_BONE_LANTERN"] = plan_bone_lantern
    K.CUSTOM_PLANS["PRD_CARRION_CHOIR"] = plan_carrion_choir
    K.CUSTOM_PLANS["PRD_FOGLEECH_SWARM"] = plan_fogleech
    K.FEATURE_HOOKS["PRD_FOGLEECH_SWARM"] = hook_fogleech
    K.CUSTOM_PLANS["ANM_LanternMiteSwarm"] = plan_lantern_mites
    K.CUSTOM_PLANS["PRD_GLASSJAW_CLUSTER"] = plan_glassjaw
    K.CUSTOM_PLANS["ANI_NESTWEAVER_DRIFTER"] = plan_nestweaver
    K.CUSTOM_PLANS["PRD_SUTURE_WISP"] = plan_suture_wisp      # the Prime resolves to it
    K.FEATURE_HOOKS["PRD_SUTURE_WISP"] = hook_suture_wisp
    K.CUSTOM_PLANS["PRD_SILT_HOUNDS"] = plan_silt_hound
    K.FEATURE_HOOKS["PRD_SILT_HOUNDS"] = hook_silt_hound
    K.CUSTOM_PLANS["PRD_DRIFT_STALKER"] = plan_drift_stalker
    K.FEATURE_HOOKS["PRD_DRIFT_STALKER"] = hook_drift_stalker
    # canon: "Glow: none" -- light-pipe veins carry light, they do not
    # make it; warm belly tones
    _design(K, "ANI_NESTWEAVER_DRIFTER", membrane=("membrane", (0.92, 0.88, 0.78)), belly=(0.78, 0.67, 0.54))
