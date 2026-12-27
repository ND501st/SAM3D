"""Offline replay comparisons must reject mismatched or incomplete runs."""
import gzip
import json
import tempfile
import unittest
from pathlib import Path

import compare_fronts as study


class CompareTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        root = Path(folder.name)
        self.a, self.b = root / "game.csv", root / "control.csv"
        self.infile, self.out = root / "chapter", root / "paired.gz"
        self.before = "plan,0,1,0.5,Bridge,site\nfront,0,0,0,0,0,0,100\n"
        self.hit = "hit,0.50,1,Bridge,site,1.00,0.75\n"
        self.held = "withheld,0.50,1,Bridge,site,1.00\n"
        self.live = "front,1,12,12,0,4,4,100\n"
        self.control = "front,1,0,0,0,30,30,100\n"
        self.a.write_text(self.before + self.hit + self.live)
        self.b.write_text(self.before + self.held + self.control)
        self.records = [
            ["m", 1, "nato", 6, 0, "Front study", 0],
            ["f", 0, [0, 0, 0, 100]], ["t", 0],
            ["e", 1800000, "operations", "site", "Interdiction hit · Bridge"],
            ["f", 3600000, [12, 0, 4, 100]], ["t", 3600000], ["end", 3600000],
        ]

    def attach(self):
        self.infile.write_text("".join(json.dumps(row, ensure_ascii=False, separators=(",", ":"))+"\n"
                                        for row in self.records), encoding="utf8")
        study.attach(*study.compare(self.a, self.b), self.infile, self.out)

    def test_measure_same_station_and_keep_sign(self):
        self.attach()
        with gzip.open(self.out) as stream:
            rows = [json.loads(line) for line in stream if line.startswith(b'["comparison",')]
        self.assertEqual(rows[0][3:], [0, 0, 0])
        self.assertEqual(rows[1][2:], [[0, 0, 30, 100], -26, 1, 1])
        with self.assertRaises(FileExistsError):
            self.attach()

    def test_no_hit_requires_identical_runs(self):
        self.a.write_text(self.before + self.live)
        self.b.write_text(self.before + self.live)
        self.assertEqual(study.compare(self.a, self.b)[0][1][3], 0)
        self.b.write_text(self.before + self.control)
        with self.assertRaises(ValueError):
            study.compare(self.a, self.b)

    def test_reject_unmatched_baseline_or_intervention(self):
        for wrong in (self.before.replace("plan,0,1", "plan,0,2")+self.held,
                      self.before.replace("100", "101")+self.held,
                      self.before+self.held.replace("0.50", "0.75"),
                      self.before):
            self.b.write_text(wrong + self.control)
            with self.assertRaises(ValueError):
                study.compare(self.a, self.b)

    def test_reject_missing_hits_frames_or_end(self):
        original = self.records
        for skip in (2, 3, 4, 5, 6):
            self.records = original[:skip] + original[skip+1:]
            with self.assertRaises(ValueError):
                self.attach()
            self.assertFalse(self.out.exists())


if __name__ == "__main__":
    unittest.main()
