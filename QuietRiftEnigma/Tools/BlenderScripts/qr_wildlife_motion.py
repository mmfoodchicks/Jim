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
        "ANI_PILLARBACK_HAULER", "ANI_RIDGE_COURSER", "ANI_VAULTBACK_DRAY",
        "ANI_BASIN_TREADER", "ANI_MILKBLADDER_HERDLING", "ANI_TETHERBACK_PACKGRAZER")
HUNT = ("ANM_HookjawStalker", "PRD_VANE_RIPPERS", "PRD_IRONSTAG_STALKER", "PRD_SILT_HOUNDS")
# Idle, walk, run and death are all these need: no neck and legs to fold, or
# a body that does its trick by moving as a whole (rolling, sinking, drifting).
BASE = ("ANI_PEBBLE_SKITTER", "ANI_GLEAM_LARVER", "ANI_BONE_LANTERN", "ANI_LATCHFIN_MITE",
        "ANI_CRACKRUNNER", "PRD_NEEDLE_MAW", "PRD_DRIFT_STALKER", "PRD_GLASSJAW_CLUSTER")
CARRION = HUNT + ("ANM_AshbackBoar", "ANM_ThornhideDray")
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
    sleep, rest_pose, feed = name == "A_Sleep", name == "A_Rest", name == "A_Feed"
    frames = {"A_Pounce":36, "A_Drink":96, "A_Graze":120, "A_Sleep":288,
              "A_Rest":144, "A_Feed":96}[name]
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
    drop = max(0., clearance)*(.09 if hunt else .38 if sleep else .26 if rest_pose else .21 if drink or feed else .14)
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
        elif sleep or rest_pose:
            # Fold in the rig's own knee planes. Keep the muzzle tucked
            # while asleep, turn to check both flanks during a short rest.
            breath = math.sin(t*(3 if sleep else 2))*hold
            crouch = hold - .045*breath
            nod = (-.47 if sleep else -.11)*hold + .033*breath
            turn = (.62 if sleep else .52*math.sin(t))*hold
            jaw = chew = 0.
        elif feed:
            # Two distinct bites, a quick upward tug, then chew.
            phase = (2*u) % 1.
            tug = smooth((phase-.32)/.10)*smooth((.75-phase)/.33)*hold
            crouch = hold - .28*tug
            nod = -pitch*hold + .42*tug + .05*chew
            turn = .21*math.sin(t)*hold
            jaw = .23*smooth(phase/.15)*smooth((.38-phase)/.12)*hold + .06*chew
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
            key(f"tail_{j+1:02d}", (0, 0, (.015 if sleep else .09)*math.sin(t*2-j*.51)*hold))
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


# The same sequences occupy the Graze and Pounce slots on each species'
# own motion set. A Shellmaw's original A_Run already IS a trapdoor snap.
SPECIAL = {
    "ANI_NESTWEAVER_DRIFTER": ("A_Graze", 120),
    "PRD_SUTURE_WISP": ("A_Pounce", 36),
    "PRD_TRENCH_DIGGERS": ("A_Pounce", 48),
    "PRD_FOGLEECH_SWARM": ("A_Pounce", 48),
}


def bake_special(arm, sid):
    """Animate accessories in their own bind axes, keeping root motion in UE."""
    name, frames = SPECIAL[sid]
    poses = arm.pose.bones
    scene = bpy.context.scene
    scene.render.fps, scene.render.fps_base = FPS, 1.
    scene.frame_start, scene.frame_end = 1, frames+1
    arm.animation_data_clear()
    arm.animation_data_create().action = bpy.data.actions.new(name)
    bases = {p.name:p.bone.matrix_local.to_quaternion() for p in poses}
    for p in poses:
        p.rotation_mode = 'QUATERNION'
        p.rotation_quaternion = Quaternion()
        p.location = (0, 0, 0)
        p.scale = (1, 1, 1)
    x, y, z = Vector((1,0,0)), Vector((0,1,0)), Vector((0,0,1))

    def key(bone, rotation, shift=None, scale=None):
        # Animation-only FBX writes the current pose as the default
        # transform. Neutral endpoints keep UE's reference pose intact.
        rotation = Quaternion().slerp(rotation, weight) if weight < 1 else rotation
        pb = poses[bone]
        basis = bases[bone]
        q = basis.inverted() @ rotation @ basis
        if q.dot(pb.rotation_quaternion) < 0:
            q.negate()
        pb.rotation_quaternion = q
        pb.keyframe_insert('rotation_quaternion', frame=f)
        if shift is not None:
            pb.location = basis.inverted() @ (Vector(shift)*weight)
            pb.keyframe_insert('location', frame=f)
        if scale is not None:
            pb.scale = tuple(1+(v-1)*weight for v in scale)
            pb.keyframe_insert('scale', frame=f)

    # Swarm roots are children of root, not pelvis. Derive direction from
    # the head joint because each member has its own initial yaw and pitch.
    swarm = []
    if sid == "PRD_FOGLEECH_SWARM":
        for i in range(40):
            n = f'l{i}'
            c = poses[n].bone.head_local
            forward = (poses[n+'_h'].bone.head_local-c).normalized()
            swarm.append((n, c, forward, i*2.399963))

    for f in range(1, frames+2):
        u = (f-1)/frames
        t = math.tau*u
        weight = smooth((f-1)/4)*smooth((frames+1-f)/4) if swarm or sid == 'ANI_NESTWEAVER_DRIFTER' else 1.
        if sid == 'ANI_NESTWEAVER_DRIFTER':
            # Brake into a low pass, probe with both palps, squeeze the
            # three bladders in succession and ride the return updraft.
            low = smooth(u/.36)*smooth((.9-u)/.22)
            lift = smooth((u-.64)/.09)*smooth((.92-u)/.19)
            key('pelvis', Quaternion(y,.25*low-.13*lift) @ Quaternion(x,.06*math.sin(2*t)),
                (.05*low, .025*math.sin(t), -.26*low+.04*lift))
            for s, side in ((1,'L'),(-1,'R')):
                for pair, lag in (('F',0.),('H',.75)):
                    for j in range(2):
                        angle = .17*low-.46*lift+.14*math.sin(3*t-lag-j*.7+s*.18)
                        key('fin'+pair+side+'_'+str(j), Quaternion(x,s*angle*(1-.42*j)))
                for j in range(2):
                    key(f'palp{side}_{j}', Quaternion(y,low*(.28+.16*math.sin(6*t+s-j))))
            for j in range(3):
                sq = .22*smooth((u-.63-j*.02)/.06)*smooth((.8+j*.02-u)/.11)
                key(f'sac{j}', Quaternion(), scale=(1-sq,1-.65*sq,1-sq))
            for j in range(4):
                key(f'tail_{j}', Quaternion(z,.17*math.sin(2*t-j*.75)) @ Quaternion(y,.08*math.cos(3*t-j)))
        elif sid == 'PRD_SUTURE_WISP':
            # Grounded hunter. Keep the hip and all four legs fixed as the
            # ribbon coils, the fronds whip forward and the filament lifts.
            wind = smooth(u/.21)*smooth((.37-u)/.16)
            lash = smooth((u-.19)/.17)*smooth((.85-u)/.43)
            for j in range(4):
                key(f'spine_{j}', Quaternion(y,.19*lash-.065*wind) @ Quaternion(z,.1*wind-.045*lash))
                key(f'tail_{j}', Quaternion(y,(.27 if j==0 else .04)*lash) @
                    Quaternion(z,.19*(wind-lash)*math.cos(j*.8)))
            key('head',Quaternion(y,-.28*lash))
            for j in range(6):
                for k in range(2):
                    wave = smooth((u-.22-.035*k-.009*j)/.12)*smooth((.92-u)/.39)
                    key(f'frond_{j}_{k}', Quaternion(y,-wave*(1.04 if k==0 else .58)) @
                        Quaternion(x,(-1 if j%2 else 1)*(.15*wind+.21*wave)))
        elif sid == 'PRD_TRENCH_DIGGERS':
            # Brace the tail. A wave travels up the legless body as the
            # neck drives into the soil. Two full turns, opposite directions.
            press = smooth(u/.25)*smooth((1-u)/.32)
            key('pelvis',Quaternion(y,-.055*press),(.075*press,0,-.044*press))
            for j, bone in enumerate(('spine_01','spine_02','spine_03','neck','head')):
                key(bone,Quaternion(y,press*((.14 if j>1 else -.025)+.04*math.sin(3*t-j))) @
                    Quaternion(z,.052*math.cos(3*t-j)*press))
            for j in range(3):
                key(f'tail_{j+1:02d}', Quaternion(z,.13*math.sin(2*t+j)*press))
            for i, sign in ((1,1),(2,-1)):
                bone = f'collar_{i:02d}'
                key(bone,Quaternion(bases[bone] @ y,sign*(2*t-.58*math.sin(t))))
        else:
            # Fan the bank out from its centre as it surges forward.
            # A shared rotation preserves spacing. Wings beat out of phase.
            pulse = .5-.5*math.cos(t)
            pivot = Vector((0,0,1))
            roll = Quaternion(x,.47*math.sin(t))
            for n, c, forward, phase in swarm:
                offset = (roll @ (c-pivot))*(1+.12*pulse) - (c-pivot)
                offset += Vector((.24*pulse,0,.025*math.sin(t)))
                key(n,roll @ Quaternion(z,.23*math.sin(t+phase)),offset)
                key(n+'_t',Quaternion(z,.43*math.cos(3*t+phase)))
                key(n+'_h',Quaternion(z,.18*math.sin(3*t+phase)))
                beat = .78*math.sin(12*t+phase)
                key(n+'_wl',Quaternion(forward,beat))
                key(n+'_wr',Quaternion(forward,-beat))

    # Verify evaluated matrices, including the two spinning collars whose
    # quaternion signs need not match even when the orientations do.
    scene.frame_set(1)
    start = {p.name:p.matrix.copy() for p in poses}
    scene.frame_set(frames+1)
    for p in poses:
        m = start[p.name]
        if max(abs(p.matrix[i][j]-m[i][j]) for i in range(4) for j in range(4)) > .0001:
            raise ValueError('Open loop '+p.name)
    scene.frame_set(1)
    print(f'[QRmotion] {sid} {name} {len(poses)} bones, {frames} intervals')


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
    if sid in SPECIAL:
        clips = (SPECIAL[sid][0],)
    else:
        clips = ("A_Pounce", "A_Rest") if sid in HUNT else ("A_Graze", "A_Drink", "A_Rest", "A_Sleep")
        if sid in CARRION:
            clips += ("A_Feed",)
    for name in clips:
        if sid in SPECIAL:
            bake_special(arm,sid)
        else:
            bake(arm,name)
        # The single-take FBX exporter uses the scene name for its stack.
        bpy.context.scene.name = name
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
    for sid in FEED + HUNT + tuple(SPECIAL):
        if args and sid not in args:
            continue
        try:
            export_species(ROOT/"Content/Meshes/wildlife_rigged", ROOT/"Saved/QRWildlifeMotion", sid)
        except Exception as exc:
            print(f"[QRmotion] {sid} failed: {exc}")
            failures.append(sid)
    if failures:
        raise RuntimeError(f"Failed species {failures}")
