"""Offline art checks. The map bakes need the optional Pillow and numpy art environment."""
from pathlib import Path
import unittest

import check_cabin_checkout as check
from cabin_surface import FINISH

ROOT = Path(__file__).resolve().parents[1]
try:
    import numpy as np
    from cabin_textures import finish_maps
except ImportError:
    np = None


class FinishTest(unittest.TestCase):
    def test_materials_have_independent_detail(self):
        self.assertEqual(FINISH['Osa_Mat'][4], 'RubberN')
        self.assertEqual(FINISH['Osa_Pad'][4], 'VinylN')
        self.assertEqual(FINISH['Osa_Cloth'][4], 'WeaveN')
        self.assertLess(FINISH['Osa_Binding'][5], FINISH['Osa_Cloth'][5])
        self.assertLess(FINISH['Osa_Pad'][1], FINISH['Osa_Cloth'][1])

    def test_artwork_import_pairs(self):
        pairs = list(check.import_pairs())
        self.assertEqual(len(pairs), 6)
        for source, target in pairs:
            if any((ROOT / f).stat().st_size < 256 for f in (source, target)):
                self.skipTest('art requires hydrated Git LFS files')
        for source, target in pairs:
            with self.subTest(source=source):
                self.assertTrue(check.matches_import(ROOT / source, ROOT / target))

    @unittest.skipIf(np is None, 'optional art dependencies')
    def test_detail_normals_and_independent_wear(self):
        maps = finish_maps(384)
        for key in ('T_Cabin_RubberN', 'T_Cabin_WeaveN'):
            decoded = np.asarray(maps[key], dtype=float)/127.5-1
            lengths = np.linalg.norm(decoded, axis=-1)
            self.assertLess(np.max(abs(lengths-1)), .008)
            self.assertGreater(decoded[:, :, 2].min(), 0)
        rgb = np.asarray(maps['T_Cabin_OsaWear'])
        paint, gloss, dirt = rgb.transpose(2, 0, 1)
        self.assertTrue(((paint > 64) & (dirt < 12)).any())
        self.assertTrue(((dirt > 80) & (paint < 12)).any())
        self.assertGreater(gloss.std(), 15)

    @unittest.skipIf(np is None, 'optional art dependencies')
    def test_rubber_has_no_repeating_rib(self):
        rubber = np.asarray(finish_maps(384)['T_Cabin_RubberN'], dtype=float)
        for i in (0, 1):
            field = rubber[:, :, i]
            freq = abs(np.fft.rfft2(field - field.mean()))**2
            self.assertLess(freq.max()/freq.sum(), .003)
        # Both directions have similar power without a transverse ridge texture.
        ratio = rubber[:, :, 0].std()/rubber[:, :, 1].std()
        self.assertTrue(.85 < ratio < 1.15)


if __name__ == '__main__':
    unittest.main()
