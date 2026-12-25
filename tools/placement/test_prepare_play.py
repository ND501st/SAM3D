"""Player staging and installed-art regression tests. No Unreal installation required."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from prepare_play import COUNTRY, CONTENT, copy_asset, theatre_map, play_art


class StageTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()

    def test_inherited_country(self):
        supply = self.root/'supply.json'
        supply.write_text('{"extends":"nation.json"}')
        nation = self.root/'nation.json'
        nation.write_text(json.dumps({'place_map': COUNTRY}))
        self.assertEqual(theatre_map(self.root, supply), COUNTRY)
        nation.write_text('{"extends":"supply.json"}')
        with self.assertRaisesRegex(ValueError, 'inheritance'):
            theatre_map(self.root, supply)
        nation.write_text('{"extends":"../outside.json"}')
        with self.assertRaisesRegex(ValueError, 'inheritance'):
            theatre_map(self.root, supply)

    def test_mesh_pointer_and_bad_header(self):
        source = self.root/'B001.mesh'
        dest = self.root/'stage/B001.mesh'
        for header in [b'version https://git-lfs.github.com/spec/v1', b'wrong']:
            source.write_bytes(header + bytes(64))
            with self.assertRaises(ValueError):
                copy_asset(source, dest, 'mesh')
            self.assertFalse(dest.exists())
        source.write_bytes(b'PNM2' + bytes(64))
        copy_asset(source, dest, 'mesh')
        self.assertEqual(dest.read_bytes(), source.read_bytes())

    def test_flight_model_fallback_is_detected(self):
        name = 'ThirdParty/Sketchfab/su25_immersive3a/SM_SF_Su25'
        path = self.root/CONTENT/(name+'.uasset')
        path.parent.mkdir(parents=True)
        self.assertIn(name+' (absent)', play_art(self.root)['issues'])
        path.write_bytes(b'version https://git-lfs.github.com/spec/v1')
        self.assertIn(name+' (pointer)', play_art(self.root)['issues'])
        path.write_bytes(bytes.fromhex('c1832a9e'))
        self.assertFalse(any(name in reason for reason in play_art(self.root)['issues']))


if __name__ == '__main__':
    unittest.main()
