"""
qr_append_sealed_suit.py -- the Sealed Suit, and the Thermal Underlayer as
something you can wear (locked rooms in wrecks, 2026-12-22,
Audits/2026-12-22/22_wreck_rooms.md).

The locked rooms ask for four things: air (Filter Respirator, was there),
warmth (Thermal Underlayer, was an item nobody could put on) and a whole skin
against contamination and radiation, which the design documents name but give
no item for. That is the suit.

  DT_Items_Master.csv  EQP_SEALED_SUIT; what the underlayer is for
  DT_ItemStats.csv     the suit's numbers; the underlayer goes on the legs,
                       wears out and is patched with cloth
  DT_Recipes.csv       RC_EQP_SEALED_SUIT at the Polymer Vat
  DT_TechNodes.csv     TN_TAILORING_T2 unlocks it (that node unlocked nothing)

What the gear does in a bad room is in QRHazardRules.h.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_sealed_suit.py            # write what is missing
    python qr_append_sealed_suit.py --check    # change nothing, verify

Idempotent: only missing rows go in and only the cells named here change.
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

ITEMS_CSV     = os.path.join(DATA, "DT_Items_Master.csv")
STATS_CSV     = os.path.join(DATA, "DT_ItemStats.csv")
RECIPES_CSV   = os.path.join(DATA, "DT_Recipes.csv")
TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")

SECTION = "Locked rooms (2026-12-22)"
NODE = "TN_TAILORING_T2"

# one of the paths above -> (key column, {key: {column: cell}}). A key that has
# no row gets one.
WANT = {
    "ITEMS_CSV": (0, {
        "EQP_SEALED_SUIT": {
            "Item": "Sealed Suit", "Category": "Equipment", "Tier": "3", "Rarity": "Rare",
            "How to Obtain": "Crafted", "Where to Find / Source": "Crafted at: Polymer Vat",
            "Crafted At": "Polymer Vat", "Recipe Unlocked By": NODE,
            "Notes / Primary Use": "Worn on the chest. Keeps contamination off the skin and stops most of the "
                                   "radiation of a cracked core. No armor, and it does not clean the air: "
                                   "wear a respirator with it.",
            "Source Section": SECTION, "Referenced In": "Recipe Output: RC_EQP_SEALED_SUIT",
        },
        "EQP_THERMAL_UNDERLAYER": {
            "Notes / Primary Use": "Worn on the legs, under everything else. Keeps the cold out of the bones "
                                   "in frozen rooms and bad weather.",
        },
    }),
    "STATS_CSV": (0, {
        "EQP_SEALED_SUIT": {
            "MassKg": "3.4", "VolumeL": "9", "Stack": "1", "GridW": "2", "GridH": "3", "Durability": "160",
            "Wear": "Chest", "Protect": "0", "RepairWith": "CMP_SEALANT_TUBE", "RepairCount": "1",
            "RepairPct": "50", "Source": "set",
        },
        "EQP_THERMAL_UNDERLAYER": {
            "Durability": "140", "Wear": "Legs", "Protect": "0", "RepairWith": "MAT_CLOTH_PATCH",
            "RepairCount": "2", "RepairPct": "50",
        },
    }),
    "RECIPES_CSV": (0, {
        "RC_EQP_SEALED_SUIT": {
            1: "EQP_SEALED_SUIT x1",
            2: "MAT_POLYMER_SHEET x3; CMP_CLOTH_BOLT x1; CMP_GASKET_SHEET x1; CMP_SEALANT_TUBE x1; CMP_ZIPPER_KIT x1",
            3: "180s", 4: "Polymer Vat", 5: NODE, 6: SECTION,
        },
    }),
    "TECHNODES_CSV": (1, {
        NODE: {"UnlockedRecipeIds": "+RC_EQP_SEALED_SUIT",
               "Notes": "Load-bearing rigs, insulated layers and a suit that keeps bad air and dust off the skin."},
    }),
}


def _line(row):
    buf = io.StringIO()
    csv.writer(buf, lineterminator="").writerow(row)
    return buf.getvalue()


def _table(path, key_col, wanted, check):
    with open(path, "r", newline="", encoding="utf-8") as f:
        text = f.read()
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = [h.lstrip("\ufeff") for h in next(csv.reader([lines[0]]))]
    column = lambda c: c if isinstance(c, int) else header.index(c)
    changed, left = 0, dict(wanted)
    for i, line in enumerate(lines[1:], 1):
        row = next(csv.reader([line]), []) if line.count('"') % 2 == 0 else []
        cells = left.pop(row[key_col], None) if len(row) > key_col else None
        if cells is None:
            continue
        new = list(row)
        for col, cell in cells.items():
            at = column(col)
            if cell.startswith("+"):   # one more id in a list
                ids = [x for x in row[at].split("+") if x]
                new[at] = "+".join(ids if cell[1:] in ids else ids + [cell[1:]])
            else:
                new[at] = cell
        if new != row:
            lines[i] = _line(new)
            changed += 1
    for key, cells in left.items():
        new = [""] * len(header)
        new[key_col] = key
        for col, cell in cells.items():
            new[column(col)] = cell
        while lines and not lines[-1]:
            lines.pop()
        lines += [_line(new), ""]
        changed += 1
    if changed and not check:
        with open(path, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[sealed suit] {}: {} row(s) {}".format(os.path.basename(path), changed, "to change" if check else "changed"))
    return changed


def main(check=False):
    pending = sum(_table(globals()[name], col, rows, check) for name, (col, rows) in WANT.items())
    return not (check and pending)


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
