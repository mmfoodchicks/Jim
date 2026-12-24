#!/usr/bin/env python3
"""Restored Fab pack files.  Run: python3 Tools/Tests/test_pack_files.py

1. every file in qr_pack_files.tsv is in Content with that size and hash
   (as a Git LFS pointer here, as the real file on a full checkout)
2. qr_check_packs.py tells ok / placeholder / missing / different apart,
   and reports a wrong or empty link (stand-in `unreal`)
3. qr_wire_fab_packs.py does not guess a material and only previews by default
4. the starter village in C++ and in qr_spawn_starter_village.py share one list of names
"""
import contextlib
import hashlib
import io
import os
import re
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, "..", ".."))
SCRIPTS = os.path.join(PROJECT, "Tools", "EditorScripts")
fails = []


def check(ok, msg):
    if not ok:
        fails.append(msg)
        print("FAIL " + msg)
    return ok


def load(name, unreal=None):
    path = os.path.join(SCRIPTS, name)
    ns = {"__name__": name[:-3], "__file__": path}
    old = sys.modules.pop("unreal", None)
    if unreal is not None:
        sys.modules["unreal"] = unreal
    try:
        with open(path, encoding="utf-8") as f:
            exec(compile(f.read(), path, "exec"), ns)
    finally:
        sys.modules.pop("unreal", None)
        if old is not None:
            sys.modules["unreal"] = old
    return ns


def quiet(fn, *args, **kw):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        res = fn(*args, **kw)
    return res, out.getvalue()


packs = load("qr_check_packs.py")

# 1. the list against the files
rows = list(packs["_rows"]())
check(len(rows) == 1898, "list has {} rows".format(len(rows)))
check(len({r[0].lower() for r in rows}) == len(rows), "a path is listed twice")
bad = []
for path, size, sha in rows:
    full = os.path.join(PROJECT, "Content", path)
    if packs["file_state"](full, size, sha) == "placeholder":
        text = open(full, encoding="utf-8").read()
        m = re.search(r"oid sha256:([0-9a-f]{64})\nsize (\d+)", text)
        if not m or not m.group(1).startswith(sha) or int(m.group(2)) != size:
            bad.append(path)
    elif packs["file_state"](full, size, sha) != "ok":
        bad.append(path)
check(not bad, "{} files differ from the list, first {}".format(len(bad), bad[:3]))

# every asset the link check asks for was restored
listed = {r[0].rsplit(".", 1)[0] for r in rows}
for group in ("SLOTS", "INSTANCES", "CLIPS"):
    for asset in packs[group]:
        check(asset[len("/Game/"):] in listed, "{} is asked for but was not restored".format(asset))

# 2a. file states
with tempfile.TemporaryDirectory() as tmp:
    p = os.path.join(tmp, "a.uasset")
    data = b"\xc1\x83\x2a\x9e" + b"x" * 2000
    sha = hashlib.sha256(data).hexdigest()[:16]
    state = packs["file_state"]
    check(state(p, len(data), sha) == "missing", "missing file")
    open(p, "wb").write(b"version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 9\n")
    check(state(p, len(data), sha) == "placeholder", "pointer file")
    open(p, "wb").write(data)
    check(state(p, len(data), sha) == "ok" and state(p, len(data), sha, True) == "ok", "good file")
    check(state(p, len(data) + 1, sha) == "different", "other size")
    open(p, "wb").write(data[:-1] + b"y")
    check(state(p, len(data), sha) == "ok" and state(p, len(data), sha, True) == "different", "other content, deep only")


# 2b. links, with a small stand-in editor
class Obj:
    def __init__(self, name="", **props):
        self.name, self.props = name, props

    def get_name(self):
        return self.name

    def get_editor_property(self, key):
        return self.props[key]


class Skeletal(Obj):
    pass


def editor(broken):
    assets = {}
    for path, want in packs["SLOTS"].items():
        slots = [Obj(material_interface=Obj("MI_Wrong" if broken else w)) for w in want]
        skel = "/SK_" in path
        assets[path] = (Skeletal if skel else Obj)(path, **{"materials" if skel else "static_materials": slots})
    for path, want in packs["INSTANCES"].items():
        values = [Obj(parameter_value=None if broken else Obj("T"))]
        assets[path] = Obj(path, parent=Obj(want), texture_parameter_values=values)
    for path, want in packs["CLIPS"].items():
        assets[path] = Obj(path, skeleton=None if broken else Obj(want))
    return types.SimpleNamespace(SkeletalMesh=Skeletal, load_asset=assets.get)


count = sum(len(packs[g]) for g in ("SLOTS", "INSTANCES", "CLIPS"))


def links(unreal):
    return quiet(load("qr_check_packs.py", unreal)["check_links"])[0]


good = links(editor(False))
check(good == ([], []), "sound links reported: {}".format(good))
wrong, unasked = links(editor(True))
check(len(wrong) == count and not unasked, "{} of {} broken links reported".format(len(wrong), count))
wrong, unasked = links(types.SimpleNamespace(SkeletalMesh=Skeletal, load_asset=lambda p: None))
check(len(wrong) == count and not unasked, "assets that do not load are not reported")
# an asset without the property we read: not a wrong link, and not a good one
wrong, unasked = links(types.SimpleNamespace(SkeletalMesh=Skeletal, load_asset=lambda p: Obj(p)))
check(not wrong and len(unasked) == count, "a renamed property counts as {} wrong, {} unasked".format(len(wrong), len(unasked)))

# 3. the script that guessed
wire = load("qr_wire_fab_packs.py", types.SimpleNamespace())
check(wire["run"].__defaults__ == (None, True), "qr_wire_fab_packs.run() must preview by default")


class Mesh:
    def __init__(self):
        self.set = []

    def get_name(self):
        return "SM_Crate"

    def get_num_sections(self, _lod):
        return 1

    def get_material(self, _i):
        return None

    def get_material_slot_names(self):
        return ["lid"]

    def set_material(self, i, m):
        self.set.append((i, m.get_name()))


wire["unreal"] = types.SimpleNamespace(EditorAssetLibrary=types.SimpleNamespace(save_loaded_asset=lambda m: True))
for mats, want in (([Obj("M_First"), Obj("M_Other")], []), ([Obj("M_First"), Obj("MI_Lid")], [(0, "MI_Lid")])):
    mesh = Mesh()
    quiet(wire["_wire_mesh_materials"], mesh, mats, False, {"mesh_slots_wired": 0})
    check(mesh.set == want, "materials {} gave {}, expected {}".format([m.get_name() for m in mats], mesh.set, want))

# 4. the village the game spawns uses the names of the editor script, each once
source = open(os.path.join(PROJECT, "Source", "QuietRiftEnigma", "Private", "QRGameMode.cpp"), encoding="utf-8").read()
village = load("qr_spawn_starter_village.py", types.SimpleNamespace())["DEFAULT_NAMES"]
used = []
for start in ("bool AQRGameMode::SpawnStarterColonist(", "void AQRGameMode::SpawnFieldVeterans("):
    body = source[source.index(start):]
    body = body[body.index("Names[]"):]
    used += re.findall(r'TEXT\("([^"]+)"\)', body[:body.index("}")])
check(len(used) == 11 and len(set(used)) == 11, "the game spawns {}".format(used))
check(set(used) <= set(village), "not in the user's list: {}".format(sorted(set(used) - set(village))))

print("pack files: {} rows, {} link checks".format(len(rows), count))
print("{} FAILED".format(len(fails)) if fails else "all pass")
sys.exit(1 if fails else 0)
