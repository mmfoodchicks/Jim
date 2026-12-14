"""Run from the repo root with python -B -m unittest discover QuietRiftEnigma/Tools/Tests."""
import json
import re
import runpy
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

PROJECT = Path(__file__).resolve().parents[2]
SCRIPTS = PROJECT / "Tools/EditorScripts"
ground = runpy.run_path(str(SCRIPTS / "qr_ground_materials.py"))
catalog = ground["catalog"]()
fake = SimpleNamespace(Paths=SimpleNamespace(project_dir=lambda: str(PROJECT)),
                       QRDepthBand=SimpleNamespace(SURFACE=1, MID=2, DEEP=3, REMNANT=4))
with patch.dict(sys.modules, unreal=fake):
    profiles = runpy.run_path(str(SCRIPTS / "qr_seed_biome_profiles.py"))
    # Loading through the console must never execute the level-writing run().
    nature = runpy.run_path(str(SCRIPTS / "qr_photoreal_nature.py"), run_name="__main__")


class NatureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Also works with a sparse checkout and unsmudged LFS assets.
        files = subprocess.check_output(["git", "ls-files", "Content"], cwd=PROJECT, text=True)
        cls.assets = {"/Game/" + f[len("Content/"):-len(".uasset")] for f in files.splitlines()
                      if f.endswith(".uasset")}
        cls.sources = set(files.splitlines())

    def test_fallbacks_and_species_paths(self):
        defaults = set()
        flora = PROJECT / "Source/QuietRiftEnigma/Private/Flora"
        for cpp in flora.glob("QRFlora_*.cpp"):
            src = cpp.read_text(encoding="utf-8")
            for field in ("DefaultMesh", "FallbackMesh"):
                path = re.search(field + r'\s*=.*?"(/Game/[^"]+)"', src)[1]
                if field == "DefaultMesh":
                    defaults.add(path)
                else:
                    self.assertIn(path.split(".")[0], self.assets)
        self.assertEqual(defaults, {catalog.cpp_default_mesh(k) for k in catalog.SPECIES})

    def test_scans(self):
        self.assertEqual(set(profiles["BIOMES"]), set(catalog.BIOME_GROUND))
        for name in catalog.BIOME_GROUND:
            for texture in ground["ground_params"](name)["textures"].values():
                self.assertIn(texture.replace("/Game/", "Content/") + ".jpg", self.sources)

    def test_partial_and_complete_palettes(self):
        available = {Path(path).stem for path in self.sources if path.endswith(".fbx")}
        pick = profiles["_dressing_specs"]
        for name, spec in profiles["BIOMES"].items():
            planned = catalog.palette_paths(name)
            legacy = spec["Palette"]
            def existing(path):
                return path.split(".")[0] in self.assets
            def current(path):
                return existing(path) or Path(path).stem in available

            with self.subTest(name=name):
                self.assertEqual(pick(planned, legacy, lambda _: True), planned)
                self.assertTrue(pick([], legacy, existing))
                mixed = pick(planned, legacy, current)
                self.assertTrue(mixed)
                names = {Path(path).stem for path, *_ in mixed}
                self.assertFalse(names.intersection(catalog.harvestable_meshes()))
                self.assertFalse(any(n.startswith(("SM_TRE_", "SM_PLT_")) for n in names))
                if any(current(x[0]) for x in planned):
                    self.assertAlmostEqual(sum(x[1] for x in planned), sum(x[1] for x in mixed))
                if name == "BP_WindPlains":
                    self.assertTrue(any(n.startswith("SM_Plant_") for n in names))

    def test_lfs_preflight(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "QR_PBR_Manifest.json"
            pointer = b"version https://git-lfs.github.com/spec/v1"
            manifest.write_bytes(pointer)
            with self.assertRaisesRegex(RuntimeError, "git lfs pull"):
                nature["_preflight"](tmp)
            record = {"folder": "Flora", "slots": [{"bc": "leaf.png"}]}
            manifest.write_text(json.dumps({"meshes": {"Tree": record}}))
            with self.assertRaises(FileNotFoundError):
                nature["_preflight"](tmp)
            (root / "Flora").mkdir()
            (root / "Flora/Tree.fbx").write_bytes(b"mesh")
            (root / "leaf.png").write_bytes(pointer)
            with self.assertRaisesRegex(RuntimeError, "leaf.png"):
                nature["_preflight"](tmp)
            (root / "leaf.png").write_bytes(b"texture")
            with self.assertRaises(FileNotFoundError):
                nature["_preflight"](tmp)
            src = root / "Meshes"
            src.mkdir()
            for file in (manifest, root / "Flora", root / "leaf.png"):
                file.rename(src / file.name)
            for path in self.sources:
                if path.startswith("Content/QuietRift/ScanTextures/") and path.endswith(".jpg"):
                    dst = root / path[len("Content/"):]
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    dst.write_bytes(b"test")
            self.assertEqual(nature["_preflight"](str(src)), 1)

    def test_assets_only_and_failed_import_never_dress(self):
        paths = SimpleNamespace(convert_relative_path_to_full=str, project_content_dir=lambda: "Content")
        with patch.dict(nature["run"].__globals__, unreal=SimpleNamespace(Paths=paths),
                        _preflight=lambda _: 4) as ns:
            from unittest.mock import Mock
            call = ns["_call"] = Mock(side_effect=[{"Basalt": True}, 4, None])
            self.assertTrue(nature["run"](dress=False))
            self.assertEqual(call.call_count, 3)
            call.side_effect = [{"Basalt": True}, 2]
            with self.assertRaisesRegex(RuntimeError, "2 of 4"):
                nature["run"]()
            self.assertTrue(all(a.args[0] != "qr_world_dressing.py" for a in call.call_args_list))
