"""
qr_ground_materials.py -- the photoreal ground.

Builds one world-aligned, anti-tiling ground master, M_QR_Ground, and
one material instance per ground family of the flora catalog
(MI_QR_Ground_<Family>, e.g. MI_QR_Ground_Basalt), plus a per-biome
variant where the catalog tweaks a family for one profile
(MI_QR_Ground_<Family>_<Profile>, e.g. MI_QR_Ground_WetSilt_ShallowFens).
Then it points every biome profile's LandscapeMaterial at its ground and
paints the open level's dev floor / terrain domes with the BasaltShelf
ground (MI_QR_Ground_Basalt).

qr_import_scan_textures.run() calls this after importing the scan
library, so the usual one-liner is that script. On its own (the scan
textures must already be imported):

  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_ground_materials.py').read())
  run()                    # master + MIs + biome restamp + paint the open level
  run(paint_level=False)   # leave the open level alone

Data
  Tools/BlenderScripts/qr_flora_catalog.py   GROUND_MASTER, GROUND_FAMILIES,
                                             BIOME_GROUND, GROUND_PROFILE_TWEAKS
  Content/QuietRift/ScanTextures/QR_GroundScanStats.json
      per scan set: mean linear luminance of the colour map, percentiles of
      its displacement / AO maps (Tools/BlenderScripts/qr_fetch_ground_scans.py)
  Content/QuietRift/ScanTextures/<Folder>/T_<Folder>_<Map>   (imported textures)

What the master does (all UVs come from the absolute world position, in
metres, so a tile is a real size wherever the surface is):
  * soil layer at SoilTileM, sampled a second time rotated 37 deg at
    AntiTileScale x the frequency and blended in by a macro mask, so the
    repeat breaks up;
  * a second soil set (soil_b) in macro-noise patches, edge-broken by
    its own height map;
  * a slope layer (rock), projected triplanar so cliffs do not stretch,
    blended in from the world normal between slope_deg_start and _end
    and broken up by the soil height;
  * each layer's scan colour is desaturated and re-dyed to the biome's
    canon colour (normalised by the scan's mean luminance, so the scan
    keeps its own grain but lands on the canon albedo), with an optional
    colour pushed into its AO cavities (dust in cracks, sulfur in seams);
  * macro brightness / hue variation (macro_var) from two low-frequency
    world-noise samples;
  * an optional overlay (dust streaks, macro tint, stains, seam colour)
    and optional grain flecks (glass sparkle, metallic iron flecks);
  * normals are world space (UDN blend per projection), so the detail
    lights correctly on the dev-map cube, the hill domes and a landscape.

Idempotent: the master is rebuilt in place only when MASTER_VERSION
changes (instances keep their parent); instances are created once and
their parameters re-set every run.
"""

import importlib.util
import json
import math
import os

try:
    import unreal
except ImportError:          # offline use (parameter maths, previews)
    unreal = None

MASTER_NAME = "M_QR_Ground"
MASTER_DIR = "/Game/QuietRift/Materials/Masters"
GROUND_DIR = "/Game/QuietRift/Materials/Ground"
SCAN_PKG = "/Game/QuietRift/ScanTextures"
BIOME_DIR = "/Game/QuietRift/Data/Biomes"
MASTER_VERSION = "g1"          # bump when the graph below changes
VERSION_TAG = "qr_ground_ver"

DEV_PROFILE = "BP_BasaltShelf"  # the dev map stands on the basalt shelf
LEVEL_LABELS = ("Floor_DevTest", "ProcGround")
LEVEL_PREFIXES = ("QR_Terrain_",)   # dev-test hill domes, mounds, landscape

ALBEDO_FLOOR = 0.025            # mean linear albedo floor (charcoal ~0.02-0.04)
ROT_DEG = 37.0                  # anti-tile rotation of the second soil sample
MACRO_B_SCALE = 2.7             # second macro sample: 2.7x larger, rotated

TEX_MAPS = (("Color", "Color"), ("Normal", "NormalGL"), ("Rough", "Roughness"),
            ("AO", "AmbientOcclusion"), ("Disp", "Displacement"))
LAYERS = (("Soil", "soil"), ("SoilB", "soil_b"), ("Slope", "slope"))
SLOPE_MAPS = ("Color", "Normal", "Rough", "AO")   # the slope layer needs no height


# ─── Paths / data ───────────────────────────────────────────────────

def _tools_dir():
    cands = []
    if unreal is not None:
        cands.append(os.path.join(unreal.Paths.project_dir(), "Tools"))
    here = globals().get("__file__")
    if here:
        cands.append(os.path.join(os.path.dirname(os.path.abspath(here)), ".."))
    for c in cands:
        c = os.path.normpath(c)
        if os.path.isdir(os.path.join(c, "BlenderScripts")):
            return c
    return os.path.normpath(cands[0]) if cands else ""


def _scan_disk():
    return os.path.normpath(os.path.join(_tools_dir(), "..", "Content",
                                         "QuietRift", "ScanTextures"))


_CACHE = {}


def catalog(reload=False):
    """The flora catalog module (pure data)."""
    if reload or "cat" not in _CACHE:
        path = os.path.join(_tools_dir(), "BlenderScripts", "qr_flora_catalog.py")
        spec = importlib.util.spec_from_file_location("qr_flora_catalog", path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        _CACHE["cat"] = mod
    return _CACHE["cat"]


def load_stats(reload=False):
    if reload or "stats" not in _CACHE:
        p = os.path.join(_scan_disk(), "QR_GroundScanStats.json")
        try:
            with open(p, encoding="utf-8") as f:
                _CACHE["stats"] = json.load(f)
        except (OSError, ValueError):
            print("[ground] {} missing -- run qr_fetch_ground_scans.py; "
                  "using neutral scan stats".format(p))
            _CACHE["stats"] = {}
    return _CACHE["stats"]


def folder_for(src):
    """'pht:rock_ground_02' -> 'RockGround02'. Must match
    qr_fetch_ground_scans.folder_for (the library folder name)."""
    pid = src.split(":", 1)[1]
    return "".join(p[:1].upper() + p[1:] for p in pid.split("_") if p)


def tex_path(folder, lib_map):
    return "{}/{}/T_{}_{}".format(SCAN_PKG, folder, folder, lib_map)


def family_short(family):
    return family[len("Ground"):] if family.startswith("Ground") else family


def mi_name(name):
    """MI name for a ground family ('GroundBasalt' -> MI_QR_Ground_Basalt)
    or a tweaked profile ('BP_ShallowFens' -> MI_QR_Ground_WetSilt_ShallowFens)."""
    C = catalog()
    if name in C.GROUND_FAMILIES:
        return "MI_QR_Ground_" + family_short(name)
    fam = C.BIOME_GROUND[name]
    if name in C.GROUND_PROFILE_TWEAKS:
        return "MI_QR_Ground_{}_{}".format(family_short(fam), name.replace("BP_", "", 1))
    return "MI_QR_Ground_" + family_short(fam)


def ground_recipe(name):
    """Layers for a family name or a BP_ profile (tweaks applied)."""
    C = catalog()
    if name in C.GROUND_FAMILIES:
        fam = C.GROUND_FAMILIES[name]
        rec = {"family": name}
        for k in ("soil", "soil_b", "slope", "overlay"):
            rec[k] = dict(fam[k]) if fam.get(k) else None
        return rec
    return C.ground_layers(name)


# ─── Parameter maths (offline-testable) ──────────────────────────────

def _lin(c):
    return tuple(round(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4, 5)
                 for x in c[:3])


def _quant(stats, folder, key, pct, default):
    """Interpolated percentile `pct` (0-100) of a scan's map."""
    q = (stats.get(folder) or {}).get(key) or {}
    pts = sorted((float(k), float(v)) for k, v in q.items())
    if not pts:
        return default
    if pct <= pts[0][0]:
        return pts[0][1]
    for (p0, v0), (p1, v1) in zip(pts, pts[1:]):
        if pct <= p1:
            t = (pct - p0) / max(p1 - p0, 1e-6)
            return v0 + (v1 - v0) * t
    return pts[-1][1]


def ground_params(name, stats=None):
    """{"textures": {param: asset path}, "folders": {layer: folder},
    "scalars": {...}, "vectors": {param: linear rgb}} for one family or
    profile. Every master parameter gets a value."""
    C = catalog()
    M = C.GROUND_MASTER
    stats = load_stats() if stats is None else stats
    rec = ground_recipe(name)
    sc, vec, tex, folders = {}, {}, {}, {}

    def layer(prefix, L):
        folder = folder_for(L["src"])
        folders[prefix] = folder
        st = stats.get(folder) or {}
        desat = float(L.get("desat", 0.0))
        sc[prefix + "TileM"] = float(L["tile_m"])
        sc[prefix + "Desat"] = desat
        sc[prefix + "MeanLum"] = max(float(st.get("mean_lum_linear", 0.18)), 0.005)
        # Mostly-desaturated layers are re-dyed to the canon albedo; the
        # colour-keeping ones (iron oxide) are a plain multiply.
        sc[prefix + "DyeNormalize"] = 1.0 if desat >= 0.5 else 0.0
        tint = _lin(L["tint"])
        bright = float(L.get("brightness", 1.0))
        # PBR floor: nothing natural is darker than charcoal. A layer whose
        # mean albedo would land below ALBEDO_FLOOR is lifted to it.
        mean = (1.0 if sc[prefix + "DyeNormalize"] else sc[prefix + "MeanLum"]) \
            * (0.2126 * tint[0] + 0.7152 * tint[1] + 0.0722 * tint[2]) * bright
        if 0.0 < mean < ALBEDO_FLOOR:
            bright *= ALBEDO_FLOOR / mean
        sc[prefix + "Brightness"] = round(bright, 4)
        sc[prefix + "RoughMul"] = float(L.get("rough_mul", 1.0))
        vec[prefix + "Tint"] = tint
        cav = L.get("cavity")
        if cav:
            vec[prefix + "CavityColor"] = _lin(cav[0])
            sc[prefix + "CavityAmount"] = float(cav[1])
        else:
            vec[prefix + "CavityColor"] = (0.2, 0.2, 0.2)
            sc[prefix + "CavityAmount"] = 0.0
        # Cavity = the pixels most darker than their blurred AO (the
        # cracks, not the scan's broad dark patches): high-pass p80..p96.
        lo = _quant(stats, folder, "ao_hp_q", 80, 0.05)
        hi = _quant(stats, folder, "ao_hp_q", 96, 0.2)
        sc[prefix + "CavityLo"] = round(lo, 4)
        sc[prefix + "CavityHi"] = round(max(hi, lo + 0.02), 4)
        for lib_key, lib in TEX_MAPS:
            if prefix == "Slope" and lib_key not in SLOPE_MAPS:
                continue
            tex[prefix + lib_key] = tex_path(folder, lib)
        return folder

    soil = rec["soil"]
    soil_folder = layer("Soil", soil)
    if rec.get("soil_b"):
        sb = rec["soil_b"]
        sb_folder = layer("SoilB", sb)
        mix = float(sb.get("mix", 0.3))
    else:
        # No second soil: the SoilB slots carry the soil set and are
        # gated off by SoilBMix = 0.
        sb_folder = layer("SoilB", dict(soil, cavity=None))
        mix = 0.0
    layer("Slope", rec["slope"])

    # Soil height (displacement) distribution: centres every mask.
    d_mid = _quant(stats, soil_folder, "disp_mq", 50, 0.5)
    d_spread = (_quant(stats, soil_folder, "disp_mq", 90, 0.7)
                - _quant(stats, soil_folder, "disp_mq", 10, 0.3))
    sc["SoilDispMid"] = round(d_mid, 4)
    sc["SoilDispGain"] = round(1.0 / max(d_spread, 0.05), 4)
    sb_mid = _quant(stats, sb_folder, "disp_q", 50, 0.5)
    sb_spread = (_quant(stats, sb_folder, "disp_q", 90, 0.7)
                 - _quant(stats, sb_folder, "disp_q", 10, 0.3))
    sc["SoilBDispMid"] = round(sb_mid, 4)
    sc["SoilBDispGain"] = round(1.0 / max(sb_spread, 0.05), 4)
    # soil_b covers ~mix of the area: threshold the macro mask at its
    # (1 - mix) percentile.
    sc["SoilBMix"] = mix
    sc["SoilBThreshold"] = round(_quant(stats, soil_folder, "disp_mq",
                                        100.0 * (1.0 - mix), d_mid), 4)
    sc["SoilBSharp"] = 4.0
    sc["SoilBHeightBlend"] = 0.6

    # Macro / anti-tile / slope.
    sc["MacroM"] = float(M.get("macro_m", 37.0))
    sc["MacroContrast"] = 1.0
    sc["MacroVar"] = float(M.get("macro_var", 0.18))
    sc["AntiTileScale"] = float(M.get("macro_second_scale", 0.37))
    sc["AntiTileAmount"] = 0.5
    s0 = math.cos(math.radians(float(M.get("slope_deg_start", 28.0))))
    s1 = math.cos(math.radians(float(M.get("slope_deg_end", 42.0))))
    sc["SlopeCosStart"] = round(s0, 4)
    sc["SlopeCosRange"] = round(max(s0 - s1, 0.01), 4)
    sc["SlopeSharp"] = 2.0
    sc["SlopeJitter"] = 0.5
    sc["NormalStrength"] = 1.0
    sc["AOStrength"] = 0.7
    vec["MacroHueA"] = (1.03, 1.0, 0.97)
    vec["MacroHueB"] = (0.97, 1.0, 1.03)

    # Overlay + flecks (off unless the family has one).
    sc.update({"OverlayAmount": 0.0, "OverlayInvert": 0.0, "OverlayCavity": 0.0,
               "OverlayStreak": 0.0, "StreakLenM": 18.0, "StreakWidthM": 1.5,
               "StreakLo": round(_quant(stats, soil_folder, "disp_mq", 75, 0.6), 4),
               "StreakHi": round(_quant(stats, soil_folder, "disp_mq", 92, 0.75), 4),
               "FleckAmount": 0.0, "FleckTileM": 0.2, "FleckLo": 0.9, "FleckHi": 0.98,
               "FleckMetal": 0.0, "FleckRough": 0.3})
    hp_lo = _quant(stats, soil_folder, "ao_hp_q", 92, 0.15)
    hp_hi = _quant(stats, soil_folder, "ao_hp_q", 98, 0.3)
    sc["OverlayHPLo"] = round(hp_lo, 4)
    sc["OverlayHPHi"] = round(max(hp_hi, hp_lo + 0.02), 4)
    vec["OverlayColor"] = (0.5, 0.5, 0.5)
    vec["FleckColor"] = (0.5, 0.5, 0.5)
    ov = rec.get("overlay")
    if ov:
        kind = ov.get("kind")
        rgb = _lin(ov.get("rgb", (0.5, 0.5, 0.5)))
        if kind in ("sparkle", "iron_flecks"):
            cell = float(ov.get("cell_m", 0.002))
            dens = float(ov.get("density", 0.06))
            sc["FleckAmount"] = 1.0
            sc["FleckTileM"] = round(cell * 400.0, 4)   # grains of a few mm at 1k px
            lo = _quant(stats, soil_folder, "disp_q", 100.0 * (1.0 - dens), 0.9)
            hi = _quant(stats, soil_folder, "disp_q", 98, 0.98)
            sc["FleckLo"] = round(lo, 4)
            sc["FleckHi"] = round(max(hi, lo + 0.03), 4)
            sc["FleckMetal"] = float(ov.get("metal", 0.0))
            sc["FleckRough"] = 0.35 if ov.get("metal") else 0.12
            vec["FleckColor"] = rgb
        else:
            vec["OverlayColor"] = rgb
            sc["OverlayAmount"] = float(ov.get("amount", 0.6))
            if kind == "dust_streaks":
                sc["OverlayStreak"] = 1.0
                sc["StreakWidthM"] = 1.5
                sc["StreakLenM"] = 1.5 * float(ov.get("stretch", 12.0))
            elif kind == "stain":
                sc["OverlayInvert"] = 1.0          # low macro areas
            elif kind == "seam_glow":
                sc["OverlayCavity"] = 1.0          # deepest cracks only
            # macro_tint: raised macro areas (defaults)
    return {"name": name, "family": rec["family"], "textures": tex,
            "folders": folders, "scalars": sc, "vectors": vec}


# ─── The graph (one description, two back ends) ──────────────────────
# build_graph(B) only calls the back end B, so the same graph is built
# as material expressions in the editor (_UEBackend) and can be
# evaluated offline with numpy for look-dev previews.

def build_graph(B):
    S, V, K = B.scalar, B.vector, B.const
    add, sub, mul, div, lerp, sat = B.add, B.sub, B.mul, B.div, B.lerp, B.sat
    mask, app = B.mask, B.append

    P = B.world_pos_m()                     # absolute world position, metres
    N = B.vertex_normal()                   # world normal of the surface
    flip = B.const2(1.0, -1.0)
    # Image-space UVs: V runs against +Y / +Z so a tangent-space normal's
    # (x, y) is the world (U axis, +Y or +Z) direction (DX normal maps).
    qz = mul(mask(P, "rg"), flip)           # top:        (x, -y)
    qx = mul(mask(P, "gb"), flip)           # faces +-X:  (y, -z)
    qy = mul(mask(P, "rb"), flip)           # faces +-Y:  (x, -z)
    cr, sr = math.cos(math.radians(ROT_DEG)), math.sin(math.radians(ROT_DEG))
    rot_u, rot_v = B.const2(cr, sr), B.const2(-sr, cr)

    def rotate(v2):
        return add(mul(mask(v2, "r"), rot_u), mul(mask(v2, "g"), rot_v))

    qr = rotate(qz)

    # Macro masks: two low-frequency samples of the soil height map.
    mid, gain = S("SoilDispMid"), S("SoilDispGain")
    m_a = B.tex("SoilDisp", div(qz, S("MacroM")), "R", mip=4)
    m_b = B.tex("SoilDisp", div(qr, mul(S("MacroM"), K(MACRO_B_SCALE))), "R", mip=4)
    d_a, d_b = sub(m_a, mid), sub(m_b, mid)
    macro = sat(add(mul(mul(add(d_a, d_b), K(0.5)), mul(gain, S("MacroContrast"))), K(0.5)))
    macro_b = sat(add(mul(d_b, gain), K(0.5)))

    # Soil: base sample + rotated, lower-frequency sample blended by m_a.
    uv_a = div(qz, S("SoilTileM"))
    uv_a2 = div(mul(qr, S("AntiTileScale")), S("SoilTileM"))
    w_rot = mul(sat(add(mul(mul(d_a, gain), K(2.0)), K(0.5))), S("AntiTileAmount"))
    col_a = lerp(B.tex("SoilColor", uv_a, "RGB"), B.tex("SoilColor", uv_a2, "RGB"), w_rot)
    t_a = lerp(mask(B.tex("SoilNormal", uv_a, "RGB"), "rg"),
               rotate(mask(B.tex("SoilNormal", uv_a2, "RGB"), "rg")), w_rot)
    r_a = lerp(B.tex("SoilRough", uv_a, "R"), B.tex("SoilRough", uv_a2, "R"), w_rot)
    ao_a = lerp(B.tex("SoilAO", uv_a, "R"), B.tex("SoilAO", uv_a2, "R"), w_rot)
    hp_a = sub(B.tex("SoilAO", uv_a, "R", mip=5), ao_a)     # crack mask source
    h_a = B.tex("SoilDisp", uv_a, "R")

    def dye(pfx, col, hp):
        """Desaturate, re-dye to the canon tint, push the cavity colour
        into the cracks (hp = blurred AO - AO)."""
        lum = B.dot(col, B.const3(0.2126, 0.7152, 0.0722))
        d = lerp(col, lum, S(pfx + "Desat"))
        d = lerp(d, div(d, S(pfx + "MeanLum")), S(pfx + "DyeNormalize"))
        d = mul(mul(d, V(pfx + "Tint")), S(pfx + "Brightness"))
        lo = S(pfx + "CavityLo")
        cav = sat(div(sub(hp, lo), B.max(sub(S(pfx + "CavityHi"), lo), K(0.02))))
        return lerp(d, V(pfx + "CavityColor"), mul(cav, S(pfx + "CavityAmount")))

    # Second soil in macro patches.
    uv_b = div(qz, S("SoilBTileM"))
    col_b = B.tex("SoilBColor", uv_b, "RGB")
    t_b = mask(B.tex("SoilBNormal", uv_b, "RGB"), "rg")
    r_b = B.tex("SoilBRough", uv_b, "R")
    ao_b = B.tex("SoilBAO", uv_b, "R")
    hp_b = sub(B.tex("SoilBAO", uv_b, "R", mip=5), ao_b)
    h_b = B.tex("SoilBDisp", uv_b, "R")
    w_sb = add(mul(mul(sub(m_b, S("SoilBThreshold")), gain), S("SoilBSharp")),
               mul(mul(sub(h_b, S("SoilBDispMid")), S("SoilBDispGain")), S("SoilBHeightBlend")))
    w_sb = mul(sat(add(w_sb, K(0.5))), sat(mul(S("SoilBMix"), K(20.0))))

    # Slope rock, triplanar.
    w3 = B.abs(N)
    w3 = mul(w3, w3)
    w3 = mul(w3, w3)
    w3 = div(w3, B.dot(w3, B.const3(1.0, 1.0, 1.0)))
    wx, wy, wz = mask(w3, "r"), mask(w3, "g"), mask(w3, "b")
    nstr = S("NormalStrength")
    n_x, n_y, n_z = mask(N, "r"), mask(N, "g"), mask(N, "b")
    col_s = r_s = ao_s = hp_s = n_s = None
    for q, w, axis in ((qx, wx, "x"), (qy, wy, "y"), (qz, wz, "z")):
        uv = div(q, S("SlopeTileM"))
        c = mul(B.tex("SlopeColor", uv, "RGB"), w)
        r = mul(B.tex("SlopeRough", uv, "R"), w)
        o_raw = B.tex("SlopeAO", uv, "R")
        o = mul(o_raw, w)
        hp = mul(sub(B.tex("SlopeAO", uv, "R", mip=5), o_raw), w)
        t = mul(mask(B.tex("SlopeNormal", uv, "RGB"), "rg"), nstr)
        tx, ty = mask(t, "r"), mask(t, "g")
        if axis == "x":      # U = +Y, image-up = +Z
            n = app(n_x, add(t, mask(N, "gb")))
        elif axis == "y":    # U = +X, image-up = +Z
            n = app(app(add(tx, n_x), n_y), add(ty, n_z))
        else:                # U = +X, image-up = +Y
            n = app(add(t, mask(N, "rg")), n_z)
        n = mul(n, w)
        col_s = c if col_s is None else add(col_s, c)
        r_s = r if r_s is None else add(r_s, r)
        ao_s = o if ao_s is None else add(ao_s, o)
        hp_s = hp if hp_s is None else add(hp_s, hp)
        n_s = n if n_s is None else add(n_s, n)
    n_s = B.normalize(n_s)

    up = sat(div(sub(S("SlopeCosStart"), n_z), S("SlopeCosRange")))
    w_s = add(sub(mul(up, K(2.0)), K(1.0)),
              mul(mul(sub(h_a, mid), gain), S("SlopeJitter")))
    w_s = sat(add(mul(w_s, S("SlopeSharp")), K(0.5)))

    # Combine.
    t_soil = mul(lerp(t_a, t_b, w_sb), nstr)
    n_soil = B.normalize(app(add(t_soil, mask(N, "rg")), n_z))
    albedo = lerp(lerp(dye("Soil", col_a, hp_a), dye("SoilB", col_b, hp_b), w_sb),
                  dye("Slope", col_s, hp_s), w_s)
    rough = lerp(lerp(mul(r_a, S("SoilRoughMul")), mul(r_b, S("SoilBRoughMul")), w_sb),
                 mul(r_s, S("SlopeRoughMul")), w_s)
    ao = lerp(lerp(ao_a, ao_b, w_sb), ao_s, w_s)
    hp = lerp(lerp(hp_a, hp_b, w_sb), hp_s, w_s)
    normal = B.normalize(lerp(n_soil, n_s, w_s))

    # Macro brightness + hue.
    mv = S("MacroVar")
    albedo = mul(albedo, add(sub(K(1.0), mv), mul(mul(mv, K(2.0)), macro)))
    albedo = mul(albedo, lerp(V("MacroHueA"), V("MacroHueB"), macro_b))

    # Overlay: macro tint / stain / cavity seams / wind streaks.
    w_m = lerp(macro, B.one_minus(macro), S("OverlayInvert"))
    olo = S("OverlayHPLo")
    w_c = sat(div(sub(hp, olo), B.max(sub(S("OverlayHPHi"), olo), K(0.02))))
    st = B.tex("SoilDisp", app(div(mask(qz, "r"), S("StreakLenM")),
                               div(mask(qz, "g"), S("StreakWidthM"))), "R", mip=3)
    slo = S("StreakLo")
    w_st = sat(div(sub(st, slo), B.max(sub(S("StreakHi"), slo), K(0.02))))
    w_o = lerp(lerp(w_m, w_c, S("OverlayCavity")), w_st, S("OverlayStreak"))
    w_o = mul(mul(w_o, S("OverlayAmount")), sub(K(1.0), mul(w_s, K(0.7))))
    albedo = lerp(albedo, V("OverlayColor"), w_o)

    # Grain flecks (glass sparkle, magnetite).
    fk = B.tex("SoilDisp", div(qz, S("FleckTileM")), "R")
    flo = S("FleckLo")
    fl = sat(div(sub(fk, flo), B.max(sub(S("FleckHi"), flo), K(0.01))))
    fl = mul(mul(fl, S("FleckAmount")), B.one_minus(w_s))
    albedo = lerp(albedo, V("FleckColor"), fl)
    rough = lerp(rough, S("FleckRough"), fl)
    metal = mul(fl, S("FleckMetal"))

    return {"base_color": sat(albedo), "normal": normal, "roughness": sat(rough),
            "metallic": metal, "ao": lerp(K(1.0), ao, S("AOStrength"))}


# ─── Editor back end ─────────────────────────────────────────────────

def _sampler_for(tex):
    """The sampler type a texture needs (UE rejects a mismatch, which
    fails the whole master). Mirrors GetSamplerTypeForTexture."""
    ST = unreal.MaterialSamplerType
    TC = unreal.TextureCompressionSettings
    try:
        cs = tex.get_editor_property("compression_settings")
        srgb = bool(tex.get_editor_property("srgb"))
    except Exception:
        return ST.SAMPLERTYPE_COLOR
    try:
        vt = bool(tex.get_editor_property("virtual_texture_streaming"))
    except Exception:
        vt = False
    if cs == TC.TC_NORMALMAP:
        name = "SAMPLERTYPE_NORMAL"
    elif cs == TC.TC_GRAYSCALE:
        name = "SAMPLERTYPE_GRAYSCALE" if srgb else "SAMPLERTYPE_LINEAR_GRAYSCALE"
    elif cs == TC.TC_MASKS:
        name = "SAMPLERTYPE_MASKS"
    elif cs == TC.TC_ALPHA:
        name = "SAMPLERTYPE_ALPHA"
    else:
        name = "SAMPLERTYPE_COLOR" if srgb else "SAMPLERTYPE_LINEAR_COLOR"
    if vt:
        name = name.replace("SAMPLERTYPE_", "SAMPLERTYPE_VIRTUAL_")
    return getattr(ST, name, ST.SAMPLERTYPE_COLOR)


class _UEBackend(object):
    """Creates the expressions in `mat`. Values are (expression, output)."""

    COLS = 36

    def __init__(self, mat, defaults):
        self.mat = mat
        self.defaults = defaults          # ground_params() of the dev family
        self.n = 0
        self.params = {}
        self.consts = {}
        self.textures = {}
        self.n_samples = 0
        self.MEL = unreal.MaterialEditingLibrary

    def _new(self, cls):
        x = -6000 + (self.n // self.COLS) * 280
        y = -2400 + (self.n % self.COLS) * 140
        self.n += 1
        return self.MEL.create_material_expression(self.mat, cls, x, y)

    def _link(self, src, node, pin):
        expr, out = src
        self.MEL.connect_material_expressions(expr, out, node, pin)

    def _op(self, cls, *pins):
        node = self._new(cls)
        for src, pin in pins:
            self._link(src, node, pin)
        return (node, "")

    # sources
    def world_pos_m(self):
        wp = (self._new(unreal.MaterialExpressionWorldPosition), "")
        return self.div(wp, self.const(100.0))

    def vertex_normal(self):
        return (self._new(unreal.MaterialExpressionVertexNormalWS), "")

    def const(self, v):
        key = ("c", round(float(v), 6))
        if key not in self.consts:
            node = self._new(unreal.MaterialExpressionConstant)
            node.set_editor_property("r", float(v))
            self.consts[key] = (node, "")
        return self.consts[key]

    def const2(self, a, b):
        key = ("c2", round(a, 6), round(b, 6))
        if key not in self.consts:
            node = self._new(unreal.MaterialExpressionConstant2Vector)
            node.set_editor_property("r", float(a))
            node.set_editor_property("g", float(b))
            self.consts[key] = (node, "")
        return self.consts[key]

    def const3(self, r, g, b):
        key = ("c3", round(r, 6), round(g, 6), round(b, 6))
        if key not in self.consts:
            node = self._new(unreal.MaterialExpressionConstant3Vector)
            node.set_editor_property("constant", unreal.LinearColor(r, g, b, 1.0))
            self.consts[key] = (node, "")
        return self.consts[key]

    def _group(self, node, name):
        for pre in ("SoilB", "Soil", "Slope", "Overlay", "Streak", "Fleck", "Macro", "AntiTile"):
            if name.startswith(pre):
                try:
                    node.set_editor_property("group", pre)
                except Exception:
                    pass
                return

    def scalar(self, name):
        if name not in self.params:
            node = self._new(unreal.MaterialExpressionScalarParameter)
            node.set_editor_property("parameter_name", name)
            node.set_editor_property("default_value",
                                     float(self.defaults["scalars"].get(name, 0.0)))
            self._group(node, name)
            self.params[name] = (node, "")
        return self.params[name]

    def vector(self, name):
        if name not in self.params:
            node = self._new(unreal.MaterialExpressionVectorParameter)
            node.set_editor_property("parameter_name", name)
            r, g, b = self.defaults["vectors"].get(name, (0.5, 0.5, 0.5))
            node.set_editor_property("default_value", unreal.LinearColor(r, g, b, 1.0))
            self._group(node, name)
            self.params[name] = (node, "")
        return self.params[name]

    def _texture(self, name):
        if name not in self.textures:
            p = self.defaults["textures"].get(name)
            t = unreal.load_asset(p) if p else None
            if t is None:
                raise RuntimeError("default texture for {} missing ({}) -- "
                                   "import the scan library first".format(name, p))
            self.textures[name] = t
        return self.textures[name]

    def tex(self, name, uv, out, mip=None):
        t = self._texture(name)
        node = self._new(unreal.MaterialExpressionTextureSampleParameter2D)
        self.n_samples += 1
        node.set_editor_property("parameter_name", name)
        # Default texture FIRST: sampler_type is validated against it.
        node.set_editor_property("texture", t)
        node.set_editor_property("sampler_type", _sampler_for(t))
        try:   # shared wrap samplers: this master takes ~30 samples
            node.set_editor_property("sampler_source",
                                     unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        except Exception:
            pass
        if mip is not None:
            try:
                node.set_editor_property("mip_value_mode",
                                         unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
                node.set_editor_property("const_mip_value", int(mip))
            except Exception:
                pass            # falls back to normal mips (finer macro mask)
        self._group(node, name)
        self._link(uv, node, "UVs")
        return (node, out)

    # maths
    def add(self, a, b):
        return self._op(unreal.MaterialExpressionAdd, (a, "A"), (b, "B"))

    def sub(self, a, b):
        return self._op(unreal.MaterialExpressionSubtract, (a, "A"), (b, "B"))

    def mul(self, a, b):
        return self._op(unreal.MaterialExpressionMultiply, (a, "A"), (b, "B"))

    def div(self, a, b):
        return self._op(unreal.MaterialExpressionDivide, (a, "A"), (b, "B"))

    def max(self, a, b):
        return self._op(unreal.MaterialExpressionMax, (a, "A"), (b, "B"))

    def lerp(self, a, b, alpha):
        return self._op(unreal.MaterialExpressionLinearInterpolate,
                        (a, "A"), (b, "B"), (alpha, "Alpha"))

    def sat(self, a):
        return self._op(unreal.MaterialExpressionSaturate, (a, ""))

    def one_minus(self, a):
        return self._op(unreal.MaterialExpressionOneMinus, (a, ""))

    def abs(self, a):
        return self._op(unreal.MaterialExpressionAbs, (a, ""))

    def normalize(self, a):
        return self._op(unreal.MaterialExpressionNormalize, (a, ""))

    def dot(self, a, b):
        return self._op(unreal.MaterialExpressionDotProduct, (a, "A"), (b, "B"))

    def append(self, a, b):
        return self._op(unreal.MaterialExpressionAppendVector, (a, "A"), (b, "B"))

    def mask(self, a, chans):
        node = self._new(unreal.MaterialExpressionComponentMask)
        for ch in "rgba":
            node.set_editor_property(ch, ch in chans)
        self._link(a, node, "")
        return (node, "")


# ─── Editor build steps ──────────────────────────────────────────────

def _ensure_dir(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def build_master(force=False):
    """Create / rebuild M_QR_Ground. Returns the material or None."""
    EAL = unreal.EditorAssetLibrary
    MEL = unreal.MaterialEditingLibrary
    C = catalog()
    path = "{}/{}".format(MASTER_DIR, MASTER_NAME)
    defaults = ground_params(C.BIOME_GROUND[DEV_PROFILE])
    mat = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if mat is not None:
        if not force and EAL.get_metadata_tag(mat, VERSION_TAG) == MASTER_VERSION:
            print("[ground] {} up to date ({})".format(MASTER_NAME, MASTER_VERSION))
            return mat
        MEL.delete_all_material_expressions(mat)     # rebuild in place
    else:
        _ensure_dir(MASTER_DIR)
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            MASTER_NAME, MASTER_DIR, unreal.Material, unreal.MaterialFactoryNew())
        if mat is None:
            print("[ground] could not create {}".format(path))
            return None
    mat.set_editor_property("tangent_space_normal", False)   # world-space normals
    B = _UEBackend(mat, defaults)
    try:
        out = build_graph(B)
    except Exception as e:
        print("[ground] graph build failed: {}".format(e))
        return None
    MP = unreal.MaterialProperty
    for key, prop in (("base_color", MP.MP_BASE_COLOR), ("normal", MP.MP_NORMAL),
                      ("roughness", MP.MP_ROUGHNESS), ("metallic", MP.MP_METALLIC),
                      ("ao", MP.MP_AMBIENT_OCCLUSION)):
        expr, pin = out[key]
        MEL.connect_material_property(expr, pin, prop)
    MEL.recompile_material(mat)
    EAL.set_metadata_tag(mat, VERSION_TAG, MASTER_VERSION)
    EAL.save_loaded_asset(mat)
    print("[ground] {} built: {} expressions, {} parameters, {} texture samples "
          "({} textures)".format(MASTER_NAME, B.n, len(B.params), B.n_samples,
                                 len(B.textures)))
    return mat


def build_instance(name, master):
    """Create or update the MI for a family / profile. Returns it."""
    EAL = unreal.EditorAssetLibrary
    MEL = unreal.MaterialEditingLibrary
    mname = mi_name(name)
    path = "{}/{}".format(GROUND_DIR, mname)
    params = ground_params(name)
    _ensure_dir(GROUND_DIR)
    mi = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if mi is None:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            mname, GROUND_DIR, unreal.MaterialInstanceConstant,
            unreal.MaterialInstanceConstantFactoryNew())
        if mi is None:
            print("[ground]   could not create {}".format(path))
            return None
    mi.set_editor_property("parent", master)
    missing = []
    for pname, tpath in sorted(params["textures"].items()):
        t = unreal.load_asset(tpath)
        if t is None:
            missing.append(tpath)
            continue
        MEL.set_material_instance_texture_parameter_value(mi, pname, t)
    for pname, v in sorted(params["scalars"].items()):
        MEL.set_material_instance_scalar_parameter_value(mi, pname, float(v))
    for pname, rgb in sorted(params["vectors"].items()):
        MEL.set_material_instance_vector_parameter_value(
            mi, pname, unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    try:
        MEL.update_material_instance(mi)
    except Exception:
        pass
    EAL.save_loaded_asset(mi)
    if missing:
        print("[ground]   {}: {} texture(s) missing, e.g. {}".format(
            mname, len(missing), missing[0]))
    return mi


def build_instances(master):
    """Every family MI, then a profile MI for each tweaked profile.
    Returns {family or profile: mi}."""
    C = catalog()
    out = {}
    for fam in sorted(C.GROUND_FAMILIES):
        out[fam] = build_instance(fam, master)
    for prof in sorted(C.GROUND_PROFILE_TWEAKS):
        if prof in C.BIOME_GROUND:
            out[prof] = build_instance(prof, master)
    print("[ground] {} ground instances in {}".format(
        len([m for m in out.values() if m]), GROUND_DIR))
    return out


def mi_for_profile(profile):
    """The ground MI asset path a BP_ profile paints with."""
    return "{}/{}.{}".format(GROUND_DIR, mi_name(profile), mi_name(profile))


def restamp_biomes():
    """Point every BP_* biome profile's LandscapeMaterial at its ground."""
    EAL = unreal.EditorAssetLibrary
    C = catalog()
    if not EAL.does_directory_exist(BIOME_DIR):
        print("[ground] no biome profiles yet -- run qr_seed_biome_profiles first")
        return 0
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    stamped = 0
    for ad in reg.get_assets_by_path(BIOME_DIR, recursive=True):
        name = str(ad.asset_name)
        if name not in C.BIOME_GROUND:
            continue
        mi = unreal.load_asset(mi_for_profile(name))
        prof = unreal.load_asset("{}.{}".format(ad.package_name, ad.asset_name))
        if not (mi and prof):
            continue
        try:
            prof.set_editor_property("landscape_material", mi)
            EAL.save_loaded_asset(prof)
            stamped += 1
        except Exception as e:
            print("[ground]   {}: {}".format(name, e))
    print("[ground] {} biome profiles paint scanned ground".format(stamped))
    return stamped


def apply_to_level(profile=DEV_PROFILE):
    """Paint the open level's dev floor, proc-world ground and the
    dev-test terrain (QR_Terrain_* domes / landscape) with a profile's
    ground (BasaltShelf by default). Returns the number of actors."""
    mi = unreal.load_asset(mi_for_profile(profile))
    if mi is None:
        print("[ground] {} missing -- run() first".format(mi_for_profile(profile)))
        return 0
    try:
        actors = unreal.get_editor_subsystem(
            unreal.EditorActorSubsystem).get_all_level_actors()
    except Exception:
        actors = unreal.EditorLevelLibrary.get_all_level_actors()
    painted = 0
    for a in actors:
        label = a.get_actor_label()
        if not (label in LEVEL_LABELS or label.startswith(LEVEL_PREFIXES)):
            continue
        if isinstance(a, unreal.LandscapeProxy):
            try:
                a.set_editor_property("landscape_material", mi)
                painted += 1
            except Exception as e:
                print("[ground]   {}: {}".format(label, e))
            continue
        smc = a.get_component_by_class(unreal.StaticMeshComponent)
        if smc is None:
            continue
        n = max(1, smc.get_num_materials())
        for i in range(n):
            smc.set_material(i, mi)
        painted += 1
    print("[ground] {} level actor(s) painted with {}".format(painted, mi.get_name()))
    return painted


def run(paint_level=True, force_master=False):
    """Master + every family / profile MI + biome restamp (+ the open
    level's floor and terrain). Needs the scan textures imported
    (qr_import_scan_textures.run() does that and then calls this)."""
    print("\n=== qr_ground_materials ===")
    catalog(reload=True)
    load_stats(reload=True)
    master = build_master(force=force_master)
    if master is None:
        return None
    mis = build_instances(master)
    restamp_biomes()
    if paint_level:
        apply_to_level()
    print("[ground] DONE. Dev floor / terrain: {}".format(mi_name(DEV_PROFILE)))
    return mis


if __name__ == "__main__":
    run()
