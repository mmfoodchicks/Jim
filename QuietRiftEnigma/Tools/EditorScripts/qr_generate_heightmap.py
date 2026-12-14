"""Export an editor grid to UE Landscape import files. Does not save the level.

With a QRWorldGenSeedActor in the editor level, use the Python console:
    import runpy, unreal
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    terrain = runpy.run_path(project + "/Tools/EditorScripts/qr_generate_heightmap.py")
    terrain["run_start"]()
    # With the optional Quiet Rift Terrain Preview plugin, in an empty test map:
    terrain["run_start"](import_to_level=True)

run_start() generates the actor's grid and exports an 8.064 km crash-site
window with the scan catalog's ground families. run() after Generate keeps
the full-grid, seven-layer workflow. Both use the same world-space sampler.
A bake is a fixed-seed preview. New Game still rolls a fresh world.
"""
from array import array
from functools import lru_cache
import json
import math
import os
import runpy
import struct
import zlib

try:
    import unreal
except ImportError:
    unreal = None  # Off-engine exporter tests.


# 63 quads per section, 2x2 sections per component, 4/8/16 components per axis.
LANDSCAPE_RESOLUTIONS = {"small": 505, "medium": 1009, "large": 2017}
# QRIsGoodStartSite checks a 60 m ring. Allow another 50 m for the
# enclosing Landscape triangles at up to 32 m per quad.
PAD_M = 110.0
BLEND_END_M = 350.0

# Per-band base elevation as a fraction of 16-bit range (0..65535).
# Remnant band sinks to make the Rift visible; Hazard belt rings high
# so traversal terminates naturally.
BAND_ELEVATION = {
    "Remnant":    0.10,  # crater / Rift entrance
    "Deep":       0.50,  # broken vertical terrain
    "Mid":        0.45,  # rolling
    "Surface":    0.42,  # plains
    "Hazardbelt": 0.90,  # raised barrier ring
}


# ─── Biome → ground material layer ──────────────────────────────────
# Each macro biome paints one canonical ground layer. The landscape
# material is a Layer Blend of these; the weightmaps decide where each
# layer shows. Keep in sync with the 14 biomes in
# UQRWorldGenSubsystem::PopulateDefaultBandPools.
BIOME_GROUND_LAYER = {
    "BasaltShelf":    "Basalt",
    "CraterFloors":   "Basalt",
    "CanyonWebs":     "Basalt",
    "RidgeShadows":   "Basalt",
    "ThermalCracks":  "Slate",
    "MagneticRidges": "Slate",
    "HighRims":       "Slate",
    "MeltlineEdges":  "Moss",
    "ShallowFens":    "Moss",
    "MossFields":     "Moss",
    "WetBasins":      "Mud",
    "WindPlains":     "Glass",
    "GlassDunes":     "Glass",
    "ColdBasins":     "Ice",
    "HazardBelt":     "Hazard",
}


# ─── Value noise (smooth fractal) ───────────────────────────────────
# The previous sin-hash "perlin" had zero spatial correlation — it was
# white noise, which produces spiky unusable terrain. This is real
# value noise: hash the integer lattice, smoothstep-interpolate, sum
# octaves.

@lru_cache(maxsize=32768)
def _vn_hash(ix, iy, seed):
    """Integer lattice hash → float in [0, 1]."""
    h = (ix * 374761393 + iy * 668265263 + seed * 2654435761) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = (h ^ (h >> 16)) & 0xFFFFFFFF
    return h / 4294967295.0


def _smoothstep(t):
    return t * t * (3.0 - 2.0 * t)


def _value_noise(x, y, seed):
    ix = int(math.floor(x))
    iy = int(math.floor(y))
    fx = x - ix
    fy = y - iy
    v00 = _vn_hash(ix,     iy,     seed)
    v10 = _vn_hash(ix + 1, iy,     seed)
    v01 = _vn_hash(ix,     iy + 1, seed)
    v11 = _vn_hash(ix + 1, iy + 1, seed)
    ux = _smoothstep(fx)
    uy = _smoothstep(fy)
    a = v00 + (v10 - v00) * ux
    b = v01 + (v11 - v01) * ux
    return a + (b - a) * uy


def _fbm(x, y, seed, octaves=4):
    """Fractal sum of value noise → [-1, 1]."""
    total = 0.0
    amp = 1.0
    freq = 1.0
    norm = 0.0
    for o in range(octaves):
        total += _value_noise(x * freq, y * freq, seed + o * 1013) * amp
        norm += amp
        amp *= 0.5
        freq *= 2.0
    return (total / norm) * 2.0 - 1.0


# ─── PNG / raw writers ──────────────────────────────────────────────

def _png(width, height, bit_depth, raw, path):
    sig = b'\x89PNG\r\n\x1a\n'

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff))

    ihdr = struct.pack(">IIBBBBB", width, height, bit_depth, 0, 0, 0, 0)
    idat = zlib.compress(bytes(raw), 9)
    with open(path, 'wb') as f:
        f.write(sig)
        f.write(chunk(b'IHDR', ihdr))
        f.write(chunk(b'IDAT', idat))
        f.write(chunk(b'IEND', b''))


def _write_png_16(width, height, pixels16, path):
    """16-bit grayscale PNG. pixels16 = width*height ints in [0..65535]."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter byte: none
        for px in pixels16[y * width:(y + 1) * width]:
            raw += struct.pack(">H", max(0, min(65535, int(px))))
    _png(width, height, 16, raw, path)


def _write_png_8(width, height, pixels8, path):
    """8-bit grayscale PNG. pixels8 = width*height ints in [0..255]."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for px in pixels8[y * width:(y + 1) * width]:
            raw.append(max(0, min(255, int(px))))
    _png(width, height, 8, raw, path)


def _write_raw_r16(width, height, pixels16, path):
    """Headerless little-endian 16-bit raw (.r16) — the format UE's
    Landscape Import tool reads most predictably."""
    buf = bytearray()
    for px in pixels16:
        buf += struct.pack("<H", max(0, min(65535, int(px))))
    with open(path, 'wb') as f:
        f.write(bytes(buf))


# ─── Cell → elevation ───────────────────────────────────────────────

def _band_elevation_for_cell(cell):
    """Map a UQRWorldGenSubsystem cell to a 0..1 base elevation."""
    if str(cell.macro_biome) == "HazardBelt":
        return BAND_ELEVATION["Hazardbelt"]
    # Both QRDepthBand.DEEP and <QRDepthBand.DEEP: 2> occur in bindings.
    band = str(cell.depth_band).split(".")[-1].split(":")[0].strip("<> ").title()
    if band not in BAND_ELEVATION:
        raise ValueError("Unexpected depth band: {}".format(cell.depth_band))
    return BAND_ELEVATION[band]


# ─── Subsystem fetch ────────────────────────────────────────────────

def _get_worldgen_subsystem(world):
    """UE 5.7 Python doesn't expose World.get_subsystem uniformly — try
    the known entry points so this survives minor-version drift."""
    for attr in ('get_subsystem', 'get_subsystem_base'):
        m = getattr(world, attr, None)
        if not m:
            continue
        try:
            sub = m(unreal.QRWorldGenSubsystem)
            if sub:
                return sub
        except Exception:
            pass
    helper = getattr(unreal, 'WorldSubsystemBlueprintLibrary', None)
    if helper:
        getter = getattr(helper, 'get_world_subsystem', None)
        if getter:
            try:
                return getter(world, unreal.QRWorldGenSubsystem)
            except Exception:
                pass
    return None


def _box_blur_grid(values, w, h, radius):
    """Separable running-sum box blur over a float grid. O(w*h)."""
    if radius < 1:
        return values
    win = 2 * radius + 1
    tmp = [0.0] * (w * h)
    for y in range(h):
        base = y * w
        acc = values[base] * (radius + 1)
        for x in range(1, radius + 1):
            acc += values[base + min(w - 1, x)]
        for x in range(w):
            tmp[base + x] = acc / win
            acc += (values[base + min(w - 1, x + radius + 1)]
                    - values[base + max(0, x - radius)])
    out = [0.0] * (w * h)
    for x in range(w):
        acc = tmp[x] * (radius + 1)
        for y in range(1, radius + 1):
            acc += tmp[min(h - 1, y) * w + x]
        for y in range(h):
            out[y * w + x] = acc / win
            acc += (tmp[min(h - 1, y + radius + 1) * w + x]
                    - tmp[max(0, y - radius) * w + x])
    return out


def _axis(meters, count, cell_m):
    # Invert GenerateCellRows, where the origin is halfway across the grid
    # and the sample is at the cell center. Extend edge cells to the border.
    g = max(0.0, min(count - 1, meters / cell_m + (count - 1) * 0.5))
    i = int(g)
    return i, min(i + 1, count - 1), g - i


def _sample(src, width, x, y):
    x0, x1, tx = x
    y0, y1, ty = y
    a = y0 * width
    b = y1 * width
    top = src[a+x0] * (1-tx) + src[a+x1] * tx
    bot = src[b+x0] * (1-tx) + src[b+x1] * tx
    return top * (1-ty) + bot * ty


def _window(sub, res, span_km):
    if sub.grid_w != sub.grid_h or sub.grid_w < 1 or sub.cell_size_meters <= 0:
        raise ValueError("Expected a square worldgen grid with positive cell size")
    width = sub.grid_w * sub.cell_size_meters
    span = width if span_km is None else span_km * 1000.0
    if not 2 * BLEND_END_M <= span <= width:
        raise ValueError("Window must fit the grid and include the start transition")
    start = sub.get_surface_start_xy()
    xy = [start.x / 100.0, start.y / 100.0]
    limit = (width - span) / 2
    center = [max(-limit, min(limit, v)) for v in xy]
    if any(not math.isfinite(v) or abs(v - c) + PAD_M > span / 2
           for v, c in zip(xy, center)):
        raise ValueError("Seeded village does not fit inside the grid")
    return dict(seed=sub.world_seed, worldgen_version=sub.world_gen_version,
                world_km=sub.world_map_size_km, grid_size=sub.grid_w,
                cell_m=sub.cell_size_meters, start_xy_m=xy, center_xy_m=center,
                min_xy_m=[c - span / 2 for c in center], span_m=span,
                resolution=res, scale_xyz=[span * 100 / (res-1)] * 2 + [100],
                section_quads=63, sections_per_component_axis=2,
                components_per_axis=(res-1)//126, flat_radius_m=PAD_M)


def _axes(window):
    res = window["resolution"]
    def axis(origin):
        locations = [origin + window["span_m"] * i / (res-1) for i in range(res)]
        return [(v, _axis(v, window["grid_size"], window["cell_m"])) for v in locations]
    return [axis(v) for v in window["min_xy_m"]]


def _build_heightmap(cells, window, axes, noise_scale, noise_amp):
    n, cell_m = window["grid_size"], window["cell_m"]
    base = _box_blur_grid([_band_elevation_for_cell(c) for c in cells], n, n,
                          max(1, math.ceil(128 / cell_m)))
    seed = window["seed"]

    def elevation(mx, my, gx, gy):
        band = _sample(base, n, gx, gy)
        # Frequency is in cycles per metre. Taper the relief near height
        # limits so the Rift and the outer rim don't clip into flat shelves.
        relief = _fbm(mx * noise_scale, my * noise_scale, seed)
        return band + relief * min(noise_amp, band, 1.0 - band)

    sx, sy = window["start_xy_m"]
    pad = elevation(sx, sy, _axis(sx, n, cell_m), _axis(sy, n, cell_m))
    out = array("H")
    xs, ys = axes
    for my, gy in ys:
        for mx, gx in xs:
            distance = math.hypot(mx - sx, my - sy)
            z = pad
            if distance > PAD_M:
                z = elevation(mx, my, gx, gy)
                if distance < BLEND_END_M:
                    t = (distance - PAD_M) / (BLEND_END_M - PAD_M)
                    z = pad + _smoothstep(t) * (z - pad)
            out.append(round(z * 65535))
    return out


def _scan_layers():
    tools = (os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools") if unreal
             else os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    catalog = runpy.run_path(os.path.join(tools, "BlenderScripts", "qr_flora_catalog.py"))
    mapping = {name[3:]: family for name, family in catalog["BIOME_GROUND"].items()}
    mapping["HazardBelt"] = "Hazard"
    return mapping


def _build_weightmaps(cells, window, axes, feather_cells, mapping):
    n, res = window["grid_size"], window["resolution"]
    xs, ys = axes
    tags = [mapping[str(c.macro_biome)] for c in cells]
    # Quantize cumulative coverage so adjacent layers share the rounding
    # remainder. No gaps, even at a junction of many biomes.
    cumulative = array("d", [0.0]) * (res * res)
    layers = list(dict.fromkeys(mapping.values()))
    for layer in layers:
        data = bytearray(res * res)
        if layer in tags:
            src = _box_blur_grid([float(tag == layer) for tag in tags], n, n, feather_cells)
            i = 0
            for _, gy in ys:
                for _, gx in xs:
                    before = cumulative[i]
                    # Running-sum cancellation can leave tiny negative weights.
                    added = max(0.0, _sample(src, n, gx, gy)) * 255
                    after = min(255.0, before + added)
                    data[i] = round(after) - round(before)
                    cumulative[i] = after
                    i += 1
        yield layer, data
    if min(cumulative) < 254.5:
        raise ValueError("Incomplete terrain layer coverage")


def _export(sub, output, resolution_key, span_km, mapping, noise_scale, noise_amp,
            feather_cells):
    res = LANDSCAPE_RESOLUTIONS[resolution_key]
    window = _window(sub, res, span_km)
    cells = sub.cells
    if not sub.generated or len(cells) != sub.grid_w * sub.grid_h:
        raise ValueError("Incomplete worldgen grid")
    if not (0 <= feather_cells <= sub.grid_w and isinstance(feather_cells, int)):
        raise ValueError("Invalid biome feather radius")
    if not (0 <= noise_amp <= 1 and math.isfinite(noise_scale) and noise_scale >= 0):
        raise ValueError("Invalid terrain noise parameters")
    region = "world" if span_km is None else "start_{}m".format(window["span_m"])
    directory = os.path.join(output, "seed_{}_v{}_{}km_{}m".format(
        sub.world_seed, sub.world_gen_version, sub.world_map_size_km, sub.cell_size_meters),
        "{}_{}_{}".format(region, res, "height" if not mapping else
                           "legacy" if mapping == BIOME_GROUND_LAYER else "scans"))
    os.makedirs(directory, exist_ok=True)
    manifest = os.path.join(directory, "Landscape.json")
    # A partial rerun must not leave stale settings next to new data.
    if os.path.exists(manifest):
        os.remove(manifest)
    axes = _axes(window)
    heights = _build_heightmap(cells, window, axes, noise_scale, noise_amp)
    _write_png_16(res, res, heights, os.path.join(directory, "Heightmap.png"))
    _write_raw_r16(res, res, heights, os.path.join(directory, "Heightmap.r16"))
    weights = {}
    if mapping:
        for layer, pixels in _build_weightmaps(cells, window, axes, feather_cells, mapping):
            weights[layer] = "Weight_{}.png".format(layer)
            _write_png_8(res, res, pixels, os.path.join(directory, weights[layer]))
    window.update(heightmap="Heightmap.r16", weightmaps=weights, biome_layers=mapping,
                  noise_cycles_per_m=noise_scale, noise_amp=noise_amp, feather_cells=feather_cells)
    with open(manifest, "w", encoding="utf-8") as f:
        json.dump(window, f, indent=2, allow_nan=False)
    print("[landscape] {} | {} square | scale XYZ {} | center XY (m) {} | start XY (m) {}"
          .format(manifest, res, window["scale_xyz"], window["center_xy_m"], window["start_xy_m"]))
    if window["scale_xyz"][0] > 3200:
        print("[landscape] coarse preview only: use a smaller window to resolve the village")
    return manifest


def _import_preview(manifest, label):
    with open(manifest, encoding="utf-8") as f:
        info = json.load(f)
    x, y = info["min_xy_m"]
    quad_cm = info["scale_xyz"][0]
    if quad_cm > 3200:
        raise ValueError("Preview too coarse for the village. Use a smaller span or higher resolution.")
    path = os.path.join(os.path.dirname(manifest), info["heightmap"])
    if os.path.getsize(path) != 2 * info["resolution"] ** 2:
        raise ValueError("Unexpected heightmap size")
    actor = unreal.QRTerrainPreviewLibrary.import_preview(
        unreal.Paths.convert_relative_path_to_full(path), info["resolution"],
        unreal.Vector(x * 100, y * 100, 0), quad_cm, label)
    if not actor:
        raise RuntimeError("Landscape preview declined. Check LogQRTerrainPreview and use a fresh test map.")
    print("[landscape] Preview geometry created. Check collision and paint before saving.")


def run(resolution_key="medium", noise_scale=1/800, noise_amp=0.12,
        import_to_level=False, landscape_label="QR_GeneratedLandscape",
        with_weightmaps=True, feather_cells=2, *, span_km=None,
        scan_layers=False, generate=False):
    """Export from the current editor world. Noise frequency is cycles/metre."""
    if import_to_level and not hasattr(unreal, "QRTerrainPreviewLibrary"):
        raise RuntimeError("Enable and build Quiet Rift Terrain Preview, or export without import_to_level.")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.QRWorldGenSeedActor)
    if generate:
        if len(actors) != 1:
            raise ValueError("Place exactly one QRWorldGenSeedActor to generate a preview")
        actors[0].generate()
    sub = (actors[0].get_generated_grid() if actors and hasattr(actors[0], "get_generated_grid")
           else _get_worldgen_subsystem(world))
    if not sub or not sub.generated:
        raise RuntimeError("Build the editor target and run Generate on QRWorldGenSeedActor first")
    mapping = (_scan_layers() if scan_layers else BIOME_GROUND_LAYER) if with_weightmaps else {}
    saved = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
    manifest = _export(sub, os.path.join(saved, "QRWorldGen"),
                       resolution_key, span_km, mapping, noise_scale, noise_amp, feather_cells)
    if import_to_level:
        _import_preview(manifest, landscape_label)
    return manifest


def run_start(resolution_key="medium", span_km=8.064, *, import_to_level=False):
    """Export a fixed-seed preview. Optional import creates an unsaved Landscape."""
    return run(resolution_key, span_km=span_km, scan_layers=True, generate=True,
               import_to_level=import_to_level)


if __name__ == "__main__":
    run()
