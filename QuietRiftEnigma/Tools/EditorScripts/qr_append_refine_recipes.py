"""
qr_append_refine_recipes.py -- renewable "refine" recipes for materials
the research graph spends but nothing in the game produced.

Slice 6 diff review (F6D-2): with only the sources the C++ really spawns,
30 of 59 research nodes were unreachable. Cut Stone Block, Pitch Jar,
Lime Powder, Glass Dust, Glass Bottle, Sour Brine Jar and the two ingots
existed as items (DT_Items_Master "Found via: Process_* / Refine_From_*")
but had no recipe and no world source.

The bootstrap copies come from crash loot (QRWorldGenSpawner.cpp); these
recipes make them renewable once the station is up:

  Camp Workbench  Stone Chunk x4                     -> Cut Stone Block x1
  Camp Workbench  Tar Glob x3 + Binding Clay x1      -> Pitch Jar x1
  Camp Workbench  Bitter Crystal x2 + Glass Bottle x1 -> Sour Brine Jar x1
  Grinder         Stone Chunk x3                     -> Lime Powder x1
  Grinder         Glass Shard x2                     -> Glass Dust x2
  Kiln Furnace    Glass Dust x3 + Flux Pebble x1     -> Glass Bottle x2
  Anvil Forge     Sunwire Vein x3 + Charcoal x1      -> Sunwire Ingot x1
  Anvil Forge     Magnet Grain x3 + Charcoal x1      -> Magnet Ingot x1

Root-material pass (same review, follow-up): the remaining recipe roots
that the master sheet lists as "Refine_From_* / Process_* / POI_Wreck"
but nothing produced:

  Camp Workbench  Fiber Bundle x3                    -> Cloth Patch x1
  Camp Workbench  Raw Hide x2 + Bitter Crystal x1    -> Leather Sheet x1
  Grinder         Frostspark Nodule x2               -> Frostspark Crystal x1
  Chem Bench      Resin Nodule x2 + Tar Glob x1      -> Rubber Strip x2
  Chem Bench      Tar Glob x2 + Resin Nodule x1      -> Polymer Flakes x2

(Rubber Strip / Polymer Flakes / Cloth Patch also drop from wreck loot.)

"Unlocked By" is "-" (station-gated only, like the other basic refine
rows), so no DT_TechNodes change is needed. Every input is a real id with
a world source (stone / tar / brine / vitrified / sunwire / magnet nodes,
crash loot) or another row here.

Run from a shell (NOT inside UE -- writes the CSV directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_refine_recipes.py

Idempotent; --replace overwrites matching rows. Then run
qr_import_datatables run(overwrite=True) in UE.
"""

import csv
import os
import sys

try:
    HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:   # exec(open(...).read()) inside UE has no __file__
    import unreal
    HERE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                        "Tools", "EditorScripts")
DATA = os.path.normpath(os.path.join(HERE, "..", "..", "Content", "QuietRift", "Data"))
RECIPES_CSV = os.path.join(DATA, "DT_Recipes.csv")

UNLOCK_NONE = "\u2014"   # the em dash the design rows use for "no node"


def _r(rid, out, qty, ingredients, time_s, station):
    return [rid, "{} x{}".format(out, qty), ingredients, "{}s".format(time_s),
            station, UNLOCK_NONE, "Refine pass (auto-seeded)"]


def _recipe_rows():
    return [
        _r("RC_MAT_STONE_BLOCK",    "MAT_STONE_BLOCK",    1,
           "MAT_STONE_CHUNK x4", 30, "Camp Workbench"),
        _r("RC_MAT_PITCH_JAR",      "MAT_PITCH_JAR",      1,
           "MAT_TAR_GLOB x3; MAT_CLAY_BINDING x1", 40, "Camp Workbench"),
        _r("RC_MAT_SOUR_BRINE_JAR", "MAT_SOUR_BRINE_JAR", 1,
           "MAT_BITTER_CRYSTAL x2; MAT_GLASS_BOTTLE x1", 30, "Camp Workbench"),
        _r("RC_MAT_LIME_POWDER",    "MAT_LIME_POWDER",    1,
           "MAT_STONE_CHUNK x3", 45, "Grinder"),
        _r("RC_MAT_GLASS_DUST",     "MAT_GLASS_DUST",     2,
           "MAT_GLASS_SHARD x2", 40, "Grinder"),
        _r("RC_MAT_GLASS_BOTTLE",   "MAT_GLASS_BOTTLE",   2,
           "MAT_GLASS_DUST x3; MAT_FLUX_PEBBLE x1", 60, "Kiln Furnace"),
        _r("RC_MAT_SUNWIRE_INGOT",  "MAT_SUNWIRE_INGOT",  1,
           "MAT_SUNWIRE_VEIN x3; MAT_CHARCOAL_CHUNK x1", 80, "Anvil Forge"),
        _r("RC_MAT_MAGNET_INGOT",   "MAT_MAGNET_INGOT",   1,
           "MAT_MAGNET_GRAIN x3; MAT_CHARCOAL_CHUNK x1", 80, "Anvil Forge"),
        _r("RC_MAT_CLOTH_PATCH",    "MAT_CLOTH_PATCH",    1,
           "MAT_FIBER_BUNDLE x3", 30, "Camp Workbench"),
        _r("RC_MAT_LEATHER_SHEET",  "MAT_LEATHER_SHEET",  1,
           "MAT_RAW_HIDE x2; MAT_BITTER_CRYSTAL x1", 60, "Camp Workbench"),
        _r("RC_MAT_FROSTSPARK_CRYSTAL", "MAT_FROSTSPARK_CRYSTAL", 1,
           "MAT_FROSTSPARK_NODULE x2", 45, "Grinder"),
        _r("RC_MAT_RUBBER_STRIP",   "MAT_RUBBER_STRIP",   2,
           "MAT_RESIN_NODULE x2; MAT_TAR_GLOB x1", 50, "Chem Bench"),
        _r("RC_MAT_POLYMER_FLAKES", "MAT_POLYMER_FLAKES", 2,
           "MAT_TAR_GLOB x2; MAT_RESIN_NODULE x1", 50, "Chem Bench"),
    ]


def _append_csv(path, new_rows, key_col, replace):
    if not os.path.isfile(path):
        print("ERR: {} not found".format(path))
        return 0
    with open(path, "rb") as f:
        eol = "\r\n" if b"\r\n" in f.read() else "\n"   # keep the file's line ending
    with open(path, "r", newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f))
    new_keys = {nr[key_col] for nr in new_rows}
    existing = {r[key_col] for r in rows[1:] if r and len(r) > key_col}
    keep = [rows[0]] + [r for r in rows[1:]
                        if not replace or not r or r[key_col] not in new_keys]
    added = 0
    for nr in new_rows:
        if nr[key_col] in existing and not replace:
            continue
        keep.append(nr)
        added += 1
    with open(path, "w", newline="", encoding="utf-8") as f:
        csv.writer(f, lineterminator=eol).writerows(keep)
    print("[refine] {}: +{} rows".format(os.path.basename(path), added))
    return added


def main(replace=False):
    _append_csv(RECIPES_CSV, _recipe_rows(), key_col=0, replace=replace)
    print("[refine] done. Run qr_import_datatables run(overwrite=True) in UE.")


if __name__ == "__main__":
    main(replace=("--replace" in sys.argv))
