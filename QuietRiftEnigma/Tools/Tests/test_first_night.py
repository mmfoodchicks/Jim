"""Check the camp menu against the actual harvest IDs without an editor."""
from pathlib import Path
import re
import unittest

SOURCE = Path(__file__).resolve().parents[2] / "Source"
GAME = SOURCE / "QuietRiftEnigma" / "Private"
MENU = (SOURCE / "QRItems/Public/QRCampFood.h").read_text(encoding="utf8")
FOOD = set(re.findall(r'"(FOD_[A-Z0-9_]+)"', MENU))


class CampMenu(unittest.TestCase):
    def test_every_meat_drop_has_a_recipe(self):
        wildlife = list((GAME / "Wildlife").glob("*.cpp")) + [GAME / "QRScavengerFlight.cpp"]
        cuts = {name for path in wildlife for name in
                re.findall(r'"(FOD_[A-Z0-9_]*MEAT[A-Z0-9_]*)"', path.read_text(encoding="utf8"))}
        self.assertGreaterEqual(len(cuts), 15)
        self.assertEqual(cuts, {name for name in FOOD if "MEAT" in name})

    def test_starter_crop_yields(self):
        streamer = (GAME / "QRResourceStreamer.cpp").read_text(encoding="utf8")
        for crop in ("LatticeBulb", "SourLanternBerry"):
            node = f"QRFlora_{crop}"
            self.assertIn(f"A{node}::StaticClass()", streamer)
            yields = (GAME / "Flora" / f"{node}.cpp").read_text(encoding="utf8")
            self.assertTrue(FOOD.intersection(re.findall(r'"(FOD_[A-Z0-9_]+)"', yields)), crop)
        # A roast remembers what went on the fire (QRFoodRules.h), so a mushroom may.
        self.assertIn("FOD_RUSTCAP_CAP", FOOD)
