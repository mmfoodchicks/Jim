"""
qr_import_art_packs.py -- bring Codex's source art packs into Unreal
(2026-12-18).

Codex hands art over as packs in the repo's Art/ folder, next to
QuietRiftEnigma/:

  Art/Forest/Shelf01..04   forest canopy, ferns, fungi, deadwood, basalt landforms
  Art/Forest/Field05       stone pick + flake (Handheld), four litter patches (Flora)
  Art/Crash/Impact01       First Impact cryo + salvage wreck pieces
  Art/Crash/Rib02          Ring B habitat decks (B3, B4 and shared maps zips)
  Art/Crash/Bore03         Bore Eight workshop wreck

Each zip holds <Pack>.json (manifest records in the QR_PBR_Manifest
format) and the FBX + PNG files under the manifest folders (Flora,
nature_rocks, poi_props). This script, for each pack:

  1. extracts the zips into Saved/QRArtPacks/Meshes (git-ignored, so
     the checkout stays clean for the next pull; skips files already
     there at the same size; refuses any path that would leave the
     folder),
  2. reads the pack's records,
  3. runs the normal PBR importer (qr_apply_pbr_manifest) on exactly
     those records: static meshes with their UCX_ collision hulls,
     textures, M_QR_PBR instances.

Meshes land under /Game/Meshes/<Bucket>/SM_QR_* (Flora, Rocks,
POIProps). Existing assets and maps are not touched; the canonical
QR_PBR_Manifest.json is not changed.

Run from the UE Python console (save your work first: the importer saves
assets and may refresh the shared PBR masters):

  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_import_art_packs.py').read())
  list_packs()                 # what's there, nothing imported
  run()                        # every pack
  run(packs=["Shelf01"])       # one pack (names as list_packs() prints them)
  run(extract_only=True)       # unzip only, no import
  run(biomes=False)            # skip re-seeding the biome palettes

After a Forest pack imports, run() re-seeds the biome profiles
(qr_seed_biome_profiles.run) so streamed dressing mixes Codex's moss,
fungi, grass, deadwood and basalt in with the catalog meshes. The
Glassbark trees, Lattice Bulb patches and Rustcap habitats are not
palette dressing: they become the bodies of the harvestable actors in
C++ (BodyVariants), so everything that looks gatherable is.
"""

import json
import os
import runpy
import zipfile

import unreal


def _log(msg):
    unreal.log("[qr-art] " + msg)


def _warn(msg):
    unreal.log_warning("[qr-art] " + msg)


def _project_dir():
    return os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))


def _art_dir():
    return os.path.abspath(os.path.join(_project_dir(), os.pardir, "Art"))


def _staging_dir():
    """Stands in for Content/ when the importer reads sources."""
    return os.path.join(_project_dir(), "Saved", "QRArtPacks")


def _meshes_dir():
    return os.path.join(_staging_dir(), "Meshes")


def _find_packs():
    """{pack name: [zip paths]} -- a pack is a folder holding zips."""
    packs = {}
    art = _art_dir()
    if not os.path.isdir(art):
        return packs
    for root, _dirs, files in os.walk(art):
        zips = sorted(os.path.join(root, f) for f in files if f.lower().endswith(".zip"))
        if zips:
            packs[os.path.basename(root)] = zips
    return dict(sorted(packs.items()))


def list_packs():
    packs = _find_packs()
    if not packs:
        _warn("no packs under " + _art_dir())
    for name, zips in packs.items():
        _log("{}: {}".format(name, ", ".join(os.path.basename(z) for z in zips)))
    return list(packs)


def _safe_target(dest_root, member):
    """Absolute path for a zip member inside dest_root, or None."""
    name = member.replace("\\", "/")
    if name.startswith("/") or ":" in name.split("/")[0]:
        return None
    target = os.path.abspath(os.path.join(dest_root, *name.split("/")))
    root = os.path.abspath(dest_root)
    if os.path.commonpath([target, root]) != root:
        return None
    return target


def _extract(zip_path, dest_root):
    written = skipped = 0
    with zipfile.ZipFile(zip_path) as zf:
        for info in zf.infolist():
            if info.is_dir():
                continue
            target = _safe_target(dest_root, info.filename)
            if target is None:
                _warn("refusing unsafe path {} in {}".format(info.filename, zip_path))
                continue
            if os.path.isfile(target) and os.path.getsize(target) == info.file_size:
                skipped += 1
                continue
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with zf.open(info) as src, open(target, "wb") as dst:
                while True:
                    chunk = src.read(1 << 20)
                    if not chunk:
                        break
                    dst.write(chunk)
            written += 1
    return written, skipped


def _pack_records(name, zips):
    """Records from the pack's manifest json (found in one of its zips)."""
    for z in zips:
        with zipfile.ZipFile(z) as zf:
            for member in zf.namelist():
                if member.lower().endswith(".json") and "/" not in member.strip("/"):
                    data = json.loads(zf.read(member).decode("utf-8"))
                    meshes = data.get("meshes", data)
                    if isinstance(meshes, dict):
                        return meshes
    _warn("{}: no manifest json in its zips".format(name))
    return {}


def _missing_sources(records):
    meshes = _meshes_dir()
    missing = []
    for mesh_name, rec in records.items():
        if rec.get("skeletal"):
            continue
        fbx = os.path.join(meshes, rec["folder"], mesh_name + ".fbx")
        if not os.path.isfile(fbx):
            missing.append(fbx)
        for slot in rec.get("slots", []):
            for key in ("bc", "n", "orm", "e"):
                rel = slot.get(key)
                if rel and not os.path.isfile(os.path.join(meshes, *rel.split("/"))):
                    missing.append(rel)
    return missing


def _reseed_biomes():
    """Re-stamp the 14 biome profiles so their palettes pick up the
    imported Forest pack meshes (qr_seed_biome_profiles.CODEX_ALTERNATES)."""
    path = os.path.join(_project_dir(), "Tools", "EditorScripts", "qr_seed_biome_profiles.py")
    try:
        g = runpy.run_path(path, run_name="qr_seed_biome_profiles")
        g["run"]()
    except Exception as e:
        _warn("biome palettes not refreshed ({}); run qr_seed_biome_profiles.run() by hand".format(e))


def run(packs=None, extract_only=False, biomes=True):
    """Extract and import Codex art packs. Returns {pack: imported count}.

    biomes=True re-seeds the biome profiles afterwards when a Forest pack
    was imported, so streamed world dressing uses the new meshes."""
    found = _find_packs()
    if isinstance(packs, str):
        packs = [packs]
    wanted = list(found) if not packs else [p for p in packs if p in found]
    for p in (packs or []):
        if p not in found:
            _warn("no pack named {} (have: {})".format(p, ", ".join(found)))
    if not wanted:
        _warn("nothing to do")
        return {}

    dest = _meshes_dir()
    records = {}
    owner = {}
    for name in wanted:
        w = s = 0
        for z in found[name]:
            try:
                dw, ds = _extract(z, dest)
            except zipfile.BadZipFile:
                _warn("{} is not a readable zip -- is Git LFS pulled?".format(z))
                continue
            w, s = w + dw, s + ds
        _log("{}: {} files written, {} already present".format(name, w, s))
        recs = _pack_records(name, found[name])
        for mesh_name, rec in recs.items():
            if mesh_name in records:
                _warn("{} is in both {} and {} -- using {}".format(
                    mesh_name, owner[mesh_name], name, name))
            records[mesh_name] = rec
            owner[mesh_name] = name

    if extract_only:
        _log("extracted {} pack(s); {} mesh records".format(len(wanted), len(records)))
        return {n: 0 for n in wanted}

    missing = _missing_sources(records)
    if missing:
        for m in missing[:20]:
            _warn("source missing: " + m)
        if len(missing) > 20:
            _warn("... and {} more".format(len(missing) - 20))

    pbr = runpy.run_path(os.path.join(_project_dir(), "Tools", "EditorScripts", "qr_apply_pbr_manifest.py"))
    importer = pbr["run"]
    # Feed the importer only these records, read from the staging folder;
    # the canonical manifest and Content/Meshes stay as they are.
    importer.__globals__["load_manifest"] = lambda: records
    importer.__globals__["_content_dir"] = _staging_dir
    done = importer(only=list(records))
    _log("imported {} of {} meshes from {}".format(done, len(records), ", ".join(wanted)))

    result = {}
    for name in wanted:
        mine = [m for m, o in owner.items() if o == name]
        ok = sum(1 for m in mine if unreal.EditorAssetLibrary.does_asset_exist(
            "/Game/Meshes/{}/{}".format(
                records[m].get("bucket", pbr["FOLDER_TO_BUCKET"].get(records[m]["folder"], records[m]["folder"])), m)))
        result[name] = ok
        _log("{}: {} of {} meshes in /Game/Meshes".format(name, ok, len(mine)))
    # Forest packs with ground dressing: Shelf01-04, Field05 (litter patches).
    if biomes and any(n.startswith(("Shelf", "Field")) and result.get(n) for n in wanted):
        _reseed_biomes()
    return result
