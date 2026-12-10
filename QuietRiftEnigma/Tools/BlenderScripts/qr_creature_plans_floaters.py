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
                          lift) over an 11 cm body; six photophores with
                          pigment cups; seven nematocyst-banded tendrils
                          with lure beads; cold blue (~480 nm) glow
                          inside the bladder. Death: the bladder vents,
                          sags and the animal drops onto its tendrils.
  PRD_CARRION_CHOIR       flock of eight sagging, veined beige H2
                          bladders; each body carries a pair of cold
                          blue resonator sacs that pulse in staggered
                          rhythm (the layered subsonic calls).
  PRD_FOGLEECH_SWARM      sixteen 7 cm annulated leeches on two pairs of
                          smoky membrane wings; faint GFP-green (~509
                          nm) dorsal photophore dots.
  ANI_NESTWEAVER_DRIFTER  living kite: soft flat body, four cream
                          membrane fins on opal light-pipe spars, three
                          dorsal gas sacs that squeeze in short bursts,
                          a kite-tail streamer, two weaving palps.
  PRD_GLASSJAW_CLUSTER    sixteen hinged opal jaw pods (glassy,
                          translucent beige, serrated rims) on pink
                          collagen tendon cords that stretch between
                          them; pods hop in a snapping chain reaction.
  ANM_LanternMiteSwarm    twenty-four 1.2 cm mites with glowing GFP-green
                          opisthosomas, ballooning on silk draglines
                          (real dispersal mode of mites and spiders).
  PRD_SUTURE_WISP         grounded 2.6 m ribbon hunter: a twisted,
  (+ _PRIME elite)        knife-flat trunk with oil-sheen thin-film
                          colour (violet edges REFLECTED, not emitted),
                          trailing ribbon fronds, four splayed jointed
                          legs (IK gait), a filament tail on the ground.
                          Prime: taller, denser fronds, harder violet,
                          a raised coiled filament tail with barbs.
  PRD_SILT_HOUNDS         flat swimmer: lens-shaped body, rippling fin
                          fringe, four retractable jointed stabbing
                          limbs, dorsal breathing slits with teal gill
                          lamellae; teal wet sheen (haemocyanin under
                          thin skin) on margins and vessels.
  PRD_DRIFT_STALKER       living land yacht: low sled body on two keeled
                          runners, five smoked-glass vent vanes it trims
                          like sails, red (~620 nm) photophores in the
                          vent slits only, pit-organ prow, four punting
                          / hamstring limbs. Run = heeled over, skimming.

Rig conventions: every plan keeps a "pelvis" bone as the body root.
Accessory bones carry a zero capsule radius and body-chain capsules are
wider than the body, so the core skin solve gives body vertices to the
body chain. "Soft" parts (tendrils, cords, fins, ribbons, tails) are
separate meshes pre-weighted here with the core skin solve over a bone
subset; they enter B.parts under a dummy group name ("_soft") that no
bone has, so the core's rigid weight is ignored by the armature.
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
    for fr in (1, 4, 8, 12, 16, 20, 24, 28, 32, 36, 41):
        u = (fr - 1) / 40
        s = _ease(u * 1.25)
        sag = _ease((fr - 3) / 26)
        shake = 0.06 * math.sin(fr * 1.9) * (1 - _ease((fr - 1) / 14))
        Qp = _qa(X, 0.08 * sag + shake) @ _qa(Y, 0.06 * sag)
        A.key("pelvis", fr, q=Qp, dw=(0.04 * s, 0.02 * s, -drop * s))
        A.key("bladder", fr, q=_qa(Y, 0.12 * sag) @ _qa(X, -0.06 * sag))
        A.scale("bladder", fr, 1.0 + 0.2 * sag, 1.0 - 0.74 * sag)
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
_CC_PROF = [(0.0, 0.16), (0.06, 0.46), (0.18, 0.78), (0.36, 0.96), (0.55, 1.0), (0.72, 0.93), (0.86, 0.74),
            (0.95, 0.44), (1.0, 0.0)]


def plan_carrion_choir(sid, p, f, mats, K):
    """A flock of small H2 bladders (0.32-0.46 m; ~25-55 L, 30-60 g of
    lift each) over 10 cm bodies. Each body carries a pair of cold blue
    resonator sacs: inflatable air sacs like a frog's vocal sacs, the
    animals' layered low calls, lit from inside."""
    P = K.P
    n = int(f.get("bladder_flock", 8))
    rnd = random.Random(11)
    zc = 1.55
    cols = _scatter(n, (0, 0, zc), (1.05, 0.85, 0.3), 0.55, 5)
    B = _body(K, 0.004, max_tris=3600, lump_cap=0.0008)
    B.bone("pelvis", (0, 0, zc - 0.08), (0, 0, zc + 0.08), "root", 0.0)
    blad = _gas_bladder_mat(K, sid, (0.76, 0.72, 0.58), (0.5, 0.43, 0.3), vein_m=0.06, blotch=(0.6, 0.58, 0.38),
                            coat=(0.4, 0.15), rough=0.36)
    sac = _glow(K, "CC_" + sid, _CC_GLOW, (0.6, 0.72, 0.86), strength=1.6)
    tmat = _tissue(K, "CCt_" + sid, (0.74, 0.7, 0.6), rough=0.4, coat=(0.4, 0.14), bands=0.1, band_m=0.018)
    members = []
    for i, c in enumerate(cols):
        sc = rnd.uniform(0.8, 1.15)
        r = 0.2 * sc
        hb = 1.75 * r
        yaw = rnd.uniform(0, TAU)
        side = Vector((math.cos(yaw), math.sin(yaw), 0))
        B.ellipsoid(c + Vector((0, 0, -0.05 * sc)), (0.042 * sc, 0.038 * sc, 0.05 * sc))
        B.ball(c + Vector((0, 0, -0.004)), 0.03 * sc)
        for k in range(5):
            a = TAU * k / 5 + yaw
            B.ball(c + Vector((math.cos(a) * 0.018 * sc, math.sin(a) * 0.018 * sc, -0.097 * sc)), 0.009 * sc)
        mb = f"m{i}"
        B.bone(mb, c + Vector((0, 0, -0.105 * sc)), c, "pelvis", 0.06 * sc)
        B.bone(mb + "_bl", c, c + Vector((0, 0, hb)), mb, 0.0)
        B.bone(mb + "_sac", c + Vector((0, 0, -0.02 * sc)), c + Vector((0, 0, -0.075 * sc)), mb, 0.0)
        mouth = K._blob(c + Vector((0, 0, -0.106 * sc)), (0.01 * sc, 0.01 * sc, 0.003 * sc), mats["slit"])
        B.part(mouth, mb)
        bl = _lumpy_lathe(K, _CC_PROF, c, hb, r, 32, 18, blad, 0.07, i + 1)
        B.part(bl, mb + "_bl")
        for sg in (-1, 1):
            o = _ell(K, c + side * (sg * 0.05 * sc) + Vector((0, 0, -0.046 * sc)),
                     (0.036 * sc, 0.03 * sc, 0.034 * sc), sac, seg=14, rings=9, rot=_qa(Z, yaw), name="sac")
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
                pts.append(c + d * (0.02 + 0.03 * u) * sc + Vector((-d.y, d.x, 0)) * 0.01 * math.sin(3 * u + ph) +
                           Vector((0, 0, -0.09 * sc - ln * u)))
                radii.append((0.0032 * (1 - u) + 0.0009 * u) * sc)
            tb = _tube(K, pts, radii, tmat, seg=6, name="tendril")
            ch = [f"{mb}_t{a_}_0", f"{mb}_t{a_}_1"]
            B.bone(ch[0], pts[0], pts[4], mb, 0.003)
            B.bone(ch[1], pts[4], pts[8], ch[0], 0.003)
            _soft(B, K, tb, [mb] + ch)
            chains.append(ch)
            dirs.append(d)
        members.append(dict(bone=mb, c=c.copy(), s=sc, hb=hb, chains=chains, dirs=dirs, low=c.z - 0.105 * sc,
                            ph=rnd.uniform(0, TAU), rate=2 + i % 3, st=rnd.randint(0, 9),
                            tilt=(rnd.uniform(-0.2, 0.2), rnd.uniform(-0.2, 0.2)),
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
    # death: the flock drops out of the air one by one; each bag vents
    # and slumps over its body, tendrils splayed on the ground
    A.action("A_Death", 41)
    for m in mem:
        b, st = m["bone"], m["st"]
        drop = m["low"] - 0.072 * m["s"]
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / max(30 - st, 1), 0.0), 1.0)
            s_ = _ease(u)
            sag = _ease(min(u * 1.4, 1.0))
            Qm = _qa(X, m["tilt"][0] * sag) @ _qa(Y, m["tilt"][1] * sag)
            A.key(b, fr, q=Qm, dw=(m["slide"][0] * s_, m["slide"][1] * s_, -drop * s_))
            A.key(b + "_bl", fr, q=_qa(Y, 0.14 * sag) @ _qa(X, -0.08 * sag))
            A.scale(b + "_bl", fr, 1.0 + 0.22 * sag, 1.0 - 0.72 * sag)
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
    """Thirty thumb-sized (6-8 cm) flattened leeches, each on a pair of
    smoky lateral flight membranes, packed loose enough to read as a
    drifting stain. Faint green photophore dots in the skin (hook)."""
    n = max(int(f.get("leech_swarm", 16)), 30)
    rnd = random.Random(23)
    zc = 1.0
    pts = _scatter(n, (0, 0, zc), (0.62, 0.5, 0.28), 0.085, 9)
    B = _body(K, 0.0012, max_tris=9000, lump_cap=0.0002)
    B.bone("pelvis", (0, 0, zc - 0.05), (0, 0, zc + 0.05), "root", 0.0)
    wing = K.R.membrane("FLw_" + sid, (0.3, 0.3, 0.31), veins=True, vein_rgb=(0.16, 0.16, 0.17), rough=0.35)
    leeches = []
    for i, c in enumerate(pts):
        ln = rnd.uniform(0.06, 0.08)
        wd = ln * 0.19
        th = ln * 0.11
        yaw = rnd.gauss(0.0, 0.6)
        pit = rnd.uniform(-0.25, 0.25)
        fwd = Vector((math.cos(yaw) * math.cos(pit), math.sin(yaw) * math.cos(pit), math.sin(pit)))
        q, side, up = _frame_q(fwd)
        for x, wk, tk in _FL_PROF:
            B.ellipsoid(c + fwd * (x * ln), (ln * 0.11, wd * 0.5 * wk, th * 0.5 * tk), q)
        B.ellipsoid(c - fwd * (0.5 * ln) - up * (th * 0.15), (ln * 0.08, wd * 0.6, th * 0.28), q)
        lb = f"l{i}"
        B.bone(lb, c, c + fwd * (0.52 * ln), "pelvis", th * 0.9)
        B.bone(lb + "_t", c, c - fwd * (0.56 * ln), lb, th * 0.9)
        for sg, nm in ((1, "_wl"), (-1, "_wr")):
            root = c + fwd * (-0.03 * ln) + up * (th * 0.3) + side * (sg * wd * 0.35)
            span = ln * 0.55
            chord = ln * 0.5

            def wfn(u, v, root=root, sg=sg, span=span, chord=chord, fwd=fwd, side=side, up=up):
                cu = chord * (max(1.0 - u ** 2.2, 0.0) ** 0.5 * 0.92 + 0.08)
                xle = chord * (0.4 - 0.25 * u)
                return root + fwd * (xle - v * cu) + side * (sg * span * u) + up * (0.12 * span * u * u)
            o = _grid(K, wfn, 4, 4, wing, thick=0.0004, name="wing")
            B.bone(lb + nm, root, root + side * (sg * span), lb, 0.0)
            B.part(o, lb + nm)
        fl = Vector((fwd.x, fwd.y, 0.0)).normalized()
        leeches.append(dict(bone=lb, c=c.copy(), fwd=fwd, side=side, up=up, th=th, fl=fl,
                            ph=rnd.uniform(0, TAU), st=rnd.randint(0, 12), roll=rnd.uniform(-0.25, 0.25),
                            curl=rnd.choice((-1, 1)) * rnd.uniform(0.5, 1.0),
                            slide=(rnd.uniform(-0.15, 0.15), rnd.uniform(-0.15, 0.15))))
    info = dict(body_z=zc, rz=0.3, ry=0.25, legs=[], floater=True, leeches=leeches, sid=sid,
                animate=anim_fogleech)
    return B, info


def hook_fogleech(B, info, p, f, mats, K):
    _skin_dots(info.get("sid", "PRD_FOGLEECH_SWARM"), K, _FL_GLOW, 0.0065, 0.22, 0.2, 1.5)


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
                A.key(b + "_wl", fr, q=_qa(l["fwd"], fl))
                A.key(b + "_wr", fr, q=_qa(l["fwd"], -fl))
    # death: they drop out of the bank one after another, land flat,
    # curl, membranes splayed
    A.action("A_Death", 41)
    for l in L:
        b, st = l["bone"], l["st"]
        drop = l["c"].z - l["th"] * 0.5 - 0.0015
        D = _qa(l["fl"], l["roll"]) @ l["fwd"].rotation_difference(l["fl"])
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / max(28 - st, 1), 0.0), 1.0)
            s_ = u * u * (2.0 - u)
            tw = 0.5 * math.sin(fr * 1.3 + l["ph"]) * (1 - s_) * (u > 0)
            A.key(b, fr, q=QI.slerp(D, s_) @ _qa(l["up"], tw),
                  dw=(l["slide"][0] * s_, l["slide"][1] * s_, -drop * s_))
            A.key(b + "_t", fr, q=_qa(l["up"], l["curl"] * _ease(u * 1.2)))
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
    B.bone("pelvis", (0, 0, zc - 0.05), (0, 0, zc + 0.05), "root", 0.0)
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
        B.bone(mb, c - fwd * (0.006 * s), c + fwd * (0.0075 * s), "pelvis", 0.0045 * s)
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
        B.bone(mb + "_s", sp, sp + sdir * 0.1, mb, 0.0)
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
        lay = Vector((math.cos(m["lay"]), math.sin(m["lay"]), -0.012)).normalized()
        D = m["sdir"].rotation_difference(lay)
        for fr in range(1, 42, 2):
            u = min(max((fr - 1 - st) / max(26 - st, 1), 0.0), 1.0)
            s_ = u * u * (2.0 - u)
            A.key(b, fr, q=_qa(Z, 0.6 * s_ * math.sin(m["ph"])),
                  dw=(m["slide"][0] * s_, m["slide"][1] * s_, -drop * s_))
            Qp = _qa(Z, 0.6 * s_ * math.sin(m["ph"]))
            A.key(b + "_s", fr, q=QI.slerp(Qp.inverted() @ D, _ease(u * 1.15)))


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
