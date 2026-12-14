"""Editor preview checks using stand-ins and the real profile and package paths."""
import contextlib
from pathlib import Path
import re
import runpy
import subprocess
import sys
import unittest
from unittest.mock import Mock, patch

PROJECT = Path(__file__).resolve().parents[2]
SCRIPTS = PROJECT / "Tools/EditorScripts"


class Streamer:
    def __init__(self):
        self.settings = {}
        self.label = ""

    def modify(self):
        pass

    def set_actor_label(self, label):
        self.label = label

    def get_actor_label(self):
        return self.label

    def set_editor_property(self, name, value):
        self.settings[name] = value


class PreviewTests(unittest.TestCase):
    def setUp(self):
        self.ue = ue = Mock()
        ue.QRDressingStreamer = Streamer
        ue.Name = str
        ue.Paths.project_dir.return_value = str(PROJECT)
        ue.EditorAssetLibrary.does_asset_exist.return_value = True
        ue.ScopedEditorTransaction.side_effect = lambda label: contextlib.nullcontext()
        self.editor = ue.get_editor_subsystem.return_value
        self.editor.is_in_play_in_editor.return_value = False
        self.world = self.editor.get_editor_world.return_value
        self.world.get_path_name.return_value = "/Game/Maps/L_DevTest.L_DevTest"
        self.floor = Mock()
        self.floor.get_actor_label.return_value = "Floor_DevTest"
        self.component = self.floor.get_component_by_class.return_value
        self.component.get_num_materials.return_value = 1
        self.actors = [self.floor]
        self.editor.get_all_level_actors.return_value = self.actors

        def spawn(cls, *args):
            self.assertIs(cls, Streamer)
            self.actors.append(cls())
            return self.actors[-1]

        self.editor.spawn_actor_from_class.side_effect = spawn
        with patch.dict(sys.modules, unreal=ue):
            self.preview = runpy.run_path(str(SCRIPTS / "qr_photoreal_nature.py"))["preview_dev"]
        self.modules = patch.dict(sys.modules, unreal=ue)
        self.modules.start()
        self.addCleanup(self.modules.stop)

    def test_preview_tracks_player_without_changing_seed_or_saving(self):
        self.assertTrue(self.preview())
        self.assertEqual(len(self.actors), 2)
        streamer = self.actors[1]
        self.assertEqual(streamer.settings["tile_size_cm"], 20000)
        self.assertEqual(len(streamer.settings["biome_profile_map"]), 14)
        self.assertIn("BasaltShelf", streamer.settings["biome_profile_map"])
        self.component.set_material.assert_called_once_with(0, self.ue.load_asset.return_value)
        streamer.settings["tile_size_cm"] = 30000
        self.preview()
        self.assertEqual(streamer.settings["tile_size_cm"], 30000)
        self.editor.spawn_actor_from_class.assert_called_once()
        self.editor.destroy_actor.assert_not_called()
        self.editor.save_current_level.assert_not_called()
        self.ue.EditorAssetLibrary.save_loaded_asset.assert_not_called()

    def test_preview_rejects_wrong_world_and_play_mode(self):
        self.editor.is_in_play_in_editor.return_value = True
        with self.assertRaisesRegex(RuntimeError, "Stop Play"):
            self.preview()
        self.editor.is_in_play_in_editor.return_value = False
        self.world.get_path_name.return_value = "/Game/Maps/L_MainMenu.L_MainMenu"
        with self.assertRaisesRegex(RuntimeError, "Open /Game/Maps/L_DevTest"):
            self.preview()
        self.ue.ScopedEditorTransaction.assert_not_called()

    def test_incomplete_or_duplicate_dressing_stops_before_editing(self):
        exists = self.ue.EditorAssetLibrary.does_asset_exist
        for name in ["SM_FLR_FERRIC_BLOOM", "MI_QR_Ground_Basalt", "BP_MossFields"]:
            exists.side_effect = lambda p: name not in p
            with self.assertRaises(RuntimeError):
                self.preview()
        exists.side_effect = None
        self.floor.get_actor_label.return_value = "QR_Dress_Tile_1"
        with self.assertRaisesRegex(RuntimeError, "static dressing"):
            self.preview()
        self.actors.extend([Streamer(), Streamer()])
        with self.assertRaisesRegex(RuntimeError, "Multiple"):
            self.preview()
        self.ue.ScopedEditorTransaction.assert_not_called()


class RedirectTests(unittest.TestCase):
    def test_old_rock_imports_resolve_to_tracked_textures(self):
        ini = (PROJECT / "Config/DefaultEngine.ini").read_text(encoding="utf-8")
        packages = subprocess.check_output(["git", "ls-files", "Content"], cwd=PROJECT, text=True)
        assets = {"/Game/" + p[8:-7] for p in packages.splitlines() if p.endswith(".uasset")}
        redirects = re.findall(r'\+PackageRedirects=\(OldName="(/Game/Fabs/[^"]+/)",'
                               r'NewName="([^"]+)",MatchSubstring=true\)', ini)
        for old, new in redirects:
            self.assertFalse(any(p.startswith(old) for p in assets))
            self.assertTrue(any(p.startswith(new) for p in assets))
        root = "/Game/Fabs/Rock_Collection_04/"
        textures = ["MasterMaterial/Textures/T_Empty_" + suffix
                    for suffix in ("LinearWhite", "Normal", "White")]
        textures += [f"Meshes/Rock_{rock}/Textures/T_Rock_{rock}_{suffix}"
                     for rock in ("01", "02", "03") for suffix in ("A", "N", "ORM")]
        for path in textures:
            self.assertIn(dict(redirects)[root] + path, assets)
