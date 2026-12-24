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
     Alpha-tested slots (manifest slot "alpha": true -- leaves, fronds,
     grass cards) use a third master, M_QR_PBR_Foliage: masked, two-
     sided, Two Sided Foliage shading (subsurface = base colour x
     SubsurfaceTint, so leaves glow when back-lit) and a gentle engine
     SimpleGrassWind sway weighted from the plant's base up. Each master
     carries its own graph version, so only a changed one rebuilds.
  4. Nature meshes (Flora / nature_rocks): manifest "nanite": true builds
     Nanite at import; the others get the Foliage / SmallProp / LargeProp
     LOD group. UCX collision always comes from the FBX.

Skeletal meshes listed in the manifest (creatures) are handled the same
way for steps 2-3 if their SkeletalMesh already exists (import those
with qr_import_wildlife_rigged.py first).

Run from the UE Python console AFTER pulling (and after qr_seed_items.py
if you re-seed items -- run this one LAST, it owns these meshes):
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_apply_pbr_manifest.py').read())
  run()                       # import / update everything in the manifest
  run(only='weapons_assets')  # one folder
  run(only=['Flora', 'nature_rocks'])   # the nature pass (plants, cover, rocks)
  run(reimport=False)         # textures + materials only, keep meshes

Idempotent. qr_build_qr_materials.py skips every mesh in the manifest
so it never paints flat colours over these materials.
"""

import json
import os
import re

import unreal

MASTER_DIR = "/Game/QuietRift/Materials/Masters"
MASTER_NAME = "M_QR_PBR"
MASTER_COAT_NAME = "M_QR_PBR_Coat"
# Alpha-tested foliage (slot "alpha": BC alpha = opacity mask): every
# alpha slot, coated or not, uses M_QR_PBR_Foliage built by
# _foliage_master() (Two Sided Foliage shading has no clear coat).
# _master(masked=True) and the FoliageCoat name are unused legacy.
MASTER_FOLIAGE_NAME = "M_QR_PBR_Foliage"
MASTER_FOLIAGE_COAT_NAME = "M_QR_PBR_FoliageCoat"
MASTER_VERSION = "3"        # bump when the master graph changes
MASTER_FOLIAGE_VERSION = "f2"   # M_QR_PBR_Foliage graph version (own counter)
# Engine wind function (same one qr_add_wind_sway.py uses).
GRASS_WIND_FN = ("/Engine/Functions/Engine_MaterialFunctions01/WorldPositionOffset/"
                 "SimpleGrassWind.SimpleGrassWind")
NATURE_FOLDERS = ("Flora", "nature_rocks")
MI_DIR = "/Game/QuietRift/Materials/PBR"
MESH_PKG_ROOT = "/Game/Meshes"

# The same nature meshes appear as individual actors, instanced cover and
# Nanite meshes. Usage belongs on the parent, not on each material instance.
SCENE_USAGE = ("used_with_instanced_static_meshes", "used_with_nanite")
ROCK_MASTER = "/Game/Rock_Collection_04/MasterMaterial/MM_Rocks"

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
    with open(p, "rb") as src:
        raw = src.read()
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

_fbx_cache = {}


def _ucx_count(fbx, mesh_name):
    """Collision hulls the FBX carries for this mesh (UCX_<Mesh>_NN nodes)."""
    try:
        with open(fbx, "rb") as f:
            data = f.read()
    except OSError:
        return 0
    pattern = b"UCX_" + re.escape(mesh_name.encode("utf-8")) + rb"_\d+"
    return len(set(re.findall(pattern, data)))


# Walk-in wrecks: Codex's hulls are coarse boxes, which seal doorways or
# leave gaps in torn panels. Their render triangles are the collision.
WALK_IN_MIN_CM = 500.0


def _is_walk_in(rec, ucx):
    size = [float(x) for x in (rec.get("size_cm") or [0])]
    return rec.get("folder") == "poi_props" and ucx > 0 and max(size) >= WALK_IN_MIN_CM


def _mesh_sub():
    try:
        return unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    except Exception:
        return None


def simple_collision_count(mesh):
    """Every collision shape a pawn can stop at, -1 when the editor can't say.
    get_simple_collision_count leaves convex hulls out (boxes, spheres and
    capsules only) and a UCX_ hull always imports as a convex one, so the two
    counts are added."""
    for owner in (_mesh_sub(), getattr(unreal, "EditorStaticMeshLibrary", None)):
        if owner is None:
            continue
        try:
            counts = [int(owner.get_simple_collision_count(mesh)),
                      int(owner.get_convex_collision_count(mesh))]
        except Exception:
            continue
        if max(counts) >= 0:
            return sum(max(c, 0) for c in counts)
    return -1


def collision_trace_flag(mesh):
    try:
        return mesh.get_editor_property("body_setup").get_editor_property("collision_trace_flag")
    except Exception:
        return None


def set_complex_as_simple(mesh):
    """Collision Complexity = Use Complex As Simple. Returns True when set."""
    try:
        body = mesh.get_editor_property("body_setup")
        want = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        if body.get_editor_property("collision_trace_flag") == want:
            return True
        mesh.modify()
        body.modify()
        body.set_editor_property("collision_trace_flag", want)
        EAL.save_loaded_asset(mesh, only_if_is_dirty=False)
        return body.get_editor_property("collision_trace_flag") == want
    except Exception as e:
        unreal.log_warning("[qr-pbr] {}: could not set Complex As Simple ({}). Set Collision Complexity "
                           "by hand in the Static Mesh editor.".format(mesh.get_name(), e))
        return False


def _verify_collision(mesh, mesh_name, rec, ucx):
    """After import: the hulls arrived as collision, not as visible geometry,
    and walk-in wrecks collide on their real surfaces."""
    if not isinstance(mesh, unreal.StaticMesh):
        return
    simple = simple_collision_count(mesh)
    slots = len(mesh.get_editor_property("static_materials"))
    want_slots = len(rec.get("slots") or [])
    if ucx and simple == 0:
        unreal.log_error("[qr-pbr] {}: the FBX has {} UCX hulls but the mesh has no simple collision "
                         "(pawns walk through it)".format(mesh_name, ucx))
    if want_slots and slots > want_slots:
        unreal.log_error("[qr-pbr] {}: {} material slots, manifest has {} -- extra geometry (UCX hulls "
                         "merged into the render mesh?) draws untextured/stretched".format(mesh_name, slots, want_slots))
    if _is_walk_in(rec, ucx) and set_complex_as_simple(mesh):
        unreal.log("[qr-pbr] {}: walk-in wreck, collision = render surfaces (Complex As Simple)".format(mesh_name))


def _fbx_options(rec=None, ucx=0):
    """Shared FBX options; nature meshes (Flora / nature_rocks) also get
    Nanite (manifest "nanite": true) or a sensible LOD group."""
    rec = rec or {}
    nanite = bool(rec.get("nanite"))
    lod_group = None
    if rec.get("folder") in NATURE_FOLDERS and not nanite:
        size = rec.get("size_cm") or [0, 0, 0]
        if any(sl.get("alpha") for sl in rec.get("slots", [])):
            lod_group = "Foliage"
        elif max([float(x) for x in size] or [0.0]) < 150.0:
            lod_group = "SmallProp"
        else:
            lod_group = "LargeProp"
    key = (nanite, lod_group, ucx > 0)
    if key in _fbx_cache:
        return _fbx_cache[key]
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
    # UE 5.5+ imports FBX through Interchange, which reads this flag as
    # "import collision" -- UCX hulls included. Off, every hull was dropped
    # (walk-through wrecks). On, a mesh with UCX hulls uses exactly those
    # (both importers); a mesh without any (plants) stays collision-free.
    sm.set_editor_property("auto_generate_collision", ucx > 0)
    try:
        sm.set_editor_property("one_convex_hull_per_ucx", True)
    except Exception:
        pass
    sm.set_editor_property("remove_degenerates", True)
    try:
        sm.set_editor_property("normal_import_method",
                               unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        sm.set_editor_property("normal_generation_method",
                               unreal.FBXNormalGenerationMethod.MIKK_T_SPACE)
    except Exception:
        pass
    if nanite:
        try:
            sm.set_editor_property("build_nanite", True)
        except Exception:
            pass            # _enable_nanite() after import covers it
    if lod_group:
        try:
            sm.set_editor_property("static_mesh_lod_group", lod_group)
        except Exception:
            pass
    _fbx_cache[key] = opts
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

def _texture_parameter(mat, name, sampler, texture, x, y):
    if not texture:
        raise RuntimeError("Missing PBR default texture for " + name)
    node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    node.set_editor_property("parameter_name", name)
    # Unreal validates the sampler against the currently assigned texture.
    node.set_editor_property("texture", texture)
    node.set_editor_property("sampler_type", sampler)
    return node


def _connect_coat(mat, outputs, amount, roughness):
    """UE 5.7 Python hides the custom-data properties on the material root.
    Use MakeMaterialAttributes and discover the actual editor pin names.
    Keep the conventional outputs available if a build lacks the coat pins.
    """
    if not hasattr(MEL, "get_material_expression_input_names"):
        return False
    attrs = MEL.create_material_expression(mat, unreal.MaterialExpressionMakeMaterialAttributes, 0, 0)
    if not attrs:
        return False

    def key(name):
        return "".join(c for c in str(name).lower() if c.isalnum())

    inputs = {key(pin): pin for pin in MEL.get_material_expression_input_names(attrs)}
    wires = [(expr, channel, (name,)) for name, expr, channel, _ in outputs]
    wires.extend([(amount, "", ("ClearCoat", "CustomData0")),
                  (roughness, "", ("ClearCoatRoughness", "CustomData1"))])
    for expr, channel, names in wires:
        pin = next((inputs[key(n)] for n in names if key(n) in inputs), None)
        if not pin or not MEL.connect_material_expressions(expr, channel, attrs, pin):
            break
    else:
        mat.set_editor_property("use_material_attributes", True)
        if MEL.connect_material_property(attrs, "", unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES):
            return True
        mat.set_editor_property("use_material_attributes", False)
    MEL.delete_material_expression(mat, attrs)
    return False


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

    def scalar(pname, value, x, y):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("default_value", value)
        return e

    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT if coat
                            else unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    outputs = []
    bc = _texture_parameter(mat, "BaseColorTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, defaults.get("bc"), -900, -300)
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
        outputs.append(("OpacityMask", bc, "A", unreal.MaterialProperty.MP_OPACITY_MASK))
    tint = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, -480)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, -360)
    MEL.connect_material_expressions(bc, "RGB", mul, "A")
    MEL.connect_material_expressions(tint, "", mul, "B")
    outputs.append(("BaseColor", mul, "", unreal.MaterialProperty.MP_BASE_COLOR))

    n = _texture_parameter(mat, "NormalTex", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, defaults.get("n"), -900, 0)
    outputs.append(("Normal", n, "", unreal.MaterialProperty.MP_NORMAL))

    orm = _texture_parameter(mat, "ORMTex", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, defaults.get("orm"), -900, 300)
    outputs.append(("AmbientOcclusion", orm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION))
    rs = scalar("RoughnessScale", 1.0, -900, 520)
    rmul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 380)
    MEL.connect_material_expressions(orm, "G", rmul, "A")
    MEL.connect_material_expressions(rs, "", rmul, "B")
    outputs.append(("Roughness", rmul, "", unreal.MaterialProperty.MP_ROUGHNESS))
    outputs.append(("Metallic", orm, "B", unreal.MaterialProperty.MP_METALLIC))

    # Emissive = EmissiveTex x EmissiveStrength (cd/m2 at full white) + Emissive
    et = _texture_parameter(mat, "EmissiveTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, defaults.get("e"), -900, 700)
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
    outputs.append(("EmissiveColor", eadd, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR))

    if coat:
        # ClearCoat = ORM alpha x CoatScale, ClearCoatRoughness = CoatRoughness
        cs = scalar("CoatScale", 1.0, -900, 1200)
        cmul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, 1150)
        MEL.connect_material_expressions(orm, "A", cmul, "A")
        MEL.connect_material_expressions(cs, "", cmul, "B")
        cr = scalar("CoatRoughness", 0.05, -900, 1350)
        coat = _connect_coat(mat, outputs, cmul, cr)
        if not coat:
            unreal.log_warning("[qr-pbr] Clear coat pins unavailable. Using Default Lit for " + path)
            mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    if not coat:
        mat.set_editor_property("use_material_attributes", False)
        for label, expr, channel, prop in outputs:
            if not MEL.connect_material_property(expr, channel, prop):
                raise RuntimeError("Could not connect {} on {}".format(label, path))

    MEL.recompile_material(mat)
    EAL.set_metadata_tag(mat, "qr_pbr_ver", MASTER_VERSION)
    if EAL.save_loaded_asset(mat) is False:
        raise RuntimeError("Could not save material " + path)
    unreal.log("[qr-pbr] master ready " + path)
    return mat


def _foliage_master(defaults):
    """M_QR_PBR_Foliage: alpha-tested leaves, fronds and grass cards.
    Masked (BaseColorTex alpha), two-sided, Two Sided Foliage shading
    with SubsurfaceColor = base colour x SubsurfaceTint, and the engine
    SimpleGrassWind on World Position Offset, weighted 0 at the plant's
    base (object origin) to 1 at WindHeightCm above it. Rebuilt in place
    only when MASTER_FOLIAGE_VERSION changes."""
    name = MASTER_FOLIAGE_NAME
    path = "{}/{}".format(MASTER_DIR, name)
    if EAL.does_asset_exist(path):
        mat = unreal.load_asset(path)
        if EAL.get_metadata_tag(mat, "qr_pbr_ver") == MASTER_FOLIAGE_VERSION:
            return mat
        MEL.delete_all_material_expressions(mat)
        unreal.log("[qr-pbr] rebuilding master " + path)
    else:
        _ensure_dir(MASTER_DIR)
        mat = _tools().create_asset(name, MASTER_DIR, unreal.Material,
                                    unreal.MaterialFactoryNew())

    def node(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def scalar(pname, value, x, y):
        e = node(unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("default_value", value)
        return e

    def vector(pname, rgb, x, y):
        e = node(unreal.MaterialExpressionVectorParameter, x, y)
        e.set_editor_property("parameter_name", pname)
        e.set_editor_property("default_value", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1))
        return e

    def binop(cls, a, a_out, b, b_out, x, y):
        e = node(cls, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b, b_out, e, "B")
        return e

    MP = unreal.MaterialProperty
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    for flag in SCENE_USAGE:
        mat.set_editor_property(flag, True)
    try:
        mat.set_editor_property("dithered_lod_transition", True)
    except Exception as exc:
        unreal.log_warning("[qr-pbr] Optional LOD transition unavailable: " + str(exc))

    bc = _texture_parameter(mat, "BaseColorTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                   defaults.get("bc"), -900, -300)
    MEL.connect_material_property(bc, "A", MP.MP_OPACITY_MASK)
    tint = vector("Tint", (1, 1, 1), -900, -480)
    col = binop(unreal.MaterialExpressionMultiply, bc, "RGB", tint, "", -500, -360)
    MEL.connect_material_property(col, "", MP.MP_BASE_COLOR)
    sss = vector("SubsurfaceTint", (0.75, 0.75, 0.75), -900, -600)
    scol = binop(unreal.MaterialExpressionMultiply, col, "", sss, "", -300, -520)
    MEL.connect_material_property(scol, "", MP.MP_SUBSURFACE_COLOR)

    n = _texture_parameter(mat, "NormalTex", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                  defaults.get("n"), -900, 0)
    MEL.connect_material_property(n, "", MP.MP_NORMAL)

    orm = _texture_parameter(mat, "ORMTex", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
                    defaults.get("orm"), -900, 300)
    MEL.connect_material_property(orm, "R", MP.MP_AMBIENT_OCCLUSION)
    rs = scalar("RoughnessScale", 1.0, -900, 520)
    rmul = binop(unreal.MaterialExpressionMultiply, orm, "G", rs, "", -500, 380)
    MEL.connect_material_property(rmul, "", MP.MP_ROUGHNESS)
    MEL.connect_material_property(orm, "B", MP.MP_METALLIC)

    # Emissive (glow organs), same parameters as M_QR_PBR.
    et = _texture_parameter(mat, "EmissiveTex", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                   defaults.get("e"), -900, 700)
    es = scalar("EmissiveStrength", 0.0, -900, 900)
    emul = binop(unreal.MaterialExpressionMultiply, et, "RGB", es, "", -500, 760)
    em = vector("Emissive", (0, 0, 0), -900, 1000)
    eadd = binop(unreal.MaterialExpressionAdd, emul, "", em, "", -300, 820)
    MEL.connect_material_property(eadd, "", MP.MP_EMISSIVE_COLOR)

    # Wind: SimpleGrassWind, weight ramps with height above the origin.
    fn = unreal.load_asset(GRASS_WIND_FN)
    if fn:
        call = node(unreal.MaterialExpressionMaterialFunctionCall, -300, 1300)
        call.set_editor_property("material_function", fn)
        wi = scalar("WindIntensity", 5.0, -900, 1200)
        ww = scalar("WindWeight", 0.85, -900, 1300)
        wsp = scalar("WindSpeed", 1.2, -900, 1400)
        wh = scalar("WindHeightCm", 100.0, -900, 1500)
        wp = node(unreal.MaterialExpressionWorldPosition, -1300, 1550)
        op = node(unreal.MaterialExpressionObjectPositionWS, -1300, 1650)
        wpz = node(unreal.MaterialExpressionComponentMask, -1100, 1550)
        opz = node(unreal.MaterialExpressionComponentMask, -1100, 1650)
        for m in (wpz, opz):
            m.set_editor_property("r", False)
            m.set_editor_property("g", False)
            m.set_editor_property("b", True)
            m.set_editor_property("a", False)
        MEL.connect_material_expressions(wp, "", wpz, "")
        MEL.connect_material_expressions(op, "", opz, "")
        dz = binop(unreal.MaterialExpressionSubtract, wpz, "", opz, "", -900, 1600)
        one = node(unreal.MaterialExpressionConstant, -900, 1700)
        one.set_editor_property("r", 1.0)
        hmax = binop(unreal.MaterialExpressionMax, wh, "", one, "", -700, 1650)
        frac = binop(unreal.MaterialExpressionDivide, dz, "", hmax, "", -700, 1550)
        sat = node(unreal.MaterialExpressionSaturate, -550, 1550)
        MEL.connect_material_expressions(frac, "", sat, "")
        wgt = binop(unreal.MaterialExpressionMultiply, sat, "", ww, "", -450, 1400)
        # Some engine versions require an explicit offset on the fourth input.
        zero = node(unreal.MaterialExpressionConstant3Vector, -900, 1750)
        wind_ok = all(MEL.connect_material_expressions(expr, "", call, pin)
                      for expr, pin in ((wi, "WindIntensity"), (wgt, "WindWeight"),
                                        (wsp, "WindSpeed"), (zero, "AdditionalWPO")))
        if not wind_ok or not MEL.connect_material_property(call, "", MP.MP_WORLD_POSITION_OFFSET):
            unreal.log_warning("[qr-pbr] wind inputs unavailable, using static foliage")
    else:
        unreal.log_warning("[qr-pbr] SimpleGrassWind missing -- foliage master without wind")

    MEL.recompile_material(mat)
    EAL.set_metadata_tag(mat, "qr_pbr_ver", MASTER_FOLIAGE_VERSION)
    if EAL.save_loaded_asset(mat) is False:
        raise RuntimeError("Could not save material " + path)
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
    if EAL.save_loaded_asset(mic) is False:
        raise RuntimeError("Could not save material instance " + path)
    return mic


def _foliage_params(mic, rec, slot):
    """Per-plant wind / subsurface on an M_QR_PBR_Foliage instance.
    Wind by plant height (trees sway slowly, grass quickly); a slot or
    mesh record may override with "wind": [intensity, weight, speed]
    or "wind": false, and "sss_tint": [r, g, b]."""
    size = rec.get("size_cm") or [100.0, 100.0, 100.0]
    h = max(float(rec.get("height_cm") or size[2]), 10.0)
    if h > 300.0:
        wind = (1.6, 0.35, 0.7)          # trees (qr_add_wind_sway's tree tuning)
    elif h < 60.0:
        wind = (8.0, 1.0, 1.6)           # grass / low cover
    else:
        wind = (5.0, 0.85, 1.2)          # plants and shrubs
    w = slot.get("wind", rec.get("wind"))
    if w is False or w == 0:
        wind = (0.0, 0.0, 1.0)
    elif isinstance(w, (list, tuple)) and len(w) == 3:
        wind = tuple(float(x) for x in w)
    for pname, v in (("WindIntensity", wind[0]), ("WindWeight", wind[1]),
                     ("WindSpeed", wind[2]), ("WindHeightCm", h)):
        MEL.set_material_instance_scalar_parameter_value(mic, pname, float(v))
    sss = slot.get("sss_tint", rec.get("sss_tint")) or (0.75, 0.75, 0.75)
    MEL.set_material_instance_vector_parameter_value(
        mic, "SubsurfaceTint", unreal.LinearColor(float(sss[0]), float(sss[1]), float(sss[2]), 1))
    # Foliage shading has no clear coat: a coated (silica cuticle) leaf
    # reads glossier instead.
    MEL.set_material_instance_scalar_parameter_value(
        mic, "RoughnessScale", 0.8 if "coat" in slot else 1.0)
    if EAL.save_loaded_asset(mic) is False:
        raise RuntimeError("Could not save foliage settings for " + mic.get_name())


# ─── Assignment ──────────────────────────────────────────────────────

def _assign(mesh, mics_by_slot, mic_list):
    if isinstance(mesh, unreal.StaticMesh):
        mats = list(mesh.get_editor_property("static_materials"))
        for i, sm in enumerate(mats):
            slot = str(sm.get_editor_property("material_slot_name"))
            mic = mics_by_slot.get(slot) or (mic_list[i] if i < len(mic_list) else mic_list[-1])
            sm.set_editor_property("material_interface", mic)   # keeps slot name, import name, UV data
            mats[i] = sm
        mesh.set_editor_property("static_materials", mats)
    elif isinstance(mesh, unreal.SkeletalMesh):
        mats = list(mesh.get_editor_property("materials"))
        for i, sm in enumerate(mats):
            slot = str(sm.get_editor_property("material_slot_name"))
            mic = mics_by_slot.get(slot) or (mic_list[i] if i < len(mic_list) else mic_list[-1])
            sm.set_editor_property("material_interface", mic)
            mats[i] = sm
        mesh.set_editor_property("materials", mats)
    if EAL.save_loaded_asset(mesh) is False:
        raise RuntimeError("Could not save mesh " + mesh.get_name())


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


def _ensure_scene_usage(mat):
    missing = [flag for flag in SCENE_USAGE if not mat.get_editor_property(flag)]
    if not missing:
        return False
    path = mat.get_path_name()
    mat.modify()
    for flag in missing:
        mat.set_editor_property(flag, True)
    _verify_scene_usage(mat)
    MEL.recompile_material(mat)
    if not EAL.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError("Could not save " + path)
    _verify_scene_usage(mat)
    unreal.log("[QRScene] Saved {} ({})".format(path, ", ".join(missing)))
    return True


def _verify_scene_usage(mat):
    for flag in SCENE_USAGE:
        if not mat.get_editor_property(flag):
            raise RuntimeError("{} rejected {}".format(mat.get_path_name(), flag))


def _inspect_scene_slots():
    """Read only. White bark is intentional. Report missing assignments separately."""
    paths = [
        "/Game/Meshes/Flora/SM_FLR_GLASSBARK",
        "/Game/Meshes/Flora/SM_FLR_GLASSBARK_SAPLING",
        "/Game/Meshes/Flora/SM_FLR_FERRIC_BLOOM",
        "/Game/Meshes/Rocks/SM_NAT_BOULDER_BASALT",
        "/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine1",
        "/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine2",
    ]
    paths.extend("/Game/Meshes/POIProps/SM_POI_" + name for name in
                 ("CryoPodCluster", "AvionicsWreck", "CommsRelayDebris", "LuggageWreck"))
    issues = 0
    for path in paths:
        mesh = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
        slots = mesh.get_editor_property("static_materials") if mesh else []
        if not slots:
            unreal.log_warning("[QRScene] Missing mesh or no slots " + path)
            issues += 1
            continue
        for i, slot in enumerate(slots):
            mat = slot.get_editor_property("material_interface")
            name = mat.get_path_name() if mat else "<empty>"
            label = "[QRScene] {} [{}] {}".format(mesh.get_name(), i, name)
            if not mat or name.startswith("/Engine/EngineMaterials/WorldGridMaterial"):
                unreal.log_warning(label)
                issues += 1
                continue
            if name.startswith(MI_DIR + "/MI_PBR_"):
                tex = MEL.get_material_instance_texture_parameter_value(mat, "BaseColorTex")
                label += "    albedo " + (tex.get_name() if tex else "<empty>")
                if not tex or tex.get_name() == NEUTRAL["bc"][0]:
                    unreal.log_warning(label)
                    issues += 1
                    continue
            unreal.log(label)
    return issues


def repair_scene():
    """Run from runpy with PIE stopped. No level edits, import or graph rebuild."""
    if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
        raise RuntimeError("[QRScene] Stop Play In Editor before repairing materials.")
    paths = [MASTER_DIR + "/" + n for n in
             (MASTER_NAME, MASTER_COAT_NAME, MASTER_FOLIAGE_NAME)] + [ROCK_MASTER]
    dirty = {p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()}
    targets = []
    for path in paths:
        if path in dirty:
            raise RuntimeError("[QRScene] Unsaved changes in {}. Review them before retrying.".format(path))
        if not EAL.does_asset_exist(path):
            unreal.log_warning("[QRScene] Not installed, skipping " + path)
            continue
        mat = unreal.load_asset(path)
        if not isinstance(mat, unreal.Material) or mat.get_path_name().split(".")[0] != path:
            raise RuntimeError("[QRScene] Expected a material at " + path)
        targets.append(mat)
    if not targets:
        raise RuntimeError("[QRScene] No scene masters found.")
    saved = sum(_ensure_scene_usage(mat) for mat in targets)
    issues = _inspect_scene_slots()
    unreal.log("[QRScene] Checked {} masters, saved {}, slot warnings {}. Level unchanged."
               .format(len(targets), saved, issues))
    return saved, issues


def run(only=None, reimport=True):
    meshes = load_manifest()
    if not meshes:
        return 0
    content = _content_dir()
    if isinstance(only, str):
        only = (only,)
    only = set(only or ())    # folders, buckets or mesh names
    masters = {}        # (coat, masked) -> master material
    checked_nature = set()
    imported_tex = {}   # shared texture sets (creature SK + SM) import once per run
    done, failed = 0, []
    for mesh_name, rec in sorted(meshes.items()):
        folder = rec["folder"]
        bucket = rec.get("bucket", FOLDER_TO_BUCKET.get(folder, folder))
        if only and not ({folder, bucket, mesh_name} & only):
            continue
        dest = "{}/{}".format(MESH_PKG_ROOT, bucket)
        skeletal = rec.get("skeletal", False)
        mesh_path = "{}/{}".format(dest, mesh_name)
        if skeletal:
            dest = rec.get("ue_path", "/Game/Meshes/WildlifeRigged")
            mesh_path = "{}/{}".format(dest, mesh_name)
            mesh = unreal.load_asset(mesh_path) if EAL.does_asset_exist(mesh_path) else None
        elif reimport or not EAL.does_asset_exist(mesh_path):
            fbx = os.path.join(content, "Meshes", folder, mesh_name + ".fbx")
            ucx = _ucx_count(fbx, mesh_name)
            mesh = _import(fbx, dest, mesh_name, _fbx_options(rec, ucx))
            if mesh:
                _verify_collision(mesh, mesh_name, rec, ucx)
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
            alpha = bool(slot.get("alpha"))
            # alpha-tested slots: the foliage master (coat or not)
            key = (False, True) if alpha else ("coat" in slot, False)
            if key not in masters:
                defaults = {k: _neutral(k) for k in NEUTRAL}
                if not all(defaults.values()):
                    raise RuntimeError("Could not load neutral PBR textures. Existing masters left intact.")
                masters[key] = (_foliage_master(defaults) if alpha
                                else _master(defaults, coat=key[0], masked=key[1]))
            if folder in NATURE_FOLDERS and key not in checked_nature:
                # Also repair a cached master that passed the graph version check.
                _ensure_scene_usage(masters[key])
                checked_nature.add(key)
            # A sapling and its mature tree can have identically named
            # slots but different atlases. Keep their instance assets distinct.
            instance_key = slot["slot"]
            if folder in NATURE_FOLDERS:
                instance_key = mesh_name + "_" + instance_key
                if any(slot.get(k) and not texs.get(k) for k in ("bc", "n", "orm", "e")):
                    raise RuntimeError("Incomplete texture import for " + mesh_name)
            mic = _mic(instance_key, masters[key], texs, slot)
            if alpha:
                _foliage_params(mic, rec, slot)
            mics_by_slot[slot["slot"]] = mic
            mic_list.append(mic)
        if mic_list:
            _assign(mesh, mics_by_slot, mic_list)
        if rec.get("nanite") and isinstance(mesh, unreal.StaticMesh):
            _enable_nanite(mesh)
        done += 1
        unreal.log("[qr-pbr] {} -> {} slot(s)".format(mesh_name, len(mic_list)))
    unreal.log("[qr-pbr] done: {} mesh(es), {} missing {}".format(done, len(failed), failed[:10]))
    return done


if __name__ == "__main__":
    run()
