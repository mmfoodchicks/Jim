"""
qr_append_light_items.py -- rows for the light a player carries (2026-12-23,
Audits/2026-12-22/36_carried_light.md): a resin torch made by hand and a
headlamp from the Electronics Bench or a wreck.

Per the project policy an item, its recipe, its research entry and its numbers
move together:

  DT_Items_Master.csv  TOL_RESIN_TORCH, EQP_HEADLAMP
  DT_ItemStats.csv     the same. Durability is burn time and charge
                       (QRCarryLightRules.h); a Battery Cell fills the lamp
  DT_Recipes.csv       RC_HAND_RESIN_TORCH (also built in: QRCraftingComponent.cpp),
                       RC_EQP_HEADLAMP
  DT_TechNodes.csv     UnlockedRecipeIds of TN_PRIM_FIRE and TN_ELECTRONICS_T1

Weights, times and amounts are ours; the documents only say that nights and
caves are lit with headlamps. Nothing weighs more than what goes into it.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_light_items.py            # write what is missing
    python qr_append_light_items.py --check    # change nothing, verify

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

SECTION = "Carried light (2026-12-23)"
BENCH = "Electronics Bench"

ITEMS = [
    ["TOL_RESIN_TORCH", "Resin Torch", "Tool", "0", "Common", "Crafted", "Crafted by hand", "Hand", "TN_PRIM_FIRE",
     "Burns while it is in the hand, about two thirds of a night, and faster in the rain. "
     "L puts it out and lights it again. A flame is seen from far off.",
     SECTION, "Recipe Output: RC_HAND_RESIN_TORCH"],
    ["EQP_HEADLAMP", "Headlamp", "Equipment", "1", "Uncommon", "Crafted / Looted",
     "Crafted at: " + BENCH + "; avionics and luggage wrecks", BENCH, "TN_ELECTRONICS_T1",
     "Carried in the pack it leaves both hands free: L switches it. A charge lasts more than a day; it takes a "
     "Battery Cell by itself and fills beside anything on a grid that has power.",
     SECTION, "Recipe Output: RC_EQP_HEADLAMP"],
]

STATS = {
    "TOL_RESIN_TORCH": {"MassKg": "0.8", "VolumeL": "1.1", "Stack": "1", "GridW": "1", "GridH": "2",
                        "Durability": "100", "TwoHanded": "0", "Source": "set"},
    "EQP_HEADLAMP": {"MassKg": "0.45", "VolumeL": "0.5", "Stack": "1", "GridW": "1", "GridH": "1",
                     "Durability": "100", "RepairWith": "CON_BATTERY_CELL", "RepairCount": "1", "RepairPct": "100",
                     "Source": "set"},
}

RECIPES = [
    ["RC_HAND_RESIN_TORCH", "TOL_RESIN_TORCH x1", "MAT_BRANCH x1; MAT_FIBER_BUNDLE x1; MAT_RESIN_NODULE x1",
     "6s", "Hand", "TN_PRIM_FIRE", SECTION],
    ["RC_EQP_HEADLAMP", "EQP_HEADLAMP x1",
     "CMP_WIRE_COIL x1; CMP_BRACKET_SET x1; CMP_OPTIC_LENS x1; MAT_CLOTH_PATCH x2; CON_BATTERY_CELL x1",
     "150s", BENCH, "TN_ELECTRONICS_T1", SECTION],
]

# TechNodeId -> recipes its UnlockedRecipeIds cell must list.
NODE_UNLOCKS = {
    "TN_PRIM_FIRE": ["RC_HAND_RESIN_TORCH"],
    "TN_ELECTRONICS_T1": ["RC_EQP_HEADLAMP"],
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
    print("[light] {}: {} {}".format(os.path.basename(path), len(missing), "missing" if check else "added"))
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
    print("[light] DT_TechNodes.csv: {} nodes {}".format(left, "to change" if check else "changed"))
    return left


def run(check=False):
    left = _append(ITEMS_CSV, ITEMS, check)
    left += _append(STATS_CSV, _stats_rows(), check)
    left += _append(RECIPES_CSV, RECIPES, check)
    left += _unlock(check)
    return not (check and left)


if __name__ == "__main__":
    sys.exit(0 if run(check="--check" in sys.argv[1:]) else 1)
