"""Exercise the Editor-only repair using in-memory substitutes for Unreal assets."""
from pathlib import Path
import runpy
import sys
import unittest
from unittest.mock import Mock, patch

SCRIPT = Path(__file__).resolve().parents[1] / "EditorScripts/qr_apply_pbr_manifest.py"


class Material:
    def __init__(self, path):
        self.path = path
        self.flags = {"used_with_nanite": False, "used_with_instanced_static_meshes": False}

    def get_path_name(self):
        return self.path + "." + self.path.split("/")[-1]

    def modify(self):
        pass

    def get_editor_property(self, key):
        return self.flags[key]

    def set_editor_property(self, key, value):
        self.flags[key] = value


class SceneMaterials(unittest.TestCase):
    def setUp(self):
        self.ue = Mock()
        self.ue.Material = Material
        self.ue.get_editor_subsystem.return_value.is_in_play_in_editor.return_value = False
        self.dirty = self.ue.EditorLoadingAndSavingUtils.get_dirty_content_packages
        self.dirty.return_value = []
        self.assets = self.ue.EditorAssetLibrary
        self.assets.save_loaded_asset.return_value = True
        with patch.dict(sys.modules, unreal=self.ue):
            self.module = runpy.run_path(str(SCRIPT))
        self.repair = self.module["repair_scene"]
        self.masters = [Material("/Game/QuietRift/Materials/Masters/M_QR_PBR" + suffix)
                        for suffix in ("", "_Coat", "_Foliage")]
        self.masters.append(Material("/Game/Rock_Collection_04/MasterMaterial/MM_Rocks"))
        self.library = {m.path: m for m in self.masters}
        self.ue.load_asset.side_effect = self.library.get
        self.assets.does_asset_exist.side_effect = self.library.__contains__

    def test_only_missing_flags_once_and_no_reimport(self):
        self.masters[0].flags["used_with_nanite"] = True
        self.masters[2].flags = dict.fromkeys(self.masters[2].flags, True)
        self.assertEqual(self.repair(), (3, 10))
        self.assertEqual(self.repair(), (0, 10))
        self.assertTrue(all(all(m.flags.values()) for m in self.masters))
        saved = [c.args[0] for c in self.assets.save_loaded_asset.call_args_list]
        self.assertEqual(saved, [self.masters[i] for i in (0, 1, 3)])
        self.assertEqual(self.ue.MaterialEditingLibrary.recompile_material.call_count, 3)
        self.ue.MaterialEditingLibrary.delete_all_material_expressions.assert_not_called()
        self.ue.AssetToolsHelpers.get_asset_tools.assert_not_called()

    def test_stop_before_any_write_on_pie_or_dirty_target(self):
        pie = self.ue.get_editor_subsystem.return_value.is_in_play_in_editor
        pie.return_value = True
        with self.assertRaisesRegex(RuntimeError, "Stop Play"):
            self.repair()
        pie.return_value = False
        dirty = Mock()
        dirty.get_path_name.return_value = self.masters[-1].path
        self.dirty.return_value = [dirty]
        with self.assertRaisesRegex(RuntimeError, "Unsaved changes"):
            self.repair()
        self.assets.save_loaded_asset.assert_not_called()
        self.assertFalse(any(any(m.flags.values()) for m in self.masters))

    def test_rejected_flag_and_failed_save_are_not_success(self):
        m = self.masters[0]
        m.set_editor_property = Mock()
        with self.assertRaisesRegex(RuntimeError, "rejected"):
            self.repair()
        self.assets.save_loaded_asset.assert_not_called()
        del m.set_editor_property
        self.assets.save_loaded_asset.return_value = False
        with self.assertRaisesRegex(RuntimeError, "Could not save"):
            self.repair()

    def test_read_only_slot_check_distinguishes_pale_art_from_empty_slots(self):
        sapling = "/Game/Meshes/Flora/SM_FLR_GLASSBARK_SAPLING"
        instance = Mock()
        instance.get_path_name.return_value = "/Game/QuietRift/Materials/PBR/MI_PBR_Sapling"
        mesh, slot = Mock(), Mock()
        mesh.get_editor_property.return_value = [slot]
        self.library[sapling] = mesh
        slot.get_editor_property.return_value = instance
        tex = self.ue.MaterialEditingLibrary.get_material_instance_texture_parameter_value.return_value
        tex.get_name.return_value = "T_SM_FLR_GLASSBARK_SAPLING_Bark_BC"
        inspect = self.module["_inspect_scene_slots"]
        self.assertEqual(inspect(), 9)
        tex.get_name.return_value = "T_QR_PBR_Default_BC"
        self.assertEqual(inspect(), 10)
        slot.get_editor_property.return_value = None
        self.assertEqual(inspect(), 10)
        mesh.set_editor_property.assert_not_called()
        self.assets.save_loaded_asset.assert_not_called()

    def test_cached_nature_master_is_repaired_once_per_import(self):
        slot = {"slot": "Bark", "coat": 0.1}
        rec = {"folder": "Flora", "slots": [slot, slot]}
        master = self.masters[1]
        run = self.module["run"]
        with patch.dict(run.__globals__, load_manifest=lambda: {"SM_FLR_TEST": rec},
                        _content_dir=lambda: "Content", _import=Mock(return_value=object()),
                        _neutral=Mock(return_value=object()), _master=Mock(return_value=master),
                        _mic=Mock(), _assign=Mock(), _verify_collision=Mock()):
            self.assertEqual(run(only=["Flora"]), 1)
        self.assertTrue(all(master.flags.values()))
        self.assets.save_loaded_asset.assert_called_once_with(master, only_if_is_dirty=False)
