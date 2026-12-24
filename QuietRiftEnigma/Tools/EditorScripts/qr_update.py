"""
qr_update.py -- the one button after a pull.

Pull, build in Visual Studio, open the editor, then in the Python console:

  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_update.py').read())
  run()

It runs every editor script a pull can need, in the order they depend on
each other, and ends with a short summary: what ran, what was already up
to date, what failed and why, what is waiting for files made outside the
editor, and what is left for a person.

  run()                    everything that does not touch a map
  run(maps=True)           also the map steps (see below)
  run(only=["items"])      just these steps or groups; steps() lists them
  run(force=True)          ignore the "already up to date" record
  run(dry=True)            say what would run, change nothing
  steps()                  print the step list

What it will not do unless asked:
  * touch a map. The map steps (missing test maps, sky + dressing + nav
    mesh + starter village on the level that is open, the prologue ship
    map) only run with maps=True, or when a map step is named in only=.
  * rewrite the player Blueprint or the AnimBP, delete anything in a Fab
    pack, purge sound cues, or run Blender. Those stay separate scripts;
    MANUAL_EDITOR_TASKS.md says when each is needed.

"Already up to date" is decided from a record in
<Project>/Saved/QRUpdate/stamps.json: the content hash of every file a
step reads (its scripts, its CSVs, its FBX / zip / manifest sources). A
step runs again when one of those changed, when an asset it makes is
missing, when a step it depends on ran in this call, or with force=True.
Nothing is written under Content for this.

One failing step does not stop the others. A step that fails, or that is
waiting for outside files, is not recorded, so the next run() tries it
again.

Each script is loaded into its own namespace with __file__ set, so their
run() functions do not overwrite each other and none of their
"if __name__ == '__main__'" blocks fire.
"""

import glob
import hashlib
import json
import os
import time
import traceback

try:
    import unreal
except ImportError:      # offline (tests import this file with a stand-in)
    unreal = None


# ── Where things are ───────────────────────────────────────────────
def _project_dir():
    if unreal is not None:
        return os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
    # Offline only; exec(open(...).read()) in the editor has no __file__.
    return os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def _saved_dir():
    if unreal is not None:
        return os.path.normpath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    return os.path.join(_project_dir(), "Saved")


def _scripts_dir():
    return os.path.join(_project_dir(), "Tools", "EditorScripts")


def _stamp_path():
    return os.path.join(_saved_dir(), "QRUpdate", "stamps.json")


LFS_HEAD = b"version https://git-lfs"
DATA = "Content/QuietRift/Data/"
PRO = "/Game/QuietRift/Data/Prologue/"

# ── The steps, in run order ────────────────────────────────────────
# key      name for only=[...] and the summary
# group    a second name that selects several steps at once
# calls    (script, function, keyword arguments), run in order
# inputs   globs (relative to the project folder) of what the step reads;
#          the scripts in calls are added automatically
# built    /Script/... objects that must load, i.e. the C++ is compiled
# files    sources made outside the editor: glob, how many at least, the
#          first bytes a real one starts with (catches Git LFS pointers),
#          and how to make them
# packs    content folders (a Fab pack) that must be in the project
# expect   assets that must exist afterwards, or the step failed
# optional files that are nice to have: a hint is printed when none exist
# after    steps whose run in this call makes this one run again
# note     what a person does after this step ran
# maps     True for steps that change a level
# check    True for steps that only read: nothing to save or restart for
STEPS = [
    dict(key="packs", group="art",
         title="Restored Fab pack files (read only)",
         calls=[("qr_check_packs.py", "run", {})],
         inputs=["Tools/EditorScripts/qr_pack_files.tsv"],
         always=True, check=True),
    dict(key="tables", group="data",
         title="Data tables: recipes, research graph, missions, armory",
         calls=[("qr_import_datatables.py", "run", {"overwrite": True})],
         inputs=[DATA + "DT_Armory*.csv", DATA + "DT_TechNodes.csv", DATA + "DT_Research.csv",
                 DATA + "DT_Recipes.csv", DATA + "DT_MissionTemplates.csv", DATA + "DT_Items_Master.csv",
                 DATA + "DT_ReferenceComponents.csv"],
         built=["/Script/QRCraftingResearch.QRRecipeTableRow", "/Script/QRCraftingResearch.QRResearchGraphRow",
                "/Script/QuietRiftEnigma.QRMissionTemplateRow", "/Script/QRCombatThreat.QRArmoryWeaponRow"],
         expect=["/Game/QuietRift/Data/DT_Recipes", "/Game/QuietRift/Data/DT_ResearchGraph",
                 "/Game/QuietRift/Data/DT_MissionTemplates"]),
    dict(key="directives", group="data",
         title="Leader directive bindings",
         calls=[("qr_import_leader_directives.py", "run", {})],
         inputs=[DATA + "DT_MissionsLeaderDirectives.csv", DATA + "DT_LeaderDirectiveBindings.csv",
                 "Source/QuietRiftEnigma/Private/QRDirectiveRules.h"],
         built=["/Script/QuietRiftEnigma.QRLeaderDirectiveRow"],
         expect=["/Game/QuietRift/Data/DT_LeaderDirectives"]),
    dict(key="prologue", group="data",
         title="Prologue tables",
         calls=[("qr_seed_prologue_tables.py", "run", {})],
         inputs=[DATA + "Prologue/*.csv"],
         built=["/Script/QuietRiftEnigma.QRPrologueCueRow"],
         expect=[PRO + n for n in ("DT_PrologueCues", "DT_PrologueBeats", "DT_PrologueAssessment",
                                   "DT_ProloguePassengers", "DT_PrologueShots", "DT_PrologueCameraKeys",
                                   "DT_PrologueDebris", "DT_PrologueDialogue")]),
    dict(key="items", group="items",
         title="Item meshes and item definitions",
         calls=[("qr_seed_items.py", "run", {}),
                ("qr_seed_master_items.py", "run", {}),
                ("qr_seed_drop_items.py", "run", {}),
                ("qr_seed_crude_arsenal.py", "run", {}),
                ("qr_seed_entry_tools.py", "run", {})],
         inputs=["Content/Meshes/*/SM_*.fbx", "Content/Meshes/QR_PBR_Manifest.json",
                 DATA + "DT_Items_Master.csv"],
         built=["/Script/QRItems.QRItemDefinition"],
         files=[dict(glob="Content/Meshes/QR_PBR_Manifest.json", least=1, head=b"{",
                     make="git lfs pull (the manifest is an LFS pointer or missing)")]),
    dict(key="build", group="data",
         title="Build catalogue (DT_BuildCatalog)",
         calls=[("qr_seed_data_tables.py", "run", {})],
         inputs=["Content/Meshes/walls_structures/SM_BLD_*.fbx"],
         built=["/Script/QuietRiftEnigma.QRBuildPieceRow"],
         expect=["/Game/QuietRift/Data/Build/DT_BuildCatalog"],
         after=["items"]),
    dict(key="ground", group="art",
         title="Scanned ground and surface materials",
         calls=[("qr_import_scan_textures.py", "run", {"paint_level": False}),
                ("qr_wildland_surface.py", "run", {})],
         inputs=["Content/QuietRift/ScanTextures/*/*.jpg", "Tools/EditorScripts/qr_ground_materials.py",
                 "Tools/BlenderScripts/qr_flora_catalog.py"],
         files=[dict(glob="Content/QuietRift/ScanTextures/*/*.jpg", least=4, head=b"\xff\xd8",
                     make="git lfs pull, or python3 -I Tools/BlenderScripts/qr_fetch_ground_scans.py")],
         expect=["/Game/QuietRift/Materials/Ground/M_QR_Wildlands_Detail"]),
    dict(key="art", group="art",
         title="Codex art packs (Art/Forest, Art/Crash)",
         calls=[("qr_import_art_packs.py", "run", {"biomes": False})],
         inputs=["../Art/*/*/*.zip", "Tools/EditorScripts/qr_apply_pbr_manifest.py"],
         files=[dict(glob="../Art/*/*/*.zip", least=1, head=b"PK",
                     make="git lfs pull (the packs in Art/ are LFS files)")],
         note="Wreck collision changed with the art: run qr_check_art_collision.run() once and read its list."),
    dict(key="wildlife", group="art",
         title="Wildlife skeletons, clips and motion sets",
         calls=[("qr_wildlife_setup.py", "run", {"motion": False, "surface": False, "materials": False})],
         inputs=["Content/Meshes/wildlife_rigged/SK_*.fbx", "Tools/EditorScripts/qr_import_wildlife_rigged.py",
                 "Saved/QRWildlifeMotion/*/A_*.fbx"],
         built=["/Script/QuietRiftEnigma.QRWildlifeMotionSet"],
         files=[dict(glob="Content/Meshes/wildlife_rigged/SK_*.fbx", least=1, head=b"Kaydara FBX Binary",
                     make="git lfs pull, or Tools\\BlenderScripts\\regenerate_all_fbx.bat")],
         optional=[dict(glob="Saved/QRWildlifeMotion/*/A_*.fbx",
                        hint="Wildlife graze / drink / rest / sleep clips are not baked (animals fall back to "
                             "idle there). To bake them with Blender: load qr_wildlife_setup.py and run().")],
         note="Wildlife bodies changed: restart the editor before Play."),
    dict(key="pbr", group="art",
         title="Photoreal meshes, textures and materials (PBR manifest)",
         calls=[("qr_apply_pbr_manifest.py", "run", {})],
         inputs=["Content/Meshes/QR_PBR_Manifest.json"],
         files=[dict(glob="Content/Meshes/QR_PBR_Manifest.json", least=1, head=b"{",
                     make="git lfs pull, or rebuild with Tools/BlenderScripts/qr_build_photoreal_*.py")],
         # Skinned bodies get their materials here, so this follows a fresh
         # wildlife import. It does not follow "items": that step skips every
         # mesh the manifest owns.
         after=["wildlife"]),
    dict(key="characters", group="art",
         title="Villager clothes and dye materials",
         calls=[("qr_setup_characters.py", "run", {})],
         packs=["/Game/QuantumCharacter"]),
    dict(key="biomes", group="world",
         title="Biome palettes and fauna rules",
         calls=[("qr_seed_biome_profiles.py", "run", {}),
                ("qr_seed_fauna_rules.py", "run", {})],
         inputs=["Tools/BlenderScripts/qr_flora_catalog.py", "Tools/EditorScripts/qr_ground_materials.py"],
         built=["/Script/QuietRiftEnigma.QRBiomeProfile", "/Script/QuietRiftEnigma.QRFaunaSpawnRule"],
         after=["ground", "art", "pbr"]),
    dict(key="audio", group="audio",
         title="Prologue sound",
         calls=[("qr_import_prologue_audio.py", "run", {})],
         inputs=["Saved/QRPrologueAudio/*/*.wav", "Saved/QRPrologueAudio/*/*/*.wav", DATA + "Prologue/DT_PrologueCues.csv"],
         files=[dict(glob="Saved/QRPrologueAudio/*/*.wav", least=1, head=b"RIFF",
                     make="python Tools\\AudioScripts\\qr_synth_prologue_sfx.py   (from the project folder, outside the editor)")],
         after=["prologue"]),
    # ── maps=True only ──
    dict(key="testmaps", group="maps", maps=True,
         title="Create L_MainMenu / L_DevTest when missing",
         plan="_plan_testmaps", calls=[("qr_create_test_maps.py", "run", {})],
         always=True),
    dict(key="dressing", group="maps", maps=True,
         title="Sky, terrain, dressing, nav mesh and starter village on the open level",
         plan="_plan_dressing", calls=[("qr_world_dressing.py", "everything", {})],
         after=["biomes", "ground", "art", "pbr"],
         note="Look at the dressed level, then save it (Ctrl+S) if the script reported it could not."),
    dict(key="ship", group="maps", maps=True,
         title="Prologue ship map (L_Prologue_Ship)",
         calls=[("qr_build_prologue_ship.py", "run", {})],
         inputs=[DATA + "Prologue/*.csv"],
         expect=["/Game/Maps/L_Prologue_Ship"],
         after=["prologue", "art"],
         note="The editor now has L_Prologue_Ship open. Reopen your own map before working on."),
]

# Shown once at the end when anything ran.
RESTART_NOTE = "Restart the editor, then press Play (tables and item lookups are cached per session)."
MAPS_NOTE = ("Map steps were not run. On a fresh checkout, or after sky / terrain / dressing changes: "
             "open L_DevTest, then run(maps=True).")
NO_DRESS = ("L_MainMenu", "L_Prologue_Ship", "Untitled")


class Skip(Exception):
    """Raised by a plan: nothing to do, with the reason."""


# ── Small helpers ──────────────────────────────────────────────────
def _log(msg):
    print("[update] " + msg)


def _abs(rel):
    return os.path.normpath(os.path.join(_project_dir(), rel))


def _glob(rel):
    return sorted(p for p in glob.glob(_abs(rel)) if os.path.isfile(p))


def _load(script_name):
    """Exec a sibling qr_*.py into a fresh namespace and return it."""
    path = os.path.join(_scripts_dir(), script_name)
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()
    ns = {"__name__": script_name[:-3], "__file__": path}
    exec(compile(src, path, "exec"), ns)
    return ns


def _asset_exists(path):
    try:
        return bool(unreal.EditorAssetLibrary.does_asset_exist(path))
    except Exception:
        return False


def _open_level_name():
    try:
        sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        return str(sub.get_editor_world().get_name())
    except Exception:
        try:
            return str(unreal.EditorLevelLibrary.get_editor_world().get_name())
        except Exception:
            return ""


def _in_pie():
    try:
        return bool(unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor())
    except Exception:
        return False


# ── Plans for the two map steps that depend on editor state ────────
def _plan_testmaps(step):
    missing = [key for key, path in (("menu", "/Game/Maps/L_MainMenu"), ("dev", "/Game/Maps/L_DevTest"))
               if not _asset_exists(path)]
    if not missing:
        raise Skip("both maps exist (the script would delete and remake them, so it is not run)")
    # qr_create_test_maps.run(only=...) remakes one map; never an existing one.
    return [("qr_create_test_maps.py", "run", {"only": key}) for key in missing]


def _plan_dressing(step):
    name = _open_level_name()
    if not name or name.startswith(NO_DRESS):
        raise Skip("the open level is '{}': open L_DevTest (or your world map), then "
                   "run(maps=True, only=['dressing'])".format(name or "unknown"))
    return step["calls"]


# ── Up-to-date record ──────────────────────────────────────────────
def _read_stamps():
    try:
        with open(_stamp_path(), "r", encoding="utf-8") as f:
            data = json.load(f)
        if isinstance(data, dict) and isinstance(data.get("steps"), dict):
            data.setdefault("files", {})
            return data
    except (OSError, ValueError):
        pass
    return {"steps": {}, "files": {}}


def _write_stamps(stamps):
    path = _stamp_path()
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(stamps, f, indent=1, sort_keys=True)
    os.replace(tmp, path)


def _file_hash(path, cache):
    """Content hash; the size + time pair only decides whether to re-read."""
    try:
        st = os.stat(path)
    except OSError:
        return "missing"
    key = os.path.relpath(path, _project_dir()).replace(os.sep, "/")
    mark = [st.st_size, int(st.st_mtime)]
    old = cache.get(key)
    if old and old[:2] == mark:
        return old[2]
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    cache[key] = mark + [h.hexdigest()]
    return cache[key][2]


def _signature(step, calls, cache):
    h = hashlib.sha1()
    paths = set()
    for script, fn, kwargs in calls:
        paths.add(os.path.join(_scripts_dir(), script))
        h.update("{}:{}:{}".format(script, fn, sorted(kwargs.items())).encode("utf-8"))
    for rel in step.get("inputs", ()):
        paths.update(_glob(rel))
    for path in sorted(paths):
        rel = os.path.relpath(path, _project_dir()).replace(os.sep, "/")
        h.update((rel + "=" + _file_hash(path, cache) + "\n").encode("utf-8"))
    return h.hexdigest()


# ── What a step needs before it can run ────────────────────────────
def _missing_needs(step):
    """(kind, text) for the first thing in the way, or None.
    kind 'built' = compile first; 'files' = make or pull files; 'pack'."""
    for obj in step.get("built", ()):
        loaded = None
        try:
            loaded = unreal.load_object(None, obj)
        except Exception:
            pass
        if loaded is None:
            return ("built", "{} does not load: build the C++ in Visual Studio, reopen the editor".format(obj))
    for need in step.get("files", ()):
        found = _glob(need["glob"])
        good = []
        pointers = 0
        for path in found:
            try:
                with open(path, "rb") as f:
                    head = f.read(64)
            except OSError:
                continue
            if head.startswith(LFS_HEAD):
                pointers += 1
            elif head.lstrip().startswith(need["head"]) or need["head"] in head[:32]:
                good.append(path)
        if len(good) < need.get("least", 1):
            what = ("{} of {} are Git LFS pointers".format(pointers, len(found)) if pointers
                    else "none found" if not found else "{} found, none readable".format(len(found)))
            return ("files", "{}: {}. Make them with: {}".format(need["glob"], what, need["make"]))
    for pack in step.get("packs", ()):
        ok = False
        try:
            ok = bool(unreal.EditorAssetLibrary.does_directory_exist(pack))
        except Exception:
            pass
        if not ok:
            return ("pack", "{} is not in the project (Fab pack missing)".format(pack))
    return None


# ── The button ─────────────────────────────────────────────────────
def steps():
    """Print the step list: key, group, what it does."""
    for s in STEPS:
        print("  {:<11} {:<6} {}{}".format(s["key"], s["group"], s["title"],
                                         "   [maps=True]" if s.get("maps") else ""))
    return [s["key"] for s in STEPS]


def _selected(only, maps):
    if only is None:
        return [s for s in STEPS if maps or not s.get("maps")], []
    if isinstance(only, str):
        only = [only]
    names = set(only)
    known = {s["key"] for s in STEPS} | {s["group"] for s in STEPS}
    # Naming a map step (or the maps group) is asking for it.
    return [s for s in STEPS if s["key"] in names or s["group"] in names], sorted(names - known)


def run(maps=False, only=None, force=False, dry=False):
    """See the top of this file. Returns {step key: (status, detail)} with
    status one of done / skipped / failed / waiting / would run."""
    started = time.time()
    results = {}
    order = []
    notes = []
    if unreal is None:
        _log("this runs inside the Unreal editor (Python console).")
        return results
    if _in_pie() and not dry:
        _log("Play-in-editor is running. Stop it first, then run() again.")
        return results

    chosen, unknown = _selected(only, maps)
    for name in unknown:
        _log("no step or group named '{}'. steps() lists them.".format(name))
    if not chosen:
        _log("nothing selected.")
        return results

    stamps = _read_stamps()
    ran = set()
    _log("{} step(s){}{}".format(len(chosen), ", forced" if force else "", ", dry run" if dry else ""))

    for step in chosen:
        key = step["key"]
        order.append(key)
        print("\n[update] === {} : {} ===".format(key, step["title"]))
        try:
            calls = step["calls"]
            if step.get("plan"):
                calls = globals()[step["plan"]](step)

            blocked = _missing_needs(step)
            if blocked:
                results[key] = ("waiting", blocked[1])
                _log("waiting: " + blocked[1])
                continue

            sig = _signature(step, calls, stamps["files"])
            lost = [a for a in step.get("expect", ()) if not _asset_exists(a)]
            upstream = sorted(ran & set(step.get("after", ())))
            old = stamps["steps"].get(key, {}).get("sig")
            if force:
                why = "forced"
            elif step.get("always"):
                why = "checked every time"
            elif lost:
                why = "{} is missing".format(lost[0].rsplit("/", 1)[-1])
            elif upstream:
                why = "{} ran".format(", ".join(upstream))
            elif old != sig:
                why = "first run here" if old is None else "its sources changed"
            else:
                results[key] = ("skipped", "up to date")
                _log("up to date, skipped")
                continue

            if dry:
                results[key] = ("would run", why)
                _log("would run ({})".format(why))
                continue

            _log("running ({})".format(why))
            for script, fn_name, kwargs in calls:
                ns = _load(script)
                fn = ns.get(fn_name)
                if not callable(fn):
                    raise RuntimeError("{} has no {}()".format(script, fn_name))
                args = ", ".join("{}={!r}".format(k, v) for k, v in sorted(kwargs.items()))
                _log("{} {}({})".format(script, fn_name, args))
                if fn(**kwargs) is False:
                    raise RuntimeError("{} {}() reported failure (see its lines above)".format(script, fn_name))
            still = [a for a in step.get("expect", ()) if not _asset_exists(a)]
            if still:
                raise RuntimeError("ran, but {} was not made (see the lines above)".format(", ".join(still)))

            if not step.get("check"):
                ran.add(key)
            results[key] = ("done", why)
            stamps["steps"][key] = {"sig": sig, "when": time.strftime("%Y-%m-%d %H:%M:%S")}
            if step.get("note"):
                notes.append(step["note"])
        except Skip as skip:
            results[key] = ("skipped", str(skip))
            _log("skipped: {}".format(skip))
        except Exception as exc:      # keep going: the other steps may still be useful
            traceback.print_exc()
            results[key] = ("failed", "{}: {}".format(type(exc).__name__, exc))
            stamps["steps"].pop(key, None)
            _log("FAILED: {}".format(results[key][1]))

    if not dry:
        try:
            _write_stamps(stamps)
        except OSError as exc:
            _log("could not write {} ({}): the next run repeats every step".format(_stamp_path(), exc))
        if ran:
            for root in ("/Game/QuietRift/Data", "/Game/Meshes", "/Game/QuietRift/Materials",
                         "/Game/QuietRift/Characters/Materials"):
                try:
                    unreal.EditorAssetLibrary.save_directory(root, only_if_is_dirty=True, recursive=True)
                except Exception:
                    pass

    _summary(results, order, notes, ran, maps or any(s.get("maps") for s in chosen), dry,
             time.time() - started)
    return results


def _summary(results, order, notes, ran, did_maps, dry, seconds):
    titles = {s["key"]: s["title"] for s in STEPS}
    print("\n[update] ================= summary ({:.0f} s) =================".format(seconds))
    for status, head in (("done", "Done"), ("would run", "Would run"), ("skipped", "Skipped"),
                         ("failed", "FAILED"), ("waiting", "Waiting for something outside this script")):
        rows = [k for k in order if results.get(k, ("",))[0] == status]
        if not rows:
            continue
        print("[update] {}:".format(head))
        for k in rows:
            print("[update]   {:<11} {}  --  {}".format(k, titles[k], results[k][1]))
    todo = []
    if ran:
        todo.append(RESTART_NOTE)
    todo.extend(notes)
    for step in STEPS:
        if results.get(step["key"], ("",))[0] in ("done", "skipped"):
            todo.extend(o["hint"] for o in step.get("optional", ()) if not _glob(o["glob"]))
    if not did_maps and not dry:
        if not _asset_exists("/Game/Maps/L_Prologue_Ship"):
            todo.append("L_Prologue_Ship does not exist yet, so the main menu skips the prologue. "
                        "run(maps=True, only=['ship']) builds it.")
        todo.append(MAPS_NOTE)
    if any(v[0] == "failed" for v in results.values()):
        todo.append("Scroll up to the first '[update] FAILED' for the traceback; after fixing, run() again "
                    "(finished steps are skipped).")
    if todo:
        print("[update] Left for you:")
        for line in todo:
            print("[update]   - " + line)
    else:
        print("[update] Nothing left to do by hand.")
