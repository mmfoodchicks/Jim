"""
qr_append_magazines.py -- table rows for spare magazines (2026-12-23,
Audits/2026-12-22/44_player_side.md).

Per the project policy an item, its recipe, its research entry, its stats row
and its text move together:

  MAG_PISTOL, MAG_SMG, MAG_RIFLE, MAG_DMR   (QRMagazineRules.h)
      DT_Recipes.csv   RC_MAG_PISTOL ... at the Armory Bench, unlocked by
                       "Magazines" like the extended magazine. The importer
                       makes that research node from the recipes.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_magazines.py            # write what is missing
    python qr_append_magazines.py --check    # change nothing, verify

Idempotent: only missing rows are added. Afterwards qr_update.run() imports
the tables.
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

SECTION = "Spare magazines (2026-12-23)"
UNLOCK = "Magazines"

# Full paths as constants: Tools/Tests/test_editor_scripts.py points them at copies.
ITEMS   = os.path.join(DATA, "DT_Items_Master.csv")
RECIPES = os.path.join(DATA, "DT_Recipes.csv")
STATS   = os.path.join(DATA, "DT_ItemStats.csv")
TEXTS   = os.path.join(DATA, "DT_ItemText.csv")

# id, name, tier, rarity, kilograms, litres, cells high, rivets, seconds, text
MAGAZINES = [
    ("MAG_PISTOL", "Pistol Magazine", "1", "Common",   "0.2",  "0.1",  "1", False, "60s",
     "A spare magazine for the service pistol. It holds 15 rounds. Fill it before you need it."),
    ("MAG_SMG",    "SMG Magazine",    "2", "Uncommon", "0.25", "0.16", "2", True,  "80s",
     "A spare magazine for the compact submachine gun. It holds 30 rounds."),
    ("MAG_RIFLE",  "Carbine Magazine", "2", "Uncommon", "0.25", "0.18", "2", True, "80s",
     "A spare magazine for the carbine. It holds 30 rounds."),
    ("MAG_DMR",    "Marksman Magazine", "3", "Rare",   "0.28", "0.2",  "2", True,  "90s",
     "A spare magazine for the marksman's rifle. It holds 20 rounds."),
]


def rows(path):
    name = os.path.basename(path)
    out = []
    for mag, title, tier, rarity, mass, litres, high, rivets, seconds, text in MAGAZINES:
        if name == "DT_Items_Master.csv":
            out.append([mag, title, "Attachment", tier, rarity, "Crafted; POI salvage", "Gun lockers; crafted at: Armory Bench",
                        "Armory Bench", UNLOCK, text, SECTION, "Recipe Output: RC_" + mag])
        elif name == "DT_Recipes.csv":
            out.append(["RC_" + mag, mag + " x1", "CMP_MAG_BODY x1; CMP_SPRING_COIL x1" + ("; CMP_RIVET_SET x1" if rivets else ""),
                        seconds, "Armory Bench", UNLOCK, SECTION])
        elif name == "DT_ItemStats.csv":
            out.append([mag, mass, litres, "1", "1", high] + [""] * 17 + ["set"])
        elif name == "DT_ItemText.csv":
            out.append([mag, text])
    return out


def _read(path):
    with open(path, "r", newline="", encoding="utf-8") as f:
        return f.read()


def _line(row):
    buf = io.StringIO()
    csv.writer(buf, lineterminator="").writerow(row)
    return buf.getvalue()


def _update(path, check):
    name = os.path.basename(path)
    text = _read(path)
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    if lines[-1] == "":
        lines.pop()
    header = next(csv.reader([lines[0]]))
    have = {next(csv.reader([line]))[0] for line in lines[1:] if line}
    missing = [r for r in rows(path) if r[0] not in have]
    for row in missing:
        assert len(row) == len(header), "{}: {} has {} cells, the header {}".format(name, row[0], len(row), len(header))
        lines.append(_line(row))
    if missing and not check:
        with open(path, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines) + newline)
    print("[magazines] {}: {} row(s) {}".format(name, len(missing), "missing" if check else "added"))
    return len(missing)


def main(check=False):
    pending = sum(_update(path, check) for path in (ITEMS, STATS, RECIPES, TEXTS))
    if check and pending:
        print("[magazines] {} row(s) missing; run without --check".format(pending))
        return False
    return True


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
