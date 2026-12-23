"""
Quiet Rift: Enigma — bulk import FBX meshes + create UQRItemDefinition assets.

Walks every SM_*.fbx under <Project>/Content/Meshes/, auto-imports the
ones that aren't already imported, then creates a UQRItemDefinition for
each mesh under /Game/QuietRift/Data/Items/<Category>/<ItemId> with
WorldMesh already wired up. Item category, default mass, volume, stack
size, footprint, container properties, etc. are inferred from the mesh
name prefix (SM_WPN_*, SM_FOD_*, SM_RIG_*, …).

Result: the creative-mode browser in PIE lists every authored mesh as a
draggable item; dropping or holding one shows the actual 3D model.

Requirements:
  - Editor → Plugins → enable "Python Editor Script Plugin" + restart.

Run from the UE Python console:
  exec(open(r'<Project>/Tools/EditorScripts/qr_seed_items.py').read())

Or copy the file to <Project>/Content/Python/ and:
  import qr_seed_items
  qr_seed_items.run()

Idempotent — re-running skips meshes and item defs that already exist.
Pass run(overwrite=True) to recreate item defs (meshes are preserved).
Pass run(rebuild_meshes=True) to delete + re-import every static mesh.
Pass run(with_icons=False) to skip the SceneCapture2D icon pass.

The exec entry point also renders a 256×256 Texture2D icon per item
by capturing the WorldMesh with a temporary SceneCapture2D rig
(StaticMeshActor + DirectionalLight + SkyLight) at a far-origin world
position. The temp actors are destroyed after the run; you may get a
"save level?" prompt on editor exit which is safe to discard.
"""

import os
import re
import unreal


# ── Filesystem layout ──────────────────────────────────────────
# The script discovers the project root by walking up from its own
# location until it finds a folder containing both Content/ and Config/.

def _project_root():
    here = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() \
           else unreal.Paths.project_dir()
    walker = here
    for _ in range(6):
        if os.path.isdir(os.path.join(walker, 'Content')) and \
           os.path.isdir(os.path.join(walker, 'Config')):
            return walker
        walker = os.path.dirname(walker)
    return unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())


PROJECT_ROOT     = _project_root()
FBX_DISK_ROOT    = os.path.join(PROJECT_ROOT, 'Content', 'Meshes')
MESH_PKG_ROOT    = '/Game/Meshes'           # where imported StaticMesh assets live
ITEMS_PKG_ROOT   = '/Game/QuietRift/Data/Items'  # where UQRItemDefinition assets live
ICONS_PKG_ROOT   = '/Game/QuietRift/Data/Items/Icons'  # rendered Texture2D icons


# ── Naming / categorization rules ──────────────────────────────
# Map the SM_XXX_ prefix to (item category, default property dict).
# Defaults can be overridden per-item later in the editor.

_CATEGORY_INTS = {
    'None': 0, 'Food': 1, 'Tool': 2, 'Weapon': 3, 'Ammo': 4, 'Attachment': 5,
    'Component': 6, 'ReferenceComp': 7, 'Resource': 8, 'Fuel': 9, 'Medicine': 10,
    'Clothing': 11, 'Blueprint_Item': 12, 'Seed': 13, 'Flora': 14, 'Wildlife': 15,
    'ChestRig': 16, 'Backpack': 17, 'Cosmetic': 18,
}
_CONTAINER_SLOT_INTS = {'None': 0, 'ChestRig': 1, 'Backpack': 2}


# prefix → (display category, fallback defaults)
PREFIX_RULES = {
    'WPN':  ('Weapon',     {'mass': 2.5,  'vol': 1.5,  'stack': 1,  'durability': 350.0, 'footprint': (4, 1)}),
    'FOD':  ('Food',       {'mass': 0.3,  'vol': 0.3,  'stack': 30}),
    'AMO':  ('Ammo',       {'mass': 0.02, 'vol': 0.01, 'stack': 200}),
    'ATT':  ('Attachment', {'mass': 0.3,  'vol': 0.2,  'stack': 5,  'durability': 100.0}),
    'RIG':  ('ChestRig',   {'mass': 1.4,  'vol': 0.6,  'stack': 1,  'footprint': (3, 3),
                            'container_slot': 'ChestRig', 'container_grid': (4, 3),
                            'container_carry_kg': 6.0, 'container_volume_l': 12.0}),
    'PACK': ('Backpack',   {'mass': 2.2,  'vol': 1.0,  'stack': 1,  'footprint': (4, 4),
                            'container_slot': 'Backpack', 'container_grid': (5, 4),
                            'container_carry_kg': 12.0, 'container_volume_l': 25.0}),
    'COS':  ('Clothing',   {'mass': 0.5,  'vol': 0.5,  'stack': 1}),
    'ANM':  ('Wildlife',   {'mass': 50.0, 'vol': 30.0, 'stack': 1}),
    # v15 canonical species prefixes -- ANI_* prey / herbivores / mounts,
    # PRD_* predators. Both file under Wildlife; predators get a higher
    # default mass to reflect their larger / armored frames.
    'ANI':  ('Wildlife',   {'mass': 50.0, 'vol': 30.0, 'stack': 1}),
    'PRD':  ('Wildlife',   {'mass': 80.0, 'vol': 40.0, 'stack': 1}),
    'TRE':  ('Flora',      {'mass': 100.0,'vol': 60.0, 'stack': 1}),
    'PLT':  ('Flora',      {'mass': 0.5,  'vol': 0.5,  'stack': 10}),
    'REM':  ('Component',  {'mass': 1.0,  'vol': 0.5,  'stack': 5}),
    'POI':  ('Resource',   {'mass': 5.0,  'vol': 3.0,  'stack': 1}),
    'ST':   ('Component',  {'mass': 8.0,  'vol': 5.0,  'stack': 1}),
    'VAN':  ('Component',  {'mass': 3.0,  'vol': 2.0,  'stack': 1}),
    'BLD':  ('Resource',   {'mass': 2.0,  'vol': 1.0,  'stack': 50}),
    'CMP':  ('Component',  {'mass': 0.2,  'vol': 0.1,  'stack': 50}),
    'TEC':  ('Component',  {'mass': 0.3,  'vol': 0.2,  'stack': 20}),
    'CON':  ('Resource',   {'mass': 0.4,  'vol': 0.3,  'stack': 50}),
    'MAT':  ('Resource',   {'mass': 0.2,  'vol': 0.1,  'stack': 100}),
    # Equipment / kits / leadership tokens. EQP_ spans hand tools AND
    # worn armor — _resolve_rule() refines worn items to Clothing by
    # keyword. KIT_ and LDR_ categories are best-guess (a supply bundle
    # and a leadership token) — adjust here if the design intends otherwise.
    'EQP':  ('Tool',       {'mass': 1.5,  'vol': 1.0,  'stack': 1,  'durability': 250.0, 'footprint': (3, 1)}),
    'KIT':  ('Resource',   {'mass': 3.0,  'vol': 2.5,  'stack': 1,  'footprint': (3, 2)}),
    'LDR':  ('Component',  {'mass': 0.1,  'vol': 0.1,  'stack': 1}),
}

# EQP_ items that are worn armor rather than hand tools — routed to the
# Clothing category by _resolve_rule(), since the bare EQP_ prefix can't
# tell a hatchet from a vest.
_EQP_WORN_KEYWORDS = ('VEST', 'JACKET', 'BARDING', 'ARMOR', 'UNDERLAYER')
_EQP_WORN_RULE = ('Clothing', {'mass': 2.0, 'vol': 1.2, 'stack': 1,
                               'durability': 150.0, 'footprint': (3, 2)})

# Source folder → bucket name we use under /Game/Meshes and /Game/.../Items.
FOLDER_TO_BUCKET = {
    'weapons_assets':   'Weapons',
    'food_assets':      'Food',
    'attachments_ammo': 'AmmoAttachments',
    'rigs_packs':       'RigsPacks',
    'cosmetic_clothing':'Clothing',
    'wildlife':         'Wildlife',
    'Flora':            'Flora',
    'remnant_assets':   'Remnant',
    'poi_props':        'POIProps',
    'stations':         'Stations',
    'vanguard_assets':  'Vanguard',
    'walls_structures': 'Building',
    'items_handheld':   'Handheld',
    'Characters':       None,  # skip
}


# Items with no FBX of their own: they borrow another item's mesh.
# (item_id, source folder, bucket, borrowed mesh asset, overrides)
# Created after the FBX pass, so the borrowed mesh is imported by then.
BORROWED_MESH_ITEMS = [
    # W2 (2026-12-10): canteen. Tool category (the EQP_ rule), one per
    # slot, no wear. 1 L of water; LiquidML / bLiquidSafe live on the
    # instance. Recipe + research: qr_append_water_recipes.py.
    ('EQP_CANTEEN', 'items_handheld', 'Handheld',
     '/Game/Meshes/Handheld/SM_CON_SOLVENT_BOTTLE',
     ('Tool', {'mass': 0.4, 'vol': 1.2, 'stack': 1, 'durability': 0.0,
               'footprint': (1, 2), 'liquid_capacity_ml': 1000,
               'display': 'Canteen',
               'desc': 'Holds 1 L of water. F at a pool fills it; use it to '
                       'drink. Pool water is unsafe unless filtered or boiled.'})),
]


# ── Helpers ────────────────────────────────────────────────────

def _category(name):
    enum = getattr(unreal, 'QRItemCategory', None)
    if enum is not None:
        attr = getattr(enum, name.upper(), None)
        if attr is not None: return attr
    return _CATEGORY_INTS[name]


def _container_slot(name):
    enum = getattr(unreal, 'QRContainerSlotType', None)
    if enum is not None:
        attr = getattr(enum, name.upper(), None)
        if attr is not None: return attr
    return _CONTAINER_SLOT_INTS[name]


def _humanize(item_id):
    """WPN_SERVICE_PISTOL → 'Service Pistol' (drop the category prefix)."""
    parts = item_id.split('_')
    if len(parts) > 1:
        parts = parts[1:]
    return ' '.join(p.capitalize() for p in parts)


def _set(obj, prop_name, value):
    try:
        obj.set_editor_property(prop_name, value)
    except Exception as e:
        unreal.log_warning(f"  could not set {prop_name}: {e}")


def _prefix_of(item_id):
    m = re.match(r'^([A-Z]+)_', item_id)
    return m.group(1) if m else ''


def _resolve_rule(item_id):
    """Return (category, defaults) for an item id.

    Handles the EQP_ prefix specially: equipment is a mixed bag — a
    hatchet is a Tool, a leather vest is Clothing — and the bare prefix
    can't tell them apart, so worn-armor keywords route to Clothing."""
    prefix = _prefix_of(item_id)
    rule = PREFIX_RULES.get(prefix)
    if rule is None:
        unreal.log_warning(
            f"  no prefix rule for {item_id} — defaulting to Resource")
        return ('Resource', {'mass': 0.5, 'vol': 0.3, 'stack': 10})
    if prefix == 'EQP' and any(k in item_id for k in _EQP_WORN_KEYWORDS):
        return _EQP_WORN_RULE
    return rule


# ── FBX import ─────────────────────────────────────────────────

def _build_fbx_options():
    opts = unreal.FbxImportUI()
    opts.set_editor_property('import_mesh',          True)
    opts.set_editor_property('import_as_skeletal',   False)
    # The photoreal overhaul bakes PBR maps and EMBEDS them in each FBX
    # -- importing materials+textures lets UE rebuild the textured
    # material automatically (was False in the flat-color era).
    opts.set_editor_property('import_materials',     True)
    opts.set_editor_property('import_textures',      True)
    opts.set_editor_property('import_animations',    False)
    opts.set_editor_property('create_physics_asset', False)
    opts.set_editor_property('mesh_type_to_import',  unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm_opts = opts.static_mesh_import_data
    sm_opts.set_editor_property('combine_meshes',                  True)
    sm_opts.set_editor_property('generate_lightmap_u_vs',          True)
    sm_opts.set_editor_property('auto_generate_collision',         True)
    sm_opts.set_editor_property('remove_degenerates',              True)
    # Recompute normals + tangents from scratch on import so the procedural
    # meshes never trip 'nearly zero tangents / bi-normals' warnings caused
    # by thin primitives in the source FBX.
    try:
        sm_opts.set_editor_property('normal_import_method',
                                    unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS)
        sm_opts.set_editor_property('normal_generation_method',
                                    unreal.FBXNormalGenerationMethod.MIKK_T_SPACE)
    except Exception:
        # Older UE Python builds may not expose these enums; the importer
        # will fall back to its defaults, which still produce usable meshes.
        pass
    return opts


def _import_fbx(fbx_path, dest_pkg, mesh_name, fbx_opts):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename',         fbx_path)
    task.set_editor_property('destination_path', dest_pkg)
    task.set_editor_property('destination_name', mesh_name)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save',             True)
    task.set_editor_property('automated',        True)
    task.set_editor_property('options',          fbx_opts)
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset_tools.import_asset_tasks([task])
    asset_path = f'{dest_pkg}/{mesh_name}'
    return asset_path if unreal.EditorAssetLibrary.does_asset_exist(asset_path) else None


# ── Item definition creation ────────────────────────────────────

def _find_def_class():
    cls = getattr(unreal, 'QRItemDefinition', None)
    if cls is None:
        raise RuntimeError("unreal.QRItemDefinition not found. Rebuild the QRItems module then reopen the editor.")
    return cls


def _create_item_def(item_id, mesh_asset_path, prefix_rule, bucket, def_class, overwrite):
    cat_name, defaults = prefix_rule
    dest_dir = f'{ITEMS_PKG_ROOT}/{bucket}'
    asset_path = f'{dest_dir}/{item_id}'

    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        if not overwrite:
            return False
        unreal.EditorAssetLibrary.delete_asset(asset_path)

    if not unreal.EditorAssetLibrary.does_directory_exist(dest_dir):
        unreal.EditorAssetLibrary.make_directory(dest_dir)

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', def_class)
    asset = asset_tools.create_asset(item_id, dest_dir, def_class, factory)
    if not asset:
        unreal.log_error(f"  failed to create asset {asset_path}")
        return False

    mass    = defaults.get('mass',    0.1)
    vol     = defaults.get('vol',     0.1)
    stack   = defaults.get('stack',   50)
    fp_w, fp_h = defaults.get('footprint', (1, 1))
    durab   = defaults.get('durability', 0.0)

    _set(asset, 'item_id',          unreal.Name(item_id))
    _set(asset, 'display_name',     unreal.Text(_humanize(item_id)))
    _set(asset, 'description',      unreal.Text(f"{_humanize(item_id)} (auto-seeded)"))
    _set(asset, 'category',         _category(cat_name))
    _set(asset, 'mass_kg',          float(mass))
    _set(asset, 'volume_liters',    float(vol))
    _set(asset, 'max_stack_size',   int(stack))
    _set(asset, 'grid_footprint_w', int(fp_w))
    _set(asset, 'grid_footprint_h', int(fp_h))
    _set(asset, 'max_durability',   float(durab))

    # Borrowed-mesh items carry their own name, text and liquid capacity.
    if defaults.get('display'):
        _set(asset, 'display_name', unreal.Text(defaults['display']))
    if defaults.get('desc'):
        _set(asset, 'description', unreal.Text(defaults['desc']))
    if defaults.get('liquid_capacity_ml'):
        _set(asset, 'liquid_capacity_ml', int(defaults['liquid_capacity_ml']))

    # Wire the static mesh. Loading the asset and assigning lets UE
    # coerce to the TSoftObjectPtr<UStaticMesh> field.
    mesh = unreal.EditorAssetLibrary.load_asset(mesh_asset_path)
    if mesh:
        _set(asset, 'world_mesh', mesh)

    if 'container_slot' in defaults:
        cg_w, cg_h = defaults.get('container_grid', (4, 3))
        _set(asset, 'container_slot',               _container_slot(defaults['container_slot']))
        _set(asset, 'container_grid_w',             int(cg_w))
        _set(asset, 'container_grid_h',             int(cg_h))
        _set(asset, 'container_carry_bonus_kg',     float(defaults.get('container_carry_kg', 5.0)))
        _set(asset, 'container_volume_bonus_liters',float(defaults.get('container_volume_l', 10.0)))

    unreal.EditorAssetLibrary.save_asset(asset_path)
    return True


# ── Icon rendering (SceneCapture2D → Texture2D) ────────────────
# Spawns a temporary capture rig far from the editor's used space,
# swaps the target StaticMesh per item, captures, then converts the
# render target into a saved Texture2D asset under ICONS_PKG_ROOT.
# Temp actors are destroyed at the end of the run; the editor world is
# left in its original state (you may still get a "save level?" prompt
# on exit since spawning actors flagged the world dirty briefly — it's
# safe to discard, our changes are already saved as separate assets).

_ICON_FAR_ORIGIN = unreal.Vector(100000.0, 100000.0, 100000.0)


def _spawn_icon_rig():
    """Spawn temp mesh actor + scene capture + lighting at a far origin."""
    far = _ICON_FAR_ORIGIN
    rig = {}

    mesh_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, far, unreal.Rotator(0, 0, 0))
    if mesh_actor:
        mesh_actor.set_actor_label('QRIcon_TempMesh')
    rig['mesh'] = mesh_actor

    cap_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SceneCapture2D, far + unreal.Vector(150, -150, 100),
        unreal.Rotator(0, 0, 0))
    if cap_actor:
        cap_actor.set_actor_label('QRIcon_TempCap')
    rig['cap'] = cap_actor

    light_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.DirectionalLight, far + unreal.Vector(0, 0, 400),
        unreal.Rotator(pitch=-50.0, yaw=-35.0, roll=0.0))
    if light_actor:
        light_actor.set_actor_label('QRIcon_TempLight')
        try:
            light_actor.directional_light_component.set_intensity(5.0)
        except Exception:
            pass
    rig['light'] = light_actor

    sky_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.SkyLight, far + unreal.Vector(0, 0, 400), unreal.Rotator(0, 0, 0))
    if sky_actor:
        sky_actor.set_actor_label('QRIcon_TempSky')
        try:
            sky_actor.light_component.set_intensity(1.5)
        except Exception:
            pass
    rig['sky'] = sky_actor

    return rig


def _destroy_icon_rig(rig):
    for actor in rig.values():
        if actor:
            try:
                unreal.EditorLevelLibrary.destroy_actor(actor)
            except Exception:
                pass


def _make_icon_render_target(size):
    """Create a transparent render target. UE 5.x Python's snake_case
    generator collapses 'Target2D' to 'target2d' (no underscore before
    '2d'), so the method is unreal.RenderingLibrary.create_render_target2d
    -- not the 'create_render_target_2d' my prior fix tried. The
    KismetRenderingLibrary fallback handles UE installs where the
    method moved.
    """
    world = unreal.EditorLevelLibrary.get_editor_world()
    method_names = ('create_render_target2d', 'create_render_target_2d')
    class_names = ('RenderingLibrary', 'KismetRenderingLibrary')
    for cls_name in class_names:
        cls = getattr(unreal, cls_name, None)
        if cls is None:
            continue
        for m_name in method_names:
            fn = getattr(cls, m_name, None)
            if fn is None:
                continue
            try:
                return fn(
                    world, size, size,
                    unreal.TextureRenderTargetFormat.RTF_RGBA8,
                    unreal.LinearColor(0.0, 0.0, 0.0, 0.0),
                    False  # auto_generate_mip_maps
                )
            except Exception:
                continue
    return None


def _capture_mesh_to_rt(mesh, rig, rt):
    mesh_actor = rig['mesh']
    cap_actor  = rig['cap']
    if not mesh_actor or not cap_actor:
        return False

    sm_comp = mesh_actor.static_mesh_component
    sm_comp.set_static_mesh(mesh)

    # Compute bounds for camera framing. Use the actor's component bounds
    # (post-mesh-assignment) so transformed origins are accounted for.
    try:
        bounds = sm_comp.bounds  # FBoxSphereBounds in world space
        radius = float(bounds.sphere_radius)
        center = bounds.origin
    except Exception:
        radius = 50.0
        center = mesh_actor.get_actor_location()
    if radius < 1.0:
        radius = 50.0

    # 3/4-product-shot camera: forward+right+up offset from the mesh center.
    cam_offset = unreal.Vector(radius * 2.2, -radius * 2.2, radius * 1.6)
    cam_loc    = unreal.Vector(center.x + cam_offset.x,
                                center.y + cam_offset.y,
                                center.z + cam_offset.z)
    cam_rot    = unreal.MathLibrary.find_look_at_rotation(cam_loc, center)

    cap_actor.set_actor_location_and_rotation(cam_loc, cam_rot, False, False)

    # UE 5.7 renamed the accessor: ASceneCapture2D exposes
    # 'capture_component2d' (the old 'scene_capture_component2d' spelling
    # raises AttributeError and killed every icon render).
    cap_comp = None
    for prop in ("capture_component2d", "scene_capture_component2d"):
        try:
            cap_comp = cap_actor.get_editor_property(prop)
            break
        except Exception:
            cap_comp = getattr(cap_actor, prop, None)
            if cap_comp is not None:
                break
    if cap_comp is None:
        return False
    cap_comp.texture_target  = rt
    try:
        cap_comp.capture_source = unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR
    except Exception:
        pass
    cap_comp.fov_angle = 35.0
    try:
        cap_comp.set_editor_property("primitive_render_mode",
                                     unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        cap_comp.set_editor_property("show_only_actors", [mesh_actor])
    except Exception as exc:
        unreal.log_warning(f"Cannot isolate the icon mesh. Keeping the existing icon. {exc}")
        return False
    cap_comp.capture_scene()
    return True


def _render_target_to_texture(rt, full_asset_path):
    # Never delete a referenced texture before a replacement has rendered.
    # The caller picks a fresh path for an explicit force refresh.
    if unreal.EditorAssetLibrary.does_asset_exist(full_asset_path):
        return None
    # Same library drift as create_render_target_2d: prefer KismetRenderingLibrary.
    lib = None
    for cls_name in ('KismetRenderingLibrary', 'RenderingLibrary'):
        cls = getattr(unreal, cls_name, None)
        if cls is not None and hasattr(cls, 'render_target_create_static_texture2d_editor_only'):
            lib = cls
            break
    if lib is None:
        unreal.log_warning(f"  RT→Texture2D skipped — no rendering library exposes the API on this UE version.")
        return None
    try:
        return lib.render_target_create_static_texture2d_editor_only(
            rt, full_asset_path,
            unreal.TextureCompressionSettings.TC_EDITOR_ICON,
            unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS
        )
    except Exception as e:
        unreal.log_warning(f"  RT→Texture2D failed for {full_asset_path}: {e}")
        return None


def generate_icons(force=False, size=256, max_items=None):
    """Render Texture2D icons for every UQRItemDefinition with a WorldMesh.

    force      — re-render icons even when one is already assigned.
    size       — icon resolution (square).
    max_items  — cap how many to render (debug).
    """
    if not unreal.EditorAssetLibrary.does_directory_exist(ICONS_PKG_ROOT):
        unreal.EditorAssetLibrary.make_directory(ICONS_PKG_ROOT)

    asset_paths = unreal.EditorAssetLibrary.list_assets(
        ITEMS_PKG_ROOT, recursive=True, include_folder=False)

    rig = _spawn_icon_rig()
    rt  = _make_icon_render_target(size)
    if rt is None:
        unreal.log_warning(
            "qr_seed_items: icon generation skipped -- this UE version "
            "doesn't expose create_render_target2d on RenderingLibrary "
            "or KismetRenderingLibrary. Items were created without "
            "icons; pass run(with_icons=False) to silence this branch.")
        _destroy_icon_rig(rig)
        return

    rendered = skipped = failed = 0
    total = len(asset_paths)
    try:
        for idx, asset_path in enumerate(asset_paths):
            if max_items is not None and rendered >= max_items:
                break

            # Filter to UQRItemDefinitions. Texture2D icons already live
            # under ICONS_PKG_ROOT — skip them so we don't recurse on output.
            if '/Icons/' in asset_path:
                continue

            item_def = unreal.EditorAssetLibrary.load_asset(asset_path)
            if not item_def:
                continue
            class_name = item_def.get_class().get_name()
            if class_name != 'QRItemDefinition':
                continue

            try:
                current = item_def.get_editor_property('inventory_icon')
            except Exception:
                current = None
            if current and not force:
                try:
                    if hasattr(current, 'load_synchronous'):
                        if current.load_synchronous() is not None:
                            skipped += 1
                            continue
                    elif current is not None:
                        skipped += 1
                        continue
                except Exception:
                    pass

            world_mesh_ref = item_def.get_editor_property('world_mesh')
            mesh = None
            try:
                mesh = world_mesh_ref.load_synchronous() if hasattr(world_mesh_ref, 'load_synchronous') else world_mesh_ref
            except Exception:
                mesh = None
            if not mesh:
                continue

            item_id = str(item_def.get_editor_property('item_id'))
            try:
                if not _capture_mesh_to_rt(mesh, rig, rt):
                    failed += 1
                    continue
                dest = f'{ICONS_PKG_ROOT}/T_{item_id}'
                if unreal.EditorAssetLibrary.does_asset_exist(dest):
                    dest, _ = unreal.AssetToolsHelpers.get_asset_tools().create_unique_asset_name(dest, "_Capture")
                tex = _render_target_to_texture(rt, dest)
                if not tex or not unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False):
                    failed += 1
                    continue
                item_def.set_editor_property('inventory_icon', tex)
                try:
                    if not unreal.EditorAssetLibrary.save_asset(asset_path):
                        raise RuntimeError("Failed to save the item definition")
                except Exception:
                    item_def.set_editor_property('inventory_icon', current)
                    raise
                rendered += 1
            except Exception as e:
                unreal.log_warning(f"  icon render failed for {item_id}: {e}")
                failed += 1

            if (idx + 1) % 25 == 0:
                unreal.log(f"  icons progress: {idx + 1}/{total}")
    finally:
        _destroy_icon_rig(rig)

    unreal.log(
        f"qr_seed_items.icons: rendered={rendered} skipped={skipped} failed={failed}"
    )


# ── Main walker ────────────────────────────────────────────────

def run(overwrite=False, rebuild_meshes=False, with_icons=False,
        icon_size=256, max_items=None, only_folder=None):
    """Bulk-import FBXs and create UQRItemDefinitions.

    overwrite       — recreate item def assets even if they exist.
    rebuild_meshes  — delete + re-import every StaticMesh.
    with_icons      — after creating items, render and assign InventoryIcons
                      by capturing each WorldMesh with a SceneCapture2D rig.
    icon_size       — square resolution for rendered icons.
    max_items       — cap how many to process (for dry-run testing).
    only_folder     — restrict to a single subfolder of Content/Meshes/
                      (e.g. 'wildlife'). Pass a string to filter, or a
                      list/tuple of strings to allow several.
    """
    if not os.path.isdir(FBX_DISK_ROOT):
        unreal.log_error(f"FBX root not found: {FBX_DISK_ROOT}")
        return

    def_class = _find_def_class()
    fbx_opts  = _build_fbx_options()

    imported_meshes  = 0
    skipped_meshes   = 0
    created_items    = 0
    skipped_items    = 0
    failed           = 0

    folder_filter = None
    if only_folder is not None:
        folder_filter = {only_folder} if isinstance(only_folder, str) else set(only_folder)

    discovered = []
    for folder_name in sorted(os.listdir(FBX_DISK_ROOT)):
        if folder_filter is not None and folder_name not in folder_filter:
            continue
        bucket = FOLDER_TO_BUCKET.get(folder_name)
        if bucket is None:
            continue
        cat_dir = os.path.join(FBX_DISK_ROOT, folder_name)
        if not os.path.isdir(cat_dir):
            continue
        for fname in sorted(os.listdir(cat_dir)):
            if not fname.lower().endswith('.fbx'):
                continue
            mesh_name = os.path.splitext(fname)[0]
            if not mesh_name.startswith('SM_'):
                continue
            # Nature-pass dressing (plants, cover, rocks): never items.
            # qr_apply_pbr_manifest.py imports these meshes.
            if mesh_name.startswith(('SM_FLR_', 'SM_NAT_')):
                continue
            item_id = mesh_name[3:]  # strip SM_
            discovered.append((bucket, folder_name, mesh_name, item_id,
                               os.path.join(cat_dir, fname)))

    if max_items is not None:
        discovered = discovered[:max_items]

    total = len(discovered)
    unreal.log(f"qr_seed_items: discovered {total} FBX files")
    pbr_owned = set()
    _man = os.path.join(FBX_DISK_ROOT, 'QR_PBR_Manifest.json')
    if os.path.exists(_man):
        import json
        _raw = open(_man, 'rb').read()
        try:
            pbr_owned = set(json.loads(_raw.decode('utf-8')).get('meshes', {}).keys())
        except ValueError:
            # Unreadable manifest (usually a Git LFS pointer): stop, or the
            # photoreal meshes get reimported here and flat-painted.
            unreal.log_error("qr_seed_items: {} unreadable{} -- run 'git lfs pull' first. "
                             "Aborting so photoreal meshes are not overwritten.".format(
                                 _man, " (Git LFS pointer)" if _raw.startswith(b'version https://git-lfs') else ""))
            return

    for idx, (bucket, folder, mesh_name, item_id, fbx_path) in enumerate(discovered):
        rule = _resolve_rule(item_id)

        dest_pkg = f'{MESH_PKG_ROOT}/{bucket}'
        mesh_pkg_path = f'{dest_pkg}/{mesh_name}'

        # Step 1: import the mesh if needed.
        # With rebuild_meshes=True we go straight to _import_fbx (it sets
        # replace_existing=True), because EditorAssetLibrary.delete_asset
        # silently fails when an asset is referenced by an existing item
        # def, leaving everything "skipped" -- the very bug the user hit.
        # When rebuild_meshes is False, skip the import only if the mesh
        # already exists.
        asset_exists = unreal.EditorAssetLibrary.does_asset_exist(mesh_pkg_path)
        if asset_exists and mesh_name in pbr_owned:
            # Photoreal pass owns this mesh (imported normals, sockets,
            # UCX, PBR material) -- qr_apply_pbr_manifest.py reimports it.
            skipped_meshes += 1
        elif asset_exists and not rebuild_meshes:
            skipped_meshes += 1
        else:
            result = _import_fbx(fbx_path, dest_pkg, mesh_name, fbx_opts)
            if result:
                imported_meshes += 1
            else:
                unreal.log_warning(f"  import failed: {fbx_path}")
                failed += 1
                continue

        # Step 2: create the UQRItemDefinition.
        try:
            if _create_item_def(item_id, mesh_pkg_path, rule, bucket, def_class, overwrite):
                created_items += 1
            else:
                skipped_items += 1
        except Exception as e:
            unreal.log_error(f"  item def failed for {item_id}: {e}")
            failed += 1

        if (idx + 1) % 25 == 0:
            unreal.log(f"  progress: {idx + 1}/{total}")

    # Items that borrow another item's mesh (no FBX of their own).
    for item_id, folder, bucket, mesh_pkg_path, rule in BORROWED_MESH_ITEMS:
        if folder_filter is not None and folder not in folder_filter:
            continue
        if not unreal.EditorAssetLibrary.does_asset_exist(mesh_pkg_path):
            unreal.log_warning(f"  {item_id}: borrowed mesh {mesh_pkg_path} missing -- created without a mesh")
        try:
            if _create_item_def(item_id, mesh_pkg_path, rule, bucket, def_class, overwrite):
                created_items += 1
            else:
                skipped_items += 1
        except Exception as e:
            unreal.log_error(f"  item def failed for {item_id}: {e}")
            failed += 1

    # Nudge the asset manager so the creative menu sees new items right away.
    try:
        am = unreal.AssetManager.get()
        am.scan_paths_synchronous([ITEMS_PKG_ROOT])
    except Exception:
        pass

    if pbr_owned:
        unreal.log("qr_seed_items: photoreal meshes are dressed by qr_apply_pbr_manifest.py -- run it next.")
    unreal.log(
        f"qr_seed_items: done. "
        f"meshes imported={imported_meshes} skipped={skipped_meshes}; "
        f"items created={created_items} skipped={skipped_items} failed={failed}"
    )

    if with_icons:
        unreal.log("qr_seed_items: rendering icons via SceneCapture2D…")
        try:
            generate_icons(force=overwrite, size=icon_size, max_items=max_items)
        except AttributeError as e:
            unreal.log_warning(
                f"qr_seed_items: icon generation skipped — UE Python API drift "
                f"({e}). Items themselves were created successfully. "
                f"Re-run with run(with_icons=False) to silence this."
            )


if __name__ == '__main__':
    # Console-variable controls — set any of these before exec()'ing
    # this file to override the defaults without editing code:
    #   QR_SEED_OVERWRITE = True    recreate item defs even if they exist
    #                               (needed after a prefix-rule change)
    #   QR_SEED_ICONS     = False   skip the SceneCapture2D icon pass
    run(overwrite=globals().get("QR_SEED_OVERWRITE", False),
        with_icons=globals().get("QR_SEED_ICONS", True))
