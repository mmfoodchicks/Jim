"""
qr_append_fauna_rows.py -- table rows for the twelve animals added on
2026-12-22 (Audits/2026-12-22/14_missing_animals.md).

Herdling milk is the one thing they give that did not exist. Per the project
policy an item, its numbers, its recipe and its research entry move together:

  DT_Items_Master.csv      FOD_HERDLING_MILK
  DT_ItemStats.csv         FOD_HERDLING_MILK   220 kcal and 13 hours before it
                           turns are the bestiary's numbers, the rest is ours
  DT_Recipes.csv           RC_FOD_MILK_PORRIDGE  grain boiled in milk, no brine
  DT_TechNodes.csv         TN_FARM_HERDLING_MILK  Field Notes: handle the milk
  DT_MissionTemplates.csv  one errand for milk, two hunts, two field studies

The porridge cannot weigh more than what goes into it (1.2 of 1.2 kg;
test_progression.py checks that).

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_fauna_rows.py            # write what is missing
    python qr_append_fauna_rows.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written; rows that are
there already are left alone. Afterwards qr_update.run() imports the tables.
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
MISSIONS_CSV  = os.path.join(DATA, "DT_MissionTemplates.csv")

SECTION = "Animals (2026-12-22)"
MILK = "FOD_HERDLING_MILK"
NODE = "TN_FARM_HERDLING_MILK"

# ItemId, Item, Category, Tier, Rarity, How to Obtain, Where to Find / Source,
# Crafted At, Recipe Unlocked By, Notes / Primary Use, Source Section, Referenced In
ITEMS = [
    [MILK, "Herdling Milk", "Food", "0", "Uncommon", "Milked",
     "F on a living ANI_MILKBLADDER_HERDLING, about once a day each", "", "",
     "Sweet and almost as thick as gel. Drink it, or boil grain in it at a Cookfire. It turns within half a day.",
     SECTION, "Recipe Input: RC_FOD_MILK_PORRIDGE"],
]

# DT_ItemStats.csv cells by column; the rest of the row stays empty.
STATS = {
    MILK: {"MassKg": "0.6", "VolumeL": "0.6", "Stack": "6", "GridW": "1", "GridH": "1",
           "CalRaw": "220", "CalCook": "220", "WaterML": "350", "RawRisk": "0.05", "SpoilHours": "13",
           "Source": "GDD"},
}

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [
    ["RC_FOD_MILK_PORRIDGE", "FOD_HOT_PORRIDGE x2",
     "FOD_REED_GRAIN x3; FOD_HERDLING_MILK x1",
     "72s", "Cookfire", NODE, SECTION],
]

# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    [NODE, NODE, "Herdling Milk", "T0_Primitive", "Agriculture", "", "", "0",
     "RC_FOD_MILK_PORRIDGE",
     "Field Notes: walk up to a Milkbladder Herdling and milk it. Grain boiled in milk needs no brine.",
     MILK],
]

# ---, Family, DisplayName, Description, TargetId, TargetQuantity, RewardXP
# Animals of the outer ring, where a new game starts, except the hounds:
# they hold the wet lowland one band further in.
MISSIONS = [
    ["PMT_FETCH_MILK", "FetchItem", "Fresh Milk",
     "The cook wants herdling milk. Walk up to a Milkbladder slowly and it stands still. Each gives some about once a day.",
     MILK, "3", "50"],
    ["PMT_HUNT_CRACKRUNNER", "KillTarget", "Rolling Trouble",
     "Crackrunners keep rolling through the drying racks. Thin them out. They are slow uphill.",
     "ANI_CRACKRUNNER", "3", "55"],
    ["PMT_HUNT_HOUNDS", "KillTarget", "Quiet the Pools",
     "Silt hounds hold the pools of the wet lowland, further in from the rim. Break a pack.",
     "PRD_SILT_HOUNDS", "3", "90"],
    ["PMT_STUDY_LANTERN", "ResearchItem", "Field Notes: Bone Lantern",
     "A cold blue light drifts over the ground at night. Find out what carries it and log it in the codex.",
     "ANI_BONE_LANTERN", "1", "50"],
    ["PMT_STUDY_TETHERBACK", "ResearchItem", "Field Notes: Tetherback",
     "Someone saw a calm animal with a back like a rack. Log it in the codex. It could carry our stone.",
     "ANI_TETHERBACK_PACKGRAZER", "1", "60"],
]

# ItemId -> text the "Referenced In" cell must contain.
ITEM_REFS = {"FOD_HOT_PORRIDGE": "Recipe Output: RC_FOD_MILK_PORRIDGE"}


def _read(path):
    with open(path, "r", newline="", encoding="utf-8") as f:
        return f.read()


def _line(row, newline):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=newline).writerow(row)
    return buf.getvalue()


def _report(path, count, total, check):
    print("[fauna] {}: {} {}, {} already present".format(
        os.path.basename(path), count, "missing" if check else "added", total - count))
    return count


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
    return _report(path, len(missing), len(rows), check)


def _stats(check):
    """DT_ItemStats.csv is kept in the order of its ids."""
    text = _read(STATS_CSV)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0].lstrip("\ufeff")]))
    have = {line.split(",", 1)[0] for line in lines}
    missing = [i for i in STATS if i not in have]
    for item in missing:
        cells = dict(STATS[item], ItemId=item)
        assert set(cells) <= set(header), "unknown stat column for " + item
        at = next((n for n, line in enumerate(lines) if n and line and line.split(",", 1)[0] > item), None)
        if at is None:
            at = len(lines) - 1 if lines[-1] == "" else len(lines)
        lines.insert(at, _line([cells.get(c, "") for c in header], ""))
    if missing and not check:
        with open(STATS_CSV, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    return _report(STATS_CSV, len(missing), len(STATS), check)


def _item_refs(check):
    text = _read(ITEMS_CSV)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    column = next(csv.reader([lines[0]])).index("Referenced In")
    changed = 0
    for i, line in enumerate(lines):
        want = ITEM_REFS.get(line.split(",", 1)[0])
        if not want:
            continue
        row = next(csv.reader([line]))
        if want in row[column]:
            continue
        row[column] = row[column] + " | " + want if row[column] else want
        lines[i] = _line(row, "")
        changed += 1
    if changed and not check:
        with open(ITEMS_CSV, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    return changed


def verify():
    """Every id named here is real, every new thing has its other rows."""
    ok = True

    def bad(text):
        nonlocal ok
        ok = False
        print("[fauna] ERR: " + text)

    def rows(path):
        return [r for r in csv.reader(io.StringIO(_read(path))) if r]

    for path in (RECIPES_CSV, TECHNODES_CSV, ITEMS_CSV, STATS_CSV, MISSIONS_CSV):
        widths = {len(r) for r in rows(path)}
        if len(widths) != 1:
            bad("{} has rows of {} different widths".format(os.path.basename(path), sorted(widths)))
    items = {r[0] for r in rows(ITEMS_CSV)}
    stats = {r[0] for r in rows(STATS_CSV)}
    recipes = {r[0] for r in rows(RECIPES_CSV)}
    nodes = {r[1]: r for r in rows(TECHNODES_CSV)}
    missions = {r[0] for r in rows(MISSIONS_CSV)}
    for item in STATS:
        if item not in items or item not in stats:
            bad("{} has no item row or no stats row".format(item))
    for rid, out, inputs, _t, _s, unlock, _src in RECIPES:
        for token in [out] + inputs.split(";"):
            item = token.strip().rsplit(" x", 1)[0]
            if item not in stats:   # grain is a drop: numbers, but no sheet row
                bad("{} names {}, which has no numbers".format(rid, item))
        if rid not in recipes or unlock not in nodes or rid not in nodes[unlock][8].split("+"):
            bad("{} is missing or not unlocked by {}".format(rid, unlock))
    for row in MISSIONS:
        if row[0] not in missions:
            bad("{} missing".format(row[0]))
        if row[1] == "FetchItem" and row[4] not in items:
            bad("{} asks for unknown item {}".format(row[0], row[4]))
    print("[fauna] verify: {}".format("ok" if ok else "FAILED"))
    return ok


def main(check=False):
    pending = _append(ITEMS_CSV, ITEMS, 0, check)
    pending += _stats(check)
    pending += _append(RECIPES_CSV, RECIPES, 0, check)
    pending += _append(TECHNODES_CSV, TECH, 1, check)
    pending += _append(MISSIONS_CSV, MISSIONS, 0, check)
    pending += _item_refs(check)
    if check and pending:
        print("[fauna] {} change(s) pending; run without --check".format(pending))
        return False
    return verify()


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
