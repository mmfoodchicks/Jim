"""Exercise the nature retry and the material builders without an Unreal install."""
from pathlib import Path
import runpy
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, call, patch

SCRIPTS = Path(__file__).resolve().parents[1] / "EditorScripts"


def load(name, ue):
    with patch.dict(sys.modules, unreal=ue):
        return runpy.run_path(str(SCRIPTS / name))


class NatureMaterialTests(unittest.TestCase):
    def setUp(self):
        # Match the exposed 5.7 Python enum. In particular there are no
        # MP_CUSTOM_DATA0/1 attributes, even when the shading model exists.
        props = ("BASE_COLOR NORMAL AMBIENT_OCCLUSION METALLIC ROUGHNESS "
                 "EMISSIVE_COLOR MATERIAL_ATTRIBUTES OPACITY_MASK SUBSURFACE_COLOR "
                 "WORLD_POSITION_OFFSET").split()
        self.ue = Mock()
        self.ue.MaterialProperty = SimpleNamespace(**{"MP_" + p: p for p in props})
        self.ue.EditorAssetLibrary.does_asset_exist.return_value = True
        self.mat = self.ue.load_asset.return_value
        self.mel = self.ue.MaterialEditingLibrary
        self.nodes = []
        def create(_, kind, x, y):
            node = Mock()
            self.nodes.append((kind, node))
            return node
        self.mel.create_material_expression.side_effect = create
        self.mel.connect_material_property.return_value = True
        self.mel.connect_material_expressions.return_value = True
        self.standard = ["Base Color", "Normal", "Ambient Occlusion", "Roughness",
                         "Metallic", "Emissive Color"]
        self.coat = ["Clear Coat", "Clear Coat Roughness"]
        self.mel.get_material_expression_input_names.return_value = self.standard + self.coat
        self.pbr = load("qr_apply_pbr_manifest.py", self.ue)
        self.defaults = dict.fromkeys(self.pbr["NEUTRAL"], object())

    def test_coat_uses_named_attributes_on_57(self):
        for names in [self.coat, ["CustomData0", "Custom Data 1"]]:
            with self.subTest(names=names):
                self.mel.reset_mock()
                self.mel.get_material_expression_input_names.return_value = self.standard + names
                self.pbr["_master"](self.defaults, coat=True)
                attrs = next(n for k, n in reversed(self.nodes)
                             if k is self.ue.MaterialExpressionMakeMaterialAttributes)
                pins = [c.args[-1] for c in self.mel.connect_material_expressions.call_args_list
                        if c.args[2] is attrs]
                self.assertCountEqual(pins, self.standard + names)
                self.mel.connect_material_property.assert_called_once_with(attrs, "", "MATERIAL_ATTRIBUTES")
                self.mat.set_editor_property.assert_any_call("use_material_attributes", True)

    def test_unavailable_coat_keeps_all_standard_outputs(self):
        for failure in ("missing_pin", "rejected_output"):
            with self.subTest(failure=failure):
                self.mel.reset_mock()
                self.mel.get_material_expression_input_names.return_value = (
                    self.standard if failure == "missing_pin" else self.standard + self.coat)
                self.mel.connect_material_property.side_effect = lambda a,b,p: p != "MATERIAL_ATTRIBUTES"
                self.pbr["_master"](self.defaults, coat=True)
                self.ue.log_warning.assert_called()
                self.mat.set_editor_property.assert_any_call("use_material_attributes", False)
                self.mat.set_editor_property.assert_any_call(
                    "shading_model", self.ue.MaterialShadingModel.MSM_DEFAULT_LIT)
                props = [c.args[-1] for c in self.mel.connect_material_property.call_args_list]
                self.assertCountEqual(props[-6:], [p.upper().replace(" ", "_") for p in self.standard])

    def test_default_and_leaf_graphs_bind_textures_before_samplers(self):
        self.pbr["_master"](self.defaults)
        self.pbr["_foliage_master"](self.defaults)
        nodes = [n for kind,n in self.nodes if kind is self.ue.MaterialExpressionTextureSampleParameter2D]
        self.assertEqual(len(nodes), 8)
        for node in nodes:
            props = [c.args[0] for c in node.set_editor_property.call_args_list]
            self.assertLess(props.index("texture"), props.index("sampler_type"))
        self.mel.get_material_expression_input_names.assert_not_called()
        self.assertIn("OPACITY_MASK", [c.args[-1] for c in self.mel.connect_material_property.call_args_list])

    def test_resume_only_retries_mesh_and_profile_steps(self):
        self.ue.Paths.convert_relative_path_to_full.return_value = "Content"
        nature = load("qr_photoreal_nature.py", self.ue)
        ground = runpy.run_path(str(SCRIPTS / "qr_ground_materials.py"))
        invoke = Mock(side_effect=[4, None])
        with patch.dict(nature["resume_assets"].__globals__, _call=invoke, _load=lambda name: ground,
                        _preflight=lambda path: 4):
            exists = self.ue.EditorAssetLibrary.does_asset_exist
            exists.side_effect = lambda path: "MI_QR_Ground_Basalt" not in path
            with self.assertRaisesRegex(RuntimeError, "Missing .*ground asset"):
                nature["resume_assets"]()
            invoke.assert_not_called()
            exists.side_effect = None
            self.assertTrue(nature["resume_assets"]())
            self.assertEqual(invoke.call_args_list, [
                call("qr_apply_pbr_manifest.py", only=["Flora", "nature_rocks"]),
                call("qr_seed_biome_profiles.py")])
            invoke.reset_mock()
            invoke.side_effect = [3]
            with self.assertRaisesRegex(RuntimeError, "3 of 4"):
                nature["resume_assets"]()
            invoke.assert_called_once()
