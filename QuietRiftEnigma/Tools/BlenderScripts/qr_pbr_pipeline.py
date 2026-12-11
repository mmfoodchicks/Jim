"""
Quiet Rift: Enigma -- photoreal asset pipeline (Blender 5.x, headless-safe).

Shared toolkit for the photoreal model pass (2026-12-10). Every builder
script (qr_build_photoreal_*.py) goes through this module so all
outputs follow one contract:

  * Real-world size, metres in Blender (UE imports them as cm 1:1).
  * Hand-held items: +X = forward / muzzle, +Z = up, origin at the grip.
    A SOCKET_Grip empty marks where the hand holds the item; guns also
    get SOCKET_Muzzle. UE imports SOCKET_* empties as mesh sockets.
  * One material slot per texture set. Each slot ships three PNGs next
    to the FBX, in <folder>/Textures/:
        T_<Mesh>[_<k>]_BC.png   base colour (sRGB)
        T_<Mesh>[_<k>]_N.png    tangent normal, DirectX (green down) for UE
        T_<Mesh>[_<k>]_ORM.png  R = ambient occlusion, G = roughness,
                                B = metallic (linear); A = clear-coat
                                weight when the slot has "coat"
        T_<Mesh>[_<k>]_E.png    emissive colour (sRGB), only when the
                                source has glowing parts; the slot's
                                "e_nits" is its luminance at full white
  * Clear coat models a thin glassy layer over a diffuse body (the
    biogenic-silica cuticle on Rift organisms, a resin or lacquer
    finish). The slot's "coat" value is the coat roughness; UE uses the
    clear-coat master for those slots.
  * Content/Meshes/QR_PBR_Manifest.json records every mesh, its slots
    and textures, and where the source came from (licence). The UE
    script qr_apply_pbr_manifest.py reads it to build the materials.

Sources (all CC0 -- free for commercial use, no attribution required;
we credit them anyway in Content/Meshes/QR_PBR_CREDITS.md):
  * Poly Haven  (polyhaven.com)  photoscanned models + PBR textures
  * ambientCG   (ambientcg.com)  scanned / photo-sourced PBR materials

Downloads are cached in QuietRiftEnigma/Saved/QRArtCache/ (gitignored)
so a re-run is offline once the cache is warm. Downloads use curl
(Windows 10+ ships curl.exe) so no Python packages are needed.
"""

import bpy
import bmesh
import json
import math
import os
import subprocess
import zipfile

import numpy as np

from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, "..", ".."))
MESH_ROOT = os.path.join(PROJECT, "Content", "Meshes")
CACHE = os.path.join(PROJECT, "Saved", "QRArtCache")
MANIFEST = os.path.join(MESH_ROOT, "QR_PBR_Manifest.json")

# Disk folder -> UE bucket, mirrors qr_seed_items.FOLDER_TO_BUCKET
# (plus 'nature_rocks', which qr_seed_items must NOT map: rocks are world
# dressing, never items) and EditorScripts/qr_apply_pbr_manifest.py.
FOLDER_TO_BUCKET = {
    'weapons_assets': 'Weapons', 'food_assets': 'Food',
    'attachments_ammo': 'AmmoAttachments', 'rigs_packs': 'RigsPacks',
    'cosmetic_clothing': 'Clothing', 'wildlife': 'Wildlife',
    'Flora': 'Flora', 'remnant_assets': 'Remnant', 'poi_props': 'POIProps',
    'stations': 'Stations', 'vanguard_assets': 'Vanguard',
    'walls_structures': 'Building', 'items_handheld': 'Handheld',
    'wildlife_rigged': 'WildlifeRigged', 'nature_rocks': 'Rocks',
}


# ─── Downloads ───────────────────────────────────────────────────────

def _curl(url, dest=None):
    cmd = ["curl", "-sfL", "--retry", "3", "--connect-timeout", "30", url]
    if dest:
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        cmd += ["-o", dest + ".part"]
    r = subprocess.run(cmd, capture_output=True)
    if r.returncode != 0:
        raise RuntimeError(f"download failed ({r.returncode}): {url}")
    if dest:
        os.replace(dest + ".part", dest)
    return r.stdout


def polyhaven_model(asset, res="2k"):
    """Fetch a Poly Haven model as glTF + textures; returns the .gltf path."""
    d = os.path.join(CACHE, "polyhaven", asset, res)
    marker = os.path.join(d, ".complete")
    if not os.path.exists(marker):
        files = json.loads(_curl(f"https://api.polyhaven.com/files/{asset}"))
        g = files["gltf"][res]["gltf"]
        items = [(os.path.basename(g["url"]), g)] + list(g["include"].items())
        for rel, meta in items:
            p = os.path.join(d, rel)
            if not os.path.exists(p):
                _curl(meta["url"], p)
        open(marker, "w").write("ok")
    for f in os.listdir(d):
        if f.endswith(".gltf"):
            return os.path.join(d, f)
    raise RuntimeError(f"no gltf for {asset}")


def polyhaven_texture(asset, res="1k"):
    """Fetch a Poly Haven texture set; returns dict of map -> path
    (diff, nor_gl, rough, arm, disp where available)."""
    d = os.path.join(CACHE, "polyhaven_tex", asset, res)
    marker = os.path.join(d, "maps.json")
    if not os.path.exists(marker):
        files = json.loads(_curl(f"https://api.polyhaven.com/files/{asset}"))
        out = {}
        for key, name in (("Diffuse", "diff"), ("nor_gl", "nor_gl"),
                          ("Rough", "rough"), ("arm", "arm"),
                          ("AO", "ao"), ("Metal", "metal")):
            if key in files and res in files[key]:
                fmts = files[key][res]
                fmt = "jpg" if "jpg" in fmts else ("png" if "png" in fmts else None)
                if fmt is None:
                    continue
                url = fmts[fmt]["url"]
                p = os.path.join(d, f"{asset}_{name}.{fmt}")
                if not os.path.exists(p):
                    _curl(url, p)
                out[name] = p
        os.makedirs(d, exist_ok=True)
        json.dump(out, open(marker, "w"), indent=1)
    return json.load(open(marker))


def ambientcg(asset, res="1K"):
    """Fetch an ambientCG material zip; returns dict of map -> path
    (diff, nor_gl, rough, metal, ao)."""
    d = os.path.join(CACHE, "ambientcg", f"{asset}_{res}")
    marker = os.path.join(d, "maps.json")
    if not os.path.exists(marker):
        z = os.path.join(CACHE, "ambientcg", f"{asset}_{res}-JPG.zip")
        if not os.path.exists(z):
            _curl(f"https://ambientcg.com/get?file={asset}_{res}-JPG.zip", z)
        with zipfile.ZipFile(z) as zf:
            zf.extractall(d)
        out = {}
        for f in os.listdir(d):
            fl = f.lower()
            p = os.path.join(d, f)
            if fl.endswith("_color.jpg"):
                out["diff"] = p
            elif fl.endswith("_normalgl.jpg"):
                out["nor_gl"] = p
            elif fl.endswith("_roughness.jpg"):
                out["rough"] = p
            elif fl.endswith("_metalness.jpg"):
                out["metal"] = p
            elif fl.endswith("_ambientocclusion.jpg"):
                out["ao"] = p
            elif fl.endswith("_displacement.jpg"):
                out["disp"] = p
            elif fl.endswith("_opacity.jpg"):
                out["opacity"] = p
        json.dump(out, open(marker, "w"), indent=1)
    return json.load(open(marker))


# ─── Scene helpers ───────────────────────────────────────────────────

def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.device = 'CPU'
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 1.0


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def mesh_object(name, bm):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    return link(bpy.data.objects.new(name, me))


def set_active(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_all(obj):
    set_active(obj)
    for m in list(obj.modifiers):
        try:
            bpy.ops.object.modifier_apply(modifier=m.name)
        except RuntimeError:
            obj.modifiers.remove(m)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)


def shade_smooth_auto(obj, angle_deg=35.0):
    """Smooth shading with sharp edges above angle_deg (5.x replacement
    for auto-smooth): mark sharp + Smooth by Angle style split."""
    set_active(obj)
    bpy.ops.object.shade_smooth()
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    lim = math.radians(angle_deg)
    for e in bm.edges:
        if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > lim:
            e.smooth = False
    bm.to_mesh(me)
    bm.free()


def weighted_normals(obj):
    m = obj.modifiers.new("WN", 'WEIGHTED_NORMAL')
    m.keep_sharp = True
    m.weight = 50


def bevel(obj, width, segments=2, angle_deg=30.0):
    m = obj.modifiers.new("Bevel", 'BEVEL')
    m.width = width
    m.segments = segments
    m.limit_method = 'ANGLE'
    m.angle_limit = math.radians(angle_deg)
    m.harden_normals = True
    m.miter_outer = 'MITER_ARC'
    return m


def join(objs, name):
    objs = [o for o in objs if o is not None]
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = name
    o.data.name = name
    return o


def bounds(objs):
    """World-space AABB from the actual vertices. (Object.bound_box is a
    cached evaluation and goes stale after bmesh / data edits until the
    depsgraph updates, which framed previews and collision on the old
    shape.)"""
    import numpy as np
    mn = Vector((1e9, 1e9, 1e9))
    mx = Vector((-1e9, -1e9, -1e9))
    for o in objs:
        if o.type != 'MESH' or not o.data.vertices:
            continue
        co = np.empty(len(o.data.vertices) * 3, dtype=np.float64)
        o.data.vertices.foreach_get("co", co)
        co = co.reshape(-1, 3)
        m = np.array(o.matrix_world)
        w = co @ m[:3, :3].T + m[:3, 3]
        mn = Vector(map(min, mn, w.min(axis=0)))
        mx = Vector(map(max, mx, w.max(axis=0)))
    return mn, mx


def set_origin(obj, point):
    """Move geometry so `point` (world) becomes the object origin at 0,0,0."""
    obj.data.transform(Matrix.Translation(-Vector(point)))
    obj.location = (0, 0, 0)


# ─── Primitive builders (all return mesh objects in world space) ─────

def profile_extrude(name, pts_xz, thickness, y_center=0.0):
    """Closed side-profile polygon in the XZ plane, extruded along Y."""
    bm = bmesh.new()
    h = thickness / 2.0
    front = [bm.verts.new((x, y_center - h, z)) for x, z in pts_xz]
    back = [bm.verts.new((x, y_center + h, z)) for x, z in pts_xz]
    bm.faces.new(front[::-1])
    bm.faces.new(back)
    n = len(pts_xz)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((front[i], front[j], back[j], back[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm)


def profile_extrude_z(name, pts_xy, height, z0=0.0):
    """Closed top-profile polygon in the XY plane, extruded up along Z."""
    bm = bmesh.new()
    bot = [bm.verts.new((x, y, z0)) for x, y in pts_xy]
    top = [bm.verts.new((x, y, z0 + height)) for x, y in pts_xy]
    bm.faces.new(bot[::-1])
    bm.faces.new(top)
    n = len(pts_xy)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bot[i], bot[j], top[j], top[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm)


def lathe(name, profile_rx, segments=32, axis='X', cap=True):
    """Revolve a profile of (axial_pos, radius) pairs around an axis
    through the origin. Radius 0 points close the ends."""
    bm = bmesh.new()
    rings = []
    for a, r in profile_rx:
        ring = []
        if r <= 1e-6:
            if axis == 'X':
                ring = [bm.verts.new((a, 0, 0))]
            elif axis == 'Y':
                ring = [bm.verts.new((0, a, 0))]
            else:
                ring = [bm.verts.new((0, 0, a))]
        else:
            for s in range(segments):
                t = 2 * math.pi * s / segments
                c, si = math.cos(t) * r, math.sin(t) * r
                if axis == 'X':
                    ring.append(bm.verts.new((a, c, si)))
                elif axis == 'Y':
                    ring.append(bm.verts.new((si, a, c)))
                else:
                    ring.append(bm.verts.new((c, si, a)))
        rings.append(ring)
    for r0, r1 in zip(rings, rings[1:]):
        if len(r0) == 1 and len(r1) == 1:
            continue
        if len(r0) == 1:
            for s in range(len(r1)):
                bm.faces.new((r0[0], r1[s], r1[(s + 1) % len(r1)]))
        elif len(r1) == 1:
            for s in range(len(r0)):
                bm.faces.new((r0[(s + 1) % len(r0)], r0[s], r1[0]))
        else:
            for s in range(len(r0)):
                t = (s + 1) % len(r0)
                bm.faces.new((r0[s], r0[t], r1[t], r1[s]))
    if cap:
        if len(rings[0]) > 2:
            bm.faces.new(rings[0][::-1])
        if len(rings[-1]) > 2:
            bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm)


def loft(name, sections, axis='X', cap=True):
    """Skin consecutive cross-sections. sections = [(pos, [(a, b), ...])]:
    axis 'X' -> section points are (y, z) at x = pos; axis 'Z' -> (x, y)
    at z = pos. Every section has the same point count, except that the
    first / last may be a single point (pointed tip). Points run
    counter-clockwise seen from +axis."""
    bm = bmesh.new()
    rings = []
    for pos, pts in sections:
        if axis == 'X':
            rings.append([bm.verts.new((pos, a, b)) for a, b in pts])
        else:
            rings.append([bm.verts.new((a, b, pos)) for a, b in pts])
    for r0, r1 in zip(rings, rings[1:]):
        if len(r0) == 1:
            for s in range(len(r1)):
                bm.faces.new((r0[0], r1[s], r1[(s + 1) % len(r1)]))
        elif len(r1) == 1:
            for s in range(len(r0)):
                bm.faces.new((r0[(s + 1) % len(r0)], r0[s], r1[0]))
        else:
            for s in range(len(r0)):
                t = (s + 1) % len(r0)
                bm.faces.new((r0[s], r0[t], r1[t], r1[s]))
    if cap:
        if len(rings[0]) > 2:
            bm.faces.new(rings[0][::-1])
        if len(rings[-1]) > 2:
            bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm)


def profile_slab(name, pts_xz, thickness_fn, cuts=3, jitter=0.0, seed=1):
    """Flat outline in the XZ plane, filled + subdivided, given a
    per-point thickness along Y: thickness_fn(x, z) -> metres. Used for
    axe heads and knapped stone that thin to an edge. jitter (0..1) adds
    random facet relief proportional to local thickness (knapping)."""
    import random
    rnd = random.Random(seed)
    bm = bmesh.new()
    vs = [bm.verts.new((x, 0.0, z)) for x, z in pts_xz]
    f = bm.faces.new(vs)
    bmesh.ops.triangulate(bm, faces=[f], quad_method='BEAUTY', ngon_method='EAR_CLIP')
    if cuts:
        bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=cuts, use_grid_fill=True)
    bmesh.ops.beautify_fill(bm, faces=bm.faces[:], edges=bm.edges[:])
    bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=1.0)
    for v in bm.verts:
        side = 1.0 if abs(v.co.y) < 0.5 else -1.0
        t = max(thickness_fn(v.co.x, v.co.z), 0.0004)
        if jitter and not v.is_boundary:
            t *= 1.0 + jitter * (rnd.random() - 0.5)
        v.co.y = side * t * 0.5
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm)


def rotate(obj, axis, deg):
    """Rotate about a world axis through the origin and apply."""
    idx = "XYZ".index(axis)
    r = list(obj.rotation_euler)
    r[idx] += math.radians(deg)
    obj.rotation_euler = r
    apply_all(obj)
    return obj


def torus(name, center, major, minor, axis='X', seg=48, minor_seg=12):
    """Ring around an axis through center."""
    bpy.ops.mesh.primitive_torus_add(major_radius=major, minor_radius=minor,
                                     major_segments=seg, minor_segments=minor_seg)
    o = bpy.context.active_object
    o.name = name
    if axis == 'X':
        o.rotation_euler = (0, math.radians(90), 0)
    elif axis == 'Y':
        o.rotation_euler = (math.radians(90), 0, 0)
    o.location = center
    apply_all(o)
    return o


def shade_flat(obj):
    for p in obj.data.polygons:
        p.use_smooth = False
    return obj


def box(name, center, size):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2])) + Vector(center)
    return mesh_object(name, bm)


def cylinder_between(name, p0, p1, radius, segments=24, radius1=None):
    p0, p1 = Vector(p0), Vector(p1)
    L = (p1 - p0).length
    r1 = radius if radius1 is None else radius1
    o = lathe(name, [(0, 0), (0, radius), (L, r1), (L, 0)], segments, axis='Z')
    d = (p1 - p0).normalized()
    rot = Vector((0, 0, 1)).rotation_difference(d).to_matrix().to_4x4()
    o.data.transform(Matrix.Translation(p0) @ rot)
    return o


def tube_path(name, points, radius, segments=12, radii=None):
    """Sweep a circle along a polyline (for straps, wire, bow strings)."""
    bm = bmesh.new()
    rings = []
    pts = [Vector(p) for p in points]
    for i, p in enumerate(pts):
        if i == 0:
            t = (pts[1] - pts[0]).normalized()
        elif i == len(pts) - 1:
            t = (pts[-1] - pts[-2]).normalized()
        else:
            t = ((pts[i + 1] - pts[i]).normalized() + (pts[i] - pts[i - 1]).normalized()).normalized()
        up = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((1, 0, 0))
        n1 = t.cross(up).normalized()
        n2 = t.cross(n1).normalized()
        r = radii[i] if radii else radius
        rings.append([bm.verts.new(p + (n1 * math.cos(2 * math.pi * s / segments) +
                                        n2 * math.sin(2 * math.pi * s / segments)) * r)
                      for s in range(segments)])
    for r0, r1 in zip(rings, rings[1:]):
        for s in range(segments):
            q = (s + 1) % segments
            bm.faces.new((r0[s], r0[q], r1[q], r1[s]))
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mesh_object(name, bm)


def boolean_cut(target, cutter, apply=True):
    m = target.modifiers.new("Cut", 'BOOLEAN')
    m.operation = 'DIFFERENCE'
    m.solver = 'EXACT'
    m.object = cutter
    if apply:
        set_active(target)
        bpy.ops.object.modifier_apply(modifier=m.name)
        bpy.data.objects.remove(cutter, do_unlink=True)


def boolean_union(target, other):
    m = target.modifiers.new("Union", 'BOOLEAN')
    m.operation = 'UNION'
    m.solver = 'EXACT'
    m.object = other
    set_active(target)
    bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.data.objects.remove(other, do_unlink=True)


def socket(name, location, rotation_deg=(0, 0, 0)):
    e = bpy.data.objects.new(f"SOCKET_{name}", None)
    e.empty_display_type = 'ARROWS'
    e.empty_display_size = 0.03
    e.location = location
    e.rotation_euler = [math.radians(a) for a in rotation_deg]
    return link(e)


# ─── Materials ───────────────────────────────────────────────────────

def _img(path, non_color=False):
    im = bpy.data.images.load(path, check_existing=True)
    if non_color:
        im.colorspace_settings.name = 'Non-Color'
    return im


def scan_material(name, maps, scale=1.0, tint=None, rough=None, rough_mul=1.0,
                  rough_add=0.0, metal=None, normal_strength=1.0, hue_sat_val=None,
                  edge_wear=None, coord='Object', wear_dist=0.0025):
    """Principled material driven by a scanned texture set with box
    projection in object space. scale = texture repeats per metre.

    maps: dict from polyhaven_texture()/ambientcg().
    tint: multiply base colour by this RGB.
    rough/metal: override with constants (None = use map / 0).
    edge_wear: (rgb, amount) -- lighter, glossier convex edges (Cycles
               AO-inside trick, bakes fine).
    """
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (scale, scale, scale)
    nt.links.new(tc.outputs[coord], mp.inputs["Vector"])

    def tex(path, non_color):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = _img(path, non_color)
        n.projection = 'BOX'
        n.projection_blend = 0.25
        nt.links.new(mp.outputs["Vector"], n.inputs["Vector"])
        return n

    col = None
    if "diff" in maps:
        col = tex(maps["diff"], False).outputs["Color"]
        if hue_sat_val:
            h = nt.nodes.new("ShaderNodeHueSaturation")
            h.inputs["Hue"].default_value = hue_sat_val[0]
            h.inputs["Saturation"].default_value = hue_sat_val[1]
            h.inputs["Value"].default_value = hue_sat_val[2]
            nt.links.new(col, h.inputs["Color"])
            col = h.outputs["Color"]
        if tint:
            m = nt.nodes.new("ShaderNodeMix")
            m.data_type = 'RGBA'
            m.blend_type = 'MULTIPLY'
            m.inputs["Factor"].default_value = 1.0
            nt.links.new(col, m.inputs[6])
            m.inputs[7].default_value = (*tint, 1.0)
            col = m.outputs[2]
    elif tint:
        bsdf.inputs["Base Color"].default_value = (*tint, 1.0)

    rough_out = None
    if rough is not None:
        bsdf.inputs["Roughness"].default_value = rough
    else:
        src = None
        if "rough" in maps:
            src = tex(maps["rough"], True).outputs["Color"]
        elif "arm" in maps:
            sep = nt.nodes.new("ShaderNodeSeparateColor")
            nt.links.new(tex(maps["arm"], True).outputs["Color"], sep.inputs["Color"])
            src = sep.outputs["Green"]
        if src is not None:
            ma = nt.nodes.new("ShaderNodeMath")
            ma.operation = 'MULTIPLY_ADD'
            ma.use_clamp = True
            nt.links.new(src, ma.inputs[0])
            ma.inputs[1].default_value = rough_mul
            ma.inputs[2].default_value = rough_add
            rough_out = ma.outputs[0]

    if metal is not None:
        bsdf.inputs["Metallic"].default_value = metal
    elif "metal" in maps:
        bsdf.inputs["Metallic"].default_value = 0.0
        nt.links.new(tex(maps["metal"], True).outputs["Color"], bsdf.inputs["Metallic"])
    elif "arm" in maps:
        sep2 = nt.nodes.new("ShaderNodeSeparateColor")
        nt.links.new(tex(maps["arm"], True).outputs["Color"], sep2.inputs["Color"])
        nt.links.new(sep2.outputs["Blue"], bsdf.inputs["Metallic"])

    if edge_wear and col is not None:
        rgb, amt = edge_wear
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.inside = True
        ao.only_local = True
        ao.samples = 8
        ao.inputs["Distance"].default_value = wear_dist
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].position = 0.55
        ramp.color_ramp.elements[1].position = 0.9
        inv = nt.nodes.new("ShaderNodeMath")
        inv.operation = 'SUBTRACT'
        inv.inputs[0].default_value = 1.0
        nt.links.new(ao.outputs["AO"], inv.inputs[1])
        nt.links.new(inv.outputs[0], ramp.inputs["Fac"])
        fac = nt.nodes.new("ShaderNodeMath")
        fac.operation = 'MULTIPLY'
        nt.links.new(ramp.outputs["Color"], fac.inputs[0])
        fac.inputs[1].default_value = amt
        mx = nt.nodes.new("ShaderNodeMix")
        mx.data_type = 'RGBA'
        nt.links.new(fac.outputs[0], mx.inputs["Factor"])
        nt.links.new(col, mx.inputs[6])
        mx.inputs[7].default_value = (*rgb, 1.0)
        col = mx.outputs[2]
        if rough_out is not None:
            rm = nt.nodes.new("ShaderNodeMath")
            rm.operation = 'SUBTRACT'
            rm.use_clamp = True
            nt.links.new(rough_out, rm.inputs[0])
            nt.links.new(fac.outputs[0], rm.inputs[1])
            rough_out = rm.outputs[0]

    if col is not None:
        nt.links.new(col, bsdf.inputs["Base Color"])
    if rough_out is not None:
        nt.links.new(rough_out, bsdf.inputs["Roughness"])
    if "nor_gl" in maps and normal_strength > 0:
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = normal_strength
        nt.links.new(tex(maps["nor_gl"], True).outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def flat_material(name, rgb, rough=0.5, metal=0.0, emission=None, strength=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    b = mat.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*rgb, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if emission:
        b.inputs["Emission Color"].default_value = (*emission, 1)
        b.inputs["Emission Strength"].default_value = strength
    return mat


def assign(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    return obj


# ─── Baking ──────────────────────────────────────────────────────────

def _principled(mat):
    for n in mat.node_tree.nodes:
        if n.type == 'BSDF_PRINCIPLED':
            return n
    return None


def _output(mat):
    for n in mat.node_tree.nodes:
        if n.type == 'OUTPUT_MATERIAL' and n.is_active_output:
            return n
    for n in mat.node_tree.nodes:
        if n.type == 'OUTPUT_MATERIAL':
            return n
    return None


def _bake(obj, img, bake_type, samples=1):
    sc = bpy.context.scene
    sc.cycles.samples = samples
    sc.render.bake.margin = 8
    sc.render.bake.use_clear = True
    sc.render.bake.target = 'IMAGE_TEXTURES'
    tmp = []
    for slot in obj.material_slots:
        mat = slot.material
        if not mat:
            continue
        n = mat.node_tree.nodes.new("ShaderNodeTexImage")
        n.image = img
        mat.node_tree.nodes.active = n
        tmp.append((mat, n))
    set_active(obj)
    bpy.ops.object.bake(type=bake_type)
    for mat, n in tmp:
        mat.node_tree.nodes.remove(n)


def _bake_channel(obj, img, channel):
    """Bake one Principled input through an emission override."""
    saved = []
    for slot in obj.material_slots:
        mat = slot.material
        if not mat:
            continue
        nt = mat.node_tree
        b, out = _principled(mat), _output(mat)
        if not b or not out:
            continue
        old = [l.from_socket for l in out.inputs["Surface"].links]
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Strength"].default_value = 1.0
        src = b.inputs[channel]
        if src.is_linked:
            nt.links.new(src.links[0].from_socket, em.inputs["Color"])
        else:
            v = src.default_value
            em.inputs["Color"].default_value = (*v[:3], 1) if hasattr(v, "__len__") else (v, v, v, 1)
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
        saved.append((nt, out, old, em))
    _bake(obj, img, 'EMIT')
    for nt, out, old, em in saved:
        nt.nodes.remove(em)
        for s in old:
            nt.links.new(s, out.inputs["Surface"])


def _input_used(obj, name):
    """True if any slot's Principled input `name` is linked or non-zero."""
    for slot in obj.material_slots:
        mat = slot.material
        if not mat or not mat.use_nodes:
            continue
        b = _principled(mat)
        if not b or name not in b.inputs:
            continue
        sock = b.inputs[name]
        if sock.is_linked:
            return True
        v = sock.default_value
        if (max(v[:3]) if hasattr(v, "__len__") else v) > 1e-4:
            return True
    return False


def _alpha_used(obj):
    """True if any slot's Principled Alpha is linked or below 1 (cut-out)."""
    for slot in obj.material_slots:
        mat = slot.material
        b = _principled(mat) if mat and mat.use_nodes else None
        if b and (b.inputs["Alpha"].is_linked or b.inputs["Alpha"].default_value < 0.999):
            return True
    return False


def _input_max(obj, name, default):
    """Largest unlinked value of a scalar Principled input (or default)."""
    vals = []
    for slot in obj.material_slots:
        mat = slot.material
        b = _principled(mat) if mat and mat.use_nodes else None
        if b and name in b.inputs and not b.inputs[name].is_linked:
            vals.append(float(b.inputs[name].default_value))
    vals = [v for v in vals if v > 1e-4]
    return max(vals) if vals else default


def _coat_rough(obj):
    """Mean coat roughness over the slots that actually carry a coat."""
    vals = []
    for slot in obj.material_slots:
        mat = slot.material
        b = _principled(mat) if mat and mat.use_nodes else None
        if not b or "Coat Weight" not in b.inputs:
            continue
        w = b.inputs["Coat Weight"]
        if w.is_linked or w.default_value > 1e-4:
            vals.append(float(b.inputs["Coat Roughness"].default_value))
    return round(sum(vals) / len(vals), 3) if vals else 0.05


def _bake_emission(obj, img, e_ref):
    """Bake Emission Color x Emission Strength / e_ref (so the brightest
    unlinked emitter lands at 1.0 in the PNG)."""
    saved = []
    for slot in obj.material_slots:
        mat = slot.material
        if not mat:
            continue
        nt = mat.node_tree
        b, out = _principled(mat), _output(mat)
        if not b or not out:
            continue
        old = [l.from_socket for l in out.inputs["Surface"].links]
        em = nt.nodes.new("ShaderNodeEmission")
        extra = [em]
        col, st = b.inputs["Emission Color"], b.inputs["Emission Strength"]
        if col.is_linked:
            nt.links.new(col.links[0].from_socket, em.inputs["Color"])
        else:
            em.inputs["Color"].default_value = tuple(col.default_value)
        if st.is_linked:
            dv = nt.nodes.new("ShaderNodeMath")
            dv.operation = 'DIVIDE'
            dv.inputs[1].default_value = e_ref
            nt.links.new(st.links[0].from_socket, dv.inputs[0])
            nt.links.new(dv.outputs[0], em.inputs["Strength"])
            extra.append(dv)
        else:
            em.inputs["Strength"].default_value = st.default_value / e_ref
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
        saved.append((nt, out, old, extra))
    _bake(obj, img, 'EMIT')
    for nt, out, old, extra in saved:
        for n in extra:
            nt.nodes.remove(n)
        for s in old:
            nt.links.new(s, out.inputs["Surface"])


def _px(img):
    a = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(a)
    return a


def src_image_occ(mat):
    """glTF importer puts occlusion in a 'glTF Material Output' /
    'glTF Settings' group; find any image whose name says occlusion/arm."""
    for n in mat.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and any(
                k in n.image.name.lower() for k in ("_ao", "occlusion", "_arm")):
            return n.image
    return None


def _new_image(name, res, non_color, alpha=False):
    im = bpy.data.images.new(name, res, res, alpha=alpha)
    im.colorspace_settings.name = 'Non-Color' if non_color else 'sRGB'
    return im


def _save_png(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.filepath_raw = path
    img.file_format = 'PNG'
    img.save()


def atlas_uv(obj, margin=0.004):
    set_active(obj)
    if not obj.data.uv_layers:
        obj.data.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=margin,
                             area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode='OBJECT')


def bake_pbr_atlas(obj, mesh_name, folder, res=1024, ao_samples=32, ao=True, e_nits=None):
    """Bake every material on obj into ONE texture set (new atlas UV),
    replace the materials with a single slot, write BC/N/ORM PNGs (+ E
    when anything glows, + ORM alpha = clear-coat weight when anything
    has a coat). e_nits: luminance (cd/m2) of full-white emissive in UE;
    default 30 -- a bioluminescent organ that reads at night and
    vanishes in daylight, as real bioluminescence does.
    Returns the slot record for the manifest."""
    has_e = _input_used(obj, "Emission Strength")
    has_coat = _input_used(obj, "Coat Weight")
    coat_rough = _coat_rough(obj) if has_coat else None
    has_alpha = _alpha_used(obj)
    atlas_uv(obj)
    tex_dir = os.path.join(MESH_ROOT, folder, "Textures")
    base = f"T_{mesh_name}"
    bc = _new_image(base + "_BC", res, False, alpha=has_alpha)
    rgh = _new_image(base + "_R", res, True)
    met = _new_image(base + "_M", res, True)
    nrm = _new_image(base + "_N", res, True)
    _bake_channel(obj, bc, "Base Color")
    if has_alpha:              # opacity mask -> BC alpha (alpha-tested foliage)
        am = _new_image(base + "_A", res, True)
        _bake_channel(obj, am, "Alpha")
        px = _px(bc)
        px[3::4] = _px(am)[0::4]
        bc.pixels.foreach_set(px)
    _bake_channel(obj, rgh, "Roughness")
    _bake_channel(obj, met, "Metallic")
    cw = None
    if has_coat:
        cw = _new_image(base + "_CW", res, True)
        _bake_channel(obj, cw, "Coat Weight")
    em = None
    e_ref = 1.0
    if has_e:
        e_ref = _input_max(obj, "Emission Strength", 1.0)
        em = _new_image(base + "_E", res, False)
        _bake_emission(obj, em, e_ref)
    sc = bpy.context.scene
    sc.render.bake.normal_space = 'TANGENT'
    sc.render.bake.normal_r = 'POS_X'
    sc.render.bake.normal_g = 'NEG_Y'      # DirectX convention for UE
    sc.render.bake.normal_b = 'POS_Z'
    _bake(obj, nrm, 'NORMAL', samples=1)
    occ = None
    if ao:
        occ = _new_image(base + "_AO", res, True)
        _bake(obj, occ, 'AO', samples=ao_samples)
    orm = _new_image(base + "_ORM", res, True, alpha=has_coat)
    r, m = _px(rgh), _px(met)
    a = _px(occ) if occ else np.ones_like(r)
    px = np.ones_like(r)
    px[0::4], px[1::4], px[2::4] = a[0::4], r[0::4], m[0::4]
    if cw is not None:
        px[3::4] = _px(cw)[0::4]
    orm.pixels.foreach_set(px)
    paths = {
        "bc": os.path.join(tex_dir, base + "_BC.png"),
        "n": os.path.join(tex_dir, base + "_N.png"),
        "orm": os.path.join(tex_dir, base + "_ORM.png"),
    }
    if em is not None:
        paths["e"] = os.path.join(tex_dir, base + "_E.png")
    else:
        stale = os.path.join(tex_dir, base + "_E.png")
        if os.path.exists(stale):
            os.remove(stale)
    _save_png(bc, paths["bc"])
    _save_png(nrm, paths["n"])
    _save_png(orm, paths["orm"])
    if em is not None:
        _save_png(em, paths["e"])
    # Swap to a single preview material that uses the baked maps, so the
    # FBX carries one slot and a render of the result shows the bake.
    preview = baked_material("M_" + mesh_name, paths, e_strength=e_ref, coat_rough=coat_rough,
                             alpha=has_alpha)
    obj.data.materials.clear()
    obj.data.materials.append(preview)
    rec = {"slot": "M_" + mesh_name}
    for k, v in paths.items():
        rec[k] = os.path.relpath(v, MESH_ROOT).replace("\\", "/")
    if em is not None:
        rec["e_nits"] = float(e_nits if e_nits is not None else 30.0)
    if has_coat:
        rec["coat"] = coat_rough
    if has_alpha:
        rec["alpha"] = True
    return rec


def baked_material(name, paths, e_strength=1.0, coat_rough=None, alpha=False):
    """Material that reads the exported BC/N(DX)/ORM(+E) set (for previews
    and so the FBX's slot is named sensibly). alpha=True: BC alpha is an
    opacity mask (alpha-tested foliage)."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    b = nt.nodes["Principled BSDF"]
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = _img(paths["bc"])
    nt.links.new(t.outputs["Color"], b.inputs["Base Color"])
    if alpha:
        # a hard mask at UE's default clip value (1/3), as it will render
        t.image.alpha_mode = 'STRAIGHT'
        clip = nt.nodes.new("ShaderNodeMath")
        clip.operation = 'GREATER_THAN'
        clip.inputs[1].default_value = 0.333
        nt.links.new(t.outputs["Alpha"], clip.inputs[0])
        nt.links.new(clip.outputs[0], b.inputs["Alpha"])
    o = nt.nodes.new("ShaderNodeTexImage")
    o.image = _img(paths["orm"], True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(o.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], b.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], b.inputs["Metallic"])
    if coat_rough is not None:
        nt.links.new(o.outputs["Alpha"], b.inputs["Coat Weight"])
        b.inputs["Coat Roughness"].default_value = coat_rough
    if paths.get("e"):
        et = nt.nodes.new("ShaderNodeTexImage")
        et.image = _img(paths["e"])
        nt.links.new(et.outputs["Color"], b.inputs["Emission Color"])
        b.inputs["Emission Strength"].default_value = e_strength
    nimg = nt.nodes.new("ShaderNodeTexImage")
    nimg.image = _img(paths["n"], True)
    # DX -> GL for Blender preview: invert green.
    sep2 = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(nimg.outputs["Color"], sep2.inputs["Color"])
    inv = nt.nodes.new("ShaderNodeMath")
    inv.operation = 'SUBTRACT'
    inv.inputs[0].default_value = 1.0
    nt.links.new(sep2.outputs["Green"], inv.inputs[1])
    comb = nt.nodes.new("ShaderNodeCombineColor")
    nt.links.new(sep2.outputs["Red"], comb.inputs["Red"])
    nt.links.new(inv.outputs[0], comb.inputs["Green"])
    nt.links.new(sep2.outputs["Blue"], comb.inputs["Blue"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(comb.outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])
    return mat


def export_scan_textures(obj, mesh_name, folder, max_res=2048):
    """For scanned assets that keep their own UVs + materials: write each
    material's maps as a BC/N/ORM set (resized to max_res) and return the
    slot records in material-slot order."""
    tex_dir = os.path.join(MESH_ROOT, folder, "Textures")
    slots = []
    multi = len(obj.material_slots) > 1
    for k, slot in enumerate(obj.material_slots):
        mat = slot.material
        b = _principled(mat)
        base = f"T_{mesh_name}_{k}" if multi else f"T_{mesh_name}"

        def src_image(sock):
            if not sock.is_linked:
                return None
            node = sock.links[0].from_node
            seen = 0
            while node.type != 'TEX_IMAGE' and seen < 6:
                ins = [i for i in node.inputs if i.is_linked]
                if not ins:
                    return None
                node = ins[0].links[0].from_node
                seen += 1
            return node.image if node.type == 'TEX_IMAGE' else None

        diff = src_image(b.inputs["Base Color"])
        mr = src_image(b.inputs["Roughness"])          # glTF metal-rough pack
        nimg = src_image(b.inputs["Normal"])
        # alpha-tested scan (glTF MASK / BLEND cards): the opacity lives in
        # the diffuse alpha (or a separate map) and must survive into BC
        aimg = src_image(b.inputs["Alpha"]) if b.inputs["Alpha"].is_linked else None
        res = min(max_res, diff.size[0] if diff else max_res)
        paths = {
            "bc": os.path.join(tex_dir, base + "_BC.png"),
            "n": os.path.join(tex_dir, base + "_N.png"),
            "orm": os.path.join(tex_dir, base + "_ORM.png"),
        }

        def resized(img, non_color):
            c = img.copy()
            c.colorspace_settings.name = 'Non-Color' if non_color else 'sRGB'
            if c.size[0] != res:
                c.scale(res, res)
            return c

        if diff and aimg is not None:
            c = resized(diff, False)
            px = _px(c)
            if aimg is not diff:                         # separate opacity map: its R
                px[3::4] = _px(resized(aimg, True))[0::4]
            rgba = _new_image(base + "_BCA", res, False, alpha=True)
            rgba.pixels.foreach_set(px)
            _save_png(rgba, paths["bc"])
        elif diff:
            _save_png(resized(diff, False), paths["bc"])
        if nimg:
            n = resized(nimg, True)
            px = _px(n)
            px[1::4] = 1.0 - px[1::4]                    # GL -> DX
            n.pixels.foreach_set(px)
            _save_png(n, paths["n"])
        if mr:
            g = resized(mr, True)
            px = _px(g)
            # glTF pack: G = roughness, B = metallic. AO comes from the
            # occlusion texture when the source ships one (Poly Haven's
            # arm map), else 1.
            out = np.ones_like(px)
            out[1::4], out[2::4] = px[1::4], px[2::4]
            occ = src_image_occ(mat)
            if occ is not None:
                o = _px(resized(occ, True))
                out[0::4] = o[0::4]
            g.pixels.foreach_set(out)
            _save_png(g, paths["orm"])
        newmat = baked_material(f"M_{mesh_name}_{k}" if multi else f"M_{mesh_name}", paths,
                                alpha=aimg is not None)
        slot.material = newmat
        slots.append({"slot": newmat.name,
                      "bc": os.path.relpath(paths["bc"], MESH_ROOT).replace("\\", "/"),
                      "n": os.path.relpath(paths["n"], MESH_ROOT).replace("\\", "/"),
                      "orm": os.path.relpath(paths["orm"], MESH_ROOT).replace("\\", "/")})
        if aimg is not None:
            slots[-1]["alpha"] = True        # BC alpha = opacity mask (masked, two-sided)
    return slots


# ─── Collision + export ──────────────────────────────────────────────

def convex_collision(obj, mesh_name, idx=0, decimate_to=None):
    set_active(obj)
    me = obj.data.copy()
    col = link(bpy.data.objects.new(f"UCX_{mesh_name}_{idx:02d}", me))
    col.matrix_world = obj.matrix_world
    col.data.materials.clear()
    set_active(col)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.convex_hull()
    bpy.ops.object.mode_set(mode='OBJECT')
    if decimate_to and len(col.data.polygons) > decimate_to:
        d = col.modifiers.new("D", 'DECIMATE')
        d.ratio = max(0.02, decimate_to / len(col.data.polygons))
        apply_all(col)
    return col


def box_collision(mesh_name, mn, mx, idx=0):
    c = box(f"UCX_{mesh_name}_{idx:02d}", ((mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2),
            (mx[0] - mn[0], mx[1] - mn[1], mx[2] - mn[2]))
    return c


def export_fbx(objs, mesh_name, folder, skeletal=False, anim=False):
    path = os.path.join(MESH_ROOT, folder, f"{mesh_name}.fbx")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    kw = dict(
        filepath=path, use_selection=True, global_scale=1.0,
        apply_scale_options='FBX_SCALE_ALL', axis_forward='-Z', axis_up='Y',
        bake_space_transform=not skeletal, mesh_smooth_type='FACE',
        use_tspace=True, path_mode='STRIP', embed_textures=False,
        add_leaf_bones=False,
    )
    if skeletal:
        kw.update(object_types={'ARMATURE', 'MESH'}, use_armature_deform_only=True,
                  bake_anim=anim, bake_anim_use_all_actions=anim,
                  bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                  bake_anim_simplify_factor=0.0)
    else:
        kw.update(object_types={'MESH', 'EMPTY'}, bake_anim=False)
    bpy.ops.export_scene.fbx(**kw)
    print(f"  exported {path}")
    return path


def finish_static(obj, mesh_name, folder, slots, source, sockets=(),
                  collision='hull', extra=None):
    """Parent sockets, add collision, export FBX, record manifest."""
    for s in sockets:
        s.parent = obj
    cols = []
    if collision == 'hull':
        cols.append(convex_collision(obj, mesh_name, decimate_to=64))
    elif collision == 'box':
        mn, mx = bounds([obj])
        cols.append(box_collision(mesh_name, mn, mx))
    export_fbx([obj] + list(sockets) + cols, mesh_name, folder)
    mn, mx = bounds([obj])
    rec = {
        "folder": folder,
        "bucket": FOLDER_TO_BUCKET.get(folder, folder),
        "slots": slots,
        "source": source,
        "size_cm": [round((mx[i] - mn[i]) * 100, 1) for i in range(3)],
        "sockets": [s.name[len("SOCKET_"):] for s in sockets],
    }
    if extra:
        rec.update(extra)
    record(mesh_name, rec)
    return rec


_LOCK_STALE_S = 60.0     # a lock older than this was left by a crashed builder
_LOCK_TIMEOUT_S = 120.0


def _manifest_lock():
    """Exclusive lock file next to the manifest (O_CREAT | O_EXCL), so
    builders running in parallel never lose each other's entries.
    Returns the lock path; release with os.remove."""
    import time
    lock = MANIFEST + ".lock"
    os.makedirs(os.path.dirname(lock), exist_ok=True)
    t0 = time.time()
    while True:
        try:
            fd = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
            os.write(fd, f"{os.getpid()} {time.time():.0f}".encode())
            os.close(fd)
            return lock
        except FileExistsError:
            try:
                if time.time() - os.path.getmtime(lock) > _LOCK_STALE_S:
                    os.remove(lock)        # stale: its owner died mid-write
                    continue
            except OSError:
                continue                   # released between the two calls
            if time.time() - t0 > _LOCK_TIMEOUT_S:
                raise RuntimeError("manifest lock busy for %.0f s: %s" % (_LOCK_TIMEOUT_S, lock))
            time.sleep(0.1)


def record(mesh_name, rec):
    """Add / replace one mesh entry. Safe with several builders running
    at once: read-modify-write under the lock, then an atomic replace."""
    lock = _manifest_lock()
    try:
        data = {}
        if os.path.exists(MANIFEST):
            try:
                with open(MANIFEST) as f:
                    data = json.load(f)
            except ValueError:
                raise RuntimeError(MANIFEST + " is not JSON -- it is Git LFS tracked; "
                                   "run `git lfs pull` before rebuilding photoreal meshes")
        data.setdefault("meshes", {})[mesh_name] = rec
        data["contract"] = ("+X forward, +Z up, metres->cm, origin at SOCKET_Grip for "
                            "hand-held items; textures BC sRGB, N DirectX, ORM linear "
                            "(R=AO,G=Rough,B=Metal)")
        tmp = f"{MANIFEST}.{os.getpid()}.tmp"
        with open(tmp, "w") as f:
            json.dump(data, f, indent=1, sort_keys=True)
        os.replace(tmp, MANIFEST)
    finally:
        try:
            os.remove(lock)
        except OSError:
            pass


# ─── Preview render (for reviewing output without UE) ────────────────

def render_preview(objs, path, res=(1200, 600), view=(0.0, -1.0, 0.0), samples=48):
    sc = bpy.context.scene
    hidden = []
    for o in sc.objects:
        if o.type == 'MESH' and o not in objs:
            if not o.hide_render:
                hidden.append(o)
            o.hide_render = True
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.view_settings.view_transform = 'AgX'
    w = bpy.data.worlds.new("PreviewWorld")
    sc.world = w
    w.use_nodes = True
    bg = w.node_tree.nodes["Background"]
    bg.inputs[0].default_value = (0.5, 0.52, 0.55, 1)
    bg.inputs[1].default_value = 0.6
    mn, mx = bounds(objs)
    ctr, ext = (mn + mx) / 2, (mx - mn)
    d = Vector(view).normalized()
    cam = link(bpy.data.objects.new("PreviewCam", bpy.data.cameras.new("PreviewCam")))
    cam.data.type = 'ORTHO'
    cam.location = ctr + d * ext.length * 4
    cam.data.clip_end = ext.length * 10
    cam.rotation_euler = (ctr - cam.location).to_track_quat('-Z', 'Y').to_euler()
    # Fit the projected bounding box (not its diagonal) to the frame so
    # tall or square items are not cropped in the 2:1 preview.
    rot = cam.rotation_euler.to_matrix()
    right, up = rot.col[0], rot.col[1]
    corners = [Vector((x, y, z)) - ctr for x in (mn.x, mx.x) for y in (mn.y, mx.y) for z in (mn.z, mx.z)]
    wd = max(c.dot(right) for c in corners) - min(c.dot(right) for c in corners)
    ht = max(c.dot(up) for c in corners) - min(c.dot(up) for c in corners)
    aspect = res[0] / res[1]
    cam.data.ortho_scale = max(wd, ht * aspect, 0.01) * 1.06
    sc.camera = cam
    lights = []
    for i, (rot, e) in enumerate([((50, 10, 30), 3.0), ((60, -20, -95), 1.2)]):
        s = link(bpy.data.objects.new(f"PreviewSun{i}", bpy.data.lights.new(f"PreviewSun{i}", 'SUN')))
        s.data.energy = e
        s.rotation_euler = [math.radians(a) for a in rot]
        lights.append(s)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for o in [cam] + lights:
        bpy.data.objects.remove(o, do_unlink=True)
    for o in hidden:
        o.hide_render = False
