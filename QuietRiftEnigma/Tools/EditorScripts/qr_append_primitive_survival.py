"""
qr_append_primitive_survival.py -- the primitive survival tier's data rows
(2026-12-11): sticks / stones / fiber -> cordage, knapped flakes, hafted
stone tools, crafted in the hands (Station.Hand).

Per the recipe + research mirror rule, every item here moves with its
recipe AND its research node in the same commit:

  DT_Items_Master.csv  MAT_BRANCH (Stick), TOL_STONE_FLAKE, TOL_STONE_PICK
  DT_Recipes.csv       RC_HAND_* (station "Hand")
  DT_TechNodes.csv     TN_PRIM_CORDAGE / KNAPPING / HAFTING / FIRE
                       (Field Notes: unlocked by HANDLING items -- the new
                       RequiredDiscoveries column) and TN_TAILORING_T0..T2
                       (the "Tailoring T0/T1/T2" the recipe table names but
                       no node ever defined)

The C++ side mirrors these: UQRCraftingComponent::GetBuiltinRecipes and
UQRResearchComponent::AppendBuiltinPrimitiveNodes ship the same ids so the
tier works before the tables are re-imported; imported rows win.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_primitive_survival.py
Or inside UE:
    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_append_primitive_survival.py').read())
    main()

Idempotent: rows that already exist (matched by id) are skipped; pass
--replace to overwrite them. Then re-import with
qr_import_datatables.run(overwrite=True) (or qr_setup_survival.run()).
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

ITEMS_CSV     = os.path.join(DATA, "DT_Items_Master.csv")
RECIPES_CSV   = os.path.join(DATA, "DT_Recipes.csv")
TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")

SECTION = "Primitive Survival (2026-12-11)"


# ── Items ───────────────────────────────────────────────────────────
# Header: ItemId,Item,Category,Tier,Rarity,How to Obtain,
#         Where to Find / Source,Crafted At,Recipe Unlocked By,
#         Notes / Primary Use,Source Section,Referenced In
def _item_rows():
    return [
        ["MAT_BRANCH", "Stick", "Material", "0", "Common", "Found / Drops",
         "Found via: Node_Sticks, any tree by hand", "", "—",
         "Handles, hafts, kindling. The first thing a survivor picks up.",
         SECTION, "Recipe Input: RC_HAND_WOOD_CLUB | Recipe Input: RC_HAND_STONE_AXE"],
        ["TOL_STONE_FLAKE", "Sharp Stone Flake", "Tool", "0", "Common", "Crafted",
         "Crafted by hand", "Hand", "TN_PRIM_KNAPPING",
         "A knapped sparkstone edge. Works as a knife: strips bark and resin, cuts fiber.",
         SECTION, "Recipe Output: RC_HAND_STONE_FLAKE"],
        ["TOL_STONE_PICK", "Stone Pick", "Tool", "0", "Common", "Crafted",
         "Crafted by hand", "Hand", "TN_PRIM_HAFTING",
         "A stone head lashed to a stick. Mines ore veins and outcrops.",
         SECTION, "Recipe Output: RC_HAND_STONE_PICK"],
    ]


# ── Recipes ─────────────────────────────────────────────────────────
# Header: RecipeId,Output,Inputs,Time,Building / Station Required,
#         Unlocked By,Source Section
def _recipe_rows():
    def R(rid, out, qty, inputs, secs, node):
        return [rid, "{} ×{}".format(out, qty), inputs, "{}s".format(secs), "Hand", node, SECTION]
    return [
        R("RC_HAND_BINDING_ROPE", "MAT_BINDING_ROPE", 1, "MAT_FIBER_BUNDLE x3", 3, "TN_PRIM_CORDAGE"),
        R("RC_HAND_STONE_FLAKE",  "TOL_STONE_FLAKE",  1,
          "MAT_SPARKSTONE_SHARD x1; MAT_STONE_CHUNK x1", 4, "TN_PRIM_KNAPPING"),
        R("RC_HAND_WOOD_CLUB",    "WPN_WOOD_CLUB",    1,
          "MAT_BRANCH x4; MAT_BINDING_ROPE x1", 5, "TN_PRIM_CORDAGE"),
        R("RC_HAND_STONE_AXE",    "WPN_STONE_AXE",    1,
          "MAT_BRANCH x2; MAT_STONE_CHUNK x2; MAT_BINDING_ROPE x1", 8, "TN_PRIM_HAFTING"),
        R("RC_HAND_STONE_PICK",   "TOL_STONE_PICK",   1,
          "MAT_BRANCH x2; MAT_STONE_CHUNK x3; MAT_BINDING_ROPE x1", 8, "TN_PRIM_HAFTING"),
        R("RC_HAND_STONE_SPEAR",  "WPN_STONE_SPEAR",  1,
          "MAT_BRANCH x4; MAT_SPARKSTONE_SHARD x1; MAT_BINDING_ROPE x1", 8, "TN_PRIM_HAFTING"),
    ]


# ── Tech nodes ──────────────────────────────────────────────────────
# Header: ---,TechNodeId,DisplayName,Tier,Family,Prerequisites,
#         RequiredReferenceComponentId,ResearchPointsRequired,
#         UnlockedRecipeIds,Notes,RequiredDiscoveries
DISCOVERIES_COL = "RequiredDiscoveries"


def _tech_rows():
    def T(tid, name, tier, family, prereq, points, unlocks, notes, discover=""):
        return [tid, tid, name, tier, family, prereq, "", points, unlocks, notes, discover]
    return [
        T("TN_PRIM_CORDAGE", "Cordage", "T0_Primitive", "Materials", "", 0,
          "RC_HAND_BINDING_ROPE+RC_HAND_WOOD_CLUB+RC_HAND_BANDAGE+RC_HAND_SPLINT",
          "Field Notes: handle plant fiber. Twisted fiber holds a knot.",
          "MAT_FIBER_BUNDLE"),
        T("TN_PRIM_KNAPPING", "Knapping", "T0_Primitive", "Materials", "", 0,
          "RC_HAND_STONE_FLAKE",
          "Field Notes: handle stone and sparkstone. Struck sparkstone flakes to a razor edge.",
          "MAT_STONE_CHUNK+MAT_SPARKSTONE_SHARD"),
        T("TN_PRIM_HAFTING", "Hafting", "T0_Primitive", "Materials",
          "TN_PRIM_CORDAGE+TN_PRIM_KNAPPING", 0,
          "RC_HAND_STONE_AXE+RC_HAND_STONE_PICK+RC_HAND_STONE_SPEAR",
          "Field Notes: tie a stone head to a stick and you have an axe, a pick or a spear.",
          "MAT_BRANCH"),
        T("TN_PRIM_FIRE", "Firecraft", "T0_Primitive", "Materials", "", 0,
          "RC_HAND_RESIN_TORCH",
          "Field Notes: sparkstone, dry fiber and sticks make fire. Unlocks the Cookfire.",
          "MAT_SPARKSTONE_SHARD+MAT_BRANCH+MAT_FIBER_BUNDLE"),
        T("TN_TAILORING_T0", "Tailoring", "T0_Primitive", "Materials",
          "TN_PRIM_CORDAGE", 40, "",
          "Cloth, thread, buckles and packs from fiber at the Camp Workbench."),
        T("TN_TAILORING_T1", "Tailoring T1", "T1_Basic", "Materials",
          "TN_TAILORING_T0", 150, "",
          "Jackets, warm linings and a sewing kit."),
        T("TN_TAILORING_T2", "Tailoring T2", "T2_Intermediate", "Materials",
          "TN_TAILORING_T1", 300, "RC_EQP_SEALED_SUIT",
          "Load-bearing rigs, insulated layers and a suit that keeps bad air and dust off the skin."),
    ]


def _line_ending(path):
    with open(path, "rb") as f:
        head = f.read(65536)
    return "\r\n" if b"\r\n" in head else "\n"


def _read(path):
    with open(path, "r", newline="", encoding="utf-8-sig") as f:
        return list(csv.reader(f))


def _write(path, rows, eol):
    # Keep the file's own line endings: a CRLF rewrite turns a 3-row
    # append into a whole-file diff.
    with open(path, "w", newline="", encoding="utf-8") as f:
        csv.writer(f, lineterminator=eol).writerows(rows)


def _append(path, new_rows, key_col, replace, ensure_col=None):
    if not os.path.isfile(path):
        print("[primitive] ERR: {} not found".format(path))
        return 0
    eol = _line_ending(path)
    rows = _read(path)
    header = rows[0]
    if ensure_col and ensure_col not in header:
        header.append(ensure_col)
        for r in rows[1:]:
            if r:
                r.extend([""] * (len(header) - len(r)))
        print("[primitive] {}: added column {}".format(os.path.basename(path), ensure_col))
    width = len(header)
    new_ids = {nr[key_col] for nr in new_rows}
    existing = {r[key_col] for r in rows[1:] if r and len(r) > key_col}
    keep = [header] + [r for r in rows[1:] if r and (not replace or r[key_col] not in new_ids)]
    added = replaced = 0
    for nr in new_rows:
        nr = (nr + [""] * width)[:width]
        if nr[key_col] in existing:
            if not replace:
                continue
            replaced += 1
        else:
            added += 1
        keep.append(nr)
    _write(path, keep, eol)
    print("[primitive] {}: +{} added, {} replaced".format(os.path.basename(path), added, replaced))
    return added + replaced


def main(replace=False):
    _append(ITEMS_CSV, _item_rows(), key_col=0, replace=replace)
    _append(RECIPES_CSV, _recipe_rows(), key_col=0, replace=replace)
    _append(TECHNODES_CSV, _tech_rows(), key_col=1, replace=replace, ensure_col=DISCOVERIES_COL)
    print("[primitive] done. Re-import: qr_import_datatables.run(overwrite=True)")


if __name__ == "__main__":
    main(replace=("--replace" in sys.argv))
