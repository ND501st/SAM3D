"""Run with python -m unittest discover -s tools -p test_player_build.py."""
import json
from pathlib import Path
import tempfile
import unittest

import check_player_build as checks


class PlayerBuildTests(unittest.TestCase):
    def test_missing_local_packages(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest = root / "tools/sketchfab/models.json"
            manifest.parent.mkdir(parents=True)
            manifest.write_text(json.dumps({"models": [{"id": "plane", "mesh_name": "SM_Plane", "models": ["plane"]}]}))
            report = checks.play_art(root)
            self.assertEqual(len(report["issues"]), 13)
            for issue in report["issues"]:
                package = root / "unreal/SAM3D/Content" / (issue.split(" ")[0] + ".uasset")
                package.parent.mkdir(exist_ok=True, parents=True)
                package.write_bytes(bytes.fromhex("c1832a9e"))
            self.assertFalse(checks.play_art(root)["issues"])
            package.write_bytes(b"version https://git-lfs.github.com/spec/v1")
            self.assertIn("(pointer)", checks.play_art(root)["issues"][0])

    def test_live_menu(self):
        self.assertEqual(checks.menu(checks.ROOT / "data")["issues"], [])

    def test_tour_ending_is_neutral_and_reviewable(self):
        lesson = checks.load(checks.ROOT / "data/tutorials/basics.json")
        end = lesson["steps"][-1]
        self.assertEqual(end["id"], "end")
        copy = " ".join(end["lines"]).lower()
        self.assertIn("backspace", copy)
        self.assertIn("main menu", copy)
        self.assertNotIn("work every kind", copy)

    def test_internal_reference_and_duplicate_steps(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            (base / "scenarios").mkdir()
            entry = {"file": "one.json", "tutorial": "steps.json"}
            files = {"scenarios/missions.json": {"groups": [{"missions": [entry]}]},
                     "one.json": {"description": "See data/steps.json"},
                     "steps.json": {"steps": [{"id": "a", "why": "See docs/crew/"}, {"id": "a"}]}}
            for name, data in files.items():
                (base / name).write_text(json.dumps(data), encoding="utf-8")
            self.assertEqual(len(checks.menu(base)["issues"]), 3)

    def test_strict_install_cannot_pass_on_placeholders(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            data = root / "data/scenery"
            data.mkdir(parents=True)
            item = {"id": "tree", "unreal_path": "/Game/Tree.Tree"}
            (data / "assets.json").write_text(json.dumps({"assets": [item]}), encoding="utf-8")
            package = root / "unreal/SAM3D/Content/Tree.uasset"
            package.parent.mkdir(parents=True)
            self.assertEqual(checks.installation(root)["headers"], {"absent": 1})
            for payload, status in [(b"version https://git-lfs.github.com/spec/v1", "pointer"),
                                    (b"garbage", "unknown header"),
                                    (b"\xc1\x83\x2a\x9e", "package")]:
                package.write_bytes(payload)
                report = checks.installation(root)
                self.assertEqual(report["headers"], {status: 1})
                self.assertEqual(bool(report["issues"]), status != "package")

    def test_restart_no_event_and_midnight(self):
        report = checks.timings([
            "[2026.12.14-23.59.57:000][0]LogLoad: Took 0.1 seconds to LoadMap(/Game/Menu)",
            "[2026.12.14-23.59.59:250][1]LogLoad: Took 0.2 seconds to LoadMap(/Game/Level)",
            "[2026.12.14-23.59.59:500][1]LogSAM3D: 0.0 s event start",
            "[2026.12.15-00.00.01:250][2]LogSAM3D: 0.1 s event first",
            "[2026.12.15-00.00.02:250][3]LogSAM3D: 1.1 s event second",
            "[VSM] Non-Nanite Marking Job Queue overflow",
            "Material missing usage flag Nanite",
        ])
        self.assertEqual([x["post_load_s"] for x in report["loads"]], [None, 2.0])
        self.assertEqual(report["shadow_overflow_lines"], 1)
        self.assertEqual(report["material_warning_lines"], 1)


if __name__ == "__main__":
    unittest.main()
