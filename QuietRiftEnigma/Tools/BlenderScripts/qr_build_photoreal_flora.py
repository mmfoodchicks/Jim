"""
Quiet Rift: Enigma -- photoreal planet-native flora, ground cover and rocks
(Blender 5.x headless). Driver + registry + shared kit.

Builds every mesh in qr_flora_catalog.py (SPECIES, their built variants,
COVER, ROCKS). The catalog is the source of truth for canon, sizes,
sources, budgets and folders; this module owns HOW a mesh ships (bake,
contract checks, collision, export, manifest). WHAT each mesh looks like
lives in plug-in modules that register one builder per catalog id:

    qr_flora_plans_trees.py    trees, saplings, large plants, deadfall
    qr_flora_plans_plants.py   small plants, ground cover, rocks

so several people can add builders in parallel without touching this file.

Run headless (regenerate_all_fbx.bat runs it after the materials builder):
    blender --background --python qr_build_photoreal_flora.py
    blender --background --python qr_build_photoreal_flora.py -- TRE_GLASSBARK SM_NAT_BOULDER_BASALT
    ... -- --list                 every catalog id and which builder owns it
IDs: a SpeciesId (TRE_GLASSBARK, PLT_SmokebarkTree ...), a built variant
mesh (SM_FLR_GLASSBARK_SAPLING), a cover / rock mesh (SM_NAT_*), or a
species' primary mesh name (SM_FLR_GLASSBARK -> TRE_GLASSBARK).
Env (as for the other photoreal builders):
    QR_PREVIEW_DIR    write <mesh>.png review renders there
    QR_PREVIEW_ONLY   fast look-dev: build + render, bake only what the render
                      needs (foliage cards and decimated scans, into
                      QR_PREVIEW_DIR/_bake), export nothing, touch neither
                      Content/ nor the manifest
    QR_PREVIEW_BAKE   with QR_PREVIEW_ONLY: bake every texture set too, so
                      the preview shows the shipped textures
    QR_PREVIEW_VIEW   "x,y,z" view direction for the main render

OUTPUT CONTRACT (checked here after every builder; a failed check fails
that id, never the batch)
  * Real size in metres (UE imports cm 1:1). Species / variants / cover:
    height within 12 % of the catalog height_m. Rocks: largest dimension
    within 25 % of size_m.
  * +Z up. Origin at the base centre: bottom of the bounds at z = 0 (the
    driver drops the mesh onto z = 0; AQRHarvestableBase also sits the
    bounds-bottom on the ground). The plant's base / trunk must stand at
    x = y = 0 (the builder's job: a leaning crown may overhang).
    Rocks: the catalog "bury_m" is NOT built in; it goes to the manifest
    as "bury_cm" for the placement step (palette z_offset).
  * No sockets (no SOCKET_Grip).
  * Collision: entries whose catalog collision is 'hull' / 'box' get UCX
    hulls (trunks and rocks); plants are walk-through (none). A builder
    passes Output(collision_from=[objs]) to hull only the trunk.
  * Triangle caps (hard, excluding collision): small plant (< 1 m) 15k,
    shrub (1-4 m) 30k, tree (>= 4 m) 80k, rock 12k, landform (rock >= 4 m)
    40k. Above the catalog's own tri_budget only warns.
  * Texture sets: 1024 px; 2048 where the catalog tex_res says so.
  * Manifest (qr_pbr_pipeline.record, lock-safe): "folder" / "bucket" from
    the catalog, "kind" (flora | cover | rock), "catalog_id", "nanite"
    (rocks per catalog, trunks and leafy plants True), "harvestable",
    "fixed_yaw", "height_cm", "tris", "bury_cm" (rocks); per slot "alpha" +
    "foliage" on alpha-tested leaf cards and "tiling" + "tile_m" on
    tiling bark.

PLUG-IN API
  A plug-in is any module qr_flora_plans_<name>.py next to this file. It
  exposes BUILDERS = {catalog_id: fn} (fill it with the @builds decorator
  pattern in the two stock plug-ins) and may define register(F), which the
  driver calls with this module before reading BUILDERS. A plug-in that
  fails to import is reported and its ids fail with that error; the rest
  of the batch still runs. Two plug-ins registering the same id is an
  error for that id.
  Builder signature:   fn(job) -> Output
    job (Job): id, kind ('species' | 'variant' | 'cover' | 'rock'),
      species_id, mesh, entry (the catalog dict), variant (species variant
      dict or None), folder, height_m, size_m, seed, rnd (random.Random),
      tri_cap, tri_budget, tex_res, collision, nanite, preview_only,
      part(name) -> catalog part dict, src(key) -> downloaded source
      (polyhaven_model / polyhaven_texture / ambientcg by SOURCES key).
    Output(obj, slots, collision_from=None, extra=None): obj is ONE mesh
      object (join your parts) whose material slots are the slots' baked
      materials, in order; slots are the records the kit's bake functions
      return.
  A species builder also builds its variants: job.variant says which
  (variant "S" saplings etc.). Register a variant mesh name separately only
  to override that.

KIT (use these from builders; all honour QR_PREVIEW_ONLY)
  Materials (cached per job; colours sRGB):
    gloss(mat, stop, coat=None)            silica gloss stop S0-S3
    scan_dyed(name, maps, tint, ...)       scan re-dyed to canon colour
    leaf_glass(name, tint_stops, ...)      LEAF_GLASS stained-glass leaf
    native_bark_relief(species, maps, ...) rm.native_bark + scanned relief
    ao_node(mat, socket)                   tag the AO the bake should use
  Geometry:
    tube(name, pts, radii, sides, ...)     swept branch/stem with tile UVs
    leaf(bm, ...)                          one leaf blade (UVs into the
                                           venation scan, rim attribute)
    leaf_spray(...)                        a twig with leaves (card source)
    card(bm, ...)                          an alpha card quad
    import_scan(key, nodes)                glTF scan node(s) as one object
    decimate(obj, tris), tris(obj)
  Baking -> slot records:
    bake(job, obj, slot, res, sources=None, uv='smart'|'keep', ao=...)
        one texture set for obj (selected-to-active from `sources` when
        given: high-poly scan -> decimated mesh, normals baked from scan)
    bake_tile(job, mat, slot, circ_m, len_m, res)
        seamless tiling set (bark): baked on a cylinder of circumference
        circ_m, cross-faded along its length; UVs in tile units
    bake_cards(job, sprays, slot, res, cell_m)
        alpha-tested foliage atlas from high-poly leaf sprays
  Finishing:  finish is automatic (contract, collision, FBX, manifest,
    preview). Builders only return Output.
"""

import bpy
import bmesh
import glob
import importlib
import math
import os
import random
import sys
import time
import traceback
import zlib

import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
if __name__ == "__main__":
    # plug-ins may `import qr_build_photoreal_flora`; give them THIS module
    sys.modules.setdefault("qr_build_photoreal_flora", sys.modules[__name__])

import qr_pbr_pipeline as P  # noqa: E402
import qr_rift_materials as RM  # noqa: E402
import qr_flora_catalog as FC  # noqa: E402

SRC = "qr_build_photoreal_flora.py"
lin = RM.lin


def _env():
    return (os.environ.get("QR_PREVIEW_DIR"), bool(os.environ.get("QR_PREVIEW_ONLY")),
            os.environ.get("QR_PREVIEW_VIEW"))


# ─── Catalog ids ─────────────────────────────────────────────────────

def catalog_ids():
    """Every buildable id in build order: each species, then its extra
    built variants, then cover, then rocks."""
    out = []
    for sid, sp in FC.SPECIES.items():
        out.append(sid)
        for var in sp["variants"]:
            m = var.get("mesh")
            if var.get("build") and m and m != sp["mesh"]:
                out.append(m)
    out.extend(FC.COVER)
    out.extend(FC.ROCKS)
    return out


def _variant_owner(mesh):
    for sid, sp in FC.SPECIES.items():
        for var in sp["variants"]:
            if var.get("mesh") == mesh:
                return sid, var
    return None, None


def resolve(token):
    """CLI token -> catalog id (None if unknown). Case-insensitive."""
    ids = catalog_ids()
    low = {i.lower(): i for i in ids}
    if token.lower() in low:
        return low[token.lower()]
    for sid, sp in FC.SPECIES.items():
        if sp["mesh"].lower() == token.lower():
            return sid
    return None


# Which plug-in is expected to own each id (only for error messages and
# --list; the registry itself accepts any plug-in).
TREE_PLUGIN_IDS = (
    "TRE_GLASSBARK", "PLT_SmokebarkTree", "TRE_VELVETSPINE", "TRE_SLAGROOT", "TRE_ASTERBARK",
    "SM_FLR_GLASSBARK_SAPLING", "SM_FLR_SMOKEBARK_SAPLING",
    "PLT_SourLanternBerry", "PLT_RESIN_CHIMNEY", "PLT_MELTPOD_RIND", "PLT_RustcapFungus",
    "SM_NAT_DEADFALL_GLASSBARK", "SM_NAT_GLASSBARK_SNAG", "SM_NAT_STUMP_SMOKEBARK",
    "SM_NAT_LITTER_BRANCHES",
)


def expected_plugin(jid):
    return "qr_flora_plans_trees.py" if jid in TREE_PLUGIN_IDS else "qr_flora_plans_plants.py"


# ─── Job ─────────────────────────────────────────────────────────────

TRI_CAPS = {"small": 15000, "shrub": 30000, "tree": 80000, "rock": 12000, "landform": 40000}


class Job:
    """Everything a builder needs about one catalog id."""

    def __init__(self, jid):
        self.id = jid
        self.variant = None
        self.species_id = None
        if jid in FC.SPECIES:
            sp = FC.SPECIES[jid]
            self.kind, self.entry, self.species_id = "species", sp, jid
            self.variant = next(v for v in sp["variants"] if v.get("mesh") == sp["mesh"])
            self.mesh = sp["mesh"]
        elif jid in FC.COVER:
            self.kind, self.entry, self.mesh = "cover", FC.COVER[jid], jid
        elif jid in FC.ROCKS:
            self.kind, self.entry, self.mesh = "rock", FC.ROCKS[jid], jid
        else:
            sid, var = _variant_owner(jid)
            if sid is None:
                raise KeyError("not a catalog id: %s" % jid)
            self.kind, self.entry, self.species_id, self.variant = "variant", FC.SPECIES[sid], sid, var
            self.mesh = jid
        e = self.entry
        if self.kind == "rock":
            self.folder = e.get("folder", FC.FOLDER_ROCKS)
            self.size_m = float(e["size_m"])
            self.height_m = None
            self.nanite = bool(e.get("nanite", False))
            cls = "landform" if self.size_m >= 4.0 else "rock"
        else:
            self.folder = e.get("folder", FC.FOLDER_FLORA)
            self.height_m = float(self.variant["height_m"] if self.variant else e["height_m"])
            self.size_m = None
            self.nanite = self.height_m >= 1.0          # leafy geometry / trunks
            cls = "tree" if self.height_m >= 4.0 else ("shrub" if self.height_m >= 1.0 else "small")
        self.tri_class = cls
        self.tri_cap = TRI_CAPS[cls]
        self.tri_budget = int(e.get("tri_budget", self.tri_cap))
        self.tex_res = int(e.get("tex_res", 1024))
        if self.variant is not None and self.variant.get("role") == "dressing":
            self.tex_res = min(self.tex_res, 1024)
        self.collision = e.get("collision", "none")
        if self.variant is not None and self.kind == "variant" and self.height_m < 3.0:
            self.collision = "none"                    # saplings: walk-through
        self.seed = int(self.variant["seed"]) if self.variant and "seed" in self.variant \
            else zlib.crc32(self.mesh.encode()) % 100000
        self.rnd = random.Random(self.seed)
        self.preview_dir, self.preview_only, self.view = _env()
        self.notes = []

    # convenience
    def part(self, name):
        for p in self.entry.get("parts", []):
            if p["part"] == name:
                return p
        raise KeyError("%s has no part %r" % (self.id, name))

    def src(self, key, res=None):
        return source(key, res or ("2k" if self.tex_res >= 2048 else "1k"))

    def note(self, msg):
        print("  [%s] %s" % (self.id, msg))
        self.notes.append(msg)

    def check_tris(self, obj_or_objs, label="mesh"):
        """Call before an expensive bake: raises if over the hard cap."""
        n = tris(obj_or_objs)
        if n > self.tri_cap:
            raise RuntimeError("%s: %s has %d tris, over the %s cap %d"
                               % (self.id, label, n, self.tri_class, self.tri_cap))
        if n > self.tri_budget:
            self.note("%s %d tris is over the catalog budget %d (cap %d)"
                      % (label, n, self.tri_budget, self.tri_cap))
        return n


class Output:
    def __init__(self, obj, slots, collision_from=None, extra=None):
        self.obj = obj
        self.slots = slots
        self.collision_from = collision_from
        self.extra = extra or {}


# ─── Sources ─────────────────────────────────────────────────────────

def source(key, res="1k"):
    """SOURCES key -> downloaded path / map dict (cached in QRArtCache).
    'ph:'  model -> .gltf path (2k glTF: the catalog measured those)
    'pht:' texture -> {diff, nor_gl, rough, arm, ao}
    'acg:' ambientCG -> {diff, nor_gl, rough, ao, disp ...}"""
    if key not in FC.SOURCES:
        raise KeyError("source %s is not in qr_flora_catalog.SOURCES (credit it first)" % key)
    site, aid = key.split(":", 1)
    if site == "ph":
        return P.polyhaven_model(aid, "2k")
    if site == "pht":
        return P.polyhaven_texture(aid, res)
    if site == "acg":
        return P.ambientcg(aid, res.upper())
    raise KeyError(key)


def gltf_images(gltf_path):
    """{'diff', 'nor_gl', 'arm'} image paths shipped with a Poly Haven glTF."""
    d = os.path.join(os.path.dirname(gltf_path), "textures")
    out = {}
    for f in sorted(os.listdir(d)) if os.path.isdir(d) else []:
        fl = f.lower()
        for k in ("diff", "nor_gl", "arm", "rough", "ao"):
            if "_%s_" % k in fl or fl.endswith("_%s.jpg" % k) or fl.endswith("_%s.png" % k):
                out.setdefault(k, os.path.join(d, f))
    return out


# ─── Materials ───────────────────────────────────────────────────────

_MATS = {}


def _reset():
    P.reset_scene()
    RM.clear_cache()
    _MATS.clear()


def _cached(key, fn):
    if key not in _MATS:
        _MATS[key] = fn()
    return _MATS[key]


def gloss(mat, stop, coat=None):
    """Apply a silica gloss stop (FC.GLOSS) -- coat override (w, r)."""
    c = coat if coat is not None else FC.GLOSS[stop]["coat"]
    if c:
        RM.glaze(mat, c)
    return mat


def ao_node(mat, socket):
    """Mark `socket` (float, 1 = open) as the material's ambient occlusion:
    bake() writes it into ORM.R (multiplied with geometric AO for ao='both')."""
    nt = mat.node_tree
    n = nt.nodes.new("ShaderNodeMath")
    n.name = n.label = "QR_AO"
    n.operation = 'MULTIPLY'
    n.inputs[1].default_value = 1.0
    nt.links.new(socket, n.inputs[0])
    return mat


def _tex(nt, vec, path, non_color=False, box=True):
    n = nt.nodes.new("ShaderNodeTexImage")
    n.image = P._img(path, non_color)
    if box:
        n.projection = 'BOX'
        n.projection_blend = 0.25
    if vec is not None:
        nt.links.new(vec, n.inputs["Vector"])
    return n


def _ramp_stops(tint):
    """Catalog tint -> ramp stops [(pos, linear rgb)]."""
    if isinstance(tint[0], (int, float)):
        return [(0.0, lin(tint)), (1.0, lin(tint))]
    return [(p, lin(c)) for p, c in tint]


def scan_dyed(name, maps, tint, tile_m=1.0, coord="Object", uv=None, rough=(0.6, 0.9),
              normal_strength=1.0, contrast=1.0, metal=0.0):
    """A scanned texture set re-dyed to canon colour (the catalog's "scan
    supplies relief, canon supplies colour" rule): diffuse -> luminance,
    normalised to its mean, mapped through the tint ramp; scan roughness
    remapped into `rough`; scan normal kept. tile_m = metres per repeat
    (object coordinates, box projected) or, with uv='<layer>', UV units
    per repeat. AO from the scan (ao/arm map) is tagged for bake()."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    if uv:
        src = nt.nodes.new("ShaderNodeUVMap")
        src.uv_map = uv
        vin = src.outputs["UV"]
    else:
        tc = nt.nodes.new("ShaderNodeTexCoord")
        vin = tc.outputs[coord]
    mp = nt.nodes.new("ShaderNodeMapping")
    s = 1.0 / max(tile_m, 1e-4)
    mp.inputs["Scale"].default_value = (s, s, s)
    nt.links.new(vin, mp.inputs["Vector"])
    vec = mp.outputs["Vector"]
    box = uv is None
    d = _tex(nt, vec, maps["diff"], box=box)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    mean = max(RM._scan_grey(maps["diff"]), 1e-3)
    # luminance / mean, contrast about 1, then to 0..1 ramp position
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], mean)
    pos = RM._madd(nt, RM._math(nt, 'SUBTRACT', norm, 1.0), 0.5 * contrast, 0.5)
    stops = _ramp_stops(tint)
    col = RM._ramp(nt, RM._math(nt, 'MAXIMUM', RM._math(nt, 'MINIMUM', pos, 1.0), 0.0), stops)
    # keep the scan's fine light/dark inside each ramp band
    col = RM._scale_col(nt, col, RM._madd(nt, norm, 0.35, 0.65))
    nt.links.new(col, b.inputs["Base Color"])
    rmap = maps.get("rough")
    if rmap:
        r = _tex(nt, vec, rmap, True, box=box)
        nt.links.new(RM._mr(nt, r.outputs["Color"], 0.0, 1.0, rough[0], rough[1]), b.inputs["Roughness"])
    elif maps.get("arm"):
        a = _tex(nt, vec, maps["arm"], True, box=box)
        sep = RM._sep(nt, a.outputs["Color"])
        nt.links.new(RM._mr(nt, sep.outputs["Green"], 0.0, 1.0, rough[0], rough[1]), b.inputs["Roughness"])
    else:
        b.inputs["Roughness"].default_value = sum(rough) / 2
    b.inputs["Metallic"].default_value = metal
    if maps.get("nor_gl") and normal_strength > 0:
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = normal_strength
        if uv:
            nm.uv_map = uv
        nt.links.new(_tex(nt, vec, maps["nor_gl"], True, box=box).outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    aomap = maps.get("ao")
    if aomap:
        ao_node(m, _tex(nt, vec, aomap, True, box=box).outputs["Color"])
    elif maps.get("arm"):
        a = _tex(nt, vec, maps["arm"], True, box=box)
        ao_node(m, RM._sep(nt, a.outputs["Color"]).outputs["Red"])
    return m


def _first_bump_normal(nt, b):
    """The Normal input at the root of the BSDF's bump chain (unlinked)."""
    sock = b.inputs["Normal"]
    seen = 0
    while sock.is_linked and seen < 32:
        node = sock.links[0].from_node
        if node.type != 'BUMP':
            return None
        sock = node.inputs["Normal"]
        seen += 1
    return sock


def native_bark_relief(species, maps, strength=0.35, scan_tile=1.0, uv="UVSrc", key="",
                       lum_amount=0.25):
    """rm.native_bark(species, axis='Z') -- the same bark the felled logs
    wear (qr_build_photoreal_materials.wood_log) -- with a scanned bark set
    laid under it: the scan normal at `strength` feeds the root of the
    procedural bump chain and the scan luminance modulates the colour by
    +-lum_amount, so the bark gets real macro relief. The scan is mapped in
    UV units (`scan_tile` UV units per repeat): use on tile-UV'd tubes and
    on the bake_tile cylinder. AO from the scan is tagged for the bake."""
    base = RM.native_bark(species, key="Tree" + key, axis='Z')
    m = base.copy()
    m.name = "BarkRelief_%s%s" % (species, key)
    nt = m.node_tree
    b = RM._principled(m)
    src = nt.nodes.new("ShaderNodeUVMap")
    src.uv_map = uv
    mp = nt.nodes.new("ShaderNodeMapping")
    s = 1.0 / scan_tile
    mp.inputs["Scale"].default_value = (s, s, 1.0)
    nt.links.new(src.outputs["UV"], mp.inputs["Vector"])
    vec = mp.outputs["Vector"]
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = uv
    nm.inputs["Strength"].default_value = strength
    nt.links.new(_tex(nt, vec, maps["nor_gl"], True, box=False).outputs["Color"], nm.inputs["Color"])
    root = _first_bump_normal(nt, b)
    if root is not None:
        nt.links.new(nm.outputs["Normal"], root)
    else:
        nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    d = _tex(nt, vec, maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    norm = RM._math(nt, 'DIVIDE', bw.outputs["Val"], max(RM._scan_grey(maps["diff"]), 1e-3))
    fac = RM._madd(nt, RM._math(nt, 'SUBTRACT', norm, 1.0), lum_amount, 1.0)
    col = RM._color_socket(nt, b)
    nt.links.new(RM._scale_col(nt, col, RM._math(nt, 'MAXIMUM', fac, 0.4)), b.inputs["Base Color"])
    if maps.get("ao"):
        ao_node(m, _tex(nt, vec, maps["ao"], True, box=False).outputs["Color"])
    return m


# Venation scan: one whole leaf of Poly Haven anthurium_botany_01 (2k
# diffuse atlas, pixel coords, y down): petiole junction, tip, and the
# blade measured on the straightened leaf every 0.1 of its length --
# upper / lower half-width and the (curved) midrib offset, px. Leaves map
# their outline onto this blade (inset 8 %), so the real venation
# (midrib, secondaries, areole relief) follows any leaf shape.
VENATION = {
    "source": "ph:anthurium_botany_01",
    "base_px": (146.0, 206.0), "tip_px": (918.0, 336.0), "size": 2048.0,
    "upper": (0, 20, 60, 100, 125, 145, 155, 150, 120, 75, 0),
    "lower": (0, 40, 90, 125, 150, 165, 165, 140, 100, 50, 0),
    "mid": (0, 12, 22, 25, 22, 15, 6, -2, -4, -2, 0),
    "inset": 0.88,
}


def _interp(tab, s):
    s = min(max(s, 0.0), 1.0) * (len(tab) - 1)
    i = min(int(s), len(tab) - 2)
    f = s - i
    return tab[i] * (1 - f) + tab[i + 1] * f


def _venation_uv(s, t):
    """Leaf coords (s 0..1 base->tip, t -1..1 across, outline-normalised)
    -> UV in the venation atlas."""
    V = VENATION
    bx, by = V["base_px"]
    tx, ty = V["tip_px"]
    ax, ay = tx - bx, ty - by
    L = math.hypot(ax, ay)
    px, py = -ay / L, ax / L                 # +t = the scan's lower half
    half = _interp(V["lower"] if t > 0 else V["upper"], s) * V["inset"]
    off = _interp(V["mid"], s) + t * half
    x = bx + ax * s + px * off
    y = by + ay * s + py * off
    return (x / V["size"], 1.0 - y / V["size"])


def venation_maps():
    """{'diff', 'nor_gl', 'veins'}: the venation scan plus a derived vein
    mask (luminance high-pass of the diffuse: the light secondary veins and
    the midrib flanks), computed once into the art cache. The mask is
    thickened (max filter + blur) so the midrib and secondaries survive the
    ~5x minification onto a game-size leaf atlas instead of aliasing away."""
    maps = dict(gltf_images(source(VENATION["source"])))
    out = os.path.join(P.CACHE, "derived", "anthurium_botany_01_veins_thick_2k.png")
    if not os.path.exists(out):
        im = bpy.data.images.load(maps["diff"], check_existing=True)
        w, h = im.size
        px = np.empty(w * h * 4, np.float32)
        im.pixels.foreach_get(px)
        rgb = np.power(np.clip(px.reshape(h, w, 4)[..., :3], 0, 1), 2.2)
        lum = rgb @ np.array([0.2126, 0.7152, 0.0722], np.float32)
        k = 9                                     # box blur radius (px) via integral image
        ii = np.pad(lum, ((k + 1, k), (k + 1, k)), mode='edge').cumsum(0).cumsum(1)
        blur = (ii[2 * k + 1:, 2 * k + 1:] - ii[:-2 * k - 1, 2 * k + 1:] - ii[2 * k + 1:, :-2 * k - 1]
                + ii[:-2 * k - 1, :-2 * k - 1]) / float((2 * k + 1) ** 2)
        mask = np.clip((lum - blur[:h, :w] - 0.006) / 0.012, 0.0, 1.0)
        thick = mask.copy()
        for _ in range(3):                        # max filter, radius 3 px
            t = thick.copy()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                t = np.maximum(t, np.roll(np.roll(thick, dy, 0), dx, 1))
            thick = t
        k = 2
        ii = np.pad(thick, ((k + 1, k), (k + 1, k)), mode='edge').cumsum(0).cumsum(1)
        mask = (ii[2 * k + 1:, 2 * k + 1:] - ii[:-2 * k - 1, 2 * k + 1:] - ii[2 * k + 1:, :-2 * k - 1]
                + ii[:-2 * k - 1, :-2 * k - 1])[:h, :w] / float((2 * k + 1) ** 2)
        o = bpy.data.images.new("venation_mask", w, h, alpha=False)
        o.colorspace_settings.name = 'Non-Color'
        o.pixels.foreach_set(np.dstack([mask, mask, mask, np.ones_like(mask)]).reshape(-1))
        P._save_png(o, out)
    maps["veins"] = out
    return maps


def _ovate(s, smax=0.4, tip=1.6):
    """Leaf half-width profile, 1.0 at s = smax, 0 at both ends."""
    s = min(max(s, 0.0), 1.0)
    if s <= smax:
        return math.sin(0.5 * math.pi * s / smax) ** 0.7
    u = (s - smax) / (1.0 - smax)
    return max(0.0, 1.0 - u ** tip) ** 0.9


def leaf_glass(name, tint_stops, uv="UVSrc", cell_m=(0.004, 0.012), coat=None, tile_mul=1.0,
               vein_mul=0.62, seed=0.0, rim=True):
    """LEAF_GLASS (catalog): prismatic cellulose panes walled with opal,
    venation from the anthurium scan, opal light-pipe veins.
      * panes = Voronoi areoles 4-12 mm (object space, real size), each a
        flat facet tilted 2-6 deg (mosaic glints) whose hue is picked from
        the species' tint stops -- neighbours differ like stained glass;
        the scan's own luminance mottles each pane (real cell detail)
      * veins = the scan's midrib + secondaries (luminance threshold) and
        the pane walls (Voronoi edges): darker, greyer, glossier, raised
      * margin (rim attribute) paler: thin opal
      * clear coat S2 on panes, more on veins (the opal walls)
    Leaves must carry the UV layer `uv` mapped by leaf() into the scan."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    maps = venation_maps()
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = uv
    d = _tex(nt, uvn.outputs["UV"], maps["diff"], box=False)
    bw = nt.nodes.new("ShaderNodeRGBToBW")
    nt.links.new(d.outputs["Color"], bw.inputs["Color"])
    lum = bw.outputs["Val"]
    norm = RM._math(nt, 'DIVIDE', lum, 0.05)                   # blade mean (linear, measured)
    vm = _tex(nt, uvn.outputs["UV"], maps["veins"], True, box=False)
    major = RM._mr(nt, vm.outputs["Color"], 0.15, 0.8, smooth=True)   # midrib + secondaries
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Location"].default_value = (seed * 1.7, seed * 0.3, seed * 2.9)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    cell = sum(cell_m) / 2.0
    vo = RM._voronoi(nt, mp.outputs["Vector"], cell, 'F1', 0.9)
    ve = RM._voronoi(nt, mp.outputs["Vector"], cell, 'DISTANCE_TO_EDGE', 0.9)
    rnd = RM._sep(nt, vo.outputs["Color"])
    stops = _ramp_stops(tint_stops)
    # neighbouring panes are related (pigment patches ~3 cm) but each
    # still jitters its own hue: stained glass, not confetti
    patch = nt.nodes.new("ShaderNodeTexNoise")
    patch.inputs["Scale"].default_value = 1.0 / 0.03
    patch.inputs["Detail"].default_value = 2.0
    nt.links.new(mp.outputs["Vector"], patch.inputs["Vector"])
    hue = RM._mix_f(nt, 0.45, RM._mr(nt, patch.outputs["Fac"], 0.3, 0.7), rnd.outputs["Red"])
    pane = RM._ramp(nt, hue, stops)
    pane = RM._scale_col(nt, pane, RM._madd(nt, rnd.outputs["Green"], 0.3, 0.85))
    pane = RM._scale_col(nt, pane, RM._math(nt, 'MINIMUM', RM._madd(nt, norm, 0.45, 0.55), 1.6))
    # pane walls: 0.4-1.2 mm lines between areoles
    wall = RM._mr(nt, ve.outputs["Distance"], 0.03, 0.09, 1.0, 0.0, smooth=True)
    vein = RM._math(nt, 'MAXIMUM', major, RM._math(nt, 'MULTIPLY', wall, 0.55))
    hs = nt.nodes.new("ShaderNodeHueSaturation")
    hs.inputs["Saturation"].default_value = 0.5
    hs.inputs["Value"].default_value = vein_mul
    nt.links.new(pane, hs.inputs["Color"])
    col = RM._mix_rgb(nt, vein, pane, hs.outputs["Color"])
    if rim:
        vc = nt.nodes.new("ShaderNodeVertexColor")
        vc.layer_name = "QRRim"
        edge = RM._math(nt, 'MULTIPLY', RM._mr(nt, RM._sep(nt, vc.outputs["Color"]).outputs["Red"],
                                               0.35, 1.0, smooth=True), 0.4)
        col = RM._mix_rgb(nt, edge, col, RM._scale_col(nt, pane, RM._madd(nt, rnd.outputs["Blue"], 0.0, 1.25)))
    nt.links.new(col, b.inputs["Base Color"])
    r = RM._madd(nt, rnd.outputs["Blue"], 0.13, 0.32)
    nt.links.new(RM._mix_f(nt, vein, r, 0.12), b.inputs["Roughness"])
    # normals: scan relief -> pane facet tilt -> raised veins
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nm.uv_map = uv
    nm.inputs["Strength"].default_value = 0.6 * tile_mul
    nt.links.new(_tex(nt, uvn.outputs["UV"], maps["nor_gl"], True, box=False).outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    dirv = nt.nodes.new("ShaderNodeVectorMath")
    dirv.operation = 'SUBTRACT'
    nt.links.new(vo.outputs["Color"], dirv.inputs[0])
    dirv.inputs[1].default_value = (0.5, 0.5, 0.5)
    rel = nt.nodes.new("ShaderNodeVectorMath")
    rel.operation = 'SUBTRACT'
    nt.links.new(mp.outputs["Vector"], rel.inputs[0])
    nt.links.new(vo.outputs["Position"], rel.inputs[1])
    dot = nt.nodes.new("ShaderNodeVectorMath")
    dot.operation = 'DOT_PRODUCT'
    nt.links.new(rel.outputs[0], dot.inputs[0])
    nt.links.new(dirv.outputs[0], dot.inputs[1])
    tilt = RM._math(nt, 'MULTIPLY', dot.outputs["Value"], 1.0 / cell)
    RM._chain_normal(nt, b, tilt, 0.5, distance=cell * 0.12)
    RM._chain_normal(nt, b, vein, 0.25, distance=0.0004)
    c = coat or FC.GLOSS["S2"]["coat"]
    RM._coat_mask(nt, b, RM._mix_f(nt, vein, c[0], min(1.0, c[0] + 0.3)), c[1])
    b.inputs["IOR"].default_value = 1.45
    return m


# ─── Geometry ────────────────────────────────────────────────────────

def tris(objs):
    objs = objs if isinstance(objs, (list, tuple)) else [objs]
    n = 0
    for o in objs:
        if o and o.type == 'MESH':
            for p in o.data.polygons:
                n += len(p.vertices) - 2
    return n


def _frames(pts):
    """Parallel-transport frames (tangent, normal, binormal) along a
    polyline: no twisting of the swept rings."""
    pts = [Vector(p) for p in pts]
    n = len(pts)
    tans = []
    for i in range(n):
        if i == 0:
            t = pts[1] - pts[0]
        elif i == n - 1:
            t = pts[-1] - pts[-2]
        else:
            t = (pts[i + 1] - pts[i - 1])
        tans.append(t.normalized())
    up = Vector((0, 0, 1)) if abs(tans[0].z) < 0.95 else Vector((1, 0, 0))
    nrm = tans[0].cross(up).normalized()
    frames = []
    for i in range(n):
        if i > 0:
            q = tans[i - 1].rotation_difference(tans[i])
            nrm = (q @ nrm).normalized()
        frames.append((tans[i], nrm, tans[i].cross(nrm).normalized()))
    return frames


def tube(name, pts, radii, sides=8, mat_index=0, bm=None, uv="UVSrc", tile_m=1.0, u_wrap=None,
         v0=0.0, cap_tip=True, rfun=None, seam_angle=0.0):
    """Sweep a ring along a polyline (branches, stems, stalks) with UVs in
    TILE units: v = distance along / tile_m (+v0), u = arc length / tile_m,
    or exactly u_wrap repeats around (seamless; use on thick limbs).
    rfun(i, theta) -> radius multiplier (root flare lobes, ribs).
    Into `bm` if given (returns None), else a new object."""
    own = bm is None
    if own:
        bm = bmesh.new()
    uvl = bm.loops.layers.uv.get(uv) or bm.loops.layers.uv.new(uv)
    fr = _frames(pts)
    rings, vcoord = [], []
    dist = 0.0
    for i, p in enumerate(pts):
        if i:
            dist += (Vector(pts[i]) - Vector(pts[i - 1])).length
        vcoord.append(v0 + dist / tile_m)
        t, nrm, bn = fr[i]
        ring = []
        for s in range(sides):
            th = 2 * math.pi * s / sides + seam_angle
            r = radii[i] * (rfun(i, th) if rfun else 1.0)
            ring.append(bm.verts.new(Vector(p) + (nrm * math.cos(th) + bn * math.sin(th)) * r))
        rings.append(ring)
    # u per ring (arc length at that ring, or exactly u_wrap repeats), so
    # neighbouring bands agree on every shared ring: the only seam is s = 0
    cu = [u_wrap if u_wrap else 2 * math.pi * r / tile_m for r in radii]
    for i in range(len(pts) - 1):
        for s in range(sides):
            q = s + 1
            f = bm.faces.new((rings[i][s], rings[i][q % sides], rings[i + 1][q % sides], rings[i + 1][s]))
            f.material_index = mat_index
            f.smooth = True
            a0, a1 = s / sides, q / sides
            for lp, uvv in zip(f.loops, ((cu[i] * a0, vcoord[i]), (cu[i] * a1, vcoord[i]),
                                         (cu[i + 1] * a1, vcoord[i + 1]), (cu[i + 1] * a0, vcoord[i + 1]))):
                lp[uvl].uv = uvv
    if cap_tip and radii[-1] > 1e-5:
        tip = bm.verts.new(Vector(pts[-1]) + fr[-1][0] * radii[-1] * 0.8)
        cu = u_wrap if u_wrap else 2 * math.pi * radii[-1] / tile_m
        for s in range(sides):
            q = (s + 1) % sides
            f = bm.faces.new((rings[-1][s], rings[-1][q], tip))
            f.material_index = mat_index
            f.smooth = True
            for lp, uvv in zip(f.loops, ((cu * s / sides, vcoord[-1]), (cu * (s + 1) / sides, vcoord[-1]),
                                         (cu * (s + 0.5) / sides, vcoord[-1] + radii[-1] / tile_m))):
                lp[uvl].uv = uvv
    if own:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        return P.mesh_object(name, bm)
    return None


def leaf(bm, base, axis, normal, length, width_ratio=0.6, segs=(8, 3), fold=0.15, arch=0.12,
         twist=0.0, curl=0.0, mat_index=0, uv="UVSrc", flip=False, profile=None, thickness=0.0):
    """One leaf blade (opaque geometry): base at `base`, midrib along
    `axis`, upper face toward `normal`. width_ratio = max width / length.
    fold = V-fold depth along the midrib (x half-width), arch = droop of
    the tip (x length), curl = margins rolled up (x half-width), twist =
    degrees about the midrib at the tip. UVs map the blade outline onto
    the venation scan (VENATION); flip mirrors it. Vertex attribute QRRim
    = 1 on the margin (leaf_glass pales it). profile(s) -> half-width
    multiplier (default ovate). thickness > 0 makes it a thin solid, so it
    shows from below on an opaque one-sided material."""
    axis = Vector(axis).normalized()
    nrm = Vector(normal)
    nrm = (nrm - axis * nrm.dot(axis)).normalized()
    side = axis.cross(nrm).normalized()
    uvl = bm.loops.layers.uv.get(uv) or bm.loops.layers.uv.new(uv)
    rim = bm.verts.layers.float_color.get("QRRim") or bm.verts.layers.float_color.new("QRRim")
    ns, nt = segs
    prof = profile or (lambda s: _ovate(s, 0.42))
    hw = 0.5 * width_ratio * length

    def point(s, t):
        w = max(prof(s), 0.0) * hw
        x = t * w
        z = abs(t) * fold * w + t * t * curl * w - arch * length * s * s
        tw = math.radians(twist) * s
        xr, zr = x * math.cos(tw) - z * math.sin(tw), x * math.sin(tw) + z * math.cos(tw)
        return Vector(base) + axis * (s * length) + side * xr + nrm * zr

    on, off = (1.0, 1.0, 1.0, 1.0), (0.0, 0.0, 0.0, 1.0)
    vbase = bm.verts.new(point(0.0, 0.0))
    vbase[rim] = off
    vtip = bm.verts.new(point(1.0, 0.0))
    vtip[rim] = on
    rows = []
    for i in range(1, ns):
        s = i / ns
        row = []
        for j in range(-nt, nt + 1):
            t = j / nt
            v = bm.verts.new(point(s, t))
            v[rim] = on if abs(j) == nt else off
            row.append((v, s, -t if flip else t))
        rows.append(row)
    faces = []

    def face(corners):
        f = bm.faces.new([c[0] for c in corners])
        f.material_index = mat_index
        f.smooth = True
        for lp, c in zip(f.loops, corners):
            lp[uvl].uv = _venation_uv(c[1], c[2])
        faces.append(f)

    b0, t1 = (vbase, 0.0, 0.0), (vtip, 1.0, 0.0)
    for j in range(2 * nt):
        face([b0, rows[0][j + 1], rows[0][j]])
        face([rows[-1][j], rows[-1][j + 1], t1])
    for i in range(len(rows) - 1):
        for j in range(2 * nt):
            face([rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]])
    for f in faces:
        f.normal_update()
        if f.normal.dot(nrm) < 0:
            f.normal_flip()
    if thickness > 0:
        bmesh.ops.solidify(bm, geom=faces, thickness=thickness)
    return faces


def leaf_spray(name, rnd, length=0.42, n_leaves=(12, 18), leaf_len=(0.06, 0.10), width_ratio=0.62,
               twig_r=(0.0035, 0.0012), leaf_mat=0, twig_mat=1, droop=0.05, spread_deg=(35, 65),
               petiole=(0.008, 0.016), profile=None, fold=0.12, arch=0.10, uv="UVSrc", z_jitter=0.012,
               terminal=True):
    """A twig with alternate leaves, laid along +Y from the origin, upper
    leaf faces toward +Z: the high-poly source of a foliage card (see
    bake_cards). Returns one object with two material indices (leaf, twig)."""
    bm = bmesh.new()
    nseg = 10
    pts = []
    bend = rnd.uniform(-0.04, 0.04)
    for i in range(nseg + 1):
        u = i / nseg
        pts.append(Vector((bend * math.sin(math.pi * u) + rnd.uniform(-0.002, 0.002), u * length,
                           -droop * u * u)))
    radii = [twig_r[0] + (twig_r[1] - twig_r[0]) * (i / nseg) for i in range(nseg + 1)]
    tube(name, pts, radii, sides=5, mat_index=twig_mat, bm=bm, uv=uv, tile_m=0.05)
    n = rnd.randint(*n_leaves)
    for k in range(n):
        u = 0.12 + 0.86 * (k / max(1, n - 1)) + rnd.uniform(-0.02, 0.02)
        u = min(u, 0.98)
        i = min(int(u * nseg), nseg - 1)
        f = u * nseg - i
        p = pts[i].lerp(pts[i + 1], f)
        tdir = (pts[i + 1] - pts[i]).normalized()
        sgn = 1 if k % 2 == 0 else -1
        ang = math.radians(rnd.uniform(*spread_deg)) * sgn
        # leaf axis: rotate the twig direction in the spray plane, lift a little
        ax = Matrix.Rotation(-ang, 3, 'Z') @ tdir
        ax.z += rnd.uniform(-0.15, 0.25)
        ax.normalize()
        L = rnd.uniform(*leaf_len) * (0.75 + 0.25 * min(1.0, u * 1.6))
        pl = rnd.uniform(*petiole)
        p0 = p + ax * pl
        tube(name, [p, p0], [twig_r[1] * 0.8, twig_r[1] * 0.6], sides=4, mat_index=twig_mat, bm=bm,
             uv=uv, tile_m=0.05, cap_tip=False)
        nrm = Vector((rnd.uniform(-0.25, 0.25), rnd.uniform(-0.25, 0.25), 1.0))
        p0 = p0 + Vector((0, 0, rnd.uniform(-z_jitter, z_jitter)))
        leaf(bm, p0, ax, nrm, L, width_ratio * rnd.uniform(0.88, 1.08), segs=(8, 3), fold=fold,
             arch=arch * rnd.uniform(0.5, 1.4), twist=rnd.uniform(-18, 18), curl=rnd.uniform(-0.04, 0.08),
             mat_index=leaf_mat, uv=uv, flip=rnd.random() < 0.5, profile=profile)
    if terminal:
        tdir = (pts[-1] - pts[-2]).normalized()
        L = leaf_len[0] * 0.8
        leaf(bm, pts[-1], tdir, Vector((0, 0, 1)), L, width_ratio, segs=(8, 3), fold=fold, arch=arch * 0.5,
             mat_index=leaf_mat, uv=uv)
    bmesh.ops.recalc_face_normals(bm, faces=[f for f in bm.faces if f.material_index == twig_mat])
    return P.mesh_object(name, bm)


def card(bm, uv_rect, origin, right, up, size, bend=0.12, mat_index=0, uv="UVSrc"):
    """One foliage card: a square of side `size` whose bottom-centre is at
    origin, spanning +-right/2 and `up`, folded along its centre line by
    `bend` (x size, toward the card normal) so it has volume edge-on.
    uv_rect (u0, v0, u1, v1) = the spray's cell in the atlas."""
    uvl = bm.loops.layers.uv.get(uv) or bm.loops.layers.uv.new(uv)
    r = Vector(right).normalized()
    u = Vector(up).normalized()
    n = r.cross(u).normalized()
    o = Vector(origin)
    u0, v0, u1, v1 = uv_rect
    um = (u0 + u1) / 2
    pts = []
    for (a, b, cu, cv) in ((-0.5, 0.0, u0, v0), (0.0, 0.0, um, v0), (0.5, 0.0, u1, v0),
                           (0.5, 1.0, u1, v1), (0.0, 1.0, um, v1), (-0.5, 1.0, u0, v1)):
        lift = bend * size * (1.0 - abs(a) * 2.0) * 0.5
        pts.append((o + r * (a * size) + u * (b * size) + n * lift, (cu, cv)))
    vs = [bm.verts.new(p) for p, _ in pts]
    faces = []
    for idx in ((0, 1, 4, 5), (1, 2, 3, 4)):
        f = bm.faces.new([vs[i] for i in idx])
        f.material_index = mat_index
        f.smooth = True
        for lp, i in zip(f.loops, idx):
            lp[uvl].uv = pts[i][1]
        faces.append(f)
    return faces


def import_scan(key, nodes=None):
    """Import a Poly Haven glTF (SOURCES key 'ph:<id>'), keep only the
    named node(s) (catalog scan_node), apply transforms, join, and return
    the object. The importer's materials stay (export_scan_textures /
    bake read them)."""
    path = source(key)
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    want = [nodes] if isinstance(nodes, str) else nodes
    keep = []
    for o in new:
        if o.type == 'MESH' and (not want or o.name in want or o.name.split(".")[0] in want):
            keep.append(o)
    if want and not keep:
        names = sorted(o.name for o in new if o.type == 'MESH')
        raise RuntimeError("%s: none of %s in the glTF (has %s)" % (key, want, names))
    for o in keep:
        mw = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = mw
    for o in new:
        if o not in keep:
            bpy.data.objects.remove(o, do_unlink=True)
    obj = P.join(keep, keep[0].name.split(".")[0])
    P.apply_all(obj)
    # glTF splits vertices at every UV seam; weld them (UVs live on the
    # loops and survive) so decimation and smooth normals see one surface
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.to_mesh(obj.data)
    bm.free()
    return obj


def decimate(obj, target_tris):
    """Collapse-decimate to about target_tris (no-op if already under)."""
    n = tris(obj)
    if n <= target_tris:
        return obj
    d = obj.modifiers.new("Dec", 'DECIMATE')
    d.ratio = max(0.001, target_tris / n)
    d.use_collapse_triangulate = True
    P.apply_all(obj)
    return obj


def drop_to_ground(obj):
    mn, mx = P.bounds([obj])
    obj.data.transform(Matrix.Translation((0, 0, -mn.z)))
    return P.bounds([obj])


# ─── Baking ──────────────────────────────────────────────────────────

def _slot_names(job, slot):
    """(material name, texture base) for a slot of job.mesh."""
    if slot:
        return "M_%s_%s" % (job.mesh, slot), "T_%s_%s" % (job.mesh, slot)
    return "M_%s" % job.mesh, "T_%s" % job.mesh


def _tex_dir(job):
    if job.preview_only:
        return os.path.join(job.preview_dir or os.path.join(HERE, "_preview"), "_bake")
    return os.path.join(P.MESH_ROOT, job.folder, "Textures")


def _rel(path):
    return os.path.relpath(path, P.MESH_ROOT).replace("\\", "/")


def _prep_scene_bake(samples=1, margin=8):
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.device = 'CPU'
    sc.cycles.samples = samples
    sc.render.bake.margin = margin
    sc.render.bake.target = 'IMAGE_TEXTURES'
    sc.render.bake.normal_space = 'TANGENT'
    sc.render.bake.normal_r = 'POS_X'
    sc.render.bake.normal_g = 'NEG_Y'      # DirectX for UE
    sc.render.bake.normal_b = 'POS_Z'
    return sc


def _bake_pass(target, sources, img, bake_type, samples=1, margin=8, clear=True, extrusion=0.05,
               ray=0.0):
    """One Cycles bake into img on the target's active UV. With sources:
    selected-to-active (the sources are shaded, the target receives)."""
    sc = _prep_scene_bake(samples, margin)
    sc.render.bake.use_clear = clear
    sc.render.bake.use_selected_to_active = bool(sources)
    if sources:
        sc.render.bake.cage_extrusion = extrusion
        sc.render.bake.max_ray_distance = ray
    if not target.material_slots or not any(s.material for s in target.material_slots):
        target.data.materials.append(bpy.data.materials.new("BakeTarget"))
        target.data.materials[-1].use_nodes = True
    tmp = []
    for slot in target.material_slots:
        mat = slot.material
        if not mat:
            continue
        mat.use_nodes = True
        n = mat.node_tree.nodes.new("ShaderNodeTexImage")
        n.image = img
        mat.node_tree.nodes.active = n
        tmp.append((mat, n))
    bpy.ops.object.select_all(action='DESELECT')
    for s in sources or []:
        s.select_set(True)
    target.select_set(True)
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.bake(type=bake_type)
    for mat, n in tmp:
        mat.node_tree.nodes.remove(n)


class _Override:
    """Temporarily replace every material's surface on objs with an
    emission of one Principled input (or a custom socket picker)."""

    def __init__(self, objs, channel=None, pick=None, const=None):
        self.objs, self.channel, self.pick, self.const = objs, channel, pick, const
        self.saved = []

    def __enter__(self):
        seen = set()
        for o in self.objs:
            for slot in o.material_slots:
                mat = slot.material
                if not mat or mat.name in seen or not mat.use_nodes:
                    continue
                seen.add(mat.name)
                nt = mat.node_tree
                b, out = P._principled(mat), P._output(mat)
                if not out:
                    continue
                old = [l.from_socket for l in out.inputs["Surface"].links]
                em = nt.nodes.new("ShaderNodeEmission")
                em.inputs["Strength"].default_value = 1.0
                extra = [em]
                src = None
                if self.const is not None:
                    em.inputs["Color"].default_value = (*self.const, 1.0)
                elif self.pick is not None:
                    src = self.pick(mat, nt, b, extra)
                elif b is not None:
                    sock = b.inputs[self.channel]
                    if sock.is_linked:
                        src = sock.links[0].from_socket
                    else:
                        v = sock.default_value
                        em.inputs["Color"].default_value = (*v[:3], 1) if hasattr(v, "__len__") else (v, v, v, 1)
                if src is not None:
                    nt.links.new(src, em.inputs["Color"])
                nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
                self.saved.append((nt, out, old, extra))
        return self

    def __exit__(self, *a):
        for nt, out, old, extra in self.saved:
            for n in extra:
                nt.nodes.remove(n)
            for s in old:
                nt.links.new(s, out.inputs["Surface"])


def _pick_ao(mat, nt, b, extra):
    n = nt.nodes.get("QR_AO")
    if n is not None:
        return n.outputs[0]
    v = nt.nodes.new("ShaderNodeValue")
    v.outputs[0].default_value = 1.0
    extra.append(v)
    return v.outputs[0]


def _pick_emission(scale):
    def pick(mat, nt, b, extra):
        col, st = b.inputs["Emission Color"], b.inputs["Emission Strength"]
        mul = nt.nodes.new("ShaderNodeVectorMath")
        mul.operation = 'SCALE'
        extra.append(mul)
        if col.is_linked:
            nt.links.new(col.links[0].from_socket, mul.inputs[0])
        else:
            mul.inputs[0].default_value = tuple(col.default_value)[:3]
        if st.is_linked:
            dv = nt.nodes.new("ShaderNodeMath")
            dv.operation = 'DIVIDE'
            dv.inputs[1].default_value = scale
            nt.links.new(st.links[0].from_socket, dv.inputs[0])
            nt.links.new(dv.outputs[0], mul.inputs["Scale"])
            extra.append(dv)
        else:
            mul.inputs["Scale"].default_value = st.default_value / scale
        return mul.outputs[0]
    return pick


def _used(objs, name, thresh=1e-4, invert=False):
    for o in objs:
        for slot in o.material_slots:
            mat = slot.material
            b = P._principled(mat) if mat and mat.use_nodes else None
            if not b or name not in b.inputs:
                continue
            s = b.inputs[name]
            if s.is_linked:
                return True
            v = s.default_value
            v = max(v[:3]) if hasattr(v, "__len__") else v
            if (v < 1.0 - thresh) if invert else (v > thresh):
                return True
    return False


def _max_unlinked(objs, name, default):
    vals = []
    for o in objs:
        for slot in o.material_slots:
            mat = slot.material
            b = P._principled(mat) if mat and mat.use_nodes else None
            if b and name in b.inputs and not b.inputs[name].is_linked:
                vals.append(float(b.inputs[name].default_value))
    vals = [v for v in vals if v > 1e-4]
    return max(vals) if vals else default


def _coat_rough(objs):
    vals = []
    for o in objs:
        for slot in o.material_slots:
            mat = slot.material
            b = P._principled(mat) if mat and mat.use_nodes else None
            if not b:
                continue
            w = b.inputs["Coat Weight"]
            if w.is_linked or w.default_value > 1e-4:
                vals.append(float(b.inputs["Coat Roughness"].default_value))
    return round(sum(vals) / len(vals), 3) if vals else 0.05


def _has_ao_node(objs):
    return any(s.material and s.material.use_nodes and s.material.node_tree.nodes.get("QR_AO")
               for o in objs for s in o.material_slots)


def smart_uv(obj, layer="UVBake", margin=0.003):
    """A fresh non-overlapping UV layer (made active for baking), packed
    with rotation; other layers stay for the materials to read."""
    me = obj.data
    uvl = me.uv_layers.get(layer) or me.uv_layers.new(name=layer)
    me.uv_layers.active = uvl
    P.set_active(obj)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=margin, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    try:
        bpy.ops.uv.pack_islands(rotate=True, margin=margin, shape_method='CONCAVE')
    except (TypeError, RuntimeError):
        bpy.ops.uv.pack_islands(rotate=True, margin=margin)
    bpy.ops.object.mode_set(mode='OBJECT')
    # edit mode reallocates the layers: the old RNA pointer now dangles
    return me.uv_layers[layer]


def _keep_only_uv(obj, layer):
    me = obj.data
    for l in list(me.uv_layers):
        if l.name != layer:
            me.uv_layers.remove(l)
    me.uv_layers[0].name = "UVMap"
    me.uv_layers.active = me.uv_layers[0]
    me.uv_layers[0].active_render = True


def _dilate(px, cov, iters=12):
    """Push covered texels outward into uncovered ones (H, W, C arrays):
    mip-maps of an alpha-tested atlas never pull in black fringes."""
    out = px.copy()
    c = cov.astype(np.float32).copy()
    for _ in range(iters):
        if c.min() > 0.5:
            break
        acc = np.zeros_like(out)
        cnt = np.zeros(c.shape, np.float32)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            cs = np.roll(np.roll(c, dy, 0), dx, 1)
            acc += np.roll(np.roll(out, dy, 0), dx, 1) * cs[..., None]
            cnt += cs
        grow = (c < 0.5) & (cnt > 0)
        out[grow] = acc[grow] / cnt[grow][:, None]
        c[grow] = 1.0
    if c.min() < 0.5:
        mean = out[c > 0.5].mean(axis=0) if (c > 0.5).any() else out.mean(axis=(0, 1))
        out[c < 0.5] = mean
    return out


def bake(job, obj, slot=None, res=None, sources=None, uv="smart", ao="auto", e_nits=None,
         extrusion=0.03, ray=0.0, ao_samples=16, alpha=None, preview_bake=None):
    """Bake one texture set for obj (all its materials -> one slot).
      sources   high-poly objects to bake FROM (selected-to-active): their
                shading (scan maps, dye, overlays) and their surface detail
                land on obj's UVs, normals included. obj keeps its own
                materials only as bake targets.
      uv        'smart' = new packed UV layer; 'keep' = obj's active UV
                (scans that keep their layout)
      ao        'geo' Cycles AO of obj, 'node' the materials' QR_AO
                (scan AO maps), 'both', 'none', 'auto' (= both if any
                QR_AO node exists, else geo)
      alpha     None = auto (any Alpha < 1 / linked): BC alpha = mask
      preview_bake  bake under QR_PREVIEW_ONLY too (into QR_PREVIEW_DIR/
                _bake): True for meshes whose preview would lie without it
                (a decimated scan only looks right with its baked normals);
                None = the QR_PREVIEW_BAKE env var
    Returns the slot record; obj's materials are replaced by the single
    baked material (named in the record). Under QR_PREVIEW_ONLY (and no
    preview_bake) nothing is baked: the record is {"slot", "preview": True}
    and obj keeps its procedural materials for the look-dev render."""
    mname, tbase = _slot_names(job, slot)
    res = res or job.tex_res
    if preview_bake is None:
        preview_bake = bool(os.environ.get("QR_PREVIEW_BAKE"))
    if job.preview_only and not preview_bake:
        return {"slot": mname, "preview": True}
    shade = list(sources) if sources else [obj]
    has_e = _used(shade, "Emission Strength")
    has_coat = _used(shade, "Coat Weight")
    has_alpha = _used(shade, "Alpha", invert=True) if alpha is None else alpha
    coat_rough = _coat_rough(shade) if has_coat else None
    if uv == "smart":
        layer = smart_uv(obj).name
    else:
        layer = obj.data.uv_layers.active.name
        obj.data.uv_layers.active = obj.data.uv_layers[layer]
    if sources and not obj.material_slots:
        obj.data.materials.append(bpy.data.materials.new("BakeTarget"))
    if ao == "auto":
        ao = "both" if _has_ao_node(shade) else "geo"
    srcs = list(sources) if sources else None
    kw = dict(extrusion=extrusion, ray=ray)

    def img(suffix, non_color, a=False):
        return P._new_image(tbase + suffix, res, non_color, alpha=a)

    def chan(image, channel):
        with _Override(shade, channel=channel):
            _bake_pass(obj, srcs, image, 'EMIT', **kw)

    bc, rgh, met, nrm = img("_BC", False, has_alpha), img("_R", True), img("_M", True), img("_N", True)
    chan(bc, "Base Color")
    chan(rgh, "Roughness")
    chan(met, "Metallic")
    if has_alpha:
        am = img("_A", True)
        chan(am, "Alpha")
        px = P._px(bc)
        px[3::4] = P._px(am)[0::4]
        bc.pixels.foreach_set(px)
    cw = None
    if has_coat:
        cw = img("_CW", True)
        chan(cw, "Coat Weight")
    em, e_ref = None, 1.0
    if has_e:
        e_ref = _max_unlinked(shade, "Emission Strength", 1.0)
        em = img("_E", False)
        with _Override(shade, pick=_pick_emission(e_ref)):
            _bake_pass(obj, srcs, em, 'EMIT', **kw)
    _bake_pass(obj, srcs, nrm, 'NORMAL', **kw)
    occ = np.ones(res * res, np.float32)
    if ao in ("node", "both"):
        an = img("_AON", True)
        with _Override(shade, pick=_pick_ao):
            _bake_pass(obj, srcs, an, 'EMIT', **kw)
        occ *= P._px(an)[0::4]
    if ao in ("geo", "both"):
        ag = img("_AOG", True)
        wld = bpy.context.scene.world or bpy.data.worlds.new("BakeWorld")
        bpy.context.scene.world = wld
        a0, a1 = P.bounds([obj])
        wld.light_settings.distance = max(0.02, 0.12 * max(a1 - a0))
        hidden = []
        for s in srcs or []:
            if not s.hide_render:
                s.hide_render = True
                hidden.append(s)
        _bake_pass(obj, None, ag, 'AO', samples=ao_samples)
        for s in hidden:
            s.hide_render = False
        occ *= P._px(ag)[0::4]
    orm = img("_ORM", True, has_coat)
    r, m = P._px(rgh), P._px(met)
    px = np.ones_like(r)
    px[0::4], px[1::4], px[2::4] = occ, r[0::4], m[0::4]
    if cw is not None:
        px[3::4] = P._px(cw)[0::4]
    orm.pixels.foreach_set(px)
    d = _tex_dir(job)
    paths = {"bc": os.path.join(d, tbase + "_BC.png"), "n": os.path.join(d, tbase + "_N.png"),
             "orm": os.path.join(d, tbase + "_ORM.png")}
    P._save_png(bc, paths["bc"])
    P._save_png(nrm, paths["n"])
    P._save_png(orm, paths["orm"])
    stale = os.path.join(d, tbase + "_E.png")
    if em is not None:
        paths["e"] = stale
        P._save_png(em, paths["e"])
    elif os.path.exists(stale):
        os.remove(stale)
    _keep_only_uv(obj, layer)
    mat = P.baked_material(mname, paths, e_strength=e_ref, coat_rough=coat_rough, alpha=has_alpha)
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    rec = {"slot": mat.name}
    if job.preview_only:
        rec["preview"] = True
    else:
        for k, v in paths.items():
            rec[k] = _rel(v)
    if em is not None:
        rec["e_nits"] = float(e_nits if e_nits is not None else 30.0)
    if has_coat:
        rec["coat"] = coat_rough
    if has_alpha:
        rec["alpha"] = True
    return rec


def bake_tile(job, mat, slot, circ_m=1.0, len_m=1.0, res=None, overlap=0.12, uv="UVSrc"):
    """Seamless tiling texture set (bark): bake `mat` on a cylinder of
    circumference circ_m (closes on itself -> seamless across) and length
    len_m + 2 x overlap, then cross-fade the overlap so it also repeats
    along its length. The cylinder's UV layer `uv` is in TILE units
    (0..1 = one tile = circ_m x len_m), axis Z, u counter-clockwise seen
    from +Z: build the branches with tube(..., tile_m=circ_m, u_wrap or
    arc-length u, v along the branch) and the texture lines up.
    `mat` must read its own UVs through layer `uv` (or object coords).
    Returns (slot record, material to assign). Preview-only: (record, mat)
    unbaked -- the procedural material renders directly on the tubes."""
    mname, tbase = _slot_names(job, slot)
    res = res or job.tex_res
    if job.preview_only:
        return {"slot": mname, "preview": True, "tiling": True, "tile_m": [circ_m, len_m]}, mat
    R = circ_m / (2 * math.pi)
    L = len_m * (1.0 + 2 * overlap)
    sides, rings = 128, max(8, int(64 * L / circ_m))
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new(uv)
    bl = bm.loops.layers.uv.new("UVBake")
    grid = []
    for j in range(rings + 1):
        z = -len_m * overlap + L * j / rings
        grid.append([bm.verts.new((R * math.cos(2 * math.pi * i / sides), R * math.sin(2 * math.pi * i / sides), z))
                     for i in range(sides)])
    for j in range(rings):
        for i in range(sides):
            q = (i + 1) % sides
            f = bm.faces.new((grid[j][i], grid[j][q], grid[j + 1][q], grid[j + 1][i]))
            f.smooth = True
            for lp, (a, c) in zip(f.loops, ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))):
                zz = -overlap + (1.0 + 2 * overlap) * c / rings
                lp[uvl].uv = (a / sides, zz)
                lp[bl].uv = (a / sides, c / rings)
    cyl = P.mesh_object("TileBaker", bm)
    cyl.data.uv_layers.active = cyl.data.uv_layers["UVBake"]
    cyl.data.materials.append(mat)
    ov = int(round(res * overlap))
    hres = res + 2 * ov
    overlap = ov / float(res)          # snap so rows land exactly on z = 0 and len

    def img(name, non_color, a=False):
        im = bpy.data.images.new(tbase + name, res, hres, alpha=a)
        im.colorspace_settings.name = 'Non-Color' if non_color else 'sRGB'
        return im

    def chan(image, channel=None, pick=None):
        with _Override([cyl], channel=channel, pick=pick):
            _bake_pass(cyl, None, image, 'EMIT', margin=0)

    has_coat = _used([cyl], "Coat Weight")
    coat_rough = _coat_rough([cyl]) if has_coat else None
    ims = {"bc": img("_tBC", False), "r": img("_tR", True), "m": img("_tM", True), "n": img("_tN", True),
           "ao": img("_tAO", True)}
    chan(ims["bc"], "Base Color")
    chan(ims["r"], "Roughness")
    chan(ims["m"], "Metallic")
    chan(ims["ao"], pick=_pick_ao)
    if has_coat:
        ims["cw"] = img("_tCW", True)
        chan(ims["cw"], "Coat Weight")
    _bake_pass(cyl, None, ims["n"], 'NORMAL', margin=0)

    def fold(im):
        a = P._px(im).reshape(hres, res, 4)
        core = a[ov:ov + res].copy()               # z in [0, len)
        w = (np.arange(ov, dtype=np.float32) / ov)[:, None, None]
        # first `ov` rows blend toward the rows one tile above (z + len)
        core[:ov] = a[ov + res:ov + res + ov] * (1 - w) + a[ov:2 * ov] * w
        return core

    out = {k: fold(v) for k, v in ims.items()}
    nn = out["n"]
    v3 = nn[..., :3] * 2 - 1
    v3 /= np.maximum(np.linalg.norm(v3, axis=-1, keepdims=True), 1e-6)
    nn[..., :3] = v3 * 0.5 + 0.5
    d = _tex_dir(job)
    paths = {"bc": os.path.join(d, tbase + "_BC.png"), "n": os.path.join(d, tbase + "_N.png"),
             "orm": os.path.join(d, tbase + "_ORM.png")}

    def save(arr, name, non_color, a=False):
        im = P._new_image(tbase + name, res, non_color, alpha=a)
        im.pixels.foreach_set(arr.reshape(-1).astype(np.float32))
        return im

    P._save_png(save(out["bc"], "_BCt", False), paths["bc"])
    P._save_png(save(nn, "_Nt", True), paths["n"])
    orm = np.ones_like(out["r"])
    orm[..., 0], orm[..., 1], orm[..., 2] = out["ao"][..., 0], out["r"][..., 0], out["m"][..., 0]
    if has_coat:
        orm[..., 3] = out["cw"][..., 0]
    P._save_png(save(orm, "_ORMt", True, has_coat), paths["orm"])
    bpy.data.objects.remove(cyl, do_unlink=True)
    bm_mat = P.baked_material(mname, paths, coat_rough=coat_rough)
    # the baked material reads the default UV map: rename layers to match
    rec = {"slot": bm_mat.name, "tiling": True, "tile_m": [circ_m, len_m]}
    for k, v in paths.items():
        rec[k] = _rel(v)
    if has_coat:
        rec["coat"] = coat_rough
    return rec, bm_mat


def bake_cards(job, sprays, slot="Leaf", res=None, cell_m=0.5, ao=True):
    """Alpha-tested foliage atlas: each high-poly spray (built along +Y from
    its origin, facing +Z, within cell_m) is laid into its own square cell
    of a grid and baked selected-to-active onto a flat target from above:
    BC (+ alpha = coverage), N (tangent, DirectX), ORM (AO, rough, metal;
    alpha = coat). Uncovered texels are dilated so mips stay clean.
    Returns (slot record with "alpha" + "foliage", material, cells) where
    cells[i] = (u0, v0, u1, v1) for card(). The sprays are deleted.
    Under QR_PREVIEW_ONLY it still bakes (the cards need it to render),
    into QR_PREVIEW_DIR/_bake."""
    mname, tbase = _slot_names(job, slot)
    res = res or job.tex_res
    n = len(sprays)
    cols = int(math.ceil(math.sqrt(n)))
    rows = int(math.ceil(n / cols))
    side = max(cols, rows)
    W = side * cell_m
    cells = []
    for i, s in enumerate(sprays):
        c, r = i % side, i // side
        s.data.transform(Matrix.Translation(((c + 0.5) * cell_m, r * cell_m + 0.01 * cell_m, 0.0)))
        cells.append((c / side, r / side, (c + 1) / side, (r + 1) / side))
    zmin = min(P.bounds([s])[0].z for s in sprays)
    zmax = max(P.bounds([s])[1].z for s in sprays)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVBake")
    vs = [bm.verts.new((x, y, zmin - 0.05)) for x, y in ((0, 0), (W, 0), (W, W), (0, W))]
    f = bm.faces.new(vs)
    for lp, uvv in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
        lp[uvl].uv = uvv
    tgt = P.mesh_object("CardTarget", bm)
    tgt.data.materials.append(bpy.data.materials.new("CardTargetMat"))
    tgt.data.materials[0].use_nodes = True
    kw = dict(extrusion=(zmax - zmin) + 0.1, ray=(zmax - zmin) + 0.2)
    has_coat = _used(sprays, "Coat Weight")
    coat_rough = _coat_rough(sprays) if has_coat else None

    def img(name, non_color, a=False):
        return P._new_image(tbase + name, res, non_color, alpha=a)

    def chan(image, channel=None, pick=None, const=None, clear=True):
        with _Override(sprays, channel=channel, pick=pick, const=const):
            _bake_pass(tgt, sprays, image, 'EMIT', margin=0, clear=clear, **kw)

    cov = img("_cov", True)
    cov.pixels.foreach_set(np.zeros(res * res * 4, np.float32))
    chan(cov, const=(1.0, 1.0, 1.0), clear=False)
    covm = P._px(cov).reshape(res, res, 4)[..., 0] > 0.5
    ims = {"bc": img("_cBC", False), "r": img("_cR", True), "m": img("_cM", True), "n": img("_cN", True)}
    chan(ims["bc"], "Base Color")
    chan(ims["r"], "Roughness")
    chan(ims["m"], "Metallic")
    if has_coat:
        ims["cw"] = img("_cCW", True)
        chan(ims["cw"], "Coat Weight")
    _bake_pass(tgt, sprays, ims["n"], 'NORMAL', margin=0, **kw)
    if ao:
        w = bpy.context.scene.world or bpy.data.worlds.new("BakeWorld")
        bpy.context.scene.world = w
        w.light_settings.distance = 0.04
        ims["ao"] = img("_cAO", True)
        _bake_pass(tgt, sprays, ims["ao"], 'AO', samples=16, margin=0, **kw)
    arr = {k: P._px(v).reshape(res, res, 4) for k, v in ims.items()}
    arr = {k: _dilate(v, covm) for k, v in arr.items()}
    nn = arr["n"]
    v3 = nn[..., :3] * 2 - 1
    v3 /= np.maximum(np.linalg.norm(v3, axis=-1, keepdims=True), 1e-6)
    nn[..., :3] = v3 * 0.5 + 0.5
    nn[~covm, :3] = (0.5, 0.5, 1.0)
    bc = arr["bc"]
    bc[..., 3] = covm.astype(np.float32)
    orm = np.ones_like(bc)
    orm[..., 0] = arr["ao"][..., 0] if "ao" in arr else 1.0
    orm[..., 1], orm[..., 2] = arr["r"][..., 0], arr["m"][..., 0]
    if has_coat:
        orm[..., 3] = arr["cw"][..., 0]
    d = _tex_dir(job)
    paths = {"bc": os.path.join(d, tbase + "_BC.png"), "n": os.path.join(d, tbase + "_N.png"),
             "orm": os.path.join(d, tbase + "_ORM.png")}

    def save(a, name, non_color, al=False):
        im = img(name, non_color, al)
        im.pixels.foreach_set(a.reshape(-1).astype(np.float32))
        return im

    P._save_png(save(bc, "_BCs", False, True), paths["bc"])
    P._save_png(save(nn, "_Ns", True), paths["n"])
    P._save_png(save(orm, "_ORMs", True, has_coat), paths["orm"])
    for s in sprays:
        bpy.data.objects.remove(s, do_unlink=True)
    bpy.data.objects.remove(tgt, do_unlink=True)
    mat = P.baked_material(mname, paths, coat_rough=coat_rough, alpha=True)
    rec = {"slot": mat.name, "alpha": True, "foliage": True}
    if not job.preview_only:
        for k, v in paths.items():
            rec[k] = _rel(v)
    else:
        rec["preview"] = True
    if has_coat:
        rec["coat"] = coat_rough
    return rec, mat, cells


def bend_normals(obj, center, amount=0.6, mat_index=None):
    """Foliage cards: blend each corner normal toward the direction from
    `center` (crown centre) so the crown shades as one volume, not as
    flat cards. Custom normals survive FBX export (UE imports normals)."""
    me = obj.data
    c = Vector(center)
    try:
        me.calc_normals_split()
    except AttributeError:
        pass
    normals = []
    for poly in me.polygons:
        fn = poly.normal
        for li in poly.loop_indices:
            if mat_index is not None and poly.material_index != mat_index:
                normals.append(me.corner_normals[li].vector.copy())
                continue
            v = me.vertices[me.loops[li].vertex_index].co
            rad = (v - c)
            rad = rad.normalized() if rad.length > 1e-6 else fn
            # never bend past the face's own hemisphere: a shading normal
            # facing away from the geometric one renders the card black (and
            # UE's two-sided flip would invert it again on the back face)
            if rad.dot(fn) < 0.0:
                rad = rad - fn * rad.dot(fn)
                rad = rad.normalized() if rad.length > 1e-6 else fn
            n = (fn * (1.0 - amount) + rad * amount).normalized()
            if n.dot(fn) < 0.35:
                n = (n + fn * (0.35 - n.dot(fn))).normalized()
            normals.append(n)
    me.normals_split_custom_set(normals)


# ─── Preview ─────────────────────────────────────────────────────────

def _view(job, default):
    if job.view:
        return tuple(float(v) for v in job.view.split(","))
    return default


def render(objs, path, view=(0.55, -1.0, 0.3), focus=None, res=(1200, 800), samples=32, ground=True):
    """Review render: the given objects only, orthographic, grey studio
    (as qr_pbr_pipeline.render_preview) plus a dark basalt-grey ground
    disc so the plant's foot and real scale read. focus = (min, max) world
    box to frame (close-ups); default frames the objects."""
    sc = bpy.context.scene
    hidden = []
    for o in sc.objects:
        if o.type == 'MESH' and o not in objs and not o.hide_render:
            o.hide_render = True
            hidden.append(o)
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.cycles.transparent_max_bounces = 64       # stacked alpha leaf cards
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.film_transparent = False
    sc.view_settings.view_transform = 'AgX'
    w = bpy.data.worlds.new("FloraPreviewWorld")
    sc.world = w
    w.use_nodes = True
    bg = w.node_tree.nodes["Background"]
    bg.inputs[0].default_value = (0.5, 0.52, 0.55, 1)
    bg.inputs[1].default_value = 0.6
    mn, mx = P.bounds(objs) if focus is None else (Vector(focus[0]), Vector(focus[1]))
    ctr, ext = (mn + mx) / 2, (mx - mn)
    extra = []
    if ground:
        g0, g1 = P.bounds(objs)
        rad = max((g1 - g0).length, 0.5) * 1.5
        bpy.ops.mesh.primitive_circle_add(vertices=64, radius=rad, fill_type='NGON', location=(0, 0, g0.z))
        gd = bpy.context.active_object
        gd.name = "PreviewGround"
        gm = P.flat_material("PreviewGroundMat", (0.045, 0.045, 0.043), rough=0.92)
        gd.data.materials.append(gm)
        extra.append(gd)
    d = Vector(view).normalized()
    cam = P.link(bpy.data.objects.new("FloraCam", bpy.data.cameras.new("FloraCam")))
    cam.data.type = 'ORTHO'
    cam.location = ctr + d * max(ext.length, 0.1) * 6
    cam.data.clip_end = max(ext.length, 0.1) * 20
    cam.rotation_euler = (ctr - cam.location).to_track_quat('-Z', 'Y').to_euler()
    rot = cam.rotation_euler.to_matrix()
    right, up = rot.col[0], rot.col[1]
    corners = [Vector((x, y, z)) - ctr for x in (mn.x, mx.x) for y in (mn.y, mx.y) for z in (mn.z, mx.z)]
    wd = max(c.dot(right) for c in corners) - min(c.dot(right) for c in corners)
    ht = max(c.dot(up) for c in corners) - min(c.dot(up) for c in corners)
    cam.data.ortho_scale = max(wd, ht * res[0] / res[1], 0.01) * 1.06
    sc.camera = cam
    lights = []
    for i, (rt, e) in enumerate([((50, 10, 30), 3.0), ((60, -20, -95), 1.2)]):
        s = P.link(bpy.data.objects.new("FloraSun%d" % i, bpy.data.lights.new("FloraSun%d" % i, 'SUN')))
        s.data.energy = e
        s.rotation_euler = [math.radians(a) for a in rt]
        lights.append(s)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for o in [cam] + lights + extra:
        bpy.data.objects.remove(o, do_unlink=True)
    for o in hidden:
        o.hide_render = False
    return path


def render_preview(job, obj, suffix="", view=None, focus=None, res=(1200, 800), samples=32):
    """<QR_PREVIEW_DIR>/<mesh><suffix>.png (no-op without QR_PREVIEW_DIR)."""
    if not job.preview_dir:
        return None
    path = os.path.join(job.preview_dir, job.mesh + suffix + ".png")
    return render([obj], path, view=view or _view(job, (0.55, -1.0, 0.3)), focus=focus, res=res,
                  samples=samples)


# ─── Finish (contract, collision, export, manifest) ─────────────────

def _finish(job, out, t0):
    obj = out.obj
    if obj is None or obj.type != 'MESH':
        raise RuntimeError("builder returned no mesh object")
    P.apply_all(obj)
    obj.name = obj.data.name = job.mesh
    others = [c for c in out.collision_from or [] if c is not obj]
    for c in others:
        P.apply_all(c)
    mn, mx = P.bounds([obj])
    dz = -mn.z
    obj.data.transform(Matrix.Translation((0, 0, dz)))
    for c in others:
        c.data.transform(Matrix.Translation((0, 0, dz)))
    mn, mx = P.bounds([obj])
    size = mx - mn
    # contract checks
    if job.kind == "rock":
        dim = max(size)
        if abs(dim - job.size_m) > 0.25 * job.size_m:
            raise RuntimeError("largest dimension %.2f m, catalog size_m %.2f" % (dim, job.size_m))
    else:
        if abs(size.z - job.height_m) > 0.12 * job.height_m:
            raise RuntimeError("height %.2f m, catalog height_m %.2f" % (size.z, job.height_m))
    if (Vector(((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, 0))).length > 0.35 * max(size.x, size.y, 0.05):
        job.note("bounds centre is %.2f m off the origin (fine for a leaning crown; check the base)"
                 % Vector(((mn.x + mx.x) / 2, (mn.y + mx.y) / 2)).length)
    n = job.check_tris(obj, "final mesh")
    names = sorted(s.material.name if s.material else "" for s in obj.material_slots)
    want = sorted(s["slot"] for s in out.slots)
    if not job.preview_only and names != want:
        raise RuntimeError("material slots %s do not match the baked slots %s" % (names, want))
    if not job.preview_only:
        _tidy(obj)
    view = _view(job, (0.55, -1.0, 0.3))
    if job.preview_only:
        render_preview(job, obj, view=view)
        for suffix, focus, v in out.extra.get("closeups", []):
            render_preview(job, obj, suffix=suffix, focus=focus, view=v or view)
        print("  preview only: %s %.2f x %.2f x %.2f m, %d tris (%.0f s)"
              % (job.mesh, size.x, size.y, size.z, n, time.time() - t0))
        return None
    cols = []
    if job.collision in ("hull", "box"):
        srcs = out.collision_from or [obj]
        for i, s in enumerate(srcs):
            if job.collision == "box":
                a, b = P.bounds([s])
                cols.append(P.box_collision(job.mesh, a, b, idx=i))
            else:
                cols.append(P.convex_collision(s, job.mesh, idx=i, decimate_to=64))
    P.export_fbx([obj] + cols, job.mesh, job.folder)
    rec = {
        "folder": job.folder,
        "bucket": P.FOLDER_TO_BUCKET.get(job.folder, job.folder),
        "slots": out.slots,
        "source": _source_line(job),
        "size_cm": [round(size[i] * 100, 1) for i in range(3)],
        "sockets": [],
        "kind": {"rock": "rock", "cover": "cover"}.get(job.kind, "flora"),
        "catalog_id": job.id,
        "nanite": bool(job.nanite),
        "harvestable": job.kind == "species",
        "fixed_yaw": job.mesh in FC.FIXED_YAW_MESHES,
        "height_cm": round(size.z * 100, 1),
        "tris": n,
    }
    if job.kind == "rock":
        rec["bury_cm"] = round(float(job.entry.get("bury_m", 0.0)) * 100, 1)
    rec.update(out.extra.get("manifest", {}))
    P.record(job.mesh, rec)
    if job.preview_dir:
        for c in cols:
            c.hide_render = True
        render_preview(job, obj, view=view)
        for suffix, focus, v in out.extra.get("closeups", []):
            render_preview(job, obj, suffix=suffix, focus=focus, view=v or view)
    print("  built %s/%s: %.2f x %.2f x %.2f m, %d tris, %d slot(s) (%.0f s)"
          % (job.folder, job.mesh, size.x, size.y, size.z, n, len(out.slots), time.time() - t0))
    return rec


def _tidy(obj):
    """One UV channel named UVMap (the baked materials read the default
    map), no helper colour attributes in the FBX."""
    me = obj.data
    if len(me.uv_layers) > 1:
        keep = me.uv_layers.get("UVMap") or me.uv_layers.get("UVSrc") or me.uv_layers[0]
        _keep_only_uv(obj, keep.name)
    elif len(me.uv_layers) == 1:
        me.uv_layers[0].name = "UVMap"
    for a in list(me.color_attributes):
        me.color_attributes.remove(a)


def _source_line(job):
    keys = []
    for k in job.entry.get("sources", []) + ([job.entry["source"]] if "source" in job.entry else []):
        if k not in keys:
            keys.append(k)
    names = []
    for k in keys:
        s = FC.SOURCES.get(k, {})
        names.append("%s %s (%s)" % (s.get("site", "?"), k.split(":", 1)[-1], s.get("licence", "CC0")))
    approach = job.entry.get("approach", "")
    return "Built in %s (%s) from %s" % (SRC, approach, ", ".join(names) or "procedural only")


# ─── Registry ────────────────────────────────────────────────────────

BUILDERS = {}            # id -> (fn, plugin module name)
DUPLICATES = {}          # id -> [plugin names]
PLUGIN_ERRORS = {}       # plugin module name -> traceback text
_LOADED = []


def add_builder(jid, fn, plugin="?"):
    if jid in BUILDERS and BUILDERS[jid][0] is not fn:
        DUPLICATES.setdefault(jid, [BUILDERS[jid][1]]).append(plugin)
        return
    BUILDERS[jid] = (fn, plugin)


def load_plugins():
    if _LOADED:
        return
    F = sys.modules[__name__]
    for path in sorted(glob.glob(os.path.join(HERE, "qr_flora_plans_*.py"))):
        name = os.path.splitext(os.path.basename(path))[0]
        try:
            mod = importlib.import_module(name)
            if hasattr(mod, "register"):
                mod.register(F)
            for jid, fn in getattr(mod, "BUILDERS", {}).items():
                if resolve(jid) != jid:
                    print("[photoreal flora] %s registers %r, which is not a catalog id" % (name, jid))
                    continue
                add_builder(jid, fn, name)
        except Exception:
            PLUGIN_ERRORS[name] = traceback.format_exc()
            print("[photoreal flora] plug-in FAILED to load: %s\n%s" % (name, PLUGIN_ERRORS[name]))
    _LOADED.append(True)


def find_builder(jid):
    """(fn, plugin) or raises with a clear reason."""
    if jid in DUPLICATES:
        raise RuntimeError("%s is registered by several plug-ins: %s" % (jid, DUPLICATES[jid]))
    if jid in BUILDERS:
        return BUILDERS[jid]
    sid, _ = _variant_owner(jid)
    if sid and sid != jid and sid in BUILDERS:
        return BUILDERS[sid]
    exp = expected_plugin(jid)
    err = PLUGIN_ERRORS.get(os.path.splitext(exp)[0])
    if err:
        raise RuntimeError("no builder for %s: plug-in %s failed to load (%s)"
                           % (jid, exp, err.strip().splitlines()[-1]))
    raise RuntimeError("no builder registered for %s yet (expected in %s)" % (jid, exp))


def build(jid):
    t0 = time.time()
    job = Job(jid)
    fn, plugin = find_builder(jid)
    print("[photoreal flora] %s -> %s (%s.%s)" % (jid, job.mesh, plugin, fn.__name__))
    _reset()
    out = fn(job)
    return _finish(job, out, t0)


def main(tokens=None):
    load_plugins()
    tokens = list(tokens or [])
    if "--list" in tokens:
        for jid in catalog_ids():
            owner = BUILDERS.get(jid, (None, None))[1] or ("(via species)" if _variant_owner(jid)[0]
                                                           and _variant_owner(jid)[0] in BUILDERS else "-")
            print("%-28s %-30s %s" % (jid, owner, expected_plugin(jid)))
        return 0
    if tokens:
        ids, bad = [], []
        for t in tokens:
            r = resolve(t)
            (ids if r else bad).append(r or t)
        for b in bad:
            print("[photoreal flora] unknown id %r (see -- --list)" % b)
    else:
        ids, bad = catalog_ids(), []
    built, failed = [], {}
    for jid in ids:
        try:
            build(jid)
            built.append(jid)
        except Exception as e:
            failed[jid] = str(e).strip().splitlines()[-1] if str(e).strip() else repr(e)
            if not isinstance(e, RuntimeError) or "no builder" not in str(e):
                traceback.print_exc()
            print("[photoreal flora] FAILED %s: %s" % (jid, failed[jid]))
    print("[photoreal flora] done: %d built, %d failed, %d unknown" % (len(built), len(failed), len(bad)))
    for jid, why in failed.items():
        print("    %-28s %s" % (jid, why))
    return 1 if (failed or bad) and tokens else 0


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    rc = main(argv)
    if argv:
        sys.exit(rc)
