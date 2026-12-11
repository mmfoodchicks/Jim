"""
Quiet Rift: Enigma -- flora plug-in: small plants, ground cover and rocks.

Loaded by qr_build_photoreal_flora.py (the driver), which calls
register(F) with itself and then reads BUILDERS. The driver's docstring
holds the full contract. In short:

  * One builder per catalog id, registered with @builds("PLT_FERRIC_BLOOM")
    on fn(job) -> F.Output(obj, slots, collision_from=None, extra=None).
    job.entry is the qr_flora_catalog dict (canon, parts, sizes, sources),
    job.variant the species variant being built, job.rnd a seeded Random.
  * Build at REAL size in metres, +Z up, the plant's base at x = y = 0.
    The driver drops the mesh onto z = 0, then checks height / size against
    the catalog and the triangle cap (small plant 15k, shrub 30k, rock 12k,
    landform 40k). It also adds collision, exports the FBX and writes the
    manifest.
  * Texture sets come from the driver's kit:
      - F.bake: one set per mesh, or selected-to-active from a high-poly scan.
      - F.bake_cards: alpha leaf cards.
      - F.bake_tile: tiling bark.
    Everything honours QR_PREVIEW_ONLY.
  * Materials follow the catalog parts:
      - Colours are sRGB (F.lin converts to linear); gloss stops go
        through F.gloss.
      - Scans are re-dyed with F.scan_dyed; leaves use F.leaf_glass
        (LEAF_GLASS).
      - F.ao_node tags the AO the bake should use.
    Any Normal Map node needs real UVs on its faces. Give every part a UV
    layer (UVs in metres are fine) and pass uv= to the material.
  * Plants are walk-through (catalog collision 'none'); rocks get a hull.
  * Credit every new source in ART_CREDITS.md and in
    qr_flora_catalog.SOURCES.

This module owns every SPECIES / COVER / ROCKS id that is not in
qr_build_photoreal_flora.TREE_PLUGIN_IDS. Two exemplars are implemented
and reviewed:
  * PLT_FERRIC_BLOOM: a small plant with LEAF_GLASS geometry leaves and
    metallic magnetite petal margins.
  * SM_NAT_BOULDER_BASALT: a scan rock (the high-poly scan re-dyed to
    basalt and baked onto a decimated mesh).
scan_rock() is catalog-driven and handles every ROCKS entry's features,
but only the boulder has been reviewed. Register the others once their
previews pass.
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
    """Decorator: register fn as the builder of these catalog ids."""
    def deco(fn):
        for i in ids:
            BUILDERS[i] = fn
        return fn
    return deco


def register(f):
    global F, P, RM, FC
    F, P, RM, FC = f, f.P, f.RM, f.FC


# ─── Shared material overlays ────────────────────────────────────────

def cavity_dust(m, rgb, amount, lo=0.25, hi=0.62, grain_m=0.004):
    """Pale mineral dust packed into cavities (catalog cavity_dust). Mixes
    rgb (sRGB) into the base colour where the tagged AO (QR_AO) is low,
    broken up into packed grains (grain_m), and roughens it (S0 dust)."""
    nt = m.node_tree
    b = RM._principled(m)
    ao = nt.nodes.get("QR_AO")
    ao_s = ao.outputs[0] if ao else RM._math(nt, 'SUBTRACT', 1.0, RM._cavity(nt, 0.02))
    tc = nt.nodes.new("ShaderNodeTexCoord")
    grain = RM._noise(nt, tc, 1.0 / grain_m, 3.0, 0.7)
    depth = RM._mr(nt, ao_s, hi, lo, 0.0, 1.0, smooth=True)
    # deep cavities fill solid, shallow ones only between grains
    fac = RM._mr(nt, RM._math(nt, 'ADD', depth, RM._madd(nt, grain.outputs["Fac"], 0.9, -0.45)), 0.45, 0.85,
                 smooth=True)
    fac = RM._math(nt, 'MULTIPLY', fac, amount)
    nt.links.new(RM._mix_rgb(nt, fac, RM._color_socket(nt, b), F.lin(rgb)), b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, fac, RM._rough_socket(nt, b), 0.95), b.inputs["Roughness"])
    return fac


def basalt_groundmass(m, salt_m=0.006, vesicles=0.04, vesicle_m=0.012):
    """rm.basalt's micro-look over a re-dyed scan, sized to survive a 1k
    bake of a metre-scale rock (about 3 mm texels):
      * pale plagioclase laths salted through a dark groundmass;
      * gas vesicles: dark, rough, sunken.
    `vesicles` is the fraction of cells that are holes."""
    nt = m.node_tree
    b = RM._principled(m)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    col = RM._color_socket(nt, b)
    fine = RM._noise(nt, tc, 1.0 / salt_m, 2.0, 0.5)
    col = RM._scale_col(nt, col, RM._madd(nt, fine.outputs["Fac"], 0.35, 0.82))
    pl = RM._voronoi(nt, RM._stretch(nt, tc, 'Y', 0.35), salt_m * 0.7)
    ps = RM._sep(nt, pl.outputs["Color"])
    lath = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', ps.outputs["Red"], 0.12),
                    RM._math(nt, 'LESS_THAN', pl.outputs["Distance"], 0.38))
    col = RM._mix_rgb(nt, RM._math(nt, 'MULTIPLY', lath, 0.28), col, F.lin((0.46, 0.46, 0.44)))
    rough = RM._rough_socket(nt, b)
    if vesicles:
        vo = RM._voronoi(nt, tc.outputs["Object"], vesicle_m)
        vs = RM._sep(nt, vo.outputs["Color"])
        hole = RM._math(nt, 'MULTIPLY', RM._math(nt, 'LESS_THAN', vs.outputs["Red"], vesicles),
                        RM._mr(nt, vo.outputs["Distance"], 0.22, 0.34, 1.0, 0.0, smooth=True))
        col = RM._mix_rgb(nt, hole, col, F.lin((0.03, 0.03, 0.03)))
        rough = RM._mix_f(nt, hole, rough, 0.95)
        RM._chain_normal(nt, b, RM._math(nt, 'SUBTRACT', 1.0, hole), 0.6, distance=vesicle_m * 0.2)
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(rough, b.inputs["Roughness"])
    return m


def scan_hue_mask(nt, color_socket, s_lo, s_hi, v_lo, v_hi):
    """0..1 where a scan's colour (sRGB HSV, as measured on the JPG) is
    saturated and bright enough: lichen, oxide rinds."""
    g = nt.nodes.new("ShaderNodeGamma")
    g.inputs["Gamma"].default_value = 1.0 / 2.2          # linear -> the file's sRGB values
    nt.links.new(color_socket, g.inputs["Color"])
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    sep.mode = 'HSV'
    nt.links.new(g.outputs["Color"], sep.inputs["Color"])
    return RM._math(nt, 'MULTIPLY', RM._mr(nt, sep.outputs["Green"], s_lo, s_hi, smooth=True),
                    RM._mr(nt, sep.outputs["Blue"], v_lo, v_hi, smooth=True))


def _scan_diffuse(m):
    """The raw scan diffuse colour socket inside a scan_dyed material."""
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and "_diff" in n.image.name.lower():
            return n.outputs["Color"]
    return None


# ─── Rocks (generic, catalog-driven) ─────────────────────────────────

_ROUGH = {"S0": (0.72, 0.95), "S1": (0.5, 0.8), "S2": (0.35, 0.6), "S3": (0.05, 0.2)}

# Poly Haven boulder_01's orange lichen, measured on its 2k diffuse (sRGB
# HSV): S 0.52-0.64, V 0.35-0.45 covers ~2.6 % of the texels, all lichen.
LICHEN_HSV = (0.52, 0.64, 0.35, 0.45)


def rock_material(job, maps, part, uv="UVMap"):
    """A catalog rock part on its scan's own UVs:
      * the scan's luminance is re-dyed with the part's tint ramp (canon
        colour, scan relief);
      * roughness follows the gloss stop;
      * then the part's features are applied."""
    m = F.scan_dyed("Rock_" + job.mesh, maps, part["tint"], tile_m=1.0, uv=uv,
                    rough=part.get("rough", _ROUGH[part.get("gloss", "S0")]),
                    normal_strength=1.0, contrast=1.2)
    nt = m.node_tree
    b = RM._principled(m)
    feats = dict((k, v) for k, v in part.get("features", []))
    if "lichen_to_dust" in feats or "scan_orange_to_oxide" in feats:
        raw = _scan_diffuse(m)
        if raw is not None:
            mask = scan_hue_mask(nt, raw, *LICHEN_HSV)
            rgb = (0.58, 0.57, 0.54) if "lichen_to_dust" in feats else (0.45, 0.18, 0.08)
            grain = RM._noise(nt, nt.nodes.new("ShaderNodeTexCoord"), 1.0 / 0.005, 3.0, 0.7)
            mask = RM._math(nt, 'MULTIPLY', mask, RM._mr(nt, grain.outputs["Fac"], 0.35, 0.65, 0.25, 0.8))
            nt.links.new(RM._mix_rgb(nt, mask, RM._color_socket(nt, b), F.lin(rgb)), b.inputs["Base Color"])
            nt.links.new(RM._mix_f(nt, mask, RM._rough_socket(nt, b), 0.95), b.inputs["Roughness"])
    if "rm_basalt_detail" in feats or job.entry.get("geology") in ("basalt", "iron_basalt"):
        basalt_groundmass(m, vesicles=0.04 if "rm_basalt_detail" in feats else 0.015)
    if "iron_flecks" in feats:
        fl = feats["iron_flecks"]
        RM._flecks(m, max(0.003, fl.get("cell_m", 0.004)), fl.get("density", 0.05), (0.48, 0.48, 0.5),
                   rough=0.3, tilt=0.5)
    if "cavity_dust" in feats:
        cd = feats["cavity_dust"]
        cavity_dust(m, cd["rgb"], cd["amount"])
    b.inputs["IOR"].default_value = 1.6
    F.gloss(m, part.get("gloss", "S0"), part.get("coat"))
    return m


def scan_rock(job, decimate_to=None):
    """ROCKS entry -> one texture set. The full-resolution scan (re-dyed,
    with overlays) is the bake source; a decimated copy with fresh UVs is
    the game mesh, so the scan's relief survives as the baked normal map.
    The rock is scaled so its largest dimension is the catalog size_m and
    keeps the scan's upright pose (bury_m goes to the manifest; nothing is
    sunk here). Nanite and a hull come from the catalog."""
    e = job.entry
    key = e["source"]
    hi = F.import_scan(key, e["scan_node"][key])
    hi.name = "ScanHigh"
    uv = hi.data.uv_layers.active.name
    maps = F.gltf_images(F.source(key))
    mat = rock_material(job, maps, e["parts"][0], uv=uv)
    hi.data.materials.clear()
    hi.data.materials.append(mat)
    a, b = P.bounds([hi])
    s = job.size_m / max(b - a)
    hi.data.transform(Matrix.Scale(s, 4) @ Matrix.Translation((-(a.x + b.x) / 2, -(a.y + b.y) / 2, -a.z)))
    for p in hi.data.polygons:
        p.use_smooth = True
    lo = hi.copy()
    lo.data = hi.data.copy()
    lo.name = job.mesh
    P.link(lo)
    target = min(int(decimate_to or e["scan_node"].get("decimate_to") or job.tri_budget), job.tri_cap)
    F.decimate(lo, target)
    job.check_tris(lo, "decimated rock")
    lo.data.materials.clear()              # a plain bake target; hi keeps the shading
    size = job.size_m
    slot = F.bake(job, lo, None, sources=[hi], uv="smart", extrusion=0.012 * size, ray=0.04 * size,
                  preview_bake=True)
    bpy.data.objects.remove(hi, do_unlink=True)
    a, b = P.bounds([lo])
    w = 0.22 * size
    c = Vector(((a.x + b.x) / 2, a.y, a.z + 0.45 * (b.z - a.z)))
    closeup = ("_detail", (c - Vector((w, 0.0, w * 0.66)), c + Vector((w, 0.4 * size, w * 0.66))),
               (0.25, -1.0, 0.2))
    return F.Output(lo, [slot], extra={"closeups": [closeup]})


@builds("SM_NAT_BOULDER_BASALT")
def boulder_basalt(job):
    return scan_rock(job)


# ─── Ferric Bloom (PLT_FERRIC_BLOOM) ─────────────────────────────────

def _petal_material(job):
    """VB s5 / catalog petal: goethite lamina (dull iron-red, S2 coat 0.4),
    the rust_coarse_01 scan as relief only, growth bands parallel to the
    margin (QREdge = metres to the edge) and a 3-5 mm magnetite margin,
    which is metallic dark gunmetal and glossier."""
    part = job.part("petal")
    key, strength, tile = part["relief"]
    maps = job.src(key)
    t = part["tint"]
    m = F.scan_dyed("FerricPetal", maps, [(0.0, tuple(c * 0.55 for c in t)), (0.5, t),
                                          (1.0, tuple(min(1.0, c * 1.3) for c in t))],
                    tile_m=tile, uv="UVSrc", rough=(0.42, 0.66), normal_strength=strength * 2.0,
                    contrast=0.9)
    nt = m.node_tree
    b = RM._principled(m)
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "QREdge"
    edge = attr.outputs["Fac"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    nz = RM._noise(nt, tc, 45.0, 2.0, 0.5)
    ph = RM._madd(nt, edge, 2 * math.pi / 0.0035, RM._math(nt, 'MULTIPLY', nz.outputs["Fac"], 9.0))
    band = RM._madd(nt, RM._math(nt, 'SINE', ph), 0.5, 0.5)
    col = RM._scale_col(nt, RM._color_socket(nt, b), RM._madd(nt, band, 0.07, 0.95))
    line = RM._mr(nt, band, 0.9, 0.98, smooth=True)              # fine magnetite laminae lines
    # the magnetite margin wanders between ~2.5 and 5 mm wide
    wn = RM._noise(nt, tc, 25.0, 3.0, 0.6)
    edge_w = RM._math(nt, 'ADD', edge, RM._madd(nt, wn.outputs["Fac"], 0.005, -0.0025))
    mag = RM._math(nt, 'MAXIMUM', RM._mr(nt, edge_w, 0.0045, 0.0022, 0.0, 1.0, smooth=True),
                   RM._math(nt, 'MULTIPLY', line, 0.25))
    col = RM._mix_rgb(nt, mag, col, F.lin((0.36, 0.36, 0.38)))
    nt.links.new(col, b.inputs["Base Color"])
    nt.links.new(RM._mix_f(nt, mag, RM._rough_socket(nt, b), 0.3), b.inputs["Roughness"])
    nt.links.new(RM._math(nt, 'GREATER_THAN', mag, 0.5), b.inputs["Metallic"])
    RM._chain_normal(nt, b, band, 0.1, distance=0.0003)
    c = part.get("coat") or FC.GLOSS["S2"]["coat"]
    RM._coat_mask(nt, b, RM._mix_f(nt, mag, c[0], 0.1), c[1])
    b.inputs["IOR"].default_value = 1.6
    RM.sparkle(m, cell_m=0.0015, density=0.05, gloss=0.5, strength=0.12)
    return m


# Poly Haven grass_medium_02 atlas: one straight green blade (x 0.372-0.41,
# y 0.28-0.70 of the 2k diffuse, measured). The stems sample its centre
# strip for real fibre striations, then are dyed black.
GRASS_BLADE_UV = ((0.381, 0.399), (0.32, 0.68))


def _stem_material(job):
    """Wiry black stems (S1): the grass blade's striations and normal map,
    sampled along the stem (UVSrc from F.tube), dyed to the canon
    near-black."""
    part = job.part("stem")
    key, strength, tile = part["relief"]
    maps = F.gltf_images(F.source(key))
    m = bpy.data.materials.new("FerricStem")
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UVSrc"
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    nt.links.new(uvn.outputs["UV"], sep.inputs["Vector"])
    (u0, u1), (v0, v1) = GRASS_BLADE_UV
    u = RM._madd(nt, RM._math(nt, 'FRACT', sep.outputs["X"]), u1 - u0, u0)
    v = RM._madd(nt, RM._math(nt, 'PINGPONG', RM._math(nt, 'MULTIPLY', sep.outputs["Y"], tile / 0.9), 1.0),
                 v1 - v0, v0)
    cc = nt.nodes.new("ShaderNodeCombineXYZ")
    nt.links.new(u, cc.inputs["X"])
    nt.links.new(v, cc.inputs["Y"])
    d = F._tex(nt, cc.outputs["Vector"], maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], 0.18)
    rgb = nt.nodes.new("ShaderNodeRGB")
    rgb.outputs[0].default_value = (*F.lin(part["tint"]), 1.0)
    nt.links.new(RM._scale_col(nt, rgb.outputs[0], RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.8, 0.6), 2.0)),
                 b.inputs["Base Color"])
    nt.links.new(RM._mr(nt, norm, 0.5, 1.5, 0.58, 0.42), b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = "UVSrc"
    nm.inputs["Strength"].default_value = strength * 2.0
    nt.links.new(F._tex(nt, cc.outputs["Vector"], maps["nor_gl"], True, box=False).outputs["Color"],
                 nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    F.gloss(m, "S1")
    RM.sparkle(m, cell_m=0.0012, density=0.04, gloss=0.4, strength=0.1)
    return m


def _soil_material(job):
    part = job.part("soil")
    maps = job.src(part["base"])
    t = part["tint"]
    m = F.scan_dyed("FerricSoil", maps, [(0.0, tuple(c * 0.5 for c in t)), (0.6, t),
                                         (1.0, tuple(min(1.0, c * 1.45) for c in t))],
                    tile_m=0.7, uv="UVSrc", rough=(0.72, 0.95), contrast=1.1)
    fl = dict(part.get("features", [])).get("iron_flecks", {})
    RM._flecks(m, 0.0025, fl.get("density", 0.08), (0.45, 0.45, 0.47), rough=0.3, tilt=0.5)
    return m


def _petal(bm, uvl, edge_layer, base, axis, out, length, width, cup, curl, mat_index, rnd, tile_m=1.0):
    """One rigid spoon petal from `base` along `out`: a narrow claw, a
    broad blade and a rounded tip. The margins cup toward the bloom axis
    (cup x half-width) and the blade curves in toward the axis (tip offset
    curl x length). The petal is 1.5 mm thick (solidified).
      * QREdge: metres to the nearest margin.
      * UVSrc: metres, so the relief scan tiles at its real size."""
    axis, out = Vector(axis).normalized(), Vector(out).normalized()
    inner = axis - out * axis.dot(out)
    inner = inner.normalized() if inner.length > 1e-4 else axis.orthogonal().normalized()
    side = out.cross(inner).normalized()
    ns, nt = 9, 2
    ph1, ph2 = rnd.uniform(0, 6.3), rnd.uniform(0, 6.3)
    twist = math.radians(rnd.uniform(-10, 10))
    wave = rnd.uniform(0.002, 0.004)

    def half_w(s):
        claw = 0.22 + 0.78 * math.sin(0.5 * math.pi * min(1.0, s / 0.55)) ** 0.8
        tip = math.sqrt(max(0.0, 1.0 - ((s - 0.6) / 0.4) ** 2)) if s > 0.6 else 1.0
        return 0.5 * width * claw * tip

    grid = []
    for i in range(ns + 1):
        s = i / ns
        hw = max(half_w(s), 0.0015)
        row = []
        for j in range(-nt, nt + 1):
            t = j / nt
            tw = twist * s                       # the blade twists a little toward the tip
            sd = side * math.cos(tw) + inner * math.sin(tw)
            nr = inner * math.cos(tw) - side * math.sin(tw)
            ruffle = wave * math.sin(5.0 * s + ph1) * math.sin(2.2 * t + ph2) * s
            p = Vector(base) + out * (s * length) + sd * (t * hw) \
                + nr * (cup * hw * t * t + curl * length * s * s + ruffle)
            v = bm.verts.new(p)
            d = min((1.0 - abs(t)) * hw, (1.0 - s) * length) if i < ns else 0.0
            v[edge_layer] = (d, d, d, 1.0)
            row.append((v, (t * hw / tile_m, s * length / tile_m)))
        grid.append(row)
    faces = []
    for i in range(ns):
        for j in range(2 * nt):
            cs = (grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], grid[i + 1][j])
            f = bm.faces.new([c[0] for c in cs])
            f.material_index = mat_index
            f.smooth = True
            for lp, c in zip(f.loops, cs):
                lp[uvl].uv = c[1]
            f.normal_update()
            if f.normal.dot(inner) < 0:
                f.normal_flip()
            faces.append(f)
    bmesh.ops.solidify(bm, geom=faces, thickness=0.0015)
    return faces


def _sphere_uvs(bm, uvl, faces, center):
    """Cylindrical UVs in metres for a small closed blob (the boss)."""
    for f in faces:
        for lp in f.loops:
            d = lp.vert.co - center
            lp[uvl].uv = (math.atan2(d.y, d.x) * 0.012, d.z)


def _soil_disc(bm, uvl, radius, height, rnd, mat_index, rings=6, segs=24):
    """A low soil mound the rosette sits in, UVs in metres (planar)."""
    centre = bm.verts.new((0.0, 0.0, height))
    grid = []
    for k in range(1, rings + 1):
        f = k / rings
        row = []
        for s in range(segs):
            a = 2 * math.pi * s / segs
            rr = radius * f * (1.0 + 0.12 * math.sin(3 * a + 1.3) * f + rnd.uniform(-0.03, 0.03) * f)
            z = height * max(0.0, 1.0 - f ** 1.6) + (rnd.uniform(-0.002, 0.002) if k < rings else 0.0)
            row.append(bm.verts.new((rr * math.cos(a), rr * math.sin(a), z)))
        grid.append(row)
    faces = []
    for s in range(segs):
        faces.append(bm.faces.new((centre, grid[0][s], grid[0][(s + 1) % segs])))
    for k in range(rings - 1):
        for s in range(segs):
            q = (s + 1) % segs
            faces.append(bm.faces.new((grid[k][s], grid[k + 1][s], grid[k + 1][q], grid[k][q])))
    for fc in faces:
        fc.material_index = mat_index
        fc.smooth = True
        fc.normal_update()
        if fc.normal.z < 0:
            fc.normal_flip()
        for lp in fc.loops:
            lp[uvl].uv = (lp.vert.co.x, lp.vert.co.y)
    return faces


@builds("PLT_FERRIC_BLOOM")
def ferric_bloom(job):
    """VB s5 Ferric Bloom.
      * 3-5 wiry black stems rise from a rosette of narrow gunmetal
        LEAF_GLASS leaves in a red-mud soil collar.
      * Each stem ends in a cupped bloom of 6-9 rigid goethite petals
        with magnetite margins around a magnetite boss.
      * EVERY bloom axis tilts ~25 deg toward +X (the local field), so a
        patch reads like compass needles.
    The streamer must not randomise its yaw (catalog cpp_change)."""
    rnd = job.rnd
    vkey = (job.variant or {}).get("key", "A")
    n_blooms = {"A": 4, "B": 1, "C": 3}.get(vkey, 4)
    H = job.height_m
    stem_tile = job.part("stem")["relief"][2]
    mats = [_petal_material(job), _stem_material(job),
            F.leaf_glass("FerricLeaf", job.part("leaf")["tint"], cell_m=(0.003, 0.007), seed=1.0),
            _soil_material(job)]
    PET, STEM, LEAF, SOIL = range(4)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVSrc")
    edge = bm.verts.layers.float_color.new("QREdge")
    field = Vector((math.sin(math.radians(25)), 0.0, math.cos(math.radians(25))))
    soil_h = 0.025
    for k in range(n_blooms):
        az = 2 * math.pi * k / n_blooms + rnd.uniform(-0.35, 0.35)
        rad = Vector((math.cos(az), math.sin(az), 0.0))
        foot = rad * rnd.uniform(0.012, 0.03) + Vector((0, 0, soil_h * 0.5))
        frac = 1.0 if n_blooms == 1 else 1.0 - 0.3 * k / (n_blooms - 1)
        top_h = (H - 0.13) * frac
        spread = rad * rnd.uniform(0.05, 0.13)
        pts, radii = [], []
        nseg = 12
        for i in range(nseg + 1):
            u = i / nseg
            wob = Vector((math.sin(u * 6.0 + 2 * k) * 0.005, math.cos(u * 4.5 + 3 * k) * 0.005, 0.0))
            pts.append(foot + spread * (u ** 1.3) + Vector((0.07 * u ** 3, 0, (top_h - soil_h * 0.5) * u))
                       + wob)
            radii.append(0.0068 - 0.0026 * u)
        F.tube("stem", pts, radii, sides=7, mat_index=STEM, bm=bm, tile_m=stem_tile, cap_tip=False)
        ax = (field + Vector((rnd.uniform(-0.07, 0.07), rnd.uniform(-0.07, 0.07), 0.0))).normalized()
        centre = pts[-1] + ax * 0.004
        npet = rnd.randint(6, 9)
        closed = vkey == "C"
        e1 = ax.cross(Vector((0, 1, 0))).normalized()
        e2 = ax.cross(e1).normalized()
        ph0 = rnd.uniform(0, 2 * math.pi)
        for j in range(npet):
            th = ph0 + 2 * math.pi * j / npet + rnd.uniform(-0.1, 0.1)
            radial = e1 * math.cos(th) + e2 * math.sin(th)
            op = math.radians(rnd.uniform(12, 18) if closed else rnd.uniform(46, 58))
            out = (ax * math.cos(op) + radial * math.sin(op)).normalized()
            L = rnd.uniform(0.12, 0.18) * (0.6 if closed else 1.0)
            _petal(bm, uvl, edge, centre + radial * 0.006, ax, out, L, L * rnd.uniform(0.36, 0.44),
                   cup=0.5, curl=rnd.uniform(0.16, 0.22), mat_index=PET, rnd=rnd)
        boss = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.012)
        for v in boss["verts"]:
            v.co = centre + ax * 0.008 + Vector((v.co.x, v.co.y, v.co.z * 0.75))
            v[edge] = (0.0, 0.0, 0.0, 1.0)
        bfaces = list({f for v in boss["verts"] for f in v.link_faces})
        for f in bfaces:
            f.material_index = PET
            f.smooth = True
        _sphere_uvs(bm, uvl, bfaces, centre)
    nl = rnd.randint(9, 12)
    for k in range(nl):
        az = 2 * math.pi * k / nl + rnd.uniform(-0.25, 0.25)
        d = Vector((math.cos(az), math.sin(az), 0.0))
        axis = (d + Vector((0, 0, rnd.uniform(0.5, 1.0)))).normalized()
        nrm = Vector((0, 0, 1)) - axis * axis.z
        F.leaf(bm, d * 0.012 + Vector((0, 0, soil_h * 0.8)), axis, nrm, rnd.uniform(0.15, 0.25),
               width_ratio=0.17, segs=(10, 2), fold=0.3, arch=rnd.uniform(0.3, 0.5),
               twist=rnd.uniform(-25, 25), mat_index=LEAF, flip=rnd.random() < 0.5,
               profile=lambda s: F._ovate(s, 0.3, 1.3), thickness=0.0009)
    _soil_disc(bm, uvl, 0.2, soil_h, rnd, SOIL)
    obj = P.mesh_object(job.mesh, bm)
    for m in mats:
        obj.data.materials.append(m)
    a, b = P.bounds([obj])
    s = H / max(b.z - min(a.z, 0.0), 1e-3)
    if abs(s - 1.0) > 0.03:
        obj.data.transform(Matrix.Scale(s, 4))
    job.check_tris(obj)
    a, b = P.bounds([obj])
    top = Vector((b.x - 0.16, (a.y + b.y) / 2, b.z - 0.13))
    closeup = ("_detail", (top - Vector((0.16, 0.16, 0.13)), top + Vector((0.16, 0.16, 0.13))),
               (0.35, -1.0, 0.55))
    slot = F.bake(job, obj, None, res=job.tex_res)
    return F.Output(obj, [slot], extra={"closeups": [closeup]})
