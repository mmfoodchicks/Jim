"""
qr_world_dressing.py -- one-button "make the dev map look like a planet"
orchestrator.

The problem this solves: the project ships several thousand Fab assets
(ScifiJungle terrain mats, Rock_Collection_04 boulders, MWLandscape
AutoMaterial blends, Polar ice, ScifiJungle plants), the biome profile
system reads them, and the AQRProceduralScatterActor scatters them --
but L_DevTest has neither scatter actors nor proper terrain materials,
so the dev map looks like a runway with grey domes on it.

This script wires it end-to-end against the currently-open map:

  1. Calls qr_seed_biome_profiles.run() so the 14 biome data assets
     exist (idempotent re-seed).
  2. Calls qr_terrain_devtest.run() so the hill-dome terrain exists
     (engine spheres -- collision-reliable). Idempotent.
  3. Paints the dev floor and the half-buried engine-sphere hills with
     the scanned BasaltShelf ground (MI_QR_Ground_Basalt, built by
     qr_import_scan_textures.run(); world-aligned, rock on the steep
     dome flanks). Without it: ScifiJungle ROCK on the hills.
  4. (no scanned ground) Paints the terrain ground with the ScifiJungle
     SOIL material.
  5. Drops 4 AQRProceduralScatterActor instances around the playable
     bowl, each bound to a different Surface-tier biome profile
     (BasaltShelf / WindPlains / MeltlineEdges / CraterFloors). The
     scatter actor's Generate() runs in editor so vegetation + rocks
     appear immediately on the map.

Every actor spawned by step 3-5 is labeled QR_Dress_*; re-running the
script tears them down first so the dev map stays clean.

Run from the UE Python console with the dev map open:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_world_dressing.py').read())
  run()
  run(landforms=True)   # also place the scanned basalt shelves / cliffs / outcrops

The whole photoreal nature pass (ground scans, plants, rocks, biome
palettes, then this dressing) is one button in qr_photoreal_nature.py.
"""

import math
import os
import zlib
import unreal


# ─── Asset paths ─────────────────────────────────────────────────────

# Biome materials -- the actual Fab content the project already ships.
SOIL_MTL = ("/Game/ScifiJungle/Materials/Nature/Ground/"
            "MI_Soil_Jungle.MI_Soil_Jungle")
ROCK_MTL = ("/Game/ScifiJungle/Materials/Nature/Rocks/"
            "MI_Rock_Jungle_Large.MI_Rock_Jungle_Large")

# Fallback: MWLandscapeAutoMaterial example -- always present in the
# auto-material pack and works on any static-mesh ground.
FALLBACK_GROUND_MTL = ("/Game/MWLandscapeAutoMaterial/Materials/Landscape/"
                       "MTL_MWAM_Landscape_IslandExample.MTL_MWAM_Landscape_IslandExample")

BIOME_DIR = "/Game/QuietRift/Data/Biomes"

# Scanned ground (qr_ground_materials.py): the dev map stands on the
# BasaltShelf family. Painted on the dev floor, the proc-world ground and
# the QR_Terrain_* hill domes when it exists.
SCANNED_GROUND_MTL = "/Game/QuietRift/Materials/Ground/MI_QR_Ground_Basalt.MI_QR_Ground_Basalt"
GROUND_LABELS = ("Floor_DevTest", "ProcGround")

# The four Surface-tier profiles the biome seeder authors. Each gets a
# dedicated scatter actor on the dev map so the player walks through a
# layered, varied environment instead of one uniform tile.
SURFACE_BIOMES = [
    ("BP_BasaltShelf",   (   0.0,    0.0), (12000.0, 12000.0,  600.0)),
    ("BP_WindPlains",    ( 9000.0,    0.0), ( 8000.0,  8000.0,  600.0)),
    ("BP_MeltlineEdges", (-9000.0,    0.0), ( 8000.0,  8000.0,  600.0)),
    ("BP_CraterFloors",  (   0.0, 9000.0), ( 8000.0,  8000.0,  600.0)),
]

# Label every spawned actor with this prefix so re-runs can wipe cleanly.
DRESS_LABEL_PREFIX = "QR_Dress_"


# ─── Editor helpers ──────────────────────────────────────────────────

def _editor_world():
    """Current editor world (the open level)."""
    sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    if sub:
        w = sub.get_editor_world()
        if w:
            return w
    try:
        return unreal.EditorLevelLibrary.get_editor_world()
    except Exception:
        return None


def _actor_subsystem():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def _level_actors():
    sub = _actor_subsystem()
    if sub:
        return sub.get_all_level_actors() or []
    try:
        return unreal.EditorLevelLibrary.get_all_level_actors() or []
    except Exception:
        return []


def _spawn_actor(cls, location, rotation=None):
    sub = _actor_subsystem()
    rot = rotation or unreal.Rotator(0.0, 0.0, 0.0)
    if sub:
        return sub.spawn_actor_from_class(cls, location, rot)
    try:
        return unreal.EditorLevelLibrary.spawn_actor_from_class(cls, location, rot)
    except Exception:
        return None


def _destroy_actor(actor):
    if not actor:
        return
    sub = _actor_subsystem()
    if sub:
        sub.destroy_actor(actor)
        return
    try:
        unreal.EditorLevelLibrary.destroy_actor(actor)
    except Exception:
        actor.destroy_actor()


def _maybe_load(path):
    """Load an asset by path. Returns None instead of raising if missing
    so dressing keeps running with whatever's available."""
    if not path:
        return None
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        print("[dress]   missing asset: {}".format(path))
        return None
    return unreal.load_asset(path)


def _load_ground_mtl():
    """Pick the best available ground material -- prefer ScifiJungle
    soil, fall back to the MW auto-material example, accept anything
    that loads."""
    for path in (SOIL_MTL, FALLBACK_GROUND_MTL):
        m = _maybe_load(path)
        if m:
            return m, path
    return None, None


def _load_rock_mtl():
    return _maybe_load(ROCK_MTL), ROCK_MTL


# ─── Step 0: dress-actor cleanup ─────────────────────────────────────

def _wipe_previous_dressing():
    removed = 0
    for a in _level_actors():
        if not a:
            continue
        try:
            label = a.get_actor_label()
        except Exception:
            continue
        if label and label.startswith(DRESS_LABEL_PREFIX):
            _destroy_actor(a)
            removed += 1
    if removed:
        print("[dress] wiped {} prior dressing actors".format(removed))


# ─── Step 1 / 2: chain to the biome seeder + terrain script ──────────

def _here():
    """Absolute dir of this script (works under shell exec; the
    DEV_TEST_DRESSUP scripts use the same trick)."""
    try:
        return os.path.dirname(os.path.abspath(__file__))
    except NameError:
        # exec(open(...)) path: __file__ is undefined. The scripts live
        # INSIDE the project dir (<project>/Tools/EditorScripts) — the
        # old "../Tools" guess pointed one level too high, so every
        # sibling (sky, nav, biomes, terrain, VILLAGE) reported
        # "not on disk" and silently skipped.
        cand = os.path.normpath(os.path.join(
            unreal.Paths.project_dir(), "Tools", "EditorScripts"))
        if os.path.isdir(cand):
            return cand
        return os.path.normpath(os.path.join(
            unreal.Paths.project_dir(), "..", "Tools", "EditorScripts"))


def _run_sibling(script_name, fn_name="run", **kwargs):
    """Source another qr_*.py from the same folder and call its run().
    Lets this orchestrator stay one file the designer types."""
    here = _here()
    path = os.path.join(here, script_name)
    if not os.path.isfile(path):
        print("[dress] {} not on disk -- skipped".format(script_name))
        return None
    g = {"__name__": "__qr_dress_sub__", "__file__": path}
    with open(path, encoding="utf-8") as src:
        exec(compile(src.read(), path, "exec"), g)
    fn = g.get(fn_name)
    if not callable(fn):
        print("[dress] {}.{}() missing".format(script_name, fn_name))
        return None
    return fn(**kwargs)


def _seed_sky():
    """Sky + sun + locked exposure. Without it the map is grey-flat
    and looks like the editor's default lighting, not a planet."""
    print("[dress] step 1a: ensure sky / sun / exposure are set up")
    _run_sibling("qr_setup_sky.py", save_level=False)


def _seed_dev_test():
    """NavMesh + build catalog + loot tables -- the dev map's gameplay
    plumbing. AI can't path without the nav bounds volume."""
    print("[dress] step 1b: ensure dev nav / catalogs are set up")
    _run_sibling("qr_dev_test_dressup.py")


def _seed_biomes():
    print("[dress] step 1c: ensure biome profiles exist")
    _run_sibling("qr_seed_biome_profiles.py")


def _seed_terrain(landforms=False):
    print("[dress] step 2: ensure rolling-hills terrain exists")
    _run_sibling("qr_terrain_devtest.py", landforms=landforms)


# ─── Step 3: paint the hill spheres with the rock material ───────────

def _paint_terrain_geometry():
    scanned = None
    if unreal.EditorAssetLibrary.does_asset_exist(SCANNED_GROUND_MTL):
        scanned = unreal.load_asset(SCANNED_GROUND_MTL)
    if scanned:
        print("[dress] step 3/4: paint floor + terrain with the scanned basalt ground")
        rock_mtl, rock_path = scanned, SCANNED_GROUND_MTL
        soil_mtl, soil_path = scanned, SCANNED_GROUND_MTL
    else:
        print("[dress] step 3/4: paint terrain geometry with Fab materials "
              "(no MI_QR_Ground_Basalt yet -- run qr_import_scan_textures.run())")
        rock_mtl, rock_path = _load_rock_mtl()
        soil_mtl, soil_path = _load_ground_mtl()

    painted_rocks = 0
    painted_ground = 0

    for a in _level_actors():
        if not a:
            continue
        try:
            label = a.get_actor_label() or ""
        except Exception:
            continue

        # qr_terrain_devtest labels its hill domes QR_Terrain_Hill_* and
        # the optional ground plane QR_Terrain_Ground. The dev floor and
        # proc-world ground take the scanned ground too (never the Fab
        # soil: that was a TexCoord-stretched texture over 8 km).
        if not (label.startswith("QR_Terrain_")
                or (scanned and label in GROUND_LABELS)):
            continue
        if isinstance(a, unreal.LandscapeProxy):
            if scanned:
                try:
                    a.set_editor_property("landscape_material", scanned)
                    painted_ground += 1
                except Exception:
                    pass
            continue

        # Walk every StaticMeshComponent on the actor and override its
        # material slots. UE 5.7 Python doesn't expose get_static_mesh()
        # as a method -- it's an editor property -- and get_num_sections
        # is similarly version-shaky. Read the property directly, then
        # treat the mesh's StaticMaterials array as the slot count.
        smcs = a.get_components_by_class(unreal.StaticMeshComponent)
        for smc in (smcs or []):
            mesh = None
            try:
                mesh = smc.get_editor_property("static_mesh")
            except Exception:
                pass
            if not mesh:
                continue
            slot_count = 1
            try:
                mats = mesh.get_editor_property("static_materials") or []
                slot_count = max(1, len(mats))
            except Exception:
                pass

            is_hill = "Hill" in label or "_Mound_" in label or "_Mesa_" in label
            target_mtl = rock_mtl if is_hill else soil_mtl
            if not target_mtl:
                continue
            for slot in range(slot_count):
                try:
                    smc.set_material(slot, target_mtl)
                except Exception:
                    pass
            if is_hill:
                painted_rocks += 1
            else:
                painted_ground += 1

    if rock_mtl:
        print("[dress]   rock material:   {}  ({} actors)".format(rock_path, painted_rocks))
    else:
        print("[dress]   rock material:   none available, hills stay default")
    if soil_mtl:
        print("[dress]   ground material: {}  ({} actors)".format(soil_path, painted_ground))
    else:
        print("[dress]   ground material: none available, ground stays default")


# ─── Step 4: drop scatter actors per biome ───────────────────────────

def _spawn_scatter(biome_name, center, extent):
    scatter_cls = unreal.QRProceduralScatterActor
    actor = _spawn_actor(scatter_cls,
        unreal.Vector(center[0], center[1], 0.0))
    if not actor:
        print("[dress]   FAILED to spawn scatter for {}".format(biome_name))
        return None

    actor.set_actor_label("{}{}".format(DRESS_LABEL_PREFIX, biome_name))

    # Set the biome profile reference. The scatter actor's BiomeProfile
    # field overrides its inline Palette + Suggested* defaults.
    profile = _maybe_load("{}/{}".format(BIOME_DIR, biome_name))
    if profile:
        actor.set_editor_property("biome_profile", profile)

    # Resize the bounds component so the scatter covers a real area.
    # UBoxComponent::SetBoxExtent expects centimetres.
    box = actor.get_editor_property("bounds")
    if box:
        box.set_box_extent(unreal.Vector(extent[0], extent[1], extent[2]), True)

    # Seed -- vary per biome so neighbouring biomes don't share layouts.
    actor.set_editor_property("seed", zlib.crc32(biome_name.encode("utf-8")) & 0x7FFFFFFF)

    # Trigger an editor-time Generate so the level is dressed
    # immediately without needing to PIE.
    try:
        actor.call_method("Generate", ())
    except Exception:
        try:
            actor.generate()
        except Exception as e:
            print("[dress]   Generate() didn't fire for {}: {}".format(biome_name, e))
            return None
    return actor


def _spawn_biome_scatters():
    print("[dress] step 4/4: drop scatter actors per biome")
    placed = 0
    for biome_name, center, extent in SURFACE_BIOMES:
        if not unreal.EditorAssetLibrary.does_asset_exist("{}/{}".format(BIOME_DIR, biome_name)):
            print("[dress]   skip {} -- profile not seeded".format(biome_name))
            continue
        if _spawn_scatter(biome_name, center, extent):
            placed += 1
    print("[dress]   placed {} scatter volumes".format(placed))
    return placed


# ─── Public entry ────────────────────────────────────────────────────

def run(skip_biomes=False, skip_terrain=False, skip_sky=False, skip_dev_test=False,
        landforms=False, save_level=True):
    """Wire the open dev map for visual content. By default this is
    truly one-button: sky + nav + biomes + terrain + ground materials
    + four scatter zones, in that order.

    Args:
      skip_biomes:   pass True to skip qr_seed_biome_profiles (saves a
                     few seconds on repeat runs once seeded).
      skip_terrain:  pass True to skip qr_terrain_devtest.
      skip_sky:      pass True to skip qr_setup_sky (don't touch the
                     sky/sun/exposure -- e.g. when the map already has
                     a hand-authored atmosphere).
      skip_dev_test: pass True to skip qr_dev_test_dressup (no NavMesh
                     touch, no DT_BuildCatalog seed).
      landforms:     True also places the scanned basalt landforms
                     (shelves, cliffs, outcrops) around the bowl
                     (qr_terrain_devtest.run(landforms=True)); 'only'
                     places them instead of the engine-sphere hills.
    """
    print("\n=== qr_world_dressing ===")
    world = _editor_world()
    if not world:
        print("[dress] no editor world -- open a map first")
        return

    _wipe_previous_dressing()
    if not skip_sky:      _seed_sky()
    if not skip_dev_test: _seed_dev_test()
    if not skip_biomes:   _seed_biomes()
    if not skip_terrain:  _seed_terrain(landforms)
    _paint_terrain_geometry()
    if _spawn_biome_scatters() != len(SURFACE_BIOMES):
        print("[dress] Incomplete scatter. Check missing profiles before saving.")
        return False
    return _save_current_level() if save_level else True


def _save_current_level():
    try:
        les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        saved = les.save_current_level() if les else unreal.EditorLevelLibrary.save_current_level()
    except (AttributeError, TypeError):
        saved = unreal.EditorLevelLibrary.save_current_level()
    if not saved:
        print("[dress] Could not save the level. Check the editor log.")
        return False
    print("[dress] Level saved.")
    return True


# ─── Production worldgen tiling ──────────────────────────────────────
#
# The dev path above stamps four fixed Surface-tier scatters around a
# small bowl. The PRODUCTION path tiles a configurable radius with
# scatter actors that query UQRWorldGenSubsystem per placement, so each
# instance is biome-appropriate to its cell -- a 5km playable zone
# might have BasaltShelf in the south, MeltlineEdges in a strip, and
# CraterFloors anywhere the worldgen rolled them. One scatter actor
# per tile, all 14 biome profiles available via BiomeProfileMap.

# Each canonical profile's biome_tag is "Biome.<Name>". The subsystem's
# PopulateDefaultBandPools emits bare FNames ("BasaltShelf", ...) so
# the map must key by the bare name -- strip the prefix when building.
ALL_BIOMES = [
    "BP_BasaltShelf",  "BP_WindPlains",  "BP_MeltlineEdges", "BP_CraterFloors",
    "BP_WetBasins",    "BP_ShallowFens", "BP_ThermalCracks", "BP_GlassDunes",
    "BP_MossFields",   "BP_MagneticRidges", "BP_HighRims",   "BP_ColdBasins",
    "BP_CanyonWebs",   "BP_RidgeShadows",
]


def _build_biome_profile_map():
    """Return a TMap-compatible {bare_name: UQRBiomeProfile} dict."""
    out = {}
    for name in ALL_BIOMES:
        asset_path = "{}/{}".format(BIOME_DIR, name)
        profile = _maybe_load(asset_path)
        if not profile:
            continue
        bare = name[3:] if name.startswith("BP_") else name
        out[unreal.Name(bare)] = profile
    return out


def _press_button(actor, ufunction_name, snake_fallback):
    """Trigger a CallInEditor UFUNCTION from Python. Two paths because
    different UE 5.x builds expose the bindings differently."""
    if not actor:
        return False
    try:
        actor.call_method(ufunction_name, ())
        return True
    except Exception:
        pass
    fn = getattr(actor, snake_fallback, None)
    if callable(fn):
        try:
            fn()
            return True
        except Exception:
            pass
    return False


def _ensure_singleton_actor(cls, label, location=None):
    """Return the first level actor of `cls`, spawning one labeled
    `label` if absent. Reused for the seed + spawner."""
    for a in _level_actors():
        if a and isinstance(a, cls):
            return a
    spawned = _spawn_actor(cls, location or unreal.Vector(0, 0, 0))
    if spawned:
        spawned.set_actor_label(label)
        print("[dress]   spawned {} ({})".format(cls.__name__, label))
    return spawned


def _ensure_worldgen_seed():
    """Spawn the seed actor (if absent) and run its Generate button so
    UQRWorldGenSubsystem's cell grid + POI list are populated."""
    seed_cls = getattr(unreal, "QRWorldGenSeedActor", None)
    if seed_cls is None:
        print("[dress]   QRWorldGenSeedActor unavailable -- recompile C++")
        return None
    seed = _ensure_singleton_actor(seed_cls, "QR_Dress_WorldGenSeed")
    if not _press_button(seed, "Generate", "generate"):
        print("[dress]   seed Generate() didn't fire (continuing)")
    return seed


def _ensure_worldgen_spawner():
    """Drop the spawner + press SpawnAll so POIs (faction camps, crash
    wrecks, fauna, caves) materialize at the cells the seed picked."""
    spawner_cls = getattr(unreal, "QRWorldGenSpawner", None)
    if spawner_cls is None:
        print("[dress]   QRWorldGenSpawner unavailable -- recompile C++")
        return None
    spawner = _ensure_singleton_actor(spawner_cls, "QR_Dress_WorldGenSpawner")
    if not _press_button(spawner, "SpawnAll", "spawn_all"):
        print("[dress]   spawner SpawnAll() didn't fire (continuing)")
    return spawner


def _spawn_tile_scatter(center_x, center_y, half_tile_cm, profile_map, target_count):
    scatter_cls = unreal.QRProceduralScatterActor
    actor = _spawn_actor(scatter_cls, unreal.Vector(center_x, center_y, 0.0))
    if not actor:
        return None

    actor.set_actor_label("{}Tile_{:+06.0f}_{:+06.0f}".format(
        DRESS_LABEL_PREFIX, center_x, center_y))

    # WorldGen mode: each placement asks the subsystem for the cell's
    # biome and the BiomeProfileMap supplies the palette.
    actor.set_editor_property("use_world_gen_subsystem", True)
    actor.set_editor_property("biome_profile_map", profile_map)
    actor.set_editor_property("target_count", target_count)
    actor.set_editor_property("seed", (int(center_x * 7919) ^ int(center_y * 6151)) & 0x7FFFFFFF)

    box = actor.get_editor_property("bounds")
    if box:
        box.set_box_extent(unreal.Vector(half_tile_cm, half_tile_cm, 600.0), True)

    try:
        actor.call_method("Generate", ())
    except Exception:
        try:
            actor.generate()
        except Exception:
            pass
    return actor


# ─── Crash-site decoration ───────────────────────────────────────────
#
# The hero crashes need to LOOK like a downed colony ship, not a bare
# loot ring. This pass finds every spawned AQRCrashSiteActor and
# decorates: scaled wreckage chunks (Ruined_Modern_Buildings) arranged
# in a rough debris arc, crew remains (Horror_Props), and burning-
# wreck fire VFX (Vefects Niagara) on the majors. Minor (tool-gated)
# sites get a single body + small debris so they read as "something
# happened here" without stealing the majors' thunder.

CRASH_WRECK_CHUNKS = [
    "/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_01",
    "/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_05",
    "/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_09",
    "/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_12",
]
CRASH_BODIES = [
    "/Game/Horror_Props/Mesh/SM_Dead_Man",
    "/Game/Horror_Props/Mesh/SM_Man_under_cloth",
    "/Game/Horror_Props/Mesh/SM_Man_in_bag",
]
CRASH_FIRES = [
    "/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Big_Smoke",
    "/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Medium_Smoke",
    "/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Small_Smoke",
]

# Shipped-with-the-repo stand-ins for when the optional Fab packs above
# aren't installed (Ruined_Modern_Buildings etc.) — the decorator used
# to probe the missing pack once PER DEBRIS PIECE and spam the log.
CRASH_WRECK_FALLBACK = [
    "/Game/Meshes/POIProps/SM_POI_LuggageWreck",
    "/Game/Meshes/POIProps/SM_POI_CommsRelayDebris",
    "/Game/Meshes/POIProps/SM_POI_MeteorImpactField",
]


def _existing_assets(paths, list_name, fallback=None):
    """Filter an asset-path list to what's actually installed; warn ONCE
    per list and swap to the fallback set when nothing survives."""
    ok = [p for p in paths if unreal.EditorAssetLibrary.does_asset_exist(p)]
    if not ok and fallback:
        ok = [p for p in fallback if unreal.EditorAssetLibrary.does_asset_exist(p)]
        if ok:
            print("[dress]   {} pack missing -- using shipped stand-ins".format(list_name))
    if not ok:
        print("[dress]   {} unavailable -- skipping that decor layer".format(list_name))
    return ok


def _spawn_static_mesh(path, loc, yaw, scale, label):
    mesh = _maybe_load(path)
    if not mesh:
        return None
    actor = _spawn_actor(unreal.StaticMeshActor,
        unreal.Vector(loc[0], loc[1], loc[2]),
        unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if not actor:
        return None
    actor.set_actor_label(label)
    try:
        smc = actor.get_editor_property("static_mesh_component")
        smc.set_editor_property("static_mesh", mesh)
        actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    except Exception as e:
        print("[dress]   mesh stamp failed ({}): {}".format(label, e))
    return actor


def _spawn_fire(path, loc, label):
    ns = _maybe_load(path)
    if not ns:
        return None
    cls = getattr(unreal, "NiagaraActor", None)
    if cls is None:
        return None
    actor = _spawn_actor(cls, unreal.Vector(loc[0], loc[1], loc[2]))
    if not actor:
        return None
    actor.set_actor_label(label)
    try:
        comp = actor.get_editor_property("niagara_component")
        comp.set_asset(ns)
    except Exception as e:
        print("[dress]   fire stamp failed ({}): {}".format(label, e))
    return actor


def decorate_crash_sites():
    """Dress every spawned crash site. Idempotent -- wipes its own
    QR_Dress_CrashDecor_* actors first. Call after run_full() (the
    spawner must have placed the AQRCrashSiteActor instances)."""
    print("[dress] decorating crash sites")
    import random

    # Wipe previous decor.
    for a in _level_actors():
        try:
            if (a.get_actor_label() or "").startswith(DRESS_LABEL_PREFIX + "CrashDecor"):
                _destroy_actor(a)
        except Exception:
            continue

    crash_cls = getattr(unreal, "QRCrashSiteActor", None)
    if crash_cls is None:
        print("[dress]   QRCrashSiteActor unavailable -- recompile C++")
        return

    # Resolve the optional-pack decor lists ONCE (missing packs used to
    # spam a warning per debris piece).
    global CRASH_WRECK_CHUNKS, CRASH_BODIES, CRASH_FIRES
    CRASH_WRECK_CHUNKS = _existing_assets(CRASH_WRECK_CHUNKS,
        "Ruined_Modern_Buildings", CRASH_WRECK_FALLBACK) or CRASH_WRECK_FALLBACK
    CRASH_BODIES = _existing_assets(CRASH_BODIES, "Horror_Props") or []
    CRASH_FIRES  = _existing_assets(CRASH_FIRES,  "Vefects fire FX") or []

    decorated = 0
    for a in _level_actors():
        if not a or not isinstance(a, crash_cls):
            continue
        try:
            archetype = str(a.get_editor_property("archetype_id"))
        except Exception:
            continue
        loc = a.get_actor_location()
        is_major = archetype.startswith("MajorCrash")
        rng = random.Random(hash(archetype) ^ int(loc.x) ^ int(loc.y))

        if is_major:
            # Debris arc: 5 scaled chunks sweeping away from the hull
            # line, 2x..4x scale so the silhouette reads ship-sized.
            n_chunks, n_bodies, n_fires = 5, 4, 3
            chunk_scale = (2.0, 4.0)
            ring = (800.0, 2400.0)
        else:
            n_chunks, n_bodies, n_fires = 2, 1, 0
            chunk_scale = (0.8, 1.5)
            ring = (300.0, 800.0)

        import math as _m
        base_ang = rng.uniform(0, 2 * _m.pi)
        for i in range(n_chunks):
            ang = base_ang + (i / max(1, n_chunks)) * _m.pi   # half-arc
            d = rng.uniform(*ring)
            p = (loc.x + _m.cos(ang) * d, loc.y + _m.sin(ang) * d, loc.z)
            _spawn_static_mesh(rng.choice(CRASH_WRECK_CHUNKS), p,
                rng.uniform(0, 360), rng.uniform(*chunk_scale),
                "{}CrashDecor_{}_chunk{}".format(DRESS_LABEL_PREFIX, archetype, i))
        for i in range(n_bodies):
            ang = rng.uniform(0, 2 * _m.pi)
            d = rng.uniform(200.0, ring[1] * 0.6)
            p = (loc.x + _m.cos(ang) * d, loc.y + _m.sin(ang) * d, loc.z)
            _spawn_static_mesh(rng.choice(CRASH_BODIES), p,
                rng.uniform(0, 360), 1.0,
                "{}CrashDecor_{}_body{}".format(DRESS_LABEL_PREFIX, archetype, i))
        for i in range(n_fires):
            ang = rng.uniform(0, 2 * _m.pi)
            d = rng.uniform(150.0, ring[0])
            p = (loc.x + _m.cos(ang) * d, loc.y + _m.sin(ang) * d, loc.z + 20.0)
            _spawn_fire(CRASH_FIRES[i % len(CRASH_FIRES)], p,
                "{}CrashDecor_{}_fire{}".format(DRESS_LABEL_PREFIX, archetype, i))
        decorated += 1

    print("[dress]   decorated {} crash sites".format(decorated))


# Hard safety budgets. Dressing the WHOLE 64 km map at once is what
# crashed the editor: at 500 m tiles a 64 km square is 128x128 = 16,384
# scatter actors x 350 instances = ~5.7 M instances, each needing a
# ground trace at generate time. No machine survives that.
#
# The worldgen LOGIC (biomes, POIs, faction camps, the 2 hero crashes)
# already spans the full 64 km regardless of dressing -- it's cheap data.
# Only the visual scatter is budgeted here. Beyond the dressed bubble
# you get bare (biome-coloured) terrain until World Partition streaming
# lands; per-instance HISM cull distance keeps the bubble itself cheap.
MAX_SCATTER_ACTORS  = 729      # 27x27 tile grid ceiling
MAX_TOTAL_INSTANCES = 120000   # total HISM instances across all tiles


def run_full(playable_radius_m=2500.0, tile_m=500.0, per_tile=150,
             skip_biomes=False, skip_worldgen=False):
    # NOTE: per_tile default dropped 350 -> 150 after the 2026-08-13
    # playtest: 100 static tiles x 350 instances froze PIE solid on a
    # mid-range GPU. For anything past ~3 km use enable_streaming()
    # instead -- same dressed look, ~9k instances alive at once.
    """Tile a configurable playable radius with worldgen-aware scatter
    actors. Each tile picks its palette per placement from the
    UQRWorldGenSubsystem cell grid so the whole zone reads biome-
    accurate without per-tile hand-tuning.

    SAFETY: total scatter is hard-capped (MAX_SCATTER_ACTORS /
    MAX_TOTAL_INSTANCES). If the requested radius would blow the budget
    the dressed bubble is clamped and per_tile auto-reduced -- the script
    prints what it did instead of crashing. Worldgen POIs still span the
    full 64 km regardless.

    Args:
      playable_radius_m: half-side of the dressed square zone, in meters.
                         2500m = a 5km x 5km playable area.
      tile_m:            edge of each scatter tile, in meters.
      per_tile:          TargetCount per scatter actor (HISM instances).
      skip_biomes:       skip qr_seed_biome_profiles (already seeded).
      skip_worldgen:     skip the seed-actor placement / Generate call.
    """
    print("\n=== qr_world_dressing.run_full ===")
    world = _editor_world()
    if not world:
        print("[dress] no editor world -- open a map first")
        return

    _wipe_previous_dressing()
    if not skip_biomes:   _seed_biomes()
    if not skip_worldgen:
        _ensure_worldgen_seed()
        _ensure_worldgen_spawner()   # POIs + fauna + caves (full-map, cheap)

    profile_map = _build_biome_profile_map()
    if not profile_map:
        print("[dress] no biome profiles loaded -- run qr_seed_biome_profiles first")
        return
    print("[dress] biome profile map: {} profiles".format(len(profile_map)))

    tile_cm      = max(tile_m, 50.0) * 100.0
    half_tile_cm = tile_cm * 0.5
    radius_cm    = max(playable_radius_m, tile_m) * 100.0

    n_tiles = int(math.ceil(radius_cm * 2.0 / tile_cm))

    # ── Budget enforcement ───────────────────────────────────────
    side_cap = int(math.floor(math.sqrt(MAX_SCATTER_ACTORS)))
    if n_tiles > side_cap:
        print("[dress] WARNING: requested {0}x{0} tiles ({1:.0f} km) exceeds the "
              "{2}x{2} dressing cap.".format(
                  n_tiles, n_tiles * tile_m / 1000.0, side_cap))
        print("[dress] Clamping the DRESSED bubble to {0}x{0} tiles "
              "({1:.1f} km). Worldgen POIs still cover the full map; the "
              "outer area stays bare terrain until streaming lands.".format(
                  side_cap, side_cap * tile_m / 1000.0))
        n_tiles = side_cap

    total = n_tiles * n_tiles * per_tile
    if total > MAX_TOTAL_INSTANCES:
        new_per_tile = max(8, MAX_TOTAL_INSTANCES // (n_tiles * n_tiles))
        print("[dress] WARNING: {0} tiles x {1} = {2} instances exceeds the "
              "{3} budget. Reducing per_tile {1} -> {4}.".format(
                  n_tiles * n_tiles, per_tile, total,
                  MAX_TOTAL_INSTANCES, new_per_tile))
        per_tile = new_per_tile

    base = -n_tiles * 0.5 * tile_cm + half_tile_cm

    placed = 0
    for ix in range(n_tiles):
        for iy in range(n_tiles):
            cx = base + ix * tile_cm
            cy = base + iy * tile_cm
            if _spawn_tile_scatter(cx, cy, half_tile_cm, profile_map, per_tile):
                placed += 1
    print("[dress] tiled {} scatter actors ({} instances each) across "
          "{:.1f} km x {:.1f} km".format(
              placed, per_tile, n_tiles * tile_m / 1000.0,
              n_tiles * tile_m / 1000.0))

    # Hero crashes get their debris arcs, crew remains, and fires.
    decorate_crash_sites()

    print("[dress] DONE -- save the level to keep the dressing.")


def enable_streaming(tile_m=500.0, ring=2, per_tile=350,
                     clear_static=True, skip_biomes=False):
    """Switch dressing from the static origin bubble to the runtime
    AQRDressingStreamer: a (2*ring+1)^2 tile bubble that FOLLOWS the
    player, so the full 64 km map reads dressed everywhere you can
    walk while only ~9k instances are ever alive.

    Args:
      tile_m:       tile edge in meters (matches run_full's tiling).
      ring:         tiles of dressing in every direction (2 -> 5x5).
      per_tile:     HISM placements per tile.
      clear_static: delete the static QR_Dress_Tile_* scatter grid --
                    the streamer replaces it. Sky/terrain/crash decor
                    are left alone.
      skip_biomes:  skip qr_seed_biome_profiles (already seeded).
    """
    print("\n=== qr_world_dressing.enable_streaming ===")
    world = _editor_world()
    if not world:
        print("[dress] no editor world -- open a map first")
        return

    streamer_cls = getattr(unreal, "QRDressingStreamer", None)
    if streamer_cls is None:
        print("[dress] QRDressingStreamer unavailable -- recompile C++ first")
        return

    if not skip_biomes:
        _seed_biomes()
    profile_map = _build_biome_profile_map()
    if not profile_map:
        print("[dress] no biome profiles loaded -- run qr_seed_biome_profiles first")
        return

    # The streamer's tiles resolve biomes through UQRWorldGenSubsystem,
    # whose grid is per-world -- a PIE session starts with an EMPTY one.
    # Auto-generate on BeginPlay closes that: same seed, same world.
    seed = _ensure_worldgen_seed()
    world_seed = 1337
    if seed:
        seed.set_editor_property("auto_generate_on_begin_play", True)
        try:
            world_seed = int(seed.get_editor_property("world_seed"))
        except Exception:
            pass

    if clear_static:
        removed = 0
        for a in _level_actors():
            if not a:
                continue
            try:
                label = a.get_actor_label()
            except Exception:
                continue
            if label and label.startswith(DRESS_LABEL_PREFIX + "Tile_"):
                _destroy_actor(a)
                removed += 1
        if removed:
            print("[dress] removed {} static scatter tiles "
                  "(streamer takes over)".format(removed))

    streamer = _ensure_singleton_actor(streamer_cls, "QR_DressingStreamer")
    if not streamer:
        print("[dress] streamer spawn failed")
        return
    streamer.set_editor_property("tile_size_cm", max(tile_m, 50.0) * 100.0)
    streamer.set_editor_property("ring_radius_tiles", int(ring))
    streamer.set_editor_property("instances_per_tile", int(per_tile))
    streamer.set_editor_property("biome_profile_map", profile_map)
    streamer.set_editor_property("world_seed", world_seed)

    live = (2 * int(ring) + 1) ** 2 * int(per_tile)
    print("[dress] streamer ready: {}x{} tile bubble, {} instances live "
          "worst-case. Save the level, then PIE -- dressing follows the "
          "player.".format(2 * int(ring) + 1, 2 * int(ring) + 1, live))
    return True


def everything():
    """Fresh-checkout button: sky + nav + biomes + terrain + ground
    materials + four biome scatter zones + 8 colonist village. Use
    when opening a blank dev map for the first time and you want it
    populated end-to-end without typing five commands."""
    run()
    _run_sibling("qr_spawn_starter_village.py")


if __name__ == "__main__":
    run()
