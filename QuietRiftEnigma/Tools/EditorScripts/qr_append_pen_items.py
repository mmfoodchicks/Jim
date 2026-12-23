"""
qr_append_pen_items.py -- rows for keeping animals (living wilds part C,
2026-12-22, Audits/2026-12-22/25_living_wilds.md).

What a mount wears, what a wild young one is led home with, and the egg of a
kept drifter. Per the project policy an item, its recipe, its research entry
and its numbers move together:

  DT_Items_Master.csv  EQP_HOBBLE_KIT, EQP_PACK_FRAME, EQP_REINS,
                       EQP_CALM_BAND, EQP_SADDLE_FRAME, EQP_MOUNT_HARNESS,
                       EQP_HOOF_PADS, FOD_DRIFTER_EGG; new use texts for the
                       Beast Respirator and the Heavy Barding, which nothing
                       used before
  DT_ItemStats.csv     the same eight (gear weights and the egg's 140 kcal are
                       the husbandry addendum's)
  DT_Recipes.csv       RC_EQP_<each>, RC_FOD_EGG_PORRIDGE
  DT_TechNodes.csv     TN_HUSBANDRY_T1  also gates corral, trough, water, chute
                                        gate and pit (QRPenPiece.cpp)
                       TN_HUSBANDRY_T2  also gates stable and quarantine pen
                       TN_FARM_DRIFTER_EGG  Field Notes: handle an egg

Nothing weighs more than what goes into it (test_progression.py).

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_pen_items.py            # write what is missing
    python qr_append_pen_items.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written, only missing rows
are appended and only the two old gear rows are rewritten. Afterwards
qr_update.run() imports the tables.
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

SECTION = "Husbandry (2026-12-22)"
BENCH = "Camp Workbench"
T1, T2 = "TN_HUSBANDRY_T1", "TN_HUSBANDRY_T2"
EGG, EGG_NODE = "FOD_DRIFTER_EGG", "TN_FARM_DRIFTER_EGG"

# Id, name, tier, node, kg, litres, grid w, grid h, seconds, inputs, use
GEAR = [
    ("EQP_HOBBLE_KIT", "Hobble Kit", 1, T1, "1.4", "2.4", 2, 1, "45s",
     "MAT_BINDING_ROPE x2; MAT_LEATHER_SHEET x1; CMP_BUCKLE_SET x1", "set",
     "Hold it and press F on a wild young animal, or on a grown one that is too hurt to run. It follows on the rope until you let go of it in a pen."),
    ("EQP_PACK_FRAME", "Pack Frame", 1, T1, "5", "18", 2, 3, "90s",
     "MAT_GLASSBARK_PLANK x4; MAT_BINDING_ROPE x2; MAT_RAW_HIDE x1", "GDD",
     "Worn on the back of a tame Ridge Courser (60 kg) or Vaultback Dray (160 kg). Crouch and press F beside it to load."),
    ("EQP_REINS", "Reins", 1, T1, "0.8", "0.9", 1, 1, "40s",
     "MAT_LEATHER_SHEET x1; CMP_BUCKLE_SET x1", "GDD",
     "Worn on the head of a mount. It comes sooner when you whistle and takes more before it bolts."),
    ("EQP_CALM_BAND", "Calm Band", 1, T1, "0.6", "0.7", 1, 1, "40s",
     "MAT_LEATHER_SHEET x1; MED_NULLMINT x2", "GDD",
     "Worn on the head of a mount. Nullmint over the nostrils: shots and storms upset it much less."),
    ("EQP_SADDLE_FRAME", "Saddle", 2, T2, "6", "20", 2, 2, "150s",
     "CMP_LEATHER_ROLL x3; MAT_GLASSBARK_PLANK x3; CMP_BUCKLE_SET x2; CMP_RIVET_SET x1", "GDD",
     "Worn on the back of a mount. A ride upsets it half as much, and running no longer more than walking."),
    ("EQP_MOUNT_HARNESS", "Mount Harness", 2, T2, "7.5", "18", 2, 2, "150s",
     "CMP_LEATHER_ROLL x4; MAT_BINDING_ROPE x3; CMP_BUCKLE_SET x4", "GDD",
     "Worn on the back of a mount or a Tetherback. It carries 15 percent more before it slows down. It can pull a sled or a cart: lead it there and press F while crouched."),
    ("EQP_HOOF_PADS", "Hoof Pads", 2, T2, "1.2", "1.6", 2, 1, "80s",
     "MAT_RUBBER_STRIP x2; MAT_SINEW_STRAND x4", "GDD",
     "Worn on the feet of a mount. Its breath lasts a quarter longer when it runs."),
]

# ItemId, Item, Category, Tier, Rarity, How to Obtain, Where to Find / Source,
# Crafted At, Recipe Unlocked By, Notes / Primary Use, Source Section, Referenced In
ITEMS = [
    [g[0], g[1], "Equipment", str(g[2]), "Uncommon", "Crafted", "Crafted at: " + BENCH, BENCH, g[3],
     g[11], SECTION, "Recipe Output: RC_" + g[0]] for g in GEAR
] + [
    [EGG, "Drifter Egg", "Food", "0", "Uncommon", "Laid", "F on a tame ANI_NESTWEAVER_DRIFTER that has one ready", "", "",
     "Leathery, the size of a fist, mostly yolk. It keeps for days. Boil two with grain at a Cookfire.",
     SECTION, "Recipe Input: RC_FOD_EGG_PORRIDGE"],
]

# DT_ItemStats.csv cells by column; the rest of the row stays empty.
STATS = {g[0]: {"MassKg": g[4], "VolumeL": g[5], "Stack": "1", "GridW": str(g[6]), "GridH": str(g[7]), "Source": g[10]}
         for g in GEAR}
STATS[EGG] = {"MassKg": "0.3", "VolumeL": "0.35", "Stack": "12", "GridW": "1", "GridH": "1",
              "CalRaw": "90", "CalCook": "140", "WaterML": "20", "RawRisk": "0.12", "SpoilHours": "120", "Source": "GDD"}

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [["RC_" + g[0], g[0] + " x1", g[9], g[8], BENCH, g[3], SECTION] for g in GEAR] + [
    ["RC_FOD_EGG_PORRIDGE", "FOD_HOT_PORRIDGE x2", "FOD_REED_GRAIN x3; FOD_DRIFTER_EGG x2",
     "66s", "Cookfire", EGG_NODE, SECTION],
]


def _made(node):
    return "+".join("RC_" + g[0] for g in GEAR if g[3] == node)


# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    [T1, T1, "Husbandry", "T1_Basic", "Agriculture", "TN_FOOD_BASICS", "", "80", _made(T1),
     "Animals behind a fence: corral, chute gate, feed trough, water trough and sanitation pit in build mode; "
     "a hobble kit to bring them home and a frame for their backs.", ""],
    [T2, T2, "Husbandry Tier 2", "T2_Intermediate", "Agriculture", T1 + "+TN_TAILORING_T1", "", "180", _made(T2),
     "A stable with a roof and a pen to keep new animals apart, in build mode; saddle, harness and pads for a mount.", ""],
    [EGG_NODE, EGG_NODE, "Drifter Egg", "T0_Primitive", "Agriculture", "", "", "0", "RC_FOD_EGG_PORRIDGE",
     "Field Notes: a drifter that trusts you leaves its eggs with you. Grain boiled with egg needs no brine.", EGG],
]

# ItemId -> cells of its row, by column name: two things that had no use.
ITEM_CELLS = {
    "EQP_BEAST_RESPIRATOR": {
        "Notes / Primary Use": "Worn on the head of a mount. In the hazard belt an animal without one won't take another step for long; "
                               "dust and gas no longer upset it.",
    },
    "EQP_HEAVY_BARDING": {
        "Notes / Primary Use": "Plates worn on the body of a mount. Bites and shots do 40 percent less, and it has 22 kg more to carry.",
    },
}

# ItemId -> text the "Referenced In" cell must contain.
ITEM_REFS = {"FOD_HOT_PORRIDGE": "Recipe Output: RC_FOD_EGG_PORRIDGE"}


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
    print("[pens] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added", len(rows) - len(missing)))
    return len(missing)


def _stats_rows():
    header = next(csv.reader(io.StringIO(_read(STATS_CSV))))
    out = []
    for item, cells in STATS.items():
        assert set(cells) <= set(header), "unknown stats column"
        out.append([item] + [cells.get(column, "") for column in header[1:]])
    return out


def _item_cells(check):
    text = _read(ITEMS_CSV)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0]]))
    refs = header.index("Referenced In")
    changed = 0
    for i, line in enumerate(lines):
        item = line.split(",", 1)[0]
        if item not in ITEM_CELLS and item not in ITEM_REFS:
            continue
        row = next(csv.reader([line]))
        want = list(row)
        for column, cell in ITEM_CELLS.get(item, {}).items():
            want[header.index(column)] = cell
        ref = ITEM_REFS.get(item)
        if ref and ref not in want[refs]:
            want[refs] = want[refs] + " | " + ref if want[refs] else ref
        if want != row:
            lines[i] = _line(want, "")
            changed += 1
    if changed and not check:
        with open(ITEMS_CSV, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[pens] DT_Items_Master.csv: {} row(s) {}".format(changed, "stale" if check else "updated"))
    return changed


def verify():
    """Every id named here is real, every new thing has its other rows."""
    ok = True

    def bad(text):
        nonlocal ok
        ok = False
        print("[pens] ERR: " + text)

    items = {r[0] for r in csv.reader(io.StringIO(_read(ITEMS_CSV))) if r}
    stats = {r[0]: r for r in csv.reader(io.StringIO(_read(STATS_CSV))) if r}
    recipes = {r[0]: r for r in csv.reader(io.StringIO(_read(RECIPES_CSV))) if r}
    nodes = {r[1]: r for r in csv.reader(io.StringIO(_read(TECHNODES_CSV))) if len(r) > 1}

    def kilos(cell):
        total = 0.0
        for token in cell.split(";"):
            item, count = token.strip().rsplit(" x", 1)
            # Wild grain has numbers and no row of its own, as before.
            if item not in stats or (item not in items and item != "FOD_REED_GRAIN"):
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
    for row in TECH:
        for need in filter(None, row[5].split("+")):
            if need not in nodes:
                bad("{} needs {}, which is no node".format(row[1], need))
    print("[pens] " + ("all rows agree" if ok else "rows DO NOT agree"))
    return ok


def run(check=False):
    left = _append(ITEMS_CSV, ITEMS, 0, check)
    left += _append(STATS_CSV, _stats_rows(), 0, check)
    left += _append(RECIPES_CSV, RECIPES, 0, check)
    left += _append(TECHNODES_CSV, TECH, 1, check)
    left += _item_cells(check)
    return verify() and not (check and left)


if __name__ == "__main__":
    sys.exit(0 if run(check="--check" in sys.argv[1:]) else 1)
