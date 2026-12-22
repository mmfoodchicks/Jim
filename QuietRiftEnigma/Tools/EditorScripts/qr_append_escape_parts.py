"""
qr_append_escape_parts.py -- the three ship parts of the escape craft and the
research that needs them (MQ_025 "Escape Hardware", 2026-12-22,
Audits/2026-12-22/17_camps_trade_endings.md).

  DT_ReferenceComponents.csv  REF_LAUNCH_DRIVE, REF_GUIDANCE_CORE, REF_CRYO_CRADLE
  DT_Items_Master.csv         the same three as items
  DT_ItemStats.csv            weight, size, stack
  DT_TechNodes.csv            TN_FLIGHT_T3, which asks for all three

They have no recipe on purpose: the sheet wants "no magic ship parts". One of
each lies in a locked room of the Engineering Core, the Command Bridge and the
MedBay wreck (QRWreckRules.h). The Escape Craft they go into is a build piece,
not an item: AQREscapeCraft::Plan and CRAFT_PIECES in qr_seed_data_tables.py.

The weights are ours. Each part can be lifted by somebody who carries nothing
else (38 kg), no two of them go in one pack, all three fit on one travois
(80 kg). Tools/Tests/escape_rules.cpp checks that.

Run from a shell (NOT inside UE -- writes the CSVs directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_escape_parts.py            # write what is missing
    python qr_append_escape_parts.py --check    # change nothing, verify

Idempotent. Every file is read at the moment it is written and only missing
rows go in; the rest of each file stays byte for byte as it was. Afterwards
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

NODE = "TN_FLIGHT_T3"
SECTION = "Main Questline MQ_025 (2026-12-22)"

# id, name, where it lies, what it is, kg, litres, cells across, cells down
PARTS = [
    ("REF_LAUNCH_DRIVE", "Launch Drive", "Engineering Core wreck, behind a locked door",
     "The main thruster of a cargo lander, still in its mounting ring. One person can just lift it. Raiders want it too.",
     "34", "48", "4", "4"),
    ("REF_GUIDANCE_CORE", "Guidance Core", "Command Bridge wreck, behind a locked door",
     "The box that kept the ship pointed where it was going. It still holds its star tables. Raiders want it too.",
     "14", "18", "3", "3"),
    ("REF_CRYO_CRADLE", "Cryo Cradle", "MedBay wreck, behind a locked door",
     "A sleeper cradle with its coolant loop and wake system whole. It keeps one person alive for years. Raiders want it too.",
     "26", "56", "3", "5"),
]

# Column name -> cell, per table. Columns not named here stay empty.
ITEMS = [{
    "ItemId": i, "Item": name, "Category": "Reference Component", "How to Obtain": "Found",
    "Where to Find / Source": where, "Notes / Primary Use": what, "Source Section": SECTION,
    "Referenced In": "Research Component: Flight Engineering",
} for i, name, where, what, _kg, _l, _w, _h in PARTS]

STATS = [{
    "ItemId": i, "MassKg": kg, "VolumeL": litres, "Stack": "1", "GridW": w, "GridH": h, "Source": "set",
} for i, _name, _where, _what, kg, litres, w, h in PARTS]

TECH = [{
    "---": NODE, "TechNodeId": NODE, "DisplayName": "Flight Engineering Tier 3", "Tier": "T3_Advanced",
    "Family": "Electronics", "Prerequisites": "TN_POWER_T2+TN_METALWORK_T2+TN_CRYO_T2",
    "RequiredReferenceComponentId": "+".join(p[0] for p in PARTS), "ResearchPointsRequired": "400",
    "Notes": "How a drive, a guidance core and a sleeper cradle work as one craft. Unlocks the Escape Craft in build mode.",
}]

# file, key column, rows, keep the file in order of its key
TABLES = [
    ("DT_ReferenceComponents.csv", "ItemId", ITEMS, False),
    ("DT_Items_Master.csv", "ItemId", ITEMS, False),
    ("DT_ItemStats.csv", "ItemId", STATS, True),
    ("DT_TechNodes.csv", "TechNodeId", TECH, False),
]


def _line(row, newline):
    buf = io.StringIO()
    csv.writer(buf, lineterminator=newline).writerow(row)
    return buf.getvalue()


def _fill(name, key, rows, ordered, check):
    path = os.path.join(DATA, name)
    with open(path, "r", newline="", encoding="utf-8") as f:
        text = f.read()
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(newline)
    header = next(csv.reader([lines[0]]))
    assert key in header, "{} has no column {}".format(name, key)
    at = header.index(key)
    have = {row[at] for row in csv.reader(lines[1:]) if len(row) > at}
    missing = [r for r in rows if r[key] not in have]
    for r in missing:
        new = _line([r.get(column, "") for column in header], "")
        if ordered:
            spot = next((i for i, old in enumerate(lines) if i and old and old.split(",", 1)[0] > r[key]), None)
            if spot is not None:
                lines.insert(spot, new)
                continue
        if lines and not lines[-1]:
            lines.insert(len(lines) - 1, new)
        else:
            lines.append(new)
    if missing and not check:
        with open(path, "w", newline="", encoding="utf-8") as f:
            f.write(newline.join(lines))
    print("[escape] {}: {} {}, {} already present".format(
        name, len(missing), "missing" if check else "added", len(rows) - len(missing)))
    return len(missing)


def run(check=False):
    return sum(_fill(name, key, rows, ordered, check) for name, key, rows, ordered in TABLES)


if __name__ == "__main__":
    only_look = "--check" in sys.argv[1:]
    left = run(check=only_look)
    sys.exit(1 if only_look and left else 0)
