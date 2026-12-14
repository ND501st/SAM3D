"""Check archive assumptions with tiny synthetic fixtures."""
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

try:
    import numpy as np
    from PIL import Image
except ImportError as exc:
    raise unittest.SkipTest("Install Pillow and NumPy to check screenshot metrics") from exc

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cabin_art_light import frames, measure, rows


class LightTest(unittest.TestCase):
    def test_boundaries(self):
        rgb = np.array([[[v] * 3 for v in [0, 15, 16, 240, 241, 255]]], dtype=np.uint8)
        self.assertEqual(measure(rgb)[:3], ["33.333", "16.667", "33.333"])

    def test_mixed_channels(self):
        rgb = np.array([[[1, 1, 16], [255, 255, 254]]], dtype=np.uint8)
        self.assertEqual(measure(rgb)[:3], ["0.000", "0.000", "50.000"])

    def test_index_gaps_and_duplicates(self):
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / "01_a.png").touch()
            with self.assertRaisesRegex(ValueError, "Expected"):
                frames(folder, 2)
            (folder / "01_b.png").touch()
            with self.assertRaisesRegex(ValueError, "Duplicate"):
                frames(folder, 1)

    def test_unexpected_resolution(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "01_a.png"
            Image.new("RGB", (64, 32)).save(path)
            with self.assertRaisesRegex(ValueError, "resolution"):
                list(rows("Osa", "test", {1: path}))

    def test_regions_match_archive_only(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "04_test.png"
            image = Image.new("RGB", (1280, 720))
            image.paste("white", (552, 239, 582, 260))
            image.save(path)
            result = list(rows("PU-12M", "test", {4: path}))
            self.assertEqual([r[2] for r in result], ["full", "face A", "face B"])
            self.assertEqual([r[5] for r in result[1:]], ["100.000", "0.000"])
            self.assertEqual(len(list(rows("Osa", "test", {4: path}))), 1)
            with self.assertRaisesRegex(ValueError, "Recheck face masks"):
                list(rows("PU-12M", "lamp", {4: path}))


if __name__ == "__main__":
    unittest.main()
