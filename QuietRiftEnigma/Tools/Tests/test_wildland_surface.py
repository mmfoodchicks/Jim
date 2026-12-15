"""Check the v4 scan/vertex contract without requiring the editor."""
from pathlib import Path
import runpy
import sys
import unittest
from unittest.mock import Mock, patch

EDITOR = Path(__file__).resolve().parents[1] / 'EditorScripts'
SURFACE = runpy.run_path(str(EDITOR/'qr_wildland_surface.py'))


class Surface(unittest.TestCase):
    def setUp(self):
        self.ue = Mock()
        self.ue.Paths.project_dir.return_value = str(EDITOR.parents[1])
        self.assets = self.ue.EditorAssetLibrary
        self.assets.does_asset_exist.side_effect = lambda p: not p.endswith('/M_QR_Wildlands_Detail')
        self.mel = self.ue.MaterialEditingLibrary
        self.mel.create_material_expression.side_effect = lambda *args: Mock()

    def run_setup(self):
        with patch.dict(sys.modules, unreal=self.ue):
            SURFACE['run']()

    def test_existing_material_preserved(self):
        self.assets.does_asset_exist.side_effect = None
        self.assets.does_asset_exist.return_value = True
        self.run_setup()
        self.ue.AssetToolsHelpers.get_asset_tools.assert_not_called()
        self.assets.save_loaded_asset.assert_not_called()

    def test_creates_five_layers(self):
        self.run_setup()
        self.assets.save_loaded_asset.assert_called_once()
        self.assertEqual(self.mel.connect_material_property.call_count, 3)
        kinds = [c.args[1] for c in self.mel.create_material_expression.call_args_list]
        self.assertEqual(kinds.count(self.ue.MaterialExpressionTextureSampleParameter2D), 17)
        self.assertEqual(SURFACE['NAME'], 'M_QR_Wildlands_Detail')
        self.assertEqual(self.ue.AssetToolsHelpers.get_asset_tools.return_value.create_asset.call_args.args[0],
                         SURFACE['NAME'])
        pins = [c.args[1] for c in self.mel.connect_material_expressions.call_args_list]
        for pin in 'RGBA':
            self.assertGreaterEqual(pins.count(pin), 2)

    def test_detail_reuses_existing_scans(self):
        ground = runpy.run_path(str(EDITOR/'qr_ground_materials.py'))
        _, textures = SURFACE['layers'](ground)
        self.assertEqual(len(textures), 15)
        self.run_setup()
        self.assertCountEqual([call.args[0] for call in self.ue.load_asset.call_args_list],
                              list(textures.values()) * 2)

    def test_invalid_pin_never_saved(self):
        self.mel.connect_material_expressions.return_value = False
        with self.assertRaisesRegex(RuntimeError,'Cannot connect'):
            self.run_setup()
        self.assets.save_loaded_asset.assert_not_called()
