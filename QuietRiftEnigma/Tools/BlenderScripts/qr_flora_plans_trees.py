"""
Quiet Rift: Enigma -- flora plug-in: trees, saplings, large plants, deadfall.

Loaded by qr_build_photoreal_flora.py (the driver), which calls
register(F) with itself and then reads BUILDERS. The driver's docstring
holds the full contract. In short:

  * One builder per catalog id, registered with @builds("TRE_GLASSBARK")
    on fn(job) -> F.Output(obj, slots, collision_from=None, extra=None).
  * A species builder also builds its built variants (job.variant["key"]:
    "A" harvestable, "S" sapling ...). Register a variant mesh name only
    to override that.
  * Build at real size in metres, +Z up, the trunk's base at x = y = 0.
    The driver drops the mesh onto z = 0 and checks the height against
    the catalog (within 12 %) and the tree cap (80k tris).
  * Trees ship TWO texture sets:
      - "Bark": a seamless tiling set baked by F.bake_tile. Every branch
        tube carries UVs in tile units (F.tube(..., tile_m=TILE)), so one
        2k set covers the whole tree at full texel density.
      - "Leaf": an alpha-tested card atlas baked by F.bake_cards from
        high-poly LEAF_GLASS sprays (F.leaf_spray). Cards are placed with
        F.card and their normals bent toward the crown centre
        (F.bend_normals), so the crown shades as one volume.
  * Collision is a hull of the lower trunk only. Pass a separate
    trunk-only object as Output(collision_from=[...]); branches and leaves
    stay walk-through.

The growth kit here (polyline, sample, Branch, grow_tree, wood, cards) is
generic. A new tree is a SPEC dict plus the materials its catalog parts
name. TRE_GLASSBARK (variant A, and the S sapling) is the reviewed
exemplar.

The second half of the module adds the rest of the trees on a wider kit:
  * axis_at / surface_at: a point on a swept tube's real surface (resin
    runs, stubs and spines sit on the bark, flare lobes and ribs included)
  * sweep: tubes with per-branch caps, flare / rib functions and seams
  * cluster_branches: a crown grown backwards from its leaf tips -- the
    tips are sampled on the canon crown envelope and split recursively
    (pipe-model radii, r = r_tip * n_tips ** (1 / exp)), so dichotomous
    umbrella crowns (Slagroot) and clumped wind-shaped crowns (Asterbark)
    fill their silhouette without a hand-placed skeleton
  * place_cards2: place_cards plus hanging / upright sprays and mirrored
    atlas cells
  * spray builders for strap leaves (Velvetspine) and leaf rosettes
    (Slagroot); lanceolate and elliptic sprays use F.leaf_spray
  * a third texture set "Detail" where a tree has small parts that are
    neither bark nor leaf: end grain on broken branch stubs (catalog part
    "wood"), resin weeps (Smokebark), opal needle clusters (Velvetspine)
  * a fourth set "Pedestal" for the Slagroot's fused root mass: tubes
    voxel-remeshed into one surface, scanned pine-bark relief, baked
    high -> low
Builders: PLT_SmokebarkTree (+ SM_FLR_SMOKEBARK_SAPLING), TRE_VELVETSPINE,
TRE_SLAGROOT, TRE_ASTERBARK.
"""

import math

import bmesh
import bpy
from mathutils import Matrix, Vector

F = None      # the driver module (qr_build_photoreal_flora), bound in register()
P = None      # qr_pbr_pipeline
RM = None     # qr_rift_materials
FC = None     # qr_flora_catalog

BUILDERS = {}

Z = Vector((0.0, 0.0, 1.0))


def builds(*ids):
    """Decorator: register fn as the builder of these catalog ids."""
    def deco(fn):
        for i in ids:
            BUILDERS[i] = fn
        return fn
    return deco


def register(f):
    global F, P, RM, FC
    F, P, RM, FC = f, f.P, f.RM, f.FC


# ─── Growth kit ──────────────────────────────────────────────────────

def polyline(p0, d0, length, n, rnd, up=0.0, wander=0.04, droop=0.0):
    """A branch axis: n segments from p0 heading d0. Per metre, `up` pulls
    the heading toward +Z (phototropism, ascending limbs) and `droop`
    toward -Z, growing along the branch (weight). `wander` is the random
    heading change per segment."""
    pts = [Vector(p0)]
    d = Vector(d0).normalized()
    seg = length / n
    for i in range(n):
        f = (i + 1) / n
        d = d + Z * (up * seg - droop * seg * f) + Vector((rnd.gauss(0, wander), rnd.gauss(0, wander),
                                                            rnd.gauss(0, wander * 0.5)))
        d.normalize()
        pts.append(pts[-1] + d * seg)
    return pts


def sample(pts, u):
    """(point, tangent) at fraction u (0..1) of a polyline's length."""
    lens = [(pts[i + 1] - pts[i]).length for i in range(len(pts) - 1)]
    total = sum(lens)
    target = max(0.0, min(1.0, u)) * total
    acc = 0.0
    for i, L in enumerate(lens):
        if acc + L >= target or i == len(lens) - 1:
            f = (target - acc) / L if L > 1e-9 else 0.0
            return pts[i].lerp(pts[i + 1], f), (pts[i + 1] - pts[i]).normalized()
        acc += L
    return pts[-1], (pts[-1] - pts[-2]).normalized()


def _perp(d, rnd, az=None):
    """A unit vector perpendicular to d at azimuth az (random if None)."""
    ref = Z if abs(d.z) < 0.9 else Vector((1.0, 0.0, 0.0))
    e1 = d.cross(ref).normalized()
    e2 = d.cross(e1).normalized()
    a = rnd.uniform(0, 2 * math.pi) if az is None else az
    return (e1 * math.cos(a) + e2 * math.sin(a)).normalized()


class Branch:
    """One tube of the skeleton: axis points, radii, level (0 trunk,
    1 limb, 2 secondary, 3 twig), the sides of its tube and whether it
    carries leaf cards."""

    def __init__(self, pts, radii, level, sides, leafy=False):
        self.pts, self.radii, self.level, self.sides, self.leafy = pts, radii, level, sides, leafy

    def r_at(self, u):
        x = max(0.0, min(1.0, u)) * (len(self.radii) - 1)
        i = min(int(x), len(self.radii) - 2)
        return self.radii[i] * (1 - (x - i)) + self.radii[i + 1] * (x - i)


def taper(r0, n, tip_frac=0.15, power=1.0):
    return [r0 * (1.0 - (1.0 - tip_frac) * (i / n) ** power) for i in range(n + 1)]


def child(parent, u, rnd, length, angle_deg, r_ratio, n, level, sides, up=0.0, wander=0.04, droop=0.0,
          az=None, outward=None, leafy=False, tip_frac=0.12):
    """A branch springing from `parent` at fraction u, angle_deg off the
    parent's heading, toward azimuth az around it (or leaning toward the
    `outward` direction when given). It starts on the parent's axis, so
    the joint is buried in the parent."""
    p, d = sample(parent.pts, u)
    side = _perp(d, rnd, az)
    if outward is not None:
        o = Vector(outward) - d * Vector(outward).dot(d)
        if o.length > 1e-4:
            side = (side * 0.35 + o.normalized() * 0.65).normalized()
    a = math.radians(angle_deg)
    h = (d * math.cos(a) + side * math.sin(a)).normalized()
    pts = polyline(p, h, length, n, rnd, up=up, wander=wander, droop=droop)
    r0 = parent.r_at(u) * r_ratio
    return Branch(pts, taper(r0, n, tip_frac), level, sides, leafy)


def wood(bm, branches, mat_index, tile_m, flare=None, u_wrap_min_circ=0.8):
    """Sweep every branch into bm with bark UVs in tile units. Tubes whose
    circumference is near a whole number of tiles wrap exactly (seamless
    trunk). Thin ones use arc length, so their bark keeps its scale (the
    seam is a hairline on a twig). flare(i, theta) shapes the trunk base."""
    for k, b in enumerate(branches):
        circ = 2 * math.pi * b.radii[0]
        wrap = max(1, round(circ / tile_m)) if circ >= u_wrap_min_circ else None
        F.tube("wood", b.pts, b.radii, sides=b.sides, mat_index=mat_index, bm=bm, tile_m=tile_m,
               u_wrap=wrap, cap_tip=b.level > 0, rfun=flare if b.level == 0 else None,
               v0=(k * 0.37) % 1.0)            # neighbours do not start on the same bark row


def card_points(branches, rnd, per=(2, 3), from_u=0.35):
    """Where leaf cards go: along the leafy branches' outer part. Returns
    [(point, heading)]."""
    out = []
    for b in branches:
        if not b.leafy:
            continue
        k = rnd.randint(*per)
        for j in range(k):
            u = from_u + (1.0 - from_u) * (j + rnd.uniform(0.2, 0.8)) / k
            p, d = sample(b.pts, u)
            out.append((p, d))
    return out


def place_cards(bm, cells, points, size, rnd, mat_index, center, lift=0.35, spread_deg=35.0):
    """One alpha card per point: its spray grows along the branch heading,
    tipped up by `lift` and splayed `spread_deg`. It is rolled about that
    axis so the leaves face mostly up and out from `center`, as real
    sprays turn their leaves to the sky."""
    for p, d in points:
        out = p - Vector(center)
        out.z = 0.0
        out = out.normalized() if out.length > 1e-4 else _perp(Z, rnd)
        up = (d + Z * lift + out * 0.2).normalized()
        up = (up + _perp(up, rnd) * math.tan(math.radians(rnd.uniform(0, spread_deg)))).normalized()
        # face (card normal) toward sky / outward, randomised +-65 deg
        want = (Z * 0.6 + out * 0.6).normalized()
        n = want - up * want.dot(up)
        n = n.normalized() if n.length > 1e-4 else _perp(up, rnd)
        roll = math.radians(rnd.uniform(-65, 65))
        n = (Matrix.Rotation(roll, 3, up) @ n).normalized()
        right = up.cross(n).normalized()
        cell = cells[rnd.randrange(len(cells))]
        s = size * rnd.uniform(0.85, 1.1)
        F.card(bm, cell, p - up * 0.03 * s, right, up, s, bend=rnd.uniform(0.08, 0.18), mat_index=mat_index)


# ─── Glassbark (TRE_GLASSBARK) ───────────────────────────────────────

TILE = 1.2          # catalog bark relief tile_m: one bark repeat = 1.2 x 1.2 m

GLASSBARK = {
    # mature, open crown (catalog silhouette)
    "A": dict(r0=0.17, flare_r=0.275, flare_h=0.75, lean_deg=3.0, clear=3.5, leader_h=6.4,
              n_limbs=(3, 4), limb_z=(3.4, 4.3), limb_angle=(34, 46), limb_len=(2.5, 3.0),
              limb_ratio=(0.62, 0.72), sec_per_limb=(6, 8), sec_len=(0.95, 1.6), sec_angle=(35, 58),
              leader_secs=(7, 9), twig_per_sec=(7, 9), twig_len=(0.25, 0.5),
              card=0.5, cards_per_twig=(4, 5), sides=(20, 11, 6, 4)),
    # whip sapling: trunk 5 cm, a few short twigs, 8 small sprays
    "S": dict(r0=0.025, flare_r=0.035, flare_h=0.12, lean_deg=2.0, clear=0.9, leader_h=2.25,
              n_limbs=(0, 0), limb_z=(0, 0), limb_angle=(0, 0), limb_len=(0, 0), limb_ratio=(0, 0),
              sec_per_limb=(0, 0), sec_len=(0.25, 0.45), sec_angle=(40, 60), leader_secs=(5, 6),
              twig_per_sec=(0, 0), twig_len=(0, 0), card=0.42, cards_per_twig=(1, 2), sides=(8, 6, 5, 4)),
}


def grow_tree(spec, rnd):
    """Trunk -> limbs -> secondaries -> twigs, per a GLASSBARK-style spec.
    Returns (branches, flare fn)."""
    br = []
    lean = math.radians(spec["lean_deg"])
    lean_az = rnd.uniform(0, 2 * math.pi)
    d0 = Vector((math.sin(lean) * math.cos(lean_az), math.sin(lean) * math.sin(lean_az), math.cos(lean)))
    H = spec["leader_h"]
    n = max(16, int(H / 0.25))
    # trunk: fine rings near the base for the root flare
    zs = [0.0, 0.04, 0.09, 0.15, 0.23, 0.33, 0.45, 0.6, 0.78]
    zs = [z * spec["flare_h"] / 0.78 for z in zs]
    z = zs[-1]
    step = (H - z) / (n - len(zs) + 1)
    while z + step < H - 1e-6:
        z += step
        zs.append(z)
    zs.append(H)
    pts = []
    wob_a, wob_b = rnd.uniform(0, 6.3), rnd.uniform(0, 6.3)
    for z in zs:
        bend = Vector((math.sin(z * 0.7 + wob_a), math.cos(z * 0.55 + wob_b), 0.0)) * 0.03 * (z / H)
        pts.append(d0 * z / d0.z + bend)
    r0 = spec["r0"]
    radii = [max(0.012 * r0 / 0.17, r0 * (1.0 - 0.72 * (z / H) ** 1.1)) for z in zs]
    trunk = Branch(pts, radii, 0, spec["sides"][0], leafy=False)
    br.append(trunk)
    flare_k = spec["flare_r"] / r0 - 1.0
    ph = [rnd.uniform(0, 6.3) for _ in range(3)]
    fh = spec["flare_h"]

    def flare(i, th):
        zz = zs[i]
        if zz >= fh:
            return 1.0
        w = (1.0 - zz / fh) ** 2.2
        lobes = 0.55 * math.cos(5 * th + ph[0]) + 0.3 * math.cos(3 * th + ph[1]) + 0.15 * math.cos(8 * th + ph[2])
        return 1.0 + flare_k * w * (1.0 + 0.6 * lobes)

    limbs = []
    nl = rnd.randint(*spec["n_limbs"])
    az0 = rnd.uniform(0, 2 * math.pi)
    for k in range(nl):
        zf = spec["limb_z"][0] + (spec["limb_z"][1] - spec["limb_z"][0]) * (k + rnd.uniform(0.1, 0.9)) / nl
        az = az0 + 2 * math.pi * k / nl + rnd.uniform(-0.3, 0.3)
        out = Vector((math.cos(az), math.sin(az), 0.0))
        L = rnd.uniform(*spec["limb_len"])
        lb = child(trunk, zf / H, rnd, L, rnd.uniform(*spec["limb_angle"]), rnd.uniform(*spec["limb_ratio"]),
                   14, 1, spec["sides"][1], up=0.12, wander=0.035, droop=0.0, outward=out, tip_frac=0.1)
        limbs.append(lb)
        # the leader thins above each fork (pipe model)
        for i, zz in enumerate(zs):
            if zz > zf:
                trunk.radii[i] *= 0.9
    br.extend(limbs)
    secs = []
    for lb in limbs:
        ns = rnd.randint(*spec["sec_per_limb"])
        for j in range(ns):
            u = 0.3 + 0.68 * (j + rnd.uniform(0.2, 0.8)) / ns
            p, d = sample(lb.pts, u)
            out = Vector((p.x, p.y, 0.0))
            secs.append(child(lb, u, rnd, rnd.uniform(*spec["sec_len"]) * (1.05 - 0.35 * u),
                              rnd.uniform(*spec["sec_angle"]), 0.58, 6, 2, spec["sides"][2], up=0.25,
                              wander=0.06, droop=0.15, outward=out + Z * rnd.uniform(-0.2, 0.6),
                              leafy=spec["twig_per_sec"][1] == 0, tip_frac=0.2))
    nlead = rnd.randint(*spec["leader_secs"])
    lo = spec["clear"] / H if not limbs else (spec["limb_z"][1] + 0.3) / H
    for j in range(nlead):
        u = lo + (0.97 - lo) * (j + rnd.uniform(0.2, 0.8)) / nlead
        secs.append(child(trunk, u, rnd, rnd.uniform(*spec["sec_len"]) * (1.1 - 0.4 * u),
                          rnd.uniform(*spec["sec_angle"]), 0.75, 6, 2, spec["sides"][2], up=0.35, wander=0.06,
                          droop=0.1, az=rnd.uniform(0, 2 * math.pi) + j * 2.4,
                          leafy=spec["twig_per_sec"][1] == 0, tip_frac=0.2))
    br.extend(secs)
    if spec["twig_per_sec"][1] > 0:
        for s in secs:
            nt = rnd.randint(*spec["twig_per_sec"])
            for j in range(nt):
                u = 0.25 + 0.75 * (j + rnd.uniform(0.2, 0.8)) / nt
                br.append(child(s, u, rnd, rnd.uniform(*spec["twig_len"]), rnd.uniform(30, 60), 0.6, 3, 3,
                                spec["sides"][3], up=0.4, wander=0.08, droop=0.1, leafy=True, tip_frac=0.5))
            s.leafy = True                       # its own tip carries a spray too
        for lb in limbs:                          # short spurs on the outer limb
            for j in range(rnd.randint(2, 4)):
                br.append(child(lb, rnd.uniform(0.55, 0.95), rnd, rnd.uniform(*spec["twig_len"]),
                                rnd.uniform(35, 70), 0.3, 3, 3, spec["sides"][3], up=0.4, wander=0.08,
                                leafy=True, tip_frac=0.5))
    else:
        trunk.leafy = True
    return br, flare


def _twig_material():
    """Spray twigs (baked into the cards): pale frosted opal, as the bark."""
    return RM.opal("GlassTwig", (0.72, 0.78, 0.79), rough=0.35, coat=FC.GLOSS["S2"]["coat"], sparkle_m=0.0)


def glassbark_sprays(job, rnd, n=4):
    """High-poly LEAF_GLASS sprays (catalog leaf: rounded-ovate 6-10 cm,
    entire margin, on twig sprays) for the card atlas."""
    leaf = F.leaf_glass("GlassbarkLeaf", job.part("leaf")["tint"], cell_m=(0.004, 0.012), seed=3.0,
                        coat=FC.GLOSS[job.part("leaf").get("gloss", "S2")]["coat"])
    twig = _twig_material()
    sprays = []
    for i in range(n):
        s = F.leaf_spray("Spray%d" % i, rnd, length=0.4, n_leaves=(11, 16), leaf_len=(0.06, 0.10),
                         width_ratio=0.68, twig_r=(0.0032, 0.0012), droop=0.04, spread_deg=(38, 70),
                         petiole=(0.01, 0.018), profile=lambda s: F._ovate(s, 0.38, 1.25), fold=0.12,
                         arch=0.1)
        s.data.materials.append(leaf)
        s.data.materials.append(twig)
        sprays.append(s)
    return sprays


@builds("TRE_GLASSBARK")
def glassbark(job):
    """VB s5 Glassbark: a clean pale bole with a slight root flare,
    unbranched to ~3.5 m, then 3-4 ascending limbs and an open rounded
    crown 5.5 m wide whose leaf masses leave sky gaps.
      * Bark: rm.native_bark('glassbark') (the same material as the felled
        log) over scanned bark_platanus relief, baked into a seamless
        1.2 m tile.
      * Leaves: LEAF_GLASS sprays baked to alpha cards.
    The variant "S" is the whip sapling."""
    rnd = job.rnd
    key = (job.variant or {}).get("key", "A")
    spec = GLASSBARK.get(key, GLASSBARK["A"])
    H = job.height_m
    res = job.tex_res
    # bark: native_bark + scanned relief, baked into a seamless tile
    bark_part = job.part("bark")
    rkey, rstr, rtile = bark_part["relief"]
    bark_src = F.native_bark_relief("glassbark", job.src(rkey), strength=rstr, scan_tile=1.0, uv="UVSrc",
                                    key=key)
    bark_rec, bark_mat = F.bake_tile(job, bark_src, "Bark", circ_m=rtile, len_m=rtile, res=res)
    # leaves: sprays -> alpha card atlas (bakes in preview too)
    sprays = glassbark_sprays(job, rnd, n=4)
    leaf_rec, leaf_mat, cells = F.bake_cards(job, sprays, slot="Leaf", res=res, cell_m=0.5)
    # skeleton
    branches, flare = grow_tree(spec, rnd)
    bm = bmesh.new()
    wood(bm, branches, 0, rtile, flare=flare)
    pts = card_points(branches, rnd, per=spec["cards_per_twig"])
    a = Vector((min(p.x for p, _ in pts), min(p.y for p, _ in pts), min(p.z for p, _ in pts)))
    b = Vector((max(p.x for p, _ in pts), max(p.y for p, _ in pts), max(p.z for p, _ in pts)))
    center = (a + b) / 2
    center.z = a.z + 0.4 * (b.z - a.z)
    place_cards(bm, cells, pts, spec["card"], rnd, 1, center)
    obj = P.mesh_object(job.mesh, bm)
    obj.data.materials.append(bark_mat)
    obj.data.materials.append(leaf_mat)
    lo, hi = P.bounds([obj])
    s = H / max(hi.z - lo.z, 1e-3)
    if abs(s - 1.0) > 0.02:
        job.note("scaled the grown tree x%.3f to the catalog height" % s)
        obj.data.transform(Matrix.Scale(s, 4))
        center = center * s
    F.bend_normals(obj, center, amount=0.55, mat_index=1)
    job.check_tris(obj)
    # collision: the lower bole only
    trunk = branches[0]
    cpts = [p * s for p in trunk.pts if p.z <= spec["clear"]] or [trunk.pts[0] * s, trunk.pts[1] * s]
    crad = [trunk.radii[i] * s * 1.05 for i in range(len(cpts))]
    crad[0] = spec["flare_r"] * s
    col = F.tube("TrunkCollision", cpts, crad, sides=10, cap_tip=True)
    lo, hi = P.bounds([obj])
    r = trunk.radii[0] * s
    p1 = trunk.pts[min(6, len(trunk.pts) - 1)] * s
    bark_focus = (Vector((p1.x - 0.42, p1.y - r - 0.05, 0.35)), Vector((p1.x + 0.42, p1.y + r, 1.35)))
    # a leaf cluster near the front of the crown
    front = min(pts, key=lambda pd: pd[0].y - 0.3 * pd[0].z)[0] * s
    leaf_focus = (front - Vector((0.45, 0.45, 0.35)), front + Vector((0.45, 0.45, 0.4)))
    extra = {"closeups": [("_bark", bark_focus, (0.0, -1.0, 0.05)),
                          ("_leaf", leaf_focus, (0.2, -1.0, 0.25))]}
    return F.Output(obj, [bark_rec, leaf_rec], collision_from=[col], extra=extra)


# ═══ Kit for the other trees ═════════════════════════════════════════

TAU = 2.0 * math.pi
GOLDEN = math.pi * (3.0 - math.sqrt(5.0))      # phyllotaxis angle, 137.5 deg


def axis_at(branch, u):
    """(point, tangent, ring normal, ring binormal, fractional ring index)
    at length-fraction u of a branch, from the same parallel-transport
    frames tube() sweeps its rings with."""
    pts = branch.pts
    if getattr(branch, "_fr", None) is None:
        branch._fr = F._frames(pts)
        cum = [0.0]
        for i in range(len(pts) - 1):
            cum.append(cum[-1] + (pts[i + 1] - pts[i]).length)
        branch._cum = cum
    cum = branch._cum
    target = max(0.0, min(1.0, u)) * cum[-1]
    i = 0
    while i < len(cum) - 2 and cum[i + 1] < target:
        i += 1
    seg = cum[i + 1] - cum[i]
    f = max(0.0, min(1.0, (target - cum[i]) / seg)) if seg > 1e-9 else 0.0
    p = pts[i].lerp(pts[i + 1], f)
    t0, n0, _ = branch._fr[i]
    t1, n1, _ = branch._fr[i + 1]
    t = t0.lerp(t1, f).normalized()
    n = n0.lerp(n1, f)
    n = (n - t * n.dot(t)).normalized()
    return p, t, n, t.cross(n).normalized(), i + f


def radius_at(branch, x):
    """Tube radius at fractional ring index x (no flare / ribs)."""
    i = max(0, min(int(x), len(branch.radii) - 2))
    f = x - i
    return branch.radii[i] * (1 - f) + branch.radii[i + 1] * f


def surface_at(branch, u, th, out=0.0):
    """A point on the swept surface (flare lobes and ribs included) at
    length-fraction u and ring angle th, pushed `out` metres along the
    radial direction. Returns (point, radial direction, tangent)."""
    p, t, n, b, x = axis_at(branch, u)
    r = radius_at(branch, x)
    rf = getattr(branch, "rfun", None)
    if rf:
        i = max(0, min(int(x), len(branch.radii) - 2))
        f = x - i
        r *= rf(i, th) * (1 - f) + rf(i + 1, th) * f
    d = (n * math.cos(th) + b * math.sin(th)).normalized()
    return p + d * (r + out), d, t


def make_trunk(rnd, H, r0, flare_r, flare_h, lean_deg=0.0, lean_az=None, taper=0.72, power=1.1, step=0.25,
               lobe_amp=0.6, bend=0.03, r_tip=0.012, ribs=None, sides=20, z0=0.0):
    """Trunk axis from z0 to H: a lean, a slow wobble, a lobed root flare
    (flare_r at the soil, fading out by flare_h) and optionally rounded
    vertical ribs, ribs = (count, depth, twist rad/m, power): |cos| humps
    give rounded ribs with narrow grooves (Velvetspine). Returns a Branch
    with .rfun (flare x ribs), .zs and .groove(k, z) when ribbed."""
    lean = math.radians(lean_deg)
    az = rnd.uniform(0, TAU) if lean_az is None else lean_az
    d0 = Vector((math.sin(lean) * math.cos(az), math.sin(lean) * math.sin(az), math.cos(lean)))
    zs = [z0 + z * flare_h / 0.78 for z in (0.0, 0.04, 0.09, 0.15, 0.23, 0.33, 0.45, 0.6, 0.78)]
    z = zs[-1]
    while z + step < H - 1e-6:
        z += step
        zs.append(z)
    zs.append(H)
    wa, wb = rnd.uniform(0, 6.3), rnd.uniform(0, 6.3)
    pts = []
    for z in zs:
        w = Vector((math.sin(z * 0.7 + wa), math.cos(z * 0.55 + wb), 0.0)) * bend * (z / H)
        pts.append(d0 * (z / d0.z) + w)
    radii = [max(r_tip, r0 * (1.0 - taper * (max(z, 0.0) / H) ** power)) for z in zs]
    flare_k = flare_r / r0 - 1.0
    ph = [rnd.uniform(0, 6.3) for _ in range(4)]

    def rfun(i, th):
        zz = zs[i] - z0
        m = 1.0
        if zz < flare_h:
            w = (1.0 - zz / flare_h) ** 2.2
            lob = (0.55 * math.cos(5 * th + ph[0]) + 0.3 * math.cos(3 * th + ph[1])
                   + 0.15 * math.cos(8 * th + ph[2]))
            m = 1.0 + flare_k * w * (1.0 + lobe_amp * lob)
        if ribs:
            n, depth, tw, pw = ribs
            a = abs(math.cos(0.5 * n * (th + tw * zs[i] + ph[3])))
            m *= 1.0 + depth * (a ** pw - 0.55)
        return m

    tr = Branch(pts, radii, 0, sides)
    tr.rfun, tr.zs, tr.cap = rfun, zs, True
    if ribs:
        n, _, tw, _ = ribs
        tr.groove = lambda k, zz: (math.pi + TAU * k) / n - tw * zz - ph[3]
    return tr


def thin_above(trunk, z, f):
    """Pipe model: the leader loses wood to every limb it feeds."""
    for i, zz in enumerate(trunk.zs):
        if zz > z:
            trunk.radii[i] *= f


def sweep(bm, branches, mat_index, tile_m, min_circ=0.8):
    """wood() with per-branch caps (.cap), shape functions (.rfun) and
    seam angles (.seam): thick tubes wrap a whole number of bark tiles
    (seamless), thin ones use arc length with their seam turned at random."""
    for k, b in enumerate(branches):
        circ = TAU * b.radii[0]
        wrap = max(1, round(circ / tile_m)) if circ >= min_circ else None
        F.tube("wood", b.pts, b.radii, sides=b.sides, mat_index=mat_index, bm=bm, tile_m=tile_m, u_wrap=wrap,
               cap_tip=getattr(b, "cap", b.level > 0), rfun=getattr(b, "rfun", None),
               v0=(k * 0.37) % 1.0, seam_angle=getattr(b, "seam", 0.0))


def bez(p0, c, p2, n):
    """Quadratic Bezier p0 -> p2 through control c, n segments."""
    out = []
    for k in range(n + 1):
        t = k / n
        out.append(p0 * (1 - t) ** 2 + c * (2 * (1 - t) * t) + p2 * (t * t))
    return out


def _centroid(vs):
    c = Vector((0.0, 0.0, 0.0))
    for v in vs:
        c += v
    return c / max(1, len(vs))


def _split(group, k, p0, rnd):
    """Split leaf tips into k groups as seen from the fork p0: k >= 3 in
    angular sectors around the fork -> centroid axis, k = 2 across the
    tips' principal axis at a random 35-65 % cut (unequal forks)."""
    if k <= 1 or len(group) <= 1:
        return [group]
    c = _centroid(group)
    ax = c - p0
    ax = ax.normalized() if ax.length > 1e-6 else Z
    e1 = ax.cross(Z if abs(ax.z) < 0.95 else Vector((1.0, 0.0, 0.0))).normalized()
    e2 = ax.cross(e1).normalized()
    xy = [((g - c).dot(e1), (g - c).dot(e2)) for g in group]
    idx = list(range(len(group)))
    if k >= 3:
        off = rnd.uniform(0, TAU)
        idx.sort(key=lambda i: (math.atan2(xy[i][1], xy[i][0]) - off) % TAU)
        cuts = [round(len(idx) * j / k) for j in range(k + 1)]
        parts = [idx[cuts[j]:cuts[j + 1]] for j in range(k)]
    else:
        sxx = sum(x * x for x, _ in xy)
        syy = sum(y * y for _, y in xy)
        sxy = sum(x * y for x, y in xy)
        a = 0.5 * math.atan2(2 * sxy, sxx - syy)
        idx.sort(key=lambda i: xy[i][0] * math.cos(a) + xy[i][1] * math.sin(a))
        cut = max(1, min(len(idx) - 1, round(len(idx) * rnd.uniform(0.35, 0.65))))
        parts = [idx[:cut], idx[cut:]]
    return [[group[i] for i in p] for p in parts if p]


def _sides_for(r):
    return 16 if r > 0.15 else 12 if r > 0.08 else 8 if r > 0.035 else 6 if r > 0.015 else 4


def cluster_branches(rnd, p0, d0, tips, r_tip, exp=2.0, first_k=4, seg=0.5, bow=0.35, wiggle=0.05,
                     tip_r=0.45, level=1, seg_len=0.22):
    """Grow a crown backwards from its leaf tips: from the fork p0
    (heading d0) the tips are split into groups (first_k at the first
    fork, then 2, sometimes 3); each group gets a branch that runs `seg`
    of the way to its centroid and forks again, until one tip is left
    and the last branch reaches it. Branches are Bezier curves leaving
    along their parent's heading (smooth forks), wiggled sideways by
    `wiggle` x length (twisting limbs), with pipe-model radii
    r = r_tip * tips ** (1 / exp). Returns the branches; the ones that
    end on a tip have leafy=True and .tip."""
    out = []

    def r_of(n):
        return r_tip * n ** (1.0 / exp)

    def grow(p, d, group, lvl, k):
        for g in _split(group, k, p, rnd):
            c = _centroid(g)
            last = len(g) == 1
            e = c if last else p + (c - p) * min(0.85, seg * rnd.uniform(0.85, 1.15))
            L = (e - p).length
            if L < 1e-3:
                continue
            n = max(3, int(L / seg_len) + 2)
            pts = bez(p, p + d * (L * bow), e, n)
            if wiggle > 0:
                t = (e - p).normalized()
                side = t.cross(Z if abs(t.z) < 0.95 else Vector((1.0, 0.0, 0.0))).normalized()
                side = Matrix.Rotation(rnd.uniform(0, TAU), 3, t) @ side
                amp, fq, ph = wiggle * L * rnd.uniform(0.5, 1.2), rnd.uniform(1.0, 2.2), rnd.uniform(0, TAU)
                pts = [q + side * (amp * math.sin(math.pi * j / n) * math.sin(fq * math.pi * j / n + ph))
                       for j, q in enumerate(pts)]
            r0 = r_of(len(g))
            r1 = r_tip * tip_r if last else r_of(max(1.0, len(g) / 2.0))
            radii = [r0 + (r1 - r0) * (j / n) for j in range(n + 1)]
            br = Branch(pts, radii, lvl, _sides_for(r0), leafy=last)
            br.seam = rnd.uniform(0, TAU)
            br.ntips = len(g)
            if last:
                br.tip = e
            out.append(br)
            if not last:
                dn = (pts[-1] - pts[-2]).normalized()
                grow(e, dn, g, lvl + 1, 3 if len(g) >= 9 and rnd.random() < 0.2 else 2)

    grow(Vector(p0), Vector(d0).normalized(), list(tips), level, first_k)
    return out


def twigs_at(rnd, branches, n=(2, 4), length=(0.25, 0.5), r=(0.009, 0.004), up=0.3, droop=0.15, spread=(25, 60),
             from_u=0.75):
    """Short leafy twigs splaying from the outer end of every leafy
    branch (the fine structure the cards hang on). Returns new branches;
    the parents stay leafy."""
    out = []
    for b in branches:
        if not b.leafy:
            continue
        for j in range(rnd.randint(*n)):
            u = from_u + (1.0 - from_u) * rnd.random()
            p, d = sample(b.pts, u)
            h = (d * math.cos(math.radians(rnd.uniform(*spread))) + _perp(d, rnd) *
                 math.sin(math.radians(rnd.uniform(*spread)))).normalized()
            L = rnd.uniform(*length)
            pts = polyline(p, h, L, 3, rnd, up=up, wander=0.08, droop=droop)
            rr = min(r[0], b.r_at(u) * 0.7)
            tw = Branch(pts, [rr, rr * 0.8, rr * 0.6, r[1]], 3, 4, leafy=True)
            tw.seam = rnd.uniform(0, TAU)
            out.append(tw)
    return out


def place_cards2(bm, cells, points, size, rnd, mat_index, center, lift=0.35, hang=0.0, spread_deg=35.0,
                 sky=0.6, outw=0.6, roll_deg=65.0, jitter=(0.85, 1.1), bend=(0.08, 0.18), mirror=True,
                 back=0.03):
    """place_cards with more control: `hang` pulls each spray downward
    (pendant sprays hang from their twig), sky / outw set how much the
    leaf faces turn to the sky vs. outward, and atlas cells are mirrored
    at random for variety. Returns the card origins."""
    used = []
    for p, d in points:
        out = p - Vector(center)
        out.z = 0.0
        out = out.normalized() if out.length > 1e-4 else _perp(Z, rnd)
        up = (d * (1.0 - 0.6 * min(hang, 1.0)) + Z * (lift - hang) + out * 0.2)
        up = up.normalized() if up.length > 1e-4 else out
        up = (up + _perp(up, rnd) * math.tan(math.radians(rnd.uniform(0, spread_deg)))).normalized()
        want = (Z * sky + out * outw)
        want = want.normalized() if want.length > 1e-4 else Z
        n = want - up * want.dot(up)
        n = n.normalized() if n.length > 1e-4 else _perp(up, rnd)
        n = (Matrix.Rotation(math.radians(rnd.uniform(-roll_deg, roll_deg)), 3, up) @ n).normalized()
        right = up.cross(n).normalized()
        u0, v0, u1, v1 = cells[rnd.randrange(len(cells))]
        if mirror and rnd.random() < 0.5:
            u0, u1 = u1, u0
        s = size * rnd.uniform(*jitter)
        F.card(bm, (u0, v0, u1, v1), p - up * back * s, right, up, s, bend=rnd.uniform(*bend), mat_index=mat_index)
        used.append(p)
    return used


def fit_spray(obj, cell_m, job=None):
    """Scale a spray down (about its origin) if it overflows its atlas
    cell: x within +-cell/2, y within [0, cell)."""
    a, b = P.bounds([obj])
    need = max(max(abs(a.x), abs(b.x)) / (0.48 * cell_m), b.y / (0.97 * cell_m), 1.0)
    if need > 1.0:
        obj.data.transform(Matrix.Scale(1.0 / need, 4))
        if job:
            job.note("spray %s scaled x%.2f to fit its %.2f m cell" % (obj.name, 1.0 / need, cell_m))
    return obj


def _strap(s):
    """Strap-leaf half-width: a short petiole flare, parallel sides, a
    long acute tip."""
    if s < 0.08:
        return (s / 0.08) ** 0.6
    if s < 0.62:
        return 1.0
    return max(0.0, 1.0 - ((s - 0.62) / 0.38) ** 1.4) ** 0.8


def _lanceolate(s):
    return F._ovate(s, 0.3, 1.05)


def _obovate(s):
    return F._ovate(s, 0.68, 2.6)


def _elliptic(s):
    return F._ovate(s, 0.48, 1.8)


def strap_spray(name, rnd, length=0.45, n_leaves=(8, 11), leaf_len=(0.25, 0.40), width=0.03,
                twig_r=(0.006, 0.0025), spread=(28, 60), arch=0.3, fold=0.28, from_u=0.3, uv="UVSrc"):
    """A twig with long arching strap leaves (Velvetspine: 25-40 cm x
    3 cm), laid along +Y, upper faces +Z: a card source."""
    bm = bmesh.new()
    nseg = 8
    bendx = rnd.uniform(-0.03, 0.03)
    pts = [Vector((bendx * math.sin(math.pi * i / nseg), length * i / nseg, 0.015 * math.sin(math.pi * i / nseg)))
           for i in range(nseg + 1)]
    radii = [twig_r[0] + (twig_r[1] - twig_r[0]) * i / nseg for i in range(nseg + 1)]
    F.tube(name, pts, radii, sides=6, mat_index=1, bm=bm, uv=uv, tile_m=0.05)
    n = rnd.randint(*n_leaves)
    for k in range(n + 2):
        term = k >= n                                  # two leaves continue the twig tip
        u = 1.0 if term else from_u + (1.0 - from_u) * (k + rnd.uniform(0.1, 0.9)) / n
        p, d = sample(pts, u)
        sgn = 1 if k % 2 == 0 else -1
        ang = math.radians(rnd.uniform(5, 18) if term else rnd.uniform(*spread) * (1.0 - 0.45 * u)) * sgn
        ax = Matrix.Rotation(-ang, 3, 'Z') @ d
        ax.z += rnd.uniform(0.1, 0.3)
        ax.normalize()
        L = rnd.uniform(*leaf_len) * (0.75 + 0.25 * u)
        nrm = Vector((rnd.uniform(-0.25, 0.25), rnd.uniform(-0.25, 0.25), 1.0))
        F.leaf(bm, p, ax, nrm, L, width / L * rnd.uniform(0.85, 1.15), segs=(14, 2), fold=fold,
               arch=arch * rnd.uniform(0.7, 1.3), twist=rnd.uniform(-35, 35), curl=0.0, mat_index=0, uv=uv,
               flip=rnd.random() < 0.5, profile=_strap)
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index == 1])
    return P.mesh_object(name, bm)


def rosette_spray(name, rnd, length=0.3, shoots=(3, 4), n_leaves=(11, 15), leaf_len=(0.05, 0.08),
                  width_ratio=0.58, twig_r=(0.01, 0.006), uv="UVSrc"):
    """A short twig forking into 3-4 shoots, each ending in a tight
    rosette of thick obovate leaves (Slagroot), along +Y, facing +Z."""
    bm = bmesh.new()
    main = [Vector((0.0, length * i / 6, 0.01 * math.sin(math.pi * i / 6))) for i in range(7)]
    F.tube(name, main, [twig_r[0] + (twig_r[1] - twig_r[0]) * i / 6 for i in range(7)], sides=6, mat_index=1,
           bm=bm, uv=uv, tile_m=0.05)
    ends = [(main[-1], (main[-1] - main[-2]).normalized())]
    for j in range(rnd.randint(*shoots) - 1):
        u = 0.4 + 0.5 * (j + rnd.random()) / max(1, shoots[1] - 1)
        p, d = sample(main, u)
        h = Matrix.Rotation((1 if j % 2 == 0 else -1) * math.radians(rnd.uniform(35, 60)), 3, 'Z') @ d
        L = rnd.uniform(0.07, 0.13)
        sp = [p, p + h * (L * 0.5) + Vector((0, 0, 0.008)), p + h * L + Vector((0, 0, 0.018))]
        F.tube(name, sp, [twig_r[1], twig_r[1] * 0.9, twig_r[1] * 0.8], sides=5, mat_index=1, bm=bm, uv=uv,
               tile_m=0.05)
        ends.append((sp[-1], h))
    for e, h in ends:
        n = rnd.randint(*n_leaves)
        ph = rnd.uniform(0, TAU)
        for k in range(n):
            a = ph + k * GOLDEN
            age = 1.0 - k / n                            # outer leaves are the oldest
            tilt = math.radians(28 + 52 * age + rnd.uniform(-6, 6))
            ax = Vector((math.cos(a) * math.sin(tilt), math.sin(a) * math.sin(tilt), math.cos(tilt)))
            L = rnd.uniform(*leaf_len) * (0.55 + 0.45 * age)
            F.leaf(bm, e + ax * 0.004, ax, Vector((0.0, 0.0, 1.0)), L, width_ratio * rnd.uniform(0.9, 1.1),
                   segs=(8, 3), fold=0.12, arch=0.06 * age, twist=rnd.uniform(-10, 10), curl=0.16, mat_index=0,
                   uv=uv, flip=rnd.random() < 0.5, profile=_obovate)
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index == 1])
    return P.mesh_object(name, bm)


def twig_material(name, rgb, rough=0.65, coat=None):
    m = P.flat_material(name, F.lin(rgb), rough=rough)
    if coat:
        RM.glaze(m, coat)
    return m


def end_grain(name, early, late, rings=11.0, bark=(0.07, 0.06, 0.055), weather=0.25, grey=(0.46, 0.45, 0.43),
              uv="UVCap"):
    """Broken branch-stub end: growth rings, radial drying checks, a bark
    rim, weathered grey (catalog part "wood"). Reads the cap's polar UVs
    (UVCap: x, y in stub radii)."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = uv
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uvn.outputs["UV"], sep.inputs["Vector"])
    x, y = sep.outputs["X"], sep.outputs["Y"]
    d = RM._math(nt, 'SQRT', RM._math(nt, 'ADD', RM._math(nt, 'MULTIPLY', x, x), RM._math(nt, 'MULTIPLY', y, y)))
    tc = nt.nodes.new("ShaderNodeTexCoord")
    wob = RM._noise(nt, tc, 45.0, 3.0, 0.5)
    rr = RM._madd(nt, d, rings, RM._madd(nt, wob.outputs["Fac"], 0.9, -0.45))
    sn = RM._math(nt, 'SINE', RM._math(nt, 'MULTIPLY', rr, TAU))
    late_m = RM._mr(nt, sn, 0.35, 0.95, smooth=True)
    col = RM._mix_rgb(nt, late_m, F.lin(early), F.lin(late))
    ang = RM._math(nt, 'ARCTAN2', y, x)
    ck = RM._math(nt, 'FRACT', RM._madd(nt, ang, 7.0 / TAU, RM._math(nt, 'MULTIPLY', wob.outputs["Fac"], 0.35)))
    crack = RM._math(nt, 'MULTIPLY', RM._mr(nt, RM._math(nt, 'ABSOLUTE', RM._math(nt, 'SUBTRACT', ck, 0.5)),
                                           0.465, 0.49, smooth=True),
                     RM._mr(nt, d, 0.18, 0.3, smooth=True))
    col = RM._mix_rgb(nt, crack, col, F.lin((0.05, 0.04, 0.035)))
    wn = RM._noise(nt, tc, 9.0, 3.0, 0.6)
    wfac = RM._math(nt, 'MINIMUM', RM._madd(nt, wn.outputs["Fac"], 0.5, weather - 0.25), 1.0)
    weathered = RM._mix_rgb(nt, wfac, col, F.lin(grey))
    rim = RM._mr(nt, d, 0.84, 0.95, smooth=True)
    col = RM._mix_rgb(nt, rim, weathered, F.lin(bark))
    nt.links.new(col, b.inputs["Base Color"])
    RM._set_rough(nt, b, RM._madd(nt, crack, 0.1, 0.8))
    RM._chain_normal(nt, b, RM._math(nt, 'SUBTRACT', late_m, RM._math(nt, 'MULTIPLY', crack, 2.0)), 0.3,
                     distance=0.0015)
    return m


def broken_stub(bm, trunk, u, th, length, r, rnd, bark_idx, wood_idx, tile_m, lift=0.15, cap_bm=None):
    """A self-pruned limb: a short bark-covered stub leaving the trunk at
    (u, th) with a swollen branch collar, ending in a splintered cap of
    end grain (polar UVs in layer UVCap; into cap_bm when given, so the
    cap can live in its own texture set). Returns (cap centre, axis)."""
    s0, dr, _ = surface_at(trunk, u, th, -r * 0.8)
    axis = (dr + Z * lift + _perp(dr, rnd) * 0.15).normalized()
    s1, _, _ = surface_at(trunk, u, th)
    reach = (s1 - s0).length + length
    n = 5
    pts = [s0 + axis * (reach * i / n) for i in range(n + 1)]
    radii = [r * (1.35 if i <= 1 else 1.12 if i == 2 else 1.0) for i in range(n + 1)]
    seam = rnd.uniform(0, TAU)
    F.tube("stub", pts, radii, sides=8, mat_index=bark_idx, bm=bm, tile_m=tile_m, cap_tip=False, seam_angle=seam)
    fr = F._frames(pts)[-1]
    t, nrm, bn = fr
    bm = cap_bm if cap_bm is not None else bm
    uvc = bm.loops.layers.uv.get("UVCap") or bm.loops.layers.uv.new("UVCap")
    uvs = bm.loops.layers.uv.get("UVSrc") or bm.loops.layers.uv.new("UVSrc")
    c = pts[-1]
    rim, inner, iuv, ruv = [], [], [], []
    for s in range(8):
        a = TAU * s / 8 + seam
        dv = nrm * math.cos(a) + bn * math.sin(a)
        rim.append(bm.verts.new(c + dv * r))
        ruv.append((math.cos(a), math.sin(a)))
        k = rnd.uniform(0.4, 0.75)
        inner.append(bm.verts.new(c + dv * (r * k) + t * (r * rnd.uniform(-0.4, 1.5))))
        iuv.append((math.cos(a) * k, math.sin(a) * k))
    ctr = bm.verts.new(c + t * (r * rnd.uniform(-0.1, 0.5)))
    for s in range(8):
        q = (s + 1) % 8
        for vs, uvv in (((rim[s], rim[q], inner[q], inner[s]), (ruv[s], ruv[q], iuv[q], iuv[s])),
                        ((inner[s], inner[q], ctr), (iuv[s], iuv[q], (0.0, 0.0)))):
            f = bm.faces.new(vs)
            f.material_index = wood_idx
            f.smooth = True
            for lp, uvv2 in zip(f.loops, uvv):
                lp[uvc].uv = uvv2
                lp[uvs].uv = uvv2
    return c, axis


def resin_run(bm, trunk, u0, th, length, r0, rnd, mat_index, drops=True, nx=4):
    """One resin weep: a flat, domed ribbon of resin creeping down the
    bark from (u0, th), conforming to the real surface (flare and ribs
    included), wandering a little sideways, thinning as it runs, swelling
    where successive weeps pooled (1-3 beads) and ending in a rounded drop
    (catalog: runs 5-40 cm, beads 3-10 mm). r0 = half-width at the top;
    it stands ~0.7 r0 proud at its crown, as cured resin does."""
    axis_at(trunk, 0.0)
    total = trunk._cum[-1]
    n = max(6, int(length / 0.012))
    ph, fq = rnd.uniform(0, TAU), rnd.uniform(0.6, 1.6)
    bumps = [rnd.uniform(0.2, 0.8) for _ in range(rnd.randint(0, 2))]
    uvs = bm.loops.layers.uv.get("UVSrc") or bm.loops.layers.uv.new("UVSrc")
    rows = []
    for k in range(n + 1):
        f = k / n
        u = max(0.0, u0 - f * length / total)
        rad = max(radius_at(trunk, axis_at(trunk, u)[4]), 0.02)
        wob = 0.004 / rad * math.sin(fq * f * math.pi + ph)
        w = r0 * (1.25 - 0.5 * f) * (1.0 + sum(0.45 * math.exp(-((f - c) / 0.07) ** 2) for c in bumps))
        w *= min(1.0, 0.35 + f * 12.0)                              # rounded top
        if drops:
            w *= 1.0 + 0.5 * math.exp(-((f - 0.93) / 0.04) ** 2)    # the hanging drop
        if f > 0.97:
            w *= max(0.05, (1.0 - f) / 0.03) ** 0.5                 # closes round
        h = w * 0.7
        row = []
        for i in range(nx + 1):
            a = 2.0 * i / nx - 1.0
            p, _, _ = surface_at(trunk, u, th + wob + a * w / rad, h * math.sqrt(max(0.0, 1.0 - a * a)) - 0.0006)
            row.append(bm.verts.new(p))
        rows.append(row)
    for k in range(n):
        for i in range(nx):
            f = bm.faces.new((rows[k][i], rows[k + 1][i], rows[k + 1][i + 1], rows[k][i + 1]))
            f.material_index = mat_index
            f.smooth = True
            for lp, uvv in zip(f.loops, ((i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k))):
                lp[uvs].uv = (uvv[0] / nx, uvv[1] / n * length * 4.0)
    return rows[0][nx // 2].co.copy()


def resin_bleed(bm, trunk, u, th, w, h, thick, rnd, mat_index, nx=7, ny=9):
    """A resin bleed patch over a bark wound: a grid conforming to the
    trunk surface, domed `thick` metres proud at its centre, w x h."""
    total = trunk._cum[-1]
    uvs = bm.loops.layers.uv.get("UVSrc") or bm.loops.layers.uv.new("UVSrc")
    grid = []
    rad = max(radius_at(trunk, axis_at(trunk, u)[4]), 0.03)
    for j in range(ny + 1):
        row = []
        for i in range(nx + 1):
            a, b = 2 * i / nx - 1, 2 * j / ny - 1
            dome = max(0.0, 1.0 - (a * a + b * b)) ** 0.6
            jig = 1.0 + 0.25 * math.sin(3.1 * a + 1.7 * b + rnd.random())
            p, _, _ = surface_at(trunk, u + b * 0.5 * h / total, th + a * 0.5 * w / rad, thick * dome * jig - 0.001)
            row.append(bm.verts.new(p))
        grid.append(row)
    for j in range(ny):
        for i in range(nx):
            f = bm.faces.new((grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]))
            f.material_index = mat_index
            f.smooth = True
            for lp, uvv in zip(f.loops, ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))):
                lp[uvs].uv = (uvv[0] / nx, uvv[1] / ny)


def spine_cluster(bm, base, out, rnd, n, length=(0.02, 0.06), r_base=(0.0009, 0.0015), splay=38.0, mat_index=0):
    """Opal needles fanning from one point (Velvetspine): 3-sided cones,
    open at the base (it is buried in the groove)."""
    uvs = bm.loops.layers.uv.get("UVSrc") or bm.loops.layers.uv.new("UVSrc")
    for k in range(n):
        d = (out + _perp(out, rnd) * math.tan(math.radians(rnd.uniform(0, splay)))).normalized()
        L = rnd.uniform(*length)
        rb = rnd.uniform(*r_base)
        e1 = _perp(d, rnd, 0.0)
        e2 = d.cross(e1).normalized()
        b0 = base - d * 0.003
        ring = [bm.verts.new(b0 + (e1 * math.cos(TAU * s / 3) + e2 * math.sin(TAU * s / 3)) * rb) for s in range(3)]
        tip = bm.verts.new(b0 + d * L)
        for s in range(3):
            f = bm.faces.new((ring[s], ring[(s + 1) % 3], tip))
            f.material_index = mat_index
            f.smooth = True
            for lp, uvv in zip(f.loops, ((s / 3, 0.0), ((s + 1) / 3, 0.0), ((s + 0.5) / 3, 1.0))):
                lp[uvs].uv = uvv


def card_points2(branches, rnd, per=(2, 3), from_u=0.35, tips=True):
    """card_points, plus one card at the very tip of each leafy branch."""
    out = card_points(branches, rnd, per=per, from_u=from_u)
    if tips:
        for b in branches:
            if b.leafy:
                out.append((b.pts[-1], (b.pts[-1] - b.pts[-2]).normalized()))
    return out


def crown_center(pts, frac=0.4):
    a = Vector((min(p.x for p, _ in pts), min(p.y for p, _ in pts), min(p.z for p, _ in pts)))
    b = Vector((max(p.x for p, _ in pts), max(p.y for p, _ in pts), max(p.z for p, _ in pts)))
    c = (a + b) / 2
    c.z = a.z + frac * (b.z - a.z)
    return c


def bark_set(job, species=None, scan=None, tint=None, tile=1.0, strength=0.35, key="", rough=(0.6, 0.85),
             gloss_stop="S1", sparkle=None):
    """The tiling "Bark" set: rm.native_bark(species) over a scanned
    relief (the felled logs' material) or, with tint, the scan itself
    re-dyed (Smokebark). Returns (record, material)."""
    maps = job.src(scan)
    if species:
        m = F.native_bark_relief(species, maps, strength=strength, scan_tile=1.0, uv="UVSrc", key=key)
    else:
        m = F.scan_dyed("Bark_" + job.mesh, maps, tint, tile_m=1.0, uv="UVSrc", rough=rough)
        if sparkle:
            RM.sparkle(m, **sparkle)
        F.gloss(m, gloss_stop)
    return F.bake_tile(job, m, "Bark", circ_m=tile, len_m=tile, res=job.tex_res)


def leaf_set(job, sprays, cell_m):
    for s in sprays:
        fit_spray(s, cell_m, job)
    return F.bake_cards(job, sprays, slot="Leaf", res=job.tex_res, cell_m=cell_m)


def leaf_mat(job, name, seed=1.0):
    lp = job.part("leaf")
    return F.leaf_glass(name, lp["tint"], cell_m=(0.004, 0.012), seed=seed,
                        coat=FC.GLOSS[lp.get("gloss", "S2")]["coat"])


def finish_tree(job, bm, mats, center, leaf_index, trunk, clear_z, flare_r, slots, closeups, extra_objs=(),
                bend=0.55):
    """Shared tail: bmesh -> object with `mats`, extra objects joined in,
    scaled to the catalog height, crown normals bent, trunk-only
    collision tube up to clear_z, close-up boxes resolved after scaling.
    closeups: [(suffix, fn(scale) -> (min, max), view)]."""
    obj = P.mesh_object(job.mesh, bm)
    for m in mats:
        obj.data.materials.append(m)
    if extra_objs:
        for o in extra_objs:
            for ul in o.data.uv_layers:
                if ul.name != "UVSrc" and "UVSrc" not in o.data.uv_layers:
                    ul.name = "UVSrc"
        obj = P.join([obj] + list(extra_objs), job.mesh)
        if not job.preview_only:
            for ul in list(obj.data.uv_layers):
                if ul.name != "UVSrc":
                    obj.data.uv_layers.remove(ul)
    lo, hi = P.bounds([obj])
    s = job.height_m / max(hi.z - lo.z, 1e-3)
    if abs(s - 1.0) > 0.02:
        job.note("scaled the grown tree x%.3f to the catalog height" % s)
        obj.data.transform(Matrix.Scale(s, 4))
    else:
        s = 1.0
    if leaf_index is not None:
        F.bend_normals(obj, Vector(center) * s, amount=bend, mat_index=leaf_index)
    job.check_tris(obj)
    col = None
    if trunk is not None and job.collision in ("hull", "box"):
        cpts = [p * s for p in trunk.pts if p.z <= clear_z] or [trunk.pts[0] * s, trunk.pts[1] * s]
        crad = [trunk.radii[i] * s * 1.05 for i in range(len(cpts))]
        crad[0] = flare_r * s
        col = [F.tube("TrunkCollision", cpts, crad, sides=10, cap_tip=True)]
    cl = [(suf, fn(s), v) for suf, fn, v in closeups]
    return F.Output(obj, slots, collision_from=col, extra={"closeups": cl})


def leaf_focus(pts, s, pick, half=(0.5, 0.5, 0.4)):
    p = pick(pts) * s
    h = Vector(half)
    return (p - h, p + h)


def u_of_z(trunk, z):
    """Length-fraction of the trunk axis at height z (child() and
    surface_at() take length fractions)."""
    axis_at(trunk, 0.0)
    pts, cum = trunk.pts, trunk._cum
    for i in range(len(pts) - 1):
        if pts[i + 1].z >= z:
            f = (z - pts[i].z) / max(pts[i + 1].z - pts[i].z, 1e-9)
            return max(0.0, (cum[i] + f * (cum[i + 1] - cum[i])) / cum[-1])
    return 1.0


def clamp_radius(b, rmax):
    if b.radii[0] > rmax:
        k = rmax / b.radii[0]
        b.radii = [r * k for r in b.radii]
    return b


def detail_set(job, det_bm, mats, res=1024):
    """Bake the small non-bark, non-leaf parts (stub end grain, resin,
    spines) into the "Detail" set. Returns (record, object)."""
    obj = P.mesh_object(job.mesh + "_Detail", det_bm)
    for m in mats:
        obj.data.materials.append(m)
    rec = F.bake(job, obj, "Detail", res=res, uv="smart", ao="geo")
    return rec, obj


def bark_closeup(p, dr, half=(0.45, 0.45, 0.55)):
    """A close-up box around a bark point, viewed square-on from outside."""
    h = Vector(half)

    def fn(s):
        c = p * s
        return (c - h, c + h)
    return fn, (dr.x, dr.y, 0.12)


# ─── Smokebark (PLT_SmokebarkTree) ───────────────────────────────────
# The lumber tree, the commonest tree in play: a tall straight bole
# clear of branches to ~5 m, short level limbs in a phyllotactic spiral
# making a narrow oval crown, drooping sprays of narrow lanceolate glass
# leaves; smoke-grey furrowed bark (bark_willow_02 re-dyed), amber resin
# weeping from broken branch stubs and bark wounds.

SMOKEBARK = {
    "A": dict(r0=0.225, flare_r=0.34, flare_h=0.95, lean_deg=1.0, H=9.55, crown=(5.0, 9.3),
              n_limbs=(26, 30), limb_len=2.1, limb_ratio=(0.3, 0.42), limb_rmax=0.07, sec=(6, 9),
              sec_len=(0.5, 1.0), dead=(2, 3), stubs=(4, 6), stub_zone=(1.2, 4.6), wounds=(2, 3),
              card=0.62, cards=(4, 6), sides=(22, 9, 6, 4), spray=(0.45, (18, 26)), tile=1.3, clear=4.2,
              cell=0.6, tops=(4, 5), limb_cards=(2, 3)),
    # sapling: finger-thick whip, a loose spiral of short drooping shoots
    "S": dict(r0=0.0115, flare_r=0.018, flare_h=0.1, lean_deg=2.5, H=2.42, crown=(0.7, 2.25),
              n_limbs=(13, 15), limb_len=0.62, limb_ratio=(0.42, 0.55), limb_rmax=0.006, sec=(0, 0),
              sec_len=(0, 0), dead=(0, 0), stubs=(0, 0), stub_zone=(0, 0), wounds=(0, 0),
              card=0.42, cards=(3, 4), sides=(8, 5, 4, 4), spray=(0.34, (16, 22)), tile=1.3, clear=0.0,
              cell=0.42, tops=(3, 3), limb_cards=(0, 0)),
}


def smokebark_sprays(job, rnd, n, length, nl):
    """Narrow lanceolate LEAF_GLASS leaves 8-12 cm in drooping sprays."""
    leaf = leaf_mat(job, "SmokebarkLeaf", seed=4.0)
    twig = twig_material("SmokeTwig", (0.21, 0.205, 0.2), rough=0.72)
    out = []
    for i in range(n):
        s = F.leaf_spray("Spray%d" % i, rnd, length=length, n_leaves=nl, leaf_len=(0.08, 0.12), width_ratio=0.22,
                         twig_r=(0.0028, 0.001), droop=0.07, spread_deg=(28, 52), petiole=(0.006, 0.012),
                         profile=_lanceolate, fold=0.22, arch=0.24)
        s.data.materials.append(leaf)
        s.data.materials.append(twig)
        out.append(s)
    return out


@builds("PLT_SmokebarkTree")
def smokebark(job):
    rnd = job.rnd
    key = (job.variant or {}).get("key", "A")
    sp = SMOKEBARK.get(key, SMOKEBARK["A"])
    big = key == "A"
    bp = job.part("bark")
    bark_rec, bark_m = bark_set(job, scan="pht:bark_willow_02", tint=bp["tint"], tile=sp["tile"],
                                rough=tuple(bp.get("rough", (0.6, 0.85))), gloss_stop="S1",
                                sparkle={"cell_m": 0.0016, "density": 0.03, "gloss": 0.35, "strength": 0.15})
    sprays = smokebark_sprays(job, rnd, 4, sp["spray"][0], sp["spray"][1])
    leaf_rec, leaf_m, cells = leaf_set(job, sprays, sp["cell"])
    # ── skeleton
    H = sp["H"]
    sides = sp["sides"]
    trunk = make_trunk(rnd, H, sp["r0"], sp["flare_r"], sp["flare_h"], lean_deg=sp["lean_deg"], taper=0.8,
                       power=1.0, sides=sides[0], r_tip=0.006 if big else 0.002, lobe_amp=0.5)
    z0, z1 = sp["crown"]
    nl = rnd.randint(*sp["n_limbs"])
    az = rnd.uniform(0, TAU)
    limbs = []
    for k in range(nl):
        z = z0 + (z1 - z0) * (k + rnd.uniform(0.15, 0.85)) / nl
        q = (z - z0) / (z1 - z0)
        az += GOLDEN + rnd.uniform(-0.25, 0.25)
        L = sp["limb_len"] * math.sqrt(max(0.05, 1.0 - ((q - 0.38) / 0.64) ** 2)) * rnd.uniform(0.85, 1.12)
        out = Vector((math.cos(az), math.sin(az), 0.0))
        lb = child(trunk, u_of_z(trunk, z), rnd, L, 84 - 30 * q + rnd.uniform(-5, 5), rnd.uniform(*sp["limb_ratio"]),
                   12 if big else 5, 1, sides[1], up=0.06, wander=0.04, droop=0.22 if big else 0.3, outward=out,
                   tip_frac=0.1, leafy=not big)
        clamp_radius(lb, sp["limb_rmax"] * (0.6 + 0.4 * L / sp["limb_len"]))
        lb.seam = rnd.uniform(0, TAU)
        limbs.append(lb)
        thin_above(trunk, z, 0.985)
    secs = []
    for lb in limbs if big else []:
        ns = rnd.randint(*sp["sec"])
        for j in range(ns):
            u = 0.25 + 0.7 * (j + rnd.uniform(0.2, 0.8)) / ns
            p, d = sample(lb.pts, u)
            side = d.cross(Z)
            side = side.normalized() if side.length > 1e-4 else _perp(d, rnd)
            side *= 1 if j % 2 == 0 else -1
            o = side + Z * rnd.uniform(-0.35, 0.1) + d * 0.3
            sb = child(lb, u, rnd, rnd.uniform(*sp["sec_len"]) * (1.1 - 0.5 * u), rnd.uniform(45, 70), 0.55, 5, 2,
                       sides[2], up=0.0, wander=0.06, droop=0.45, outward=o, leafy=True, tip_frac=0.25)
            sb.seam = rnd.uniform(0, TAU)
            secs.append(sb)
    tops = []
    for j in range(rnd.randint(*sp["tops"])):
        tb = child(trunk, rnd.uniform(0.9, 0.98), rnd, rnd.uniform(0.35, 0.7) * (1.0 if big else 0.4),
                   rnd.uniform(20, 42), 0.6, 4, 2, sides[2], up=0.3, wander=0.06, droop=0.1, leafy=True, tip_frac=0.3)
        tb.seam = rnd.uniform(0, TAU)
        tops.append(tb)
    dead = []
    for j in range(rnd.randint(*sp["dead"])):
        z = rnd.uniform(z0 - 1.0, z0 - 0.15)
        db = child(trunk, u_of_z(trunk, z), rnd, rnd.uniform(0.35, 0.9), rnd.uniform(70, 100), 0.18, 4, 1, 5,
                   up=0.0, wander=0.08, droop=0.4, tip_frac=0.35)
        clamp_radius(db, 0.028)
        db.seam = rnd.uniform(0, TAU)
        dead.append(db)
    branches = [trunk] + limbs + secs + tops + dead
    # ── cards: a spray on every secondary (limbs on the sapling) and the top
    leafy = secs + tops if big else limbs + tops
    pts = card_points2(leafy, rnd, per=sp["cards"], from_u=0.3)
    if big:
        for lb in limbs:
            pts.append((lb.pts[-1], (lb.pts[-1] - lb.pts[-2]).normalized()))
            for j in range(rnd.randint(*sp["limb_cards"])):
                pts.append(sample(lb.pts, rnd.uniform(0.45, 0.95)))
    center = crown_center(pts, 0.45)
    bm = bmesh.new()
    sweep(bm, branches, 0, sp["tile"])
    rnd.shuffle(pts)
    cut = int(len(pts) * 0.6)
    place_cards2(bm, cells, pts[:cut], sp["card"], rnd, 1, center, lift=0.0, hang=0.85, spread_deg=30.0,
                 sky=0.35, outw=0.8, roll_deg=50.0)
    place_cards2(bm, cells, pts[cut:], sp["card"], rnd, 1, center, lift=0.1, hang=0.3, spread_deg=35.0,
                 sky=0.6, outw=0.6, roll_deg=60.0)
    # ── detail: broken branch stubs with end grain, resin weeps and bleeds
    mats = [bark_m, leaf_m]
    slots = [bark_rec, leaf_rec]
    extra, closeups = [], []
    if big:
        det = bmesh.new()
        wood_m = end_grain("SmokebarkEndGrain", (0.46, 0.42, 0.37), (0.31, 0.28, 0.24), rings=12.0,
                           bark=(0.09, 0.088, 0.085), weather=0.55, grey=(0.36, 0.355, 0.345))
        resin_m = RM.resin("SmokebarkResin", tint=(0.62, 0.36, 0.09))
        axis_at(trunk, 0.0)
        total = trunk._cum[-1]
        sources = []
        for j in range(rnd.randint(*sp["stubs"])):
            z = rnd.uniform(*sp["stub_zone"])
            th = rnd.uniform(0, TAU)
            r = rnd.uniform(0.028, 0.055)
            u = u_of_z(trunk, z)
            broken_stub(bm, trunk, u, th, rnd.uniform(0.04, 0.16), r, rnd, 0, 0, sp["tile"], lift=rnd.uniform(0.0, 0.3),
                        cap_bm=det)
            if j == 0 or rnd.random() < 0.6:
                sources.append((u - (r * 1.5) / total, th, r))
        for j in range(rnd.randint(*sp["wounds"])):
            z = rnd.uniform(0.7, 3.6)
            th = rnd.uniform(0, TAU)
            w, h = rnd.uniform(0.04, 0.09), rnd.uniform(0.07, 0.16)
            u = u_of_z(trunk, z)
            resin_bleed(det, trunk, u, th, w, h, rnd.uniform(0.004, 0.008), rnd, 1)
            sources.append((u - 0.45 * h / total, th, w * 0.5))
        for u, th, wdt in sources:
            rad = max(radius_at(trunk, axis_at(trunk, u)[4]), 0.05)
            for k in range(rnd.randint(1, 3)):
                resin_run(det, trunk, u, th + rnd.uniform(-1, 1) * 0.7 * wdt / rad, rnd.uniform(0.05, 0.3),
                          rnd.uniform(0.004, 0.008), rnd, 1)
        det_rec, det_obj = detail_set(job, det, [wood_m, resin_m], res=1024)
        slots.append(det_rec)
        extra.append(det_obj)
        u, th, _ = sources[0]
        p, dr, _ = surface_at(trunk, u, th)
        fn, v = bark_closeup(p - Vector((0, 0, 0.12)), dr)
        closeups.append(("_bark", fn, v))
    else:
        p, dr, _ = surface_at(trunk, 0.25, 0.0)
        fn, v = bark_closeup(p, dr, half=(0.25, 0.25, 0.3))
        closeups.append(("_bark", fn, v))
    front = min(pts, key=lambda pd: pd[0].y - 0.3 * pd[0].z)[0]
    hl = Vector((0.6, 0.6, 0.5)) if big else Vector((0.35, 0.35, 0.3))
    closeups.append(("_leaf", lambda s, c=front, h=hl: (c * s - h, c * s + h), (0.2, -1.0, 0.15)))
    return finish_tree(job, bm, mats, center, 1, trunk, sp["clear"], sp["flare_r"], slots, closeups,
                       extra_objs=extra)


# ─── Velvetspine (TRE_VELVETSPINE) ───────────────────────────────────
# A tall slim column: a bole of 12 rounded vertical ribs (fluted, the
# ribs drifting a few degrees round the trunk with height), few short
# ascending branches, a high narrow crown of arching strap leaves in the
# top third. Pale opal needle clusters sit deep in every groove, so the
# ribs look soft from 3 m and dangerous from 1 m.

VELVETSPINE = {
    "A": dict(r0=0.2, flare_r=0.29, flare_h=0.8, lean_deg=1.5, H=7.3, ribs=(12, 0.09, 0.035, 0.6),
              n_br=(6, 8), br_z=(4.9, 6.8), br_len=(0.9, 1.6), br_angle=(26, 50), twigs=(3, 5),
              twig_len=(0.35, 0.65), card=0.95, cards=(2, 3), cell=0.95, spine_step=0.24, spines=(5, 12),
              spine_z=(0.25, 6.4), stubs=(2, 3), stub_zone=(1.4, 4.2), tile=1.0, sides=72, clear=4.5, tops=(4, 5)),
}


def velvet_sprays(job, rnd, n=4, cell=0.95):
    leaf = leaf_mat(job, "VelvetspineLeaf", seed=7.0)
    twig = twig_material("VelvetTwig", (0.30, 0.22, 0.19), rough=0.75)
    out = []
    for i in range(n):
        s = strap_spray("Spray%d" % i, rnd, length=rnd.uniform(0.4, 0.5), n_leaves=(8, 11), leaf_len=(0.25, 0.40),
                        width=0.03, spread=(28, 62), arch=0.32, fold=0.3)
        s.data.materials.append(leaf)
        s.data.materials.append(twig)
        out.append(s)
    return out


@builds("TRE_VELVETSPINE")
def velvetspine(job):
    rnd = job.rnd
    sp = VELVETSPINE["A"]
    bp = job.part("bark")
    rkey, rstr, rtile = bp["relief"]
    bark_rec, bark_m = bark_set(job, species="velvetspine", scan=rkey, tile=rtile, strength=rstr, key="A")
    sprays = velvet_sprays(job, rnd, 4, sp["cell"])
    leaf_rec, leaf_m, cells = leaf_set(job, sprays, sp["cell"])
    H = sp["H"]
    trunk = make_trunk(rnd, H, sp["r0"], sp["flare_r"], sp["flare_h"], lean_deg=sp["lean_deg"], taper=0.55,
                       power=1.35, step=0.18, sides=sp["sides"], r_tip=0.03, ribs=sp["ribs"], lobe_amp=0.4)
    trunk.leafy = False
    brs, twigs = [], []
    nb = rnd.randint(*sp["n_br"])
    az = rnd.uniform(0, TAU)
    for k in range(nb):
        z = sp["br_z"][0] + (sp["br_z"][1] - sp["br_z"][0]) * (k + rnd.uniform(0.15, 0.85)) / nb
        az += GOLDEN + rnd.uniform(-0.3, 0.3)
        q = (z - sp["br_z"][0]) / (sp["br_z"][1] - sp["br_z"][0])
        L = rnd.uniform(*sp["br_len"]) * (1.1 - 0.4 * q)
        b = child(trunk, u_of_z(trunk, z), rnd, L, rnd.uniform(*sp["br_angle"]) + 10 * (1 - q), 0.32, 8, 1, 10,
                  up=0.3, wander=0.05, droop=0.06, outward=Vector((math.cos(az), math.sin(az), 0.0)), tip_frac=0.2,
                  leafy=True)
        clamp_radius(b, 0.055)
        b.seam = rnd.uniform(0, TAU)
        brs.append(b)
        thin_above(trunk, z, 0.97)
        for j in range(rnd.randint(*sp["twigs"])):
            u = 0.45 + 0.5 * (j + rnd.random()) / sp["twigs"][1]
            t = child(b, u, rnd, rnd.uniform(*sp["twig_len"]), rnd.uniform(30, 58), 0.5, 3, 2, 5, up=0.25,
                      wander=0.07, droop=0.2, leafy=True, tip_frac=0.4)
            t.seam = rnd.uniform(0, TAU)
            twigs.append(t)
    for j in range(rnd.randint(*sp["tops"])):
        t = child(trunk, rnd.uniform(0.93, 0.99), rnd, rnd.uniform(0.3, 0.6), rnd.uniform(10, 40), 0.5, 3, 2, 5,
                  up=0.3, wander=0.07, droop=0.1, leafy=True, tip_frac=0.4)
        t.seam = rnd.uniform(0, TAU)
        twigs.append(t)
    branches = [trunk] + brs + twigs
    pts = card_points2(brs + twigs, rnd, per=sp["cards"], from_u=0.45)
    pts.append((trunk.pts[-1], (trunk.pts[-1] - trunk.pts[-2]).normalized()))
    center = crown_center(pts, 0.4)
    bm = bmesh.new()
    sweep(bm, branches, 0, sp["tile"])
    place_cards2(bm, cells, pts, sp["card"], rnd, 1, center, lift=0.4, hang=0.0, spread_deg=30.0, sky=0.5,
                 outw=0.75, roll_deg=55.0, back=0.05)
    # ── detail: opal needle clusters in the grooves, broken stubs
    det = bmesh.new()
    nrib = sp["ribs"][0]
    first = None
    for k in range(nrib):
        z = sp["spine_z"][0] + rnd.uniform(0.0, sp["spine_step"])
        while z < sp["spine_z"][1]:
            u = u_of_z(trunk, z)
            th = trunk.groove(k, z) + rnd.uniform(-0.03, 0.03)
            p, dr, t = surface_at(trunk, u, th, -0.002)
            out = (dr + Z * rnd.uniform(-0.25, 0.35)).normalized()
            spine_cluster(det, p, out, rnd, rnd.randint(*sp["spines"]), mat_index=1)
            if first is None and z > 1.2:
                first = (p, dr)
            z += sp["spine_step"] * rnd.uniform(0.75, 1.25)
    wood = FC.SPECIES["TRE_VELVETSPINE"]
    early, late = RM._WOODS["velvetspine"][0], RM._WOODS["velvetspine"][1]
    wood_m = end_grain("VelvetEndGrain", early, late, rings=9.0, bark=(0.2, 0.14, 0.12), weather=0.35,
                       grey=(0.4, 0.36, 0.35))
    sp_part = job.part("spines")
    spine_m = RM.opal("VelvetSpine", sp_part["tint"], rough=0.3, coat=FC.GLOSS[sp_part["gloss"]]["coat"],
                      sparkle_m=0.0)
    for j in range(rnd.randint(*sp["stubs"])):
        z = rnd.uniform(*sp["stub_zone"])
        th = trunk.groove(rnd.randrange(nrib), z) + math.pi / nrib     # on a rib crest
        broken_stub(bm, trunk, u_of_z(trunk, z), th, rnd.uniform(0.03, 0.12), rnd.uniform(0.022, 0.04), rnd, 0, 0,
                    sp["tile"], lift=rnd.uniform(0.1, 0.4), cap_bm=det)
    det_rec, det_obj = detail_set(job, det, [wood_m, spine_m], res=1024)
    _ = wood
    p, dr = first
    closeups = [("_spines", (lambda s, c=p: (c * s - Vector((0.28, 0.28, 0.3)), c * s + Vector((0.28, 0.28, 0.3)))),
                 (dr.x, dr.y, 0.15)),
                ("_bark", (lambda s, c=p: (c * s - Vector((0.6, 0.6, 1.0)), c * s + Vector((0.6, 0.6, 0.6)))),
                 (dr.x, dr.y, 0.1))]
    front = min(pts, key=lambda pd: pd[0].y - 0.3 * pd[0].z)[0]
    closeups.append(("_leaf", lambda s, c=front: (c * s - Vector((0.8, 0.8, 0.7)), c * s + Vector((0.8, 0.8, 0.7))),
                     (0.2, -1.0, 0.1)))
    return finish_tree(job, bm, [bark_m, leaf_m], center, 1, trunk, sp["clear"], sp["flare_r"],
                       [bark_rec, leaf_rec, det_rec], closeups, extra_objs=[det_obj])


# ─── Asterbark (TRE_ASTERBARK) ───────────────────────────────────────
# A stout wind-shaped hardwood of the magnetic ridges: a massive short
# bole splitting at ~2 m into 3-4 heavy twisting limbs, an irregular
# sparse crown of separate leaf clumps (sky between them) pushed
# downwind (+X), shorter on the windward side. Small stiff elliptic
# leaves, dense on short shoots. Bark: rm.native_bark('asterbark') (the
# log's material: fissured black-brown, specular haematite stars) over
# scanned japanese_hackberry_bark relief.

ASTERBARK = {
    "A": dict(r0=0.275, flare_r=0.43, flare_h=1.0, lean_deg=4.0, fork_z=2.0, clumps=(15, 18), per_clump=(4, 7),
              env_c=(0.85, 0.0, 6.0), env_r=(3.05, 2.7, 2.3), windward=0.62, exp=2.1, first_k=(3, 4),
              card=0.5, cell=0.45, cards=(2, 3), twigs=(2, 4), tile=1.0, clear=2.0, stubs=(1, 2)),
}


def aster_sprays(job, rnd, n=4):
    leaf = leaf_mat(job, "AsterbarkLeaf", seed=11.0)
    twig = twig_material("AsterTwig", (0.12, 0.085, 0.075), rough=0.6)
    out = []
    for i in range(n):
        s = F.leaf_spray("Spray%d" % i, rnd, length=rnd.uniform(0.28, 0.36), n_leaves=(18, 26), leaf_len=(0.04, 0.07),
                         width_ratio=0.5, twig_r=(0.003, 0.0014), droop=0.0, spread_deg=(40, 72),
                         petiole=(0.004, 0.008), profile=_elliptic, fold=0.08, arch=0.04, z_jitter=0.008)
        s.data.materials.append(leaf)
        s.data.materials.append(twig)
        out.append(s)
    return out


def envelope_tips(rnd, n_clumps, per_clump, c, r, windward=1.0, spread=0.35, zmin=-0.35):
    """Leaf-clump tips on a crown envelope (ellipsoid centre c, radii r):
    clump centres on its outer shell, upper part mostly, the windward
    (-X) side squashed by `windward`; tips gaussian around each centre."""
    c = Vector(c)
    tips, centres = [], []
    for k in range(n_clumps):
        for _ in range(40):
            v = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, 1)))
            if v.length < 1e-3:
                continue
            v.normalize()
            if v.z >= zmin:
                break
        v *= rnd.uniform(0.72, 1.0)
        p = Vector((v.x * r[0] * (windward if v.x < 0 else 1.0), v.y * r[1], v.z * r[2])) + c
        if any((p - q).length < 0.9 for q in centres):
            p += Vector((rnd.uniform(-0.4, 0.4), rnd.uniform(-0.4, 0.4), rnd.uniform(-0.2, 0.3)))
        centres.append(p)
        for j in range(rnd.randint(*per_clump)):
            tips.append(p + Vector((rnd.gauss(0, spread), rnd.gauss(0, spread), rnd.gauss(0, spread * 0.6))))
    return tips, centres


@builds("TRE_ASTERBARK")
def asterbark(job):
    rnd = job.rnd
    sp = ASTERBARK["A"]
    bp = job.part("bark")
    rkey, rstr, rtile = bp["relief"]
    bark_rec, bark_m = bark_set(job, species="asterbark", scan=rkey, tile=rtile, strength=rstr, key="A")
    sprays = aster_sprays(job, rnd, 4)
    leaf_rec, leaf_m, cells = leaf_set(job, sprays, sp["cell"])
    fz = sp["fork_z"]
    trunk = make_trunk(rnd, fz + 0.35, sp["r0"], sp["flare_r"], sp["flare_h"], lean_deg=sp["lean_deg"],
                       lean_az=0.0, taper=0.12, power=1.0, step=0.2, sides=20, r_tip=0.1, lobe_amp=0.7)
    tips, centres = envelope_tips(rnd, rnd.randint(*sp["clumps"]), sp["per_clump"], sp["env_c"], sp["env_r"],
                                  windward=sp["windward"])
    u_f = u_of_z(trunk, fz)
    p0, d0 = sample(trunk.pts, u_f)
    r_f = radius_at(trunk, axis_at(trunk, u_f)[4])
    r_tip = r_f * 0.95 / len(tips) ** (1.0 / sp["exp"])
    crown = cluster_branches(rnd, p0, d0, tips, r_tip, exp=sp["exp"], first_k=rnd.randint(*sp["first_k"]),
                             seg=0.45, bow=0.45, wiggle=0.09, tip_r=0.4)
    twigs = twigs_at(rnd, crown, n=sp["twigs"], length=(0.3, 0.55), r=(0.012, 0.004), up=0.45, droop=0.1,
                     spread=(25, 60), from_u=0.7)
    branches = [trunk] + crown + twigs
    pts = card_points2(twigs, rnd, per=sp["cards"], from_u=0.3)
    center = crown_center(pts, 0.45)
    bm = bmesh.new()
    sweep(bm, branches, 0, sp["tile"])
    place_cards2(bm, cells, pts, sp["card"], rnd, 1, center, lift=0.45, hang=0.0, spread_deg=35.0, sky=0.75,
                 outw=0.5, roll_deg=60.0)
    det = bmesh.new()
    early, late = RM._WOODS["asterbark"][0], RM._WOODS["asterbark"][1]
    wood_m = end_grain("AsterEndGrain", early, late, rings=14.0, bark=(0.07, 0.05, 0.045), weather=0.3,
                       grey=(0.33, 0.3, 0.29))
    stub_at = None
    for j in range(rnd.randint(*sp["stubs"])):
        z = rnd.uniform(1.1, fz - 0.15)
        th = rnd.uniform(0, TAU)
        c, ax = broken_stub(bm, trunk, u_of_z(trunk, z), th, rnd.uniform(0.06, 0.2), rnd.uniform(0.05, 0.08), rnd,
                            0, 0, sp["tile"], lift=rnd.uniform(0.1, 0.5), cap_bm=det)
        stub_at = stub_at or (c, ax)
    det_rec, det_obj = detail_set(job, det, [wood_m], res=512)
    p, dr, _ = surface_at(trunk, u_of_z(trunk, 1.1), math.atan2(-1.0, 0.0))
    fn, v = bark_closeup(p, dr, half=(0.5, 0.5, 0.6))
    closeups = [("_bark", fn, v)]
    front = min(pts, key=lambda pd: pd[0].y - 0.2 * pd[0].z)[0]
    closeups.append(("_leaf", lambda s, c=front: (c * s - Vector((0.6, 0.6, 0.5)), c * s + Vector((0.6, 0.6, 0.5))),
                     (0.2, -1.0, 0.2)))
    return finish_tree(job, bm, [bark_m, leaf_m], center, 1, trunk, sp["clear"], sp["flare_r"],
                       [bark_rec, leaf_rec, det_rec], closeups, extra_objs=[det_obj])
