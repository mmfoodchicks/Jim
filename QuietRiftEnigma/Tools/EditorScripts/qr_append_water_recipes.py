"""
qr_append_water_recipes.py -- the canteen's item row, recipe and research
entry (water feature W2, 2026-12-10 audit, Audits/2026-12-10/07-10_agreed.md).

Mirror rule (CLAUDE.md): an item, its recipe and its research entry move
together. This writes all three, idempotently:

  DT_Items_Master.csv  EQP_CANTEEN, "Canteen", Equipment (the asset itself
                       is a Tool, made by qr_seed_items.py's borrowed-mesh
                       list with LiquidCapacityML = 1000)
  DT_Recipes.csv       RC_EQP_CANTEEN: Raw Hide x2 + Smokebark Resin x1 +
                       Fiber Bundle x2, 30 s, Camp Workbench, Unlocked By
                       "Camp" (RS_CAMP_T0, the start-unlocked node)
  DT_Research.csv      the Camp row's Unlocks gains "Recipes: Canteen"

Every input is a real id with a world source: MAT_RAW_HIDE (wildlife
DeathDrops), MAT_SMOKEBARK_RESIN (Smokebark trees, in every surface biome
and the starter cluster), MAT_FIBER_BUNDLE (fiber nodes).

A survival New Game also starts with one canteen holding 500 mL of safe
water (AQRGameMode, fresh-game branch).

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_water_recipes.py

--replace overwrites matching rows. Then in UE: qr_seed_items run() (the
canteen asset) and qr_import_datatables run(overwrite=True).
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
RECIPES_CSV  = os.path.join(DATA, "DT_Recipes.csv")
MASTER_CSV   = os.path.join(DATA, "DT_Items_Master.csv")
RESEARCH_CSV = os.path.join(DATA, "DT_Research.csv")

DASH = "\u2014"   # the em dash the design rows use for "none"


def _master_rows():
    # ItemId,Item,Category,Tier,Rarity,How to Obtain,Where to Find / Source,
    # Crafted At,Recipe Unlocked By,Notes / Primary Use,Source Section,Referenced In
    return [["EQP_CANTEEN", "Canteen", "Equipment", "0", "Common", "Crafted",
             "Crafted at: Camp Workbench; one in the survival starter kit",
             "Camp Workbench", "Camp", "Use",
             "Water feature W2 (2026-12-10 audit)", "Recipe Output: RC_EQP_CANTEEN"]]


def _recipe_rows():
    # RecipeId,Output,Inputs,Time,Building / Station Required,Unlocked By,Source Section
    return [["RC_EQP_CANTEEN", "EQP_CANTEEN x1",
             "MAT_RAW_HIDE x2; MAT_SMOKEBARK_RESIN x1; MAT_FIBER_BUNDLE x2",
             "30s", "Camp Workbench", "Camp", "Water feature W2 (auto-seeded)"]]


def _read(path):
    with open(path, "rb") as f:
        eol = "\r\n" if b"\r\n" in f.read() else "\n"   # keep the file's line ending
    with open(path, "r", newline="", encoding="utf-8") as f:
        return list(csv.reader(f)), eol


def _write(path, rows, eol):
    with open(path, "w", newline="", encoding="utf-8") as f:
        csv.writer(f, lineterminator=eol).writerows(rows)


def _append_csv(path, new_rows, key_col, replace):
    if not os.path.isfile(path):
        print("ERR: {} not found".format(path))
        return 0
    rows, eol = _read(path)
    new_keys = {nr[key_col] for nr in new_rows}
    existing = {r[key_col] for r in rows[1:] if r and len(r) > key_col}
    if replace:
        keep = [rows[0]] + [r for r in rows[1:] if not r or r[key_col] not in new_keys]
        _write(path, keep + list(new_rows), eol)
        print("[water] {}: replaced {} rows".format(os.path.basename(path), len(new_rows)))
        return len(new_rows)
    # Append only: rewriting the whole file re-quotes untouched rows.
    todo = [nr for nr in new_rows if nr[key_col] not in existing]
    if todo:
        with open(path, "rb") as f:
            data = f.read()
        buf = io.StringIO()
        csv.writer(buf, lineterminator=eol).writerows(todo)
        with open(path, "ab") as f:
            if data and not data.endswith(b"\n"):
                f.write(eol.encode("utf-8"))
            f.write(buf.getvalue().encode("utf-8"))
    print("[water] {}: +{} rows".format(os.path.basename(path), len(todo)))
    return len(todo)


def _add_camp_unlock():
    """Camp row's Unlocks gains 'Recipes: Canteen' (segments split on '|')."""
    if not os.path.isfile(RESEARCH_CSV):
        print("ERR: {} not found".format(RESEARCH_CSV))
        return
    rows, eol = _read(RESEARCH_CSV)
    head = rows[0]
    try:
        c_name, c_tier, c_unl = head.index("Research"), head.index("Tier"), head.index("Unlocks")
    except ValueError:
        print("ERR: DT_Research.csv header changed: {}".format(head))
        return
    for r in rows[1:]:
        if len(r) <= c_unl or r[c_name].strip() != "Camp" or r[c_tier].strip() != "0":
            continue
        segs = [s.strip() for s in r[c_unl].split("|") if s.strip()]
        for i, seg in enumerate(segs):
            name, _, body = seg.partition(":")
            if name.strip().lower() != "recipes":
                continue
            items = [x.strip() for x in body.split(",") if x.strip()]
            if "Canteen" in items:
                print("[water] DT_Research.csv: Camp already unlocks Canteen")
                return
            segs[i] = "Recipes: " + ", ".join(items + ["Canteen"])
            break
        else:
            segs.append("Recipes: Canteen")
        r[c_unl] = " | ".join(segs)
        _write(RESEARCH_CSV, rows, eol)
        print("[water] DT_Research.csv: Camp -> {}".format(r[c_unl]))
        return
    print("ERR: no Camp tier-0 row in DT_Research.csv")


def main(replace=False):
    _append_csv(MASTER_CSV, _master_rows(), key_col=0, replace=replace)
    _append_csv(RECIPES_CSV, _recipe_rows(), key_col=0, replace=replace)
    _add_camp_unlock()
    print("[water] done. In UE: qr_seed_items run(), then "
          "qr_import_datatables run(overwrite=True).")


if __name__ == "__main__":
    main(replace=("--replace" in sys.argv))
