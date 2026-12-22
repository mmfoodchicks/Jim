"""
qr_append_food_safety_recipes.py -- table rows for the cure against parasites
and for dried food (food safety pass, 2026-12-22,
Audits/2026-12-22/20_food_safety.md).

Per the project policy an item, its recipe, its research entry and its stats
row move together:

  MED_ANTIPARASITIC  the one new medicine (QRSicknessRules.h)
      DT_Recipes.csv    RC_MED_ANTIPARASITIC   Cookfire
      DT_TechNodes.csv  TN_MEDICINE_PARASITES  new, after Fauna Ecology
  FOD_DRIED_SLICES   dried tubers and mushrooms; dried meat is the old jerky
      DT_Recipes.csv    RC_FOD_DRIED_SLICES    Cookfire; the drying rack makes
                                               them too (QRFoodStoreRules.h)
      DT_TechNodes.csv  TN_FOOD_BASICS         one more recipe

It also brings the words of three medicines and three projects up to date.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_food_safety_recipes.py            # write what is missing
    python qr_append_food_safety_recipes.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written; only missing rows
are added and only the cells named here are changed. Afterwards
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

SECTION = "Food safety (2026-12-22)"
NODE = "TN_MEDICINE_PARASITES"

# Full paths as constants: Tools/Tests/test_editor_scripts.py points them at copies.
ITEMS   = os.path.join(DATA, "DT_Items_Master.csv")
RECIPES = os.path.join(DATA, "DT_Recipes.csv")
TECH    = os.path.join(DATA, "DT_TechNodes.csv")
STATS   = os.path.join(DATA, "DT_ItemStats.csv")

# file -> (column of the id, rows)
ROWS = {
    # ItemId, Item, Category, Tier, Rarity, How to Obtain, Where to Find / Source,
    # Crafted At, Recipe Unlocked By, Notes / Primary Use, Source Section, Referenced In
    ITEMS: (0, [
        ["MED_ANTIPARASITIC", "Antiparasitic", "Medical", "1", "Uncommon", "Crafted", "Crafted at: Cookfire",
         "Cookfire", NODE, "Drives out parasites from raw meat and wet lowland plants, also before they are felt.",
         SECTION, "Recipe Output: RC_MED_ANTIPARASITIC"],
        ["FOD_DRIED_SLICES", "Dried Slices", "Food", "0", "Common", "Crafted", "Drying Rack; crafted at: Cookfire",
         "Cookfire", "TN_FOOD_BASICS", "Tubers or mushrooms cut thin and dried. They keep for weeks.",
         SECTION, "Recipe Output: RC_FOD_DRIED_SLICES"],
    ]),
    # RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
    RECIPES: (0, [
        ["RC_MED_ANTIPARASITIC", "MED_ANTIPARASITIC x1", "MAT_BITTER_CRYSTAL x2; MAT_SMOKEBARK_RESIN x1",
         "45s", "Cookfire", NODE, SECTION],
        ["RC_FOD_DRIED_SLICES", "FOD_DRIED_SLICES x1", "FOD_LATTICE_TUBER x2; MAT_WOOD_ASH_BAG x1",
         "60s", "Cookfire", "TN_FOOD_BASICS", SECTION],
    ]),
    # ---, TechNodeId, DisplayName, Tier, Family, Prerequisites, RequiredReferenceComponentId,
    # ResearchPointsRequired, UnlockedRecipeIds, Notes, RequiredDiscoveries
    TECH: (1, [
        [NODE, NODE, "Parasites and Cures", "T1_Basic", "Medicine", "TN_ECOLOGY_FAUNA", "", "60", "RC_MED_ANTIPARASITIC",
         "What lives in raw meat from the wet lowland and what drives it out.", ""],
    ]),
    # ItemId, MassKg, VolumeL, Stack, GridW, GridH, ... CalRaw, CalCook, WaterML, RawRisk, SpoilHours ... Source.
    # Two tubers of 0.6 kg lose their water; what is left feeds a little less than the same two roasted.
    STATS: (0, [
        ["MED_ANTIPARASITIC", "0.1", "0.16", "10", "1", "1"] + [""] * 17 + ["set"],
        ["FOD_DRIED_SLICES", "0.2", "0.24", "20", "1", "1"] + [""] * 7 + ["400", "400", "0", "0", "480"] + [""] * 5 + ["set"],
    ]),
}

# Words that no longer say what the thing does: file -> id -> column -> text.
CELLS = {
    ITEMS: {
        "MED_NULLMINT":   {"Notes / Primary Use": "Ends a mild poisoning and the sickness from raw water, and eases a worse poisoning."},
        "MED_ANTITOXIN":  {"Notes / Primary Use": "Ends any poisoning and restores some health."},
        "MED_ANTIBIOTIC": {"Notes / Primary Use": "Ends infections and the sickness from spoiled food."},
    },
    TECH: {
        "TN_FOOD_BASICS": {"Notes": "What people know about a food shows on its card. Unlocks the Drying Rack in build mode, and dried slices."},
        "TN_AGRICULTURE_T1": {"Notes": "Enables farm plots, seed planting, crop mutation research. Unlocks the Sealed Food Crate in build mode."},
    },
}
# Added to what a cell says already.
ALSO = {
    TECH: {
        "TN_FOOD_BASICS": {"UnlockedRecipeIds": ("+", "RC_FOD_DRIED_SLICES")},
        "TN_POWER_T2":    {"Notes": (" ", "Also the Cold Store for food.")},
    },
}


def _of(table, path):
    """The entry for a file, wherever the file lies."""
    return {os.path.basename(k): v for k, v in table.items()}.get(os.path.basename(path), {})


def _read(path):
    with open(path, "r", newline="", encoding="utf-8") as f:
        return f.read()


def _line(row):
    buf = io.StringIO()
    csv.writer(buf, lineterminator="").writerow(row)
    return buf.getvalue()


def _update(path, check):
    key, rows = _of(ROWS, path)
    name = os.path.basename(path)
    text = _read(path)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    if lines[-1] == "":
        lines.pop()
    header = next(csv.reader([lines[0]]))
    have = {}
    for i, line in enumerate(lines[1:], 1):
        row = next(csv.reader([line]))
        if len(row) > key:
            have[row[key]] = (i, row)

    changed = 0
    for table, more in ((_of(CELLS, path), False), (_of(ALSO, path), True)):
        for item, cells in table.items():
            if item not in have:
                print("[food] ERR: {} is not in {}".format(item, name))
                changed += 1
                continue
            i, row = have[item]
            want = list(row)
            for column, cell in cells.items():
                at = header.index(column)
                if not more:
                    want[at] = cell
                elif cell[1] not in want[at]:
                    want[at] = want[at] + cell[0] + cell[1] if want[at] else cell[1]
            if want != row:
                lines[i] = _line(want)
                have[item] = (i, want)
                changed += 1
    missing = [r for r in rows if r[key] not in have]
    for row in missing:
        assert len(row) == len(header), "{}: {} has {} cells, the header {}".format(name, row[key], len(row), len(header))
        lines.append(_line(row))
    if (changed or missing) and not check:
        with open(path, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines) + newline)
    print("[food] {}: {} row(s) {}, {} {}".format(name, len(missing), "missing" if check else "added",
                                                changed, "stale" if check else "updated"))
    return changed + len(missing)


def verify():
    """Every id named here is real, every new thing has its other rows."""
    problems = []
    items = {r[0] for r in csv.reader(io.StringIO(_read(ITEMS))) if r}
    stats = {r[0] for r in csv.reader(io.StringIO(_read(STATS))) if r}
    recipes = {r[0] for r in csv.reader(io.StringIO(_read(RECIPES))) if r}
    nodes = {r[1]: r for r in csv.reader(io.StringIO(_read(TECH))) if len(r) > 1}
    for rid, out, inputs, _t, _s, unlock, _src in _of(ROWS, RECIPES)[1]:
        if rid not in recipes:
            problems.append("{} missing".format(rid))
        for token in [out] + inputs.split(";"):
            item = token.strip().rsplit(" x", 1)[0]
            # Drops such as tree resin come from qr_seed_drop_items.py and have a stats row only.
            if item not in stats or (token == out and item not in items):
                problems.append("{} names {}, which has no item or stats row".format(rid, item))
        if unlock not in nodes or rid not in nodes[unlock][8].split("+"):
            problems.append("{} is not unlocked by {}".format(rid, unlock))
    if nodes.get(NODE, [""] * 6)[5] not in nodes:
        problems.append("{} has no known prerequisite".format(NODE))
    for text in problems:
        print("[food] ERR: " + text)
    print("[food] verify: {}".format("FAILED" if problems else "ok"))
    return not problems


def main(check=False):
    pending = sum(_update(path, check) for path in (ITEMS, STATS, RECIPES, TECH))
    if check and pending:
        print("[food] {} change(s) pending; run without --check".format(pending))
        return False
    return verify()


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
