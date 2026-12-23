"""
qr_import_leader_directives.py -- build DT_LeaderDirectives from the design
sheet and its bindings, and write the coverage report.

Two inputs in Content/QuietRift/Data:
  DT_MissionsLeaderDirectives.csv   the 124 design rows (read-only here;
                                    two title lines sit above its header)
  DT_LeaderDirectiveBindings.csv    one row per design row: either the
                                    measures that trigger and complete it,
                                    or why it is not offered

A row is offered only when its trigger, objective and requirements all
parse into measures the game really has (the list in
Source/QuietRiftEnigma/Private/QRDirectiveRules.h, read from that file so
the two cannot drift). Everything else is listed in the report as
"not offered: <reason>". Nothing is imported for those rows.

Outputs:
  Saved/QRDataTables/DT_LeaderDirectives.csv
  /Game/QuietRift/Data/DT_LeaderDirectives   (FQRLeaderDirectiveRow; editor only)
  Audits/2026-12-21/leader_directives_coverage.md

Run from the UE Python console (after compiling, so the row struct exists):
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_import_leader_directives.py').read())
  run()                  # create or replace the table

Offline (no editor) -- validate and write the report, nothing imported:
  python3 qr_import_leader_directives.py --check
"""

import csv
import io
import os
import re
import sys

try:
    import unreal
except ImportError:
    unreal = None

DATA_PKG = "/Game/QuietRift/Data"
ASSET_NAME = "DT_LeaderDirectives"
STRUCT_PATH = "/Script/QuietRiftEnigma.QRLeaderDirectiveRow"

# __file__ is not defined under exec(open(...).read()) in the editor.
if unreal is not None:
    PROJECT_DIR = os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
else:
    PROJECT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DATA_DISK = os.path.join(PROJECT_DIR, "Content", "QuietRift", "Data")
RULES_H = os.path.join(PROJECT_DIR, "Source", "QuietRiftEnigma", "Private", "QRDirectiveRules.h")
REPORT = os.path.normpath(os.path.join(PROJECT_DIR, "..", "Audits", "2026-12-21", "leader_directives_coverage.md"))

DESIGN_CSV = os.path.join(DATA_DISK, "DT_MissionsLeaderDirectives.csv")
BINDINGS_CSV = os.path.join(DATA_DISK, "DT_LeaderDirectiveBindings.csv")

# Design "LeaderType" -> the department (EQRNPCRole) whose head issues it.
LEADER_ROLE = {
    "Woodcutter Leader": "Gatherer",
    "Miner Leader": "Miner",
    "Hunter / Scout Leader": "Scout",
    "Farmer / Husbandry Leader": "Farmer",
    "Engineer Leader": "Engineer",
    "Research Leader": "Researcher",
    "Military Leader": "Guard",
    "Quartermaster / Logistics Leader": "Hauler",
    "Medical Leader": "Medic",
    "Civic / Morale Leader": "Cook",
}
# Reward focuses the game implements (UQRMissionDirector::PayDirective).
FOCUSES = {"", "TimberPriority", "RetireCondition"}

OUT_COLUMNS = ["---", "LeaderRole", "Tier", "Title", "Trigger", "Objective", "Requires",
               "PartLabels", "Concern", "Priority", "Severity", "EscalateHours", "RepeatHours",
               "RewardXP", "RewardDeptMorale", "RewardColonyMorale", "RewardFocus",
               "RewardFocusHours", "FailureText"]

_CLAUSE = re.compile(r'^(?:(Level|Peak|Count|Gain|Held) )?([A-Za-z]+)(?::([^<>=]+?))?\s*(<=|>=|==|<|>)\s*(\d{1,6})$')


def _header_list(name):
    with io.open(RULES_H, encoding="utf-8") as f:
        text = f.read()
    block = re.search(name + r'\[\]\s*=\s*\{(.*?)\};', text, re.S)
    if not block:
        raise RuntimeError(name + "[] not found in " + RULES_H)
    return set(re.findall(r'"([A-Za-z]+)"', block.group(1)))


def _store_kinds():
    """The kinds of store (QRDepot::Kinds), without the general one."""
    path = os.path.join(os.path.dirname(RULES_H), os.pardir, "Public", "QRDepotRules.h")
    with io.open(path, encoding="utf-8") as f:
        block = re.search(r'FAbout Kinds\[KindCount\]\s*=\s*\{(.*?)\};', f.read(), re.S)
    if not block:
        raise RuntimeError("Kinds[] not found in " + path)
    return set(re.findall(r'\{"([A-Za-z]+)"', block.group(1))) - {"General"}


def _camp_nodes():
    """Ids of the DT_Research.csv rows, as qr_import_datatables._research_id makes them."""
    with io.open(os.path.join(DATA_DISK, "DT_Research.csv"), encoding="utf-8-sig", newline="") as f:
        return {"RS_{}_T{}".format(re.sub(r"[^A-Z0-9]+", "_", r["Research"].upper()).strip("_"), r["Tier"].strip())
                for r in csv.DictReader(f)}


def _first_column(name):
    with io.open(os.path.join(DATA_DISK, name), encoding="utf-8-sig", newline="") as f:
        return {r[0] for r in csv.reader(f) if r}


def _goods():
    """What the player can wish to keep in stock (QRStock::Goods)."""
    path = os.path.join(os.path.dirname(RULES_H), os.pardir, "Public", "QRStockRules.h")
    with io.open(path, encoding="utf-8") as f:
        return set(re.findall(r'\{"([A-Za-z]+)","', f.read()))


class _Known(object):
    """What a clause may name: measures and kinds from the C++ rules
    header, ids from the data tables."""
    def __init__(self):
        self.measures = _header_list("Measures")
        self.pieces = _header_list("PieceKinds")
        self.beds = _header_list("BedKinds")
        # The other lists of words a measure takes.
        self.words = {
            "Foods": _header_list("FoodKinds"),
            "Crops": _header_list("CropKinds"),
            "Machines": _header_list("MachineKinds"),
            "Protocol": _header_list("ProtocolKinds"),
            "Mounts": _header_list("MountKinds"),
            "Posts": _header_list("PostKinds"),
            "Raids": _header_list("RaidKinds"),
            "Blocked": _header_list("IssueKinds"),
            "Depots": _store_kinds(),
            "Pins": _header_list("PinKinds"),
            "Pens": _header_list("PenKinds"),
            "Living": _header_list("LivingKinds"),
            "Archive": _header_list("ArchiveKinds"),
            "Remnants": _header_list("RemnantKinds"),
            "Claims": _header_list("ClaimKinds"),
            "Camps": _header_list("CampKinds"),
            "Outposts": _header_list("OutpostKinds"),
            "Rooms": _header_list("RoomKinds"),
            "Caves": _header_list("CaveKinds"),
            "Runs": _header_list("RunKinds"),
            "Wish": _goods(),
        }
        self.events = _header_list("Events")
        self.studies = _first_column("DT_MicroResearch.csv")
        self.items = _first_column("DT_Items_Master.csv")
        self.tech = _first_column("DT_TechNodes.csv") | _camp_nodes()
        self.roles = set(LEADER_ROLE.values()) | {"Builder", "Hunter"}

    def __contains__(self, measure):
        return measure in self.measures

    def param_error(self, measure, param):
        param = (param or "").strip()
        if measure in ("Stock", "Kinds") or (measure == "Waiting" and param):
            for pattern in [p.strip() for p in param.split(",")]:
                rx = re.compile("^" + ".*".join(re.escape(x) for x in pattern.split("*")) + "$")
                if not pattern or not any(rx.match(i) for i in self.items):
                    return "no item matches '{}'".format(pattern)
            return None
        if measure == "Pieces":
            return None if param in self.pieces else "unknown piece kind '{}'".format(param)
        if measure == "Beds":
            return None if param in self.beds else "unknown bed kind '{}'".format(param)
        if measure in ("Pins", "Runs") and not param:
            return None
        if measure in self.words:
            return None if param in self.words[measure] else "unknown word '{}' for {}".format(param, measure)
        if measure in ("Kept", "Loose"):
            return None if (not param or param in self.words["Depots"]) else "unknown store '{}'".format(param)
        if measure == "Study":
            return None if param in self.studies else "unknown study '{}'".format(param)
        if measure in ("Tech", "PartsMissing"):
            return None if param in self.tech else "unknown research node '{}'".format(param)
        if measure in ("Roster", "Tired"):
            return None if (not param or param in self.roles) else "unknown job '{}'".format(param)
        return "'{}' takes no parameter".format(measure) if param else None


def _check_list(text, joiner, with_mode, known, may_be_empty):
    """Mirror of QRDirective::ParseList. Returns (clause count, error)."""
    text = (text or "").strip()
    if not text:
        return 0, (None if may_be_empty else "is empty")
    parts = text.split(joiner)
    if len(parts) > 4:
        return 0, "has more than four clauses"
    for part in parts:
        m = _CLAUSE.match(part.strip())
        if not m:
            return 0, "clause does not parse: '{}'".format(part.strip())
        mode, measure, param, op, _value = m.groups()
        if with_mode and not mode:
            return 0, "clause needs Level, Peak, Count, Gain or Held: '{}'".format(part.strip())
        if not with_mode and mode:
            return 0, "clause must not name a mode: '{}'".format(part.strip())
        if measure not in known:
            return 0, "'{}' is not something the game measures".format(measure)
        if mode in ("Count", "Gain", "Held") and op != ">=":
            return 0, "a {} clause must use >=".format(mode)
        if (measure in known.events) != (mode == "Count"):
            return 0, "Count is for things that happen, and only for them: '{}'".format(part.strip())
        if (measure == "Days") != (mode == "Held"):
            return 0, "Held goes with Days, and only with it: '{}'".format(part.strip())
        if len(measure) > 23 or len(param or "") > 95:
            return 0, "clause too long: '{}'".format(part.strip())
        err = known.param_error(measure, param)
        if err:
            return 0, err
    return len(parts), None


def _read_design():
    with io.open(DESIGN_CSV, encoding="utf-8-sig", newline="") as f:
        rows = list(csv.reader(f))
    # Two title lines, then the real header.
    start = next(i for i, r in enumerate(rows) if r and r[0] == "MissionId")
    header = rows[start]
    return [dict(zip(header, r)) for r in rows[start + 1:] if r and r[0].strip()]


def _read_bindings():
    with io.open(BINDINGS_CSV, encoding="utf-8-sig", newline="") as f:
        return {r["MissionId"]: r for r in csv.DictReader(f)}


def build():
    """Returns (table rows, report rows). Pure python, no editor."""
    known = _Known()
    design = _read_design()
    bindings = _read_bindings()
    table, report = [], []
    for d in design:
        mid = d["MissionId"]
        b = bindings.get(mid)
        why = None
        if b is None:
            why = "no binding row"
        elif b.get("Offered", "").strip() != "1":
            why = (b.get("NotOffered") or "").strip() or "no reason given"
        else:
            role = LEADER_ROLE.get(d["LeaderType"])
            if role is None:
                why = "binding invalid: unknown leader type '{}'".format(d["LeaderType"])
            elif b["LeaderRole"] != role:
                why = "binding invalid: role {} does not match the sheet's {}".format(b["LeaderRole"], role)
            else:
                _n, err = _check_list(b["Trigger"], " or ", False, known, False)
                if err:
                    why = "binding invalid: trigger " + err
            if not why:
                parts, err = _check_list(b["Objective"], " and ", True, known, False)
                labels = [s.strip() for s in b["PartLabels"].split(";") if s.strip()]
                if err:
                    why = "binding invalid: objective " + err
                elif len(labels) != parts:
                    why = "binding invalid: {} objective clause(s) but {} label(s)".format(parts, len(labels))
            if not why:
                _n, err = _check_list(b["Requires"], " and ", False, known, True)
                if err:
                    why = "binding invalid: requires " + err
            if not why and b["RewardFocus"] not in FOCUSES:
                why = "binding invalid: reward focus '{}' is not implemented".format(b["RewardFocus"])
        if why:
            report.append((d, None, why))
            continue
        tier = int(re.sub(r"\D", "", d["Tier"]) or 0)
        table.append([mid, b["LeaderRole"], tier, d["MissionName"], b["Trigger"], b["Objective"],
                      b["Requires"], b["PartLabels"], b["Concern"], b["Priority"] or 5,
                      b["Severity"] or 0.5, b["EscalateHours"] or 0, b["RepeatHours"] or 0,
                      b["RewardXP"] or 0, b["RewardDeptMorale"] or 0, b["RewardColonyMorale"] or 0,
                      b["RewardFocus"], b["RewardFocusHours"] or 0, d["FailurePressure"]])
        report.append((d, b, None))
    extra = sorted(set(bindings) - {d["MissionId"] for d in design})
    return table, report, extra, known


def write_table(table, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, ASSET_NAME + ".csv")
    with io.open(path, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(OUT_COLUMNS)
        w.writerows(table)
    return path


def write_report(report, extra, known):
    offered = [(d, b) for d, b, why in report if why is None]
    lines = ["# Leader directives: what is offered and what is not",
             "",
             "Generated by `QuietRiftEnigma/Tools/EditorScripts/qr_import_leader_directives.py` from",
             "`DT_MissionsLeaderDirectives.csv` and `DT_LeaderDirectiveBindings.csv`. Do not edit by hand:",
             "change the bindings and run the script again.",
             "",
             "**{} of {} rows are offered.** A row is offered only when its trigger and its objective are both".format(
                 len(offered), len(report)),
             "measured from real game state and the systems it needs exist. Every other row is listed with the",
             "reason. No row is ever completed by anything but the measure shown.",
             "",
             "Measures the game has (`QRDirectiveRules.h`): " + ", ".join("`{}`".format(m) for m in sorted(known.measures)) + ".",
             "",
             "## Offered",
             "",
             "| Id | Issued by | Name | Trigger | Objective | Needs | Reward paid | How the row is read |",
             "|---|---|---|---|---|---|---|---|"]
    for d, b in offered:
        reward = []
        if float(b["RewardXP"] or 0): reward.append("leadership XP +{}".format(b["RewardXP"]))
        if float(b["RewardDeptMorale"] or 0): reward.append("department morale +{}".format(b["RewardDeptMorale"]))
        if float(b["RewardColonyMorale"] or 0): reward.append("colony morale +{}".format(b["RewardColonyMorale"]))
        if b["RewardFocus"]: reward.append("{} for {} h".format(b["RewardFocus"], b["RewardFocusHours"]))
        lines.append("| {} | {} head | {} | `{}` | `{}` | {} | {} | {} |".format(
            d["MissionId"], b["LeaderRole"], d["MissionName"], b["Trigger"], b["Objective"],
            "`{}`".format(b["Requires"]) if b["Requires"] else "-",
            "; ".join(reward) or "leader morale only", b["ReadAs"].replace("|", "/")))
    lines += ["", "## Not offered", "", "| Id | Leader | Tier | Name | Not offered: |", "|---|---|---|---|---|"]
    for d, _b, why in report:
        if why is not None:
            lines.append("| {} | {} | {} | {} | {} |".format(
                d["MissionId"], d["LeaderType"].replace(" Leader", ""), d["Tier"], d["MissionName"], why))
    if extra:
        lines += ["", "Binding rows with no design row: " + ", ".join(extra)]
    os.makedirs(os.path.dirname(REPORT), exist_ok=True)
    with io.open(REPORT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    return REPORT


def check():
    table, report, extra, known = build()
    bad = [(d["MissionId"], why) for d, _b, why in report if why and why.startswith(("binding invalid", "no binding", "no reason"))]
    path = write_report(report, extra, known)
    print("[directives] {} rows: {} offered, {} not offered".format(len(report), len(table), len(report) - len(table)))
    for mid, why in bad:
        print("[directives] ERR {}: {}".format(mid, why))
    print("[directives] report: {}".format(path))
    return table, not bad and not extra


def run():
    """Editor: regenerate the CSV and (re)create the DataTable."""
    table, ok = check()
    # Saved/, not Content/: a generated file under Content shows up in git.
    csv_path = write_table(table, os.path.join(PROJECT_DIR, "Saved", "QRDataTables"))
    struct = unreal.load_object(None, STRUCT_PATH)
    if struct is None:
        print("[directives] ERR: {} not found. Compile the game module, reopen the editor, run again.".format(STRUCT_PATH))
        return False
    asset_path = "{}/{}".format(DATA_PKG, ASSET_NAME)
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        unreal.EditorAssetLibrary.delete_asset(asset_path)
    # Same import path as qr_import_datatables.py (UE 5.7 wants the
    # ScriptStruct object, not the python type).
    factory = unreal.CSVImportFactory()
    opts = factory.get_editor_property("automated_import_settings")
    opts.import_row_struct = struct
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", csv_path)
    task.set_editor_property("destination_path", DATA_PKG)
    task.set_editor_property("destination_name", ASSET_NAME)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("factory", factory)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.EditorAssetLibrary.does_asset_exist(asset_path)
    print("[directives] {} {} ({} rows)".format("created" if made else "FAILED to create", asset_path, len(table)))
    return made and ok


if __name__ == "__main__":
    if unreal is None or "--check" in sys.argv:
        _table, _ok = check()
        if "--write" in sys.argv:
            print("[directives] wrote " + write_table(_table, sys.argv[sys.argv.index("--write") + 1]))
        sys.exit(0 if _ok else 1)
    run()
