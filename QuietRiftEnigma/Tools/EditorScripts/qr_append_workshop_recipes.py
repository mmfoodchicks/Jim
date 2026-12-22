"""
qr_append_workshop_recipes.py -- what the Polymer Vat and the Remnant Printer
make (workshop pass, 2026-12-22, Audits/2026-12-22/26_workshop.md).

Both stations stand in the design's station table (Field Manual Table 10) and
had no recipe, so their goods were made elsewhere: polymer and rubber goods at
the Chem Bench, remnant-grade gear at a Remnant Lathe the design does not know.

  DT_Recipes.csv       MOVED: the station (and research) cell of those rows
                       POURS: two new rows, a bigger batch at the vat
  DT_Items_Master.csv  the "crafted at" cells of the items that moved

One Polymer Sheet and one Sealant Tube can still be made at the Chem Bench
(Field Manual Table 21 puts them there, and the vat itself is built from four
sheets and two tubes). The vat pours several at once. The batch sizes and times
are ours; no pour gives more mass than goes in (test_progression.py).

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_workshop_recipes.py            # write what is missing
    python qr_append_workshop_recipes.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written and only the rows
named here change; the rest of each file stays byte for byte as it was.
Afterwards qr_update.run() imports the tables.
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

RECIPES_CSV = os.path.join(DATA, "DT_Recipes.csv")
ITEMS_CSV   = os.path.join(DATA, "DT_Items_Master.csv")
STATS_CSV   = os.path.join(DATA, "DT_ItemStats.csv")

SECTION = "Workshop (2026-12-22)"
VAT, PRINTER = "Polymer Vat", "Remnant Printer"
FAB = "Remnant Systems Fab"

# RecipeId, Output, Inputs, Time, Building / Station Required, Unlocked By, Source Section
POURS = [
    ["RC_MAT_POLYMER_SHEET_POUR", "MAT_POLYMER_SHEET x4",
     "MAT_POLYMER_FLAKES x12; MAT_WAX_CLUMP x2; CON_SOLVENT_BOTTLE x1",
     "200s", VAT, "Polymers", SECTION],
    ["RC_CMP_SEALANT_TUBE_POUR", "CMP_SEALANT_TUBE x3",
     "MAT_POLYMER_FLAKES x6; MAT_WAX_CLUMP x2; MAT_PITCH_JAR x2; MAT_GLASS_TUBE x3",
     "200s", VAT, "Polymers", SECTION],
]

# RecipeId -> (station, research or None to keep the research it has).
# Vat: "Polymer/rubber composites, sealants, liners". Printer: "Remnant-grade
# parts", opened by Remnant Systems Fab.
MOVED = {
    "RC_CMP_CABLE_TIE_BUNDLE":  (VAT, None),
    "RC_CMP_HEATSHRINK_SLEEVE": (VAT, None),
    "RC_CMP_WIRE_SLEEVE":       (VAT, None),
    "RC_CMP_GASKET_SHEET":      (VAT, None),
    "RC_CMP_O_RING_KIT":        (VAT, None),
    "REC_013":                  (VAT, None),   # Shot Hull Set
    "RC_EQP_SEALED_SUIT":       (VAT, None),
    "RC_WPN_REMNANT_SWORD":     (PRINTER, FAB),
    "RC_WPN_REMNANT_AXE":       (PRINTER, FAB),
    "RC_WPN_REMNANT_SPEAR":     (PRINTER, FAB),
    "RC_WPN_PLASMA_SHIELD":     (PRINTER, FAB),
    "RC_ARM_REMNANT_HELM":      (PRINTER, FAB),
    "RC_ARM_REMNANT_CHEST":     (PRINTER, FAB),
    "RC_ARM_REMNANT_LEGS":      (PRINTER, FAB),
}

# Items whose master row names the station that makes them.
AT_VAT = ["CMP_CABLE_TIE_BUNDLE", "CMP_HEATSHRINK_SLEEVE", "CMP_WIRE_SLEEVE",
          "CMP_GASKET_SHEET", "CMP_O_RING_KIT", "CMP_SHOT_HULL_SET", "EQP_SEALED_SUIT"]
AT_BOTH = ["MAT_POLYMER_SHEET", "CMP_SEALANT_TUBE"]
ITEM_CELLS = {}
for _id in AT_VAT:
    ITEM_CELLS[_id] = {"Where to Find / Source": "Crafted at: " + VAT, "Crafted At": VAT}
for _id in AT_BOTH:
    ITEM_CELLS[_id] = {"Where to Find / Source": "Crafted at: Chem Bench or " + VAT,
                       "Crafted At": "Chem Bench, " + VAT}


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
    print("[workshop] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added",
        len(rows) - len(missing)))
    return len(missing)


def _set_cells(path, cells, check):
    """Rewrite named cells of named rows (key = first column)."""
    text = _read(path)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0].lstrip("\ufeff")]))
    changed, found = 0, set()
    for i, line in enumerate(lines):
        key = line.split(",", 1)[0]
        if key not in cells:
            continue
        found.add(key)
        row = next(csv.reader([line]))
        want = list(row)
        for column, cell in cells[key].items():
            want[header.index(column)] = cell
        if want != row:
            lines[i] = _line(want, "")
            changed += 1
    for key in sorted(set(cells) - found):
        print("[workshop] ERR: {} is not in {}".format(key, os.path.basename(path)))
    if changed and not check:
        with open(path, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[workshop] {}: {} row(s) {}".format(os.path.basename(path), changed,
                                               "stale" if check else "updated"))
    return changed + len(set(cells) - found)


def _moved_cells():
    out = {}
    for rid, (station, research) in MOVED.items():
        out[rid] = {"Building / Station Required": station}
        if research:
            out[rid]["Unlocked By"] = research
    return out


def verify():
    ok = True
    items = {r[0] for r in csv.reader(io.StringIO(_read(ITEMS_CSV))) if r}
    stats = {r[0] for r in csv.reader(io.StringIO(_read(STATS_CSV))) if r}
    recipes = {r[0]: r for r in csv.reader(io.StringIO(_read(RECIPES_CSV))) if r}
    for row in POURS:
        if recipes.get(row[0]) != row:
            print("[workshop] ERR: {} is missing or differs".format(row[0]))
            ok = False
        for token in [row[1]] + row[2].split(";"):
            item = token.strip().rsplit(" x", 1)[0]
            if item not in items or item not in stats:
                print("[workshop] ERR: {} names {}, which has no item or stats row".format(row[0], item))
                ok = False
    for rid, (station, research) in MOVED.items():
        row = recipes.get(rid)
        if not row or row[4] != station or (research and row[5] != research):
            print("[workshop] ERR: {} is not at the {}".format(rid, station))
            ok = False
    print("[workshop] verify: {}".format("ok" if ok else "FAILED"))
    return ok


def main(check=False):
    pending = _append(RECIPES_CSV, POURS, 0, check)
    pending += _set_cells(RECIPES_CSV, _moved_cells(), check)
    pending += _set_cells(ITEMS_CSV, ITEM_CELLS, check)
    if check and pending:
        print("[workshop] {} change(s) pending; run without --check".format(pending))
        return False
    return verify()


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
