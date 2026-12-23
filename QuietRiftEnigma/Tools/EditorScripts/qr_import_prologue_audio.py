"""
qr_import_prologue_audio.py -- bring the prologue's sound into the project
and point DT_PrologueCues at it (PROLOGUE_DESIGN.md 10.2, 11.7).

1. Imports Saved/QRPrologueAudio/{SFX,Amb,Music,VO,VO/Player}/*.wav into
   /Game/QuietRift/Audio/Prologue/<same folder>. The file name is the
   asset name, so a recording dropped in with the right name replaces the
   placeholder on the next run.
2. Marks the loops as looping.
3. Until the player's own takes exist, copies the synthesised breath and
   gasp into the VO_PLY_HYPER_A / VO_PLY_GASP_A slots.
4. For every cue whose sound is not where the table says, looks the asset
   up by name (a moved Fab pack still resolves), rewrites the path in
   DT_PrologueCues.csv and refills the table.
5. Lists the cues that will play as text only.

Make the WAVs first, outside the editor:
  python Tools\\AudioScripts\\qr_synth_prologue_sfx.py

Run from the UE Python console (safe to re-run):
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_import_prologue_audio.py').read())
  run()

Outside the editor, what is there and what will be silent:
  python3 Tools/EditorScripts/qr_import_prologue_audio.py --check
"""

import csv
import io
import os
import sys

try:
    import unreal
except ImportError:      # outside the editor only --check works
    unreal = None

AUDIO_PKG = "/Game/QuietRift/Audio/Prologue"
if unreal is not None:
    _CONTENT, _SAVED = unreal.Paths.project_content_dir(), unreal.Paths.project_saved_dir()
else:
    _PROJECT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    _CONTENT, _SAVED = os.path.join(_PROJECT, "Content"), os.path.join(_PROJECT, "Saved")
AUDIO_DISK = os.path.normpath(os.path.join(_SAVED, "QRPrologueAudio"))
CUES_CSV = os.path.normpath(os.path.join(_CONTENT, "QuietRift", "Data", "Prologue", "DT_PrologueCues.csv"))
CUES_ASSET = "/Game/QuietRift/Data/Prologue/DT_PrologueCues"
AUDIO_FOLDERS = ["SFX", "Amb", "Music", "VO", "VO/Player"]
LOOP_PREFIXES = ("AMB_", "SFX_Tinnitus", "SFX_Heartbeat_", "MUS_Prologue_Ship",
                 "SFX_BreathPlaceholder", "VO_PLY_HYPER")
# (placeholder, slot it fills until a real take is recorded)
STAND_INS = [
    (AUDIO_PKG + "/SFX/SFX_BreathPlaceholder", AUDIO_PKG + "/VO/Player/VO_PLY_HYPER_A"),
    (AUDIO_PKG + "/SFX/SFX_GaspPlaceholder", AUDIO_PKG + "/VO/Player/VO_PLY_GASP_A"),
]


def _import_wavs():
    tasks = []
    for folder in AUDIO_FOLDERS:
        disk = os.path.join(AUDIO_DISK, *folder.split("/"))
        if not os.path.isdir(disk):
            continue
        for name in sorted(os.listdir(disk)):
            if not name.lower().endswith(".wav"):
                continue
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", os.path.join(disk, name))
            task.set_editor_property("destination_path", "{}/{}".format(AUDIO_PKG, folder))
            task.set_editor_property("destination_name", os.path.splitext(name)[0])
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", True)
            tasks.append(task)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    print("[prologue-audio] imported {} WAV file(s) from {}".format(len(tasks), AUDIO_DISK))
    return len(tasks)


def _mark_loops():
    marked = 0
    for folder in AUDIO_FOLDERS:
        package = "{}/{}".format(AUDIO_PKG, folder)
        if not unreal.EditorAssetLibrary.does_directory_exist(package):
            continue
        for path in unreal.EditorAssetLibrary.list_assets(package, recursive=False):
            leaf = path.split("/")[-1].split(".")[0]
            wave = unreal.load_asset(path.split(".")[0])
            if not isinstance(wave, unreal.SoundWave):
                continue
            want = leaf.startswith(LOOP_PREFIXES)
            try:
                if bool(wave.get_editor_property("looping")) != want:
                    wave.set_editor_property("looping", want)
                    unreal.EditorAssetLibrary.save_loaded_asset(wave)
                    marked += 1
            except Exception as error:
                print("[prologue-audio]   could not set looping on {}: {}".format(leaf, error))
    print("[prologue-audio] looping flag changed on {} sound(s)".format(marked))


def _stand_ins():
    for source, slot in STAND_INS:
        if unreal.EditorAssetLibrary.does_asset_exist(slot):
            continue
        if not unreal.EditorAssetLibrary.does_asset_exist(source):
            continue
        if unreal.EditorAssetLibrary.duplicate_asset(source, slot):
            print("[prologue-audio] placeholder {} -> {}".format(source.split("/")[-1], slot.split("/")[-1]))


def _find_by_name(leaf):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    try:
        found = registry.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Engine", "SoundCue"))
        found = list(found) + list(registry.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Engine", "SoundWave")))
    except Exception as error:
        print("[prologue-audio]   asset registry lookup failed: {}".format(error))
        return None
    for data in found:
        if str(data.asset_name) == leaf:
            package = str(data.package_name)
            return "{}.{}".format(package, leaf)
    return None


def _rewire_cues():
    with io.open(CUES_CSV, "r", encoding="utf-8", newline="") as handle:
        rows = list(csv.reader(handle))
    head = rows[0]
    changed, silent = 0, []
    for row in rows[1:]:
        cells = dict(zip(head, row))
        for column in ("Sound", "SoundB"):
            path = cells[column]
            if not path:
                continue
            if unreal.EditorAssetLibrary.does_asset_exist(path.split(".")[0]):
                continue
            moved = None if path.startswith(AUDIO_PKG) else _find_by_name(path.split(".")[-1])
            if moved:
                row[head.index(column)] = moved
                changed += 1
            elif column == "Sound":
                silent.append(row[0])
    if changed:
        with io.open(CUES_CSV, "w", encoding="utf-8", newline="") as handle:
            csv.writer(handle, lineterminator="\n").writerows(rows)
        print("[prologue-audio] {} sound path(s) re-pointed in DT_PrologueCues.csv".format(changed))
    table = unreal.load_asset(CUES_ASSET)
    if table is None:
        print("[prologue-audio] DT_PrologueCues is not seeded yet -- run qr_seed_prologue_tables.run()")
    else:
        with io.open(CUES_CSV, "r", encoding="utf-8", newline="") as handle:
            unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, handle.read())
        unreal.EditorAssetLibrary.save_loaded_asset(table)
    print("[prologue-audio] {} cue(s) have no sound yet and play as text: {}".format(len(silent), " ".join(silent) or "-"))


def _check():
    with io.open(CUES_CSV, "r", encoding="utf-8", newline="") as handle:
        rows = list(csv.DictReader(handle))
    ready, fab, silent = 0, 0, []
    for row in rows:
        path = row["Sound"].split(".")[0]
        if not path:
            continue
        inside = path[len("/Game/"):]
        if os.path.isfile(os.path.join(_CONTENT, *inside.split("/")) + ".uasset"):
            fab += 1
        elif path.startswith(AUDIO_PKG + "/") and os.path.isfile(
                os.path.join(AUDIO_DISK, *path[len(AUDIO_PKG) + 1:].split("/")) + ".wav"):
            ready += 1
        else:
            silent.append(row["---"])
    print("{} cues: {} with a sound in the project, {} waiting as WAV in {}, {} text only: {}".format(
        len(rows), fab, ready, AUDIO_DISK, len(silent), " ".join(silent) or "-"))
    return 0


def run():
    if unreal is None:
        print("[prologue-audio] run() needs the Unreal editor; use --check outside it")
        return
    if not os.path.isdir(AUDIO_DISK):
        print("[prologue-audio] {} does not exist yet. Run Tools\\AudioScripts\\qr_synth_prologue_sfx.py first; "
              "the tables are still checked.".format(AUDIO_DISK))
    else:
        _import_wavs()
    _mark_loops()
    _stand_ins()
    _mark_loops()
    _rewire_cues()
    print("[prologue-audio] done")


if __name__ == "__main__" and unreal is None:
    sys.exit(_check() if "--check" in sys.argv else (print(__doc__) or 0))
