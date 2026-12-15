"""Optional v4 procedural terrain shader. No level edits or existing material rebuild."""
from pathlib import Path
import runpy

HERE = Path(__file__).resolve().parent
NAME = "M_QR_Wildlands_Detail"
FAMILIES = ("Hardpan", "MossMat", "WetSilt", "Frost", "Basalt")


def layers(ground):
    params = {k: ground["ground_params"]("Ground"+k) for k in FAMILIES}
    textures = {k+m: p["textures"]["Soil"+m] for k, p in params.items()
                for m in ("Color", "Normal", "Rough")}
    return params, textures


def graph(b, params, weights):
    # World XY in metres anchors every sector to the same texels.
    xy = b.mul(b.mask(b.world_pos_m(), "rg"), b.const2(1., -1.))
    luminance = b.const3(.2126, .7152, .0722)
    # Two oblique, low frequency reads from the same scanned soil. No
    # extra texture dependencies. Warp all three maps together so relief
    # and roughness stay registered with the grain across sector seams.
    x, y = b.mask(xy, "r"), b.mask(xy, "g")
    rotated = b.add(b.mul(x, b.const2(.8, .6)), b.mul(y, b.const2(-.6, .8)))
    mean = params["Hardpan"]["scalars"]["SoilMeanLum"]

    def variation(coord, scale):
        rgb = b.tex("HardpanColor", b.div(coord, b.const(scale)), "RGB", mip=4)
        lum = b.dot(rgb, luminance)
        contrast = b.mul(b.sub(lum, b.const(mean)), b.const(.7/max(mean, .025)))
        return b.sub(b.sat(b.add(b.const(.5), contrast)), b.const(.5))

    broad, fine = variation(rotated, 43.), variation(xy, 13.)
    coords = b.add(xy, b.mul(b.append(broad, fine), b.const2(.58, .18)))
    stain = b.add(b.mul(broad, b.const(.34)), b.mul(fine, b.const(.19)))
    out = None
    for name, weight in zip(FAMILIES, (None, *weights)):
        sc = params[name]["scalars"]
        uv = b.div(coords, b.const(sc["SoilTileM"]))
        rgb = b.tex(name+"Color", uv, "RGB")
        neutral = b.lerp(rgb, b.dot(rgb, luminance), b.const(sc["SoilDesat"]))
        gain = sc["SoilBrightness"] / (sc["SoilMeanLum"] if sc["SoilDyeNormalize"] else 1.)
        tint = b.const3(*(gain*x for x in params[name]["vectors"]["SoilTint"]))
        layer = (b.sat(b.mul(neutral, tint)), b.tex(name+"Normal", uv, "RGB"),
                 b.sat(b.mul(b.tex(name+"Rough", uv, "R"), b.const(sc["SoilRoughMul"]))))
        if out is None:
            out = layer
            continue
        # Break up linear paint transitions while preserving pure masks.
        border = b.mul(weight, b.one_minus(weight))
        mix = b.sat(b.add(weight, b.mul(b.mul(border, fine), b.const(1.4))))
        out = tuple(b.lerp(a, v, mix) for a, v in zip(out, layer))
    color = b.sat(b.mul(out[0], b.add(b.const(1.), stain)))
    return color, b.normalize(out[1]), out[2]


def run():
    import unreal
    g = runpy.run_path(str(HERE/"qr_ground_materials.py"))
    directory = g["GROUND_DIR"]
    path = directory+"/"+NAME
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(path):
        unreal.log("[QRsurface] Keeping "+path)
        return
    params, textures = layers(g)
    missing = {p for p in textures.values() if not assets.does_asset_exist(p)}
    if missing:
        scan = runpy.run_path(str(HERE/"qr_import_scan_textures.py"))
        scan["_import_textures"](only=missing)
    for p in textures.values():
        if not assets.does_asset_exist(p) or not unreal.load_asset(p):
            raise RuntimeError("Missing "+p)
    g["_ensure_dir"](directory)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, directory, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Could not create "+path)

    class Backend(g["_UEBackend"]):
        def _link(self, src, node, pin):
            if not self.MEL.connect_material_expressions(*src, node, pin):
                raise RuntimeError(f"Cannot connect {src} to {node} {pin}")

    b = Backend(mat, {"textures": textures})
    vertex = b._new(unreal.MaterialExpressionVertexColor)
    outputs = graph(b, params, [(vertex, pin) for pin in "RGBA"])
    props = unreal.MaterialProperty
    for out, prop in zip(outputs, (props.MP_BASE_COLOR, props.MP_NORMAL, props.MP_ROUGHNESS)):
        if not b.MEL.connect_material_property(*out, prop):
            raise RuntimeError("Could not wire "+str(prop))
    b.MEL.recompile_material(mat)
    if not assets.save_loaded_asset(mat):
        raise RuntimeError("Could not save "+path)
    unreal.log("[QRsurface] Saved "+path)
