"""
qr_check_packs.py -- are the restored Fab pack files here, and do their links work?

In June the packs moved from /Game/Fabs/<Pack> to /Game/<Pack>. Files that were
saved while Unreal could not find what they pointed to lost those links: grey
materials, meshes with the wrong material, clips without a skeleton, silent sound
cues. On 2026-12-24 the damaged files went back to their May copies.
qr_pack_files.tsv lists them: path under Content, size in bytes, start of the
SHA-256.

  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_check_packs.py').read())
  run()             read only: changes and saves nothing
  run(deep=True)    also reads every file through (1.6 GB) and compares its SHA-256

qr_update.py runs this first.
"""

import hashlib
import os

try:
    import unreal
except ImportError:          # the file check also runs outside the editor
    unreal = None

LFS_HEAD = b"version https://git-lfs"
SHOWN = 12

# asset -> what it must be linked to. A few from each kind of damage.
SLOTS = {
    "/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_Pine1": ("MI_Jungle_Pine1_Leaves", "MI_Jungle_Pine1_Trunk"),
    "/Game/ScifiJungle/Models/Nature/Foliage/Jungle/SM_Jungle_PolypeGrass1": ("MI_Jungle_Polype_Grass1",),
    "/Game/IndustryPropsPack6/Meshes/SM_Barrel02": ("MI_Barrel01_1",),
    "/Game/German_Shepherd_3D_Model/Models/SK_GermanShepherd_01": ("MI_German_Shepherd_Opaque",
                                                                  "MI_German_Shepherd_Transparent"),
}
INSTANCES = {
    "/Game/German_Shepherd_3D_Model/Materials/MI_German_Shepherd_Opaque": "M_Master_Opaque",
    "/Game/OWD_Plants_Pack/Plants/Materials/MI_Plant_01_1_Leaves_G": "MI_Plant_Master",
}
CLIPS = {
    "/Game/German_Shepherd_3D_Model/Animations/A_type1_Walk_Loop_v01": "SKEL_Dogs_type1",
}


def _log(msg):
    print("[packs] " + msg)


def _content_dir():
    if unreal is not None:
        return unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    return os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content"))


def _rows():
    folder = os.path.join(_content_dir(), "..", "Tools", "EditorScripts")
    with open(os.path.join(folder, "qr_pack_files.tsv"), encoding="utf-8") as f:
        for line in f:
            if line.strip():
                path, size, sha = line.rstrip("\n").split("\t")
                yield path, int(size), sha


def file_state(path, size, sha="", deep=False):
    """ok / missing / placeholder (Git LFS has not downloaded it) / different."""
    try:
        here = os.path.getsize(path)
        with open(path, "rb") as f:
            if here < 1024 and f.read(len(LFS_HEAD)) == LFS_HEAD:
                return "placeholder"
            if here != size:
                return "different"
            if deep:
                f.seek(0)
                h = hashlib.sha256()
                for part in iter(lambda: f.read(1 << 20), b""):
                    h.update(part)
                return "ok" if h.hexdigest().startswith(sha) else "different"
        return "ok"
    except OSError:
        return "missing"


def check_files(deep=False):
    """{state: [paths]} for every restored file."""
    root = _content_dir()
    found = {"ok": [], "missing": [], "placeholder": [], "different": []}
    for path, size, sha in _rows():
        found[file_state(os.path.join(root, path), size, sha, deep)].append(path)
    return found


def _name(obj):
    return obj.get_name() if obj is not None else "nothing"


def _slot_names(mesh):
    prop = "materials" if isinstance(mesh, unreal.SkeletalMesh) else "static_materials"
    return [_name(s.get_editor_property("material_interface")) for s in mesh.get_editor_property(prop)]


def check_links():
    """Loads a few restored assets. Returns (links that are wrong, assets that
    could not be asked)."""
    wrong, unasked = [], []

    def ask(path, question):
        try:
            asset = unreal.load_asset(path)
            if asset is None:
                wrong.append(path + " does not load")
                return
            problem = question(asset)
            if problem:
                wrong.append("{}: {}".format(path, problem))
        except Exception as exc:  # noqa: BLE001 - a renamed property is not a broken link
            unasked.append("{} ({})".format(path, exc))

    for path, want in SLOTS.items():
        def slots(mesh, want=want):
            have = _slot_names(mesh)
            lost = [w for w in want if w not in have]
            return "slots are {}, {} missing".format(have, lost) if lost else ""
        ask(path, slots)
    for path, want in INSTANCES.items():
        def instance(mi, want=want):
            parent = _name(mi.get_editor_property("parent"))
            if parent != want:
                return "parent is {}, not {}".format(parent, want)
            values = [v.get_editor_property("parameter_value") for v in mi.get_editor_property("texture_parameter_values")]
            empty = sum(v is None for v in values)
            return "{} of {} textures empty".format(empty, len(values)) if empty else ""
        ask(path, instance)
    for path, want in CLIPS.items():
        def clip(anim, want=want):
            have = _name(anim.get_editor_property("skeleton"))
            return "" if have == want else "skeleton is {}, not {}".format(have, want)
        ask(path, clip)
    return wrong, unasked


def run(deep=False):
    """Read only. False when files are not downloaded or a link is wrong."""
    found = check_files(deep)
    _log("restored pack files: {} here, {} not downloaded, {} missing, {} changed since".format(
        len(found["ok"]), len(found["placeholder"]), len(found["missing"]), len(found["different"])))
    for state in ("placeholder", "missing", "different"):
        for path in found[state][:SHOWN]:
            _log("  {}: {}".format(state, path))
        if len(found[state]) > SHOWN:
            _log("  ... and {} more".format(len(found[state]) - SHOWN))
    if found["placeholder"] or found["missing"]:
        _log("close the editor, open a command prompt in the Jim folder, type:  git lfs pull")
        return False
    if unreal is None:
        return True
    wrong, unasked = check_links()
    total = len(SLOTS) + len(INSTANCES) + len(CLIPS)
    for line in wrong:
        _log("  wrong link: " + line)
    for line in unasked:
        _log("  could not ask: " + line)
    _log("links: {} of {} assets are linked as they should be".format(total - len(wrong) - len(unasked), total))
    return not wrong
