"""
qr_append_medical_combat.py -- medicine and the gun cleaning kit as real
items with recipes and research (combat / survival pass, 2026-12-22,
Audits/2026-12-22/01_combat_survival.md).

Before this, no MED_ id had an item row or a recipe: bandages, antibiotics
and sutures existed only as MedBay loot, and the splint and antitoxin the
code already treats injuries with did not exist at all.

Mirror rule (CLAUDE.md): an item, its recipe and its research entry move
together. This writes all three, idempotently:

  DT_Items_Master.csv  MED_BANDAGE, MED_SPLINT, MED_ANTITOXIN, MED_ANTIBIOTIC,
                       MED_SUTURE_KIT, MED_PAINKILLERS (crafted); MED_NULLMINT
                       (harvested), MED_BLOOD_BAG (found only: no recipe);
                       CON_GUN_CLEANING_KIT
  DT_Recipes.csv       RC_HAND_BANDAGE, RC_HAND_SPLINT (in the hands),
                       RC_MED_ANTITOXIN, RC_MED_ANTIBIOTIC, RC_MED_PAINKILLERS
                       (Cookfire), RC_MED_SUTURE_KIT, RC_CON_GUN_CLEANING_KIT
                       (Camp Workbench)
  DT_TechNodes.csv     UnlockedRecipeIds gains the recipes on TN_PRIM_CORDAGE
                       (bandage, splint), TN_MEDICINE_T1 (the four medicines)
                       and TN_BASIC_TOOLING (cleaning kit)

Names and categories only: weights, stacks and other numbers live in
DT_ItemStats.csv. Every input is a real id with a world source (fiber and
stick nodes, Nullmint Nodes, Mawcap Bloom, brine crust, scrap).

The C++ side mirrors the two hand recipes (UQRCraftingComponent built-ins,
TN_PRIM_CORDAGE built-in) so a bandage and a splint can be made before the
tables are re-imported.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_medical_combat.py
Or inside UE:
    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_append_medical_combat.py').read())
    main()

Rows are only ever appended, and a tech node line is rewritten only when it
gains a recipe, so untouched rows keep their bytes. Then re-import:
qr_import_datatables.run(overwrite=True) (or qr_setup_survival.run()).
"""

import csv
import io
import os

try:
    HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:   # exec(open(...).read()) inside UE has no __file__
    import unreal
    HERE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                        "Tools", "EditorScripts")
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "QuietRift", "Data"))

ITEMS_CSV     = os.path.join(DATA, "DT_Items_Master.csv")
RECIPES_CSV   = os.path.join(DATA, "DT_Recipes.csv")
TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")

SECTION = "Medicine and gun care (2026-12-22)"
DASH = "\u2014"


# ItemId,Item,Category,Tier,Rarity,How to Obtain,Where to Find / Source,
# Crafted At,Recipe Unlocked By,Notes / Primary Use,Source Section,Referenced In
def _item_rows():
    def I(item_id, name, tier, rarity, obtain, source, station, unlocked, use, recipe):
        return [item_id, name, "Medical" if item_id.startswith("MED_") else "Consumable",
                tier, rarity, obtain, source, station, unlocked, use, SECTION,
                "Recipe Output: " + recipe if recipe else ""]
    return [
        I("MED_BANDAGE", "Bandage", "0", "Common", "Crafted / Found",
          "Crafted in the hands; MedBay loot", "Hand", "TN_PRIM_CORDAGE",
          "Stops bleeding.", "RC_HAND_BANDAGE"),
        I("MED_SPLINT", "Splint", "0", "Common", "Crafted",
          "Crafted in the hands", "Hand", "TN_PRIM_CORDAGE",
          "Sets a fracture so you can walk and run again.", "RC_HAND_SPLINT"),
        I("MED_NULLMINT", "Nullmint", "0", "Uncommon", "Harvested",
          "PLT_NULLMINT_NODES / cold or shaded biomes", "", DASH,
          "Chewed raw it settles food poisoning.", ""),
        I("MED_ANTITOXIN", "Antitoxin", "1", "Uncommon", "Crafted",
          "Crafted at: Cookfire", "Cookfire", "TN_MEDICINE_T1",
          "Cures poisoning and restores some health.", "RC_MED_ANTITOXIN"),
        I("MED_ANTIBIOTIC", "Antibiotic", "1", "Uncommon", "Crafted / Found",
          "Crafted at: Cookfire; MedBay loot", "Cookfire", "TN_MEDICINE_T1",
          "Cures infection from bad water, spoiled food and dirty wounds.", "RC_MED_ANTIBIOTIC"),
        I("MED_SUTURE_KIT", "Suture Kit", "1", "Uncommon", "Crafted / Found",
          "Crafted at: Camp Workbench; MedBay loot", "Camp Workbench", "TN_MEDICINE_T1",
          "Closes a bleeding wound and restores more health than a bandage.", "RC_MED_SUTURE_KIT"),
        I("MED_PAINKILLERS", "Painkillers", "1", "Common", "Crafted / Found",
          "Crafted at: Cookfire; MedBay loot", "Cookfire", "TN_MEDICINE_T1",
          "Restores a little health.", "RC_MED_PAINKILLERS"),
        I("MED_BLOOD_BAG", "Blood Bag", "2", "Rare", "Found",
          "MedBay loot only", "", DASH,
          "Restores a lot of health.", ""),
        I("CON_GUN_CLEANING_KIT", "Gun Cleaning Kit", "1", "Common", "Crafted",
          "Crafted at: Camp Workbench", "Camp Workbench", "TN_BASIC_TOOLING",
          "Use it to clean the most fouled gun in your pack. A fouled gun jams.",
          "RC_CON_GUN_CLEANING_KIT"),
    ]


# RecipeId,Output,Inputs,Time,Building / Station Required,Unlocked By,Source Section
def _recipe_rows():
    return [
        ["RC_HAND_BANDAGE", "MED_BANDAGE x1", "MAT_FIBER_BUNDLE x2",
         "4s", "Hand", "TN_PRIM_CORDAGE", SECTION],
        ["RC_HAND_SPLINT", "MED_SPLINT x1", "MAT_BRANCH x2; MAT_BINDING_ROPE x1",
         "6s", "Hand", "TN_PRIM_CORDAGE", SECTION],
        ["RC_MED_ANTITOXIN", "MED_ANTITOXIN x1", "MED_NULLMINT x2; MAT_BITTER_CRYSTAL x1",
         "45s", "Cookfire", "TN_MEDICINE_T1", SECTION],
        ["RC_MED_ANTIBIOTIC", "MED_ANTIBIOTIC x1", "MAT_MAWCAP_CAP x2; MAT_BITTER_CRYSTAL x1",
         "60s", "Cookfire", "TN_MEDICINE_T1", SECTION],
        ["RC_MED_PAINKILLERS", "MED_PAINKILLERS x2", "MED_NULLMINT x1; MAT_FIBER_BUNDLE x1",
         "30s", "Cookfire", "TN_MEDICINE_T1", SECTION],
        ["RC_MED_SUTURE_KIT", "MED_SUTURE_KIT x1", "MAT_FIBER_BUNDLE x2; MAT_SCRAP_METAL x1",
         "40s", "Camp Workbench", "TN_MEDICINE_T1", SECTION],
        ["RC_CON_GUN_CLEANING_KIT", "CON_GUN_CLEANING_KIT x1",
         "MAT_CLOTH_PATCH x2; MAT_SMOKEBARK_RESIN x1; MAT_BRANCH x1",
         "40s", "Camp Workbench", "TN_BASIC_TOOLING", SECTION],
    ]


# TechNodeId -> recipes its UnlockedRecipeIds cell must list.
NODE_UNLOCKS = {
    "TN_PRIM_CORDAGE":  ["RC_HAND_BANDAGE", "RC_HAND_SPLINT"],
    "TN_MEDICINE_T1":   ["RC_MED_ANTITOXIN", "RC_MED_ANTIBIOTIC", "RC_MED_PAINKILLERS", "RC_MED_SUTURE_KIT"],
    "TN_BASIC_TOOLING": ["RC_CON_GUN_CLEANING_KIT"],
}


def _eol(data):
    return "\r\n" if b"\r\n" in data else "\n"


def _line(row, eol):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=eol).writerow(row)
    return buf.getvalue()


def _append_rows(path, new_rows, key_col):
    """Append the rows whose key is not in the file yet. Returns how many."""
    if not os.path.isfile(path):
        print("[medical] ERR: {} not found".format(path))
        return 0
    with open(path, "rb") as f:
        data = f.read()
    eol = _eol(data)
    rows = list(csv.reader(io.StringIO(data.decode("utf-8-sig"), newline="")))
    have = {r[key_col] for r in rows[1:] if len(r) > key_col}
    todo = [r for r in new_rows if r[key_col] not in have]
    if todo:
        with open(path, "ab") as f:
            if data and not data.endswith(b"\n"):
                f.write(eol.encode("utf-8"))
            for r in todo:
                f.write(_line(r, eol).encode("utf-8"))
    print("[medical] {}: +{} rows".format(os.path.basename(path), len(todo)))
    return len(todo)


def _add_node_unlocks():
    """Each node's UnlockedRecipeIds ('+'-separated) gains its recipes."""
    if not os.path.isfile(TECHNODES_CSV):
        print("[medical] ERR: {} not found".format(TECHNODES_CSV))
        return
    with open(TECHNODES_CSV, "rb") as f:
        data = f.read()
    eol = _eol(data)
    bom = data.startswith(b"\xef\xbb\xbf")
    text = data.decode("utf-8-sig")
    lines = text.split(eol)
    header = next(csv.reader([lines[0]]))
    try:
        c_id, c_unl = header.index("TechNodeId"), header.index("UnlockedRecipeIds")
    except ValueError:
        print("[medical] ERR: DT_TechNodes.csv header changed: {}".format(header))
        return
    seen, changed = set(), 0
    for i in range(1, len(lines)):
        if not lines[i].strip():
            continue
        row = next(csv.reader([lines[i]]))
        if len(row) <= max(c_id, c_unl) or row[c_id] not in NODE_UNLOCKS:
            continue
        seen.add(row[c_id])
        ids = [x for x in row[c_unl].split("+") if x.strip()]
        add = [r for r in NODE_UNLOCKS[row[c_id]] if r not in ids]
        if not add:
            continue
        row[c_unl] = "+".join(ids + add)
        lines[i] = _line(row, "")
        changed += 1
    for missing in sorted(set(NODE_UNLOCKS) - seen):
        print("[medical] ERR: no {} row in DT_TechNodes.csv".format(missing))
    if changed:
        out = eol.join(lines).encode("utf-8")
        with open(TECHNODES_CSV, "wb") as f:
            f.write((b"\xef\xbb\xbf" if bom else b"") + out)
    print("[medical] DT_TechNodes.csv: {} node rows updated".format(changed))


def main():
    _append_rows(ITEMS_CSV, _item_rows(), key_col=0)
    _append_rows(RECIPES_CSV, _recipe_rows(), key_col=0)
    _add_node_unlocks()
    print("[medical] done. Re-import: qr_import_datatables.run(overwrite=True)")


if __name__ == "__main__":
    main()
