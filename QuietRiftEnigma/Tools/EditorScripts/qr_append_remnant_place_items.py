"""
qr_append_remnant_place_items.py -- what the Remnant sites give now that they
are places (2026-12-22, Audits/2026-12-22/28_remnants_and_endings.md).

The design document names a power core and a thermal stabilizer for the
Cinderjaw Engine and language fragments for the Still Choir. None of the three
had an item. They are found, not made, so they have no recipe:

  TEC_LANGUAGE_FRAGMENT   read at a site's heart; with three of them learned a
                          waking site can be spoken to, which calms it
  TEC_THERMAL_STABILIZER  carried, it takes most of the heat of a hot site;
                          set in a relay, it keeps that site from overclocking
  TEC_REMNANT_POWER_CORE  set in a relay, it doubles what the relay gives and
                          keeps the site warm; lying in the colony it draws
                          raids

  DT_Items_Master.csv  the three rows, and where the Remnant Module lies
  DT_ItemStats.csv     their weights and sizes (ours)

What lies where is in QRRemnantRules.h.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_remnant_place_items.py            # write what is missing
    python qr_append_remnant_place_items.py --check    # change nothing, verify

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

ITEMS_CSV = os.path.join(DATA, "DT_Items_Master.csv")
STATS_CSV = os.path.join(DATA, "DT_ItemStats.csv")

SECTION = "Remnant sites (2026-12-22)"


def _found(name, tier, rarity, where, use):
    return {
        "Item": name, "Category": "Tech", "Tier": tier, "Rarity": rarity,
        "How to Obtain": "Found / Drops", "Where to Find / Source": where,
        "Recipe Unlocked By": "\u2014", "Notes / Primary Use": use, "Source Section": SECTION,
    }


# one of the paths above -> (key column, {key: {column: cell}}). A key that has
# no row gets one.
WANT = {
    "ITEMS_CSV": (0, {
        "TEC_LANGUAGE_FRAGMENT": _found(
            "Language Fragment", "4", "Prototype", "Remnant sites, most of them at the Still Choir",
            "A splinter with marks that repeat. Read it at the heart of a Remnant site. "
            "Three of them are enough to speak to a site and calm it."),
        "TEC_THERMAL_STABILIZER": _found(
            "Thermal Stabilizer", "4", "Prototype", "Remnant sites: the Cinderjaw Engine, the Coiled Chamber",
            "Evens out heat. Carried, it takes most of the heat of a hot site. "
            "Set in a relay, it keeps that site from overclocking."),
        "TEC_REMNANT_POWER_CORE": _found(
            "Remnant Power Core", "6", "Remnant", "The heart of the Cinderjaw Engine",
            "Still running, on nothing anybody can find. Set in a relay, it doubles what the relay gives. "
            "Other camps notice where one is kept."),
        "TEC_REMNANT_MODULE": {
            "Where to Find / Source": "The heart of the Still Choir and of the Coiled Chamber",
        },
    }),
    "STATS_CSV": (0, {
        "TEC_LANGUAGE_FRAGMENT": {
            "MassKg": "0.15", "VolumeL": "0.1", "Stack": "20", "GridW": "1", "GridH": "1", "Source": "set"},
        "TEC_THERMAL_STABILIZER": {
            "MassKg": "2.2", "VolumeL": "1.8", "Stack": "2", "GridW": "1", "GridH": "2", "Source": "set"},
        "TEC_REMNANT_POWER_CORE": {
            "MassKg": "6", "VolumeL": "5", "Stack": "1", "GridW": "2", "GridH": "2", "Source": "set"},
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
    print("[remnant items] {}: {} row(s) {}".format(os.path.basename(path), changed, "to change" if check else "changed"))
    return changed


def main(check=False):
    pending = sum(_table(globals()[name], col, rows, check) for name, (col, rows) in WANT.items())
    return not (check and pending)


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
