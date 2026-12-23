"""
Quiet Rift: Enigma — create a procedural-world test map.

Builds /Game/Maps/L_ProcTest with:
  • A ground plane (engine cube scaled to 200m × 200m)
  • Directional + sky light + atmospheric fog
  • PlayerStart 200cm up
  • One AQRProceduralScatterActor covering the full ground, palette
    pre-filled from the flora catalog's BP_BasaltShelf palette (scanned
    cover + rocks, qr_flora_catalog.py) once those meshes are imported;
    until then rocks + plants from the Fab packs you already have
  • The ground painted with the scanned basalt ground
    (MI_QR_Ground_Basalt) when qr_import_scan_textures has built it
  • One ScifiJungle BP_PCG_Manager near origin so you can compare the
    PCG approach side-by-side with our scatter actor
  • World Settings → DefaultGameMode = AQRGameMode

The scatter actor is pre-configured with Seed = 1337 and TargetCount =
500 — change either in the Details panel and click "Generate" to
re-roll. Press Play to wander the resulting world.

Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_create_proc_world_map.py').read())
"""

import importlib.util
import os

import unreal


MAP_PATH = "/Game/Maps/L_ProcTest"

# Source palettes — confirmed-existing assets from the Fab packs already
# in the project. Empty entries are skipped (keeps the script working
# even after pack changes).
SCATTER_PALETTE = [
    # path, weight, min_scale, max_scale, z_offset, align
    ("/Game/Rock_Collection_04/Meshes/Rock_01/StaticMeshes/SM_Rock_01.SM_Rock_01",                 2.0, 0.6, 1.4, -10.0, True),
    ("/Game/Rock_Collection_04/Meshes/Rock_02/StaticMeshes/SM_Rock_02.SM_Rock_02",                 1.5, 0.7, 1.6, -20.0, True),
    ("/Game/Rock_Collection_04/Meshes/Rock_03/StaticMeshes/SM_Rock_03.SM_Rock_03",                 1.0, 0.8, 1.8,   0.0, True),
    # Plants take much higher weight so they're the dominant decor.
    ("/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_01_2_G.SM_Plant_01_2_G", 4.0, 0.7, 1.3,   0.0, False),
    ("/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_02_2_G.SM_Plant_02_2_G", 4.0, 0.7, 1.3,   0.0, False),
    ("/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_HollowTree1.SM_Jungle_HollowTree1", 0.5, 0.8, 1.5,   0.0, False),
]


CATALOG_PROFILE = "BP_BasaltShelf"
SCANNED_GROUND = "/Game/QuietRift/Materials/Ground/MI_QR_Ground_Basalt.MI_QR_Ground_Basalt"


def _catalog_palette():
    """(palette tuples, fixed-yaw mesh names) from the flora catalog's
    BP_BasaltShelf palette, or (None, ()) if the catalog is missing."""
    path = os.path.join(unreal.Paths.project_dir(), "Tools", "BlenderScripts",
                        "qr_flora_catalog.py")
    if not os.path.isfile(path):
        return None, ()
    try:
        spec = importlib.util.spec_from_file_location("qr_flora_catalog", path)
        C = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(C)
        return C.palette_paths(CATALOG_PROFILE), tuple(C.FIXED_YAW_MESHES)
    except Exception as e:
        print("[proc-map] flora catalog unreadable ({}) -- Fab palette".format(e))
        return None, ()


def _ensure_dir(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def _spawn(cls_path, loc=(0,0,0), rot=(0,0,0)):
    cls = unreal.load_object(None, cls_path)
    if not cls:
        print("[proc-map] couldn't load " + cls_path)
        return None
    return unreal.EditorLevelLibrary.spawn_actor_from_class(
        cls, unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))


def _spawn_floor(extent_m=100.0):
    """Spawn a flat ground at z=0, sized 2*extent_m on each axis."""
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    if not cube: return None
    a = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(0, 0, -50), unreal.Rotator(0, 0, 0))
    if not a: return None
    a.static_mesh_component.set_static_mesh(cube)
    # Engine cube is 100cm; scale X/Y to extent_m * 2 in metres → * 2
    a.set_actor_scale3d(unreal.Vector(extent_m * 2.0, extent_m * 2.0, 1.0))
    a.set_actor_label("ProcGround")
    if unreal.EditorAssetLibrary.does_asset_exist(SCANNED_GROUND):
        a.static_mesh_component.set_material(0, unreal.load_asset(SCANNED_GROUND))
    return a


def _spawn_scatter(extent_m=100.0):
    """Drop our AQRProceduralScatterActor and populate its palette."""
    cls = unreal.load_object(None, "/Script/QuietRiftEnigma.QRProceduralScatterActor")
    if not cls:
        print("[proc-map] AQRProceduralScatterActor not loaded — compile C++ first")
        return None

    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        cls, unreal.Vector(0, 0, 50), unreal.Rotator(0, 0, 0))
    if not actor: return None
    actor.set_actor_label("ProcScatter_Default")

    # Resize the bounds box to cover the floor.
    box = actor.get_editor_property("bounds")
    if box:
        box.set_box_extent(unreal.Vector(extent_m * 100.0, extent_m * 100.0, 500.0))

    # Build the palette array — only include entries whose mesh exists.
    # The catalog's scanned BasaltShelf palette wins once its meshes are
    # imported; the Fab palette covers the gap until then.
    def build(specs, fixed_yaw=()):
        out = []
        for path, weight, min_s, max_s, z_off, align in specs:
            if not unreal.EditorAssetLibrary.does_asset_exist(path):
                continue
            entry = unreal.QRScatterEntry()
            entry.set_editor_property("mesh",              unreal.load_asset(path))
            entry.set_editor_property("weight",            weight)
            entry.set_editor_property("min_scale",         min_s)
            entry.set_editor_property("max_scale",         max_s)
            entry.set_editor_property("z_offset",          z_off)
            mesh_name = path.rsplit("/", 1)[-1].split(".")[0]
            entry.set_editor_property("random_yaw",        mesh_name not in fixed_yaw)
            entry.set_editor_property("align_to_surface",  align)
            out.append(entry)
        return out

    cat_specs, fixed_yaw = _catalog_palette()
    palette = build(cat_specs, fixed_yaw) if cat_specs else []
    if not palette:
        palette = build(SCATTER_PALETTE)

    actor.set_editor_property("palette",      palette)
    actor.set_editor_property("target_count", 500)
    actor.set_editor_property("min_spacing",  120.0)
    actor.set_editor_property("max_slope_deg",60.0)
    actor.set_editor_property("seed",         1337)
    print("[proc-map] scatter palette: {} valid entries".format(len(palette)))
    return actor


def _try_spawn_scifi_pcg():
    """Optional — drop the ScifiJungle PCG_Manager near origin so the
    designer can compare PCG vs our scatter actor side-by-side."""
    p = "/Game/ScifiJungle/PCG/Bundle/Blueprints/BP_PCG_Manager.BP_PCG_Manager_C"
    cls = unreal.load_object(None, p)
    if not cls:
        return None
    return unreal.EditorLevelLibrary.spawn_actor_from_class(
        cls, unreal.Vector(8000, 0, 0), unreal.Rotator(0, 0, 0))


def run():
    _ensure_dir("/Game/Maps")
    if not unreal.EditorLevelLibrary.new_level(MAP_PATH):
        print("[proc-map] new_level failed for " + MAP_PATH)
        return

    _spawn_floor(extent_m=100.0)
    _spawn("/Script/Engine.DirectionalLight", loc=(0, 0, 1500), rot=(-50, 30, 0))
    _spawn("/Script/Engine.SkyLight",         loc=(0, 0, 800))
    _spawn("/Script/Engine.AtmosphericFog",   loc=(0, 0, 0))
    _spawn("/Script/Engine.PlayerStart",      loc=(0, 0, 200))

    _spawn_scatter(extent_m=100.0)
    _try_spawn_scifi_pcg()

    # World Settings game mode.
    settings = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
    if settings:
        gm = unreal.load_object(None, "/Script/QuietRiftEnigma.QRGameMode")
        if gm:
            try:
                settings.set_editor_property("default_game_mode", gm)
            except Exception as e:
                print("[proc-map] game mode set failed: " + str(e))

    unreal.EditorLevelLibrary.save_current_level()
    print("[proc-map] L_ProcTest saved. Press Play to walk the world.")
    print("           To re-roll: select 'ProcScatter_Default' actor,")
    print("           change Seed in Details, click Generate button.")


if __name__ == "__main__":
    run()
