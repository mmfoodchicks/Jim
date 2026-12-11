"""
qr_photoreal_nature.py -- one button for the photoreal nature pass:
scanned ground, scanned plants / ground cover / rocks, biome palettes,
and the dev-map dressing, in the order they depend on each other.

  1. qr_import_scan_textures.run(paint_level=False)
     imports the scan library (incl. the ground scans), builds M_QR_Ground
     + MI_QR_Ground_<Family> and restamps every biome profile's
     LandscapeMaterial (step 4 paints the level).
  2. qr_apply_pbr_manifest.run(only=['Flora', 'nature_rocks'])
     imports the SM_FLR_* plants, SM_NAT_* cover and SM_NAT_* rocks /
     landforms with their baked PBR sets (foliage master for leaf cards,
     Nanite where the manifest says so).
  3. qr_seed_biome_profiles.run()    biome palettes from the flora
     catalog (cover, rocks, landforms, saplings) + the scanned grounds.
  4. qr_world_dressing.run(skip_biomes=True, landforms=True)
     sky / nav / terrain on the OPEN level, the dev floor and hill domes
     painted with the scanned basalt ground, the scanned landforms
     placed around the bowl, the four biome scatter zones, level saved.

Harvestable plants (the 17 SM_FLR_* species) are never scattered: the
resource streamer spawns them as AQRFlora_* actors, which now point at
the scanned meshes (the old meshes are their fallback until step 2 has
run, so nothing goes invisible).

Open the dev map first, then in the UE Python console:
  exec(open(r'D:\\QuietRiftEnigma\\Jim\\QuietRiftEnigma\\Tools\\EditorScripts\\qr_photoreal_nature.py').read())
  run()                        # all four steps
  run(dress=False)             # assets only (steps 1-3), leave the level alone
  run(landforms='only')        # scanned landforms instead of the sphere domes
  run(streaming=True)          # also set up the moving dressing bubble

Idempotent: every step is safe to re-run.
"""

import os

import unreal


def _here():
    """This script's folder (exec() from the UE console has no __file__)."""
    cands = [os.path.join(unreal.Paths.project_dir(), "Tools", "EditorScripts")]
    f = globals().get("__file__")
    if f:
        cands.insert(0, os.path.dirname(os.path.abspath(f)))
    for c in cands:
        c = os.path.normpath(c)
        if os.path.isfile(os.path.join(c, "qr_ground_materials.py")):
            return c
    return os.path.normpath(cands[-1])


def _call(script, fn="run", **kwargs):
    """exec a sibling editor script into its own namespace and call fn."""
    path = os.path.join(_here(), script)
    if not os.path.isfile(path):
        print("[nature] {} not on disk -- skipped".format(script))
        return None
    g = {"__name__": "__qr_nature_sub__", "__file__": path}
    with open(path, encoding="utf-8") as f:
        exec(compile(f.read(), path, "exec"), g)
    func = g.get(fn)
    if not callable(func):
        print("[nature] {}.{}() missing".format(script, fn))
        return None
    return func(**kwargs)


def run(dress=True, landforms=True, streaming=False):
    print("\n=== qr_photoreal_nature ===")
    steps = [
        ("1/4 scanned ground", "qr_import_scan_textures.py", "run",
         {"paint_level": False}),
        ("2/4 scanned plants, cover, rocks", "qr_apply_pbr_manifest.py", "run",
         {"only": ["Flora", "nature_rocks"]}),
        ("3/4 biome palettes + grounds", "qr_seed_biome_profiles.py", "run", {}),
    ]
    if dress:
        steps.append(("4/4 dress the open level", "qr_world_dressing.py", "run",
                      {"skip_biomes": True, "landforms": landforms}))
    for title, script, fn, kwargs in steps:
        print("[nature] step {} -- {}".format(title, script))
        try:
            _call(script, fn, **kwargs)
        except Exception as e:
            print("[nature] step {} FAILED: {} -- continuing".format(title, e))
    if dress and streaming:
        print("[nature] dressing streamer (moving scatter bubble)")
        try:
            _call("qr_world_dressing.py", "enable_streaming", skip_biomes=True)
            _call("qr_world_dressing.py", "_save_current_level")
        except Exception as e:
            print("[nature] enable_streaming FAILED: {}".format(e))
    print("[nature] DONE. Press Play: scanned basalt ground, scanned cover and "
          "rocks per biome, harvestable plants on the scanned meshes.")


if __name__ == "__main__":
    run()
