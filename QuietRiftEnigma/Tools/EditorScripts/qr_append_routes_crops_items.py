"""
qr_append_routes_crops_items.py -- rows for what report 43 adds
(2026-12-23, Audits/2026-12-22/43_routes_crops_places.md).

Per the project policy an item, its recipe, its research entry and its numbers
move together:

  DT_Items_Master.csv, DT_ItemStats.csv, DT_ItemText.csv, DT_Recipes.csv and
  the UnlockedRecipeIds cells of DT_TechNodes.csv

Weights, times and amounts are ours unless a line says otherwise. Nothing
weighs more than what goes into it.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_routes_crops_items.py            # write what is missing
    python qr_append_routes_crops_items.py --check    # change nothing, verify

Idempotent. Afterwards qr_update.run() imports the tables.
"""

import csv
import io
import os
import sys

try:
    HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:   # exec(open(...).read()) inside UE has no __file__
    import unreal
    HERE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                        "Tools", "EditorScripts")
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "QuietRift", "Data"))

RECIPES_CSV   = os.path.join(DATA, "DT_Recipes.csv")
TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")
ITEMS_CSV     = os.path.join(DATA, "DT_Items_Master.csv")
STATS_CSV     = os.path.join(DATA, "DT_ItemStats.csv")

TEXT_CSV      = os.path.join(DATA, "DT_ItemText.csv")

HAULING = "Hauling (2026-12-23)"
FIELD = "Fields and far plants (2026-12-23)"

ITEMS = [
    ["EQP_HAND_CART", "Hand Cart", "Equipment / Logistics", "1", "Common", "Crafted", "Crafted at: Camp Workbench",
     "Camp Workbench", "TN_METALWORK_T1",
     "Set it down and load up to 260 kg. Crouch and press F to take the shafts, or to hitch an animal in harness that "
     "you lead. Slow on slopes and between trees.",
     HAULING, "Recipe Output: RC_EQP_HAND_CART"],
    ["EQP_WORK_GLOVES", "Work Gloves", "Equipment / Field", "1", "Common", "Crafted", "Crafted at: Camp Workbench",
     "Camp Workbench", "TN_BASIC_TOOLING",
     "Carried anywhere on you they keep thorns, blades and hot gel off your hands. In your hand they pull spines from a "
     "velvetspine.",
     FIELD, "Recipe Output: RC_EQP_WORK_GLOVES"],
    ["FOD_EMBER_LACE", "Ember Lace", "Food", "0", "Uncommon", "Harvested", "PLT_EMBER_LACE / ridge shadows and crater floors",
     "", "\u2014", "Medicine or poison, depending on the world. Two sheets make painkillers.",
     FIELD, "Recipe Input: RC_MED_PAINKILLERS_LACE"],
    ["FOD_LICHEN_GEL", "Lichen Gel", "Food", "0", "Uncommon", "Harvested", "PLT_CRYSTAL_LICHEN / high rims and cold caves",
     "", "\u2014", "What crystal lichen sweats along its edges. Study or taste a little before a meal of it.",
     FIELD, ""],
]

STATS = {
    "EQP_HAND_CART": {"MassKg": "19", "VolumeL": "24", "Stack": "1", "GridW": "4", "GridH": "4", "Source": "set"},
    "EQP_WORK_GLOVES": {"MassKg": "0.5", "VolumeL": "0.7", "Stack": "1", "GridW": "1", "GridH": "1", "Durability": "120",
                        "RepairWith": "MAT_LEATHER_SHEET", "RepairCount": "1", "RepairPct": "100", "Source": "set"},
    "FOD_EMBER_LACE": {"MassKg": "0.1", "VolumeL": "0.15", "Stack": "20", "GridW": "1", "GridH": "1", "CalRaw": "40",
                       "CalCook": "30", "WaterML": "0", "RawRisk": "0.4", "SpoilHours": "48", "Source": "GDD"},
    "FOD_LICHEN_GEL": {"MassKg": "0.2", "VolumeL": "0.2", "Stack": "20", "GridW": "1", "GridH": "1", "CalRaw": "30",
                       "CalCook": "25", "WaterML": "40", "RawRisk": "0.26", "SpoilHours": "72", "Source": "GDD"},
}

TEXTS = [
    ["EQP_HAND_CART", "Two wheels and a bed for 260 kg. Set it down and load it. Crouch and press F to take the shafts, "
                      "or to hitch an animal in harness that you lead."],
    ["EQP_WORK_GLOVES", "Leather gloves. Carry them and thorns stay out of your hands. Hold them to pull spines from a velvetspine."],
    ["FOD_EMBER_LACE", "A sheet as thin as foil with orange veins in it. It can take pain away and it can poison you."],
    ["FOD_LICHEN_GEL", "Clear gel off the edge of a crystal lichen. People who ate it say the walls moved."],
]

RECIPES = [
    ["RC_EQP_HAND_CART", "EQP_HAND_CART x1",
     "MAT_GLASSBARK_PLANK x12; MAT_BRANCH x6; MAT_SCRAP_METAL x4; CMP_FASTENER_SET x2; MAT_BINDING_ROPE x2",
     "150s", "Camp Workbench", "TN_METALWORK_T1", HAULING],
    ["RC_EQP_WORK_GLOVES", "EQP_WORK_GLOVES x1", "MAT_LEATHER_SHEET x1; MAT_SINEW_STRAND x1", "60s", "Camp Workbench",
     "TN_BASIC_TOOLING", FIELD],
    ["RC_MED_PAINKILLERS_LACE", "MED_PAINKILLERS x2", "FOD_EMBER_LACE x2; MAT_FIBER_BUNDLE x1", "30s", "Cookfire",
     "TN_MEDICINE_T1", FIELD],
]

# TechNodeId -> recipes its UnlockedRecipeIds cell must list.
NODE_UNLOCKS = {
    "TN_METALWORK_T1": ["RC_EQP_HAND_CART"],
    "TN_BASIC_TOOLING": ["RC_EQP_WORK_GLOVES"],
    "TN_MEDICINE_T1": ["RC_MED_PAINKILLERS_LACE"],
}


def _read(path):
    with open(path, "r", newline="", encoding="utf-8") as f:
        return f.read()


def _write(path, text):
    with open(path, "w", newline="", encoding="utf-8") as f:
        f.write(text)


def _line(row, newline):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=newline).writerow(row)
    return buf.getvalue()


def _newline(text):
    return "\r\n" if "\r\n" in text else "\n"


def _append(path, rows, check):
    text = _read(path)
    parsed = list(csv.reader(io.StringIO(text)))
    have = {r[0] for r in parsed[1:] if r}
    missing = [r for r in rows if r[0] not in have]
    for r in missing:
        assert len(r) == len(parsed[0]), "{}: row {} has {} cells".format(os.path.basename(path), r[0], len(r))
    if missing and not check:
        eol = _newline(text)
        _write(path, text + ("" if text.endswith("\n") else eol) + "".join(_line(r, eol) for r in missing))
    print("[report 43] {}: {} {}".format(os.path.basename(path), len(missing), "missing" if check else "added"))
    return len(missing)


def _stats_rows():
    header = next(csv.reader(io.StringIO(_read(STATS_CSV))))
    for cells in STATS.values():
        assert set(cells) <= set(header), "unknown stats column"
    return [[item] + [cells.get(column, "") for column in header[1:]] for item, cells in STATS.items()]


def _unlock(check):
    """Only the lines of the two nodes are written anew."""
    text = _read(TECHNODES_CSV)
    eol = _newline(text)
    lines = text.split(eol)
    header = next(csv.reader([lines[0]]))
    c_id, c_unl = header.index("TechNodeId"), header.index("UnlockedRecipeIds")
    left, seen = 0, set()
    for i, line in enumerate(lines[1:], 1):
        row = next(csv.reader([line])) if line.strip() else []
        if len(row) <= c_unl or row[c_id] not in NODE_UNLOCKS:
            continue
        seen.add(row[c_id])
        ids = [x for x in row[c_unl].split("+") if x.strip()]
        add = [r for r in NODE_UNLOCKS[row[c_id]] if r not in ids]
        if add:
            left += 1
            row[c_unl] = "+".join(ids + add)
            lines[i] = _line(row, "")
    assert seen == set(NODE_UNLOCKS), "a node is missing in DT_TechNodes.csv"
    if left and not check:
        _write(TECHNODES_CSV, eol.join(lines))
    print("[report 43] DT_TechNodes.csv: {} nodes {}".format(left, "to change" if check else "changed"))
    return left


def run(check=False):
    left = _append(ITEMS_CSV, ITEMS, check)
    left += _append(TEXT_CSV, TEXTS, check)
    left += _append(STATS_CSV, _stats_rows(), check)
    left += _append(RECIPES_CSV, RECIPES, check)
    left += _unlock(check)
    return not (check and left)


if __name__ == "__main__":
    sys.exit(0 if run(check="--check" in sys.argv[1:]) else 1)
