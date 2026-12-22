"""Asset-pipeline contract checks without Unreal, Blender or LFS."""
import ast
from pathlib import Path
from types import SimpleNamespace
import runpy
import sys
from unittest import TestCase
from unittest.mock import Mock, patch

TOOLS = Path(__file__).resolve().parents[1]
EDITOR = TOOLS/'EditorScripts'
BLENDER = TOOLS/'BlenderScripts'


def literal(script, key):
    for n in ast.parse(script.read_text(encoding='utf-8')).body:
        if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') == key:
            return ast.literal_eval(n.value)
    raise AssertionError(key)


class WildlifeMotion(TestCase):
    def test_active_roster(self):
        stubs = literal(EDITOR/'qr_import_wildlife_rigged.py', 'SPECIES_CLASS')
        feed, hunt = (literal(BLENDER/'qr_wildlife_motion.py', k) for k in ('FEED','HUNT'))
        src = TOOLS.parent/'Source/QuietRiftEnigma/Private'
        controller = (src/'QRWildlifeAIController.cpp').read_text(encoding='utf-8')
        special = literal(BLENDER/'qr_wildlife_motion.py', 'SPECIAL')
        base = literal(BLENDER/'qr_wildlife_motion.py', 'BASE')
        shell = 'PRD_SHELLMAW_AMBUSHER'
        roster = feed + hunt + tuple(special) + base + (shell,)
        self.assertCountEqual(roster, [key for key, stub in stubs.items() if stub])
        self.assertIn(shell, (src/'QRWildlifeBase.cpp').read_text(encoding='utf-8'))
        for species in roster:
            stub = stubs[species]
            self.assertIn(species,(src/'Wildlife'/(stub+'.cpp')).read_text(encoding='utf-8'))
            if species in feed:
                self.assertIn(species,controller)
        self.assertTrue(set(feed).isdisjoint(hunt))

    def setUp(self):
        self.api = Mock()
        self.api.Paths.convert_relative_path_to_full.return_value = str(TOOLS.parent)
        with patch.dict(sys.modules, unreal=self.api):
            self.setup = runpy.run_path(str(EDITOR/'qr_wildlife_setup.py'))
        self.cls = object()
        self.asset = self.api.load_asset.return_value
        self.asset.get_class.return_value = self.cls
        self.skel = object()
        self.clips = {name: SimpleNamespace(get_editor_property=lambda k:self.skel)
                      for name in ('A_Idle','A_Walk','A_Run','A_Death','SK_test')}
        self.base = dict(_dest_dir_for=lambda i:'/Game/Test',
                         _find_asset=lambda d,k,n:self.clips.get(n))

    def persist(self):
        self.setup['_persist']('test',None,self.base,None,self.cls)

    def test_missing_base_clip_preserves_previous(self):
        del self.clips['A_Walk']
        with self.assertRaises(RuntimeError):
            self.persist()
        self.asset.set_editor_property.assert_not_called()

    def test_mismatched_skeleton_preserves_previous(self):
        self.clips['A_Idle'] = Mock()
        with self.assertRaises(RuntimeError):
            self.persist()
        self.asset.set_editor_property.assert_not_called()

    def test_special_motion_imports(self):
        special = literal(BLENDER/'qr_wildlife_motion.py', 'SPECIAL')
        for sid, (name, frames) in special.items():
            self.assertGreaterEqual(frames, 24)
            with self.subTest(sid=sid), patch.object(Path,'is_file',
                    lambda path: path.stem == name and path.parent.name == sid):
                self.clips['SK_'+sid] = self.clips['SK_test']
                self.asset.reset_mock()
                def import_clip(path, dest, skel):
                    self.assertEqual(path.stem,name)
                    self.assertEqual(dest,'/Game/Test/Motion')
                    self.assertIs(skel,self.skel)
                    self.clips[name] = self.clips['A_Idle']
                with patch.dict(self.setup['_persist'].__globals__, _clip=import_clip):
                    self.setup['_persist'](sid,None,self.base,None,self.cls)
                slot = 'graze' if sid == 'ANI_NESTWEAVER_DRIFTER' else 'pounce'
                self.asset.set_editor_property.assert_any_call(slot,self.clips.pop(name))

    def test_quiet_and_carrion_clips(self):
        takes = {'A_Rest','A_Sleep','A_Feed'}
        def import_take(path, dest, skeleton):
            self.assertEqual(dest, '/Game/Test/Motion')
            self.assertIs(skeleton, self.skel)
            self.clips[path.stem] = self.clips['A_Idle']
        with patch.object(Path, 'is_file', lambda p:p.stem in takes), patch.dict(
                self.setup['_persist'].__globals__, _clip=import_take):
            self.persist()
        for name in takes:
            self.asset.set_editor_property.assert_any_call(name[2:].lower(),self.clips[name])

    def test_partial_optional_clips(self):
        self.clips['A_Drink'] = self.clips['A_Idle']
        self.clips['A_Pounce'] = Mock()
        self.persist()
        fields = {c.args[0] for c in self.asset.set_editor_property.call_args_list}
        self.assertEqual(fields, {'body','idle','walk','run','death','drink'})
        self.api.EditorAssetLibrary.save_loaded_asset.assert_called_once()
