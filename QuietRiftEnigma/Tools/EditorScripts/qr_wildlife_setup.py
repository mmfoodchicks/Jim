"""Run after rebuilding the editor. Adds missing assets, no directory deletes.
    import runpy, unreal
    runpy.run_path(unreal.Paths.project_dir()+'Tools/EditorScripts/qr_wildlife_setup.py')['run']()
Optional run(blender=r'.../blender.exe') or run(motion=False) for base clips only.
"""
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
TOOLS = PROJECT / 'Tools'
EAL = unreal.EditorAssetLibrary
SOURCE = PROJECT/'Content/Meshes/wildlife_rigged'
OUTPUT = PROJECT/'Saved/QRWildlifeMotion'


def _blender():
    found = shutil.which("blender")
    if found:
        return found
    folder = Path(os.environ.get("ProgramFiles", "C:/Program Files"))/"Blender Foundation"
    return next((str(p) for p in sorted(folder.glob("Blender */blender.exe"), reverse=True)), None)


def _extras(exe, ready):
    if not exe or not ready:
        unreal.log_warning("[QRmotion] Blender not found or no rigs. Only existing clips available.")
        return
    script = TOOLS/'BlenderScripts/qr_wildlife_motion.py'
    OUTPUT.mkdir(parents=True, exist_ok=True)
    with (OUTPUT/'Bake.log').open('w', encoding='utf-8') as log:
        result = subprocess.run([str(exe), '--background', '--factory-startup', '--disable-autoexec',
                                 '--python-exit-code', '1', '--python', str(script), '--', *ready],
                                stdout=log, stderr=subprocess.STDOUT, check=False)
    if result.returncode:
        unreal.log_warning(f"[QRmotion] Partial bake, check {OUTPUT/'Bake.log'}")


def _clip(path, dest, skeleton):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property("import_mesh", False)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("skeleton", skeleton)
    task = unreal.AssetImportTask()
    for attr, value in dict(filename=str(path), destination_path=dest, destination_name=path.stem,
                            automated=True, save=True, replace_existing=False, options=ui).items():
        task.set_editor_property(attr, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def _persist(sid, source, base, factory, cls):
    dest = base['_dest_dir_for'](sid)
    find = base['_find_asset']
    mesh = find(dest, 'SkeletalMesh', 'SK_'+sid)
    if not mesh:
        base['_import_one'](str(source), dest, reimport=False)
        mesh = find(dest, 'SkeletalMesh', 'SK_'+sid)
    if not mesh:
        raise RuntimeError('Skeletal mesh unavailable after import')
    skeleton = mesh.get_editor_property('skeleton')
    if not skeleton:
        raise RuntimeError('Missing skeleton')
    values = {'body': mesh}
    optional = ('Graze','Drink','Pounce','Rest','Sleep','Feed')
    for key in ('Idle','Walk','Run','Death') + optional:
        token = 'A_'+key
        anim = find(dest, 'AnimSequence', token)
        extra = OUTPUT/sid/(token+'.fbx')
        if not anim and key in optional and extra.is_file():
            _clip(extra, dest+'/Motion', skeleton)
            anim = find(dest, 'AnimSequence', token)
            if not anim:
                unreal.log_warning(f"[QRmotion] {sid} failed to import {token}")
        if anim and anim.get_editor_property('skeleton') == skeleton:
            values[key.lower()] = anim
        elif key in ('Idle','Walk','Run','Death'):
            raise RuntimeError(f'Missing or incompatible {token}. Existing assets retained.')
        elif anim:
            unreal.log_warning(f"[QRmotion] {sid} skipped incompatible {token}")
    name = 'DA_QR_'+sid
    path = dest+'/'+name
    if EAL.does_asset_exist(path):
        asset = unreal.load_asset(path)
    else:
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,dest,cls,factory)
    if not asset or asset.get_class() != cls:
        raise RuntimeError('Cannot create motion set at '+path)
    for key, value in values.items():
        asset.set_editor_property(key,value)
    if not EAL.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError('Could not save '+path)
    unreal.log(f"[QRmotion] {sid} saved {', '.join(values)}")


def run(blender=None, motion=True, materials=True, surface=True):
    cls = unreal.load_class(None, '/Script/QuietRiftEnigma.QRWildlifeMotionSet')
    if not cls:
        raise RuntimeError("Build the new editor module before running wildlife setup.")
    if surface:
        try:
            runpy.run_path(str(TOOLS/"EditorScripts/qr_wildland_surface.py"))["run"]()
        except Exception as exc:
            unreal.log_warning(f"[QRsurface] Check ground scans and material before saving. {exc}")
    base = runpy.run_path(str(TOOLS/'EditorScripts/qr_import_wildlife_rigged.py'))
    ready = {}
    for sid, stub in base['SPECIES_CLASS'].items():
        if not stub:
            continue
        fbx = SOURCE / ('SK_'+sid+'.fbx')
        if fbx.is_file():
            with fbx.open('rb') as f:
                if f.read(21).startswith(b'Kaydara FBX Binary'):
                    ready[sid] = fbx
                    continue
        unreal.log_warning(f"[QRmotion] {sid} missing binary FBX. Check Git LFS.")
    if motion:
        _extras(blender or _blender(),list(ready))
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class',cls)
    saved = []
    for sid, fbx in ready.items():
        try:
            _persist(sid,fbx,base,factory,cls)
            saved.append('SK_'+sid)
        except Exception as exc:
            unreal.log_warning(f"[QRmotion] {sid} skipped. {exc}")
    unreal.log(f"[QRmotion] {len(saved)} motion sets saved. Start a fresh PIE session.")
    if saved and materials:
        # Apply only the successfully imported species. Never trigger a full art rebuild.
        pbr = runpy.run_path(str(TOOLS/'EditorScripts/qr_apply_pbr_manifest.py'))
        pbr['run'](only=saved, reimport=False)
    return saved
