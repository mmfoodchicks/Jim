"""
qr_photoreal_nature.py -- one button for the photoreal nature pass:
scanned ground, scanned plants / ground cover / rocks, biome palettes,
and the dev-map dressing, in the order they depend on each other.

  1. qr_import_scan_textures.run(paint_level=False)
     imports the scan library (incl. the ground scans), builds M_QR_Ground
     + MI_QR_Ground_<Family> and restamps every biome profile's
     LandscapeMaterial (step 4 paints the level).
  2. qr_apply_pbr_manifest.run(only=['Flora', 'nature_rocks'])
     imports the SM_FLR_* plants, SM_NAT_* cover and SM_NAT_* rocks /
     landforms with their baked PBR sets (foliage master for leaf cards,
     Nanite where the manifest says so).
  3. qr_seed_biome_profiles.run()    biome palettes from the flora
     catalog (cover, rocks, landforms, saplings) + the scanned grounds.
  4. qr_world_dressing.run(skip_biomes=True, landforms=True)
     sky / nav / terrain on the OPEN level, the dev floor and hill domes
     painted with the scanned basalt ground, the scanned landforms
     placed around the bowl, the four biome scatter zones, level saved.

Harvestable plants (the 17 SM_FLR_* species) are never scattered: the
resource streamer spawns them as AQRFlora_* actors, which now point at
the scanned meshes (the old meshes are their fallback until step 2 has
run, so nothing goes invisible).

Open the dev map first, then in the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_photoreal_nature.py').read())
  run()                        # all four steps
  run(dress=False)             # assets only (steps 1-3), leave the level alone
  resume_assets()              # retry steps 2-3 after a successful scan pass
  preview_dev()                # after assets are ready, preview in L_DevTest without saving
  run(landforms='only')        # scanned landforms instead of the sphere domes
  run(streaming=True)          # also set up the moving dressing bubble

Idempotent: every step is safe to re-run.
"""

import json
import os

import unreal


def _here():
    """This script's folder (exec() from the UE console has no __file__)."""
    cands = [os.path.join(unreal.Paths.project_dir(), "Tools", "EditorScripts")]
    f = globals().get("__file__")
    if f:
        cands.insert(0, os.path.dirname(os.path.abspath(f)))
    for c in cands:
        c = os.path.normpath(c)
        if os.path.isfile(os.path.join(c, "qr_ground_materials.py")):
            return c
    return os.path.normpath(cands[-1])


def _load(script):
    """Execute a sibling script in a private namespace without auto-running it."""
    path = os.path.join(_here(), script)
    if not os.path.isfile(path):
        raise FileNotFoundError(path)
    g = {"__name__": "__qr_nature_sub__", "__file__": path}
    with open(path, encoding="utf-8") as f:
        exec(compile(f.read(), path, "exec"), g)
    return g


def _call(script, fn="run", **kwargs):
    func = _load(script).get(fn)
    if not callable(func):
        raise RuntimeError("{}.{}() missing".format(script, fn))
    return func(**kwargs)


def _check_source(path):
    if not os.path.isfile(path) or os.path.getsize(path) == 0:
        raise FileNotFoundError("Missing or empty nature source: " + path)
    with open(path, "rb") as src:
        if src.read(64).startswith(b"version https://git-lfs"):
            raise RuntimeError("Run git lfs pull before importing. Pointer found: " + path)


def _preflight(mesh_root):
    """Check the manifest and its nature files before modifying editor assets."""
    path = os.path.join(mesh_root, "QR_PBR_Manifest.json")
    _check_source(path)
    with open(path, encoding="utf-8") as src:
        meshes = json.load(src)["meshes"]
    count = 0
    for name, rec in meshes.items():
        if rec["folder"] not in ("Flora", "nature_rocks"):
            continue
        _check_source(os.path.join(mesh_root, rec["folder"], name + ".fbx"))
        for slot in rec["slots"]:
            for key in ("bc", "n", "orm", "e"):
                if slot.get(key):
                    _check_source(os.path.join(mesh_root, slot[key]))
        count += 1
    if not count:
        raise RuntimeError("No nature meshes in " + path)
    # Check every source family required by the catalog before importing
    # anything. Otherwise a missing folder silently inherits default textures.
    ground = _load("qr_ground_materials.py")
    catalog = ground["catalog"]()
    scans = os.path.join(mesh_root, "..", "QuietRift", "ScanTextures")
    folders = set()
    for profile in catalog.BIOME_GROUND:
        recipe = catalog.ground_layers(profile)
        for key in ("soil", "soil_b", "slope"):
            layer = recipe.get(key)
            if layer:
                folders.add(ground["folder_for"](layer["src"]))
    for folder in sorted(folders):
        for suffix in ("Color", "NormalGL", "Roughness", "AmbientOcclusion", "Displacement"):
            _check_source(os.path.join(scans, folder, "T_{}_{}.jpg".format(folder, suffix)))
    return count


def _verify_ground():
    """A mesh retry can reuse a completed ground pass, never a partial one."""
    ground = _load("qr_ground_materials.py")
    catalog = ground["catalog"]()
    names = set(catalog.GROUND_FAMILIES)
    names.update(set(catalog.GROUND_PROFILE_TWEAKS) & set(catalog.BIOME_GROUND))
    required = {ground["MASTER_DIR"] + "/" + ground["MASTER_NAME"]}
    for name in names:
        required.add(ground["GROUND_DIR"] + "/" + ground["mi_name"](name))
        required.update(ground["ground_params"](name)["textures"].values())
    missing = sorted(path for path in required if not unreal.EditorAssetLibrary.does_asset_exist(path))
    if missing:
        raise RuntimeError("Missing {} ground asset(s), first: {}. Run run(dress=False) first."
                           .format(len(missing), missing[0]))
    print("[nature] Reusing {} ground instances. Skipping scan import.".format(len(names)))


def _import_assets(reuse_ground):
    print("\n=== qr_photoreal_nature ===")
    root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    expected = _preflight(os.path.join(root, "Meshes"))
    print("[nature] verified sources for {} mesh(es)".format(expected))

    if reuse_ground:
        _verify_ground()
    else:
        ground = _call("qr_import_scan_textures.py", paint_level=False)
        if not ground or not all(ground.values()):
            raise RuntimeError("Scanned ground incomplete. Level dressing skipped.")
    imported = _call("qr_apply_pbr_manifest.py", only=["Flora", "nature_rocks"])
    if imported != expected:
        raise RuntimeError("Imported {} of {} nature meshes. Level dressing skipped.".format(imported, expected))
    _call("qr_seed_biome_profiles.py")


def resume_assets():
    """Retry the mesh and profile steps only. Never edits or saves the level."""
    _import_assets(reuse_ground=True)
    print("[nature] Assets ready. Open level unchanged.")
    return True


def preview_dev():
    """Preview the imported ground and streamed cover in L_DevTest.

    The village can be kilometres away from the origin scatter zones.
    Use the game's existing worldgen grid and follow the pawn. Don't
    create a seed actor (which would change the bootstrap map size).
    """
    if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
        raise RuntimeError("Stop Play before previewing the dev level.")
    dress = _load("qr_world_dressing.py")
    world = dress["_editor_world"]()
    if not world or world.get_path_name().split(".")[0] != "/Game/Maps/L_DevTest":
        raise RuntimeError("Open /Game/Maps/L_DevTest before previewing nature.")

    _verify_ground()
    catalog = _load("qr_ground_materials.py")["catalog"]()
    for name in ("SM_FLR_FERRIC_BLOOM", "SM_FLR_GLASSBARK",
                 "SM_FLR_GLASSBARK_SAPLING", "SM_NAT_BOULDER_BASALT"):
        if not unreal.EditorAssetLibrary.does_asset_exist(catalog.ue_path(name)):
            raise RuntimeError("Missing {}. Run resume_assets() first.".format(name))
    material = dress["_maybe_load"](dress["SCANNED_GROUND_MTL"])
    profiles = dress["_build_biome_profile_map"]()
    if not material or len(profiles) != len(dress["ALL_BIOMES"]):
        raise RuntimeError("Missing basalt ground or biome profiles. Check the asset import log.")
    actors = dress["_level_actors"]()
    streamers = [a for a in actors if isinstance(a, unreal.QRDressingStreamer)]
    if len(streamers) > 1:
        raise RuntimeError("Multiple dressing streamers already exist. Inspect the Outliner first.")
    if any(a.get_actor_label().startswith("QR_Dress_Tile_") for a in actors):
        raise RuntimeError("Existing static dressing tiles would duplicate streamed cover. Level unchanged.")

    targets = []
    floor_count = 0
    for actor in actors:
        label = actor.get_actor_label()
        if label != "Floor_DevTest" and not label.startswith(("QR_Terrain_Hill_", "QR_Terrain_NearHill_")):
            continue
        component = actor.get_component_by_class(unreal.StaticMeshComponent)
        if component and component.get_num_materials() > 0:
            targets.append(component)
            floor_count += int(label == "Floor_DevTest")
    if floor_count != 1:
        raise RuntimeError("Expected one Floor_DevTest mesh. Level unchanged.")

    # No actor cleanup, asset imports, sky/nav edits or level save. The
    # existing streamer keeps its designer settings and gets the new map.
    with unreal.ScopedEditorTransaction("Preview Quiet Rift nature"):
        streamer = dress["_ensure_singleton_actor"](unreal.QRDressingStreamer, "QR_DressingStreamer")
        if not streamer:
            raise RuntimeError("Could not place QR_DressingStreamer.")
        streamer.modify()
        if not streamers:
            # 5 x 5 tiles, covering at least 400 m beyond the player.
            # Keep the existing 350-per-tile budget and 300 m cull range.
            streamer.set_editor_property("tile_size_cm", 20000.0)
        streamer.set_editor_property("biome_profile_map", profiles)
        for component in targets:
            component.modify()
            for slot in range(component.get_num_materials()):
                component.set_material(slot, material)

    print("[nature] Preview ready. Basalt on {} mesh(es), {} biomes. "
          "Level unsaved. Press Play to see streamed cover.".format(len(targets), len(profiles)))
    return True


def run(dress=True, landforms=True, streaming=False):
    _import_assets(reuse_ground=False)
    if not dress:
        print("[nature] Assets ready. Open level unchanged.")
        return True

    if not _call("qr_world_dressing.py", skip_biomes=True, landforms=landforms,
                 save_level=not streaming):
        raise RuntimeError("Could not finish dressing the level. Check the editor log.")
    if streaming:
        if not _call("qr_world_dressing.py", "enable_streaming", skip_biomes=True):
            raise RuntimeError("Could not enable streaming. Changes have not been saved by this step.")
        if not _call("qr_world_dressing.py", "_save_current_level"):
            raise RuntimeError("Level save failed. Check the editor log.")
    print("[nature] Level dressing saved. Check the imported plants and biome cover in PIE.")
    return True


# UE console loads this with exec(...), then the user chooses run(...).
# Auto-running here would edit and save the level even for run(dress=False).
