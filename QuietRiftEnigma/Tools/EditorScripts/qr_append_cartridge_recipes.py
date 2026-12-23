"""
qr_append_cartridge_recipes.py -- rough and match cartridges (2026-12-23,
Audits/2026-12-22/26_workshop.md, part E).

The rounds themselves are the same items as before. How well they are loaded
is decided by the recipe (QRCartridgeRules.h): one whose id ends in _ROUGH makes
dirty rounds, one that ends in _MATCH (and Marksman Rounds, REC_018) makes match
rounds, every other makes good ones. So no item and no stats row is new:

  DT_Recipes.csv    four rough recipes at the Camp Workbench, three match
                    recipes at the Armory Bench
  DT_TechNodes.csv  TN_AMMO_RELOADING, which unlocked nothing, unlocks the
                    rough ones; the match ones hang on the Ammo research that
                    was there (RS_AMMO_T2, RS_AMMO_T3)

Rough: no casing set, no press, half a batch, and charcoal for powder. Match:
the casing set of a full batch gives half as many, from dearer parts. The
amounts are ours; test_dismantle.py proves that no round of making them and
taking them apart gains anything.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_cartridge_recipes.py            # write what is missing
    python qr_append_cartridge_recipes.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written, only missing rows
are appended and only the one node is rewritten; the rest of each file stays
byte for byte as it was. Afterwards qr_update.run() imports the tables.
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

SECTION = "Cartridge quality (2026-12-23)"
NODE = "TN_AMMO_RELOADING"

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
RECIPES = [
    ["RC_AMO_PISTOL_ROUGH", "AMO_PISTOL x15",
     "MAT_SCRAP_METAL x1; MAT_STRIKE_CHIP x1; MAT_CHARCOAL_CHUNK x1",
     "60s", "Camp Workbench", NODE, SECTION],
    ["RC_AMO_SMG_ROUGH", "AMO_SMG x15",
     "MAT_SCRAP_METAL x1; MAT_STRIKE_CHIP x1; MAT_CHARCOAL_CHUNK x1",
     "60s", "Camp Workbench", NODE, SECTION],
    ["RC_AMO_RIFLE_ROUGH", "AMO_RIFLE x10",
     "MAT_SCRAP_METAL x1; MAT_STRIKE_CHIP x1; MAT_CHARCOAL_CHUNK x2",
     "70s", "Camp Workbench", NODE, SECTION],
    ["RC_AMO_SHOTGUN_ROUGH", "AMO_SHOTGUN x6",
     "MAT_SCRAP_METAL x1; MAT_GLASS_SHARD x1; MAT_STRIKE_CHIP x1; MAT_CHARCOAL_CHUNK x1",
     "60s", "Camp Workbench", NODE, SECTION],
    ["RC_AMO_PISTOL_MATCH", "AMO_PISTOL x15",
     "CMP_PISTOL_CASING_SET x1; MAT_MAGNET_INGOT x1; MAT_STRIKE_CHIP x2; MAT_PITCH_JAR x1; MAT_CLEAR_GRIT x2",
     "150s", "Armory Bench", "RS_AMMO_T2", SECTION],
    ["RC_AMO_RIFLE_MATCH", "AMO_RIFLE x10",
     "CMP_RIFLE_CASING_SET x1; MAT_MAGNET_INGOT x1; MAT_STRIKE_CHIP x2; MAT_FLUX_PEBBLE x1; MAT_CLEAR_GRIT x2",
     "160s", "Armory Bench", "RS_AMMO_T2", SECTION],
    ["RC_AMO_SNIPER_MATCH", "AMO_SNIPER x5",
     "CMP_SNIPER_CASING_SET x1; MAT_MAGNET_INGOT x1; MAT_VOIDFILAMENT_STRAND x1; MAT_STRIKE_CHIP x2; "
     "MAT_FROSTSPARK_CRYSTAL x1; MAT_CLEAR_GRIT x2",
     "210s", "Armory Bench", "RS_AMMO_T3", SECTION],
]

# The node's cells, by column name. UnlockedRecipeIds is added to, not replaced.
UNLOCKS = [r[0] for r in RECIPES if r[5] == NODE]
OLD_NOTES = "RCP_AMMO_SMG_BASIC+further ammo recipes"
NOTES = ("Loading rounds by hand at the Camp Workbench: scrap, sparks and charcoal. "
         "They are cheap, and they foul the gun and jam it.")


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
    print("[cartridges] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added",
        len(rows) - len(missing)))
    return len(missing)


def _node(check):
    text = _read(TECHNODES_CSV)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0]]))
    recipes, notes, key = (header.index(c) for c in ("UnlockedRecipeIds", "Notes", "TechNodeId"))
    changed = 0
    for i, line in enumerate(lines[1:], 1):
        if NODE not in line:
            continue
        row = next(csv.reader([line]))
        if len(row) <= key or row[key] != NODE:
            continue
        want = list(row)
        ids = [r for r in row[recipes].split("+") if r]
        want[recipes] = "+".join(ids + [r for r in UNLOCKS if r not in ids])
        if want[notes] == OLD_NOTES:
            want[notes] = NOTES
        if want != row:
            lines[i] = _line(want, "")
            changed += 1
    if changed and not check:
        with open(TECHNODES_CSV, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[cartridges] DT_TechNodes.csv: {} row(s) {}".format(changed, "stale" if check else "updated"))
    return changed


def verify():
    """Every id named here is real and every recipe hangs on research."""
    ok = True

    def bad(text):
        nonlocal ok
        ok = False
        print("[cartridges] ERR: " + text)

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
        if unlock == NODE and rid not in nodes.get(NODE, [""] * 11)[8].split("+"):
            bad("{} is not unlocked by {}".format(rid, NODE))
    print("[cartridges] verify: {}".format("ok" if ok else "FAILED"))
    return ok


def main(check=False):
    pending = _append(RECIPES_CSV, RECIPES, 0, check)
    pending += _node(check)
    if check and pending:
        print("[cartridges] {} change(s) pending; run without --check".format(pending))
        return False
    return verify()


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
