"""
qr_check_art_collision.py -- find and repair walk-through wrecks and
checkerboard / stretched surfaces on Codex's imported art (2026-12-18).

Why wrecks were walk-through: UE 5.5+ imports FBX through Interchange,
which reads the importer's "auto generate collision" flag as "import
collision". The art importer had it off (meant: "UCX hulls only"), so
every UCX hull was dropped and the pods, torn hull, Ring B and Bore Eight
had no collision at all. qr_apply_pbr_manifest.py now turns it on for
meshes whose FBX carries UCX hulls, and makes walk-in wrecks (poi_props,
5 m or larger, with hulls) collide on their real surfaces
(Collision Complexity = Use Complex As Simple) so doorways stay open and
stairs are walkable.

This script checks every Codex mesh (Art/ packs) and the older POI props:

  * simple collision count vs the UCX hulls in its FBX,
  * collision complexity (walk-in wrecks should be Complex As Simple),
  * material slots vs the manifest (an extra slot = hull geometry merged
    into the visible mesh: untextured, stretched faces),
  * every slot's material: empty, WorldGridMaterial (checkerboard), the
    neutral or engine default textures, Nanite / instancing usage flags,
  * UV channels (none = textures smear into stretched fills).

Run from the UE Python console with Play stopped:

  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_check_art_collision.py').read())
  report()          # read only: prints the table, changes nothing
  run()             # report, re-import meshes whose hulls are missing,
                    # set Complex As Simple on walk-in wrecks, then report again

In Play, `qr.DiagnoseWrecks 60` lists what is still walk-through or drawing
the checkerboard within 60 m of the player, by actor, mesh and slot.
"""

import os
import runpy

import unreal

EAL = unreal.EditorAssetLibrary
SCRIPTS = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else None

# Older props the clearing still falls back to (no UCX in their sources).
LEGACY_POI = ("SM_POI_CryoPodCluster", "SM_POI_AvionicsWreck",
              "SM_POI_CommsRelayDebris", "SM_POI_LuggageWreck")


def _log(msg):
    unreal.log("[qr-collision] " + msg)


def _warn(msg):
    unreal.log_warning("[qr-collision] " + msg)


def _scripts_dir():
    # exec(open(...).read()) leaves __file__ unset (or pointing elsewhere).
    if SCRIPTS and os.path.isfile(os.path.join(SCRIPTS, "qr_apply_pbr_manifest.py")):
        return SCRIPTS
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    return os.path.join(os.path.abspath(project), "Tools", "EditorScripts")


def _load(name):
    return runpy.run_path(os.path.join(_scripts_dir(), name))


def _records(art):
    """{mesh name: (pack, record)} for every Codex pack, sources extracted."""
    out = {}
    dest = art["_meshes_dir"]()
    for pack, zips in art["_find_packs"]().items():
        for z in zips:
            try:
                art["_extract"](z, dest)
            except Exception as e:
                _warn("{}: could not extract {} ({})".format(pack, os.path.basename(z), e))
        for mesh_name, rec in art["_pack_records"](pack, zips).items():
            if not rec.get("skeletal"):
                out[mesh_name] = (pack, rec)
    return out


def _slot_problems(mesh, pbr):
    """Material issues per slot, as text."""
    problems = []
    neutral = {v[0] for v in pbr["NEUTRAL"].values()}
    try:
        nanite = bool(mesh.get_editor_property("nanite_settings").get_editor_property("enabled"))
    except Exception:
        nanite = False
    for i, slot in enumerate(mesh.get_editor_property("static_materials")):
        name = str(slot.get_editor_property("material_slot_name"))
        mat = slot.get_editor_property("material_interface")
        where = "slot {} '{}'".format(i, name)
        if not mat:
            problems.append(where + ": empty -> engine default (checkerboard)")
            continue
        path = mat.get_path_name()
        if "WorldGridMaterial" in path or path.startswith("/Engine/EngineMaterials/DefaultMaterial"):
            problems.append(where + ": " + path.split(".")[-1] + " (checkerboard)")
            continue
        base = mat.get_base_material() if hasattr(mat, "get_base_material") else None
        if base:
            flags = ["used_with_instanced_static_meshes"]   # streamed dressing instances meshes
            if nanite:
                flags.append("used_with_nanite")
            for flag in flags:
                try:
                    if not base.get_editor_property(flag):
                        problems.append("{}: parent {} lacks {} (draws the checkerboard there)"
                                        .format(where, base.get_name(), flag))
                except Exception:
                    pass
            try:
                blend = base.get_editor_property("blend_mode")
                if nanite and blend not in (unreal.BlendMode.BLEND_OPAQUE, unreal.BlendMode.BLEND_MASKED):
                    problems.append("{}: translucent parent on a Nanite mesh (Nanite draws the default material)"
                                    .format(where))
            except Exception:
                pass
        if isinstance(mat, unreal.MaterialInstance):
            for param in ("BaseColorTex", "NormalTex", "ORMTex"):
                try:
                    tex = unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mat, param)
                except Exception:
                    continue
                if tex is None:
                    problems.append("{}: {} has no {}".format(where, mat.get_name(), param))
                elif tex.get_name() == "DefaultTexture":
                    problems.append("{}: {} {} = engine DefaultTexture (grey checker)".format(where, mat.get_name(), param))
                elif tex.get_name() in neutral and param == "BaseColorTex":
                    problems.append("{}: {} uses the neutral grey albedo (texture did not import)".format(where, mat.get_name()))
    try:
        sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        if sub.get_num_uv_channels(mesh, 0) == 0:
            problems.append("no UV channels: textures smear (stretched)")
    except Exception:
        pass
    return problems


def _check(name, rec, fbx, pbr):
    """One row: (status, text, needs_reimport, wants_complex)."""
    bucket = rec.get("bucket", pbr["FOLDER_TO_BUCKET"].get(rec["folder"], rec["folder"])) if rec else "POIProps"
    path = "/Game/Meshes/{}/{}".format(bucket, name)
    if not EAL.does_asset_exist(path):
        return ("missing", path + " not imported", False, False)
    mesh = unreal.load_asset(path)
    if not isinstance(mesh, unreal.StaticMesh):
        return ("skip", path + " is not a static mesh", False, False)
    ucx = pbr["_ucx_count"](fbx, name) if fbx else 0
    simple = pbr["simple_collision_count"](mesh)
    flag = pbr["collision_trace_flag"](mesh)
    complex_ok = flag == unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    walk_in = bool(rec) and pbr["_is_walk_in"](rec, ucx)
    slots = len(mesh.get_editor_property("static_materials"))
    want_slots = len(rec.get("slots") or []) if rec else slots
    issues = []
    reimport = False
    if ucx and simple == 0:
        issues.append("{} UCX hulls in the FBX, none imported (WALK-THROUGH)".format(ucx))
        reimport = True
    elif not ucx and simple == 0 and not complex_ok:
        issues.append("no collision at all (WALK-THROUGH if placed solid)")
    if slots > want_slots:
        issues.append("{} slots vs {} in the manifest: hull geometry merged into the visible mesh".format(slots, want_slots))
        reimport = True
    if walk_in and not complex_ok:
        issues.append("walk-in wreck not Complex As Simple (coarse hulls block doorways)")
    issues += _slot_problems(mesh, pbr)
    text = "{} ucx={} simple={} complex={} slots={}".format(name, ucx, simple, "yes" if complex_ok else "no", slots)
    if issues:
        return ("bad", text + "\n      - " + "\n      - ".join(issues), reimport, walk_in and not complex_ok)
    return ("ok", text, False, False)


def _exposure_note():
    try:
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        for ppv in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PostProcessVolume):
            s = ppv.get_editor_property("settings")
            _log("exposure {}: method={} min EV={} max EV={} bias={}".format(
                ppv.get_actor_label(), s.get_editor_property("auto_exposure_method"),
                s.get_editor_property("auto_exposure_min_brightness"),
                s.get_editor_property("auto_exposure_max_brightness"),
                s.get_editor_property("auto_exposure_bias")))
    except Exception as e:
        _log("exposure: could not read post-process volumes ({})".format(e))
    _log("a blown-out surface is exposure; a grey/black checker grid or a flat smeared colour is a material fault")


def report():
    """Read only. Returns (ok, bad, rows)."""
    art = _load("qr_import_art_packs.py")
    pbr = _load("qr_apply_pbr_manifest.py")
    records = _records(art)
    rows = []
    for name, (pack, rec) in sorted(records.items()):
        fbx = os.path.join(art["_meshes_dir"](), rec["folder"], name + ".fbx")
        rows.append((pack, name, rec) + _check(name, rec, fbx, pbr))
    for name in LEGACY_POI:
        rows.append(("legacy", name, None) + _check(name, None, None, pbr))
    ok = bad = 0
    for pack, name, rec, status, text, _r, _c in rows:
        if status == "bad":
            bad += 1
            _warn("{:<9} {}".format(pack, text))
        elif status == "ok":
            ok += 1
            _log("{:<9} OK {}".format(pack, text))
        else:
            _log("{:<9} {}".format(pack, text))
    _exposure_note()
    _log("{} OK, {} with problems".format(ok, bad))
    return ok, bad, rows


def run():
    """Report, repair, report again. Stop Play first."""
    if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
        raise RuntimeError("[qr-collision] Stop Play In Editor first.")
    ok, bad, rows = report()
    if not bad:
        return 0
    art = _load("qr_import_art_packs.py")
    pbr = _load("qr_apply_pbr_manifest.py")
    reimport = {name: rec for _p, name, rec, status, _t, r, _c in rows if status == "bad" and r and rec}
    if reimport:
        _log("re-importing {} mesh(es) with their hulls: {}".format(len(reimport), ", ".join(sorted(reimport))))
        importer = pbr["run"]
        importer.__globals__["load_manifest"] = lambda: reimport
        importer.__globals__["_content_dir"] = art["_staging_dir"]
        importer(only=list(reimport))
    fixed = 0
    for _p, name, rec, status, _t, r, wants_complex in rows:
        if status != "bad" or not wants_complex or name in reimport:
            continue
        bucket = rec.get("bucket", pbr["FOLDER_TO_BUCKET"].get(rec["folder"], rec["folder"]))
        mesh = unreal.load_asset("/Game/Meshes/{}/{}".format(bucket, name))
        if mesh and pbr["set_complex_as_simple"](mesh):
            fixed += 1
            _log("{}: Collision Complexity = Use Complex As Simple".format(name))
    # Older props: no hulls in their sources. Big ones collide on their
    # surfaces; small ones are solid at runtime through a bounds box.
    for _p, name, rec, status, text, _r, _c in rows:
        if rec is None and status == "bad" and "no collision" in text:
            mesh = unreal.load_asset("/Game/Meshes/POIProps/" + name)
            if not mesh:
                continue
            ext = mesh.get_bounding_box()
            size = max(ext.max.x - ext.min.x, ext.max.y - ext.min.y, ext.max.z - ext.min.z)
            if size >= pbr["WALK_IN_MIN_CM"] and pbr["set_complex_as_simple"](mesh):
                fixed += 1
                _log("{}: Collision Complexity = Use Complex As Simple".format(name))
    _log("re-imported {}, set Complex As Simple on {}. Checking again:".format(len(reimport), fixed))
    report()
    return len(reimport) + fixed


if __name__ == "__main__":
    report()
