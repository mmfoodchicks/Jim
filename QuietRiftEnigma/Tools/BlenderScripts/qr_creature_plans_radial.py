"""
Quiet Rift: Enigma -- creature plug-in C1: radial / disc animals, worms
and buried ambushers. Loaded by qr_build_photoreal_creatures.py
(register(K), K = that module); see the plug-in registry comment there.

Body plans follow the Visual World Bible fauna table and the canon
review; materials follow PLANET_MATERIALS_SCIENCE.md (opal-A skeleton,
iron biominerals only where the palette says iron, ONE signature cue
per species, bodies matte).

  ANI_PEBBLE_SKITTER     radial disc, frosted opal-ceramic pebble shield,
                         ten stilt legs (IK-planted, alternating
                         pentapods, coin-wobble), ring-mouth underneath
  ANI_BASIN_TREADER      wide disc on eight telescoping ceramic-sleeved
                         piston legs (aim + telescope gait), cilia ring
  ANI_LATCHFIN_MITE      1.4 cm legless puck, eight adhesive fin lobes
                         with translucent opal rims; suction-snap hops
  ANI_GLEAM_LARVER       segmented burrowing tube, guanine-mirror plates
                         under an opal coat, three bone anchor hooks
  PRD_NEEDLE_MAW         buried cone; a ring of bone-opal needle plates
                         folds flat like rock flakes and flares on strike
  PRD_SHELLMAW_AMBUSHER  broad low black shell hump, mud + opal-sinter
                         crust, hinged trapdoor maw
  PRD_TRENCH_DIGGERS     legless segmented digger; counter-rotating
                         collars of bone teeth with magnetite caps
  (+ _SAPPER elite)      bigger collars, a third collar, goethite head
                         plates
  ANM_BurrowEel          mud-burrow eel column, opal ring bands, red ring
                         maw; strike / flop
  ANI_CRACKRUNNER        black silicified spine-chain with goethite rims:
                         uncurled millipede crawl (A_Walk), curls into a
                         rolling hoop (A_Run)

Rig conventions (see the core module): every plan keeps a "pelvis" bone
as the body root; accessory bones (legs, plates, fins, collars) carry a
zero capsule radius so the skin solve never hands them body vertices,
and the body-chain capsules are a little wider than the body so they
always win. Rigid parts ride one bone each.
"""

import math
import random

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector, noise

X = Vector((1, 0, 0))
Y = Vector((0, 1, 0))
Z = Vector((0, 0, 1))
QI = Quaternion()

SIDS = ("ANI_PEBBLE_SKITTER", "ANI_BASIN_TREADER", "ANI_LATCHFIN_MITE", "ANI_GLEAM_LARVER",
        "PRD_NEEDLE_MAW", "PRD_SHELLMAW_AMBUSHER", "PRD_TRENCH_DIGGERS", "ANM_BurrowEel",
        "ANI_CRACKRUNNER")


# ─── small math ─────────────────────────────────────────────────────

def _ease(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def _qa(axis, ang):
    ax = Vector(axis)
    if ax.length < 1e-9 or abs(ang) < 1e-12:
        return Quaternion()
    return Quaternion(ax.normalized(), ang)


def _smooth_pulse(u, a, b, c, d):
    """0 before a, eases to 1 over a..b, holds to c, eases back to 0 by d."""
    if u <= a or u >= d:
        return 0.0
    if u < b:
        return _ease((u - a) / max(b - a, 1e-6))
    if u <= c:
        return 1.0
    return 1.0 - _ease((u - c) / max(d - c, 1e-6))


def ik2(hip, l1, l2, target, pole):
    """Two-segment IK: knee position for a leg of lengths l1 / l2 from
    hip to target, bending toward pole. Target is clamped into reach."""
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


# ─── animation helper ───────────────────────────────────────────────

class Anim:
    """Keys rotations given in WORLD axes (relative to the parent's posed
    frame, i.e. Q_child_total = Q_parent_total @ q) and offsets in world
    or bone-local axes, converted to each bone's rest-local frame. Euler
    continuity is kept per bone so long spins do not flip."""

    def __init__(self, K, arm):
        self.K, self.arm = K, arm
        self.rest = {b.name: b.matrix_local.to_3x3() for b in arm.data.bones}
        self.head = {b.name: b.head_local.copy() for b in arm.data.bones}
        self.tail = {b.name: b.tail_local.copy() for b in arm.data.bones}
        self.prev = {}

    def action(self, name, frames):
        self.K._new_action(self.arm, name, frames)
        self.prev = {}

    def key(self, bone, fr, q=None, dw=None, dl=None):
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
        elif dl is not None:
            loc = tuple(dl)
        self.K._k(self.arm, bone, fr, rot=rot, loc=loc)

    def spin(self, bone, fr, ang):
        """Rotation about the bone's own axis (local Y), unwrapped."""
        self.K._k(self.arm, bone, fr, rot=(0.0, ang, 0.0))

    def world(self, Qp, tp, pivot, x):
        return pivot + tp + Qp @ (Vector(x) - pivot)


# ─── geometry helpers ───────────────────────────────────────────────

def _rod(K, p0, p1, r0, r1, mat, seg=8, name="rod"):
    o = K.P.tube_path(name, [Vector(p0), Vector(p1)], r0, seg, radii=[r0, r1])
    K.P.shade_smooth_auto(o, 70)
    K.P.assign(o, mat)
    return o


def _path(K, pts, radii, mat, seg=8, name="path"):
    o = K.P.tube_path(name, [Vector(v) for v in pts], radii[0], seg, radii=list(radii))
    K.P.shade_smooth_auto(o, 70)
    K.P.assign(o, mat)
    return o


def _ball(K, c, semi, mat, seg=10, rings=6, rot=None, name="ball"):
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


def _lump_sphere(K, c, semi, mat, seed, amp=0.1, freq=1.4, seg=32, rings=16, flat_bottom=0.0, name="lump"):
    """Irregular rounded stone / nodule: a sphere displaced by low-frequency
    Perlin noise (deterministic per seed), optionally flattened below."""
    bpy.ops.mesh.primitive_uv_sphere_add(radius=1.0, location=(0, 0, 0), segments=seg, ring_count=rings)
    o = bpy.context.active_object
    o.name = name
    off = Vector((seed * 1.731 + 3.1, seed * 2.917 - 7.3, seed * 0.613 + 1.9))
    for v in o.data.vertices:
        d = v.co.normalized()
        k = 1.0 + amp * noise.noise(d * freq + off) + amp * 0.35 * noise.noise(d * freq * 2.7 - off)
        co = d * k
        if flat_bottom and co.z < 0:
            co.z *= (1.0 - flat_bottom)
        v.co = Vector((co.x * semi[0], co.y * semi[1], co.z * semi[2])) + Vector(c)
    K.P.shade_smooth_auto(o, 70)
    K.P.assign(o, mat)
    return o


def _lathe_along(K, prof, base, direction, mat, seg=20, name="lathe", smooth=60):
    o = K.P.lathe(name, prof, seg, axis='Z')
    K._orient(o, Vector(base), Vector(direction))
    K.P.shade_smooth_auto(o, smooth)
    K.P.assign(o, mat)
    return o


def _lobe(K, Rx, Ry, hinge_x, thick, mat, cup=0.0, nu=7, nv=16, name="lobe"):
    """Smooth D-shaped fin lobe in the XY plane (hinge line at x=hinge_x,
    rounded free edge (Rx cos, Ry sin)); polar grid, solidified; `cup`
    lifts the free edge (fraction of Rx) like a suction rim."""
    bm = bmesh.new()
    rows = []
    for i in range(nu + 1):
        u = i / nu
        row = []
        for j in range(nv + 1):
            ph = -math.pi / 2 + math.pi * j / nv
            h = Vector((hinge_x, Ry * 0.98 * math.sin(ph), 0.0))
            e = Vector((Rx * math.cos(ph), Ry * math.sin(ph), 0.0))
            pt = h.lerp(e, u)
            pt.z = cup * Rx * u ** 3
            row.append(bm.verts.new(pt))
        rows.append(row)
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = K.P.mesh_object(name, bm)
    so = o.modifiers.new("so", 'SOLIDIFY')
    so.thickness = thick
    so.offset = 0.0
    K.P.apply_all(o)
    K.P.shade_smooth_auto(o, 80)
    K.P.assign(o, mat)
    return o


def _flat_fin(K, outline_xy, thick_fn, mat, cuts=2, name="fin"):
    """Flat outline in the XY plane, thickness along Z by thick_fn(x, y)."""
    o = K.P.profile_slab(name, [(x, y) for x, y in outline_xy], lambda x, z: thick_fn(x, z), cuts=cuts)
    # profile_slab builds in XZ with thickness on Y: rotate +90 deg about X
    o.data.transform(Matrix.Rotation(math.radians(90), 4, 'X'))
    K.P.shade_smooth_auto(o, 50)
    K.P.assign(o, mat)
    return o


def _arc_plate(K, x0, x1, radius_fn, a0, a1, thick, mat, nu=6, nv=10, zc=0.0, taper=0.15, name="plate"):
    """Curved plate wrapping a body running along X: x from x0 (front) to
    x1 (back), angle a0..a1 measured from straight up (radians, +Y side
    positive), at radius radius_fn(x). Solid thickness `thick`; the
    trailing corners are rounded by `taper`."""
    bm = bmesh.new()
    rows = []
    for i in range(nu + 1):
        u = i / nu
        x = x0 + (x1 - x0) * u
        # rounded outline: narrow a little at both ends
        w = 1.0 - taper * (2 * u - 1) ** 4
        row = []
        for j in range(nv + 1):
            v = j / nv
            a = (a0 + (a1 - a0) * v) * w
            r = radius_fn(x)
            row.append(bm.verts.new((x, math.sin(a) * r, zc + math.cos(a) * r)))
        rows.append(row)
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((rows[i][j], rows[i + 1][j], rows[i + 1][j + 1], rows[i][j + 1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = K.P.mesh_object(name, bm)
    so = o.modifiers.new("so", 'SOLIDIFY')
    so.thickness = thick
    so.offset = 1.0
    K.P.apply_all(o)
    K.P.shade_smooth_auto(o, 45)
    K.P.assign(o, mat)
    return o


def _low_tris(o):
    return sum(len(p.vertices) - 2 for p in o.data.polygons)


_MB_MIN_RES = 0.006     # Blender clamps MetaBall.resolution at 0.005 m


def body(K, res, max_tris=None):
    """K.Body for this plan. Below Blender's minimum metaball resolution
    (cm-scale animals) the metaball pass runs scaled up by F and the mesh
    is scaled back, so a 1.4 cm mite gets the same smooth surface a 2 m
    grazer does. max_tris caps the decimation target (a body that is
    mostly hidden under a shell needs far fewer than the core's default).
    Local subclass: the core Body is untouched."""
    if res >= _MB_MIN_RES and max_tris is None:
        return K.Body(res)

    class _ScaledBody(K.Body):
        def build_mesh(self, name, target_tris, lump=0.0, lump_scale=1.0):
            if max_tris is not None:
                target_tris = min(target_tris, max_tris)
            if self.res >= _MB_MIN_RES:
                return K.Body.build_mesh(self, name, target_tris, lump, lump_scale)
            F = _MB_MIN_RES / self.res
            saved = (self.elems, self.res)
            # metaball fields scale exactly with position + radius
            # (an ellipsoid's size is a shape factor on the radius)
            self.elems = [(t, co * F, r * F, size, q) for t, co, r, size, q in self.elems]
            self.res = self.res * F
            try:
                ob = K.Body.build_mesh(self, name, target_tris, lump * F, lump_scale * F)
            finally:
                self.elems, self.res = saved
            ob.data.transform(Matrix.Scale(1.0 / F, 4))
            ob.data.update()
            return ob

    return _ScaledBody(res)


def _carrier(B, name, body_bone="pelvis", eps=1e-4):
    """A still child of the body bone that carries its animated
    accessory bones (legs, fins). The core skin solve blends a body
    bone's distal vertices up to 50/50 with its nearest child bone; with
    the accessories parented here, that child is this bone (same capsule,
    radius a hair smaller: never primary, always the nearest child), so
    the disc no longer crumples when a leg or fin moves. Never keyed, so
    it follows the body bone exactly. Add it before the accessories."""
    for b in B.bones:
        if b[0] == body_bone:
            B.bone(name, b[1], b[2], body_bone, b[4] - eps, b[5] - eps)
            return name
    raise KeyError(body_bone)


# ─── materials (built per build; R / P helpers, no core changes) ─────

def _lin(c):
    return tuple(max(0.0, x) ** 2.2 for x in c)


def _pebble_mat(K, key, tint, coat=(0.45, 0.2)):
    """Frosted opal-ceramic dorsal shield that passes for a river pebble:
    stone-grey mottling at mm scale, dark basalt-like specks, satin
    glaze (S2 low end), milky thin rim."""
    R = K.R
    m, nt, b, tc = R._new("Pebble_" + key)
    n = R._noise(nt, tc, 160.0, 8.0, 0.62)
    base = R._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.72 for c in _lin(tint))),
                                         (0.5, _lin(tint)),
                                         (0.72, tuple(min(1.0, c * 1.22) for c in _lin(tint)))])
    # large faint banding / weathering
    n2 = R._noise(nt, tc, 22.0, 4.0, 0.5)
    band = R._ramp(nt, n2.outputs["Fac"], [(0.35, (0.86, 0.86, 0.86)), (0.65, (1.08, 1.07, 1.05))])
    col = R._mix_rgb(nt, 1.0, base, band, 'MULTIPLY')
    # dark mineral specks (pyroxene-like), ~0.5 mm
    vo = nt.nodes.new("ShaderNodeTexVoronoi")
    vo.inputs["Scale"].default_value = 1500.0
    nt.links.new(tc.outputs["Object"], vo.inputs["Vector"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(vo.outputs["Color"], sep.inputs["Color"])
    spk = R._math(nt, 'MULTIPLY', R._math(nt, 'LESS_THAN', sep.outputs["Red"], 0.05),
                  R._math(nt, 'LESS_THAN', vo.outputs["Distance"], 0.45))
    col = R._mix_rgb(nt, spk, col, _lin((0.12, 0.115, 0.11)))
    nt.links.new(col, b.inputs["Base Color"])
    rr = R._math(nt, 'MULTIPLY_ADD', n.outputs["Fac"], 0.2)
    rr.node.inputs[2].default_value = 0.42
    nt.links.new(rr, b.inputs["Roughness"])
    R._chain_normal(nt, b, n.outputs["Fac"], 0.12, distance=0.0006)
    b.inputs["IOR"].default_value = 1.47
    R.glaze(m, coat)
    R.thin_edges(m, (0.74, 0.72, 0.68), amount=0.35)
    R.sparkle(m, cell_m=0.0008, density=0.06, gloss=0.35, strength=0.15)
    return m


def _bone_mat(K, key, tint, coat=None, rough=0.42):
    """Opaque bone-opal (opal-A laminae bonded by protein; pores scatter,
    so it is never clear glass). S2 satin."""
    return K.R.opal("BoneOpal_" + key, tint, rough=rough, coat=coat or K.R.S2, edge=0.22,
                    milk=tuple(min(1.0, c * 1.08 + 0.04) for c in tint), laminae=0.002, sparkle_m=0.0015)


def _mirror_mat(K, key, base=(0.66, 0.68, 0.72)):
    """Gleam Larver mirror plate: a guanine-platelet multilayer reflector
    (fish-silvering mechanism; broadband specular reflectance well above
    a dielectric's 4%, so it renders as metallic) under a thin opal plate
    (the clear coat, IOR 1.45). Faint thin-film drift, plate-scale
    patchiness, opal laminae in the coat bump."""
    R = K.R
    m, nt, b, tc = R._new("Mirror_" + key)
    n = R._noise(nt, tc, 55.0, 4.0, 0.5)
    film = R._ramp(nt, n.outputs["Fac"], [(0.2, _lin(tuple(c * 0.96 for c in (0.8, 0.8, 0.9)))), (0.45, _lin(base)),
                                         (0.62, _lin((0.8, 0.86, 0.84))), (0.85, _lin((0.88, 0.85, 0.76)))])
    n2 = R._noise(nt, tc, 9.0, 3.0, 0.5)
    dim = R._ramp(nt, n2.outputs["Fac"], [(0.3, (0.9, 0.9, 0.9)), (0.7, (1.0, 1.0, 1.0))])
    nt.links.new(R._mix_rgb(nt, 1.0, film, dim, 'MULTIPLY'), b.inputs["Base Color"])
    b.inputs["Metallic"].default_value = 1.0
    rr = R._math(nt, 'MULTIPLY_ADD', n2.outputs["Fac"], 0.08)
    rr.node.inputs[2].default_value = 0.06
    nt.links.new(rr, b.inputs["Roughness"])
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'BANDS'
    wv.inputs["Scale"].default_value = 260.0
    wv.inputs["Distortion"].default_value = 3.0
    nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
    R._chain_normal(nt, b, wv.outputs["Fac"], 0.05, distance=0.0002)
    R.glaze(m, K.R.S2_HI)
    return m


def _fin_mat(K, key, tint, edge_rgb, r0=0.0046, r1=0.0074):
    """Adhesive fin: a thin dark protein lamina whose free rim is laid
    down as opal -- the canon 'translucent fin edges'. Opaque UE
    materials can't transmit, so the rim is lightened and warmed in base
    colour by its distance from the body centre (object space,
    elliptical radius r0 -> r1), plus a little curvature paleness."""
    R = K.R
    m, nt, b, tc = R._new("Fin_" + key)
    n = R._noise(nt, tc, 2500.0, 4.0, 0.5)
    inner = R._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.85 for c in _lin(tint))),
                                          (0.7, tuple(c * 1.1 for c in _lin(tint)))])
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    ey = R._math(nt, 'DIVIDE', sep.outputs["Y"], 0.86)
    rr = R._math(nt, 'SQRT', R._math(nt, 'ADD', R._math(nt, 'MULTIPLY', sep.outputs["X"], sep.outputs["X"]),
                                      R._math(nt, 'MULTIPLY', ey, ey)))
    mr = R._node(nt, "ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = r0
    mr.inputs["From Max"].default_value = r1
    nt.links.new(rr, mr.inputs["Value"])
    g = R._math(nt, 'POWER', mr.outputs["Result"], 2.2)
    col = R._mix_rgb(nt, g, inner, _lin(edge_rgb))
    # fine radial fin rays (fibre bundles) darken slightly
    wv = nt.nodes.new("ShaderNodeTexWave")
    wv.wave_type = 'RINGS'
    wv.inputs["Scale"].default_value = 3.0
    wv.inputs["Distortion"].default_value = 1.0
    nt.links.new(tc.outputs["Object"], wv.inputs["Vector"])
    nt.links.new(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.36
    b.inputs["IOR"].default_value = 1.45
    R.glaze(m, (0.5, 0.14))
    R.thin_edges(m, edge_rgb, amount=0.2)
    return m


def _mud_mat(K, key, tint=(0.3, 0.22, 0.15)):
    """Drying wetland mud crust (scanned ground, dyed): matte, S0."""
    P = K.P
    maps = P.ambientcg("Ground054")
    grey = K._scan_mean_max(maps["diff"])
    return P.scan_material("Mud_" + key, maps, scale=1.6, hue_sat_val=(0.5, 0.0, 0.8 / max(grey, 1e-3)),
                           tint=tuple(c / 0.8 for c in _lin(tint)), metal=0.0, rough_add=0.08)


def _rock_mat(K, key, tint, scale=2.0):
    """Scanned rock relief, dyed (matte stone, S0)."""
    P = K.P
    maps = P.ambientcg("Rock030")
    grey = K._scan_mean_max(maps["diff"])
    return P.scan_material("Rock_" + key, maps, scale=scale, hue_sat_val=(0.5, 0.0, 0.8 / max(grey, 1e-3)),
                           tint=tuple(c / 0.8 for c in _lin(tint)), metal=0.0)


def _sinter_mat(K, key, tint=(0.8, 0.77, 0.68)):
    """Opaline sinter (geyserite) growths: porous hot-spring opal, dull
    satin with glints on the knobs (S2 low)."""
    return K.R.opal("Sinter_" + key, tint, rough=0.55, coat=(0.45, 0.2), edge=0.3, milk=(0.9, 0.88, 0.82),
                    laminae=0.003, sparkle_m=0.002, variation=0.22)


def _mud_stain(K, m, rgb, z0, z1, scale):
    """Dried-mud cake low on a body (rest-pose object Z: the bake is made
    in rest pose). Mud dries in crisp-edged sheets, so the mask is a
    narrow threshold on (height + noise): mud up to about the middle of
    z0..z1 with a ragged edge, plus splash patches higher up. Mud is
    matte, so it also kills the clear coat and roughens the surface."""
    R = K.R
    nt = m.node_tree
    b = R._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    n = R._noise(nt, tc, scale, 6.0, 0.62)
    h = R._node(nt, "ShaderNodeMapRange")                  # 1 at z0 .. 0 at z1
    h.inputs["From Min"].default_value = z0
    h.inputs["From Max"].default_value = z1
    h.inputs["To Min"].default_value = 1.0
    h.inputs["To Max"].default_value = 0.0
    nt.links.new(sep.outputs["Z"], h.inputs["Value"])
    v = R._math(nt, 'ADD', h.outputs["Result"], R._math(nt, 'MULTIPLY', R._math(nt, 'SUBTRACT', n.outputs["Fac"], 0.5),
                                                        1.3))
    edge = R._node(nt, "ShaderNodeMapRange")
    edge.inputs["From Min"].default_value = 0.46
    edge.inputs["From Max"].default_value = 0.54
    nt.links.new(v, edge.inputs["Value"])
    n2 = R._noise(nt, tc, scale * 2.6, 5.0, 0.6)
    sm = R._node(nt, "ShaderNodeMapRange")
    sm.inputs["From Min"].default_value = 0.63
    sm.inputs["From Max"].default_value = 0.67
    nt.links.new(n2.outputs["Fac"], sm.inputs["Value"])
    fac = R._math(nt, 'MULTIPLY', R._math(nt, 'MAXIMUM', edge.outputs["Result"], sm.outputs["Result"]), 0.95)
    # the mud itself: mottled, darker where thick
    n3 = R._noise(nt, tc, scale * 14.0, 6.0, 0.6)
    mudc = R._ramp(nt, n3.outputs["Fac"], [(0.35, tuple(c * 0.75 for c in _lin(rgb))), (0.65, _lin(rgb))])
    nt.links.new(R._mix_rgb(nt, fac, R._color_socket(nt, b), mudc), b.inputs["Base Color"])
    nt.links.new(R._mix_f(nt, fac, R._rough_socket(nt, b), 0.93), b.inputs["Roughness"])
    cw = b.inputs["Coat Weight"]
    src = cw.links[0].from_socket if cw.is_linked else cw.default_value
    nt.links.new(R._mix_f(nt, fac, src, 0.0), cw)
    return m


def _matte(K, key, rgb, rough=0.6, coat=None):
    R = K.R
    m, nt, b, tc = R._new("Matte_" + key)
    n = R._noise(nt, tc, 40.0, 4.0, 0.55)
    nt.links.new(R._ramp(nt, n.outputs["Fac"], [(0.3, tuple(c * 0.85 for c in _lin(rgb))),
                                               (0.7, tuple(min(1.0, c * 1.1) for c in _lin(rgb)))]),
                 b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = rough
    if coat:
        R.glaze(m, coat)
    return m


def _dry_skin(sid, rough_mul=0.8, rough_add=0.2):
    """FEATURE_HOOK helper: the core makes 'buried' / 'floater' skins wet
    (scan roughness x0.6 + 0.05). Put a dry-ground animal back to the
    normal x0.8 + 0.2 response."""
    m = bpy.data.materials.get(f"Skin_{sid}")
    if m is None:
        return
    for n in m.node_tree.nodes:
        if n.type == 'MATH' and n.operation == 'MULTIPLY_ADD' and not n.inputs[1].is_linked and \
                abs(n.inputs[1].default_value - 0.6) < 1e-6 and abs(n.inputs[2].default_value - 0.05) < 1e-6:
            n.inputs[1].default_value = rough_mul
            n.inputs[2].default_value = rough_add


def _skin_relief(sid, tiles_per_m):
    """FEATURE_HOOK helper: the core box-projects the scanned hide at
    <= 60 tiles/m (one tile per ~1.7 cm at best). On a cm-scale animal
    that puts whole wrinkles across the body; set the true scale."""
    m = bpy.data.materials.get(f"Skin_{sid}")
    if m is None:
        return
    for n in m.node_tree.nodes:
        if n.type == 'MAPPING':
            n.inputs["Scale"].default_value = (tiles_per_m,) * 3


def _stone_skin(sid, K, scan="Rock030", tiles_per_m=2.2):
    """FEATURE_HOOK helper: swap the scanned relief under Skin_<sid> from
    hide to weathered stone (same colour logic, keeps the palette), so a
    rock-mimic's exposed body takes the grain of the stones around it."""
    m = bpy.data.materials.get(f"Skin_{sid}")
    if m is None:
        return
    maps = K.P.ambientcg(scan)
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image is not None:
            fp = n.image.filepath.lower()
            if "_color" in fp and "diff" in maps:
                n.image = K.P._img(maps["diff"], False)
            elif "_roughness" in fp and "rough" in maps:
                n.image = K.P._img(maps["rough"], True)
            elif "_normalgl" in fp and "nor_gl" in maps:
                n.image = K.P._img(maps["nor_gl"], True)
        elif n.type == 'MAPPING':
            n.inputs["Scale"].default_value = (tiles_per_m,) * 3
        elif n.type == 'MATH' and n.operation == 'MULTIPLY_ADD' and n.use_clamp and \
                abs(n.inputs[2].default_value - 0.45) < 1e-6 and "diff" in maps:
            n.inputs[1].default_value = 0.55 / max(K._scan_mean_max(maps["diff"]), 0.02)


# ════════════════════════════════════════════════════════════════════
#  ANI_PEBBLE_SKITTER
# ════════════════════════════════════════════════════════════════════

def plan_pebble_skitter(sid, p, f, mats, K):
    """Palm-sized radial disc under a pebble shield; ten stilt legs on a
    radial ring; ring-mouth underneath; no head (canon)."""
    s = p["L"] / 0.16
    n = int(p.get("legs", 10))
    rd, tz, bz = 0.035 * s, 0.0125 * s, 0.05 * s
    B = body(K, 0.0011 * s)
    B.ellipsoid((0, 0, bz), (rd, rd * 0.97, tz))
    B.ellipsoid((0, 0, bz - tz * 0.4), (rd * 0.78, rd * 0.76, tz * 0.8))      # pale underflesh
    B.bone("pelvis", (-0.01 * s, 0, bz), (0.01 * s, 0, bz), "root", rd * 1.15)
    legroot = _carrier(B, "leg_ring")

    # the cue: frosted opal-ceramic shield that passes for a pebble
    peb = _pebble_mat(K, sid, (0.37, 0.36, 0.345))
    sh_c = Vector((0, 0, bz + 0.0135 * s))
    shield = _lump_sphere(K, sh_c, (0.049 * s, 0.0445 * s, 0.0165 * s), peb, seed=7, amp=0.085, freq=1.2,
                          seg=40, rings=20, flat_bottom=0.45, name="shield")
    B.part(shield, "pelvis")

    # ring-mouth underneath: fleshy lip torus round a dark wet throat
    mz = bz - tz * 1.18
    lip = K.P.torus("mouth_lip", (0, 0, mz), 0.0058 * s, 0.0019 * s, 'Z', 24, 8)
    K.P.shade_smooth_auto(lip, 60)
    K.P.assign(lip, mats["skin"])
    B.part(lip, "pelvis")
    B.part(_ball(K, (0, 0, mz + 0.0006 * s), (0.0048 * s, 0.0048 * s, 0.0016 * s), mats["slit"], seg=16, rings=6,
                 name="throat"), "pelvis")

    legmat = K.R.opal("Stilt_" + sid, (0.24, 0.235, 0.23), rough=0.55, coat=(0.1, 0.35), edge=0.12,
                      milk=(0.5, 0.48, 0.46), laminae=0.001, sparkle_m=0.0)
    legs = []
    a_off = math.radians(18)
    for i in range(n):
        a = a_off + 2 * math.pi * i / n
        u = Vector((math.cos(a), math.sin(a), 0))
        hip = u * 0.029 * s + Z * (bz - tz * 0.35)
        knee = u * 0.071 * s + Z * 0.078 * s
        ankle = u * 0.088 * s + Z * 0.017 * s
        toe = u * 0.0915 * s
        names = [f"leg_{i:02d}_a", f"leg_{i:02d}_b", f"leg_{i:02d}_c"]
        B.bone(names[0], hip, knee, legroot, 0.0)
        B.bone(names[1], knee, ankle, names[0], 0.0)
        B.bone(names[2], ankle, toe, names[1], 0.0)
        bow = (knee - hip).length * 0.07
        B.part(_path(K, [hip, hip.lerp(knee, 0.5) + Z * bow, knee], [0.0025 * s, 0.0024 * s, 0.002 * s], legmat),
               names[0])
        B.part(_ball(K, knee, (0.0024 * s,) * 3, legmat, seg=8, rings=5), names[1])
        bow = (ankle - knee).length * 0.035
        B.part(_path(K, [knee, knee.lerp(ankle, 0.45) + u * bow, ankle], [0.002 * s, 0.0018 * s, 0.0015 * s], legmat),
               names[1])
        B.part(_ball(K, ankle, (0.00165 * s,) * 3, legmat, seg=8, rings=5), names[2])
        B.part(_rod(K, ankle, toe + Z * 0.0004 * s, 0.0014 * s, 0.0004 * s, legmat, seg=6), names[2])
        legs.append(dict(names=names, hip=hip, knee=knee, toe=toe, u=u, grp=i % 2, side=u.y,
                         front=u.x > 0, x=hip.x, splay=True, r=0.0005 * s))
    info = dict(body_z=bz, rz=tz * 1.6, ry=rd, legs=legs, radial=True, pivot=Vector((-0.01 * s, 0, bz)),
                shield_top=sh_c.z + 0.0165 * s * 1.07, animate=anim_skitter)
    return B, info


def _radial_gait(A, info, fr, u, legs, stride, lift, duty, Qp, tp):
    """Plant / swing targets for radial stilt legs (alternating groups),
    solved with 2-bone IK (femur + rigid tibia-tarsus)."""
    pv = info["pivot"]
    for lg in legs:
        q = (u + 0.5 * lg["grp"]) % 1.0
        if q < duty:
            s_ = q / duty
            dx, dz = stride * (0.5 - s_), 0.0
        else:
            s_ = (q - duty) / (1 - duty)
            dx = stride * (-0.5 + (0.5 - 0.5 * math.cos(math.pi * s_)))
            dz = lift * math.sin(math.pi * s_)
        target = lg["toe"] + Vector((dx, 0, dz))
        _solve_stilt(A, fr, lg, Qp, tp, pv, target)


def _solve_stilt(A, fr, lg, Qp, tp, pv, target):
    a, b, c = lg["names"]
    hip_w = A.world(Qp, tp, pv, lg["hip"])
    l1 = (lg["knee"] - lg["hip"]).length
    l2 = (lg["toe"] - lg["knee"]).length
    pole = Qp @ (lg["u"] * 0.4 + Z)
    knee_w, tgt = ik2(hip_w, l1, l2, target, pole)
    d0 = Qp @ (lg["knee"] - lg["hip"])
    Qf = d0.rotation_difference(knee_w - hip_w) @ Qp
    v0 = Qf @ (lg["toe"] - lg["knee"])
    Ql = v0.rotation_difference(tgt - knee_w) @ Qf
    A.key(a, fr, q=Qp.inverted() @ Qf)
    A.key(b, fr, q=Qf.inverted() @ Ql)
    A.key(c, fr, q=QI)


def anim_skitter(arm, info, p, K):
    A = Anim(K, arm)
    legs = info["legs"]
    s = p["L"] / 0.16
    pv = info["pivot"]
    # idle: planted, breathing bob, slow coin wobble
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = 2 * math.pi * (fr - 1) / 96
        Qp = _qa((math.cos(t), math.sin(t), 0), 0.02)
        tp = Vector((0, 0, math.sin(2 * t) * 0.0007 * s))
        A.key("pelvis", fr, q=Qp, dw=tp)
        for lg in legs:
            _solve_stilt(A, fr, lg, Qp, tp, pv, lg["toe"].copy())
    # walk / run: alternating pentapods + the canon coin-like self-righting wobble
    for name, cyc, stride, lift, duty, wob, bob in (("A_Walk", 18, 0.026, 0.011, 0.56, 0.05, 0.0012),
                                                     ("A_Run", 12, 0.04, 0.015, 0.46, 0.09, 0.002)):
        A.action(name, cyc + 1)
        for fr in range(1, cyc + 2):
            u = (fr - 1) / cyc
            t = 2 * math.pi * u
            Qp = _qa((math.cos(t), math.sin(t), 0), wob) @ _qa(Z, math.sin(t) * wob * 0.6)
            tp = Vector((0, 0, (abs(math.cos(t)) - 0.5) * bob * s))
            A.key("pelvis", fr, q=Qp, dw=tp)
            _radial_gait(A, info, fr, u, legs, stride * s, lift * s, duty, Qp, tp)
    # death: flips over like a dropped coin and lands shield-down, legs curl
    A.action("A_Death", 41)
    # flipped about the pelvis axis, the shield top lands at 2*pz - top
    drop = 2 * pv.z - info["shield_top"] - 0.0004 * s
    for fr in (1, 4, 8, 12, 16, 19, 22, 26, 31, 36, 41):
        e = _ease((fr - 1) / 17.0)
        Qp = _qa(X, math.pi * e) @ _qa(Z, 0.6 * e)
        tp = Vector((0.006 * s * e, 0, -drop * e + 0.03 * s * math.sin(math.pi * e)))
        A.key("pelvis", fr, q=Qp, dw=tp)
        c = _ease((fr - 8) / 22.0)
        tw = 0.08 * math.sin((fr - 26) * 1.3) * (1 - _ease((fr - 26) / 15.0)) if fr >= 26 else 0.0
        # on its back the legs draw up and curl in over the belly (femur
        # ~45 deg up, tibia folding inward, tarsus hooked in)
        for lg in legs:
            tt = Z.cross(lg["u"]).normalized()
            A.key(lg["names"][0], fr, q=_qa(tt, (1.0 + tw) * c))
            A.key(lg["names"][1], fr, q=_qa(tt, 0.15 * c))
            A.key(lg["names"][2], fr, q=_qa(tt, 0.9 * c))


# ════════════════════════════════════════════════════════════════════
#  ANI_BASIN_TREADER
# ════════════════════════════════════════════════════════════════════

def plan_basin_treader(sid, p, f, mats, K):
    """Wide disc on eight telescoping piston legs; cilia ring round a
    central ventral mouth; no head (canon). Legs: three nested
    ceramic sleeves per leg on three collinear bones; the gait aims the
    top sleeve and telescopes the two inner ones."""
    P = K.P
    s = p["L"] / 2.4
    n = 8
    B = body(K, 0.022 * s)
    rd = 1.0 * s
    bz = 0.7 * s
    # thick domed lens: underside ~0.5 m, crown ~1.0 m, rounded mantle rim
    B.ellipsoid((0, 0, bz), (rd * 0.96, rd * 0.96, 0.15 * s))
    B.ellipsoid((0, 0, bz + 0.06 * s), (0.82 * s, 0.82 * s, 0.24 * s))          # dome
    B.ellipsoid((0, 0, bz - 0.1 * s), (0.6 * s, 0.6 * s, 0.11 * s))            # belly
    for k in range(48):                                                         # mantle rim, curled down
        a = 2 * math.pi * k / 48
        B.ellipsoid((math.cos(a) * 0.9 * s, math.sin(a) * 0.9 * s, bz - 0.03 * s), (0.11 * s, 0.075 * s, 0.07 * s),
                    quat=Quaternion(Z, a))
    for k in range(8):
        # retractor muscle ridge over each piston: radial and regular -- the
        # 'machinery' read from distance -- ending in a hip boss on the rim
        a = math.radians(22.5) + 2 * math.pi * k / 8
        u = Vector((math.cos(a), math.sin(a), 0))
        for r_, sz in ((0.3, (0.17, 0.07, 0.06)), (0.52, (0.17, 0.085, 0.065)), (0.72, (0.13, 0.11, 0.07)),
                       (0.86, (0.1, 0.13, 0.09))):
            zt = bz + 0.06 * s + 0.24 * s * math.sqrt(max(0.0, 1 - (r_ / 0.82) ** 2)) if r_ < 0.82 else bz + 0.08 * s
            B.ellipsoid(u * r_ * s + Z * (zt - 0.035 * s), tuple(v * s for v in sz), quat=Quaternion(Z, a))
    B.bone("pelvis", (-0.25 * s, 0, bz), (0.25 * s, 0, bz), "root", 1.08 * s)
    legroot = _carrier(B, "leg_ring")

    cer = K.R.ceramic_plate("Piston_" + sid, (0.33, 0.34, 0.36), grime=(0.12, 0.12, 0.11), rough=0.52)
    seal = K.R.wet_interior("Seal_" + sid, (0.17, 0.155, 0.145))
    sole = _matte(K, "Sole_" + sid, (0.2, 0.19, 0.18), rough=0.85)
    legs = []
    for i in range(n):
        a = math.radians(22.5) + 2 * math.pi * i / n
        u = Vector((math.cos(a), math.sin(a), 0))
        hip = u * 0.7 * s + Z * 0.64 * s
        foot = u * 0.82 * s
        d = (foot - hip).normalized()
        Lg = (foot - hip).length

        def at(z):
            return hip + d * ((0.64 * s - z) / (0.64 * s) * Lg)

        socket = at(0.58 * s)
        B.ellipsoid(socket + Z * 0.03 * s, (0.15 * s, 0.15 * s, 0.11 * s))     # fleshy hip socket (pelvis skin)
        jb, jc = at(0.36 * s), at(0.14 * s)
        names = [f"leg_{i:02d}_a", f"leg_{i:02d}_b", f"leg_{i:02d}_c"]
        B.bone(names[0], hip, jb, legroot, 0.0)
        B.bone(names[1], jb, jc, names[0], 0.0)
        B.bone(names[2], jc, foot, names[1], 0.0)
        # nested sleeves (outer -> inner), each with a chipped collar rim
        for (z0, z1, r0, bn) in ((0.62, 0.32, 0.092, 0), (0.42, 0.12, 0.071, 1), (0.2, 0.045, 0.054, 2)):
            z0s, z1s, r = z0 * s, z1 * s, r0 * s
            ln = (at(z1s) - at(z0s)).length
            prof = [(0.0, 0.0), (0.0, r * 0.9), (ln * 0.06, r), (ln * 0.86, r * 0.96), (ln * 0.88, r * 1.13),
                    (ln * 0.97, r * 1.15), (ln, r * 0.97), (ln, 0.0)]
            B.part(_lathe_along(K, prof, at(z0s), d, cer, seg=22, name="sleeve", smooth=40), names[bn])
        # dark joint tissue showing between sleeves (the wet piston seal)
        B.part(_rod(K, at(0.345 * s), at(0.3 * s), 0.075 * s, 0.073 * s, seal, seg=16), names[1])
        B.part(_rod(K, at(0.13 * s), at(0.095 * s), 0.058 * s, 0.056 * s, seal, seg=16), names[2])
        # broad padded foot (skin), never a hoof
        pad = [(0.0, 0.0), (0.0, 0.1 * s), (0.014 * s, 0.118 * s), (0.04 * s, 0.11 * s), (0.062 * s, 0.062 * s),
               (0.07 * s, 0.0)]
        B.part(_lathe_along(K, pad, Vector((foot.x, foot.y, 0.0)), Z, sole, seg=22, name="pad"), names[2])
        legs.append(dict(names=names, hip=hip, toe=foot.copy(), u=u, grp=i % 2, side=u.y, front=u.x > 0,
                         x=hip.x, splay=True, r=0.05 * s, length=Lg))

    # 16 sensory pits round the mantle rim (no eyes; radial animal)
    for k in range(16):
        a = 2 * math.pi * (k + 0.5) / 16
        u = Vector((math.cos(a), math.sin(a), 0))
        c = u * 0.985 * s + Z * (bz - 0.03 * s)
        B.part(_ball(K, c, (0.012 * s, 0.03 * s, 0.009 * s), mats["slit"], seg=10, rings=5, rot=Quaternion(Z, a)),
               "pelvis")
    # cilia ring: two rings of pale grazing cilia round the ventral mouth
    cil = _matte(K, "Cilia_" + sid, (0.8, 0.78, 0.72), rough=0.55, coat=(0.15, 0.3))
    ncil = int(f.get("cilia", 40))
    rnd = random.Random(sid)
    for ring_r, cnt, ln in ((0.2, max(12, int(ncil * 0.7)), 0.065), (0.31, ncil, 0.085)):
        for k in range(cnt):
            a = 2 * math.pi * (k + 0.5 * rnd.random()) / cnt
            u = Vector((math.cos(a), math.sin(a), 0))
            zs = bz - 0.1 * s - 0.11 * s * math.sqrt(max(0.0, 1 - (ring_r / 0.6) ** 2))
            root = u * ring_r * s + Z * (zs + 0.012 * s)
            ll = ln * s * (0.8 + 0.4 * rnd.random())
            pts = [root, root + u * ll * 0.15 - Z * ll * 0.5, root + u * ll * 0.42 - Z * ll]
            B.part(_path(K, pts, [0.0065 * s, 0.0045 * s, 0.0015 * s], cil, seg=5, name="cilium"), "pelvis")
    # ventral mouth: lip torus + wet throat
    mz = bz - 0.215 * s
    lip = P.torus("mouth_lip", (0, 0, mz), 0.085 * s, 0.026 * s, 'Z', 32, 10)
    P.shade_smooth_auto(lip, 60)
    P.assign(lip, mats["skin"])
    B.part(lip, "pelvis")
    B.part(_ball(K, (0, 0, mz + 0.012 * s), (0.075 * s, 0.075 * s, 0.022 * s), mats["interior"], seg=20, rings=8),
           "pelvis")
    info = dict(body_z=bz + 0.05 * s, rz=0.27 * s, ry=rd, legs=legs, radial=True, pivot=Vector((-0.25 * s, 0, bz)),
                belly_z=bz - 0.25 * s, animate=anim_treader)
    return B, info


def _piston(A, fr, lg, Qp, tp, pv, target, spread=0.0):
    a, b, c = lg["names"]
    hip_w = A.world(Qp, tp, pv, lg["hip"])
    d0 = Qp @ (lg["toe"] - lg["hip"])
    v = target - hip_w
    Qa = d0.rotation_difference(v) @ Qp
    if spread:
        Qa = _qa(Z.cross(lg["u"]), -spread) @ Qa
    A.key(a, fr, q=Qp.inverted() @ Qa)
    e = v.length - lg["length"]
    A.key(b, fr, q=QI, dl=(0, e * 0.55, 0))
    A.key(c, fr, q=QI, dl=(0, e * 0.45, 0))


def anim_treader(arm, info, p, K):
    A = Anim(K, arm)
    legs = info["legs"]
    s = p["L"] / 2.4
    pv = info["pivot"]
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = 2 * math.pi * (fr - 1) / 96
        Qp = _qa((math.cos(t), math.sin(t), 0), 0.008)
        tp = Vector((0, 0, math.sin(2 * t) * 0.006 * s))
        A.key("pelvis", fr, q=Qp, dw=tp)
        for k, lg in enumerate(legs):
            tg = lg["toe"].copy()
            _piston(A, fr, lg, Qp, tp, pv, tg)
    for name, cyc, stride, lift, duty, bob in (("A_Walk", 48, 0.3, 0.1, 0.62, 0.012),
                                               ("A_Run", 28, 0.46, 0.15, 0.5, 0.022)):
        A.action(name, cyc + 1)
        for fr in range(1, cyc + 2):
            u = (fr - 1) / cyc
            t = 2 * math.pi * u
            # machinery rhythm: a clean double-frequency bob, slight rock
            Qp = _qa(X, math.sin(t) * 0.012) @ _qa(Y, math.sin(2 * t) * 0.008)
            tp = Vector((0, 0, (math.cos(2 * t) * 0.5) * bob * s))
            A.key("pelvis", fr, q=Qp, dw=tp)
            for lg in legs:
                q = (u + 0.5 * lg["grp"]) % 1.0
                if q < duty:
                    s_ = q / duty
                    dx, dz = stride * s * (0.5 - s_), 0.0
                else:
                    s_ = (q - duty) / (1 - duty)
                    dx = stride * s * (-0.5 + (0.5 - 0.5 * math.cos(math.pi * s_)))
                    dz = lift * s * math.sin(math.pi * s_)
                _piston(A, fr, lg, Qp, tp, pv, lg["toe"] + Vector((dx, 0, dz)))
    # death: pistons lose pressure and telescope shut, legs splay, the disc
    # settles onto them with a slight tilt
    A.action("A_Death", 41)
    for fr in (1, 5, 10, 15, 20, 25, 30, 35, 41):
        e = _ease((fr - 1) / 24.0)
        e2 = _ease((fr - 6) / 26.0)
        Qp = _qa(Vector((0.4, 1, 0)), 0.07 * e2)
        tp = Vector((0, 0, -0.43 * s * e))
        A.key("pelvis", fr, q=Qp, dw=tp)
        for k, lg in enumerate(legs):
            tt = Z.cross(lg["u"]).normalized()
            jit = 0.12 * math.sin(k * 2.3)
            A.key(lg["names"][0], fr, q=_qa(tt, -(1.25 + jit) * e2))
            A.key(lg["names"][1], fr, q=QI, dl=(0, -0.17 * s * e, 0))
            A.key(lg["names"][2], fr, q=_qa(tt, -0.25 * e2), dl=(0, -0.09 * s * e, 0))


# ════════════════════════════════════════════════════════════════════
#  ANI_LATCHFIN_MITE
# ════════════════════════════════════════════════════════════════════

def plan_latchfin_mite(sid, p, f, mats, K):
    """Fingernail puck (~1.4 cm), legless; an adhesive skirt of eight
    overlapping fin lobes with translucent opal rims; suction-snap
    hopper. Body built through the scaled metaball pass."""
    s = p["L"] / 0.014
    bz = 0.0015 * s
    a_, b_ = 0.0052 * s, 0.0041 * s
    B = body(K, 0.00009 * s)
    B.ellipsoid((0, 0, bz), (a_, b_, 0.0012 * s))
    B.ellipsoid((-0.0002 * s, 0, bz + 0.0005 * s), (a_ * 0.8, b_ * 0.78, 0.0011 * s))     # dorsal scutum dome
    B.ellipsoid((a_ * 0.86, 0, bz - 0.0001 * s), (0.0010 * s, 0.0012 * s, 0.0007 * s))   # capitulum (mouthparts)
    for sd in (1, -1):                                                                  # paired dorsal swellings
        B.ellipsoid((-0.0012 * s, sd * b_ * 0.38, bz + 0.0009 * s), (a_ * 0.45, b_ * 0.3, 0.0006 * s))
    B.bone("pelvis", (-0.002 * s, 0, bz), (0.002 * s, 0, bz), "root", 0.0062 * s)
    finroot = _carrier(B, "fin_ring")
    fin = _fin_mat(K, sid, (0.24, 0.16, 0.095), (0.82, 0.68, 0.46), r0=0.0056 * s, r1=0.0074 * s)
    for sd in (1, -1):     # paired sensory palps at the capitulum
        B.part(_path(K, [Vector((a_ * 0.95, sd * 0.0006 * s, bz - 0.0001 * s)),
                         Vector((a_ * 1.12, sd * 0.0009 * s, bz - 0.0002 * s)),
                         Vector((a_ * 1.22, sd * 0.0012 * s, bz - 0.0005 * s))],
                     [0.00028 * s, 0.00022 * s, 0.00012 * s], mats["skin"], seg=6, name="palp"), "pelvis")
    # D-shaped lobe: hinge tucked under the body, rounded free edge
    Rx, Ry = 0.0029 * s, 0.0028 * s
    out = [(-0.0005 * s, -Ry * 0.9)]
    for k in range(15):
        ph = -math.pi / 2 + math.pi * k / 14
        out.append((Rx * math.cos(ph), Ry * math.sin(ph)))
    out.append((-0.0005 * s, Ry * 0.9))
    fins = []
    nf = 8
    for i in range(nf):
        th = 2 * math.pi * i / nf + math.radians(22.5)
        rim = Vector((math.cos(th) * a_ * 0.84, math.sin(th) * b_ * 0.84, bz - (0.00055 + 0.00007 * (i % 2)) * s))
        nrm = Vector((math.cos(th) / a_, math.sin(th) / b_, 0)).normalized()
        o = _lobe(K, Rx, Ry, -0.0005 * s, 0.00011 * s, fin, cup=0.06)
        heading = math.atan2(nrm.y, nrm.x)
        droop = math.radians(13 + 3 * (i % 2))
        o.data.transform(Matrix.Rotation(droop, 4, 'Y'))
        o.data.transform(Matrix.Rotation(heading, 4, 'Z'))
        o.data.transform(Matrix.Translation(rim))
        tip = rim + (Matrix.Rotation(heading, 3, 'Z') @ Matrix.Rotation(droop, 3, 'Y') @ X) * Rx
        name = f"fin_{i:02d}"
        B.bone(name, rim, tip, finroot, 0.0)
        B.part(o, name)
        fins.append(dict(name=name, n=nrm, t=Z.cross(nrm).normalized(), th=th))
    info = dict(body_z=bz, rz=0.0016 * s, ry=b_, legs=[], fins=fins, pivot=Vector((-0.002 * s, 0, bz)),
                animate=anim_mite)
    return B, info


def anim_mite(arm, info, p, K):
    A = Anim(K, arm)
    s = p["L"] / 0.014
    fins = info["fins"]

    def fins_at(fr, lift, ripple=0.0, ph=0.0):
        for k, fn in enumerate(fins):
            ang = lift + ripple * math.sin(ph + k * 2 * math.pi / len(fins) * 2)
            A.key(fn["name"], fr, q=_qa(fn["t"], -ang))

    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = 2 * math.pi * (fr - 1) / 96
        A.key("pelvis", fr, q=QI, dw=(0, 0, math.sin(2 * t) * 0.00004 * s))
        fins_at(fr, 0.0, 0.08, t)
    # suction-snap hops: crouch (fins sealed flat), snap up, land, re-seal
    for name, cyc, hop, tilt in (("A_Walk", 16, 0.0035, 0.12), ("A_Run", 10, 0.006, 0.2)):
        A.action(name, cyc + 1)
        for fr in range(1, cyc + 2):
            u = (fr - 1) / cyc
            air = _smooth_pulse(u, 0.22, 0.42, 0.48, 0.72)
            crouch = _smooth_pulse(u, 0.0, 0.14, 0.18, 0.26) + _smooth_pulse(u, 0.72, 0.8, 0.86, 1.0)
            z = hop * s * air - 0.0004 * s * crouch
            A.key("pelvis", fr, q=_qa(Y, -tilt * air + 0.05 * crouch), dw=(0, 0, z))
            fins_at(fr, 0.55 * air - 0.12 * crouch)
    A.action("A_Death", 41)
    for fr in (1, 5, 9, 13, 17, 22, 28, 34, 41):
        e = _ease((fr - 1) / 16.0)
        A.key("pelvis", fr, q=_qa(X, math.pi * e) @ _qa(Z, 0.5 * e),
              dw=(0, 0, 0.004 * s * math.sin(math.pi * e) - 0.00005 * s * e))
        c = _ease((fr - 8) / 24.0)
        for k, fn in enumerate(fins):
            A.key(fn["name"], fr, q=_qa(fn["t"], 0.9 * c + 0.15 * math.sin(k * 1.9) * c))


# ════════════════════════════════════════════════════════════════════
#  shared: horizontal segmented worms (Gleam Larver, Trench Diggers)
# ════════════════════════════════════════════════════════════════════

def _tooth(K, base, d, ln, r, root_mat, cap_mat, bend=None, seg=8):
    """Curved conical tooth: a bone-opal root sheathed at its distal half
    by a dense mineral cap (chiton-radula style: the cap is a separate
    hard phase, slightly proud of the root where it starts)."""
    d = Vector(d).normalized()
    bd = Vector(bend).normalized() if bend is not None else Vector((0, 0, 0))

    def at(t):
        return Vector(base) + d * (t * ln) + bd * (t * t * 0.16 * ln)
    root = K.P.tube_path("tooth", [at(t) for t in (-0.08, 0.2, 0.42, 0.58)], r, seg,
                         radii=[r, r * 0.92, r * 0.78, r * 0.68])
    capm = K.P.tube_path("tooth_cap", [at(t) for t in (0.46, 0.62, 0.8, 0.94, 1.0)], r, seg,
                         radii=[r * 0.8, r * 0.7, r * 0.46, r * 0.18, r * 0.03])
    for o, m in ((root, root_mat), (capm, cap_mat)):
        K.P.shade_smooth_auto(o, 70)
        K.P.assign(o, m)
    return root, capm


def _resolved(sid, p, f, K):
    """The spec as it stands now that every plug-in has registered. The
    core resolves the FIRST species of a batch before the plug-ins load
    (so DESIGN edits from register() miss it), and an elite's feats_add
    reaches DESIGN but not p["feats"]. Both are re-read here, locally."""
    p2, _d = K.species(sid)
    p = dict(p, L=p2["L"], W=p2["W"], H=p2["H"])
    f = dict(f)
    e = getattr(K, "ELITES", {}).get(sid)
    for x in (e or {}).get("design", {}).get("feats_add", []):
        k, _, v = x.partition(":")
        f[k] = int(v) if v else True
    return p, f


def _worm_bones(B, joints, zf, rf, pelvis_i):
    """Chain along X through joint x positions (tail -> head). Bone
    pelvis_i (index into the spans) is the pelvis; spans in front become
    spine_01.. / neck / head (+ snout), spans behind tail_01... Returns
    (front names pelvis->head, back names pelvis->tail, span_of(x))."""
    spans = list(zip(joints[:-1], joints[1:]))
    nfront = len(spans) - pelvis_i - 1
    fnames = []
    if nfront >= 1:
        base = ["spine_%02d" % (k + 1) for k in range(max(0, nfront - 2))] + ["neck", "head"]
        fnames = base[-nfront:] if nfront < len(base) else base
        if nfront == 1:
            fnames = ["head"]
    bnames = ["tail_%02d" % (k + 1) for k in range(pelvis_i)]
    x0, x1 = spans[pelvis_i]
    B.bone("pelvis", (x0, 0, zf(x0)), (x1, 0, zf(x1)), "root", rf(x0), rf(x1))
    prev = "pelvis"
    for k, nm in enumerate(fnames):
        a, b = spans[pelvis_i + 1 + k]
        B.bone(nm, (a, 0, zf(a)), (b, 0, zf(b)), prev, rf(a), rf(b))
        prev = nm
    prev = "pelvis"
    for k, nm in enumerate(bnames):
        b, a = spans[pelvis_i - 1 - k]          # pointing -X: head at the front joint
        B.bone(nm, (a, 0, zf(a)), (b, 0, zf(b)), prev, rf(a), rf(b))
        prev = nm
    order = [(spans[pelvis_i], "pelvis")] + [(spans[pelvis_i + 1 + k], n) for k, n in enumerate(fnames)] + \
            [(spans[pelvis_i - 1 - k], n) for k, n in enumerate(bnames)]

    def span_of(x):
        for (a, b), n in order:
            if min(a, b) - 1e-9 <= x <= max(a, b) + 1e-9:
                return n
        return fnames[-1] if x > joints[-1] else (bnames[-1] if bnames else "pelvis")
    return ["pelvis"] + fnames, ["pelvis"] + bnames, span_of


def _worm_wave(A, fr, front, back, yaw=None, pitch=None, roll=None):
    """Key a chain from per-bone relative angles. yaw/pitch/roll(k, sign)
    give the joint angle for the k-th bone from the pelvis outward on the
    front (sign +1) or back (sign -1) chain. Front bones point +X, back
    bones -X, so a body curve of curvature c is +c on the front and -c on
    the back about Z (yaw); pitch about Y keeps the same convention."""
    for chain, sg in ((front, 1.0), (back, -1.0)):
        for k, nm in enumerate(chain):
            if k == 0 and sg < 0:
                continue
            q = QI
            if roll:
                q = _qa(X, roll(k, sg)) @ q
            if pitch:
                q = _qa(Y, pitch(k, sg)) @ q
            if yaw:
                q = _qa(Z, yaw(k, sg)) @ q
            A.key(nm, fr, q=q)


# ════════════════════════════════════════════════════════════════════
#  ANI_GLEAM_LARVER
# ════════════════════════════════════════════════════════════════════

def plan_gleam_larver(sid, p, f, mats, K):
    """Segmented burrowing tube lying on the substrate; a guanine-mirror
    plate (under an opal coat) on each segment's back; three bone-opal
    anchor hooks at the tail; small ring-mouth at the blunt head."""
    p, f = _resolved(sid, p, f, K)
    s = p["L"] / 0.5
    B = body(K, 0.0034 * s)
    xs = [0.168, 0.126, 0.084, 0.042, 0.0, -0.042, -0.084, -0.126, -0.166]
    rs = [0.026, 0.029, 0.031, 0.032, 0.032, 0.031, 0.028, 0.024, 0.019]
    xs = [x * s for x in xs]
    rs = [r * s for r in rs]
    zc = [r * 0.88 for r in rs]
    for x, r, z in zip(xs, rs, zc):
        B.ellipsoid((x, 0, z), (0.029 * s, r, r * 0.88))
    B.ellipsoid((0.205 * s, 0, 0.022 * s), (0.026 * s, 0.022 * s, 0.02 * s))           # blunt head
    B.ellipsoid((-0.198 * s, 0, 0.015 * s), (0.02 * s, 0.015 * s, 0.013 * s))          # tail cone
    B.ellipsoid((-0.222 * s, 0, 0.015 * s), (0.012 * s, 0.009 * s, 0.008 * s))

    def zf(x):
        return 0.012 * s + (0.028 * s - 0.012 * s) * max(0.0, min(1.0, (x + 0.235 * s) / (0.12 * s))) \
            - 0.006 * s * max(0.0, (x - 0.15 * s) / (0.09 * s))
    joints = [x * s for x in (-0.236, -0.17, -0.1, -0.03, 0.04, 0.1, 0.16, 0.2, 0.238)]
    front, back, span_of = _worm_bones(B, joints, zf, lambda x: 0.04 * s, 3)

    mirror = _mirror_mat(K, sid, base=(0.84, 0.86, 0.89))   # fish-silvering class reflectance
    for k, (x, r, z) in enumerate(zip(xs, rs, zc)):
        rr = r * 0.995
        pl = _arc_plate(K, x + 0.021 * s, x - 0.023 * s, lambda xx, rr=rr: rr, -1.0, 1.0, 0.0016 * s, mirror,
                        nu=5, nv=10, zc=z, taper=0.3, name="mirror")
        B.part(pl, span_of(x))
    # three bone-opal anchor hooks round the tail tip (one up, two low)
    bone = _bone_mat(K, sid, (0.86, 0.82, 0.72))
    T = Vector((-0.226 * s, 0, 0.0185 * s))
    for a in (90, 210, 330):
        o = Vector((0, math.cos(math.radians(a)), math.sin(math.radians(a))))
        pts = [T + o * 0.004 * s, T + Vector((-0.012 * s, 0, 0)) + o * 0.008 * s,
               T + Vector((-0.021 * s, 0, 0)) + o * 0.017 * s, T + Vector((-0.02 * s, 0, 0)) + o * 0.027 * s,
               T + Vector((-0.012 * s, 0, 0)) + o * 0.033 * s]
        K.horn(B, back[-1], pts, 0.0046 * s, bone)
    # ring-mouth at the head tip
    mx = 0.229 * s
    lip = K.P.torus("mouth_lip", (mx, 0, 0.021 * s), 0.0075 * s, 0.0028 * s, 'X', 24, 8)
    K.P.shade_smooth_auto(lip, 60)
    K.P.assign(lip, mats["skin"])
    B.part(lip, "head")
    B.part(_ball(K, (mx + 0.0006 * s, 0, 0.021 * s), (0.002 * s, 0.0068 * s, 0.0068 * s), mats["slit"], seg=16, rings=8),
           "head")
    info = dict(body_z=0.028 * s, rz=0.03 * s, ry=0.032 * s, legs=[], front=front, back=back,
                pivot=Vector((joints[3], 0, zf(joints[3]))), animate=anim_larver)
    return B, info


def anim_larver(arm, info, p, K):
    A = Anim(K, arm)
    fr_, bk = info["front"], info["back"]
    n = len(fr_) + len(bk) - 1
    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = 2 * math.pi * (fr - 1) / 96
        _worm_wave(A, fr, fr_, bk, yaw=lambda k, sg: sg * 0.03 * math.sin(t + k * 0.9 * sg),
                   pitch=lambda k, sg: (-0.06 * math.sin(2 * t) if (sg > 0 and k >= len(fr_) - 2) else 0.0))
    # walk: lateral undulation travelling head -> tail
    A.action("A_Walk", 33)
    for fr in range(1, 34):
        t = 2 * math.pi * (fr - 1) / 32
        _worm_wave(A, fr, fr_, bk,
                   yaw=lambda k, sg: sg * 0.17 * math.sin(t + sg * k * 0.95),
                   pitch=lambda k, sg: 0.025 * math.sin(2 * t + sg * k * 0.9))
    # run: anchor-and-lunge -- concertina bunch, then a wet snap straight
    A.action("A_Run", 21)
    for fr in range(1, 22):
        u = (fr - 1) / 20
        if u < 0.5:
            amp = 0.42 * _ease(u / 0.5)
        elif u < 0.62:
            amp = 0.42 * (1 - _ease((u - 0.5) / 0.12)) - 0.08 * math.sin(math.pi * (u - 0.5) / 0.12)
        else:
            amp = -0.08 * (1 - _ease((u - 0.62) / 0.38)) * math.cos(3 * math.pi * (u - 0.62))
        lift = 0.18 * _smooth_pulse(u, 0.45, 0.55, 0.6, 0.85)
        _worm_wave(A, fr, fr_, bk,
                   yaw=lambda k, sg: amp * (1 if (k % 2) else -1) * (0.6 if k == 0 else 1.0),
                   pitch=lambda k, sg: (-lift if (sg > 0 and k >= len(fr_) - 2) else 0.0))
    # death: writhes into a loose C, twists onto its side, goes limp
    A.action("A_Death", 41)
    for fr in (1, 6, 10, 14, 18, 22, 27, 33, 41):
        e = _ease((fr - 1) / 22.0)
        w = 0.25 * math.sin(fr * 0.9) * (1 - _ease((fr - 1) / 26.0))
        _worm_wave(A, fr, fr_, bk,
                   yaw=lambda k, sg: sg * (0.3 * e + w * (1 if k % 2 else -1)),
                   roll=lambda k, sg: (0.55 * e if k == 0 else 0.18 * e) * sg)


# ════════════════════════════════════════════════════════════════════
#  PRD_TRENCH_DIGGERS (+ _SAPPER)
# ════════════════════════════════════════════════════════════════════

def plan_trench_diggers(sid, p, f, mats, K):
    """Legless segmented digger lying on its belly; the head is a drill of
    counter-rotating collars set with bone-opal teeth capped with
    magnetite (chiton-radula chemistry), ending in a toothed ring-mouth.
    Sapper (feats big_collar, head_plates): a third, larger collar,
    longer teeth, goethite-armoured head plates."""
    P = K.P
    p, f = _resolved(sid, p, f, K)
    s, sw, sh = p["L"] / 2.6, p["W"] / 0.9, p["H"] / 1.0
    big = "big_collar" in f
    B = body(K, 0.022 * s, max_tris=13000)     # the carapace bands cover the back
    segx = [0.56, 0.28, 0.0, -0.28, -0.55, -0.81, -1.05]
    segr = [0.37, 0.39, 0.4, 0.39, 0.36, 0.31, 0.24]

    def r_at(x):
        x = x / s
        pts = [(1.3, 0.13), (1.16, 0.22), (0.98, 0.3), (0.78, 0.34)] + list(zip(segx, segr)) + [(-1.25, 0.16),
                                                                                              (-1.32, 0.06)]
        pts = sorted(pts)
        for (x0, r0), (x1, r1) in zip(pts, pts[1:]):
            if x0 <= x <= x1:
                return r0 + (r1 - r0) * (x - x0) / (x1 - x0)
        return pts[0][1] if x < pts[0][0] else pts[-1][1]

    def zb(x):
        return r_at(x) * 0.9 * sh + 0.01 * s

    def ramp(x):
        u = max(0.0, min(1.0, (x / s - 0.25) / 0.6))
        return u * u * (3 - 2 * u)

    # collars: (x, teeth, tooth length, outward lean, ring-radius factor)
    spec = [(0.92, 14, 0.17, 0.4, 1.06), (1.12, 11, 0.13, 0.3, 1.08)]
    if big:
        spec = [(0.72, 16, 0.2, 0.45, 1.06)] + spec
    rmul = max(sw, sh) * (1.08 if big else 1.0)
    tmul = s * (1.35 if big else 1.0)
    lift = 0.0
    for cx, nt_, tl, outw, kr in spec:
        X_ = cx * s
        radf = outw / math.hypot(outw, 1 - 0.6 * outw)
        reach = r_at(X_) * rmul * kr * 1.07 + 1.04 * tl * tmul * 1.15 * radf
        lift = max(lift, (reach + 0.015 * s - zb(X_)) / max(ramp(X_), 0.2))

    def zf(x):              # the drill head is carried raised, clear of the dirt
        return zb(x) + lift * ramp(x)

    for x, r in zip(segx, segr):
        X_ = x * s
        B.ellipsoid((X_, 0, zf(X_)), (0.16 * s, r * sw, r * 0.9 * sh))
    for x, r in ((0.78, 0.34), (0.97, 0.3), (1.15, 0.22), (-1.22, 0.17)):
        X_ = x * s
        B.ellipsoid((X_, 0, zf(X_)), (0.12 * s, r * sw, r * 0.9 * sh))
    B.ellipsoid((-1.3 * s, 0, zf(-1.3 * s)), (0.06 * s, 0.09 * sw, 0.08 * sh))
    joints = [x * s for x in (-1.34, -1.0, -0.7, -0.38, 0.0, 0.38, 0.7, 0.95, 1.15, 1.33)]
    front, back, span_of = _worm_bones(B, joints, zf, lambda x: r_at(x) * 1.12 * max(sw, sh), 3)
    # front spans: spine_01, spine_02, spine_03, neck, head (the head span carries the mouth)

    carap = K.R.opal("Carapace_" + sid, tuple(c * 0.9 for c in (0.1, 0.09, 0.09)), rough=0.62, coat=(0.12, 0.35),
                     edge=0.12, milk=(0.3, 0.28, 0.27), laminae=0.006, sparkle_m=0.004)
    K.R.iron_flecks(carap, cell_m=0.006, density=0.08)
    # overlapping dorsal carapace bands (MAT_DIGGER_CARAPACE): matte basalt-black
    for x, r in zip(segx, segr):
        X_ = x * s
        rr = r * 1.06
        pl = _arc_plate(K, X_ + 0.17 * s, X_ - 0.13 * s, lambda xx, rr=rr: rr * sw, -1.25, 1.25, 0.03 * s, carap,
                        nu=4, nv=14, zc=zf(X_), taper=0.08, name="carapace")
        B.part(pl, span_of(X_))

    tooth = mats["ivory"]       # DESIGN: ceramic dirty bone
    cap = mats["chitin"]        # DESIGN: magnetite
    band = K.R.ceramic_plate("Collar_" + sid, (0.16, 0.15, 0.14), grime=(0.06, 0.05, 0.05), rough=0.5)
    collars = []
    rnd = random.Random(sid)
    for ci, (cx, nt_, tl, outw, kr) in enumerate(spec):
        cx *= s
        cr = r_at(cx) * rmul * kr
        tl *= tmul
        z = zf(cx)
        name = f"collar_{ci + 1:02d}"
        par = span_of(cx)          # the collar rides the body span it encircles
        C = Vector((cx, 0, z))
        tg = Vector((1.0, 0.0, (zf(cx + 0.02 * s) - zf(cx - 0.02 * s)) / (0.04 * s))).normalized()
        up = tg.cross(Y).normalized()
        B.bone(name, C - tg * 0.05 * s, C + tg * 0.05 * s, par, 0.0)
        ring = _lathe_along(K, [(-0.06 * s, cr * 0.9), (-0.045 * s, cr * 1.04), (0.035 * s, cr * 1.07),
                                (0.055 * s, cr * 0.95)], C, tg, band, seg=40, name="collar", smooth=50)
        # lathe of an open profile: the ring band (no caps)
        B.part(ring, name)
        for k in range(nt_):
            a = 2 * math.pi * (k + 0.5 * (ci % 2)) / nt_
            rad = Y * math.cos(a) + up * math.sin(a)
            d = (rad * outw + tg * (1 - outw * 0.6)).normalized()
            base = C + rad * cr * 0.98
            ln = tl * (0.85 + 0.3 * rnd.random())
            for o in _tooth(K, base, d, ln, ln * 0.13, tooth, cap, bend=tg.cross(rad) * (1 if ci % 2 else -1),
                            seg=6):
                B.part(o, name)
        collars.append(name)
    # toothed ring-mouth at the snout tip
    tip = Vector((1.3 * s, 0, zf(1.3 * s)))
    lip = P.torus("mouth_lip", tip, 0.1 * s * max(sw, sh), 0.04 * s, 'X', 32, 10)
    P.shade_smooth_auto(lip, 60)
    P.assign(lip, mats["skin"])
    B.part(lip, front[-1])
    B.part(_ball(K, tip + X * 0.005 * s, (0.03 * s, 0.09 * s, 0.09 * s), mats["interior"], seg=20, rings=8),
           front[-1])
    for k in range(9):
        a = 2 * math.pi * k / 9
        rad = Vector((0, math.cos(a), math.sin(a)))
        B.part(K.shard(tip + rad * 0.085 * s + X * 0.02 * s, (-rad * 0.8 + X * 0.3), 0.06 * s, 0.012 * s, tooth,
                       sides=5), front[-1])
    if "head_plates" in f:
        # reinforced head plates (Sapper): overlapping goethite armour over
        # the neck and head, rust-red, plus lateral cheek plates
        armour = mats["crystal"]
        for (x0, x1, a0, a1) in ((0.62, 0.86, -1.35, 1.35), (0.8, 1.02, -1.25, 1.25), (0.98, 1.12, -1.1, 1.1)):
            X0, X1 = x0 * s, x1 * s
            xm = (X0 + X1) / 2
            rr = r_at(xm) * max(sw, sh) * 1.12
            pl = _arc_plate(K, X1, X0, lambda xx, rr=rr: rr, a0, a1, 0.035 * s, armour, nu=4, nv=14, zc=zf(xm),
                            taper=0.12, name="headplate")
            B.part(pl, span_of(xm))
        for sd in (1, -1):
            xm = 0.86 * s
            rr = r_at(xm) * max(sw, sh) * 1.14
            a0, a1 = (1.3, 2.2) if sd > 0 else (-2.2, -1.3)
            pl = _arc_plate(K, 0.98 * s, 0.72 * s, lambda xx, rr=rr: rr, a0, a1, 0.03 * s, armour, nu=4, nv=6,
                            zc=zf(xm), taper=0.2, name="cheek")
            B.part(pl, span_of(xm))
    info = dict(body_z=zf(0.0), rz=0.4 * s * sh, ry=0.4 * s * sw, legs=[], front=front, back=back,
                collars=collars, pivot=Vector((joints[3], 0, zf(joints[3]))), animate=anim_digger)
    return B, info


def anim_digger(arm, info, p, K):
    A = Anim(K, arm)
    fr_, bk, cols = info["front"], info["back"], info["collars"]

    def spin(fr, u, revs):
        for k, c in enumerate(cols):
            A.spin(c, fr, (1 if k % 2 == 0 else -1) * 2 * math.pi * revs * u)

    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        u = (fr - 1) / 96
        t = 2 * math.pi * u
        _worm_wave(A, fr, fr_, bk, yaw=lambda k, sg: sg * 0.02 * math.sin(t + k * 0.8),
                   pitch=lambda k, sg: 0.015 * math.sin(2 * t + sg * k))
        spin(fr, u, 1)
    for name, cyc, yamp, pamp, revs, dive in (("A_Walk", 40, 0.07, 0.05, 1, 0.0), ("A_Run", 24, 0.11, 0.08, 2, 0.1)):
        A.action(name, cyc + 1)
        for fr in range(1, cyc + 2):
            u = (fr - 1) / cyc
            t = 2 * math.pi * u
            # peristaltic hump travelling tail-ward + a drilling head circle
            _worm_wave(A, fr, fr_, bk,
                       yaw=lambda k, sg: sg * yamp * math.sin(t + sg * k * 0.8) * (1.4 if (sg > 0 and k >= len(fr_) - 2) else 1),
                       pitch=lambda k, sg: pamp * math.sin(2 * t + sg * k * 1.1) + (dive if (sg > 0 and k == len(fr_) - 2) else 0.0))
            spin(fr, u, revs)
    A.action("A_Death", 41)
    for fr in (1, 6, 11, 16, 21, 26, 31, 36, 41):
        e = _ease((fr - 1) / 26.0)
        w = 0.12 * math.sin(fr * 0.8) * (1 - _ease((fr - 1) / 30.0))
        _worm_wave(A, fr, fr_, bk,
                   yaw=lambda k, sg: sg * (0.16 * e + w),
                   pitch=lambda k, sg: (0.12 * e if (sg > 0 and k >= len(fr_) - 3) else 0.0),
                   roll=lambda k, sg: (0.9 * e if k == 0 else 0.1 * e) * sg)
        for k, c in enumerate(cols):            # collars grind to a stop
            A.spin(c, fr, (1 if k % 2 == 0 else -1) * 0.9 * _ease((fr - 1) / 14.0))


# ════════════════════════════════════════════════════════════════════
#  ANM_BurrowEel
# ════════════════════════════════════════════════════════════════════

def plan_burrow_eel(sid, p, f, mats, K):
    """Mud-flat ambush eel standing from its burrow: a tapered column
    (underground root below z=0) curving forward to a blunt head with a
    wet red ring maw and inward bone-opal teeth; opal ring bands mark the
    segments (the cue)."""
    P = K.P
    p, f = _resolved(sid, p, f, K)
    s = p["H"] / 1.0
    B = body(K, 0.006 * s)
    pts = [Vector(v) * s for v in ((0, 0, -0.4), (0, 0, -0.12), (0, 0, 0.02), (0.005, 0, 0.19), (0.035, 0, 0.34),
                                   (0.1, 0, 0.45), (0.18, 0, 0.485), (0.255, 0, 0.465))]
    rad = [r * s for r in (0.05, 0.05, 0.048, 0.044, 0.04, 0.036, 0.04, 0.03)]
    for k in range(len(pts) - 2):
        B.tube(pts[k], pts[k + 1], rad[k] * 0.93, rad[k + 1] * 0.93)
    hd = (pts[7] - pts[6]).normalized()
    B.ellipsoid(pts[6].lerp(pts[7], 0.35), (0.058 * s, 0.043 * s, 0.04 * s), quat=X.rotation_difference(hd))
    names = ["pelvis", "spine_01", "spine_02", "neck", "head"]
    segs = [(0, 2), (2, 3), (3, 4), (4, 5), (5, 7)]
    parent = "root"
    for nm, (a, b) in zip(names, segs):
        B.bone(nm, pts[a], pts[b], parent, max(rad[a], rad[b]) * 1.25)
        parent = nm
    # arc-length walk up the column: annuli (bulges) with flush opal bands
    # at every boundary above the mud -- the bands are the cue
    cum = [0.0]
    for a_, b_ in zip(pts, pts[1:]):
        cum.append(cum[-1] + (b_ - a_).length)

    def walk(L_):
        for k in range(len(pts) - 1):
            if cum[k] <= L_ <= cum[k + 1] or k == len(pts) - 2:
                t = (L_ - cum[k]) / max(cum[k + 1] - cum[k], 1e-9)
                bn = next(nm for nm, (a, b) in zip(names, segs) if a <= k < b)
                return pts[k].lerp(pts[k + 1], t), (pts[k + 1] - pts[k]).normalized(), \
                    rad[k] + (rad[k + 1] - rad[k]) * t, bn
    ring_m = mats["chitin"]       # DESIGN: opal (0.7, 0.72, 0.62)
    step = 0.05 * s
    L_ = cum[2] - 0.03 * s
    while L_ < cum[6] - 0.01 * s:
        c, d, r, bn = walk(L_ + step * 0.5)
        if L_ + step * 0.5 < cum[6]:
            B.ellipsoid(c, (r * 1.02, r * 1.02, step * 0.62), quat=Z.rotation_difference(d))
        c, d, r, bn = walk(L_)
        if c.z > 0.0:
            w = 0.0052 * s
            band = _lathe_along(K, [(-w, r * 0.98), (-w * 0.5, r * 1.11), (w * 0.5, r * 1.11), (w, r * 0.98)], c, d,
                                ring_m, seg=36, name="ring", smooth=60)
            B.part(band, bn)
        L_ += step
    # burrow rim: a low ring of wet mud pushed up round the column
    mud = _mud_mat(K, sid, (0.26, 0.2, 0.14))
    rnd = random.Random(sid)
    for k in range(13):
        a = 2 * math.pi * k / 13 + rnd.uniform(-0.2, 0.2)
        rr = (0.062 + 0.02 * rnd.random()) * s
        c = Vector((math.cos(a) * rr, math.sin(a) * rr, -0.006 * s))
        sz = 0.8 + 0.5 * rnd.random()
        B.part(_lump_sphere(K, c, (0.03 * s * sz, 0.024 * s * sz, 0.016 * s * sz), mud, seed=k + 3, amp=0.25,
                            seg=14, rings=7, flat_bottom=0.6), "pelvis")
    # wet red ring maw with inward bone-opal teeth
    m0 = pts[7] - hd * 0.002 * s
    lip = P.torus("maw_lip", (0, 0, 0), 0.026 * s, 0.011 * s, 'Z', 32, 10)
    lip.data.transform(Z.rotation_difference(hd).to_matrix().to_4x4())
    lip.data.transform(Matrix.Translation(m0))
    P.shade_smooth_auto(lip, 60)
    P.assign(lip, mats["skin"])
    B.part(lip, "head")
    thr = _ball(K, (0, 0, 0), (0.024 * s, 0.024 * s, 0.01 * s), mats["interior"], seg=20, rings=8)
    thr.data.transform(Z.rotation_difference(hd).to_matrix().to_4x4())
    thr.data.transform(Matrix.Translation(m0 - hd * 0.004 * s))
    B.part(thr, "head")
    side = hd.cross(Z).normalized()
    up = side.cross(hd).normalized()
    for k in range(10):
        a = 2 * math.pi * k / 10
        rv = side * math.cos(a) + up * math.sin(a)
        B.part(K.shard(m0 + rv * 0.022 * s, (-rv * 0.75 - hd * 0.45), 0.017 * s, 0.0035 * s, mats["ivory"], sides=5),
               "head")
    info = dict(body_z=0.25 * s, rz=0.3 * s, ry=0.05 * s, legs=[], chain=names, pts=pts, animate=anim_eel)
    return B, info


def anim_eel(arm, info, p, K):
    A = Anim(K, arm)
    ch = info["chain"][1:]           # spine_01, spine_02, neck, head (pelvis stays in the burrow)

    def pose(fr, pitches, yaws):
        for nm, pa, ya in zip(ch, pitches, yaws):
            A.key(nm, fr, q=_qa(Z, ya) @ _qa(Y, pa))

    A.action("A_Idle", 97)
    for fr in range(1, 98, 2):
        t = 2 * math.pi * (fr - 1) / 96
        pose(fr, [0.03 * math.sin(t + k) for k in range(4)], [0.08 * math.sin(t - k * 0.8) for k in range(4)])
    A.action("A_Walk", 41)           # alert weave (it stays in its burrow)
    for fr in range(1, 42):
        t = 2 * math.pi * (fr - 1) / 40
        pose(fr, [0.05 * math.sin(2 * t + k) for k in range(4)], [0.2 * math.sin(t - k * 0.9) for k in range(4)])
    A.action("A_Run", 21)            # strike at ankle height: coil back, lunge down-forward, recoil
    for fr in range(1, 22):
        u = (fr - 1) / 20
        coil = _smooth_pulse(u, 0.0, 0.3, 0.36, 0.46)
        lunge = _smooth_pulse(u, 0.36, 0.5, 0.58, 0.95)
        pose(fr, [-0.25 * coil + 0.35 * lunge, -0.3 * coil + 0.4 * lunge, -0.25 * coil + 0.35 * lunge,
                  0.2 * coil + 0.15 * lunge], [0.0] * 4)
    A.action("A_Death", 41)          # flops over the burrow lip, head on the mud, maw slack
    for fr in (1, 5, 9, 13, 17, 21, 26, 32, 41):
        e = _ease((fr - 1) / 18.0)
        b = 0.08 * math.sin(fr * 0.9) * (1 - _ease((fr - 1) / 30.0))
        pose(fr, [0.62 * e + b, 0.62 * e, 0.55 * e - b, 0.3 * e], [0.25 * e, 0.1 * e, 0.0, -0.1 * e])


# ════════════════════════════════════════════════════════════════════
#  shared: blades + frames
# ════════════════════════════════════════════════════════════════════

def _frame(o, base, zdir, ydir):
    """Place a mesh built in local axes (length +Z, normal +Y, width X)
    at base with +Z -> zdir and +Y -> (ydir made perpendicular)."""
    Zw = Vector(zdir).normalized()
    Xw = Vector(ydir).cross(Zw).normalized()
    Yw = Zw.cross(Xw).normalized()
    M = Matrix((Xw, Yw, Zw)).transposed().to_4x4()
    o.data.transform(Matrix.Translation(Vector(base)) @ M)
    return o


def _blade(K, length, width, thick, mat, nu=9, nv=4, curl=0.0, keel=0.25, name="blade"):
    """Lanceolate plate tapering to a needle point: length along +Z,
    width along X, a low keel and `curl` (fraction of length) bending
    the tip along +Y. Solidified to `thick`."""
    bm = bmesh.new()
    rows = []
    for i in range(nu + 1):
        u = i / nu
        if u < 0.3:
            w = 0.45 + 0.55 * math.sin(0.5 * math.pi * u / 0.3)
        else:
            w = max(0.0, math.cos(0.5 * math.pi * (u - 0.3) / 0.7)) ** 0.9
        w *= width * 0.5
        row = []
        for j in range(nv + 1):
            v = 2 * j / nv - 1
            y = keel * thick * (1 - abs(v)) * 2 + curl * length * u * u
            row.append(bm.verts.new((v * max(w, width * 0.004), y, u * length)))
        rows.append(row)
    for i in range(nu):
        for j in range(nv):
            bm.faces.new((rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = K.P.mesh_object(name, bm)
    so = o.modifiers.new("so", 'SOLIDIFY')
    so.thickness = thick
    so.offset = 0.0
    K.P.apply_all(o)
    K.P.shade_smooth_auto(o, 55)
    K.P.assign(o, mat)
    return o


def _interp(pts, x):
    pts = sorted(pts)
    if x <= pts[0][0]:
        return pts[0][1]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        if x <= x1:
            return y0 + (y1 - y0) * (x - x0) / max(x1 - x0, 1e-9)
    return pts[-1][1]


# ════════════════════════════════════════════════════════════════════
#  PRD_NEEDLE_MAW
# ════════════════════════════════════════════════════════════════════

def plan_needle_maw(sid, p, f, mats, K):
    """Buried ambush cone. Above the dirt only a low, lumpy, dust-pale
    cone shows -- skirted with real stones -- with a ring of opal needle
    plates folded flat round a slit mouth at the apex, so at rest it
    reads as a rock. The body column runs ~0.6 m into the ground."""
    p, f = _resolved(sid, p, f, K)
    s = p["L"] / 1.9
    B = body(K, 0.02 * s)
    rnd = random.Random(sid)
    for z, R_, hz in ((-0.55, 0.36, 0.14), (-0.32, 0.48, 0.16), (-0.1, 0.62, 0.15), (0.05, 0.76, 0.1),
                      (0.15, 0.64, 0.12), (0.26, 0.49, 0.11), (0.36, 0.33, 0.09), (0.44, 0.2, 0.07)):
        B.ellipsoid((0, 0, z * s), (R_ * s, R_ * s * 0.94, hz * s))
    prof = [(0.0, 0.8), (0.1, 0.71), (0.2, 0.57), (0.3, 0.42), (0.4, 0.27), (0.47, 0.17), (0.52, 0.05)]
    for k in range(18):                 # weathered, asymmetric knobs
        a = 2 * math.pi * k / 18 + rnd.uniform(-0.2, 0.2)
        z = rnd.uniform(0.03, 0.34)
        r = _interp(prof, z) * 0.9
        sz = rnd.uniform(0.08, 0.18)
        B.ellipsoid((math.cos(a) * r * s, math.sin(a) * r * s, z * s), (sz * s, sz * 0.8 * s, sz * 0.5 * s))
    B.bone("pelvis", (0, 0, -0.6 * s), (0, 0, 0.02 * s), "root", 0.7 * s)
    B.bone("spine_01", (0, 0, 0.02 * s), (0, 0, 0.2 * s), "pelvis", 0.82 * s, 0.6 * s)
    B.bone("spine_02", (0, 0, 0.2 * s), (0, 0, 0.38 * s), "spine_01", 0.6 * s, 0.38 * s)
    B.bone("head", (0, 0, 0.38 * s), (0, 0, 0.55 * s), "spine_02", 0.38 * s, 0.2 * s)
    # stones and dirt bedded round the skirt (the camouflage)
    rock = _rock_mat(K, sid, (0.5, 0.46, 0.4), scale=2.5)
    mud = _mud_mat(K, sid, (0.36, 0.3, 0.22))
    for k in range(9):
        a = 2 * math.pi * k / 9 + rnd.uniform(-0.2, 0.2)
        r = rnd.uniform(0.72, 0.9) * s
        sz = rnd.uniform(0.07, 0.14) * s
        B.part(_lump_sphere(K, (math.cos(a) * r, math.sin(a) * r, sz * 0.15), (sz, sz * 0.85, sz * 0.62), rock,
                            seed=k + 11, amp=0.16, seg=12, rings=8, flat_bottom=0.5, name="stone"), "pelvis")
    for k in range(12):
        a = 2 * math.pi * k / 12 + 0.13
        r = rnd.uniform(0.74, 0.86) * s
        sz = rnd.uniform(0.1, 0.16) * s
        B.part(_lump_sphere(K, (math.cos(a) * r, math.sin(a) * r, -0.01 * s), (sz * 1.3, sz, sz * 0.32), mud,
                            seed=k + 31, amp=0.25, seg=14, rings=7, flat_bottom=0.7, name="dirt"), "pelvis")
    # grit and pebbles cemented into the flanks (decorator camouflage)
    for k in range(26):
        a = rnd.uniform(-math.pi, math.pi)
        z = rnd.uniform(0.04, 0.36)
        r = _interp(prof, z) * 1.04
        sz = rnd.uniform(0.02, 0.065) * s
        B.part(_lump_sphere(K, (math.cos(a) * r * s, math.sin(a) * r * s, z * s), (sz, sz * 0.8, sz * 0.55), rock,
                            seed=k + 70, amp=0.2, seg=10, rings=6, name="grit"), "spine_01" if z < 0.2 else "spine_02")
    for k in range(8):                  # dried dirt caked on the flanks
        a = 2 * math.pi * k / 8 + rnd.uniform(-0.3, 0.3)
        z = rnd.uniform(0.05, 0.22)
        r = _interp(prof, z) * 1.0
        sl = math.atan2(0.14, 0.1)
        nn = Vector((math.cos(a) * math.sin(sl), math.sin(a) * math.sin(sl), math.cos(sl)))
        sz = rnd.uniform(0.12, 0.2) * s
        o = _lump_sphere(K, (0, 0, 0), (sz, sz * 0.7, sz * 0.12), mud, seed=k + 90, amp=0.45, freq=2.2, seg=14,
                         rings=7, flat_bottom=0.9, name="dirtcake")
        o.data.transform(Z.rotation_difference(nn).to_matrix().to_4x4())
        o.data.transform(Matrix.Translation((math.cos(a) * r * s, math.sin(a) * r * s, z * s)))
        B.part(o, "spine_01")
    # slit mouth: two lips on hinge bones (siblings of the head, so the
    # head end of the skin never blends onto them) over a wet red slit
    zl = 0.468 * s
    for side, nm in ((1, "lip_l"), (-1, "lip_r")):
        B.bone(nm, (-0.12 * s, side * 0.03 * s, zl), (0.12 * s, side * 0.03 * s, zl), "spine_02", 0.0)
        B.part(_ball(K, (0, side * 0.048 * s, zl + 0.022 * s), (0.16 * s, 0.052 * s, 0.04 * s), mats["skin"], seg=20,
                     rings=10, name="lip"), nm)
    B.part(_ball(K, (0, 0, zl + 0.012 * s), (0.15 * s, 0.032 * s, 0.03 * s), mats["interior"], seg=18, rings=8,
                 name="slit"), "spine_02")
    # needle plates: n large + n small, folded down the cone at rest
    n = int(f.get("needle_ring", 9)) if f.get("needle_ring", 9) is not True else 9
    # dust-dulled bone-opal (opaque, S1 satin): stone-like at rest, the
    # opal laminae and milky edges show when they flare
    plate = _bone_mat(K, sid, (0.62, 0.58, 0.5), coat=(0.25, 0.3), rough=0.62)
    needles = []
    for k in range(2 * n):
        big = k % 2 == 0
        a = 2 * math.pi * k / (2 * n) + rnd.uniform(-0.08, 0.08)
        beta = math.radians(33 + rnd.uniform(-4, 4))
        rh_ = (0.19 if big else 0.215) * s
        rad = Vector((math.cos(a), math.sin(a), 0))
        H_ = rad * rh_ + Z * (0.47 * s if big else 0.455 * s)
        d = rad * math.cos(beta) - Z * math.sin(beta)
        nrm = rad * math.sin(beta) + Z * math.cos(beta)
        ln = (0.46 if big else 0.3) * s * rnd.uniform(0.85, 1.1)
        bl = _blade(K, ln, (0.062 if big else 0.046) * s, 0.012 * s, plate, curl=-0.04, name="needle")
        _frame(bl, H_ + nrm * 0.012 * s, d, nrm)
        nm = f"needle_{k:02d}"
        B.bone(nm, H_, H_ + d * ln * 0.5, "spine_02", 0.0)
        B.part(bl, nm)
        needles.append(dict(name=nm, t=Z.cross(rad).normalized(), big=big))
    info = dict(body_z=0.25 * s, rz=0.28 * s, ry=0.6 * s, legs=[], needles=needles, s=s, animate=anim_needle_maw)
    return B, info


def anim_needle_maw(arm, info, p, K):
    A = Anim(K, arm)
    s = info["s"]
    nd = info["needles"]

    def pose(fr, rise=0.0, lean=0.0, lip=0.0, flare=0.0, jit=None):
        A.key("pelvis", fr, q=QI, dw=(0, 0, 0))
        A.key("spine_01", fr, q=_qa(Y, lean * 0.5), dw=(0, 0, rise * 0.6))
        A.key("spine_02", fr, q=_qa(Y, lean * 0.6), dw=(0, 0, rise * 0.4))
        A.key("head", fr, q=QI)
        A.key("lip_l", fr, q=_qa(X, -lip))
        A.key("lip_r", fr, q=_qa(X, lip))
        for k, n_ in enumerate(nd):
            a = flare * (1.0 if n_["big"] else 0.8) * (1.0 + (jit[k] if jit else 0.0))
            A.key(n_["name"], fr, q=_qa(n_["t"], -a))

    A.action("A_Idle", 97)                 # a rock: only the lips breathe
    for fr in range(1, 98, 8):
        t = 2 * math.pi * (fr - 1) / 96
        pose(fr, lip=0.03 + 0.03 * math.sin(t))
    A.action("A_Walk", 41)                 # probe: the cone heaves up, plates lift, sinks back
    for fr in range(1, 42, 2):
        t = 2 * math.pi * (fr - 1) / 40
        e = 0.5 - 0.5 * math.cos(t)
        pose(fr, rise=0.07 * s * e, lip=0.04 + 0.12 * e, flare=0.35 * e, lean=0.03 * math.sin(t))
    A.action("A_Run", 25)                  # strike: erupt, needles flare out, slit gapes, retract
    for fr in range(1, 26):
        u = (fr - 1) / 24
        up = _smooth_pulse(u, 0.0, 0.18, 0.5, 0.85)
        fl = _smooth_pulse(u, 0.08, 0.22, 0.45, 0.78)
        pose(fr, rise=0.13 * s * up, lip=0.05 + 0.4 * fl, flare=1.55 * fl)
    A.action("A_Death", 41)                # half-emerged, slumps to one side, plates splayed
    rnd = random.Random(7)
    jit = [rnd.uniform(-0.45, 0.35) for _ in nd]
    for fr in (1, 4, 8, 12, 16, 20, 25, 30, 35, 41):
        u = (fr - 1) / 40
        up = _smooth_pulse(u, 0.0, 0.15, 0.2, 0.55)
        sl = _ease(min(1.0, max(0.0, (u - 0.12) / 0.45)))
        fl = 1.2 * _smooth_pulse(u, 0.0, 0.12, 0.2, 0.5) + 0.55 * sl
        pose(fr, rise=0.1 * s * up + 0.035 * s * sl, lean=0.42 * sl, lip=0.06 + 0.3 * sl, flare=fl * 0.9, jit=jit)


# ════════════════════════════════════════════════════════════════════
#  PRD_SHELLMAW_AMBUSHER
# ════════════════════════════════════════════════════════════════════

def plan_shellmaw(sid, p, f, mats, K):
    """Broad, LOW black shell hump bedded in mud, crusted with dried mud
    and opal sinter. The front sector of the shell is a hinged trapdoor
    (its own bone) over a wide fleshy maw set with bone pegs."""
    P = K.P
    p, f = _resolved(sid, p, f, K)
    s = p["L"] / 3.6
    Rx, Ry = 0.475 * p["L"], 0.465 * p["W"]
    zr, apex = 0.06 * s, 0.9 * s * (p["H"] / 1.1)
    off = Vector((2.3, -1.7, 0.6))
    rnd = random.Random(sid)

    def shell_pt(rho, phi):
        z = zr + (apex - zr) * max(0.0, 1 - rho * rho) ** 0.55
        z += 0.045 * s * noise.noise(Vector((rho * math.cos(phi) * 2.2, rho * math.sin(phi) * 2.2, 0.0)) + off) * \
            min(1.0, (1 - rho) * 6)
        return Vector((rho * Rx * math.cos(phi), rho * Ry * math.sin(phi), z))

    def shell_n(rho, phi):
        e = 0.01
        a = shell_pt(rho + e, phi) - shell_pt(max(rho - e, 0.0), phi)
        b = shell_pt(rho, phi + e) - shell_pt(rho, phi - e)
        nn = b.cross(a) if rho > 0.02 else Z.copy()
        nn = nn.normalized()
        return nn if nn.z > 0 else -nn

    PH0, RH0 = 0.6, 0.42           # trapdoor sector: |phi| < PH0, rho > RH0
    phis = sorted(set([-math.pi + 2 * math.pi * j / 56 for j in range(56)] + [-PH0, PH0]))
    phis = [ph for ph in phis if not (abs(abs(ph) - PH0) < 0.03 and abs(ph) != PH0)]
    rhos = sorted(set([i / 14 for i in range(15)] + [RH0]))
    rhos = [r for r in rhos if not (abs(r - RH0) < 0.02 and r != RH0)]

    def grid(rho_list, phi_list, keep, closed, name):
        bm = bmesh.new()
        V = [[bm.verts.new(shell_pt(r, ph)) for ph in phi_list] for r in rho_list]
        nph = len(phi_list)
        for i in range(len(rho_list) - 1):
            for j in range(nph if closed else nph - 1):
                j2 = (j + 1) % nph
                rc = 0.5 * (rho_list[i] + rho_list[i + 1])
                pc = 0.5 * (phi_list[j] + (phi_list[j2] if j2 else phi_list[j2] + 2 * math.pi))
                if not keep(rc, pc):
                    continue
                vs = [V[i][j], V[i][j2], V[i + 1][j2], V[i + 1][j]]
                if len(set(vs)) == 4:
                    try:
                        bm.faces.new(vs)
                    except ValueError:
                        pass
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
        loose = [v for v in bm.verts if not v.link_faces]
        bmesh.ops.delete(bm, geom=loose, context='VERTS')
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        o = P.mesh_object(name, bm)
        for pl in o.data.polygons:
            if pl.normal.z < 0:
                o.data.flip_normals()
                break
        so = o.modifiers.new("so", 'SOLIDIFY')
        so.thickness = 0.055 * s
        so.offset = -1.0
        P.apply_all(o)
        P.shade_smooth_auto(o, 40)
        P.assign(o, shell_m)
        return o

    def wrap(ph):
        return (ph + math.pi) % (2 * math.pi) - math.pi

    # black silicified shell, weathered matte: scanned rock relief dyed to
    # the DESIGN shell black, a thin worn silica sheen
    shell_m = _rock_mat(K, "Shell" + sid, (0.075, 0.07, 0.064), scale=1.1)
    K.R.glaze(shell_m, (0.2, 0.32))
    # canon: "mud and mineral encrustation are key to the visual read" --
    # the lower flanks are caked in dried basin mud, splashed higher up
    _mud_stain(K, shell_m, (0.27, 0.21, 0.15), zr, zr + (apex - zr) * 0.8, 1.4 / s)

    shell = grid(rhos, phis, lambda rc, pc: not (abs(wrap(pc)) < PH0 and rc > RH0), True, "shell")
    lid_r = [RH0 + 0.012 + (1.0 - RH0 - 0.012) * i / 9 for i in range(10)]
    lid_p = [-PH0 + 0.02 + (2 * PH0 - 0.04) * j / 12 for j in range(13)]
    lid = grid(lid_r, lid_p, lambda rc, pc: True, False, "lid")
    bz = 0.3 * s
    B = body(K, 0.06 * s, max_tris=5000)       # hidden under the shell
    B.ellipsoid((0, 0, 0.26 * s), (Rx * 0.86, Ry * 0.86, 0.24 * s))
    B.ellipsoid((Rx * 0.42, 0, 0.22 * s), (Rx * 0.3, Ry * 0.46, 0.17 * s))
    B.bone("pelvis", (-Rx * 0.55, 0, bz), (Rx * 0.2, 0, bz), "root", 1.35 * s)
    B.bone("head", (Rx * 0.2, 0, bz), (Rx * 0.85, 0, bz), "pelvis", 0.95 * s, 0.6 * s)
    hp = shell_pt(RH0, 0.0)
    tp = shell_pt(1.0, 0.0)
    B.bone("jaw", hp, tp, "pelvis", 0.0)
    B.part(shell, "pelvis")
    B.part(lid, "jaw")
    # the maw under the trapdoor: wide fleshy rim, red throat, bone pegs
    flesh = K.R.wet_interior("MawFlesh_" + sid, (0.5, 0.38, 0.3))
    mc = Vector((Rx * 0.56, 0, 0.3 * s))
    mn = Vector((0.55, 0, 0.84)).normalized()
    rim = P.torus("maw_rim", (0, 0, 0), 1.0, 0.11, 'Z', 40, 10)
    rim.data.transform(Matrix.Diagonal((0.3 * s, Ry * 0.36, 0.5 * s, 1.0)))
    rim.data.transform(Z.rotation_difference(mn).to_matrix().to_4x4())
    rim.data.transform(Matrix.Translation(mc))
    P.shade_smooth_auto(rim, 60)
    P.assign(rim, flesh)
    B.part(rim, "head")
    thr = _ball(K, (0, 0, 0), (0.29 * s, Ry * 0.34, 0.06 * s), mats["interior"], seg=24, rings=10, name="throat")
    thr.data.transform(Z.rotation_difference(mn).to_matrix().to_4x4())
    thr.data.transform(Matrix.Translation(mc - mn * 0.03 * s))
    B.part(thr, "head")
    side = mn.cross(Y).normalized()
    for k in range(16):
        a = 2 * math.pi * k / 16
        rv = (side * math.cos(a) * 0.3 * s + Y * math.sin(a) * Ry * 0.36)
        base = mc + rv * 0.98 + mn * 0.02 * s
        d = (-rv.normalized() * 0.55 + mn * 0.8).normalized()
        B.part(K.shard(base, d, 0.07 * s * rnd.uniform(0.8, 1.2), 0.018 * s, mats["ivory"], sides=6, flat=0.8),
               "head")
    # encrustation: dried mud cakes splashed up the flanks and botryoidal
    # opal-sinter crusts on the crown. Each piece is an ellipsoid sunk
    # part-way into the shell, so its edges bed in (no lifted sticker rims)
    # and only the lumpy top shows; nothing straddles the trapdoor seam.
    mud = _mud_mat(K, sid, (0.3, 0.24, 0.17))
    sinter = _sinter_mat(K, sid, (0.6, 0.57, 0.5))
    nenc = int(f.get("encrust", 14)) if f.get("encrust", 14) is not True else 14
    rmean = 0.5 * (Rx + Ry)

    def seam_clear(rho, phi, ext):
        ext += 0.05 * s
        r_m = max(rho, 0.05) * rmean
        along_seam = rho * Rx > RH0 * Rx - ext and abs(abs(phi) - PH0) * r_m < ext
        across_hinge = abs(phi) * r_m < PH0 * r_m + ext and abs(rho - RH0) * Rx < ext
        return not (along_seam or across_hinge)

    def place(o, c, nn, yaw):
        o.data.transform(Matrix.Rotation(yaw, 4, 'Z'))
        o.data.transform(Z.rotation_difference(nn).to_matrix().to_4x4())
        o.data.transform(Matrix.Translation(c))
        return o

    total, k, tries = nenc + 7, 0, 0
    while k < total and tries < 400:
        tries += 1
        mud_site = k % 3 != 2                     # two mud cakes per sinter crust
        rho = rnd.uniform(0.45, 0.95) if mud_site else rnd.uniform(0.08, 0.68)
        phi = rnd.uniform(-math.pi, math.pi)
        sz = rnd.uniform(0.15, 0.32) * s if mud_site else rnd.uniform(0.11, 0.2) * s
        if not seam_clear(rho, phi, sz):
            continue
        c = shell_pt(rho, phi)
        nn = shell_n(rho, phi)
        bone_ = "jaw" if (abs(phi) < PH0 and rho > RH0) else "pelvis"
        yaw = rnd.uniform(0, 2 * math.pi)
        if mud_site:
            o = _lump_sphere(K, (0, 0, 0), (sz, sz * rnd.uniform(0.55, 0.85), sz * 0.2), mud, seed=k + 5, amp=0.5,
                             freq=2.6, seg=16, rings=8, name="mudcrust")
            B.part(place(o, c - nn * sz * 0.07, nn, yaw), bone_)
        else:
            o = _lump_sphere(K, (0, 0, 0), (sz, sz * 0.8, sz * 0.22), sinter, seed=k + 31, amp=0.35, freq=3.2,
                             seg=14, rings=7, name="sinter")
            B.part(place(o, c - nn * sz * 0.06, nn, yaw), bone_)
            t1 = nn.orthogonal().normalized()
            t2 = nn.cross(t1)
            for j in range(rnd.randint(5, 8)):     # botryoidal knobs on the crust
                r = rnd.uniform(0.018, 0.045) * s
                a = rnd.uniform(0, 2 * math.pi)
                dd = math.sqrt(rnd.random()) * sz * 0.7
                cc = c + (t1 * math.cos(a) + t2 * math.sin(a)) * dd + nn * sz * 0.1
                B.part(_lump_sphere(K, cc, (r, r, r * 0.8), sinter, seed=k * 10 + j, amp=0.15, seg=8, rings=5,
                                    name="sinter"), bone_)
        k += 1
    # mud skirt bedding the rim into the ground (kept off the trapdoor)
    for k in range(18):
        phi = -math.pi + 2 * math.pi * (k + 0.5) / 18
        if abs(phi) < PH0 + 0.12:
            continue
        c = shell_pt(1.0, phi) * 1.0
        sz = rnd.uniform(0.22, 0.34) * s
        c.z = -0.03 * sz
        B.part(_lump_sphere(K, c, (sz * 1.2, sz, sz * 0.32), mud, seed=k + 60, amp=0.3, seg=14, rings=7,
                            flat_bottom=0.6, name="mudskirt"), "pelvis")
    info = dict(body_z=bz, rz=0.3 * s, ry=Ry, legs=[], s=s, Rx=Rx, animate=anim_shellmaw)
    return B, info


def anim_shellmaw(arm, info, p, K):
    A = Anim(K, arm)
    s = info["s"]

    def pose(fr, lid=0.0, lift=0.0, fwd=0.0, pitch=0.0, roll=0.0):
        A.key("pelvis", fr, q=_qa(X, roll) @ _qa(Y, pitch), dw=(fwd, 0, lift))
        A.key("head", fr, q=QI)
        A.key("jaw", fr, q=_qa(Y, -lid))

    A.action("A_Idle", 97)
    for fr in range(1, 98, 4):
        t = 2 * math.pi * (fr - 1) / 96
        pose(fr, lid=0.025 + 0.02 * math.sin(t), lift=0.008 * s * (0.5 - 0.5 * math.cos(t)))
    A.action("A_Walk", 49)                 # slow shoving creep: rock forward, settle
    for fr in range(1, 50, 2):
        t = 2 * math.pi * (fr - 1) / 48
        pose(fr, lid=0.04, lift=0.02 * s * (0.5 - 0.5 * math.cos(t)), fwd=0.04 * s * math.sin(t),
             pitch=0.03 * math.sin(t), roll=0.015 * math.sin(2 * t))
    A.action("A_Run", 25)                  # trapdoor snap: lid flies open, lunge, slam shut
    for fr in range(1, 26):
        u = (fr - 1) / 24
        op = _smooth_pulse(u, 0.0, 0.14, 0.42, 0.62)
        ln = _smooth_pulse(u, 0.08, 0.24, 0.4, 0.8)
        pose(fr, lid=0.03 + 1.05 * op, lift=0.09 * s * ln, fwd=0.18 * s * ln, pitch=-0.07 * ln)
    A.action("A_Death", 41)                # lid sags half-open, the hump settles askew
    for fr in (1, 5, 10, 15, 20, 26, 33, 41):
        u = (fr - 1) / 40
        e = _ease(min(1.0, u / 0.6))
        twitch = 0.12 * math.sin(fr * 1.3) * (1 - e)
        pose(fr, lid=0.55 * e + twitch, lift=-0.04 * s * e, roll=0.07 * e, pitch=0.04 * e)


# ════════════════════════════════════════════════════════════════════
#  ANI_CRACKRUNNER
# ════════════════════════════════════════════════════════════════════

def plan_crackrunner(sid, p, f, mats, K):
    """Twelve-segment silicified crawler: black opal-chitin tergites with
    goethite-rusted rims, a goethite spine at each tergite edge and a
    pair of short dorsal tread spines. Uncurled it crawls on a leg pair
    per segment; it curls (ventral side in) into a spined wheel."""
    p, f = _resolved(sid, p, f, K)
    s = p["L"] / 0.6
    rw, rh = p["W"] / 0.09, p["H"] / 0.07
    seg = 0.046 * s
    nseg = 12
    rb = [0.024, 0.028, 0.03, 0.031, 0.031, 0.031, 0.031, 0.031, 0.03, 0.028, 0.025, 0.02]   # head -> tail
    rb = [r * s for r in rb]
    z0 = 0.034 * s * rh
    B = body(K, 0.0042 * s)
    xc = [(nseg / 2 - 0.5 - k) * seg for k in range(nseg)]
    for k in range(nseg):
        B.ellipsoid((xc[k], 0, z0), (seg * 0.62, rb[k] * rw, rb[k] * 0.86 * rh))
    B.ellipsoid((xc[0] + seg * 0.45, 0, z0 - 0.002 * s), (seg * 0.36, rb[0] * 0.92 * rw, rb[0] * 0.78 * rh))
    B.ellipsoid((xc[-1] - seg * 0.45, 0, z0), (seg * 0.3, rb[-1] * 0.7 * rw, rb[-1] * 0.6 * rh))
    joints = [(-nseg / 2 + j) * seg for j in range(nseg + 1)]
    front, back, span_of = _worm_bones(B, joints, lambda x: z0, lambda x: 0.036 * s, 5)
    # short end bones so the head / tail skin never blends onto the
    # (accessory) leg bones of the end segments
    B.bone("snout", (joints[-1], 0, z0), (joints[-1] + 0.012 * s, 0, z0), front[-1], 0.03 * s)
    B.bone("tail_tip", (joints[0], 0, z0), (joints[0] - 0.01 * s, 0, z0), back[-1], 0.024 * s)
    # black silicified tergites (matte opal-chitin); the goethite is laid
    # down only as a rim strip on each trailing edge + the edge spines
    plate = K.R.opal("Tergite_" + sid, (0.07, 0.065, 0.065), rough=0.5, coat=(0.3, 0.25), edge=0.06,
                     milk=(0.2, 0.19, 0.19), laminae=0.004, sparkle_m=0.002)
    spine = mats["crystal"]         # DESIGN: goethite
    legm = plate
    legs = []
    for k in range(nseg):
        bn = span_of(xc[k])
        rr = rb[k] * max(rw, rh) * 1.07
        pl = _arc_plate(K, xc[k] + seg * 0.56, xc[k] - seg * 0.5, lambda xx, rr=rr: rr, -1.72, 1.72, 0.0024 * s,
                        plate, nu=4, nv=12, zc=z0, taper=0.12, name="tergite")
        B.part(pl, bn)
        xb = xc[k] - seg * 0.5
        rim = [Vector((xb, math.sin(a) * (rr + 0.0014 * s), z0 + math.cos(a) * (rr + 0.0014 * s)))
               for a in [-1.5 + 3.0 * i / 14 for i in range(15)]]
        B.part(_path(K, rim, [0.0017 * s] * len(rim), spine, seg=6, name="rim"), bn)
        for sd in (1, -1):
            a = sd * 1.66
            base = Vector((xc[k], math.sin(a) * rr, z0 + math.cos(a) * rr))
            d = Vector((-0.3, sd * 1.0, 0.18)).normalized()
            B.part(K.shard(base, d, 0.027 * s * (0.75 if k in (0, nseg - 1) else 1.0), 0.0036 * s, spine, sides=5,
                           flat=0.6), bn)
            a2 = sd * 0.5
            base2 = Vector((xc[k] - seg * 0.1, math.sin(a2) * rr, z0 + math.cos(a2) * rr))
            d2 = Vector((-0.3, math.sin(a2), math.cos(a2))).normalized()
            B.part(K.shard(base2, d2, 0.013 * s, 0.0028 * s, spine, sides=5, flat=0.7), bn)
        # leg pair (the two legs of a segment step together, as in millipedes)
        ln = f"legs_{k:02d}"
        hb = Vector((xc[k], 0, z0 - rb[k] * 0.55))
        B.bone(ln, hb, hb - Z * 0.008 * s, bn, 0.0)
        for sd in (1, -1):
            pts = [Vector((xc[k], sd * rb[k] * 0.45, z0 - rb[k] * 0.7)),
                   Vector((xc[k] + 0.003 * s, sd * (rb[k] * rw * 0.95 + 0.004 * s), z0 - rb[k] * 0.42)),
                   Vector((xc[k] + 0.005 * s, sd * (rb[k] * rw * 0.8 + 0.006 * s), 0.0012 * s))]
            B.part(_path(K, pts, [0.0025 * s, 0.0019 * s, 0.001 * s], legm, seg=6, name="leg"), ln)
        legs.append(dict(name=ln, k=k))
    # flat sensor plate face + paired short palps
    hx = xc[0] + seg * 0.78
    face = _ball(K, (hx, 0, z0 - 0.002 * s), (0.0035 * s, 0.017 * s * rw, 0.013 * s * rh), mats["face"], seg=20,
                 rings=8, name="face")
    B.part(face, front[-1])
    for sd in (1, -1):
        pts = [Vector((hx - 0.004 * s, sd * 0.012 * s, z0 - 0.008 * s)),
               Vector((hx + 0.008 * s, sd * 0.018 * s, z0 - 0.012 * s)),
               Vector((hx + 0.016 * s, sd * 0.02 * s, z0 - 0.02 * s))]
        B.part(_path(K, pts, [0.0026 * s, 0.002 * s, 0.0012 * s], mats["skin"], seg=6, name="palp"), front[-1])
    inr = seg / (2 * math.tan(math.pi / nseg))
    reach = max(rb) * max(rw, rh) * 1.07 + 0.0024 * s + 0.013 * s * 0.85
    info = dict(body_z=z0, rz=max(rb) * rh, ry=max(rb) * rw, legs=[], legpairs=legs, front=front, back=back,
                seg=seg, inr=inr, reach=reach, z0=z0, hp=Vector((joints[5], 0, z0)),
                pmid=Vector(((joints[5] + joints[6]) / 2, 0, z0)), s=s, animate=anim_crackrunner)
    return B, info


def anim_crackrunner(arm, info, p, K):
    A = Anim(K, arm)
    fr_, bk, lp = info["front"], info["back"], info["legpairs"]
    s, inr, reach, z0 = info["s"], info["inr"], info["reach"], info["z0"]
    alpha = 2 * math.pi / 12
    n = len(lp)

    def legs(fr, t, swing, lift, tuck=0.0):
        for lg in lp:
            ph = t - 0.55 * (n - 1 - lg["k"])            # wave runs tail -> head
            sw = swing * math.sin(ph)
            up = lift * max(0.0, math.cos(ph)) if lift else 0.0
            A.key(lg["name"], fr, q=_qa(Y, -sw), dw=(0, 0, up + tuck))

    def chain(fr, curl=0.0, yaw=None):
        for chn, sg in ((fr_, 1.0), (bk, -1.0)):
            for k, nm in enumerate(chn):
                if k == 0:
                    continue
                q = _qa(Y, sg * curl)
                if yaw:
                    q = _qa(Z, yaw(k, sg)) @ q
                A.key(nm, fr, q=q)

    A.action("A_Idle", 97)
    for fr in range(1, 98, 4):
        t = 2 * math.pi * (fr - 1) / 96
        A.key("pelvis", fr, q=QI, dw=(0, 0, 0.0006 * s * math.sin(t)))
        chain(fr, yaw=lambda k, sg: 0.012 * math.sin(t + k * 0.6) * sg)
        legs(fr, t * 2, 0.05, 0.0)
    A.action("A_Walk", 25)                 # uncurled crawl: metachronal leg wave, slight body sway
    for fr in range(1, 26):
        t = 2 * math.pi * (fr - 1) / 24
        A.key("pelvis", fr, q=_qa(Z, 0.02 * math.sin(t)), dw=(0, 0, 0))
        chain(fr, yaw=lambda k, sg: 0.03 * math.sin(t + sg * k * 0.7) * sg)
        legs(fr, t, 0.42, 0.004 * s)
    # run: curled into a spined wheel, ventral side in, rolling forward
    A.action("A_Run", 17)
    Hp = info["hp"]
    C0 = info["pmid"] - Z * inr                      # hoop centre hangs below the pelvis
    lift = Vector((0, 0, inr + reach - C0.z))
    for fr in range(1, 18):
        u = (fr - 1) / 16
        R = _qa(Y, 2 * math.pi * u)
        tp = (C0 - Hp) - R @ (C0 - Hp) + lift
        A.key("pelvis", fr, q=R, dw=tuple(tp))
        chain(fr, curl=alpha)
        for lg in lp:
            A.key(lg["name"], fr, q=QI, dw=(0, 0, 0.007 * s))
    # death: half-curled, rolled onto its back, legs folding still
    A.action("A_Death", 41)
    for fr in (1, 4, 8, 12, 16, 20, 25, 30, 35, 41):
        u = (fr - 1) / 40
        e = _ease(min(1.0, u / 0.45))
        q = _qa(X, math.pi * e) @ _qa(Z, 0.3 * e)
        up = 0.03 * s * math.sin(math.pi * min(1.0, u / 0.45)) + (reach + 0.002 * s - z0) * e
        A.key("pelvis", fr, q=q, dw=(0, 0, up))
        chain(fr, curl=alpha * 0.5 * _ease(min(1.0, u / 0.7)),
              yaw=lambda k, sg: 0.12 * math.sin(fr * 0.9 + k) * (1 - _ease(min(1.0, u / 0.6))) * sg)
        legs(fr, fr * 1.4, 0.35 * (1 - _ease(min(1.0, u / 0.7))), 0.0, tuck=0.006 * s * e)


# ════════════════════════════════════════════════════════════════════
#  registration
# ════════════════════════════════════════════════════════════════════

def register(K):
    K.CUSTOM_PLANS["ANI_PEBBLE_SKITTER"] = plan_pebble_skitter
    K.CUSTOM_PLANS["ANI_BASIN_TREADER"] = plan_basin_treader
    K.CUSTOM_PLANS["ANI_LATCHFIN_MITE"] = plan_latchfin_mite
    K.FEATURE_HOOKS["ANI_LATCHFIN_MITE"] = lambda B, info, p, f, mats, K_: _skin_relief("ANI_LATCHFIN_MITE", 260.0)
    K.FEATURE_HOOKS["ANI_PEBBLE_SKITTER"] = lambda B, info, p, f, mats, K_: _skin_relief("ANI_PEBBLE_SKITTER", 110.0)
    K.CUSTOM_PLANS["ANI_GLEAM_LARVER"] = plan_gleam_larver
    K.CUSTOM_PLANS["PRD_TRENCH_DIGGERS"] = plan_trench_diggers       # the Sapper elite inherits it
    K.CUSTOM_PLANS["ANM_BurrowEel"] = plan_burrow_eel
    K.CUSTOM_PLANS["PRD_NEEDLE_MAW"] = plan_needle_maw
    K.FEATURE_HOOKS["PRD_NEEDLE_MAW"] = lambda B, info, p, f, mats, K_: (_dry_skin("PRD_NEEDLE_MAW"),
                                                                          _stone_skin("PRD_NEEDLE_MAW", K_))
    K.CUSTOM_PLANS["PRD_SHELLMAW_AMBUSHER"] = plan_shellmaw
    K.CUSTOM_PLANS["ANI_CRACKRUNNER"] = plan_crackrunner
    d = K.DESIGN.get("PRD_SHELLMAW_AMBUSHER")
    if d is not None:      # canon: a broad LOW hump (3.6 x 3.0 m footprint, ~0.9 m high)
        d.setdefault("over", {}).update(H=1.1)
    d = K.DESIGN.get("ANI_CRACKRUNNER")
    if d is not None:      # a 0.6 m twelve-segment crawler (curls to a ~0.3 m wheel)
        d.setdefault("over", {}).update(L=0.6, W=0.09, H=0.07)
    d = K.DESIGN.get("ANI_GLEAM_LARVER")
    if d is not None:      # ~1 kg animal (0.4 kg meat): 0.5 m x 7 cm, not 0.8 x 0.25 m
        d.setdefault("over", {}).update(L=0.5, W=0.075, H=0.075)
    d = K.DESIGN.get("ANM_BurrowEel")
    if d is not None:      # DT mass 5 kg: ~10 cm thick column, ~0.5 m above the mud
        d.setdefault("over", {}).update(L=0.32, W=0.12, H=1.0)
    d = K.DESIGN.get("ANI_BASIN_TREADER")
    if d is not None:      # canon palette: "muted moss staining" low on the body
        d.setdefault("skin", {}).setdefault("stain", ((0.33, 0.36, 0.22), 0.35))
