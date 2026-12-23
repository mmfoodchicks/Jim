"""Run: python3 Tools/Tests/test_item_folders.py
No two item scripts make the same item in two folders. The editor calls that a
"Duplicate Asset ID" and the asset manager then keeps either of the two."""
import collections
import glob
import os
import sys
import types

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCRIPTS = os.path.join(ROOT, "Tools", "EditorScripts")


class Any:
    """Stands in for whatever the scripts ask `unreal` for while loading."""
    def __getattr__(self, name):
        if name.startswith("__"):
            raise AttributeError(name)
        return Any()

    def __call__(self, *args, **kwargs):
        return Any()

    def __str__(self):
        return ROOT

    __fspath__ = __str__


class Unreal(types.ModuleType):
    def __getattr__(self, name):
        if name.startswith("__"):
            raise AttributeError(name)
        return Any()


def load(name):
    path = os.path.join(SCRIPTS, name)
    space = {"__name__": "test", "__file__": path}
    with open(path, encoding="utf-8") as f:
        exec(compile(f.read(), path, "exec"), space)
    return space


def main():
    sys.modules["unreal"] = Unreal("unreal")
    made = collections.defaultdict(lambda: collections.defaultdict(set))
    meshes = load("qr_seed_items.py")
    for folder, bucket in meshes["FOLDER_TO_BUCKET"].items():
        for path in glob.glob(os.path.join(ROOT, "Content", "Meshes", folder, "SM_*.fbx")):
            name = os.path.basename(path)[:-4]
            if not name.startswith(("SM_FLR_", "SM_NAT_")):
                made[name[3:]][bucket].add("qr_seed_items")
    for row in meshes["BORROWED_MESH_ITEMS"]:
        made[row[0]][row[2]].add("qr_seed_items")
    drops = load("qr_seed_drop_items.py")
    for item in drops["DROP_ITEM_IDS"]:
        made[item][drops["_rule_for"](item)[0]].add("qr_seed_drop_items")
    arsenal = load("qr_seed_crude_arsenal.py")
    for group, bucket in (("CRUDE_MELEE", "Weapons"), ("METAL_BLADES", "Weapons"), ("BOWS", "Weapons"), ("SHIELDS", "Weapons"),
                          ("ARMOR", "Clothing"), ("ARROWS", "AmmoAttachments")):
        for item in arsenal[group]:
            made[item][bucket].add("qr_seed_crude_arsenal")
    for row in arsenal["CONTAINERS"]:
        made[row[0]]["Containers"].add("qr_seed_crude_arsenal")
    for row in load("qr_seed_entry_tools.py")["TOOLS"]:
        made[row[0]]["Tools"].add("qr_seed_entry_tools")
    bad = {item: where for item, where in made.items() if len(where) > 1}
    for item, where in sorted(bad.items()):
        print("{}: {}".format(item, "; ".join("{} by {}".format(b, ", ".join(sorted(s))) for b, s in sorted(where.items()))))
    if len(made) < 300:
        print("only {} items found: the scripts changed shape".format(len(made)))
        return 1
    print("item folders: {} items, {}".format(len(made), "FAILED" if bad else "OK"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
