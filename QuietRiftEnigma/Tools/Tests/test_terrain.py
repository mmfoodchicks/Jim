"""World-space checks for the editor Landscape exporter. No UE install needed."""
import json
import math
from pathlib import Path
import runpy
import struct
import tempfile
from types import SimpleNamespace as NS
import unittest
from unittest.mock import Mock, patch
import zlib

PROJECT = Path(__file__).resolve().parents[2]
bake = runpy.run_path(str(PROJECT / "Tools/EditorScripts/qr_generate_heightmap.py"))
layers = bake["_scan_layers"]()


def grid():
    # Synthetic 16 km bootstrap world. The start is on the game's 0.78 ring.
    names = list(layers)[:-1]
    def cell(x, y):
        dist = math.hypot(x-62, y-62)
        band = ["Remnant", "Deep", "Mid", "Surface"][min(int(dist//14), 3)]
        biome = "HazardBelt" if dist > 53 else names[(x//5 + y//6) % len(names)]
        return NS(macro_biome=biome, depth_band=band)
    return NS(grid_w=125, grid_h=125, cell_size_meters=128.0, world_map_size_km=16.0,
              world_gen_version=1, world_seed=1337, generated=True,
              cells=[cell(x,y) for y in range(125) for x in range(125)],
              get_surface_start_xy=lambda: NS(x=499200.0, y=-374400.0))


def sample(sub, res, span_km):
    window = bake["_window"](sub, res, span_km)
    axes = bake["_axes"](window)
    heights = bake["_build_heightmap"](sub.cells, window, axes, 1/800, .12)
    weights = dict(bake["_build_weightmaps"](sub.cells, window, axes, 2, layers))
    return heights, weights


class TerrainTests(unittest.TestCase):
    def test_grid_centers_and_depth_bands(self):
        axis = bake["_axis"]
        for n in [125, 500]:
            for i in range(n):
                meters = (i - n * 0.5 + 0.5) * 128
                self.assertEqual(axis(meters, n, 128), (i, min(n-1, i+1), 0))
        height = bake["_band_elevation_for_cell"]
        for value in ("<QRDepthBand.DEEP: 2>", "QRDepthBand.DEEP", "Deep"):
            self.assertEqual(height(NS(depth_band=value, macro_biome="HighRims")), .5)
        self.assertEqual(height(NS(macro_biome="HazardBelt")), .9)

    def test_resolution_and_crop_match_the_world(self):
        sub = grid()
        sub.get_surface_start_xy = lambda: NS(x=600000, y=-300000)
        # Same 125 m spacing on a shifted crop of the full grid and its upsample.
        world, whole = sample(sub, 129, None)
        crop, patch_maps = sample(sub, 65, 8)
        detail, finer = sample(sub, 129, 8)
        for field, low, high in [(world, crop, detail)] + [
                (whole[k], patch_maps[k], finer[k]) for k in whole]:
            for y in range(65):
                base = (y+8)*129 + 64
                self.assertEqual(field[base:base+65], low[y*65:(y+1)*65])
                self.assertEqual(high[y*258:y*258+129:2], low[y*65:(y+1)*65])
        self.assertEqual(len(whole), 10)
        self.assertTrue(all(sum(values) == 255 for values in zip(*whole.values())))
        sub.world_seed += 1
        self.assertNotEqual(crop, sample(sub, 65, 8)[0])

    def test_off_center_village_ring_is_level(self):
        sub = grid()
        sub.get_surface_start_xy = lambda: NS(x=622012.5, y=-49905.5)
        w = bake["_window"](sub, 505, 8.064)
        self.assertEqual(w["center_xy_m"][0], 3968)
        self.assertEqual(w["scale_xyz"], [1600, 1600, 100])
        heights = bake["_build_heightmap"](sub.cells, w, bake["_axes"](w), 1/800, .12)
        sx, sy = w["start_xy_m"]
        ox, oy = w["min_xy_m"]
        pad = set()
        for radius in (0, 40, 60):
            for i in range(8):
                x = math.floor((sx + radius * math.cos(i*math.pi/4) - ox) / 16)
                y = math.floor((sy + radius * math.sin(i*math.pi/4) - oy) / 16)
                pad.update(heights[(y+j)*505+x+k] for j in (0,1) for k in (0,1))
        self.assertEqual(len(pad), 1)
        self.assertGreater(max(heights) - min(heights), 1000)

    def test_editor_entry_and_import_files(self):
        sub = grid()
        calls = []
        actor = NS(generate=lambda: calls.append("generate"), get_generated_grid=lambda: sub)
        with tempfile.TemporaryDirectory() as out:
            fake = NS(Paths=NS(project_dir=lambda: str(PROJECT), project_saved_dir=lambda: out,
                               convert_relative_path_to_full=str),
                      UnrealEditorSubsystem=object,
                      get_editor_subsystem=lambda _: NS(get_editor_world=lambda: object()),
                      QRWorldGenSeedActor=object,
                      GameplayStatics=NS(get_all_actors_of_class=lambda *_: [actor]))
            with patch.dict(bake["run"].__globals__, unreal=fake):
                path = Path(bake["run_start"]("small"))
            self.assertEqual(calls, ["generate"])
            meta = json.loads(path.read_text())
            self.assertEqual(meta["biome_layers"], layers)
            self.assertEqual(meta["start_xy_m"], [4992, -3744])
            self.assertEqual(meta["resolution"], 505)
            raw = path.with_name(meta["heightmap"]).read_bytes()
            self.assertEqual(len(raw), 505*505*2)

            def decode(name, depth):
                data = path.with_name(name).read_bytes()
                self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
                self.assertEqual(struct.unpack(">IIBB", data[16:26]), (505,505,depth,0))
                self.assertEqual(data[37:41], b"IDAT")
                rows = zlib.decompress(data[41:41+int.from_bytes(data[33:37], "big")])
                stride = 1 + 505*depth//8
                self.assertEqual(rows[::stride], bytes(505))
                return b"".join(rows[i+1:i+stride] for i in range(0,len(rows),stride))

            png = decode("Heightmap.png", 16)
            self.assertEqual(png[::2], raw[1::2])
            self.assertEqual(png[1::2], raw[::2])
            weights = [decode(f, 8) for f in meta["weightmaps"].values()]
            self.assertTrue(all(sum(v) == 255 for v in zip(*weights)))

    def test_optional_import_uses_minimum_corner_and_cm(self):
        bridge = Mock()
        fake = NS(Paths=NS(convert_relative_path_to_full=str), Vector=lambda *xyz: xyz,
                  QRTerrainPreviewLibrary=bridge)
        w = bake["_window"](grid(), 1009, 8.064)
        with tempfile.TemporaryDirectory() as out, patch.dict(
                bake["run"].__globals__, unreal=fake):
            raw = Path(out) / "Heightmap.r16"
            manifest = Path(out) / "Landscape.json"
            manifest.write_text(json.dumps(dict(w, heightmap=raw.name)))
            raw.write_bytes(b"short")
            with self.assertRaises(ValueError):
                bake["_import_preview"](manifest, "Test")
            bridge.import_preview.assert_not_called()
            raw.write_bytes(bytes(1009 * 1009 * 2))
            bake["_import_preview"](manifest, "Test")
            bridge.import_preview.assert_called_once_with(
                str(raw), 1009, (-6400, -777600, 0), 800, "Test")
            bridge.import_preview.return_value = None
            with self.assertRaises(RuntimeError):
                bake["_import_preview"](manifest, "Test")

    def test_disabled_plugin_fails_before_generate(self):
        with patch.dict(bake["run"].__globals__, unreal=NS()):
            with self.assertRaisesRegex(RuntimeError, "Quiet Rift Terrain Preview"):
                bake["run_start"](import_to_level=True)

    def test_invalid_grid_or_window_fails_before_output(self):
        sub = grid()
        for span in [0, 20, float("nan")]:
            with self.assertRaises(ValueError):
                bake["_window"](sub, 505, span)
        sub.cells.pop()
        with tempfile.TemporaryDirectory() as out:
            with self.assertRaises(ValueError):
                bake["_export"](sub, out, "small", 8.064, layers, .01, .1, 2)
            self.assertEqual(list(Path(out).iterdir()), [])
