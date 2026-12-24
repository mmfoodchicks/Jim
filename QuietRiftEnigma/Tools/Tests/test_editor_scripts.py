#!/usr/bin/env python3
"""Offline checks for Tools/EditorScripts and the data CSVs.

    python3 Tools/Tests/test_editor_scripts.py        (from QuietRiftEnigma/)

No Unreal needed, under a minute. What it proves, and what it does not:

  1. every qr_*.py parses
  2. every qr_*.py and DT_*.csv a script names exists
  3. every (script, function, arguments) qr_update.py calls exists
  4. every CSV that is imported into a DataTable has the columns of its
     C++ row struct (read from Source/), and its int / float / bool /
     enum cells hold values of that type
  5. the append scripts agree with the tables: running each with
     replace=True on a copy changes no row
  6. qr_update.run() against a small stand-in `unreal` module: a clean
     run, a run where one step raises, a run with everything up to date,
     plus dry / only / maps / force and the outside-file checks

It does NOT prove that a script works inside the editor: the stand-in
replaces every step with a recorder, so no real Unreal call is made.
"""

import ast
import contextlib
import csv
import io
import os
import re
import shutil
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, "..", ".."))
SCRIPTS = os.path.join(PROJECT, "Tools", "EditorScripts")
DATA = os.path.join(PROJECT, "Content", "QuietRift", "Data")
SOURCE = os.path.join(PROJECT, "Source")

FAILS = []


def check(ok, what):
    if not ok:
        FAILS.append(what)
        print("FAIL " + what)
    return ok


def script_files():
    return sorted(f for f in os.listdir(SCRIPTS) if f.startswith("qr_") and f.endswith(".py"))


def read(path):
    with open(path, "r", encoding="utf-8") as f:
        return f.read()


def load_module(name, extra=None):
    """Exec a script the way qr_update does (own namespace, __file__ set)."""
    path = os.path.join(SCRIPTS, name)
    ns = {"__name__": name[:-3], "__file__": path}
    # "unreal" in extra stands in for the editor module while the file loads;
    # without it the script takes its offline branch (import unreal fails).
    fake = (extra or {}).get("unreal")
    had = sys.modules.pop("unreal", None)
    if fake is not None:
        sys.modules["unreal"] = fake
    try:
        with contextlib.redirect_stdout(io.StringIO()):
            exec(compile(read(path), path, "exec"), ns)
    finally:
        sys.modules.pop("unreal", None)
        if had is not None:
            sys.modules["unreal"] = had
    return ns


# ── 1. parse ───────────────────────────────────────────────────────
def test_parse():
    trees = {}
    for name in script_files():
        try:
            trees[name] = ast.parse(read(os.path.join(SCRIPTS, name)), name)
        except SyntaxError as exc:
            check(False, "{} does not parse: {}".format(name, exc))
    # Python's unreal.Rotator takes roll, pitch, yaw; C++ takes pitch, yaw, roll. Name them.
    for name, tree in trees.items():
        for node in ast.walk(tree):
            if (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute) and node.func.attr == "Rotator"
                    and any(not (isinstance(a, ast.Constant) and a.value == 0) for a in node.args)):
                check(False, "{}:{} gives unreal.Rotator angles without their names".format(name, node.lineno))
    print("parse: {} scripts".format(len(trees)))
    return trees


# ── 2. names that must exist ───────────────────────────────────────
GENERATED_CSV = {"DT_Recipes_struct.csv", "DT_ResearchGraph_struct.csv", "DT_LeaderDirectives.csv"}


def test_references():
    tools = os.path.join(PROJECT, "Tools")
    known = set()
    for sub in ("EditorScripts", "BlenderScripts", "AudioScripts", "Tests"):
        folder = os.path.join(tools, sub)
        if os.path.isdir(folder):
            known.update(os.listdir(folder))
    csvs = set(os.listdir(DATA)) | set(os.listdir(os.path.join(DATA, "Prologue"))) | GENERATED_CSV
    count = 0
    for name in script_files():
        src = read(os.path.join(SCRIPTS, name))
        for ref in sorted(set(re.findall(r"\bqr_[a-z0-9_]+\.py\b", src))):
            count += 1
            check(ref in known, "{} names {}, which does not exist".format(name, ref))
        for ref in sorted(set(re.findall(r"""_(?:load|run)_sibling\(\s*["'](qr_[a-z0-9_]+)(?:\.py)?["']""", src))):
            count += 1
            check(ref + ".py" in known, "{} loads sibling {}, which does not exist".format(name, ref))
        for ref in sorted(set(re.findall(r"\bDT_[A-Za-z_]+\.csv\b", src))):
            count += 1
            check(ref in csvs, "{} names {}, which is not in Content/QuietRift/Data".format(name, ref))
    print("references: {} checked".format(count))


# ── 3. qr_update's steps ───────────────────────────────────────────
def top_functions(tree):
    return {n.name: n for n in tree.body if isinstance(n, ast.FunctionDef)}


def test_steps(trees, update):
    keys = [s["key"] for s in update["STEPS"]]
    check(len(keys) == len(set(keys)), "qr_update: duplicate step keys")
    calls = 0
    for step in update["STEPS"]:
        for dep in step.get("after", ()):
            check(dep in keys, "step {}: after names unknown step {}".format(step["key"], dep))
            if dep in keys:
                check(keys.index(dep) < keys.index(step["key"]),
                      "step {} runs before {}, which it depends on".format(step["key"], dep))
        if step.get("plan"):
            check(callable(update.get(step["plan"])), "step {}: no plan function {}".format(step["key"], step["plan"]))
        for script, fn, kwargs in step["calls"]:
            calls += 1
            if not check(script in trees, "step {}: {} does not exist".format(step["key"], script)):
                continue
            node = top_functions(trees[script]).get(fn)
            if not check(node is not None, "step {}: {} has no {}()".format(step["key"], script, fn)):
                continue
            params = [a.arg for a in node.args.args + node.args.kwonlyargs]
            required = len(node.args.args) - len(node.args.defaults)
            for kw in kwargs:
                check(kw in params or node.args.kwarg is not None,
                      "step {}: {}.{}() takes no '{}'".format(step["key"], script, fn, kw))
            check(all(p in kwargs for p in params[:required]),
                  "step {}: {}.{}() has required arguments qr_update does not pass".format(step["key"], script, fn))
        for need in step.get("files", ()):
            check({"glob", "head", "make"} <= set(need), "step {}: a files entry lacks glob/head/make".format(step["key"]))
    # maps: every level-changing script must sit behind maps=True
    level_calls = ("save_current_level", "new_level(", "load_level(", "spawn_actor_from_class")
    for step in update["STEPS"]:
        if step.get("maps"):
            continue
        for script, fn, kwargs in step["calls"]:
            src = read(os.path.join(SCRIPTS, script))
            direct = [c for c in level_calls if c in src]
            # Allowed: scripts whose level work is switched off by an argument we pass,
            # or lives in a function qr_update never calls.
            allowed = {"qr_import_scan_textures.py": "paint_level=False",
                       "qr_seed_items.py": "icon capture rig only with with_icons=True",
                       "qr_apply_pbr_manifest.py": "repair_scene() only; run() imports assets"}
            if direct and script not in allowed:
                check(False, "step {} ({}) touches a level ({}) but is not a maps step".format(
                    step["key"], script, direct[0]))
    print("steps: {} steps, {} calls".format(len(keys), calls))


# ── 4. CSV columns against the C++ row structs ─────────────────────
_HEADERS = {}


def _all_headers():
    if not _HEADERS:
        for root, _dirs, files in os.walk(SOURCE):
            for f in files:
                if f.endswith(".h"):
                    with open(os.path.join(root, f), "r", encoding="utf-8", errors="replace") as fh:
                        _HEADERS[os.path.join(root, f)] = fh.read()
    return _HEADERS


def _body_after(src, start):
    depth, i = 1, start
    while i < len(src) and depth:
        depth += {"{": 1, "}": -1}.get(src[i], 0)
        i += 1
    return src[start:i - 1]


def struct_fields(name):
    """[(type, property)] of the UPROPERTY members of struct F<name>."""
    pat = re.compile(r"struct\s+(?:\w+_API\s+)?F%s\b[^;{]*\{" % re.escape(name))
    for src in _all_headers().values():
        m = pat.search(src)
        if m:
            body = _body_after(src, m.end())
            return [(p.group(1).strip(), p.group(2)) for p in re.finditer(
                r"UPROPERTY\s*\((?:[^()]|\([^()]*\))*\)\s*([^;{=]+?)\s+(\w+)\s*(?:=[^;]*|\{[^;]*\})?;", body)]
    return None


def enum_values(name):
    pat = re.compile(r"enum\s+class\s+%s\b[^{;]*\{" % re.escape(name))
    for src in _all_headers().values():
        m = pat.search(src)
        if m:
            body = re.sub(r"//[^\n]*", "", _body_after(src, m.end()))
            body = re.sub(r"UMETA\s*\((?:[^()]|\([^()]*\))*\)", "", body)
            return {e.split("=")[0].strip() for e in body.split(",") if e.split("=")[0].strip()}
    return None


def read_rows(path):
    with io.open(path, "r", encoding="utf-8-sig", newline="") as f:
        return [r for r in csv.reader(f) if r]


# Cells that are not of their column's type, known and left as the design
# sheet has them. No C++ reads these three armory tables (weapon numbers
# live in QRWeaponComponent.cpp); what UE's importer makes of "20 / 12" or
# "4x" was not checked in the editor.
KNOWN_ODD_CELLS = {("DT_ArmoryAmmo", "Batch"): "AMO_DMR holds '20 / 12' (two benches)",
                   ("DT_ArmoryAttachments", "Zoom"): "written as '4x'"}


def check_table(label, rows, struct, may_miss=()):
    fields = struct_fields(struct)
    if not check(fields is not None, "{}: struct F{} not found in Source/".format(label, struct)):
        return
    header = rows[0]
    check(header[0] == "---", "{}: first column is '{}', not the row-name column '---' "
                              "(UE takes the first column as the row name and fills no property from it)".format(label, header[0]))
    props = [p for _t, p in fields]
    cols = header[1:]
    missing = [p for p in props if p not in cols and p not in may_miss]
    extra = [c for c in cols if c not in props]
    check(not missing, "{}: F{} properties with no column: {}".format(label, struct, missing))
    check(not extra, "{}: columns F{} has no property for: {}".format(label, struct, extra))
    stale = [p for p in may_miss if p in cols]
    check(not stale, "{}: {} now has a column; drop it from the allowed-missing list".format(label, stale))
    names = [r[0] for r in rows[1:]]
    dupes = sorted({n for n in names if names.count(n) > 1})
    check(not dupes, "{}: duplicate row names {}".format(label, dupes[:5]))
    types = dict((p, t) for t, p in fields)
    for r in rows[1:]:
        check(len(r) == len(header), "{} row {}: {} cells, header has {}".format(label, r[0], len(r), len(header)))
        for col, cell in zip(header[1:], r[1:]):
            t = types.get(col, "")
            ok = True
            if t in ("int32", "int64", "uint8"):
                ok = cell == "" or re.fullmatch(r"-?\d+", cell) is not None
            elif t in ("float", "double"):
                ok = cell == "" or re.fullmatch(r"-?\d+(\.\d+)?([eE]-?\d+)?", cell) is not None
            elif t == "bool":
                ok = cell.lower() in ("", "true", "false", "0", "1")
            elif re.fullmatch(r"E\w+", t):
                values = enum_values(t)
                ok = values is None or cell == "" or cell in values
            if not ok and (label, col) not in KNOWN_ODD_CELLS:
                check(False, "{} row {}: {} = '{}' is not a {}".format(label, r[0], col, cell, t))
                break


def test_tables():
    dt = load_module("qr_import_datatables.py")
    tmp = tempfile.mkdtemp(prefix="qr_tables_")
    try:
        with contextlib.redirect_stdout(io.StringIO()):
            paths, _report, counts = dt["_build_crafting_tables"](DATA, tmp)
        check(tuple(counts) == (0, 0), "importer: {} nodes / {} recipes unreachable from a fresh start".format(*counts))
        for csv_name, asset, struct, _module in dt["TABLES"]:
            src = os.path.join(DATA, csv_name)
            if not check(os.path.isfile(src), "importer TABLES names {}, which is missing".format(csv_name)):
                continue
            path = paths.get(csv_name) or dt["with_row_names"](src, tmp)
            # Mission templates: these five keep their C++ defaults (no column on purpose).
            allow = (("RewardItems", "RollWeight", "RewardSource", "LocationRule", "ScoutRadiusMeters")
                     if asset == "DT_MissionTemplates" else ())
            check_table(asset, read_rows(path), struct, allow)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    pro = load_module("qr_seed_prologue_tables.py")
    for asset, struct in pro["PRO_CSV_TABLES"]:
        check_table(asset, read_rows(os.path.join(DATA, "Prologue", asset + ".csv")), struct)

    led = load_module("qr_import_leader_directives.py")
    with contextlib.redirect_stdout(io.StringIO()):
        table, _report, extra, _known = led["build"]()
    check(not extra, "leader directives: bindings for rows the design sheet lacks: {}".format(extra))
    check_table("DT_LeaderDirectives", [led["OUT_COLUMNS"]] + [list(map(str, r)) for r in table],
                "QRLeaderDirectiveRow")

    # The build catalogue is written as CSV text inside qr_seed_data_tables.py.
    seed = read(os.path.join(SCRIPTS, "qr_seed_data_tables.py"))
    m = re.search(r'lines = \["(---,[^"]+)"\]', seed)
    if check(m is not None, "qr_seed_data_tables.py: build catalogue header line not found"):
        check_table("DT_BuildCatalog header", [m.group(1).split(",")], "QRBuildPieceRow")

    # Loose CSVs the game reads at run time must exist where C++ looks.
    catalog = read(os.path.join(SOURCE, "QRItems", "Private", "QRItemCatalog.cpp"))
    loose = sorted(set(re.findall(r'LoadCsv\(TEXT\("([^"]+\.csv)"\)', catalog)))
    check(loose == ["DT_ItemStats.csv", "DT_ItemText.csv", "DT_Items_Master.csv"],
          "QRItemCatalog.cpp now reads {} as loose files; update this test and MANUAL_EDITOR_TASKS.md".format(loose))
    columns = set()
    for name in loose:
        if check(os.path.isfile(os.path.join(DATA, name)), "{} (read as a loose file by QRItemCatalog.cpp) is missing".format(name)):
            columns.update(read_rows(os.path.join(DATA, name))[0])
    for col in sorted(set(re.findall(r'IndexOfByKey\(TEXT\("([^"]+)"\)\)', catalog))):
        check(col in columns, "QRItemCatalog.cpp looks up column '{}', which neither loose CSV has".format(col))
    print("tables: 7 imported, 7 prologue, directives, build catalogue header")


# ── 5. append scripts agree with the tables ────────────────────────
def test_appenders():
    done = 0
    for name in script_files():
        if not name.startswith("qr_append_"):
            continue
        ns = load_module(name)
        main = ns.get("main")
        node = top_functions(ast.parse(read(os.path.join(SCRIPTS, name)))).get("main")
        if main is None or node is None:
            continue
        tmp = tempfile.mkdtemp(prefix="qr_append_")
        try:
            g = main.__globals__
            moved = {}
            for key, value in list(g.items()):
                if isinstance(value, str) and value.endswith(".csv") and os.path.isfile(value) \
                        and os.path.dirname(value) == DATA:
                    shutil.copy(value, tmp)
                    moved[key] = value
                    g[key] = os.path.join(tmp, os.path.basename(value))
            if not check(bool(moved), "{}: found no CSV path to redirect (test needs updating)".format(name)):
                continue
            kwargs = {"replace": True} if "replace" in [a.arg for a in node.args.args] else {}
            with contextlib.redirect_stdout(io.StringIO()):
                main(**kwargs)
            for original in moved.values():
                before = read_rows(original)
                after = read_rows(os.path.join(tmp, os.path.basename(original)))
                was = {tuple(r) for r in before}
                diff = [r for r in after if tuple(r) not in was]
                check(not diff and len(before) == len(after),
                      "{}{} would change {} row(s) of {}: {}".format(
                          name, " --replace" if kwargs else "", len(diff) + abs(len(after) - len(before)),
                          os.path.basename(original), [r[:2] for r in diff[:6]]))
            done += 1
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    crude = load_module("qr_append_crude_arsenal_recipes.py")
    table = {r[0]: r for r in read_rows(os.path.join(DATA, "DT_Recipes.csv"))}
    for row in crude["all_recipes"]():
        check(table.get(row[0]) == row, "crude arsenal: {} differs from DT_Recipes.csv".format(row[0]))
        wood = [p.strip() for p in row[2].split(";") if "GLASSBARK_LOG" in p]
        check(not wood or "BOW" in row[0], "crude arsenal: {} still takes a whole log".format(row[0]))
    print("appenders: {} agree with the tables".format(done))


# ── 6. qr_update against a stand-in unreal ─────────────────────────
class FakeEditor:
    def __init__(self, saved):
        self.saved = saved
        self.assets = set()
        self.dirs = {"/Game/QuantumCharacter"}
        self.unbuilt = set()
        self.level = "L_DevTest"
        self.pie = False
        self.calls = []
        self.raising = set()

    def module(self):
        ed = self
        u = types.ModuleType("unreal")

        class Paths:
            project_dir = staticmethod(lambda: PROJECT + os.sep)
            project_saved_dir = staticmethod(lambda: ed.saved + os.sep)
            project_content_dir = staticmethod(lambda: os.path.join(PROJECT, "Content") + os.sep)
            convert_relative_path_to_full = staticmethod(lambda p: p)

        class EditorAssetLibrary:
            does_asset_exist = staticmethod(lambda p: p in ed.assets)
            does_directory_exist = staticmethod(lambda p: p in ed.dirs)
            save_directory = staticmethod(lambda *a, **k: True)

        class _World:
            get_name = staticmethod(lambda: ed.level)

        class _Subsystem:
            get_editor_world = staticmethod(lambda: _World)
            is_in_play_in_editor = staticmethod(lambda: ed.pie)

        u.Paths = Paths
        u.EditorAssetLibrary = EditorAssetLibrary
        u.UnrealEditorSubsystem = object
        u.LevelEditorSubsystem = object
        u.get_editor_subsystem = lambda cls: _Subsystem
        u.load_object = lambda outer, path: None if path in ed.unbuilt else object()
        return u


def make_update(editor, trees):
    """qr_update with the stand-in unreal; every step function is a recorder."""
    update = load_module("qr_update.py", {"unreal": editor.module()})
    expect_of = {}
    for step in update["STEPS"]:
        last = step["calls"][-1]
        expect_of[(last[0], last[1])] = step.get("expect", ())

    def fake_load(script):
        ns = {}
        for fn in top_functions(trees[script]):
            def recorder(_script=script, _fn=fn, **kwargs):
                editor.calls.append((_script, _fn, kwargs))
                if (_script, _fn) in editor.raising:
                    raise ValueError("boom in " + _script)
                editor.assets.update(expect_of.get((_script, _fn), ()))
                return None
            ns[fn] = recorder
        return ns

    def cheap_hash(path, cache):       # the real one reads ~1 GB of art on a full checkout
        try:
            st = os.stat(path)
            return "{}:{}".format(st.st_size, int(st.st_mtime))
        except OSError:
            return "missing"

    update["run"].__globals__["_load"] = fake_load
    update["run"].__globals__["_file_hash"] = cheap_hash
    return update


def quiet(fn, *args, **kwargs):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        result = fn(*args, **kwargs)
    return result, out.getvalue()


def test_update(trees):
    saved = tempfile.mkdtemp(prefix="qr_saved_")
    try:
        ed = FakeEditor(saved)
        update = make_update(ed, trees)
        plain = [s["key"] for s in update["STEPS"] if not s.get("maps")]
        waiting = {s["key"] for s in update["STEPS"] if update["_missing_needs"](s)}

        # dry: nothing runs, nothing is recorded
        res, out = quiet(update["run"], dry=True)
        check(not ed.calls and not os.path.exists(update["_stamp_path"]()), "dry run called a step or wrote the record")
        check(all(res[k][0] in ("would run", "waiting") for k in plain), "dry run: unexpected status {}".format(res))

        # clean run
        res, out = quiet(update["run"])
        check(list(res) == plain, "clean run: steps {} != {}".format(list(res), plain))
        for k in plain:
            want = "waiting" if k in waiting else "done"
            check(res[k][0] == want, "clean run: {} is {} ({}), expected {}".format(k, res[k][0], res[k][1], want))
        ran_scripts = [c[0] for c in ed.calls]
        for step in update["STEPS"]:
            if step.get("maps"):
                check(not any(c[0] in ran_scripts for c in step["calls"]),
                      "clean run without maps=True called the map step {}".format(step["key"]))
        check(("qr_import_datatables.py", "run", {"overwrite": True}) in ed.calls, "tables step did not pass overwrite=True")
        check(update["_stamp_path"]().startswith(saved), "the record is not under Saved/")
        check(os.path.isfile(update["_stamp_path"]()), "clean run wrote no record")
        check("summary" in out and "Left for you" in out and "Restart the editor" in out, "clean run: summary incomplete")
        check("run(maps=True)" in out, "clean run: summary does not mention the map steps")
        for k in waiting:
            check("Waiting" in out, "clean run: waiting steps are not listed")

        # everything up to date: only the read-only pack check runs every time
        ed.calls.clear()
        res, out = quiet(update["run"])
        check([c[0] for c in ed.calls] == ["qr_check_packs.py"], "second run called {}".format([c[0] for c in ed.calls]))
        check(all(res[k][0] in ("skipped", "waiting") for k in plain if k != "packs"), "second run: {}".format(res))
        check("up to date" in out, "second run does not say 'up to date'")
        check("Restart the editor" not in out, "a run that only checked asks for a restart")

        # a made asset went missing -> only that step, and what depends on it, runs
        ed.assets.discard("/Game/QuietRift/Data/DT_Recipes")
        res, out = quiet(update["run"])
        check(res["tables"][0] == "done" and "missing" in res["tables"][1], "a deleted table did not re-run its step")
        check(res["directives"][0] == "skipped", "an unrelated step re-ran")

        # only + force
        ed.calls.clear()
        res, out = quiet(update["run"], only=["directives"], force=True)
        check(list(res) == ["directives"] and res["directives"][0] == "done", "only/force: {}".format(res))
        res, out = quiet(update["run"], only="data")
        check(set(res) == {"tables", "directives", "prologue", "build"}, "only='data' chose {}".format(sorted(res)))
        res, out = quiet(update["run"], only=["nonsense"])
        check(res == {} and "no step or group named" in out, "an unknown step name is not reported")

        # one step raises: the rest still run, it is not recorded, the next run retries it
        ed2 = FakeEditor(tempfile.mkdtemp(prefix="qr_saved_"))
        try:
            up2 = make_update(ed2, trees)
            ed2.raising.add(("qr_seed_items.py", "run"))
            res, out = quiet(up2["run"])
            check(res["items"][0] == "failed" and "boom" in res["items"][1], "raising step: {}".format(res["items"]))
            others = [k for k in plain if k != "items" and k not in waiting]
            check(all(res[k][0] == "done" for k in others), "a failing step stopped others: {}".format(res))
            check("FAILED" in out and "Traceback" in out, "the failure is not printed with its traceback")
            ed2.raising.clear()
            ed2.calls.clear()
            res, out = quiet(up2["run"])
            check(res["items"][0] == "done", "the failed step was not retried: {}".format(res["items"]))
            check(res["build"][0] == "done" and res["tables"][0] == "skipped",
                  "after the retry: build should follow items, tables should be skipped: {}".format(res))

            # a step whose script reports False, or makes nothing, fails too
            up2["run"].__globals__["_load"] = lambda script: {"run": lambda **k: False, "everything": lambda **k: False}
            res, out = quiet(up2["run"], only=["prologue"], force=True)
            check(res["prologue"][0] == "failed", "a False return is not a failure")
            ed2.assets.clear()
            up2["run"].__globals__["_load"] = lambda script: {"run": lambda **k: None}
            res, out = quiet(up2["run"], only=["directives"], force=True)
            check(res["directives"][0] == "failed" and "was not made" in res["directives"][1],
                  "a step that makes no asset is not a failure")
        finally:
            shutil.rmtree(ed2.saved, ignore_errors=True)

        # C++ not built: the step waits, and nothing was called (so nothing was deleted)
        ed3 = FakeEditor(tempfile.mkdtemp(prefix="qr_saved_"))
        try:
            up3 = make_update(ed3, trees)
            ed3.unbuilt.add("/Script/QRCraftingResearch.QRRecipeTableRow")
            res, out = quiet(up3["run"], only=["tables"])
            check(res["tables"][0] == "waiting" and "build the C++" in res["tables"][1] and not ed3.calls,
                  "unbuilt C++: {}".format(res))
            ed3.dirs.clear()
            res, out = quiet(up3["run"], only=["characters"])
            check(res["characters"][0] == "waiting" and "QuantumCharacter" in res["characters"][1], "missing pack not reported")

            # maps
            ed3.calls.clear()
            res, out = quiet(up3["run"], maps=True, only=["maps"])
            check(res["testmaps"][0] == "done" and
                  [c[2] for c in ed3.calls if c[0] == "qr_create_test_maps.py"] == [{"only": "menu"}, {"only": "dev"}],
                  "missing test maps: {}".format([c for c in ed3.calls if c[0] == "qr_create_test_maps.py"]))
            check(res["dressing"][0] == "done" and res["ship"][0] == "done", "maps run: {}".format(res))
            ed3.assets.update({"/Game/Maps/L_MainMenu", "/Game/Maps/L_DevTest"})
            ed3.calls.clear()
            ed3.level = "L_MainMenu"
            res, out = quiet(up3["run"], maps=True, only=["maps"], force=True)
            check(res["testmaps"][0] == "skipped" and not any(c[0] == "qr_create_test_maps.py" for c in ed3.calls),
                  "existing maps were recreated")
            check(res["dressing"][0] == "skipped" and "L_MainMenu" in res["dressing"][1],
                  "the menu map would have been dressed")
            ed3.pie = True
            res, out = quiet(up3["run"])
            check(res == {} and "Stop it first" in out, "ran during Play-in-editor")
        finally:
            shutil.rmtree(ed3.saved, ignore_errors=True)
    finally:
        shutil.rmtree(saved, ignore_errors=True)

    # outside files: present, LFS pointer, absent
    fake_project = tempfile.mkdtemp(prefix="qr_proj_")
    try:
        ed4 = FakeEditor(os.path.join(fake_project, "Saved"))
        up4 = make_update(ed4, trees)
        up4["run"].__globals__["_project_dir"] = lambda: fake_project
        step = dict(key="x", files=[dict(glob="Art/*.zip", least=1, head=b"PK", make="git lfs pull")])
        got = up4["_missing_needs"](step)
        check(got and got[0] == "files" and "none found" in got[1] and "git lfs pull" in got[1], "absent files: {}".format(got))
        os.makedirs(os.path.join(fake_project, "Art"))
        with open(os.path.join(fake_project, "Art", "a.zip"), "wb") as f:
            f.write(b"version https://git-lfs.github.com/spec/v1\noid sha256:0\n")
        got = up4["_missing_needs"](step)
        check(got and "Git LFS pointers" in got[1], "LFS pointer: {}".format(got))
        with open(os.path.join(fake_project, "Art", "a.zip"), "wb") as f:
            f.write(b"PK\x03\x04rest")
        check(up4["_missing_needs"](step) is None, "a real file is still reported missing")
        # the real content hash notices an edit even when size and time stay
        real = load_module("qr_update.py", {"unreal": ed4.module()})
        real["run"].__globals__["_project_dir"] = lambda: fake_project
        target = os.path.join(fake_project, "Art", "a.zip")
        first = real["_file_hash"](target, {})
        with open(target, "wb") as f:
            f.write(b"PK\x03\x04REST")
        check(real["_file_hash"](target, {}) != first, "content hash did not change with the content")
    finally:
        shutil.rmtree(fake_project, ignore_errors=True)
    print("update: dry, clean, up to date, missing asset, only, force, raising step, False return, "
          "unbuilt C++, missing pack, maps, PIE, outside files")


def main():
    trees = test_parse()
    test_references()
    update = load_module("qr_update.py", {"unreal": FakeEditor(tempfile.gettempdir()).module()})
    test_steps(trees, update)
    test_tables()
    test_appenders()
    test_update(trees)
    status = [l for l in os.popen('git -C "{}" status --short -- Content 2>/dev/null'.format(PROJECT)).read().splitlines()
              if "_generated" in l]
    check(not status, "the test left files under Content: {}".format(status))
    if FAILS:
        print("\n{} FAILED".format(len(FAILS)))
        return 1
    print("\neditor scripts ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
