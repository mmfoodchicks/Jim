"""The optional editor capture path must leave existing art intact on failures."""
from pathlib import Path
import runpy
import sys
import unittest
from unittest.mock import Mock, patch

PROJECT = Path(__file__).resolve().parents[2]


class ItemIcons(unittest.TestCase):
    def setUp(self):
        self.api = Mock()
        self.api.Paths.project_dir.return_value = str(PROJECT)
        with patch.dict(sys.modules, unreal=self.api):
            self.module = runpy.run_path(str(PROJECT/'Tools/EditorScripts/qr_seed_items.py'))
        self.run_icons = self.module['generate_icons']
        self.assets = self.api.EditorAssetLibrary
        self.assets.list_assets.return_value = ['/Game/Items/Stick']
        self.item = self.assets.load_asset.return_value
        self.item.get_class.return_value.get_name.return_value = 'QRItemDefinition'
        self.old = Mock()
        self.item.get_editor_property.side_effect = {'inventory_icon': self.old,
            'world_mesh': Mock(), 'item_id': 'MAT_BRANCH'}.__getitem__
        self.assets.does_asset_exist.return_value = True
        self.api.AssetToolsHelpers.get_asset_tools.return_value.create_unique_asset_name.return_value = (
            '/Game/Items/Icons/T_MAT_BRANCH_Capture', 'T_MAT_BRANCH_Capture')
        self.destroy = Mock()
        self.capture = Mock(return_value=True)
        self.render = Mock()
        self.run_icons.__globals__.update(_destroy_icon_rig=self.destroy,
            _capture_mesh_to_rt=self.capture,_spawn_icon_rig=Mock(),_make_icon_render_target=Mock(),
            _render_target_to_texture=self.render)

    def tearDown(self):
        self.assets.delete_asset.assert_not_called()
        self.destroy.assert_called_once()

    def test_default_preserves_artist_icon(self):
        self.run_icons()
        self.render.assert_not_called()
        self.item.set_editor_property.assert_not_called()

    def test_failed_texture_save(self):
        self.assets.save_loaded_asset.return_value = False
        self.run_icons(force=True)
        self.item.set_editor_property.assert_not_called()

    def test_failed_definition_save(self):
        self.assets.save_asset.return_value = False
        self.run_icons(force=True)
        self.item.set_editor_property.assert_called_with('inventory_icon', self.old)

    def test_refresh_uses_fresh_path(self):
        self.run_icons(force=True)
        self.assertTrue(self.render.call_args.args[1].endswith('_Capture'))
        self.item.set_editor_property.assert_called_once_with('inventory_icon',self.render.return_value)
