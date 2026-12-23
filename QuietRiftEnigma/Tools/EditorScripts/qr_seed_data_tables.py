"""
Quiet Rift: Enigma — seed all gameplay DataTables in one editor pass.

Creates four DataTable assets under /Game/QuietRift/Data/ (the build
catalog under Data/Build/, where the C++ loads it) if they don't
already exist, and populates them with starter content drawn from the
meshes / item definitions / dialogue we already have:

  DT_BuildCatalog   — one row per SM_BLD_* mesh under /Game/Meshes/
                      walls_structures/. Category inferred from the
                      filename token (WALL/FLOOR/ROOF/DOOR/PILLAR/RAMP/
                      STAIRS/FOUNDATION). Material cost defaults by
                      name token (wood -> Glassbark Log, stone -> Cut
                      Stone Block, reinforced -> Plate Panel + Rivet
                      Set) -- placeholder values the designer can tune.

  DT_Recipes        — five sample recipes covering each item category:
                      a food cook-off, a medicine craft, a tool craft,
                      a weapon assemble, a building-piece craft. All
                      reference ingredients that exist among the seeded
                      item definitions.

  DT_NPC_Greetings  — three sample dialogue trees: a friendly survivor,
                      a quest-giver, a vendor stub. Each has 2-4 nodes.

  DT_LootTables     — three loot tables for low / medium / high-tier
                      containers. Each lists 3-5 possible items with
                      drop weights.

Run from the UE Python console:
  exec(open(r'<Project>/Tools/EditorScripts/qr_seed_data_tables.py').read())

Or:
  import qr_seed_data_tables
  qr_seed_data_tables.run()

Idempotent — rows that already exist are kept (so designer edits stick
across re-runs). Pass run(overwrite=True) to nuke existing rows first.
"""

import os
import re
import unreal


# ─── Paths ────────────────────────────────────────────────────────────

DT_ROOT          = "/Game/QuietRift/Data"
# The build catalog lives one folder down: UQRBuildModeComponent loads
# /Game/QuietRift/Data/Build/DT_BuildCatalog. This script used to write
# /Game/QuietRift/Data/DT_BuildCatalog, which nothing reads -- so the
# station / depot / farm-plot rows never reached the build menu.
DT_BUILD_ROOT    = "/Game/QuietRift/Data/Build"
DT_BUILDS_PATH   = "DT_BuildCatalog"
STALE_BUILDS     = "/Game/QuietRift/Data/DT_BuildCatalog"
DT_RECIPES_PATH  = "DT_Recipes"
DT_NPC_PATH      = "DT_NPC_Greetings"
DT_LOOT_PATH     = "DT_LootTables"

BLD_MESH_ROOT    = "/Game/Meshes/walls_structures"
# qr_seed_items.py imports walls_structures/*.fbx into the Building bucket,
# so a wall mesh added after the first content upload only exists there.
# Both folders are scanned; walls_structures wins when a mesh is in both,
# which keeps the rows the table already has.
BLD_MESH_ROOTS   = [BLD_MESH_ROOT, "/Game/Meshes/Building"]


# ─── Helpers ──────────────────────────────────────────────────────────

def _ensure_dir(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)


def _load_or_create_data_table(asset_name, row_struct, package_path=DT_ROOT):
    """Returns an existing DataTable at <package_path>/<name> or creates a
    new one bound to the given USTRUCT."""
    _ensure_dir(package_path)
    full = "{}/{}".format(package_path, asset_name)
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        return unreal.load_asset(full)

    factory = unreal.DataTableFactory()
    factory.struct = row_struct
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(
        asset_name=asset_name,
        package_path=package_path,
        asset_class=unreal.DataTable,
        factory=factory)


def _load_struct(struct_path):
    """Loads a UScriptStruct by /Script/<Module>.<StructName> path.
    Returns None if not found."""
    return unreal.load_object(None, struct_path)


def _fill_table_from_csv(dt, csv_text):
    """UE 5.7 Python has NO per-row mutation API (the add_data_table_row
    this script used to call never existed as a binding -- it threw
    AttributeError on every run). The supported surface is a whole-table
    CSV (re)fill. Replaces the table's contents."""
    try:
        ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(
            dt, csv_text)
    except Exception as e:
        print("[seed-dt]   CSV fill failed: {}".format(e))
        return False
    if not ok:
        print("[seed-dt]   CSV fill reported problems (check Output Log)")
    return bool(ok)


def _fill_rows_minimal(dt, row_ids):
    """Create rows whose fields are all struct defaults (name column
    only; missing CSV columns import as defaults). Net result matches
    what the old per-row path intended."""
    return _fill_table_from_csv(dt, "---\n" + "\n".join(row_ids) + "\n")


# ─── DT_BuildCatalog ──────────────────────────────────────────────────

# Lookup table mapping filename tokens to FQRBuildPieceRow.Category enum
# values. The order matches our header: Wall=0, Floor=1, Roof=2,
# Door=3, Structural=4 (catch-all for ramps, stairs, pillars).
CATEGORY_TOKENS = [
    ("WALL",       "Wall"),  # WALL_DOORWAY is a supporting wall
    ("DOOR",       "Door"),
    ("FLOOR",      "Floor"),
    ("FOUNDATION", "Floor"),
    ("ROOF",       "Roof"),
    ("STAIRS",     "Structural"),
    ("RAMP",       "Structural"),
    ("PILLAR",     "Structural"),
]


def _build_category(mesh_name):
    upper = mesh_name.upper()
    for token, cat in CATEGORY_TOKENS:
        if token in upper:
            return cat
    return "Structural"


# Default cost for an SM_BLD_* mesh piece (the docstring always promised
# this; the rows used to land with an empty MaterialCost, i.e. free in
# survival). Material from the name token, count from the category.
# Wood costs raw logs so a first shelter needs no Sawbench.
def _build_cost(mesh_name, category):
    upper = mesh_name.upper()
    n = {"Wall": 3, "Floor": 2, "Roof": 3, "Door": 2}.get(category, 2)
    if "FOUNDATION" in upper:
        n = 4
    elif "HALF" in upper or "TRIANGLE" in upper or "RIDGE" in upper:
        n = max(1, n - 1)
    if "STONE" in upper:
        return [("MAT_STONE_BLOCK", n)]
    if "REINFORCED" in upper or "STEEL" in upper or "METAL" in upper:
        return [("CMP_PLATE_PANEL", n), ("CMP_RIVET_SET", n)]
    return [("MAT_GLASSBARK_LOG", n)]


def _build_pretty_name(mesh_name):
    # SM_BLD_WALL_WOOD -> "Wall Wood"
    parts = mesh_name.replace("SM_BLD_", "").split("_")
    return " ".join(p.capitalize() for p in parts)


# Gameplay pieces (2026-12-10, audit S4-G1/P6): rows that spawn a C++
# actor (FQRBuildPieceRow.ActorClass) instead of a plain mesh piece. The
# mesh is the ghost preview. The C++ side resolves these three ids even
# without a row (UQRBuildModeComponent::ResolvePieceClass), so saves keep
# working before this table is reseeded; the rows put them in the build
# menu. Build pieces aren't inventory items, so no recipe / tech rows.
GAMEPLAY_PIECES = [
    # (RowId, DisplayName, Category, MeshObjectPath, ActorClassPath)
    ("BLD_STORAGE_DEPOT", "Storage Depot", "Structural",
     "/Game/Meshes/stations/SM_ST_DEPOT.SM_ST_DEPOT",
     "/Script/QuietRiftEnigma.QRDepotActor"),
    ("BLD_FARM_PLOT", "Farm Plot", "Structural",
     "/Game/ScifiJungle/Models/Nature/Soil/SM_Soil_Flat2.SM_Soil_Flat2",
     "/Script/QuietRiftEnigma.QRFarmPlotActor"),
    ("PLACE_EMERGENCY_WEAPON_RACK", "Emergency Weapon Rack", "Structural",
     "/Game/Meshes/stations/SM_ST_ARMORY_BENCH.SM_ST_ARMORY_BENCH",
     "/Script/QuietRiftEnigma.QRArmoryRackActor"),
]


# Crafting stations (2026-12-10, audit slice 6 S6-2): each row spawns an
# AQRCraftingBench; the C++ side (AQRCraftingBench::GetStationSpecs)
# stamps the station tag + mesh from the piece id, so this list MUST
# mirror those specs. RequiredTechNodeId gates placement on research.
# Costs are gatherable for T0 stations, crafted components later.
STATION_MESH = "/Game/Meshes/stations/{0}.{0}"
STATION_PIECES = [
    # (RowId, DisplayName, Mesh, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("BLD_STATION_CAMP_WORKBENCH", "Camp Workbench", "SM_ST_CAMP_WORKBENCH", "RS_CAMP_T0",
     [("MAT_GLASSBARK_LOG", 4), ("MAT_FIBER_BUNDLE", 2), ("MAT_STONE_CHUNK", 2)]),
    ("BLD_STATION_SAWBENCH", "Sawbench", "SM_ST_SAWBENCH", "RS_WOODWORK_T0",
     [("MAT_GLASSBARK_LOG", 6), ("MAT_STONE_CHUNK", 2), ("MAT_FIBER_BUNDLE", 2)]),
    ("BLD_STATION_COOKFIRE", "Cookfire", "SM_ST_COOKFIRE", "RS_COOKING_T0",
     [("MAT_STONE_CHUNK", 6), ("MAT_BRANCH", 4)]),
    ("BLD_STATION_ANVIL_FORGE", "Anvil Forge", "SM_ST_ANVIL_FORGE", "RS_METALWORK_T0",
     [("MAT_STONE_CHUNK", 10), ("MAT_SCRAP_METAL", 6), ("MAT_CLAY_BINDING", 4)]),
    ("BLD_STATION_KILN_FURNACE", "Kiln Furnace", "SM_ST_KILN_FURNACE", "RS_CERAMICS_T0",
     [("MAT_STONE_CHUNK", 12), ("MAT_CLAY_BINDING", 6)]),
    ("BLD_STATION_KILN_OVEN", "Kiln Oven", "SM_ST_KILN_OVEN", "RS_CERAMICS_T0",
     [("MAT_STONE_CHUNK", 8), ("MAT_CLAY_BINDING", 4)]),
    ("BLD_STATION_GRINDER", "Grinder", "SM_ST_GRINDER", "RS_FINISHING_T0",
     [("MAT_STONE_CHUNK", 6), ("MAT_GLASSBARK_LOG", 3), ("MAT_SCRAP_METAL", 2)]),
    ("BLD_STATION_CHEM_BENCH", "Chem Bench", "SM_ST_CHEM_BENCH", "RS_CHEMISTRY_T0",
     [("MAT_GLASSBARK_LOG", 4), ("MAT_SCRAP_METAL", 4), ("MAT_RESIN_BLOCK", 2)]),
    ("BLD_STATION_ARMORY_BENCH", "Armory Bench", "SM_ST_ARMORY_BENCH", "RS_ARMORY_T0",
     [("MAT_GLASSBARK_LOG", 4), ("MAT_SCRAP_METAL", 8), ("CMP_FASTENER_SET", 2)]),
    ("BLD_STATION_MACHINE_BENCH", "Machine Bench", "SM_ST_MACHINE_BENCH", "RS_MACHINING_T1",
     [("MAT_SCRAP_METAL", 12), ("CMP_FASTENER_SET", 4), ("CMP_PLATE_PANEL", 2)]),
    ("BLD_STATION_ELECTRONICS_BENCH", "Electronics Bench", "SM_ST_ELECTRONICS_BENCH", "RS_ELECTRONICS_T1",
     [("MAT_SCRAP_METAL", 6), ("CMP_WIRE_COIL", 2), ("CMP_FASTENER_SET", 2)]),
    # Costs of the next two are the design's (Field Manual Table 10). The chem
    # bench and the machine bench stand in for their meshes. The printer also
    # wants a stabilizer bolted in before it runs (QRPowerRules.h). It took the
    # place of the Remnant Lathe, which only old saves still hold.
    ("BLD_STATION_POLYMER_VAT", "Polymer Vat", "SM_ST_CHEM_BENCH", "RS_POLYMERS_T0",
     [("CMP_PLATE_PANEL", 2), ("MAT_POLYMER_SHEET", 4), ("CMP_SEALANT_TUBE", 2), ("CMP_VALVE_CORE", 1)]),
    ("BLD_STATION_REMNANT_PRINTER", "Remnant Printer", "SM_ST_MACHINE_BENCH", "RS_REMNANT_SYSTEMS_FAB_T4",
     [("MAT_BLACKGLASS_PLATE", 6), ("CMP_CAPACITOR_BANK", 3), ("TEC_DATA_CORE", 2), ("CMP_HEATSINK_BLOCK", 2)]),
    # Opens the research widget instead of crafting (S6-8).
    ("BLD_STATION_RESEARCH_BENCH", "Research Bench", "SM_ST_ELECTRONICS_BENCH", "RS_CAMP_T0",
     [("MAT_GLASSBARK_LOG", 4), ("MAT_STONE_CHUNK", 2), ("MAT_SCRAP_METAL", 2)]),
]
STATION_CLASS = "/Script/QuietRiftEnigma.QRCraftingBench"

# Electric power (2026-12-22): each row spawns an AQRPowerPiece. Ids and
# numbers are GDD Buildables 8.3 / 8.4; the C++ side
# (AQRPowerPiece::Plans, QRPowerPiece.cpp) carries the same costs and
# gates for a project whose build table has not been seeded again, so
# this list MUST mirror it (Tools/Tests/test_progression.py compares
# them). The meshes are stand-ins already in Content; the real ones are
# listed in Audits/2026-12-22/09_power_micro_research.md.
# The first four cost forge, kiln and sawbench parts only: power must
# never need a powered bench first.
POWER_CLASS = "/Script/QuietRiftEnigma.QRPowerPiece"
POWER_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("PL_FUEL_GEN_T1", "Fuel Generator", "/Game/Meshes/stations/SM_ST_KILN_OVEN.SM_ST_KILN_OVEN", "TN_POWER_T2",
     [("MAT_SCRAP_METAL", 8), ("MAT_MAGNET_INGOT", 2), ("MAT_SUNWIRE_INGOT", 2), ("CMP_FASTENER_SET", 4)]),
    ("PL_POWER_RELAY_T0", "Power Relay", "/Game/Meshes/Building/SM_BLD_PILLAR.SM_BLD_PILLAR", "TN_POWER_T2",
     [("MAT_GLASSBARK_PLANK", 2), ("MAT_SUNWIRE_INGOT", 1)]),
    ("PL_FLOODLIGHT_POST_T1", "Floodlight Post", "/Game/DeepWaterStation/Meshes/SM_Lamp01.SM_Lamp01", "TN_POWER_T2",
     [("MAT_GLASSBARK_PLANK", 2), ("MAT_SCRAP_METAL", 2), ("MAT_GLASS_SHEET", 1), ("MAT_SUNWIRE_INGOT", 1)]),
    ("PL_WIND_SPIRE_T1", "Wind Spire", "/Game/Meshes/Building/SM_BLD_PILLAR.SM_BLD_PILLAR", "TN_POWER_T2",
     [("MAT_GLASSBARK_LOG", 4), ("MAT_SCRAP_METAL", 6), ("MAT_MAGNET_INGOT", 2), ("MAT_SUNWIRE_INGOT", 2)]),
    ("PL_SOLAR_ARRAY_T1", "Solar Array", "/Game/Meshes/Building/SM_BLD_ROOF_PITCHED.SM_BLD_ROOF_PITCHED", "TN_POWER_T2",
     [("MAT_GLASS_SHEET", 4), ("MAT_SUNWIRE_INGOT", 4), ("MAT_SCRAP_METAL", 4), ("CMP_CAPACITOR_BANK", 1)]),
    ("PL_BATTERY_BANK_T1", "Battery Bank", "/Game/Meshes/stations/SM_ST_DEPOT.SM_ST_DEPOT", "TN_POWER_T2",
     [("CON_BATTERY_CELL", 4), ("MAT_SCRAP_METAL", 4), ("MAT_SUNWIRE_INGOT", 2)]),
    ("PL_HEATER_MODULE_T1", "Heater Module", "/Game/Meshes/stations/SM_ST_GRINDER.SM_ST_GRINDER", "TN_POWER_T2",
     [("MAT_SCRAP_METAL", 4), ("MAT_SUNWIRE_INGOT", 2), ("CMP_FUSE_PACK", 1)]),
    ("PL_BEACON_ARRAY", "Beacon Array", "/Game/Meshes/Building/SM_BLD_PILLAR.SM_BLD_PILLAR", "TN_COMMS_T3",
     [("MAT_SCRAP_METAL", 12), ("CMP_PLATE_PANEL", 4), ("CMP_WIRE_COIL", 4), ("CMP_CAPACITOR_BANK", 4),
      ("CMP_CIRCUIT_BOARD", 2), ("MAT_SUNWIRE_INGOT", 4)]),
]


# The map board (2026-12-22). AQRCartographyBoard::Plan carries the same
# row for a table that has not been seeded again; test_progression.py
# compares the two. The actor builds its own look, the cube is a
# placeholder the table needs (ART_NEEDED.md).
BOARD_CLASS = "/Script/QuietRiftEnigma.QRCartographyBoard"
BOARD_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("PLACE_CARTOGRAPHY_BOARD", "Map Board", "/Engine/BasicShapes/Cube.Cube", "TN_CARTOGRAPHY_T1",
     [("MAT_GLASSBARK_PLANK", 4), ("CMP_CLOTH_BOLT", 1), ("MAT_BINDING_ROPE", 2)]),
]


# The wash stand with a mirror (2026-12-23): where the look can be changed after
# the start. AQRWashStand::Plan carries the same row; test_progression.py
# compares the two. The actor builds its own look (ART_NEEDED.md).
WASH_CLASS = "/Script/QuietRiftEnigma.QRWashStand"
WASH_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("BLD_WASH_STAND", "Wash Stand", "/Engine/BasicShapes/Cube.Cube", "TN_BASIC_TOOLING",
     [("MAT_GLASSBARK_PLANK", 3), ("MAT_SCRAP_METAL", 1), ("MAT_BINDING_ROPE", 1)]),
]


# The escape craft (MQ_025, 2026-12-22). AQREscapeCraft::Plan carries the same
# row for a table that has not been seeded again; test_progression.py compares
# the two. The three ship parts are fitted by hand afterwards, so they are not
# in the cost. The actor builds its own look (ART_NEEDED.md).
CRAFT_CLASS = "/Script/QuietRiftEnigma.QREscapeCraft"
CRAFT_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("BLD_ESCAPE_CRAFT", "Escape Craft", "/Engine/BasicShapes/Cube.Cube", "TN_FLIGHT_T3",
     [("MAT_SCRAP_METAL", 40), ("CMP_PLATE_PANEL", 16), ("CMP_FASTENER_SET", 10), ("MAT_POLYMER_SHEET", 8),
      ("CMP_WIRE_COIL", 10), ("CMP_CIRCUIT_BOARD", 6), ("CMP_CAPACITOR_BANK", 4), ("MAT_SUNWIRE_INGOT", 6)]),
]


# The food stores (food safety pass, 2026-12-22): a drying rack, a sealed crate,
# a cold store and a seed vault. AQRFoodStore::Plans carries the same rows for a table that
# has not been seeded again; test_progression.py compares the two. Numbers:
# QRFoodStoreRules.h. The actor builds its own look (ART_NEEDED.md).
FOOD_CLASS = "/Script/QuietRiftEnigma.QRFoodStore"
FOOD_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("PL_DRYING_RACK_T0", "Drying Rack", "/Engine/BasicShapes/Cube.Cube", "TN_FOOD_BASICS",
     [("MAT_BRANCH", 8), ("MAT_BINDING_ROPE", 2)]),
    ("PL_SEALED_CRATE_T0", "Sealed Food Crate", "/Engine/BasicShapes/Cube.Cube", "TN_AGRICULTURE_T1",
     [("MAT_GLASSBARK_PLANK", 6), ("MAT_SMOKEBARK_RESIN", 2), ("CMP_CLOTH_BOLT", 1)]),
    ("PL_COLD_STORE_T1", "Cold Store", "/Engine/BasicShapes/Cube.Cube", "TN_POWER_T2",
     [("MAT_SCRAP_METAL", 6), ("CMP_PLATE_PANEL", 4), ("MAT_POLYMER_SHEET", 4), ("CMP_WIRE_COIL", 2),
      ("CMP_CIRCUIT_BOARD", 1), ("CMP_FASTENER_SET", 2)]),
    ("PL_SEED_VAULT_T1", "Seed Vault", "/Engine/BasicShapes/Cube.Cube", "TN_AGRICULTURE_T1",
     [("MAT_SCRAP_METAL", 6), ("CMP_PLATE_PANEL", 4), ("MAT_SMOKEBARK_RESIN", 2), ("CMP_FASTENER_SET", 1)]),
]


# Places to defend from (base defence, 2026-12-22): a watch post, a safe room, a
# rally point and an ammunition locker. AQRDefencePiece::Plans carries the same
# rows for a table that has not been seeded again; test_progression.py compares
# the two. Numbers: QRDefenceRules.h. The actor builds its own look
# (ART_NEEDED.md).
# Pens and what stands beside them: AQRPenPiece::Plans, compared by
# Tools/Tests/test_progression.py.
# Water, health and company (AQRCampPiece::Plans, the C++ side wins).
CAMP_CLASS = "/Script/QuietRiftEnigma.QRCampPiece"
CAMP_PIECES = [
    ("BLD_WATER_CASK", "Water Cask", "/Game/WoodenProps/StaticMeshes/SingleParts/Barrel1.Barrel1", "RS_CAMP_T0",
     [("MAT_GLASSBARK_PLANK", 8), ("MAT_BINDING_ROPE", 2)]),
    ("BLD_RAIN_CATCHER", "Rain Catcher", "/Game/WoodenProps/StaticMeshes/SingleParts/Barrel1.Barrel1", "RS_CAMP_T0",
     [("MAT_BRANCH", 4), ("MAT_FIBER_BUNDLE", 6), ("MAT_GLASSBARK_PLANK", 2), ("MAT_BINDING_ROPE", 1)]),
    ("BLD_LATRINE", "Latrine", "/Game/Meshes/walls_structures/SM_BLD_WALL_WOOD.SM_BLD_WALL_WOOD", "RS_CAMP_T0",
     [("MAT_GLASSBARK_PLANK", 6), ("MAT_BRANCH", 4), ("MAT_BINDING_ROPE", 1)]),
    ("BLD_SICKBED", "Sickbed", "/Game/WinterTown/Meshes/FurnitureMeshes/SM_Bed01.SM_Bed01", "RS_CAMP_T0",
     [("MAT_GLASSBARK_PLANK", 4), ("MAT_FIBER_BUNDLE", 4), ("MAT_BINDING_ROPE", 1)]),
    ("BLD_MESS_TABLE", "Mess Table", "/Game/WinterTown/Meshes/FurnitureMeshes/SM_Table01.SM_Table01", "RS_WOODWORK_T0",
     [("MAT_GLASSBARK_PLANK", 8), ("MAT_GLASSBARK_LOG", 1)]),
    ("BLD_MEMORIAL", "Memorial", "/Game/Meshes/walls_structures/SM_BLD_PILLAR.SM_BLD_PILLAR", "RS_CAMP_T0",
     [("MAT_STONE_CHUNK", 8), ("MAT_GLASSBARK_PLANK", 1), ("MAT_BRANCH", 2)]),
]

PEN_CLASS = "/Script/QuietRiftEnigma.QRPenPiece"
PEN_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("PL_CORRAL_T1", "Corral", "/Game/WoodenProps/StaticMeshes/SingleParts/Beam1.Beam1", "TN_HUSBANDRY_T1",
     [("MAT_GLASSBARK_LOG", 8), ("MAT_GLASSBARK_PLANK", 16), ("MAT_BINDING_ROPE", 4)]),
    ("PL_CHUTE_GATE_T1", "Chute gate", "/Game/WoodenProps/StaticMeshes/SingleParts/Beam1.Beam1", "TN_HUSBANDRY_T1",
     [("MAT_GLASSBARK_LOG", 4), ("MAT_GLASSBARK_PLANK", 8), ("MAT_BINDING_ROPE", 2)]),
    ("PL_FEED_TROUGH_T1", "Feed trough", "/Game/Meshes/walls_structures/SM_BLD_FLOOR_WOOD.SM_BLD_FLOOR_WOOD", "TN_HUSBANDRY_T1",
     [("MAT_GLASSBARK_PLANK", 5), ("CMP_FASTENER_SET", 1)]),
    ("PL_WATERER_T1", "Waterer", "/Game/WoodenProps/StaticMeshes/SingleParts/Barrel1.Barrel1", "TN_HUSBANDRY_T1",
     [("MAT_GLASSBARK_PLANK", 5), ("MAT_SCRAP_METAL", 2), ("CMP_FASTENER_SET", 1)]),
    ("PL_SANITATION_PIT_T1", "Sanitation pit", "/Game/Meshes/walls_structures/SM_BLD_FLOOR_WOOD.SM_BLD_FLOOR_WOOD", "TN_HUSBANDRY_T1",
     [("MAT_STONE_BLOCK", 6), ("MAT_GLASSBARK_PLANK", 4)]),
    ("PL_STABLE_T1", "Stable", "/Game/Meshes/walls_structures/SM_BLD_ROOF_FLAT.SM_BLD_ROOF_FLAT", "TN_HUSBANDRY_T2",
     [("MAT_GLASSBARK_LOG", 14), ("MAT_GLASSBARK_PLANK", 28), ("CMP_FASTENER_SET", 4)]),
    ("PL_QUARANTINE_PEN_T1", "Quarantine pen", "/Game/Meshes/walls_structures/SM_BLD_WALL_WOOD.SM_BLD_WALL_WOOD", "TN_HUSBANDRY_T2",
     [("MAT_GLASSBARK_LOG", 6), ("MAT_GLASSBARK_PLANK", 14), ("CMP_FASTENER_SET", 2)]),
]

DEFENCE_CLASS = "/Script/QuietRiftEnigma.QRDefencePiece"
DEFENCE_PIECES = [
    # (RowId, DisplayName, MeshObjectPath, RequiredTechNodeId, [(ItemId, Qty), ...])
    ("BLD_WATCH_POST", "Watch Post", "/Engine/BasicShapes/Cube.Cube", "RS_WOODWORK_T0",
     [("MAT_GLASSBARK_LOG", 8), ("MAT_GLASSBARK_PLANK", 6), ("MAT_BINDING_ROPE", 2)]),
    ("BLD_SAFE_ROOM", "Safe Room", "/Engine/BasicShapes/Cube.Cube", "RS_METALWORK_T0",
     [("MAT_STONE_BLOCK", 12), ("MAT_GLASSBARK_LOG", 6), ("MAT_SCRAP_METAL", 6)]),
    ("BLD_RALLY_POINT", "Rally Point", "/Engine/BasicShapes/Cube.Cube", "RS_CAMP_T0",
     [("MAT_BRANCH", 4), ("MAT_FIBER_BUNDLE", 6), ("MAT_GLASSBARK_LOG", 2)]),
    ("PLACE_AMMUNITION_LOCKER", "Ammunition Locker", "/Engine/BasicShapes/Cube.Cube", "RS_ARMORY_T0",
     [("MAT_SCRAP_METAL", 6), ("MAT_GLASSBARK_PLANK", 2), ("CMP_FASTENER_SET", 1)]),
    ("BLD_GUN_NEST", "Gun Nest", "/Engine/BasicShapes/Cube.Cube", "RS_FIREARMS_T2",
     [("MAT_FIBER_BUNDLE", 12), ("MAT_GLASSBARK_LOG", 4), ("MAT_STONE_BLOCK", 6),
      ("CMP_RECEIVER_FRAME", 1), ("CMP_BARREL_ASSEMBLY", 1), ("CMP_BOLT_GROUP", 1)]),
    ("PL_SENTRY_TURRET_T4", "Sentry Turret", "/Engine/BasicShapes/Cube.Cube", "TN_SENTRY_T4",
     [("CMP_PLATE_PANEL", 6), ("CMP_RECEIVER_FRAME", 1), ("CMP_BARREL_ASSEMBLY", 1),
      ("CMP_GEAR_SET", 2), ("CMP_BEARING_SET", 2), ("CMP_CIRCUIT_BOARD", 2), ("CMP_OPTIC_LENS", 1)]),
]
# The gate is a cabin frame piece (AQRFramePiece::Plans has the same row), so
# it needs no class. It wears the planked door until it has its own model.
GATE_PIECES = [
    ("BLD_GATE_TIMBER", "Timber Gate", "/Game/Meshes/walls_structures/SM_BLD_DOOR_WOOD.SM_BLD_DOOR_WOOD",
     "RS_WOODWORK_T0", [("MAT_BINDING_ROPE", 2), ("MAT_GLASSBARK_LOG", 5)]),
    # The way up, and the better materials (2026-12-23). A better piece takes the
    # place of a weaker one where it stands. Old shapes in another material.
    ("BLD_STAIRS", "Stairs", "/Game/Meshes/walls_structures/SM_BLD_STAIRS.SM_BLD_STAIRS", "", [("MAT_GLASSBARK_LOG", 5)]),
    ("BLD_LADDER", "Ladder", "/Game/WinterTown/Meshes/SM_Ladder01.SM_Ladder01", "TN_PRIM_CORDAGE",
     [("MAT_BRANCH", 6), ("MAT_BINDING_ROPE", 2)]),
    ("BLD_WALL_STEEL", "Steel wall", "/Game/Meshes/walls_structures/SM_BLD_WALL_WOOD.SM_BLD_WALL_WOOD", "TN_METALWORK_T1",
     [("CMP_PLATE_PANEL", 4), ("CMP_RIVET_SET", 3)]),
    ("BLD_WALL_WINDOW_STEEL", "Steel window wall", "/Game/Meshes/walls_structures/SM_BLD_WALL_WINDOW.SM_BLD_WALL_WINDOW",
     "TN_METALWORK_T1", [("CMP_PLATE_PANEL", 4), ("CMP_RIVET_SET", 3)]),
    ("BLD_DOOR_STEEL", "Steel door", "/Game/Meshes/walls_structures/SM_BLD_DOOR_REINFORCED.SM_BLD_DOOR_REINFORCED",
     "TN_METALWORK_T1", [("CMP_PLATE_PANEL", 4), ("CMP_RIVET_SET", 3)]),
    ("BLD_GATE_STEEL", "Steel gate", "/Game/Meshes/walls_structures/SM_BLD_DOOR_WOOD.SM_BLD_DOOR_WOOD", "TN_METALWORK_T1",
     [("CMP_PLATE_PANEL", 6), ("CMP_RIVET_SET", 4)]),
    ("BLD_WALL_COMPOSITE", "Composite wall", "/Game/Meshes/walls_structures/SM_BLD_WALL_STONE.SM_BLD_WALL_STONE", "TN_METALWORK_T2",
     [("CMP_PLATE_PANEL", 3), ("CMP_RIVET_SET", 4), ("MAT_CERAMIC_PLATE", 4), ("MAT_POLYMER_SHEET", 3)]),
    ("BLD_WALL_HALF_STONE", "Stone half wall", "/Game/Meshes/walls_structures/SM_BLD_WALL_HALF.SM_BLD_WALL_HALF", "",
     [("MAT_STONE_BLOCK", 2)]),
]


def _cost_cell(costs):
    return "(" + ",".join("(ItemId={},Quantity={})".format(i, q) for i, q in costs) + ")"


def _asset_class_name(asset_data):
    """Short class name of an AssetData on 5.1+ (asset_class_path) or older."""
    try:
        return str(asset_data.asset_class_path.asset_name)
    except Exception:
        return str(getattr(asset_data, "asset_class", ""))


def seed_build_catalog(overwrite=False):
    """(Re)generate DT_BuildCatalog from the SM_BLD_* meshes on disk.

    Every row is derived from a mesh, so the table is rebuilt in full
    through the CSV fill API whenever new meshes appear (or on
    overwrite=True). NOTE: a rebuild resets hand-edited MaterialCost /
    RequiredTechNodeId cells to defaults -- the script prints a warning
    when that happens."""
    struct = _load_struct("/Script/QuietRiftEnigma.QRBuildPieceRow")
    if not struct:
        print("[seed-dt] FQRBuildPieceRow not found — skipping build catalog")
        return 0

    dt = _load_or_create_data_table(DT_BUILDS_PATH, struct, DT_BUILD_ROOT)
    if not dt:
        print("[seed-dt] failed to create DT_BuildCatalog")
        return 0
    if unreal.EditorAssetLibrary.does_asset_exist(STALE_BUILDS):
        print("[seed-dt] note: {} is an old copy the game never loads -- "
              "safe to delete".format(STALE_BUILDS))

    ar = unreal.AssetRegistryHelpers.get_asset_registry()
    ar.scan_paths_synchronous(BLD_MESH_ROOTS, True)

    rows = []
    seen = set()
    for root in BLD_MESH_ROOTS:
        # No class filter in the query: ARFilter.class_names is the pre-5.1
        # short-name field, and whether 5.7 still honours it could not be
        # checked offline. The class is tested on each result instead.
        f = unreal.ARFilter(package_paths=[root], recursive_paths=True)
        for ad in ar.get_assets(f):
            if _asset_class_name(ad) != "StaticMesh": continue
            name = str(ad.asset_name)
            if not name.startswith("SM_BLD_"): continue
            if "_LOD" in name: continue
            if name in seen: continue
            seen.add(name)
            row_id   = name.replace("SM_BLD_", "BLD_")
            if row_id in {g[0] for g in GATE_PIECES}: continue   # has its own price below
            category = _build_category(name)
            pretty   = _build_pretty_name(name)
            obj_path = "{}.{}".format(ad.package_name, ad.asset_name)
            rows.append((row_id, pretty, category, obj_path))

    if not rows:
        print("[seed-dt] no SM_BLD_* meshes under {} — import them first "
              "(qr_seed_items); seeding the gameplay pieces only".format(BLD_MESH_ROOT))

    existing = {str(n) for n in dt.get_row_names()}
    wanted = ({r[0] for r in rows} | {g[0] for g in GAMEPLAY_PIECES}
              | {st[0] for st in STATION_PIECES} | {p[0] for p in POWER_PIECES}
              | {b[0] for b in BOARD_PIECES} | {c[0] for c in CRAFT_PIECES}
              | {w[0] for w in WASH_PIECES}
              | {f[0] for f in FOOD_PIECES} | {d[0] for d in DEFENCE_PIECES}
              | {g[0] for g in GATE_PIECES} | {p[0] for p in PEN_PIECES} | {p[0] for p in CAMP_PIECES})
    if not overwrite and wanted.issubset(existing):
        print("[seed-dt] DT_BuildCatalog : all {} piece rows present — "
              "skipped (run(overwrite=True) to rebuild)".format(len(wanted)))
        return 0
    if existing:
        print("[seed-dt] DT_BuildCatalog : rebuilding {} rows (hand-edited "
              "costs/tech gates reset to defaults)".format(len(wanted)))

    lines = ["---,DisplayName,Category,Mesh,MaterialCost,RequiredTechNodeId,ActorClass"]
    for row_id, pretty, category, obj_path in sorted(rows):
        mesh_name = obj_path.rsplit(".", 1)[-1]
        lines.append('{},"{}",{},"{}","{}",,'.format(
            row_id, pretty, category, obj_path,
            _cost_cell(_build_cost(mesh_name, category))))
    for row_id, pretty, category, obj_path, cls_path in GAMEPLAY_PIECES:
        lines.append('{},"{}",{},"{}",,,"{}"'.format(
            row_id, pretty, category, obj_path, cls_path))
    for row_id, pretty, mesh, node, costs in STATION_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, STATION_MESH.format(mesh), _cost_cell(costs),
            node, STATION_CLASS))
    for row_id, pretty, obj_path, node, costs in POWER_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, POWER_CLASS))
    for row_id, pretty, obj_path, node, costs in BOARD_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, BOARD_CLASS))
    for row_id, pretty, obj_path, node, costs in WASH_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, WASH_CLASS))
    for row_id, pretty, obj_path, node, costs in CRAFT_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, CRAFT_CLASS))
    for row_id, pretty, obj_path, node, costs in FOOD_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, FOOD_CLASS))
    for row_id, pretty, obj_path, node, costs in DEFENCE_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, DEFENCE_CLASS))
    for row_id, pretty, obj_path, node, costs in PEN_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, PEN_CLASS))
    for row_id, pretty, obj_path, node, costs in CAMP_PIECES:
        lines.append('{},"{}",Structural,"{}","{}",{},"{}"'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node, CAMP_CLASS))
    for row_id, pretty, obj_path, node, costs in GATE_PIECES:
        lines.append('{},"{}",Door,"{}","{}",{},'.format(
            row_id, pretty, obj_path, _cost_cell(costs), node))
    if not _fill_table_from_csv(dt, "\n".join(lines) + "\n"):
        return 0

    unreal.EditorAssetLibrary.save_loaded_asset(dt)
    total = (len(rows) + len(GAMEPLAY_PIECES) + len(STATION_PIECES)
             + len(POWER_PIECES) + len(BOARD_PIECES) + len(WASH_PIECES) + len(CRAFT_PIECES)
             + len(FOOD_PIECES) + len(DEFENCE_PIECES) + len(GATE_PIECES) + len(PEN_PIECES) + len(CAMP_PIECES))
    print("[seed-dt] DT_BuildCatalog : {} rows ({} gameplay pieces, {} "
          "stations)".format(total, len(GAMEPLAY_PIECES), len(STATION_PIECES)))
    return total


# ─── DT_Recipes ───────────────────────────────────────────────────────

SAMPLE_RECIPES = [
    # (RowId, DisplayName, OutputItemId, OutputQty, CraftSeconds, Ing1, Ing1Qty)
    ("RCP_COOKED_MEAT",        "Cooked Meat",              "FOD_COOKED_MEAT",       1, 10.0, "FOD_RAW_MEAT",     1),
    ("RCP_PAINKILLERS",        "Painkillers",              "MED_PAINKILLERS",       4, 30.0, "RAW_HERB_BITTER",  3),
    ("RCP_KNIFE_BLADE",        "Knife Blade",              "TOL_KNIFE",             1, 60.0, "RAW_METAL_SCRAP",  2),
    ("RCP_PISTOL_ASSEMBLY",    "Service Pistol Assembly",  "WPN_SERVICE_PISTOL",    1, 240.0,"RAW_METAL_INGOT",  4),
    ("RCP_WOOD_WALL",          "Wood Wall (piece)",        "BLD_WALL_WOOD",         1, 20.0, "RAW_WOOD_PLANK",   4),
]


def seed_recipes(overwrite=False):
    struct = _load_struct("/Script/QRCraftingResearch.QRRecipeTableRow")
    if not struct:
        print("[seed-dt] FQRRecipeTableRow not found — skipping recipes")
        return 0

    dt = _load_or_create_data_table(DT_RECIPES_PATH, struct)
    if not dt:
        print("[seed-dt] failed to create DT_Recipes")
        return 0

    # DT_Recipes' REAL content is the 100+ row DT_Recipes.csv imported by
    # qr_import_datatables -- never overwrite a populated table with the
    # 5 bootstrap samples (a CSV fill replaces the whole table).
    existing = list(dt.get_row_names())
    if existing:
        print("[seed-dt] DT_Recipes : {} rows present (managed by "
              "qr_import_datatables) — skipped".format(len(existing)))
        return 0

    if not _fill_rows_minimal(dt, [r[0] for r in SAMPLE_RECIPES]):
        return 0
    unreal.EditorAssetLibrary.save_loaded_asset(dt)
    print("[seed-dt] DT_Recipes : {} bootstrap rows (run "
          "qr_import_datatables for the full set)".format(len(SAMPLE_RECIPES)))
    return len(SAMPLE_RECIPES)


# ─── DT_NPC_Greetings ─────────────────────────────────────────────────

SAMPLE_DIALOGUE_NODES = [
    ("NPC_FRIENDLY_HELLO",
     ["Hello, {name}. Welcome to camp.",
      "We've been getting fewer travellers since the rift opened.",
      "Stick around — we could use the help."]),
    ("NPC_QUEST_GIVER_INTRO",
     ["You there. I have a job, if {they}'re interested.",
      "Three days ago a scout went missing past the ridge. Find {them}, bring {them} back if {they} live.",
      "Take this radio. Speak when you find sign of {them}."]),
    ("NPC_VENDOR_HELLO",
     ["Looking to trade?",
      "Standard rates. Caps, scrap, or barter — your call."]),
]


def seed_npc_dialogue(overwrite=False):
    struct = _load_struct("/Script/QuietRiftEnigma.QRDialogueNodeRow")
    if not struct:
        print("[seed-dt] FQRDialogueNodeRow not found — skipping dialogue")
        return 0

    dt = _load_or_create_data_table(DT_NPC_PATH, struct)
    if not dt:
        return 0

    existing = list(dt.get_row_names())
    if existing and not overwrite:
        print("[seed-dt] DT_NPC_Greetings : {} rows present — "
              "skipped".format(len(existing)))
        return 0

    row_ids = [row_id for row_id, _lines in SAMPLE_DIALOGUE_NODES]
    if not _fill_rows_minimal(dt, row_ids):
        return 0
    unreal.EditorAssetLibrary.save_loaded_asset(dt)
    print("[seed-dt] DT_NPC_Greetings : {} sample nodes".format(len(row_ids)))
    return len(row_ids)


# ─── DT_LootTables ────────────────────────────────────────────────────

# Lightweight: just creates rows; ingredient lists need designer fill.
SAMPLE_LOOT = [
    "LOOT_TIER_LOW",
    "LOOT_TIER_MEDIUM",
    "LOOT_TIER_HIGH",
]


def seed_loot_tables(overwrite=False):
    # Loot row struct name may not exist in this codebase yet; check.
    struct = _load_struct("/Script/QRItems.QRLootTableRow")
    if not struct:
        print("[seed-dt] FQRLootTableRow not in codebase — skipping loot tables")
        return 0

    dt = _load_or_create_data_table(DT_LOOT_PATH, struct)
    if not dt: return 0

    existing = list(dt.get_row_names())
    if existing and not overwrite:
        print("[seed-dt] DT_LootTables : {} rows present — "
              "skipped".format(len(existing)))
        return 0

    if not _fill_rows_minimal(dt, SAMPLE_LOOT):
        return 0
    unreal.EditorAssetLibrary.save_loaded_asset(dt)
    print("[seed-dt] DT_LootTables : {} sample rows".format(len(SAMPLE_LOOT)))
    return len(SAMPLE_LOOT)


# ─── Entry point ──────────────────────────────────────────────────────

def run(overwrite=False):
    _ensure_dir(DT_ROOT)
    print("[seed-dt] running… overwrite={}".format(overwrite))
    total = 0
    total += seed_build_catalog(overwrite)
    total += seed_recipes(overwrite)
    total += seed_npc_dialogue(overwrite)
    total += seed_loot_tables(overwrite)
    print("[seed-dt] done — {} total rows touched".format(total))


if __name__ == "__main__":
    run()
