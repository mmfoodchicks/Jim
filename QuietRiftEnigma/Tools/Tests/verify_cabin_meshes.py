"""Run in a disposable Blender process, clears the scene. No export or asset writes.
blender -b --factory-startup --python-exit-code 1 --python verify_cabin_meshes.py
"""
from pathlib import Path
import re
import sys

import bpy
from mathutils import Vector

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "Tools/BlenderScripts"))
import qr_generate_walls_structures as generator

# Inspect the original render geometry before FBX export, UCX boxes or LOD copies.
generator.finalize_asset = generator.add_socket = lambda *args, **kwargs: None


def bounds(objects):
    corners = [o.matrix_world @ Vector(c) for o in objects for c in o.bound_box]
    return [Vector(fn(p[i] for p in corners) for i in range(3)) for fn in (min, max)]


cpp = (root / "Source/QuietRiftEnigma/Private/QRFramePiece.cpp").read_text(encoding="utf8")
plans = re.findall(r'TEXT\("BLD_(\w+)"\),Kind::(\w+),', cpp)
assert len(plans) == 13
for name, kind in plans:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    getattr(generator, "gen_" + name.lower())()
    bpy.context.view_layer.update()
    lo, hi = bounds(o for o in bpy.data.objects if o.type == 'MESH')
    size = hi - lo
    assert min(size) > .01, name
    if kind in ("Floor", "Base", "Flat", "Pitch"):
        assert abs(size.x - 4) < .1 and abs(size.y - 4) < .1, name
    elif kind == "Door":
        assert abs(size.y - 1.18) < .05 and abs(size.z - 2.18) < .01, name
    else:
        assert abs(size.y - 4) < .1 and abs(size.z - (1.5 if kind == "Half" else 3)) < .01, name
    if kind == "Opening":
        left = bounds([bpy.data.objects["Doorway_Left"]])[1]
        right = bounds([bpy.data.objects["Doorway_Right"]])[0]
        header = bounds([bpy.data.objects["Doorway_Header"]])[0]
        assert abs((right.y - left.y) * 4 / size.y - 1.2) < .001
        assert abs((header.z - lo.z) * 3 / size.z - 2.2) < .001
    print(name, tuple(round(v, 3) for v in size))
print("Cabin source geometry and opening checked")
