"""Small offline fixtures for the seven-day chapter format."""
import base64
import gzip
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
import zlib

from build import week_chapters
from week import DAY, PREROLL, pack


class WeekTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name).resolve()
        self.path = self.root/'example.samlog.gz'

    def write(self, end):
        with gzip.open(self.path, 'wb') as f:
            for row in [
                ['m', 1, 'nato', 19, 14400000, 'Campaign', 0],
                ['n', 'pilot', 'air'],
                ['e', -1000, 'orders'],
                ['a', 15, 'pilot', 'old'],
                ['a', 27, 'pilot', 'current'],
                ['k', 42, 'desk', 8],
                ['l', 120, 8],
                ['e', DAY-PREROLL-1, 'earlier'],
                ['e', DAY-PREROLL, 'included'],
                ['e', 200, 'freight', '', 'ARM inventory', 'sample · free 5'],
                ['e', 300, 'freight', '', 'ARM inventory', 'sample · free 4'],
                ['e', DAY-PREROLL-11000, 'sorties', 'pilot', 'Ground weapons remaining', 'a × 1 · b × 1'],
                ['e', DAY-PREROLL-10000, 'sorties', 'pilot', 'Ground weapons remaining', 'a × 1 · b × 0'],
                ['t', DAY],
                ['t', 7*DAY],
                ['end', end],
            ]:
                f.write(json.dumps(row, separators=(',', ':')).encode()+b'\n')

    def read(self, entry):
        script = (self.root/entry[1]['file']).read_bytes()
        raw = gzip.decompress(base64.b64decode(script.split(b'"')[1]))
        self.assertEqual(entry[1]['crc'], '%08x' % zlib.crc32(raw))
        return [json.loads(line) for line in raw.splitlines()]

    def test_state_preroll_boundaries_and_checksums(self):
        self.write(7*DAY)
        pack(self.path, self.root)
        chapters = week_chapters(self.root)
        self.assertEqual(len(chapters), 7)
        first, second = [self.read(c) for c in chapters[:2]]
        self.assertIn(['e', -1000, 'orders'], first)
        for day in (first, second):
            self.assertIn(['t', DAY], day)
        self.assertIn(['a', 27, 'pilot', 'current'], second)
        self.assertEqual([r[5] for r in second if len(r)>5 and r[4]=='ARM inventory'], ['sample · free 4'])
        self.assertEqual([r[5] for r in second if len(r)>5 and r[4]=='Ground weapons remaining'], ['a × 1 · b × 0'])
        self.assertFalse(any(len(r)>5 and r[4]=='Ground weapons remaining' for r in self.read(chapters[2])))
        self.assertNotIn(['a', 15, 'pilot', 'old'], second)
        self.assertNotIn(['k', 42, 'desk', 8], second)
        self.assertIn(['e', DAY-PREROLL, 'included'], second)
        self.assertNotIn(['e', DAY-PREROLL-1, 'earlier'], second)
        for i, chapter in enumerate(chapters):
            rows = self.read(chapter)
            self.assertEqual(rows[0][6], i*DAY)
            self.assertEqual(rows[-1], ['end', (i+1)*DAY])
        with self.assertRaises(FileExistsError):
            pack(self.path, self.root)

    def test_incomplete_week_is_not_published(self):
        self.write(2*DAY)
        with self.assertRaisesRegex(ValueError, '168-hour'):
            pack(self.path, self.root)
        self.assertFalse(list((self.root/'days').iterdir()))

    def test_manifest_paths_are_fixed(self):
        self.write(7*DAY)
        pack(self.path, self.root)
        index = self.root/'days/nato.json'
        index.write_text(index.read_text().replace('days/nato-1.js', '../other.js'))
        with self.assertRaisesRegex(ValueError, 'Invalid day'):
            week_chapters(self.root)


if __name__ == '__main__':
    unittest.main()
