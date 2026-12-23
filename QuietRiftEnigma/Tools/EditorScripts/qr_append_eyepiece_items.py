"""
qr_append_eyepiece_items.py -- rows for the map eyepiece, the late map on the
HUD (2026-12-23, Audits/2026-12-22/30_character_and_hud_map.md; encyclopedia
4.3 and 5, Tier 2: a hands-free map of explored ground that needs research,
engineering and power).

Per the project policy an item, its recipe, its research entry and its numbers
move together:

  DT_Items_Master.csv  EQP_MAP_EYEPIECE
  DT_ItemStats.csv     the same. Its durability is its charge (QREyepieceRules.h),
                       and a Battery Cell fills it: the Repair line of the pack
  DT_Recipes.csv       RC_EQP_MAP_EYEPIECE, at the Electronics Bench (a bench
                       that needs power). The lens is not in it: an engineer in
                       camp fits one afterwards (UQREyepieceComponent)
  DT_TechNodes.csv     TN_CARTOGRAPHY_T2

Weights, times and amounts are ours; the documents give none. Nothing weighs
more than what goes into it (test_progression.py).

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_eyepiece_items.py            # write what is missing
    python qr_append_eyepiece_items.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written and only missing
rows are appended. Afterwards qr_update.run() imports the tables.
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

SECTION = "Map eyepiece (2026-12-23)"
ITEM, RECIPE, NODE = "EQP_MAP_EYEPIECE", "RC_EQP_MAP_EYEPIECE", "TN_CARTOGRAPHY_T2"
BENCH = "Electronics Bench"

# ItemId, Item, Category, Tier, Rarity, How to Obtain, Where to Find / Source,
# Crafted At, Recipe Unlocked By, Notes / Primary Use, Source Section, Referenced In
ITEMS = [
    [ITEM, "Map Eyepiece", "Equipment", "2", "Rare", "Crafted", "Crafted at: " + BENCH, BENCH, NODE,
     "Carried, it shows your own map in a corner of your sight. An engineer in camp has to fit an Optic Lens first. "
     "A charge lasts a day; it fills again beside anything on a grid that has power.",
     SECTION, "Recipe Output: " + RECIPE],
]

# DT_ItemStats.csv cells by column; the rest of the row stays empty.
STATS = {ITEM: {"MassKg": "0.5", "VolumeL": "0.6", "Stack": "1", "GridW": "1", "GridH": "1", "Durability": "100",
                "RepairWith": "CON_BATTERY_CELL", "RepairCount": "1", "RepairPct": "100", "Source": "set"}}

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [
    [RECIPE, ITEM + " x1",
     "CMP_CIRCUIT_BOARD x2; CMP_CAPACITOR_BANK x1; CMP_BRACKET_SET x1; CMP_SCREW_SET x1",
     "240s", BENCH, NODE, SECTION],
]

# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    [NODE, NODE, "Map Eyepiece", "T2_Intermediate", "Energy", "TN_CARTOGRAPHY_T1+TN_ELECTRONICS_T1", "", "200", RECIPE,
     "Your own map in a corner of your sight, both hands free. Only ground that somebody walked. "
     "It wants a lens fitted by an engineer, and power.", ""],
]


def _read(path):
    with open(path, "r", newline="", encoding="utf-8") as f:
        return f.read()


def _line(row, newline):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=newline).writerow(row)
    return buf.getvalue()


def _append(path, rows, key_col, check):
    text = _read(path)
    parsed = list(csv.reader(io.StringIO(text)))
    width = len(parsed[0])
    have = {r[key_col] for r in parsed[1:] if len(r) > key_col}
    newline = "\r\n" if "\r\n" in text else "\n"
    missing = [r for r in rows if r[key_col] not in have]
    for r in missing:
        assert len(r) == width, "{}: row {} has {} cells, header has {}".format(
            os.path.basename(path), r[key_col], len(r), width)
    if missing and not check:
        with open(path, "a", newline="", encoding="utf-8") as f:
            if not text.endswith(("\n", "\r")):
                f.write(newline)
            f.write("".join(_line(r, newline) for r in missing))
    print("[eyepiece] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added", len(rows) - len(missing)))
    return len(missing)


def _stats_rows():
    header = next(csv.reader(io.StringIO(_read(STATS_CSV))))
    out = []
    for item, cells in STATS.items():
        assert set(cells) <= set(header), "unknown stats column"
        out.append([item] + [cells.get(column, "") for column in header[1:]])
    return out


def verify():
    """Every id named here is real, every new thing has its other rows."""
    ok = True

    def bad(text):
        nonlocal ok
        ok = False
        print("[eyepiece] ERR: " + text)

    items = {r[0] for r in csv.reader(io.StringIO(_read(ITEMS_CSV))) if r}
    stats = {r[0]: r for r in csv.reader(io.StringIO(_read(STATS_CSV))) if r}
    recipes = {r[0]: r for r in csv.reader(io.StringIO(_read(RECIPES_CSV))) if r}
    nodes = {r[1]: r for r in csv.reader(io.StringIO(_read(TECHNODES_CSV))) if len(r) > 1}

    def kilos(cell):
        total = 0.0
        for token in cell.split(";"):
            item, count = token.strip().rsplit(" x", 1)
            if item not in stats or item not in items:
                bad("{} has no item or stats row".format(item))
                return 0.0
            total += float(stats[item][1]) * int(count)
        return total

    for rid, out, inputs, _t, _s, unlock, _src in RECIPES:
        if rid not in recipes:
            bad("{} missing".format(rid))
        elif kilos(out) > kilos(inputs) + 1e-6:
            bad("{} weighs more than what goes in".format(rid))
        if unlock not in nodes or rid not in nodes[unlock][8].split("+"):
            bad("{} is not unlocked by {}".format(rid, unlock))
    for item, cells in STATS.items():
        if cells["RepairWith"] not in items:
            bad("{} is filled with {}, which is no item".format(item, cells["RepairWith"]))
    for row in TECH:
        for need in filter(None, row[5].split("+")):
            if need not in nodes:
                bad("{} needs {}, which is no node".format(row[1], need))
    print("[eyepiece] " + ("all rows agree" if ok else "rows DO NOT agree"))
    return ok


def run(check=False):
    left = _append(ITEMS_CSV, ITEMS, 0, check)
    left += _append(STATS_CSV, _stats_rows(), 0, check)
    left += _append(RECIPES_CSV, RECIPES, 0, check)
    left += _append(TECHNODES_CSV, TECH, 1, check)
    return verify() and not (check and left)


if __name__ == "__main__":
    sys.exit(0 if run(check="--check" in sys.argv[1:]) else 1)
