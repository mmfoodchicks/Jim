"""
qr_seed_prologue_tables.py -- create and fill the prologue DataTables
(PROLOGUE_DESIGN.md 11.7) from Content/QuietRift/Data/Prologue/.

  DT_PrologueCues        <- DT_PrologueCues.csv         FQRPrologueCueRow
  DT_PrologueBeats       <- DT_PrologueBeats.csv        FQRPrologueBeatRow
  DT_PrologueAssessment  <- DT_PrologueAssessment.csv   FQRAssessmentStationRow
  DT_ProloguePassengers  <- DT_ProloguePassengers.csv   FQRPassengerRow
  DT_PrologueShots       <- DT_PrologueShots.csv        FQRCineShotRow
  DT_PrologueCameraKeys  <- DT_PrologueCameraKeys.csv   FQRCineKeyRow
  DT_PrologueDebris      <- DT_PrologueDebris.csv       FQRCineDebrisRow
  DT_PrologueDialogue    <- DT_PrologueDialogue.json    FQRDialogueNodeRow
                            (folded from DT_PrologueDialogue_Authoring.csv)

Needs the C++ built first: the row structs live in the game module.
Safe to re-run: every table is refilled whole from its file.

Run from the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_seed_prologue_tables.py').read())
  run()

Offline (no editor): fold the dialogue CSV into JSON and count rows.
  python3 Tools/EditorScripts/qr_seed_prologue_tables.py --check
"""

import csv
import io
import json
import os
import sys

try:
    import unreal
except ImportError:
    unreal = None

PRO_PKG = "/Game/QuietRift/Data/Prologue"
PRO_MODULE = "QuietRiftEnigma"

if unreal is not None:
    PRO_DISK = os.path.normpath(os.path.join(
        unreal.Paths.project_content_dir(), "QuietRift", "Data", "Prologue"))
else:
    PRO_DISK = os.path.normpath(os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "..",
        "Content", "QuietRift", "Data", "Prologue"))

# (asset name, row struct without the F)
PRO_CSV_TABLES = [
    ("DT_PrologueCues",       "QRPrologueCueRow"),
    ("DT_PrologueBeats",      "QRPrologueBeatRow"),
    ("DT_PrologueAssessment", "QRAssessmentStationRow"),
    ("DT_ProloguePassengers", "QRPassengerRow"),
    ("DT_PrologueShots",      "QRCineShotRow"),
    ("DT_PrologueCameraKeys", "QRCineKeyRow"),
    ("DT_PrologueDebris",     "QRCineDebrisRow"),
]
PRO_DIALOGUE = ("DT_PrologueDialogue", "QRDialogueNodeRow")
PRO_DIALOGUE_SOURCE = "DT_PrologueDialogue_Authoring.csv"


def _read(name):
    with io.open(os.path.join(PRO_DISK, name), "r", encoding="utf-8", newline="") as handle:
        return handle.read()


def _csv_row_names(text):
    rows = list(csv.reader(io.StringIO(text)))
    return [row[0] for row in rows[1:] if row]


def fold_dialogue():
    """NodeId,Line,Speaker,Text,NextNodeId (one line per row) -> the list of
    FQRDialogueNodeRow objects the JSON importer takes. Lines keep their
    file order; RequiredTags is left out so it imports as an empty container."""
    nodes = []
    by_id = {}
    for row in csv.DictReader(io.StringIO(_read(PRO_DIALOGUE_SOURCE))):
        node = by_id.get(row["NodeId"])
        if node is None:
            node = {"Name": row["NodeId"], "Lines": [], "NextNodeId": row["NextNodeId"] or "None"}
            by_id[row["NodeId"]] = node
            nodes.append(node)
        node["Lines"].append({"Speaker": row["Speaker"], "Text": row["Text"]})
    return nodes


def dialogue_json():
    nodes = fold_dialogue()
    return nodes, json.dumps(nodes, ensure_ascii=False, indent=1) + "\n"


def write_dialogue_json():
    nodes, text = dialogue_json()
    path = os.path.join(PRO_DISK, PRO_DIALOGUE[0] + ".json")
    with io.open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    return nodes, text


def _table(asset_name, struct_name):
    struct = unreal.load_object(None, "/Script/{}.{}".format(PRO_MODULE, struct_name))
    if struct is None:
        print("[prologue-dt] struct {} not found -- build the C++ first (Ctrl+B), then reopen the editor".format(struct_name))
        return None
    if not unreal.EditorAssetLibrary.does_directory_exist(PRO_PKG):
        unreal.EditorAssetLibrary.make_directory(PRO_PKG)
    full = "{}/{}".format(PRO_PKG, asset_name)
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        table = unreal.load_asset(full)
        # A table made for another struct cannot be refilled: make it again.
        current = table.get_editor_property("row_struct") if table else None
        if table is not None and current == struct:
            return table
        unreal.EditorAssetLibrary.delete_asset(full)
    factory = unreal.DataTableFactory()
    factory.struct = struct
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name=asset_name, package_path=PRO_PKG, asset_class=unreal.DataTable, factory=factory)


def _finish(table, asset_name, wanted):
    got = [str(name) for name in unreal.DataTableFunctionLibrary.get_data_table_row_names(table)]
    missing = [name for name in wanted if name not in got]
    if missing or len(got) != len(wanted):
        print("[prologue-dt] {}: {} rows imported, {} in the file. Missing: {}".format(
            asset_name, len(got), len(wanted), ", ".join(missing[:12]) or "-"))
        ok = False
    else:
        print("[prologue-dt] {}: {} rows".format(asset_name, len(got)))
        ok = True
    unreal.EditorAssetLibrary.save_loaded_asset(table)
    return ok


def run():
    if unreal is None:
        print("[prologue-dt] run() needs the Unreal editor; use --check outside it")
        return False
    good = True
    for asset_name, struct_name in PRO_CSV_TABLES:
        table = _table(asset_name, struct_name)
        if table is None:
            good = False
            continue
        text = _read(asset_name + ".csv")
        try:
            unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, text)
        except Exception as error:
            print("[prologue-dt] {}: CSV fill failed: {}".format(asset_name, error))
            good = False
            continue
        good = _finish(table, asset_name, _csv_row_names(text)) and good

    nodes, text = write_dialogue_json()
    table = _table(*PRO_DIALOGUE)
    if table is None:
        good = False
    else:
        try:
            # RequiredTags is left out on purpose; without this the log gets a warning for every row.
            table.set_editor_property("ignore_missing_fields", True)
        except Exception:
            pass
        try:
            unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, text)
            good = _finish(table, PRO_DIALOGUE[0], [node["Name"] for node in nodes]) and good
        except Exception as error:
            print("[prologue-dt] {}: JSON fill failed: {}".format(PRO_DIALOGUE[0], error))
            good = False
    print("[prologue-dt] done" if good else "[prologue-dt] finished WITH PROBLEMS (see above and the Output Log)")
    return good


def _check():
    for asset_name, _ in PRO_CSV_TABLES:
        print("{}: {} rows".format(asset_name, len(_csv_row_names(_read(asset_name + ".csv")))))
    nodes, text = dialogue_json()
    same = _read(PRO_DIALOGUE[0] + ".json") == text
    print("{}: {} nodes, {} lines ({})".format(
        PRO_DIALOGUE[0], len(nodes), sum(len(node["Lines"]) for node in nodes),
        "JSON is up to date" if same else "JSON DIFFERS from the CSV: run() in the editor writes it"))
    return 0 if same else 1


if __name__ == "__main__" and unreal is None:
    sys.exit(_check() if "--check" in sys.argv else (print(__doc__) or 0))
