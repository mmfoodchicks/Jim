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
exemplar. The other ids listed in qr_build_photoreal_flora.TREE_PLUGIN_IDS
are this module's to add.
"""

import math

import bmesh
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
              n_limbs=(3, 4), limb_z=(3.4, 4.3), limb_angle=(36, 50), limb_len=(2.8, 3.4),
              limb_ratio=(0.62, 0.72), sec_per_limb=(6, 8), sec_len=(1.0, 1.7), sec_angle=(35, 58),
              leader_secs=(6, 8), twig_per_sec=(6, 8), twig_len=(0.25, 0.5),
              card=0.5, cards_per_twig=(3, 4), sides=(20, 11, 6, 4)),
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
        s = F.leaf_spray("Spray%d" % i, rnd, length=0.42, n_leaves=(11, 16), leaf_len=(0.06, 0.10),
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
