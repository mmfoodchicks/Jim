"""
qr_setup_survival.py -- one button for the survival crafting data
(2026-12-11). Paste into UE's Python console:

    exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_setup_survival.py').read())
    run()

Runs, in order:
  1. qr_append_primitive_survival.main()
     Stick / stone flake / stone pick item rows, the RC_HAND_* hand
     recipes and the TN_PRIM_* Field Notes research nodes. Idempotent.
  2. qr_seed_items.run()
     Item data assets for every DT_Items_Master row (fixes the log's
     "no item def" warnings). Skip with run(seed_items=False).
  3. qr_import_datatables.run(overwrite=True)
     Rebuilds DT_Recipes, DT_ResearchGraph and the other runtime tables
     with the research gating, so the workbench lists only what you've
     researched. The log's "DT_ResearchGraph is missing" goes away.

The game also works before this runs: the primitive tier ships as C++
fallbacks (built-in hand recipes, built-in TN_PRIM_* nodes and synthesized
item definitions). This script just makes the imported tables match.

Each step runs in its own namespace, so their run()/main() functions
don't overwrite each other (or this file's run()).
"""

import os
import traceback

try:
    _HERE = os.path.dirname(os.path.abspath(__file__))
except NameError:   # exec(open(...).read()) inside UE has no __file__
    import unreal
    _HERE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()),
                         "Tools", "EditorScripts")


def _load(script_name):
    """Exec a sibling qr_*.py into a fresh namespace and return it."""
    path = os.path.join(_HERE, script_name)
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()
    ns = {"__name__": script_name[:-3], "__file__": path}
    exec(compile(src, path, "exec"), ns)
    return ns


def _step(label, fn):
    print("\n[setup-survival] === {} ===".format(label))
    try:
        fn()
        return True
    except Exception:   # keep going: a later step may still be useful
        print("[setup-survival] {} FAILED:".format(label))
        traceback.print_exc()
        return False


def run(seed_items=True, replace_rows=False):
    """seed_items   -- also (re)create item data assets via qr_seed_items.
    replace_rows -- overwrite the primitive rows if they already exist."""
    results = []
    results.append(("append primitive rows", _step(
        "1/3 primitive survival rows",
        lambda: _load("qr_append_primitive_survival.py")["main"](replace=replace_rows))))
    if seed_items:
        results.append(("seed items", _step(
            "2/3 item data assets",
            lambda: _load("qr_seed_items.py")["run"]())))
    results.append(("import data tables", _step(
        "3/3 import data tables",
        lambda: _load("qr_import_datatables.py")["run"](overwrite=True))))

    try:
        import unreal
        unreal.EditorAssetLibrary.save_directory("/Game/QuietRift/Data", only_if_is_dirty=True, recursive=True)
    except Exception:
        pass

    print("\n[setup-survival] summary:")
    for label, ok in results:
        print("[setup-survival]   {:<22} {}".format(label, "ok" if ok else "FAILED (see above)"))
    print("[setup-survival] Restart PIE. B opens hand crafting; F talks to villagers.")
