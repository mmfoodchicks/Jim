"""
qr_apply_pbr_manifest.py -- bring the photoreal model pass into UE.

Reads Content/Meshes/QR_PBR_Manifest.json (written by the Blender
photoreal builders, Tools/BlenderScripts/qr_build_photoreal_*.py) and
for every mesh listed there:

  1. (Re)imports the FBX as a StaticMesh at /Game/Meshes/<Bucket>/<Mesh>
     -- the same path qr_seed_items.py uses, so existing item
     definitions keep pointing at it. Normals are IMPORTED (bevelled
     hard-surface shading + baked normal maps need the authored
     normals), sockets (SOCKET_Grip / SOCKET_Muzzle) and UCX collision
     come from the FBX.
  2. Imports its BC / N / ORM (+ E) textures into /Game/Meshes/<Bucket>/Textures
     with the right settings (BC + E sRGB, N = normal map, ORM = masks,
     linear; ORM alpha = clear-coat weight on coated slots).
  3. Builds two master materials (once, rebuilt in place when the graph
     version changes): M_QR_PBR (default lit) and M_QR_PBR_Coat (clear
     coat: the glassy biogenic-silica cuticle on Rift organisms and
     natural-material gear). Both take EmissiveTex x EmissiveStrength
     (cd/m2) for glow organs. A material instance per texture set in
     /Game/QuietRift/Materials/PBR, assigned to the mesh's slots.

Skeletal meshes listed in the manifest (creatures) are handled the same
way for steps 2-3 if their SkeletalMesh already exists (import those
with qr_import_wildlife_rigged.py first).

Run from the UE Python console AFTER pulling (and after qr_seed_items.py
if you re-seed items -- run this one LAST, it owns these meshes):
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_apply_pbr_manifest.py').read())
  run()                       # import / update everything in the manifest
  run(only='weapons_assets')  # one folder
  run(reimport=False)         # textures + materials only, keep meshes

Idempotent. qr_build_qr_materials.py skips every mesh in the manifest
so it never paints flat colours over these materials.
"""

import json
import os

import unreal

MASTER_DIR = "/Game/QuietRift/Materials/Masters"
MASTER_NAME = "M_QR_PBR"
MASTER_COAT_NAME = "M_QR_PBR_Coat"
# Alpha-tested foliage (slot "alpha": BC alpha = opacity mask): masked +
# two-sided copies of the two masters above.
MASTER_FOLIAGE_NAME = "M_QR_PBR_Foliage"
MASTER_FOLIAGE_COAT_NAME = "M_QR_PBR_FoliageCoat"
MASTER_VERSION = "2"        # bump when the master graph changes
MI_DIR = "/Game/QuietRift/Materials/PBR"
MESH_PKG_ROOT = "/Game/Meshes"

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary

# Disk folder -> /Game/Meshes/<Bucket> (mirror of FOLDER_TO_BUCKET in
# Tools/BlenderScripts/qr_pbr_pipeline.py -- keep the two in step).
FOLDER_TO_BUCKET = {
    'weapons_assets': 'Weapons', 'food_assets': 'Food',
    'attachments_ammo': 'AmmoAttachments', 'rigs_packs': 'RigsPacks',
    'cosmetic_clothing': 'Clothing', 'wildlife': 'Wildlife',
    'Flora': 'Flora', 'remnant_assets': 'Remnant', 'poi_props': 'POIProps',
    'stations': 'Stations', 'vanguard_assets': 'Vanguard',
    'walls_structures': 'Building', 'items_handheld': 'Handheld',
    'wildlife_rigged': 'WildlifeRigged', 'nature_rocks': 'Rocks',
}

# Neutral defaults: flat grey albedo, flat normal, AO 1 / rough 0.8 /
# metal 0. The master and every MI fall back to these, never to another
# mesh's maps.
NEUTRAL = {"bc": ("T_QR_PBR_Default_BC", (128, 128, 128)),
           "n": ("T_QR_PBR_Default_N", (128, 128, 255)),
           "orm": ("T_QR_PBR_Default_ORM", (255, 204, 0)),
           "e": ("T_QR_PBR_Default_E", (0, 0, 0))}
_neutral_cache = {}


def _content_dir():
    return os.path.normpath(unreal.Paths.convert_relative_path_to_full(
        unreal.Paths.project_content_dir()))


def manifest_path():
    return os.path.join(_content_dir(), "Meshes", "QR_PBR_Manifest.json")


def load_manifest():
    p = manifest_path()
    if not os.path.exists(p):
        unreal.log_error("[qr-pbr] manifest not found: " + p)
        return {}
    raw = open(p, "rb").read()
    if raw.startswith(b"version https://git-lfs"):
        unreal.log_error("[qr-pbr] {} is still a Git LFS pointer -- run "
                         "'git lfs pull' in the repo, then run() again.".format(p))
        return {}
    try:
        return json.loads(raw.decode("utf-8")).get("meshes", {})
    except ValueError as e:
        unreal.log_error("[qr-pbr] manifest unreadable ({}): {}".format(e, p))
        return {}


def _bucket_pkg(rel_path):
    """/Game/Meshes/<Bucket>/Textures for a manifest texture path, from
    the folder the PNG lives in (shared sets import once, in one place)."""
    folder = rel_path.replace("\\", "/").split("/")[0]
    return "{}/{}/Textures".format(MESH_PKG_ROOT, FOLDER_TO_BUCKET.get(folder, folder))


def _tools():
    return unreal.AssetToolsHelpers.get_asset_tools()


def _ensure_dir(path):
    if not EAL.does_directory_exist(path):
        EAL.make_directory(path)


# ─── Imports ─────────────────────────────────────────────────────────

def _fbx_options():
    opts = unreal.FbxImportUI()
    opts.set_editor_property("import_mesh", True)
    opts.set_editor_property("import_as_skeletal", False)
    opts.set_editor_property("import_materials", False)
    opts.set_editor_property("import_textures", False)
    opts.set_editor_property("import_animations", False)
    opts.set_editor_property("create_physics_asset", False)
    opts.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = opts.static_mesh_import_data
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("generate_lightmap_u_vs", True)
    sm.set_editor_property("auto_generate_collision", False)   # UCX_ from the FBX
    sm.set_editor_property("remove_degenerates", True)
    try:
        sm.set_editor_property("normal_import_method",
                               unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        sm.set_editor_property("normal_generation_method",
                               unreal.FBXNormalGenerationMethod.MIKK_T_SPACE)
    except Exception:
        pass
    return opts


def _import(filename, dest_pkg, dest_name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", dest_pkg)
    task.set_editor_property("destination_name", dest_name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    if options is not None:
        task.set_editor_property("options", options)
    _tools().import_asset_tasks([task])
    path = "{}/{}".format(dest_pkg, dest_name)
    return unreal.load_asset(path) if EAL.does_asset_exist(path) else None


def _import_texture(png, dest_pkg, kind):
    name = os.path.splitext(os.path.basename(png))[0]
    tex = _import(png, dest_pkg, name)
    if not tex:
        unreal.log_warning("[qr-pbr] texture import failed: " + png)
        return None
    if kind == "n":
        tex.set_editor_property("compression_settings",
                                unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("flip_green_channel", False)   # already DirectX
    elif kind == "orm":
        tex.set_editor_property("compression_settings",
                                unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    else:
        tex.set_editor_property("compression_settings",
                                unreal.TextureCompressionSettings.TC_DEFAULT)
        tex.set_editor_property("srgb", True)
    EAL.save_loaded_asset(tex)
    return tex


def _write_png(path, rgb, size=4):
    """Tiny solid-colour PNG (stdlib only)."""
    import struct
    import zlib
    row = b"\x00" + bytes(rgb) * size
    raw = row * size

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff))
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(png)


def _neutral(key):
    if key in _neutral_cache:
        return _neutral_cache[key]
    name, rgb = NEUTRAL[key]
    path = "{}/{}".format(MASTER_DIR, name)
    tex = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if tex is None:
        _ensure_dir(MASTER_DIR)
        out = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                           "QRPBRDefaults")
        os.makedirs(out, exist_ok=True)
        png = os.path.join(out, name + ".png")
        _write_png(png, rgb)
        tex = _import_texture(png, MASTER_DIR, key)
    _neutral_cache[key] = tex
    return tex


# ─── Master material ─────────────────────────────────────────────────

def _master(defaults, coat=False, masked=False):
    if masked:
        name = MASTER_FOLIAGE_COAT_NAME if coat else MASTER_FOLIAGE_NAME
    else:
        name = MASTER_COAT_NAME if coat else MASTER_NAME
    path = "{}/{}".format(MASTER_DIR, name)
    if EAL.does_asset_exist(path):
        mat = unreal.load_asset(path)
        if EAL.get_metadata_tag(mat, "qr_pbr_ver") == MASTER_VERSION:
            return mat
        # older graph: rebuild in place so every MI keeps its parent
        MEL.delete_all_material_expressions(mat)
        unreal.log("[qr-pbr] rebuilding master " + path)
    else:
        _ensure_dir(MASTER_DIR)
        mat = _tools().create_asset(name, MASTER_DIR, unreal.Material,
                                    unreal.MaterialFactoryNew())

    def tex_param(pname, sampler, default, x, y):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("sampler_type", sampler)
        if default:
            e.set_editor_property("texture", default)
        return e

    def scalar(pname, value, x, y):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("default_value", value)
        return e

    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT if coat
                            else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    bc = tex_param("BaseColorTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, defaults.get("bc"), -900, -300)
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        MEL.connect_material_property(bc, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, -480)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, -360)
    MEL.connect_material_expressions(bc, "RGB", mul, "A")
    MEL.connect_material_expressions(tint, "", mul, "B")
    MEL.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)

    n = tex_param("NormalTex", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, defaults.get("n"), -900, 0)
    MEL.connect_material_property(n, "RGB", unreal.MaterialProperty.MP_NORMAL)

    orm = tex_param("ORMTex", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, defaults.get("orm"), -900, 300)
    MEL.connect_material_property(orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    rs = scalar("RoughnessScale", 1.0, -900, 520)
    rmul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 380)
    MEL.connect_material_expressions(orm, "G", rmul, "A")
    MEL.connect_material_expressions(rs, "", rmul, "B")
    MEL.connect_material_property(rmul, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(orm, "B", unreal.MaterialProperty.MP_METALLIC)

    # Emissive = EmissiveTex x EmissiveStrength (cd/m2 at full white) + Emissive
    et = tex_param("EmissiveTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, defaults.get("e"), -900, 700)
    es = scalar("EmissiveStrength", 0.0, -900, 900)
    emul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 760)
    MEL.connect_material_expressions(et, "RGB", emul, "A")
    MEL.connect_material_expressions(es, "", emul, "B")
    em = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, 1000)
    em.set_editor_property("parameter_name", "Emissive")
    em.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 1))
    eadd = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -300, 820)
    MEL.connect_material_expressions(emul, "", eadd, "A")
    MEL.connect_material_expressions(em, "", eadd, "B")
    MEL.connect_material_property(eadd, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    if coat:
        # ClearCoat = ORM alpha x CoatScale, ClearCoatRoughness = CoatRoughness
        cs = scalar("CoatScale", 1.0, -900, 1200)
        cmul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 1150)
        MEL.connect_material_expressions(orm, "A", cmul, "A")
        MEL.connect_material_expressions(cs, "", cmul, "B")
        MEL.connect_material_property(cmul, "", unreal.MaterialProperty.MP_CUSTOM_DATA0)
        cr = scalar("CoatRoughness", 0.05, -900, 1350)
        MEL.connect_material_property(cr, "", unreal.MaterialProperty.MP_CUSTOM_DATA1)

    MEL.recompile_material(mat)
    EAL.set_metadata_tag(mat, "qr_pbr_ver", MASTER_VERSION)
    EAL.save_loaded_asset(mat)
    unreal.log("[qr-pbr] master ready " + path)
    return mat


def _mic(slot_name, master, texs, slot=None):
    _ensure_dir(MI_DIR)
    base = slot_name[2:] if slot_name.startswith("M_") else slot_name
    name = "MI_PBR_" + "".join(c if (c.isalnum() or c == "_") else "_" for c in base)
    path = "{}/{}".format(MI_DIR, name)
    mic = unreal.load_asset(path) if EAL.does_asset_exist(path) else _tools().create_asset(
        name, MI_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mic.set_editor_property("parent", master)
    slot = slot or {}
    for param, key in (("BaseColorTex", "bc"), ("NormalTex", "n"), ("ORMTex", "orm"),
                       ("EmissiveTex", "e")):
        # every parameter set explicitly: a missing map means neutral,
        # never whatever the master happened to default to
        tex = texs.get(key) or _neutral(key)
        if tex:
            MEL.set_material_instance_texture_parameter_value(mic, param, tex)
    MEL.set_material_instance_scalar_parameter_value(
        mic, "EmissiveStrength", float(slot.get("e_nits", 0.0)) if texs.get("e") else 0.0)
    if "coat" in slot:
        MEL.set_material_instance_scalar_parameter_value(mic, "CoatRoughness", float(slot["coat"]))
    EAL.save_loaded_asset(mic)
    return mic


# ─── Assignment ──────────────────────────────────────────────────────

def _assign(mesh, mics_by_slot, mic_list):
    if isinstance(mesh, unreal.StaticMesh):
        mats = list(mesh.static_materials)
        for i, sm in enumerate(mats):
            slot = str(sm.material_slot_name)
            mic = mics_by_slot.get(slot) or (mic_list[i] if i < len(mic_list) else mic_list[-1])
            sm.set_editor_property("material_interface", mic)   # keeps slot name, import name, UV data
            mats[i] = sm
        mesh.set_editor_property("static_materials", mats)
    elif isinstance(mesh, unreal.SkeletalMesh):
        mats = list(mesh.materials)
        for i, sm in enumerate(mats):
            slot = str(sm.material_slot_name)
            mic = mics_by_slot.get(slot) or (mic_list[i] if i < len(mic_list) else mic_list[-1])
            sm.set_editor_property("material_interface", mic)
            mats[i] = sm
        mesh.set_editor_property("materials", mats)
    EAL.save_loaded_asset(mesh)


def _enable_nanite(mesh):
    """Rocks, trunks and geometry-leaf plants (manifest "nanite": true)."""
    try:
        ns = mesh.get_editor_property("nanite_settings")
        if not ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", True)
            mesh.set_editor_property("nanite_settings", ns)
            EAL.save_loaded_asset(mesh)
    except Exception as e:      # older API: leave it for the user to tick
        unreal.log_warning("[qr-pbr] could not enable Nanite on {}: {}".format(mesh.get_name(), e))


def run(only=None, reimport=True):
    meshes = load_manifest()
    if not meshes:
        return
    content = _content_dir()
    fbx_opts = _fbx_options()
    masters = {}        # (coat, masked) -> master material
    imported_tex = {}   # shared texture sets (creature SK + SM) import once per run
    done, failed = 0, []
    for mesh_name, rec in sorted(meshes.items()):
        folder = rec["folder"]
        if only and folder != only and mesh_name != only:
            continue
        bucket = rec.get("bucket", folder)
        dest = "{}/{}".format(MESH_PKG_ROOT, bucket)
        skeletal = rec.get("skeletal", False)
        mesh_path = "{}/{}".format(dest, mesh_name)
        if skeletal:
            dest = rec.get("ue_path", "/Game/Meshes/WildlifeRigged")
            mesh_path = "{}/{}".format(dest, mesh_name)
            mesh = unreal.load_asset(mesh_path) if EAL.does_asset_exist(mesh_path) else None
        elif reimport or not EAL.does_asset_exist(mesh_path):
            fbx = os.path.join(content, "Meshes", folder, mesh_name + ".fbx")
            mesh = _import(fbx, dest, mesh_name, fbx_opts)
        else:
            mesh = unreal.load_asset(mesh_path)
        if not mesh:
            failed.append(mesh_name)
            unreal.log_warning("[qr-pbr] mesh missing: " + mesh_path)
            continue

        mics_by_slot, mic_list = {}, []
        for slot in rec["slots"]:
            texs = {}
            for key in ("bc", "n", "orm", "e"):
                rel = slot.get(key)
                if not rel:
                    continue
                png = os.path.join(content, "Meshes", rel.replace("/", os.sep))
                if not os.path.exists(png):
                    unreal.log_warning("[qr-pbr] {}: {} map missing on disk ({}) -- neutral used"
                                       .format(mesh_name, key, rel))
                    continue
                tex_pkg = _bucket_pkg(rel)
                tex_path = "{}/{}".format(tex_pkg, os.path.splitext(os.path.basename(png))[0])
                if tex_path in imported_tex:
                    texs[key] = imported_tex[tex_path]
                else:
                    texs[key] = imported_tex[tex_path] = _import_texture(png, tex_pkg, key)
            key = ("coat" in slot, bool(slot.get("alpha")))
            if key not in masters:
                masters[key] = _master({k: _neutral(k) for k in NEUTRAL}, coat=key[0], masked=key[1])
            mic = _mic(slot["slot"], masters[key], texs, slot)
            mics_by_slot[slot["slot"]] = mic
            mic_list.append(mic)
        if mic_list:
            _assign(mesh, mics_by_slot, mic_list)
        if rec.get("nanite") and isinstance(mesh, unreal.StaticMesh):
            _enable_nanite(mesh)
        done += 1
        unreal.log("[qr-pbr] {} -> {} slot(s)".format(mesh_name, len(mic_list)))
    unreal.log("[qr-pbr] done: {} mesh(es), {} missing {}".format(done, len(failed), failed[:10]))


if __name__ == "__main__":
    run()
