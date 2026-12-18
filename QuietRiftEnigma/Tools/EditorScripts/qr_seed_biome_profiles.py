"""
Quiet Rift: Enigma — seed the 14 canonical UQRBiomeProfile data assets.

Aligned with Master GDD §4 Biome Catalog and Visual World Bible v1.5
§3 Biome Visual Table. Each profile is tagged with a DepthBand
(Surface / Mid / Deep / Remnant) so trees + predator pools progress
correctly the further into the Rift the player travels.

Tree progression per GDD Visual World Bible §5 — the real meshes now
ship under /Game/Meshes/Flora/Trees/:
  SM_TRE_GLASSBARK — Surface (Tier 1)
  SM_TRE_SLAGROOT  — Mid     (Tier 2)
  SM_TRE_ASTERBARK — Deep    (Tier 3)  ← premium

Plant meshes ship under /Game/Meshes/Flora/Flora/ (SM_PLT_*). Rocks
have no bespoke QR meshes yet, so Fab rock packs still stand in —
_build_palette silently drops any path that doesn't resolve, so
swapping a rock for a real mesh later is a one-line edit.

PHOTOREAL NATURE PASS (2026-12-11): the palettes and the ground now come
from the flora catalog (Tools/BlenderScripts/qr_flora_catalog.py):
  * Palette = BIOME_PALETTES[profile] (scanned cover, rocks, landforms,
    sapling dressing -- never a harvestable species; SM_NAT_WINDGRASS
    keeps a fixed yaw). Missing catalog weight goes to available legacy
    ground cover and rocks until each profile is fully imported.
  * LandscapeMaterial = the profile's scanned ground (MI_QR_Ground_*,
    qr_ground_materials.py), else the old auto-material.

Already-existing profiles are updated in place (idempotent).

Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_seed_biome_profiles.py').read())
  run()
"""

import os

import unreal


BIOME_DIR = "/Game/QuietRift/Data/Biomes"


# Real QR flora meshes — imported under /Game/Meshes/Flora/.
TRE_GLASSBARK = "/Game/Meshes/Flora/Trees/SM_TRE_GLASSBARK"   # Surface, Tier 1
TRE_SLAGROOT  = "/Game/Meshes/Flora/Trees/SM_TRE_SLAGROOT"    # Mid, Tier 2
TRE_ASTERBARK = "/Game/Meshes/Flora/Trees/SM_TRE_ASTERBARK"   # Deep, Tier 3

PLT_SPIRAL_REED    = "/Game/Meshes/Flora/Flora/SM_PLT_SPIRAL_REED"
PLT_MAWCAP_BLOOM   = "/Game/Meshes/Flora/Flora/SM_PLT_MAWCAP_BLOOM"
PLT_LATTICE_BULB   = "/Game/Meshes/Flora/Flora/SM_PLT_LATTICE_BULB"
PLT_IRONBRINE_CUPS = "/Game/Meshes/Flora/Flora/SM_PLT_IRONBRINE_CUPS"
PLT_CINDER_THORN   = "/Game/Meshes/Flora/Flora/SM_PLT_CINDER_THORN"

# Rocks / ice — no bespoke QR meshes yet; Fab packs stand in.
ROCK_1       = "/Game/Rock_Collection_04/Meshes/Rock_01/StaticMeshes/SM_Rock_01.SM_Rock_01"
ROCK_2       = "/Game/Rock_Collection_04/Meshes/Rock_02/StaticMeshes/SM_Rock_02.SM_Rock_02"
ROCK_3       = "/Game/Rock_Collection_04/Meshes/Rock_03/StaticMeshes/SM_Rock_03.SM_Rock_03"
POLAR_ICE_1  = "/Game/Polar/Meshes/Props/SM_Ground_Glass.SM_Ground_Glass"
POLAR_ROCK_1 = "/Game/Polar/Meshes/Props/SM_Ground_Rocks_01.SM_Ground_Rocks_01"

# Wreckage / construction debris -- sparse scatter in surface biomes
# near player-start sells "crashed colony ship" baseline. From
# Ruined_Modern_Buildings + IndustryPropsPack6 the user already has.
WRECKAGE_1   = "/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_01.SM_Destroyed_Skyscraper_01"
WRECKAGE_2   = "/Game/Ruined_Modern_Buildings/Assets/Meshes/Destroyed_Skyscrapers/SM_Destroyed_Skyscraper_05.SM_Destroyed_Skyscraper_05"
SCRAP_BARREL = "/Game/IndustryPropsPack6/Meshes/SM_Barrel01.SM_Barrel01"
SCRAP_PALLET = "/Game/IndustryPropsPack6/Meshes/SM_Pallet01.SM_Pallet01"
SCRAP_BOX    = "/Game/IndustryPropsPack6/Meshes/SM_Box01.SM_Box01"

# OWD_Plants_Pack (483 assets, 2026-06-11 upload) -- dozens of ground-
# cover plant variants. The suffix is a color code (G / GR / GRY / Y);
# greens go in the wet biomes, yellows in the dry ones. These layer
# UNDER the crystalline QR flora, filling the ground plane so biomes
# don't read as sparse.
OWD_G_1  = "/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_01_2_G.SM_Plant_01_2_G"
OWD_G_2  = "/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_05_3_G.SM_Plant_05_3_G"
OWD_G_3  = "/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_07_3_G.SM_Plant_07_3_G"
OWD_G_4  = "/Game/OWD_Plants_Pack/Plants/Meshes/SM_Plant_02_2_G.SM_Plant_02_2_G"
OWD_Y_1  = "/Game/OWD_Plants_Pack/Plants/Meshes/Variation/SM_Plant_07_7_Y.SM_Plant_07_7_Y"
OWD_GR_1 = "/Game/OWD_Plants_Pack/Plants/Meshes/Variation/SM_Plant_09_1_GR.SM_Plant_09_1_GR"
OWD_GR_2 = "/Game/OWD_Plants_Pack/Plants/Meshes/Variation/SM_Plant_03_4_GR.SM_Plant_03_4_GR"

# Sound + landscape material stand-ins.
AMBIENT_WIND   = "/Game/Free_Sounds_Pack/cue/Ambient_Wind_Loop_1_Cue.Ambient_Wind_Loop_1_Cue"
AMBIENT_BIRDS  = "/Game/Free_Sounds_Pack/cue/Ambient_Birds_Loop_04_Cue.Ambient_Birds_Loop_04_Cue"
LANDSCAPE_AUTO = "/Game/MWLandscapeAutoMaterial/Materials/Landscape/MTL_MWAM_Landscape_IslandExample.MTL_MWAM_Landscape_IslandExample"


# Each biome entry follows GDD §4 Biome Catalog mapping. Palette is
# (asset_path, weight, min_scale, max_scale, z_offset, align_to_surface).
# Missing assets are silently skipped so the script keeps working as
# packs change. Trees follow the depth-band tier; plants are themed to
# the biome (reeds in the open, bloom/cups in the damp, thorn/cups in
# the hot and hostile).
BIOMES = {
    # ── Surface (Tier 1) — starter, readable sightlines ─────────────
    "BP_BasaltShelf": {
        "DisplayName": "Basalt Shelf",
        "Tag":         "Biome.BasaltShelf",
        "Depth":       "Surface",
        "Suggested":   {"target": 350, "spacing": 140.0, "slope": 45.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (TRE_GLASSBARK,    1.5, 0.9, 1.5,   0.0, False),
            (PLT_LATTICE_BULB, 3.0, 0.7, 1.2,   0.0, False),
            (PLT_SPIRAL_REED,  3.0, 0.7, 1.2,   0.0, False),
            (ROCK_1,           2.0, 0.6, 1.4, -10.0, True),
            (ROCK_2,           1.5, 0.7, 1.5, -15.0, True),
            # Per design note 2026-06-11: wreckage stays at the crash
            # POI sites (2 major + ~6 small tool-gated, set in
            # UQRWorldGenSubsystem::PlacePOIs), not in the biome
            # background. Keeps the world looking pretty.
            (OWD_G_1,  4.0, 0.6, 1.1, 0.0, True),
            (OWD_G_4,  4.0, 0.6, 1.1, 0.0, True),
        ],
    },
    "BP_WindPlains": {
        "DisplayName": "Wind Plains",
        "Tag":         "Biome.WindPlains",
        "Depth":       "Surface",
        "Suggested":   {"target": 250, "spacing": 200.0, "slope": 35.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (PLT_SPIRAL_REED, 5.0, 0.6, 1.1,  0.0, False),
            (TRE_GLASSBARK,   0.6, 0.9, 1.4,  0.0, False),  # rare canopy
            (ROCK_1,          0.7, 0.5, 1.0, -5.0, True),
            (OWD_Y_1,  6.0, 0.6, 1.2, 0.0, True),
            (OWD_GR_1, 3.0, 0.6, 1.1, 0.0, True),
        ],
    },
    "BP_MeltlineEdges": {
        "DisplayName": "Meltline Edges",
        "Tag":         "Biome.MeltlineEdges",
        "Depth":       "Surface",
        "Suggested":   {"target": 400, "spacing": 90.0, "slope": 50.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_BIRDS,
        "Palette": [
            (TRE_GLASSBARK,    2.0, 0.9, 1.5,   0.0, False),
            (PLT_LATTICE_BULB, 4.0, 0.7, 1.3,   0.0, False),
            (PLT_MAWCAP_BLOOM, 4.0, 0.7, 1.3,   0.0, False),
            (ROCK_3,           1.0, 0.7, 1.4, -15.0, True),
            (OWD_G_2,  5.0, 0.7, 1.2, 0.0, True),
            (OWD_G_3,  5.0, 0.7, 1.2, 0.0, True),
        ],
    },
    "BP_CraterFloors": {
        "DisplayName": "Crater Floors",
        "Tag":         "Biome.CraterFloors",
        "Depth":       "Surface",
        "Suggested":   {"target": 220, "spacing": 250.0, "slope": 30.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (ROCK_1,           3.0, 0.7, 1.8, -20.0, True),
            (ROCK_2,           3.0, 0.7, 1.8, -20.0, True),
            (PLT_CINDER_THORN, 1.0, 0.6, 1.0,   0.0, False),
        ],
    },

    # ── Mid (Tier 2) — vertical / damp / first hazard signal ────────
    "BP_WetBasins": {
        "DisplayName": "Wet Basins",
        "Tag":         "Biome.WetBasins",
        "Depth":       "Mid",
        "Suggested":   {"target": 500, "spacing": 80.0, "slope": 55.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_BIRDS,
        "Palette": [
            (PLT_MAWCAP_BLOOM,   5.0, 0.7, 1.4,   0.0, False),
            (PLT_IRONBRINE_CUPS, 5.0, 0.7, 1.4,   0.0, False),
            (PLT_LATTICE_BULB,   4.0, 0.7, 1.4,   0.0, False),
            (TRE_SLAGROOT,       2.5, 1.0, 1.7,   0.0, False),
            (ROCK_3,             0.8, 0.6, 1.2, -10.0, True),
            (OWD_G_1,  6.0, 0.7, 1.3, 0.0, True),
            (OWD_G_2,  6.0, 0.7, 1.3, 0.0, True),
        ],
    },
    "BP_ShallowFens": {
        "DisplayName": "Shallow Fens",
        "Tag":         "Biome.ShallowFens",
        "Depth":       "Mid",
        "Suggested":   {"target": 450, "spacing": 90.0, "slope": 45.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_BIRDS,
        "Palette": [
            (PLT_MAWCAP_BLOOM, 5.0, 0.7, 1.3, 0.0, False),
            (PLT_LATTICE_BULB, 5.0, 0.7, 1.3, 0.0, False),
            (TRE_SLAGROOT,     1.0, 1.0, 1.6, 0.0, False),
            (OWD_G_3,  6.0, 0.7, 1.3, 0.0, True),
            (OWD_G_4,  6.0, 0.7, 1.3, 0.0, True),
        ],
    },
    "BP_ThermalCracks": {
        "DisplayName": "Thermal Cracks",
        "Tag":         "Biome.ThermalCracks",
        "Depth":       "Mid",
        "Suggested":   {"target": 200, "spacing": 180.0, "slope": 60.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (TRE_SLAGROOT,       1.5, 0.8, 1.4,   0.0, False),
            (ROCK_1,             3.5, 0.8, 1.6, -10.0, True),
            (ROCK_2,             3.5, 0.8, 1.6, -10.0, True),
            (PLT_IRONBRINE_CUPS, 0.8, 0.6, 1.0,   0.0, False),
        ],
    },
    "BP_GlassDunes": {
        "DisplayName": "Glass Dunes",
        "Tag":         "Biome.GlassDunes",
        "Depth":       "Mid",
        "Suggested":   {"target": 180, "spacing": 220.0, "slope": 40.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (ROCK_1,          4.0, 0.5, 1.6, -25.0, True),
            (ROCK_3,          4.0, 0.5, 1.8, -30.0, True),
            (PLT_SPIRAL_REED, 1.0, 0.5, 0.9,   0.0, False),
            (OWD_Y_1,  3.0, 0.5, 1.0, 0.0, True),
            (OWD_GR_2, 2.0, 0.5, 1.0, 0.0, True),
        ],
    },
    "BP_MossFields": {
        "DisplayName": "Moss Fields",
        "Tag":         "Biome.MossFields",
        "Depth":       "Mid",
        "Suggested":   {"target": 600, "spacing": 70.0, "slope": 35.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_BIRDS,
        "Palette": [
            (PLT_LATTICE_BULB, 6.0, 0.8, 1.3, 0.0, False),
            (PLT_MAWCAP_BLOOM, 6.0, 0.8, 1.3, 0.0, False),
            (PLT_SPIRAL_REED,  5.0, 0.8, 1.3, 0.0, False),
            (TRE_SLAGROOT,     0.5, 1.0, 1.6, 0.0, False),
            (OWD_G_1,  8.0, 0.8, 1.3, 0.0, True),
            (OWD_G_2,  8.0, 0.8, 1.3, 0.0, True),
            (OWD_G_3,  6.0, 0.8, 1.3, 0.0, True),
        ],
    },

    # ── Deep (Tier 3) — premium resources, hostile, vertical ────────
    "BP_MagneticRidges": {
        "DisplayName": "Magnetic Ridges",
        "Tag":         "Biome.MagneticRidges",
        "Depth":       "Deep",
        "Suggested":   {"target": 300, "spacing": 180.0, "slope": 65.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (TRE_ASTERBARK, 2.0, 1.1, 1.7,   0.0, False),
            (ROCK_1,        3.0, 0.7, 1.5, -10.0, True),
            (ROCK_3,        2.5, 0.8, 1.6, -15.0, True),
        ],
    },
    "BP_HighRims": {
        "DisplayName": "High Rims",
        "Tag":         "Biome.HighRims",
        "Depth":       "Deep",
        "Suggested":   {"target": 200, "spacing": 200.0, "slope": 70.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (TRE_ASTERBARK, 1.5, 1.0, 1.6,   0.0, False),
            (ROCK_3,        4.0, 0.8, 1.8, -10.0, True),
            (POLAR_ROCK_1,  2.0, 0.7, 1.4, -10.0, True),
        ],
    },
    "BP_ColdBasins": {
        "DisplayName": "Cold Basins",
        "Tag":         "Biome.ColdBasins",
        "Depth":       "Deep",
        "Suggested":   {"target": 350, "spacing": 160.0, "slope": 50.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (POLAR_ICE_1,   2.0, 0.8, 1.5,   0.0, False),
            (POLAR_ROCK_1,  3.0, 0.7, 1.6, -15.0, True),
            (TRE_ASTERBARK, 1.0, 0.9, 1.4,   0.0, False),
            (ROCK_2,        1.5, 0.7, 1.3, -20.0, True),
        ],
    },
    "BP_CanyonWebs": {
        "DisplayName": "Canyon Webs",
        "Tag":         "Biome.CanyonWebs",
        "Depth":       "Deep",
        "Suggested":   {"target": 280, "spacing": 110.0, "slope": 80.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_BIRDS,
        "Palette": [
            (TRE_ASTERBARK,    2.5, 1.0, 1.6,   0.0, False),
            (ROCK_3,           2.5, 0.8, 1.4, -15.0, True),
            (PLT_CINDER_THORN, 2.0, 0.7, 1.2,   0.0, False),
        ],
    },
    "BP_RidgeShadows": {
        "DisplayName": "Ridge Shadows",
        "Tag":         "Biome.RidgeShadows",
        "Depth":       "Deep",
        "Suggested":   {"target": 320, "spacing": 130.0, "slope": 60.0},
        "Landscape":   LANDSCAPE_AUTO,
        "Ambient":     AMBIENT_WIND,
        "Palette": [
            (TRE_ASTERBARK,    2.0, 1.0, 1.6,   0.0, False),
            (ROCK_1,           2.0, 0.7, 1.4, -10.0, True),
            (PLT_CINDER_THORN, 1.5, 0.7, 1.2,   0.0, False),
        ],
    },
}


def _ensure_dir(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def _make_or_load(name):
    full = "{}/{}".format(BIOME_DIR, name)
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        return unreal.load_asset(full)

    cls = unreal.load_object(None, "/Script/QuietRiftEnigma.QRBiomeProfile")
    if not cls:
        print("[biome] UQRBiomeProfile not loaded — compile C++ first")
        return None

    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(
        asset_name=name,
        package_path=BIOME_DIR,
        asset_class=unreal.QRBiomeProfile,
        factory=factory)


def _dressing_specs(catalog_specs, legacy, exists):
    """Preserve the catalog's mix while only some new meshes are installed.

    In particular, a lone available boulder should not take the weight of
    every missing grass or shrub. Gatherable plants belong to the streamer.
    """
    def allowed(path):
        mesh = path.rsplit("/", 1)[-1].split(".")[0]
        if mesh.startswith(("SM_TRE_", "SM_PLT_")):
            return False
        return not mesh.startswith("SM_FLR_") or mesh.endswith("_SAPLING")

    planned = [s for s in (catalog_specs or ()) if allowed(s[0])]
    present = [s for s in planned if exists(s[0])]
    if planned and len(present) == len(planned):
        return present
    used = {s[0].split(".")[0] for s in present}
    fallback = [s for s in legacy if allowed(s[0]) and s[0].split(".")[0] not in used and exists(s[0])]
    if not present:
        return fallback
    remaining = sum(s[1] for s in planned) - sum(s[1] for s in present)
    total = sum(s[1] for s in fallback)
    if total > 0 and remaining > 0:
        present.extend((path, w * remaining / total, *rest) for path, w, *rest in fallback)
    return present


# ─── Codex art packs (Art/Forest/Shelf01-04) ─────────────────────────
# qr_import_art_packs.run() imports them as /Game/Meshes/{Flora,Rocks}/
# SM_QR_*. Each one is an alternative SHAPE of a catalog cover or rock
# mesh (no new species), so it takes SHARE of that entry's weight in the
# biomes its handoff names, and the biome keeps its mix. When the
# catalog mesh itself is missing the alternates take its whole weight.
# Harvestable looks stay off palettes: Glassbark Mature/Young, Lattice
# Bulb patches and Rustcap habitats are bodies of the harvest actors
# (C++ BodyVariants), and BasaltChip / ForkedStick / ShelfCobble /
# VesicleChip / IronFloat are reserved for pickups.
# Alternate: (bucket, stem, sub_weight, scale range or None, z or None,
# biomes or None = every biome that lists the catalog mesh).
# Shelf04 rocks sit with their contact plane at Z=0 (burial authored),
# so their z is 0 and their scale stays near real size.
_SHELF = ("BP_BasaltShelf", "BP_WindPlains", "BP_RidgeShadows")
# Field05 ground patches (2026-12-18): thin, no hulls (pawns walk through),
# small bounds so the scatter's size-scaled cull drops them early.
_CANOPY = ("BP_BasaltShelf", "BP_MeltlineEdges", "BP_WetBasins", "BP_MossFields", "BP_ShallowFens")
_GLASSBARK = ("BP_BasaltShelf", "BP_MeltlineEdges")
_DAMP = ("BP_MeltlineEdges", "BP_WetBasins", "BP_ShallowFens", "BP_MossFields")
CODEX_ALTERNATES = {
    "SM_NAT_MOSS_DARK":          (0.5, [("Flora", "MossCushionDark", 2.0, None, None, None),
                                        ("Flora", "MossCushion", 1.0, None, None,
                                         ("BP_MossFields", "BP_WetBasins"))]),
    "SM_NAT_MOSS_TEAL":          (0.5, [("Flora", "MossMatTeal", 1.0, None, None, None),
                                        ("Flora", "MossFans", 0.6, (0.85, 1.15), 0.0, _DAMP)]),
    "SM_NAT_AMBER_FUNGUS":       (0.6, [("Flora", "AmberCups", 1.0, None, None, None),
                                        ("Flora", "SporePins", 0.6, (0.85, 1.15), 0.0, None)]),
    "SM_NAT_GLASSBARK_SNAG":     (0.6, [("Flora", "GlassbarkSnag", 1.0, None, None, None)]),
    "SM_NAT_DEADFALL_GLASSBARK": (0.6, [("Flora", "GlassbarkFall", 1.0, None, None, None)]),
    "SM_NAT_LITTER_BRANCHES":    (0.4, [("Flora", "LeafDrift", 1.0, None, None,
                                         ("BP_BasaltShelf", "BP_MeltlineEdges")),
                                        ("Flora", "OpalFall", 1.0, (0.85, 1.2), 0.0, _CANOPY),
                                        ("Flora", "RindScrolls", 0.5, (0.85, 1.15), 0.0, _GLASSBARK)]),
    "SM_NAT_WINDGRASS":          (0.5, [("Flora", "WindTuft", 3.0, None, None, None),
                                        ("Flora", "WindLeeward", 1.0, None, None, None)]),
    "SM_NAT_PEBBLES_BASALT":     (0.5, [("Flora", "PebblePair", 1.0, None, None,
                                         ("BP_CraterFloors", "BP_BasaltShelf", "BP_HighRims")),
                                        ("Rocks", "BasaltScatter", 2.0, (0.9, 1.15), 0.0, None)]),
    "SM_FLR_GLASSBARK_SAPLING":  (0.5, [("Flora", "GlassbarkWhip", 1.0, None, None, None)]),
    "SM_NAT_BOULDER_BASALT":     (0.5, [("Rocks", "ShelfBoulder", 1.0, (0.8, 1.25), 0.0, None)]),
    "SM_NAT_BLOCK_BASALT":       (0.5, [("Rocks", "JointBlock", 1.0, (0.85, 1.15), 0.0, None)]),
    "SM_NAT_BOULDER_IRON":       (0.6, [("Rocks", "OxideBoulder", 1.0, (0.85, 1.2), 0.0, None)]),
    "SM_NAT_SLAB_SINTER":        (0.5, [("Rocks", "SinterLedge", 1.0, (0.85, 1.15), 0.0,
                                         ("BP_ThermalCracks",))]),
    "SM_NAT_BOULDER_GLASS":      (0.5, [("Rocks", "Tachylite", 1.0, (0.85, 1.2), 0.0, None)]),
    "SM_NAT_OUTCROP_STRATA":     (0.5, [("Rocks", "FlowBeds", 1.0, (0.9, 1.1), 0.0, None)]),
    "SM_NAT_SHELF_BASALT":       (0.5, [("Rocks", "RiftShelf", 1.0, (0.9, 1.1), 0.0, _SHELF)]),
    "SM_NAT_CLIFF_BASALT":       (0.5, [("Rocks", "RimCliff", 1.0, (0.9, 1.1), 0.0, None)]),
}
# Extras with no catalog counterpart: (bucket, stem, weight, min, max, z, align).
CODEX_EXTRAS = {
    "BP_GlassDunes":    [("Flora", "PebblePair", 1.0, 0.8, 1.2, 0.0, True)],
    "BP_MeltlineEdges": [("Flora", "CanalRosette", 0.6, 0.8, 1.2, 0.0, False)],
    "BP_WetBasins":     [("Flora", "CanalRosette", 0.6, 0.8, 1.2, 0.0, False),
                         ("Flora", "NurseLog", 0.3, 0.9, 1.1, -3.0, True)],
    "BP_MossFields":    [("Flora", "NurseLog", 0.3, 0.9, 1.1, -3.0, True)],
}
# Built with real grass blades combed toward +X (the prevailing wind).
CODEX_FIXED_YAW = ("SM_QR_WindTuft", "SM_QR_WindLeeward")


def _codex_path(bucket, stem):
    return "/Game/Meshes/{0}/SM_QR_{1}.SM_QR_{1}".format(bucket, stem)


def _mesh_of(path):
    return path.rsplit("/", 1)[-1].split(".")[0]


def _with_codex(specs, profile, exists):
    """specs with Codex's imported alternates sharing their catalog mesh's
    weight, plus this profile's extras. Pure: exists(path) -> bool."""
    out = []
    for spec in specs or ():
        path, w, mn, mx, z, align = spec
        share, alts = CODEX_ALTERNATES.get(_mesh_of(path), (0.0, ()))
        here = [a for a in alts if (a[5] is None or profile in a[5])
                and exists(_codex_path(a[0], a[1]))]
        if not here:
            out.append(spec)
            continue
        if not exists(path):
            share = 1.0
        if share < 1.0:
            out.append((path, w * (1.0 - share), mn, mx, z, align))
        total = sum(a[2] for a in here)
        for bucket, stem, sub, scale, az, _ in here:
            amn, amx = scale if scale else (mn, mx)
            out.append((_codex_path(bucket, stem), w * share * sub / total,
                        amn, amx, z if az is None else az, align))
    for bucket, stem, w, mn, mx, z, align in CODEX_EXTRAS.get(profile, ()):
        p = _codex_path(bucket, stem)
        if exists(p) and all(o[0] != p for o in out):
            out.append((p, w, mn, mx, z, align))
    return out


def _build_palette(specs, fixed_yaw=(), quiet=False):
    out = []
    for path, w, mn, mx, z, align in specs:
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            if not quiet:
                print("[biome]   skip (missing): {}".format(path))
            continue
        mesh_name = path.rsplit("/", 1)[-1].split(".")[0]
        mesh = unreal.load_asset(path)
        if not mesh:
            print("[biome]   skip (failed to load): {}".format(path))
            continue
        e = unreal.QRScatterEntry()
        e.set_editor_property("mesh",               mesh)
        e.set_editor_property("weight",             w)
        e.set_editor_property("min_scale",          mn)
        e.set_editor_property("max_scale",          mx)
        e.set_editor_property("z_offset",           z)
        # Wind-combed meshes (built leaning along +X) keep a fixed yaw.
        e.set_editor_property("random_yaw",         mesh_name not in fixed_yaw)
        e.set_editor_property("align_to_surface",   align)
        out.append(e)
    return out


# ─── Photoreal nature pass: catalog palettes + scanned ground ───────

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


def _load_ground():
    """qr_ground_materials.py namespace (it also loads the flora catalog),
    or None."""
    path = os.path.join(_here(), "qr_ground_materials.py")
    g = {"__name__": "qr_ground_materials", "__file__": path}
    try:
        with open(path, encoding="utf-8") as f:
            exec(compile(f.read(), path, "exec"), g)
        g["catalog"](reload=True)
        return g
    except Exception as e:
        print("[biome] flora catalog / ground script unavailable ({}) -- "
              "legacy palettes".format(e))
        return None


def _catalog_palette(ground, name):
    """(entries, fixed_yaw) from the catalog, or (None, ()) when the
    catalog has no palette for this profile."""
    if ground is None:
        return None, ()
    C = ground["catalog"]()
    if name not in getattr(C, "BIOME_PALETTES", {}):
        return None, ()
    return C.palette_paths(name), tuple(getattr(C, "FIXED_YAW_MESHES", ()))


def _ground_material(ground, name):
    """The profile's scanned ground MI if it has been built."""
    if ground is None:
        return None
    try:
        path = ground["mi_for_profile"](name)
    except Exception:
        return None
    return unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None


_DEPTH_MAP = {
    "Surface": unreal.QRDepthBand.SURFACE,
    "Mid":     unreal.QRDepthBand.MID,
    "Deep":    unreal.QRDepthBand.DEEP,
    "Remnant": unreal.QRDepthBand.REMNANT,
}


def _populate(asset, spec, ground=None, codex=True):
    asset.set_editor_property("display_name",         unreal.Text(spec["DisplayName"]))
    asset.set_editor_property("biome_tag",            unreal.Name(spec["Tag"]))
    asset.set_editor_property("depth_band",           _DEPTH_MAP.get(spec["Depth"], unreal.QRDepthBand.SURFACE))

    sug = spec["Suggested"]
    asset.set_editor_property("suggested_target_count",   sug["target"])
    asset.set_editor_property("suggested_min_spacing",    sug["spacing"])
    asset.set_editor_property("suggested_max_slope_deg",  sug["slope"])

    name = asset.get_name()
    cat_specs, fixed_yaw = _catalog_palette(ground, name)
    exists = unreal.EditorAssetLibrary.does_asset_exist
    if codex and cat_specs:
        cat_specs = _with_codex(cat_specs, name, exists)
    selected = _dressing_specs(cat_specs, spec["Palette"], exists)
    palette = _build_palette(selected, tuple(fixed_yaw) + CODEX_FIXED_YAW)
    if not palette:
        raise RuntimeError("{} has no usable dressing meshes. Keeping its old palette.".format(name))
    catalog_paths = {s[0] for s in (cat_specs or ())}
    source = "catalog {}/{}".format(sum(s[0] in catalog_paths for s in selected), len(catalog_paths))
    n_codex = sum(_mesh_of(s[0]).startswith("SM_QR_") for s in selected)
    if n_codex:
        source += ", {} Codex".format(n_codex)
    asset.set_editor_property("palette", palette)

    ground_mi = _ground_material(ground, name)
    if ground_mi is not None:
        asset.set_editor_property("landscape_material", ground_mi)
    elif spec.get("Landscape") and unreal.EditorAssetLibrary.does_asset_exist(spec["Landscape"]):
        asset.set_editor_property("landscape_material", unreal.load_asset(spec["Landscape"]))
    if spec.get("Ambient") and unreal.EditorAssetLibrary.does_asset_exist(spec["Ambient"]):
        asset.set_editor_property("ambient_loop", unreal.load_asset(spec["Ambient"]))

    print("[biome] {:<24s} depth={:<7s} palette={} entries ({}), ground={}".format(
        asset.get_name(), spec["Depth"], len(palette), source,
        ground_mi.get_name() if ground_mi is not None else "auto-material"))


def run(codex=True):
    """codex=False rebuilds the palettes without Codex's art-pack alternates."""
    _ensure_dir(BIOME_DIR)

    # Existing maps can still reference older profiles. Updating the
    # canonical set must not delete assets or invalidate level references.
    ground = _load_ground()
    failed = []
    for name, spec in BIOMES.items():
        asset = _make_or_load(name)
        if not asset:
            failed.append(name)
            continue
        _populate(asset, spec, ground, codex)
        if unreal.EditorAssetLibrary.save_loaded_asset(asset) is False:
            failed.append(name)
    if failed:
        raise RuntimeError("Could not create or save biome profiles: " + ", ".join(failed))
    print("[biome] done — {} canonical biome profiles".format(len(BIOMES)))


if __name__ == "__main__":
    run()
