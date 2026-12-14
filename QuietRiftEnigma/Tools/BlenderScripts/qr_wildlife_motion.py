"""Bake extra, in-place takes from local creature rigs. No textures or network.
Run with Blender in background mode. The editor helper calls this in a fresh
process. Never write into Content or edit the source FBX.
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector

ROOT = Path(__file__).resolve().parents[2]
FEED = ("ANM_RidgebackGrazer", "ANM_GlasshornRunner", "ANM_AshbackBoar",
        "ANM_ThornhideDray", "ANI_SHARDBACK_GRAZER", "ANI_SILT_STRIDER",
        "ANI_PILLARBACK_HAULER", "ANI_RIDGE_COURSER", "ANI_VAULTBACK_DRAY")
HUNT = ("ANM_HookjawStalker", "PRD_VANE_RIPPERS", "PRD_IRONSTAG_STALKER")
FPS = 24


def smooth(t):
    t = min(1., max(0., t))
    return t*t*(3.-2.*t)


def pin_legs(arm, chains, frame):
    """Two-link solve in armature space, retaining each leg's authored
    bend plane. Preserve ankle position AND foot orientation on every key.
    No controller bones exported. Tripods and six-legged walkers use the
    same solve, independently for every loaded limb.
    """
    for upper, lower, foot in chains:
        a, b, c = [p.bone.head_local for p in (upper, lower, foot)]
        parent = upper.parent.matrix @ upper.parent.bone.matrix_local.inverted()
        hip = parent @ a
        if (hip-a).length < 1e-7:
            # Still compensate a rotating parent around a stationary hip.
            hip = a.copy()
        axis = (c-hip).normalized()
        pole = b-a - (c-a).normalized() * (b-a).dot((c-a).normalized())
        if pole.length < 1e-4:
            pole = Vector((-1 if a.x > 0 else 1, 0, 0))
        pole = (pole-axis*pole.dot(axis)).normalized()
        reach = (c-hip).length
        l1, l2 = (b-a).length, (c-b).length
        if not abs(l1-l2)-1e-5 <= reach <= l1+l2+1e-5 or reach < 1e-5:
            raise ValueError(f"Unreachable ankle {foot.name}")
        along = (l1*l1 - l2*l2 + reach*reach)/(2*reach)
        knee = hip + axis*along + pole*math.sqrt(max(0., l1*l1-along*along))
        delta = parent.to_quaternion()
        for bone, desired in ((upper, (b-a).rotation_difference(knee-hip)),
                              (lower, (c-b).rotation_difference(c-knee)),
                              (foot, Quaternion())):
            basis = bone.bone.matrix_local.to_quaternion()
            rotation = basis.inverted() @ delta.inverted() @ desired @ basis
            if rotation.w < 0:
                rotation.negate()
            bone.rotation_quaternion = rotation
            bone.keyframe_insert("rotation_quaternion", frame=frame)
            delta = desired


def bake(arm, name):
    poses = arm.pose.bones
    hunt, drink = name == "A_Pounce", name == "A_Drink"
    frames = 36 if hunt else (96 if drink else 120)
    scene = bpy.context.scene
    scene.render.fps, scene.render.fps_base = FPS, 1.
    scene.frame_start, scene.frame_end = 1, frames+1
    arm.animation_data_clear()
    arm.animation_data_create().action = bpy.data.actions.new(name)
    for p in poses:
        p.rotation_mode = "XYZ"
        p.matrix_basis.identity()
        p.location = (0, 0, 0)
        p.rotation_euler = (0, 0, 0)
        p.scale = (1, 1, 1)
    chains = []
    for p in poses:
        if p.name.startswith("leg") and p.name.endswith("_a"):
            chain = [p, poses[p.name[:-1]+"b"], poses[p.name[:-1]+"c"]]
            for part in chain:
                part.rotation_mode = "QUATERNION"
                part.rotation_quaternion = Quaternion()
            chains.append(chain)
    if not chains or not all(n in poses for n in ("spine_02", "neck", "head", "pelvis")):
        raise ValueError("Unsupported skeleton, retaining locomotion only")
    neck = poses["neck"].bone
    direction = poses["head"].bone.head_local - neck.head_local
    rest = math.atan2(direction.z, math.hypot(direction.x, direction.y))
    # Tilt the animal's own sensor plate. Use the real neck angle so a
    # low scraper doesn't receive the same pitch as a high-headed runner.
    pitch = min(1.42, max(.19, rest + (1.19 if drink else .99)))
    clearance = min(chain[0].bone.head_local.z-chain[2].bone.head_local.z for chain in chains)
    drop = max(0., clearance)*(.09 if hunt else .21 if drink else .14)
    for f in range(1, frames+2):
        u = (f-1)/frames
        t = u*math.tau
        hold = smooth(u/.2)*smooth((1-u)/.25)
        chew = (.5-.5*math.cos((4 if drink else 7)*t))*hold
        if hunt:
            # Rearward compression, quick forward snap and recovery.
            spring = smooth((u-.16)/.12)*smooth((.58-u)/.30)
            crouch = smooth(u/.16)*smooth((.33-u)/.17) + .6*spring
            nod, turn = .17*crouch - .27*spring, 0.
            jaw = .27*spring
        else:
            crouch = hold
            nod = -pitch*hold + .035*chew
            turn = math.sin(t*2)*hold*(.03 if drink else .19)
            jaw = .085*chew

        def key(bone, angles):
            if bone in poses:
                poses[bone].rotation_euler = angles
                poses[bone].keyframe_insert("rotation_euler", frame=f)

        # Convert the world-space squat into this pelvis's local axes.
        pelvis = poses["pelvis"]
        pelvis.location = pelvis.bone.matrix_local.to_quaternion().inverted() @ Vector((0,0,-drop*crouch))
        pelvis.keyframe_insert("location", frame=f)
        key("spine_02", (-.055*crouch, 0, 0))
        key("neck", (nod, 0, turn))
        key("head", (-.14*crouch+.045*chew, 0, -.34*turn))
        key("jaw", (-jaw, 0, 0))
        for j in range(3):
            key(f"tail_{j+1:02d}", (0, 0, .09*math.sin(t*2-j*.51)*hold))
        bpy.context.view_layer.update()
        pin_legs(arm, chains, f)
    # Validate evaluated curves, not just the analytic targets.
    initial = {}
    worst = 0.
    for f in range(1,frames+2):
        scene.frame_set(f)
        if f == 1:
            initial = {p.name:p.matrix.copy() for p in poses}
        for _,_,foot in chains:
            worst = max(worst, (foot.head-foot.bone.head_local).length)
        if f == frames+1:
            for p in poses:
                m = initial[p.name]
                if max(abs(p.matrix[i][j]-m[i][j]) for i in range(4) for j in range(4)) > .0001:
                    raise ValueError("Open loop "+p.name)
    if worst > .002:
        raise ValueError(f"Foot slide {worst:.5f} m")
    print(f"[QRmotion] {name} {len(chains)} legs, {frames} intervals, ankle drift {worst:.6f} m")
    scene.frame_set(1)


def export_species(source, out, sid):
    path = source / f"SK_{sid}.fbx"
    with path.open('rb') as f:
        if not f.read(21).startswith(b"Kaydara FBX Binary"):
            raise ValueError(f"Missing binary FBX for {sid}. Check Git LFS.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), use_anim=False, use_image_search=False,
                             automatic_bone_orientation=False, ignore_leaf_bones=False)
    arm, = [o for o in bpy.data.objects if o.type == "ARMATURE"]
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    for name in (("A_Pounce",) if sid in HUNT else ("A_Graze","A_Drink")):
        bake(arm,name)
        filename = out / sid / (name+".fbx")
        filename.parent.mkdir(parents=True, exist_ok=True)
        result = bpy.ops.export_scene.fbx(
            filepath=str(filename), use_selection=True, object_types={'ARMATURE'},
            apply_scale_options='FBX_SCALE_ALL', axis_forward='-Z', axis_up='Y',
            add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False,
            bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0.,
            bake_anim_force_startend_keying=True, path_mode='STRIP')
        if 'FINISHED' not in result:
            raise RuntimeError(str(filename))


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
    failures = []
    for sid in FEED + HUNT:
        if args and sid not in args:
            continue
        try:
            export_species(ROOT/"Content/Meshes/wildlife_rigged", ROOT/"Saved/QRWildlifeMotion", sid)
        except Exception as exc:
            print(f"[QRmotion] {sid} failed: {exc}")
            failures.append(sid)
    if failures:
        raise RuntimeError(f"Failed species {failures}")
