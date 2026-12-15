"""Optional destructive-to-scene test. Run only as a separate process.
blender -b --factory-startup --python-exit-code 1 --python verify_wildlife_clips.py
Uses local FBXs and the output of qr_wildlife_setup. Two optional paths after
-- override the source and motion directories. No file writes or texture lookup.
"""
from itertools import combinations
import math
from pathlib import Path
import sys

import bpy

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'Tools/BlenderScripts'))
import qr_wildlife_motion as motion


def load(path, animate):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), use_anim=animate, use_image_search=False)
    arm, = [obj for obj in bpy.data.objects if obj.type == 'ARMATURE']
    return arm, {b.name: b.matrix_local.copy() for b in arm.data.bones}


def error(a, b):
    return max(abs(a[i][j]-b[i][j]) for i in range(4) for j in range(4))


def check(source, output, sid, clip, frames):
    _, ref = load(source / f'SK_{sid}.fbx', False)
    arm, actual = load(output / sid / (clip+'.fbx'), True)
    assert ref.keys() == actual.keys(), sid
    assert max(error(ref[k], actual[k]) for k in ref) < .001, (sid, 'bind pose')
    lo, hi = map(round, arm.animation_data.action.frame_range)
    assert hi-lo == frames, (sid, clip, lo, hi)
    poses = arm.pose.bones
    spacing = math.inf
    travel = []
    spin = [[], []]
    for frame in range(lo, hi+1):
        bpy.context.scene.frame_set(frame)
        if frame == lo:
            initial = {p.name: p.matrix.copy() for p in poses}
        if frame == hi:
            assert max(error(p.matrix, initial[p.name]) for p in poses) < .0002, (sid, 'loop')
        assert error(poses['root'].matrix, initial['root']) < .0001, (sid, 'root motion')
        if sid == 'PRD_SUTURE_WISP':
            for p in poses:
                if p.name.startswith('leg'):
                    assert error(p.matrix, initial[p.name]) < .0001, (sid, p.name)
            travel.append(poses['head'].head.x)
        elif sid == 'ANI_NESTWEAVER_DRIFTER':
            travel.append(poses['palpL_1'].tail.z)
        elif sid == 'PRD_FOGLEECH_SWARM':
            pts = [poses[f'l{j}'].head.copy() for j in range(40)]
            spacing = min(spacing, min((x-y).length for x, y in combinations(pts, 2)))
            travel.append(sum(v.x for v in pts)/40)
        elif sid == 'PRD_TRENCH_DIGGERS':
            travel.append(poses['head'].head.z)
            for j in range(2):
                q = poses[f'collar_{j+1:02d}'].matrix_basis.to_quaternion()
                spin[j].append(2*math.atan2(q.y, q.w))
        else:
            travel.append(poses['head'].head.z)
            for p in poses:
                if p.name.startswith('leg') and p.name.endswith('_c'):
                    assert (p.head-p.bone.head_local).length < .003, (sid, 'foot slide', p.name)
    if sid == 'PRD_TRENCH_DIGGERS':
        for angles, expected in zip(spin, (2, -2)):
            turns = sum(math.remainder(b-a, math.tau) for a, b in zip(angles, angles[1:]))/math.tau
            assert abs(turns-expected) < .001, (sid, turns)
    assert spacing > .07, (sid, spacing)
    assert max(travel)-min(travel) > (.1 if sid in motion.SPECIAL else .01), (sid, 'travel')
    print('[QRmotion] checked', sid, clip, flush=True)


if __name__ == '__main__':
    if not bpy.app.background:
        raise RuntimeError('Start a fresh background Blender process for these tests.')
    args = sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    source, output = map(Path, args) if args else (
        ROOT/'Content/Meshes/wildlife_rigged', ROOT/'Saved/QRWildlifeMotion')
    for sid in motion.FEED + motion.HUNT:
        check(source, output, sid, 'A_Rest', 144)
    for sid in motion.CARRION:
        check(source, output, sid, 'A_Feed', 96)
    for sid in motion.FEED:
        check(source, output, sid, 'A_Sleep', 288)
        check(source, output, sid, 'A_Graze', 120)
        check(source, output, sid, 'A_Drink', 96)
    for sid in motion.HUNT:
        check(source, output, sid, 'A_Pounce', 36)
    for sid, (clip, frames) in motion.SPECIAL.items():
        check(source, output, sid, clip, frames)
