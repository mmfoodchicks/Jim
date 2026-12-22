"""Recipe balance pass (2026-12-22): handles, mass, and rows nobody could obtain.

Run from a shell or the UE Python console; safe to run again (it sets cells
to fixed values and appends only rows that are missing):

    python3 Tools/EditorScripts/qr_append_recipe_balance.py
    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_append_recipe_balance.py').read())

Then re-import:  qr_import_datatables.run(overwrite=True)

What it does (decisions in Audits/2026-12-22/05_recipes_fuel.md):
  1. A whole log is no longer a handle. Bench tools and weapons take one
     plank, primitive ones branches, ten arrows or bolts two branches.
     Bows keep their log.
  2. No recipe puts out more mass than it takes in (DT_ItemStats.csv),
     water aside. Inputs go up or the output count comes down.
  3. Item rows with no source get a recipe under an existing research
     node (mirror rule: item row, recipe row and node list together).
     Loot-only rows (clothes, sealed food, intel) are added to the wreck
     loot in QRWorldGenSpawner.cpp, not here.
Tools/Tests/test_progression.py checks all three.
"""
import csv
import io
import os

try:
    HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:                                   # exec() in the UE console
    import unreal
    HERE = os.path.join(unreal.Paths.project_dir(), "Tools", "EditorScripts")
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "QuietRift", "Data"))
RECIPES_CSV = os.path.join(DATA, "DT_Recipes.csv")
TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")
ITEMS_CSV = os.path.join(DATA, "DT_Items_Master.csv")
SECTION = "Recipe balance (2026-12-22)"
TAG = "[balance]"

PLANK = "MAT_GLASSBARK_PLANK x1"
LOG = "MAT_GLASSBARK_LOG x1"

# ── 1. Handles: RecipeId -> full Inputs cell ───────────────────────────
INPUTS = {
    # Primitive bench tools: branches.
    "RC_WPN_STONE_AXE":   "MAT_STONE_BLOCK x1; MAT_BRANCH x2; MAT_FIBER_BUNDLE x1",
    "RC_WPN_STONE_SPEAR": "MAT_STONE_BLOCK x1; MAT_BRANCH x2; MAT_FIBER_BUNDLE x1",
    "RC_WPN_WOOD_CLUB":   "MAT_BRANCH x4; MAT_FIBER_BUNDLE x1",
    # Metal tools: one plank.
    "RC_WPN_HATCHET": "MAT_SCRAP_METAL x1; " + PLANK + "; MAT_FIBER_BUNDLE x1",
    "RC_WPN_PICKAXE": "MAT_SCRAP_METAL x2; " + PLANK + "; MAT_FIBER_BUNDLE x1",
    # Arrows and bolts: two branches make ten shafts.
    "RC_AMO_ARROW_STANDARD":       "MAT_BRANCH x2; MAT_MEMBRANE_FIN x4; MAT_SCRAP_METAL x1",
    "RC_AMO_ARROW_BROADHEAD":      "MAT_BRANCH x2; MAT_MEMBRANE_FIN x4; MAT_SCRAP_METAL x2",
    "RC_AMO_ARROW_ARMOR_PIERCING": "MAT_BRANCH x2; MAT_MEMBRANE_FIN x4; MAT_BLACKGLASS_PLATE x1; MAT_MAGNET_INGOT x1",
    "RC_AMO_BOLT_STANDARD":        "MAT_BRANCH x2; MAT_SCRAP_METAL x2",
    "RC_AMO_BOLT_ARMOR_PIERCING":  "MAT_BRANCH x2; MAT_BLACKGLASS_PLATE x1; MAT_MAGNET_INGOT x1",
    # Stock and boards, not handles, but a log each was the same mistake.
    "RC_WPN_CROSSBOW":    "MAT_GLASSBARK_PLANK x2; MAT_SCRAP_METAL x2; CMP_BEARING_SET x1; CMP_SPRING_COIL x1",
    "RC_WPN_WOOD_SHIELD": "MAT_GLASSBARK_PLANK x3; MAT_FIBER_BUNDLE x2; CMP_RIVET_SET x2",

    # ── 2. Mass: inputs raised ─────────────────────────────────────────
    "RC_EQP_LIGHT_ARMOR_VEST": "Cloth Bolt ×2; Leather Sheet ×3; Buckle Set ×2",
    "RC_MAT_BINDING_ROPE":     "Fiber Bundle ×3",
    "RC_MAT_BRICK_FIRED":      "Binding Clay ×4; Wood Ash Bag ×1",
    "RC_MAT_GLASS_SHEET":      "Glass Dust ×5; Flux Pebble ×1",
    "RC_MAT_WOOD_ASH_BAG":     "Charcoal Chunk ×2; Cloth Patch ×1",
    "RC_WPN_CARBINE":      "CMP_PIPE_SECTION x3; CMP_SPRING_COIL x2; CMP_SCREW_SET x1; CON_LUBE_TUBE x1",
    "RC_WPN_DMR":          "CMP_PIPE_SECTION x3; CMP_SPRING_COIL x2; CMP_SCREW_SET x2; CON_LUBE_TUBE x1; CMP_OPTIC_LENS x1",
    "RC_WPN_BOLT_SNIPER":  "CMP_RECEIVER_FRAME x1; CMP_BARREL_ASSEMBLY x1; CMP_BOLT_GROUP x1; CMP_TRIGGER_GROUP x1; "
                           "MAT_BLACKGLASS_PLATE x2; MAT_FROSTSPARK_CRYSTAL x1; CMP_OPTIC_LENS x1; CON_THREADLOCK_VIAL x1",
    "RC_WPN_PLASMA_SHIELD": "MAT_BLACKGLASS_PLATE x1; MAT_SPARKSTONE_CORE x1; CMP_CAPACITOR_BANK x2; CMP_HEATSINK_BLOCK x2",
    "RC_ARM_MAGNET_CHEST":     "MAT_MAGNET_INGOT x5; CMP_LEATHER_ROLL x2; CMP_BUCKLE_SET x2; MAT_FIBER_BUNDLE x1",
    "RC_ARM_MAGNET_LEGS":      "MAT_MAGNET_INGOT x3; CMP_LEATHER_ROLL x2; CMP_BUCKLE_SET x2; MAT_FIBER_BUNDLE x1",
    "RC_ARM_SPARKSTONE_CHEST": "MAT_SPARKSTONE_CORE x4; CMP_LEATHER_ROLL x2; CMP_PLATE_PANEL x1; CMP_BUCKLE_SET x2; MAT_FIBER_BUNDLE x1",
    "RC_ARM_SPARKSTONE_LEGS":  "MAT_SPARKSTONE_CORE x3; CMP_LEATHER_ROLL x2; CMP_BUCKLE_SET x2; MAT_FIBER_BUNDLE x1",
    "RC_ARM_FROSTSPARK_CHEST": "MAT_FROSTSPARK_CRYSTAL x4; CMP_LEATHER_ROLL x2; CMP_BUCKLE_SET x2; MAT_FIBER_BUNDLE x1",
    "RC_AMO_ARROW_EXPLOSIVE":  "AMO_ARROW_STANDARD x10; MAT_SPARKSTONE_CORE x1; CMP_FUSE_PACK x2",
    "RC_HAND_STONE_SPEAR":     "MAT_BRANCH x4; MAT_SPARKSTONE_SHARD x1; MAT_BINDING_ROPE x1",
}
# Every other recipe that names one glassbark log as a handle (the metal
# and crystal swords, axes and spears): the log becomes one plank.
HANDLE_PREFIXES = ("RC_WPN_FERRIC_", "RC_WPN_BLACKGLASS_", "RC_WPN_MAGNET_", "RC_WPN_SUNWIRE_",
                   "RC_WPN_SPARKSTONE_", "RC_WPN_FROSTSPARK_", "RC_WPN_REMNANT_")

# ── 2. Mass: output count lowered. RecipeId -> full Output cell ────────
OUTPUTS = {
    "RC_MAT_BRICK_FIRED":  "Fired Brick ×2",
    "RC_MAT_CERAMIC_TILE": "Ceramic Tile ×3",
    "RC_MAT_GLASS_SHEET":  "Clear Glass Sheet ×1",
    "RC_MAT_STONE_BRICK":  "Stone Brick ×2",
}

# ── 3. New recipes ─────────────────────────────────────────────────────
# RecipeId,Output,Inputs,Time,Building / Station Required,Unlocked By,Source Section
NEW_RECIPES = [
    ["RC_FOD_GRAIN_SACK", "FOD_GRAIN_SACK x1", "FOD_REED_GRAIN x4; MAT_CLOTH_PATCH x1",
     "30s", "Camp Workbench", "TN_AGRICULTURE_T1", SECTION],
    ["RC_FOD_AROMA_POD", "FOD_AROMA_POD x1", "MED_NULLMINT x1; MAT_HOLLOW_SHELL x1",
     "30s", "Camp Workbench", "TN_ECOLOGY_FAUNA", SECTION],
    ["RC_CMP_GOURD_POUCH", "CMP_GOURD_POUCH x1", "MAT_HOLLOW_SHELL x1; MAT_FIBER_BUNDLE x1",
     "24s", "Camp Workbench", "RS_FIELD_KIT_T0", SECTION],
    ["RC_CMP_RESIN_POUCH", "CMP_RESIN_POUCH x1", "MAT_RESIN_NODULE x2; MAT_CLOTH_PATCH x1",
     "24s", "Camp Workbench", "RS_FIELD_KIT_T0", SECTION],
    ["RC_CMP_SCRAP_PLASTIC_TUB", "CMP_SCRAP_PLASTIC_TUB x1", "MAT_POLYMER_FLAKES x2",
     "24s", "Camp Workbench", "RS_FIELD_KIT_T0", SECTION],
    ["RC_EQP_BOILED_LEATHER_VEST", "EQP_BOILED_LEATHER_VEST x1",
     "CMP_LEATHER_ROLL x3; CMP_BUCKLE_SET x2; MAT_FIBER_BUNDLE x2",
     "150s", "Camp Workbench", "RS_ARMOR_T1", SECTION],
    ["RC_EQP_SCAVENGER_COMPOSITE_VEST", "EQP_SCAVENGER_COMPOSITE_VEST x1",
     "MAT_SCRAP_METAL x3; CMP_LEATHER_ROLL x1; CMP_RIVET_SET x2; MAT_RUBBER_STRIP x1",
     "180s", "Machine Bench", "RS_ARMOR_T2", SECTION],
    ["RC_EQP_BEAST_RESPIRATOR", "EQP_BEAST_RESPIRATOR x1",
     "CMP_LEATHER_ROLL x2; CMP_CERAMIC_FILTER_CORE x1; MAT_RUBBER_STRIP x1; CMP_BUCKLE_SET x2",
     "150s", "Camp Workbench", "TN_ECOLOGY_FAUNA", SECTION],
    ["RC_EQP_HEAVY_BARDING", "EQP_HEAVY_BARDING x1",
     "CMP_PLATE_PANEL x8; CMP_LEATHER_ROLL x4; CMP_RIVET_SET x4; CMP_BUCKLE_SET x4",
     "300s", "Anvil Forge", "RS_ARMOR_T2", SECTION],
    ["RC_KIT_MILITIA_BASIC", "KIT_MILITIA_BASIC x1",
     "WPN_SERVICE_PISTOL x1; AMO_PISTOL x15; CMP_LEATHER_ROLL x2",
     "60s", "Armory Bench", "RS_ARMORY_T0", SECTION],
]
# TN_ nodes list their recipes in UnlockedRecipeIds (RS_ nodes gate through
# the recipe's own 'Unlocked By' cell, as the sheet rows beside them do).
NODE_UNLOCKS = {
    "TN_AGRICULTURE_T1": ["RC_FOD_GRAIN_SACK"],
    "TN_ECOLOGY_FAUNA":  ["RC_FOD_AROMA_POD", "RC_EQP_BEAST_RESPIRATOR"],
}
# Item rows: ItemId -> {column name: value}. The rows exist; only the
# "where it comes from" cells were blank or wrong.
ITEM_CELLS = {
    "FOD_GRAIN_SACK":  {"How to Obtain": "Crafted", "Crafted At": "Camp Workbench", "Recipe Unlocked By": "TN_AGRICULTURE_T1"},
    "FOD_AROMA_POD":   {"How to Obtain": "Crafted", "Crafted At": "Camp Workbench", "Recipe Unlocked By": "TN_ECOLOGY_FAUNA"},
    "CMP_GOURD_POUCH": {"Crafted At": "Camp Workbench", "Recipe Unlocked By": "Field Kit"},
    "CMP_RESIN_POUCH": {"Crafted At": "Camp Workbench", "Recipe Unlocked By": "Field Kit"},
    "CMP_SCRAP_PLASTIC_TUB": {"Crafted At": "Camp Workbench", "Recipe Unlocked By": "Field Kit"},
    "EQP_BOILED_LEATHER_VEST": {"Crafted At": "Camp Workbench", "Recipe Unlocked By": "Armor"},
    "EQP_SCAVENGER_COMPOSITE_VEST": {"Crafted At": "Machine Bench", "Recipe Unlocked By": "Armor"},
    "EQP_BEAST_RESPIRATOR": {"Crafted At": "Camp Workbench", "Recipe Unlocked By": "TN_ECOLOGY_FAUNA"},
    "EQP_HEAVY_BARDING": {"Crafted At": "Anvil Forge", "Recipe Unlocked By": "Armor"},
    "KIT_MILITIA_BASIC": {"How to Obtain": "Crafted", "Crafted At": "Armory Bench", "Recipe Unlocked By": "Armory"},
}


def _eol(data):
    return "\r\n" if b"\r\n" in data else "\n"


def _line(row, eol):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=eol).writerow(row)
    return buf.getvalue()


def _edit(path, key_name, edit_row, new_rows=()):
    """Rewrite only the lines edit_row changes; append new_rows whose key is
    missing. Untouched lines keep their bytes. Returns (changed, added)."""
    if not os.path.isfile(path):
        print("{} ERR: {} not found".format(TAG, path))
        return 0, 0
    with open(path, "rb") as f:
        data = f.read()
    eol = _eol(data)
    bom = data.startswith(b"\xef\xbb\xbf")
    lines = data.decode("utf-8-sig").split(eol)
    header = next(csv.reader([lines[0]]))
    key = header.index(key_name)
    have, changed = set(), 0
    for i in range(1, len(lines)):
        if not lines[i].strip():
            continue
        try:
            row = next(csv.reader([lines[i]]))
        except StopIteration:
            continue
        if len(row) <= key:
            continue                      # tail of a quoted multi-line cell
        have.add(row[key])
        new = edit_row(header, list(row))
        if new is not None and new != row:
            lines[i] = _line(new, "")
            changed += 1
    todo = [r for r in new_rows if r[key] not in have]
    while todo and lines and not lines[-1].strip():
        lines.pop()
    for r in todo:
        lines.append(_line(r, ""))
    if todo:
        lines.append("")
    if changed or todo:
        with open(path, "wb") as f:
            f.write((b"\xef\xbb\xbf" if bom else b"") + eol.join(lines).encode("utf-8"))
    print("{} {}: {} rows changed, +{} rows".format(TAG, os.path.basename(path), changed, len(todo)))
    return changed, len(todo)


def _recipe_edit(header, row):
    rid = row[header.index("RecipeId")]
    c_in, c_out = header.index("Inputs"), header.index("Output")
    if rid in INPUTS:
        row[c_in] = INPUTS[rid]
    elif rid.startswith(HANDLE_PREFIXES) and LOG in row[c_in]:
        row[c_in] = row[c_in].replace(LOG, PLANK)
    if rid in OUTPUTS:
        row[c_out] = OUTPUTS[rid]
    return row


def _node_edit(header, row):
    c_id, c_unl = header.index("TechNodeId"), header.index("UnlockedRecipeIds")
    if len(row) <= c_unl or row[c_id] not in NODE_UNLOCKS:
        return None
    ids = [x for x in row[c_unl].split("+") if x.strip()]
    row[c_unl] = "+".join(ids + [r for r in NODE_UNLOCKS[row[c_id]] if r not in ids])
    return row


def _item_edit(header, row):
    cells = ITEM_CELLS.get(row[0])
    if not cells:
        return None
    for name, value in cells.items():
        col = header.index(name)
        if col < len(row):
            row[col] = value
    return row


def main():
    _edit(RECIPES_CSV, "RecipeId", _recipe_edit, NEW_RECIPES)
    _edit(TECHNODES_CSV, "TechNodeId", _node_edit)
    _edit(ITEMS_CSV, "ItemId", _item_edit)
    print("{} done. Re-import: qr_import_datatables.run(overwrite=True)".format(TAG))


if __name__ == "__main__" or "unreal" in globals():
    main()
