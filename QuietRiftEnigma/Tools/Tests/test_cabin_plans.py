"""Cross-check native fallback prices against the actual Unreal catalog seeder."""
import ast
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]


class CabinPlans(unittest.TestCase):
    def test_fallback_prices(self):
        source = ROOT / "Tools/EditorScripts/qr_seed_data_tables.py"
        tree = ast.parse(source.read_text(encoding="utf-8-sig"))
        tree.body = [n for n in tree.body if
                     (isinstance(n, ast.FunctionDef) and n.name in ("_build_cost", "_build_category")) or
                     (isinstance(n, ast.Assign) and getattr(n.targets[0], "id", "") == "CATEGORY_TOKENS")]
        functions = {}
        exec(compile(tree, str(source), "exec"), functions)
        cpp = (ROOT / "Source/QuietRiftEnigma/Private/QRFramePiece.cpp").read_text(encoding="utf8")
        plans = re.findall(r'TEXT\("(BLD_\w+)"\),Kind::(\w+),TEXT\("[^"]+"\),(\d+)', cpp)
        # Stairs, ladder and the better materials have a price list of their own
        # (test_progression.py compares it with GATE_PIECES).
        own = set(re.findall(r'\{TEXT\("(BLD_\w+)"\),TEXT\("\w*"\),TEXT\("/Game/', cpp))
        self.assertEqual(len(own), 8)
        plans = [plan for plan in plans if plan[0] not in own]
        self.assertEqual(len({key for key, _, _ in plans}), 13)
        for key, kind, quantity in plans:
            with self.subTest(piece=key):
                category = functions["_build_category"]("SM_" + key)
                if kind == "Opening":
                    self.assertEqual(category, "Wall")
                cost = functions["_build_cost"]("SM_" + key, category)
                self.assertGreater(int(quantity), 0)
                self.assertEqual({n for _, n in cost}, {int(quantity)})
