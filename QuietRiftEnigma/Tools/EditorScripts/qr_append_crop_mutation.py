"""
qr_append_crop_mutation.py -- recipe + research rows for the Earth crop
and its mutant cultivar (Master GDD section 16, Merge Patch v1.17).

The items themselves are already in DT_Items_Master.csv (FOD_POTATO_EARTH,
FOD_POTATO_MUTATED); the farm bed turns one into the other
(AQRFarmPlotActor, QRCropRules.h). Per the project policy an item never
floats without a recipe and a research node, so this adds:

  DT_Recipes.csv    RC_FOD_POTATO_STEW          potato -> Tuber Stew
                    RC_FOD_MUTANT_POTATO_STEW   mutant potato, long boil
  DT_TechNodes.csv  TN_FARM_EARTH_CROPS         Field Notes: handle a potato
                    TN_FARM_MUTANT_CULTIVAR     study a mutated potato
  DT_Items_Master.csv  the two potato rows' "Referenced In" cells

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_crop_mutation.py            # append what is missing
    python qr_append_crop_mutation.py --check    # change nothing, verify

Idempotent: rows that already exist (matched by id) are skipped. Rows are
appended in place, so the rest of each file stays byte-for-byte as it was.
Afterwards, in the UE Python console:
    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_import_datatables.py').read())
    run(overwrite=True)
    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_seed_master_items.py').read())
    run()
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

SOURCE = "Crop mutation (auto-seeded)"

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [
    ["RC_FOD_POTATO_STEW", "FOD_TUBER_STEW x1",
     "FOD_POTATO_EARTH x2; FOD_RUSTCAP_CAP x1; MAT_SOUR_BRINE_JAR x1",
     "66s", "Cookfire", "TN_FARM_EARTH_CROPS", SOURCE],
    # No shortcut back to a clean potato: the mutant is food with a cost
    # (three for one stew, twice the boil).
    ["RC_FOD_MUTANT_POTATO_STEW", "FOD_TUBER_STEW x1",
     "FOD_POTATO_MUTATED x3; MAT_SOUR_BRINE_JAR x1",
     "132s", "Cookfire", "TN_FARM_MUTANT_CULTIVAR", SOURCE],
]

# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    ["TN_FARM_EARTH_CROPS", "TN_FARM_EARTH_CROPS", "Earth Crops", "T0_Primitive",
     "Agriculture", "", "", "0", "RC_FOD_POTATO_STEW",
     "Field Notes: handle a potato. Earth crops stay safe until local biology gets into the bed.",
     "FOD_POTATO_EARTH"],
    ["TN_FARM_MUTANT_CULTIVAR", "TN_FARM_MUTANT_CULTIVAR", "Mutant Cultivar Study", "T1_Basic",
     "Agriculture", "TN_FARM_EARTH_CROPS", "", "40", "RC_FOD_MUTANT_POTATO_STEW",
     "Study a potato that turned in the bed. A long boil makes it worth eating.",
     "FOD_POTATO_MUTATED"],
]

# ItemId -> text the "Referenced In" cell must contain.
ITEM_REFS = {
    "FOD_POTATO_EARTH":   "Recipe Input: RC_FOD_POTATO_STEW",
    "FOD_POTATO_MUTATED": "Recipe Input: RC_FOD_MUTANT_POTATO_STEW",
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
        if not text.endswith(("\n", "\r")):
            text += newline
        text += "".join(_line(r, newline) for r in missing)
        with open(path, "w", newline="", encoding="utf-8") as f:
            f.write(text)
    print("[crop] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added",
        len(rows) - len(missing)))
    return len(missing)


def _item_refs(check):
    text = _read(ITEMS_CSV)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0]]))
    ref_col = header.index("Referenced In")
    changed = 0
    found = set()
    for i, line in enumerate(lines):
        item = line.split(",", 1)[0]
        if item not in ITEM_REFS:
            continue
        found.add(item)
        row = next(csv.reader([line]))
        want = ITEM_REFS[item]
        if want in row[ref_col]:
            continue
        keep = row[ref_col] if row[ref_col] not in ("", "Changelog addition") else ""
        row[ref_col] = (keep + " | " + want) if keep else want
        lines[i] = _line(row, "")
        changed += 1
    for item in ITEM_REFS:
        if item not in found:
            print("[crop] ERR: {} is not in DT_Items_Master.csv".format(item))
    if changed and not check:
        with open(ITEMS_CSV, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[crop] DT_Items_Master.csv: {} reference cell(s) {}".format(
        changed, "stale" if check else "updated"))
    return changed + (len(ITEM_REFS) - len(found))


def verify():
    """Every file still parses with one width, and every id a new row
    names is a real id."""
    ok = True
    for path in (RECIPES_CSV, TECHNODES_CSV, ITEMS_CSV):
        rows = list(csv.reader(io.StringIO(_read(path))))
        widths = {len(r) for r in rows if r}
        if len(widths) != 1:
            print("[crop] ERR: {} has rows of {} different widths".format(os.path.basename(path), sorted(widths)))
            ok = False
    items = {r[0] for r in csv.reader(io.StringIO(_read(ITEMS_CSV)))}
    recipes = {r[0]: r for r in csv.reader(io.StringIO(_read(RECIPES_CSV)))}
    # Flora ids the older recipe rows already name (FOD_RUSTCAP_CAP) are
    # resolved by qr_import_datatables.py, not by the master table.
    mine = {r[0] for r in RECIPES}
    for rid, row in recipes.items():
        if rid not in mine:
            items.update(t.strip().rsplit(" ×", 1)[0] for t in row[2].split(";"))
    nodes = {r[1]: r for r in csv.reader(io.StringIO(_read(TECHNODES_CSV)))}
    for rid, out, inputs, _t, _s, unlock, _src in RECIPES:
        if rid not in recipes:
            print("[crop] ERR: {} missing".format(rid)); ok = False; continue
        for token in [out] + inputs.split(";"):
            item = token.strip().rsplit(" x", 1)[0]
            if item not in items:
                print("[crop] ERR: {} names unknown item {}".format(rid, item)); ok = False
        if unlock not in nodes or rid not in nodes[unlock][8].split("+"):
            print("[crop] ERR: {} is not unlocked by {}".format(rid, unlock)); ok = False
    for row in TECH:
        if row[1] not in nodes:
            print("[crop] ERR: {} missing".format(row[1])); ok = False; continue
        for pre in filter(None, row[5].split("+")):
            if pre not in nodes:
                print("[crop] ERR: {} needs unknown node {}".format(row[1], pre)); ok = False
        for found in filter(None, row[10].split("+")):
            if found not in items:
                print("[crop] ERR: {} needs unknown discovery {}".format(row[1], found)); ok = False
    print("[crop] verify: {}".format("ok" if ok else "FAILED"))
    return ok


def main(check=False):
    pending = _append(RECIPES_CSV, RECIPES, 0, check)
    pending += _append(TECHNODES_CSV, TECH, 1, check)
    pending += _item_refs(check)
    if check and pending:
        print("[crop] {} change(s) pending; run without --check".format(pending))
        return False
    ok = verify()
    if not check:
        print("[crop] done. Re-import the tables in UE: qr_import_datatables.run(overwrite=True)")
    return ok


if __name__ == "__main__":
    sys.exit(0 if main(check=("--check" in sys.argv)) else 1)
