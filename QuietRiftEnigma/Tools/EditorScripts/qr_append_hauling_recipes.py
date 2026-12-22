"""
qr_append_hauling_recipes.py -- recipe and research rows for the travois and
the drag sled (hauling pass, 2026-12-22, Audits/2026-12-22/15_crops_hauling_noise.md).

Both had an item row, a stats row and a model, and nothing used them. They now
stand on the ground, take a load and are pulled by a rope (AQRDragSled), so
they get a way to be made. Per the project policy an item, its recipe and its
research entry move together:

  DT_Recipes.csv       RC_HAND_TRAVOIS    poles, a hide bed, lashings
                       RC_HAND_DRAG_SLED  planks, crossbars, a towline
  DT_TechNodes.csv     TN_PRIM_HAULING    Field Notes, after Cordage
  DT_Items_Master.csv  the two rows' "how to obtain" cells and their use

What each is made of follows its model. Neither can weigh more than what goes
into it (7 of 7.2 kg, 9 of 9 kg; test_progression.py checks that). Weights and
sizes live in DT_ItemStats.csv and were there already.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_hauling_recipes.py            # write what is missing
    python qr_append_hauling_recipes.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written, only missing rows
are appended and only the two item rows are rewritten; the rest of each file
stays byte for byte as it was. Afterwards qr_update.run() imports the tables.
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

SECTION = "Hauling (2026-12-22)"
NODE = "TN_PRIM_HAULING"

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [
    ["RC_HAND_TRAVOIS", "EQP_TRAVOIS x1",
     "MAT_BRANCH x12; MAT_RAW_HIDE x1; MAT_BINDING_ROPE x3",
     "20s", "Hand", NODE, SECTION],
    ["RC_HAND_DRAG_SLED", "EQP_DRAG_SLED x1",
     "MAT_GLASSBARK_PLANK x8; MAT_BRANCH x4; MAT_BINDING_ROPE x2",
     "30s", "Hand", NODE, SECTION],
]

# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    [NODE, NODE, "Hauling", "T0_Primitive", "Materials", "TN_PRIM_CORDAGE", "", "0",
     "RC_HAND_TRAVOIS+RC_HAND_DRAG_SLED",
     "Field Notes: what a back cannot carry, a rope can drag. A travois wants a hide, a drag sled wants planks.",
     "MAT_BRANCH"],
]

# ItemId -> cells of its row, by column name.
ITEM_CELLS = {
    "EQP_TRAVOIS": {
        "Where to Find / Source": "Crafted in the hands",
        "Crafted At": "Hand",
        "Recipe Unlocked By": NODE,
        "Notes / Primary Use": "Primitive drag-haul solution for bulk goods and carcass quarters. "
                               "Set it down, load up to 80 kg, crouch and press F to take the rope.",
        "Referenced In": "Recipe Output: RC_HAND_TRAVOIS",
    },
    "EQP_DRAG_SLED": {
        "Where to Find / Source": "Crafted in the hands",
        "Crafted At": "Hand",
        "Recipe Unlocked By": NODE,
        "Notes / Primary Use": "Used to haul quartered megafauna yields and other bulk loads. "
                               "Set it down, load up to 130 kg, crouch and press F to take the rope.",
        "Referenced In": "Recipe Output: RC_HAND_DRAG_SLED",
    },
}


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
    print("[hauling] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added",
        len(rows) - len(missing)))
    return len(missing)


def _item_cells(check):
    text = _read(ITEMS_CSV)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0]]))
    changed, found = 0, set()
    for i, line in enumerate(lines):
        item = line.split(",", 1)[0]
        if item not in ITEM_CELLS:
            continue
        found.add(item)
        row = next(csv.reader([line]))
        want = list(row)
        for column, cell in ITEM_CELLS[item].items():
            want[header.index(column)] = cell
        if want != row:
            lines[i] = _line(want, "")
            changed += 1
    for item in sorted(set(ITEM_CELLS) - found):
        print("[hauling] ERR: {} is not in DT_Items_Master.csv".format(item))
    if changed and not check:
        with open(ITEMS_CSV, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[hauling] DT_Items_Master.csv: {} row(s) {}".format(changed, "stale" if check else "updated"))
    return changed + len(set(ITEM_CELLS) - found)


def verify():
    """Every id named here is real, every new thing has its other rows."""
    ok = True

    def bad(text):
        nonlocal ok
        ok = False
        print("[hauling] ERR: " + text)

    items = {r[0] for r in csv.reader(io.StringIO(_read(ITEMS_CSV))) if r}
    stats = {r[0] for r in csv.reader(io.StringIO(_read(STATS_CSV))) if r}
    recipes = {r[0]: r for r in csv.reader(io.StringIO(_read(RECIPES_CSV))) if r}
    nodes = {r[1]: r for r in csv.reader(io.StringIO(_read(TECHNODES_CSV))) if len(r) > 1}
    for rid, out, inputs, _t, _s, unlock, _src in RECIPES:
        if rid not in recipes:
            bad("{} missing".format(rid))
            continue
        for token in [out] + inputs.split(";"):
            item = token.strip().rsplit(" x", 1)[0]
            if item not in items or item not in stats:
                bad("{} names {}, which has no item or stats row".format(rid, item))
        if unlock not in nodes or rid not in nodes[unlock][8].split("+"):
            bad("{} is not unlocked by {}".format(rid, unlock))
    for row in TECH:
        for need in filter(None, row[5].split("+")):
            if need not in nodes:
                bad("{} needs unknown node {}".format(row[1], need))
        for need in filter(None, row[10].split("+")):
            if need not in items:
                bad("{} needs unknown discovery {}".format(row[1], need))
    print("[hauling] verify: {}".format("ok" if ok else "FAILED"))
    return ok


def main(check=False):
    pending = _append(RECIPES_CSV, RECIPES, 0, check)
    pending += _append(TECHNODES_CSV, TECH, 1, check)
    pending += _item_cells(check)
    if check and pending:
        print("[hauling] {} change(s) pending; run without --check".format(pending))
        return False
    return verify()


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
