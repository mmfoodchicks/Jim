"""
qr_append_defence_nodes.py -- the research row for the sentry turret
(advanced defences, 2026-12-23, Audits/2026-12-22/23_base_defence.md).

Build pieces are no items, so there is no item row and no recipe row:

  DT_TechNodes.csv  TN_SENTRY_T4  opens the Sentry Turret in build mode

Its price and the gate itself are the PL_SENTRY_TURRET_T4 row of DEFENCE_PIECES
in qr_seed_data_tables.py and of AQRDefencePiece::Plans. The gun nest hangs on
the Field Manual's Firearms research (RS_FIREARMS_T2), which is there already.

The encyclopedia calls a turret tier 4 and wants advanced defences late. What
has to be known before it is ours: the guns (Firearms 2), a signal and the
power behind it (Communications 3, which needs Power 2), and one encrypted
core to study, the part that tells a face it knows from one it does not.

Run from a shell (NOT inside UE -- writes the CSV directly):
    cd D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts
    python qr_append_defence_nodes.py            # write what is missing
    python qr_append_defence_nodes.py --check    # change nothing, verify

Idempotent. The file is read at the moment it is written and only a missing
row is appended. Afterwards qr_update.run() imports the table.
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

TECHNODES_CSV = os.path.join(DATA, "DT_TechNodes.csv")

NODE = "TN_SENTRY_T4"

# ---, TechNodeId, DisplayName, Tier, Family, Prerequisites,
# RequiredReferenceComponentId, ResearchPointsRequired, UnlockedRecipeIds,
# Notes, RequiredDiscoveries
TECH = [
    [NODE, NODE, "Sentry Guns", "T4_Remnant", "Military", "RS_FIREARMS_T2+TN_COMMS_T3",
     "REF_ENCRYPTED_CORE_CAPSULE", "500", "",
     "A gun that knows your people from raiders. Unlocks the Sentry Turret in build mode. "
     "It needs power, rifle rounds and care.", ""],
]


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
    print("[defence] {}: {} {}, {} already present".format(
        os.path.basename(path), len(missing), "missing" if check else "added",
        len(rows) - len(missing)))
    return len(missing)


def main(check=False):
    pending = _append(TECHNODES_CSV, TECH, 1, check)
    if check and pending:
        print("[defence] {} change(s) pending; run without --check".format(pending))
        return False
    return True


if __name__ == "__main__":
    sys.exit(0 if main("--check" in sys.argv) else 1)
