"""
Quiet Rift: Enigma -- flora plug-in: small plants, ground cover and rocks.

Loaded by qr_build_photoreal_flora.py (the driver), which calls
register(F) with itself and then reads BUILDERS. Read the driver's
docstring for the full contract; in short:

  * One builder per catalog id: @builds("PLT_FERRIC_BLOOM") on
    fn(job) -> F.Output(obj, slots, collision_from=None, extra=None).
    job.entry is the qr_flora_catalog dict (canon, parts, sizes, sources),
    job.variant the species variant being built, job.rnd a seeded Random.
  * Build at REAL size in metres, +Z up, the plant's base at x = y = 0;
    the driver drops it onto z = 0, checks height / size against the
    catalog, the triangle cap (small plant 15k, shrub 30k, rock 12k,
    landform 40k), collision, exports the FBX and writes the manifest.
  * Texture sets come from the driver's kit: F.bake (one set per mesh, or
    selected-to-active from a high-poly scan), F.bake_cards (alpha leaf
    cards), F.bake_tile (tiling bark). Everything honours QR_PREVIEW_ONLY.
  * Materials follow the catalog parts: colours are sRGB (F.lin to go
    linear), gloss stops via F.gloss, scans re-dyed with F.scan_dyed,
    leaves with F.leaf_glass (LEAF_GLASS), F.ao_node marks the AO to bake.
  * Plants are walk-through (catalog collision 'none'); rocks get a hull.
  * Credit every new source in ART_CREDITS.md and qr_flora_catalog.SOURCES.

Ids this module owns (see qr_build_photoreal_flora.TREE_PLUGIN_IDS for the
trees module's list): every SPECIES / COVER / ROCKS id not in that list.
Exemplars implemented and reviewed: PLT_FERRIC_BLOOM (small plant with
LEAF_GLASS geometry leaves and metallic magnetite margins) and
SM_NAT_BOULDER_BASALT (scan rock: high-poly scan re-dyed to basalt, baked
onto a decimated mesh). scan_rock() is written for every ROCKS entry
(catalog-driven, per-feature) but only the boulder has been reviewed:
register the others once their previews pass.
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


def builds(*ids):
    def deco(fn):
        for i in ids:
            BUILDERS[i] = fn
        return fn
    return deco


def register(f):
    global F, P, RM, FC
    F, P, RM, FC = f, f.P, f.RM, f.FC


# ─── Shared material overlays ────────────────────────────────────────

def _lin(c):
    return F.lin(c)


def cavity_dust(m, rgb, amount, ao_socket=None, lo=0.35, hi=0.8):
    """Pale mineral dust packed into cavities (catalog cavity_dust): mixes
    rgb into the base colour where AO is low and roughens it (S0 dust)."""
    nt = m.node_tree
    b = RM._principled(m)
    if ao_socket is None:
        ao = nt.nodes.get("QR_AO")
        ao_socket = ao.outputs[0] if ao else RM._math(nt, 'SUBTRACT', 1.0, RM._cavity(nt, 0.02))
    fac = RM._math(nt, 'MULTIPLY', RM._mr(nt, ao_socket, hi, lo, 0.0, 1.0, smooth=True), amount)
    nt.links.new(RM._mix_rgb(nt, fac, RM._color_socket(nt, b), _lin(rgb)), b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, fac, RM._rough_socket(nt, b), 0.95), b.inputs["Roughness"])
    return fac


def basalt_groundmass(m, amount=1.0, lath_m=0.0026, vesicles=0.04, vesicle_m=0.006):
    """Basalt micro-look over any rock colour (rm.basalt's recipe, sized
    to survive a 1k bake): pale plagioclase laths salted through a dark
    groundmass, plus gas vesicles (dark, rough, sunken)."""
    nt = m.node_tree
    b = RM._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    col = RM._color_socket(nt, b)
    fine = RM._noise(nt, tc, 1.0 / (lath_m * 0.6), 2.0, 0.5)
    col = RM._scale_col(nt, col, RM._madd(nt, fine.outputs["Fac"], 0.3 * amount, 1.0 - 0.15 * amount))
    pl = RM._voronoi(nt, RM._stretch(nt, tc, 'Y', 0.35), lath_m)
    ps = RM._sep(nt, pl.outputs["Color"])
    lath = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', ps.outputs["Red"], 0.08),
                    RM._math(nt, 'LESS_THAN', pl.outputs["Distance"], 0.35))
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', lath, 0.45 * amount), col, _lin((0.52, 0.52, 0.5)))
    rough = RM._rough_socket(nt, b)
    if vesicles:
        vo = RM._voronoi(nt, tc.outputs["Object"], vesicle_m)
        vs = RM._sep(nt, vo.outputs["Color"])
        hole = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', vs.outputs["Red"], vesicles),
                        RM._mr(nt, vo.outputs["Distance"], 0.2, 0.32, 1.0, 0.0, smooth=True))
        col = RM._mix_rgb(nt, hole, col, _lin((0.035, 0.035, 0.035)))
        rough = RM._mix_f(nt, hole, rough, 0.95)
        RM._chain_normal(nt, b, RM._math(nt, 'SUBTRACT', 1.0, hole), 0.5, distance=vesicle_m * 0.25)
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(rough, b.inputs["Roughness"])
    return m


def hue_mask(nt, color_socket, s_lo, s_hi, v_lo, v_hi):
    """0..1 where the scan colour is saturated and bright enough (lichen,
    oxide rinds): HSV threshold on the raw scan diffuse."""
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    sep.mode = 'HSV'
    nt.links.new(color_socket, sep.inputs["Color"])
    return RM._math(nt, 'MULTIPLY', RM._mr(nt, sep.outputs["Green"], s_lo, s_hi, smooth=True),
                    RM._mr(nt, sep.outputs["Blue"], v_lo, v_hi, smooth=True))


def _scan_diffuse_socket(m):
    """The raw scan diffuse colour output inside a scan_dyed material."""
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and "_diff" in n.image.name:
            return n.outputs["Color"]
    return None


# ─── Rocks (generic, catalog-driven) ─────────────────────────────────

def rock_material(job, maps, part, uv="UVMap"):
    """Catalog rock part on its own scan UVs: luminance re-dyed with the
    part's tint ramp (canon colour, scan relief), S0 roughness from the
    scan, then the part's features."""
    rough = {"S0": (0.72, 0.95), "S1": (0.5, 0.8), "S2": (0.35, 0.6), "S3": (0.05, 0.2)}[part.get("gloss", "S0")]
    m = F.scan_dyed("Rock_" + job.mesh, maps, part["tint"], tile_m=1.0, uv=uv, rough=rough,
                    normal_strength=1.0, contrast=1.15)
    nt = m.node_tree
    feats = dict((k, v) for k, v in part.get("features", []))
    if "lichen_to_dust" in feats or "moss_to_lichen" in feats:
        raw = _scan_diffuse_socket(m)
        if raw is not None:
            b = RM._principled(m)
            mask = hue_mask(nt, raw, 0.5, 0.64, 0.33, 0.45)
            dust = (0.58, 0.57, 0.54) if "lichen_to_dust" in feats else (0.5, 0.52, 0.52)
            nt.links.new(RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', mask, 0.85), RM._color_socket(nt, b),
                                     _lin(dust)), b.inputs["Base Color"])
    if "rm_basalt_detail" in feats or job.entry.get("geology") == "basalt":
        basalt_groundmass(m, amount=1.0, vesicles=0.04 if job.size_m >= 0.5 else 0.02)
    if "iron_flecks" in feats:
        fl = feats["iron_flecks"]
        RM._flecks(m, max(0.002, fl.get("cell_m", 0.004)), fl.get("density", 0.05), (0.48, 0.48, 0.5),
                   rough=0.3, tilt=0.5)
    if "cavity_dust" in feats:
        cd = feats["cavity_dust"]
        cavity_dust(m, cd["rgb"], cd["amount"])
    F.gloss(m, part.get("gloss", "S0"), part.get("coat"))
    return m


def scan_rock(job, decimate_to=None, extrusion=None):
    """ROCKS entry -> one texture set: the full-resolution scan (re-dyed,
    overlays) is the bake source; a decimated copy with fresh UVs is the
    game mesh, so the scan's relief survives as the baked normal map.
    Nanite + hull collision per the catalog."""
    e = job.entry
    key = e["source"]
    node = e["scan_node"][key]
    hi = F.import_scan(key, node)
    hi.name = "ScanHigh"
    maps = F.gltf_images(F.source(key))
    part = e["parts"][0]
    mat = rock_material(job, maps, part, uv=hi.data.uv_layers.active.name)
    hi.data.materials.clear()
    hi.data.materials.append(mat)
    a, b = P.bounds([hi])
    # rest it on its broadest, flattest base: the scans are captured upright
    hi.data.transform(Matrix.Translation((-(a.x + b.x) / 2, -(a.y + b.y) / 2, -a.z)))
    lo = hi.copy()
    lo.data = hi.data.copy()
    lo.name = job.mesh
    P.link(lo)
    target = decimate_to or e["scan_node"].get("decimate_to") or e.get("tri_budget", 8000)
    target = min(int(target), job.tri_cap)
    F.decimate(lo, target)
    F.shade = None
    for p in lo.data.polygons:
        p.use_smooth = True
    job.check_tris(lo, "decimated rock")
    size = max(b - a)
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=extrusion or 0.015 * size,
                  ray=0.05 * size)
    if job.preview_only:
        lo.data.materials.clear()
        lo.data.materials.append(mat)
    bpy.data.objects.remove(hi, do_unlink=True) if not job.preview_only else setattr(hi, "hide_render", True)
    c = (0.0, 0.0, 0.0)
    a2, b2 = P.bounds([lo])
    w = 0.25 * size
    ctr = Vector(((a2.x + b2.x) / 2, a2.y, (a2.z + b2.z) / 2))
    closeup = ("_detail", (ctr - Vector((w, 0.05, w * 0.66)), ctr + Vector((w, 0.05, w * 0.66))), (0.0, -1.0, 0.05))
    _ = c
    return F.Output(lo, [slot], collision_from=[lo], extra={"closeups": [closeup]})


@builds("SM_NAT_BOULDER_BASALT")
def boulder_basalt(job):
    return scan_rock(job)


# ─── Ferric Bloom (PLT_FERRIC_BLOOM) ─────────────────────────────────

def _petal_material(job):
    """Goethite petal lamina (dull red-brown, S2 coat 0.4) on scanned rust
    relief, growth laminae parallel to the margin (QREdge distance), and a
    3-5 mm magnetite margin: metallic, dark gunmetal, glossier."""
    part = job.part("petal")
    maps = job.src("pht:rust_coarse_01")
    tint = part["tint"]
    stops = [(0.0, tuple(c * 0.62 for c in tint)), (0.55, tint), (1.0, tuple(min(1.0, c * 1.35) for c in tint))]
    m = F.scan_dyed("FerricPetal", maps, stops, tile_m=0.1, rough=(0.45, 0.68), normal_strength=0.5,
                    contrast=1.3)
    nt = m.node_tree
    b = RM._principled(m)
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "QREdge"
    edge_m = attr.outputs["Fac"]                       # metres to the margin
    # laminae: bands parallel to the edge, 1.2 mm period, wobbling
    nz = RM._noise(nt, nt.nodes.new("ShaderNodeTexCoord"), 60.0, 2.0, 0.5)
    ph = RM._madd(nt, edge_m, 2 * math.pi / 0.0024, RM._math(nt, 'MULTIPLY', nz.outputs["Fac"], 3.0))
    band = RM._madd(nt, RM._math(nt, 'SINE', ph), 0.5, 0.5)
    col = RM._scale_col(nt, RM._color_socket(nt, b), RM._madd(nt, band, 0.22, 0.86))
    mag = RM._mr(nt, edge_m, 0.0045, 0.0025, 0.0, 1.0, smooth=True)   # 1 within ~3 mm of the edge
    col = RM._mix_rgb(nt, mag, col, _lin((0.42, 0.42, 0.44)))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, mag, RM._rough_socket(nt, b), 0.28), b.inputs["Roughness"])
    nt.links.new(RM._mix_f(nt, mag, 0.0, 1.0), b.inputs["Metallic"])
    RM._chain_normal(nt, b, band, 0.12, distance=0.0004)
    c = part.get("coat") or FC.GLOSS["S2"]["coat"]
    RM._coat_mask(nt, b, RM._mix_f(nt, mag, c[0], 0.15), c[1])
    b.inputs["IOR"].default_value = 1.6
    return m


def _stem_material(job):
    part = job.part("stem")
    maps = F.gltf_images(F.source("ph:grass_medium_02"))
    t = part["tint"]
    m = F.scan_dyed("FerricStem", maps, [(0.0, tuple(c * 0.7 for c in t)), (1.0, tuple(c * 1.6 for c in t))],
                    tile_m=0.05, rough=(0.42, 0.6), normal_strength=0.6)
    F.gloss(m, "S1")
    RM.sparkle(m, cell_m=0.0015, density=0.05, gloss=0.4, strength=0.15)
    return m


def _soil_material(job):
    part = job.part("soil")
    maps = job.src("pht:red_mud_stones")
    t = part["tint"]
    m = F.scan_dyed("FerricSoil", maps, [(0.0, tuple(c * 0.55 for c in t)), (0.6, t),
                                         (1.0, tuple(min(1.0, c * 1.5) for c in t))],
                    tile_m=0.6, rough=(0.7, 0.95))
    fl = dict(part.get("features", [])).get("iron_flecks", {})
    RM._flecks(m, 0.0025, fl.get("density", 0.08), (0.45, 0.45, 0.47), rough=0.3, tilt=0.5)
    return m


def _petal(bm, edge_layer, base, axis, out, length, width, cup, curl, mat_index):
    """One rigid petal: a spoon (narrow claw, broad blade, rounded tip),
    cupped across (cup x half-width toward the bloom axis), the tip curled
    `curl` (x length) back toward the axis; 1.5 mm thick. QREdge = metres
    to the nearest margin (laminae, magnetite rim)."""
    axis, out = Vector(axis).normalized(), Vector(out).normalized()
    side = axis.cross(out).normalized()
    ns, nt = 8, 3
    grid = []
    for i in range(ns + 1):
        s = i / ns
        hw = 0.5 * width * (0.25 + 0.75 * math.sin(math.pi * min(1.0, 0.15 + 0.85 * s)) ** 0.6)
        if s > 0.85:
            hw *= math.sqrt(max(0.0, 1.0 - ((s - 0.85) / 0.15) ** 2)) * 0.85 + 0.15 * (1.0 - (s - 0.85) / 0.15)
        row = []
        for j in range(-nt, nt + 1):
            t = j / nt
            d_out = cup * hw * (t * t) * -1.0                     # margins lift toward the axis
            lift = -curl * length * s ** 2.2
            p = Vector(base) + out * (s * length) + side * (t * hw) + axis * (d_out * 0 + 0) \
                + (axis * 0.0)
            p += axis.cross(side).normalized() * 0.0
            nrm_in = (axis - out * axis.dot(out)).normalized()   # toward the bloom axis side
            p += nrm_in * (cup * hw * t * t + lift)
            v = bm.verts.new(p)
            d_edge = min((1.0 - abs(t)) * hw, (1.0 - s) * length * 0.5 + (0.004 if s < 1 else 0.0))
            v[edge_layer] = (d_edge, d_edge, d_edge, 1.0)
            row.append(v)
        grid.append(row)
    faces = []
    for i in range(ns):
        for j in range(2 * nt):
            f = bm.faces.new((grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j]))
            f.material_index = mat_index
            f.smooth = True
            faces.append(f)
    bmesh.ops.solidify(bm, geom=faces, thickness=0.0015)
    return faces


@builds("PLT_FERRIC_BLOOM")
def ferric_bloom(job):
    """VB s5 Ferric Bloom: 3-5 wiry black stems from a rosette of narrow
    gunmetal LEAF_GLASS leaves, each stem ending in a cupped bloom of 6-9
    rigid goethite petals with magnetite margins; EVERY bloom axis tilts
    ~25 deg toward +X (the local field), so a patch faces one way."""
    rnd = job.rnd
    var = job.variant
    n_blooms = {"A": 4, "B": 1, "C": 3}.get(var.get("key", "A"), 4)
    H = job.height_m
    mats = [_petal_material(job), _stem_material(job), None, _soil_material(job)]
    leaf_part = job.part("leaf")
    mats[2] = F.leaf_glass("FerricLeaf", leaf_part["tint"], cell_m=(0.003, 0.007), seed=1.0)
    PET, STEM, LEAF, SOIL = 0, 1, 2, 3
    bm = bmesh.new()
    edge = bm.verts.layers.float_color.new("QREdge")
    field = Vector((math.sin(math.radians(25)), 0.0, math.cos(math.radians(25))))
    # stems: rise from the rosette centre, lean with the field
    for k in range(n_blooms):
        az = 2 * math.pi * k / n_blooms + rnd.uniform(-0.4, 0.4)
        foot = Vector((math.cos(az), math.sin(az), 0.0)) * rnd.uniform(0.01, 0.035)
        top_h = (H - 0.15) * (0.72 + 0.28 * (1.0 - k / max(1, n_blooms - 1))) if n_blooms > 1 else H - 0.15
        lean = Vector((math.cos(az), math.sin(az), 0.0)) * rnd.uniform(0.04, 0.12) + Vector((0.08, 0.0, 0.0))
        pts, radii = [], []
        nseg = 14
        for i in range(nseg + 1):
            u = i / nseg
            wob = Vector((math.sin(u * 7.0 + k) * 0.006, math.cos(u * 5.0 + 2 * k) * 0.006, 0.0))
            pts.append(foot + lean * (u ** 1.6) + Vector((0, 0, top_h * u)) + wob)
            radii.append(0.0065 - 0.003 * u)
        F.tube("stem", pts, radii, sides=7, mat_index=STEM, bm=bm, tile_m=0.05, cap_tip=False)
        # bloom: axis = field direction (+-5 deg), cupped petals around it
        ax = (field + Vector((rnd.uniform(-0.06, 0.06), rnd.uniform(-0.06, 0.06), 0.0))).normalized()
        centre = pts[-1]
        npet = rnd.randint(6, 9)
        open_deg = rnd.uniform(28, 40) if var.get("key") != "C" else rnd.uniform(8, 14)
        ref = Vector((0, 1, 0)) if abs(ax.y) < 0.9 else Vector((1, 0, 0))
        e1 = ax.cross(ref).normalized()
        e2 = ax.cross(e1).normalized()
        for j in range(npet):
            th = 2 * math.pi * j / npet + rnd.uniform(-0.12, 0.12)
            radial = e1 * math.cos(th) + e2 * math.sin(th)
            op = math.radians(open_deg + rnd.uniform(-5, 5))
            out = (ax * math.cos(op) + radial * math.sin(op)).normalized()
            L = rnd.uniform(0.12, 0.17)
            _petal(bm, edge, centre + radial * 0.008, ax, out, L, L * rnd.uniform(0.26, 0.32),
                   cup=0.35, curl=0.05, mat_index=PET)
        # magnetite boss in the cup
        boss = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.011)
        for v in boss["verts"]:
            v.co = centre + ax * 0.012 + Vector((v.co.x, v.co.y, v.co.z * 0.7))
            v[edge] = (0.0, 0.0, 0.0, 1.0)
        for f in {f for v in boss["verts"] for f in v.link_faces}:
            f.material_index = PET
            f.smooth = True
    # rosette: narrow leaves 15-25 cm, low, arching out
    nl = rnd.randint(9, 12)
    for k in range(nl):
        az = 2 * math.pi * k / nl + rnd.uniform(-0.25, 0.25)
        d = Vector((math.cos(az), math.sin(az), 0.0))
        axis = (d + Vector((0, 0, rnd.uniform(0.35, 0.8)))).normalized()
        nrm = Vector((0, 0, 1)) - axis * axis.z
        F.leaf(bm, d * 0.01 + Vector((0, 0, 0.004)), axis, nrm, rnd.uniform(0.15, 0.24), width_ratio=0.16,
               segs=(10, 2), fold=0.25, arch=rnd.uniform(0.25, 0.45), twist=rnd.uniform(-25, 25),
               mat_index=LEAF, profile=lambda s: F._ovate(s, 0.3, 1.2), thickness=0.0008)
    # soil collar: a low red-mud mound the rosette sits in
    sg = bmesh.ops.create_circle(bm, cap_ends=True, segments=24, radius=0.2)
    for v in sg["verts"]:
        r = v.co.length / 0.2
        v.co.z = 0.02 * max(0.0, 1.0 - r * r) + 0.002
    sfaces = {f for v in sg["verts"] for f in v.link_faces}
    bmesh.ops.subdivide_edges(bm, edges=list({e for f in sfaces for e in f.edges}), cuts=2, use_grid_fill=True)
    for f in bm.faces:
        if f.material_index == 0 and all(abs(v.co.z) < 0.03 and v.co.length < 0.21 for v in f.verts) \
                and f not in set():
            pass
    for f in sfaces:
        if f.is_valid:
            f.material_index = SOIL
    for v in bm.verts:
        if v[edge][3] == 0.0:
            pass
    me_obj = P.mesh_object(job.mesh, bm)
    for m in mats:
        me_obj.data.materials.append(m)
    # soil faces: everything flat near the ground that is not a leaf/petal
    for p in me_obj.data.polygons:
        if p.material_index == 0 and p.center.z < 0.03 and p.center.xy.length < 0.205 and abs(p.normal.z) > 0.9:
            p.material_index = SOIL
    P.apply_all(me_obj)
    a, b = P.bounds([me_obj])
    s = H / max(b.z - a.z, 1e-3)
    if abs(s - 1.0) > 0.02:
        me_obj.data.transform(Matrix.Scale(s, 4))
    job.check_tris(me_obj)
    slot = F.bake(job, me_obj, None, res=job.tex_res, ao="geo", ao_samples=16)
    a, b = P.bounds([me_obj])
    top = Vector(((a.x + b.x) / 2 + 0.05, (a.y + b.y) / 2, b.z - 0.12))
    closeup = ("_detail", (top - Vector((0.13, 0.13, 0.11)), top + Vector((0.13, 0.13, 0.11))), (0.3, -1.0, 0.45))
    return F.Output(me_obj, [slot], extra={"closeups": [closeup]})
