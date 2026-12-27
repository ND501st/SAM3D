"""Run with python -B -m unittest discover -s tools -p test_worktree_report.py."""
from pathlib import Path
import stat
import tempfile
from types import SimpleNamespace
import unittest

import worktree_report as report


class WorktreeReportTests(unittest.TestCase):
    def test_merged_checkout_can_have_local_data_and_hidden_edits(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "source"
            other = Path(tmp) / "linked checkout"
            root.mkdir()
            report.git(root, "init", "-b", "main")
            (root / ".gitignore").write_text("out/\n")
            (root / "scene").write_text("original")
            report.git(root, "add", ".")
            report.git(root, "-c", "user.name=Test", "-c", "user.email=test@example.invalid",
                       "-c", "commit.gpgsign=false", "commit", "-m", "initial")
            report.git(root, "worktree", "add", "-b", "feature", str(other))
            primary, child = report.registrations(root)
            self.assertIn("primary", report.inspect(primary, "main", primary=True)[2])
            (other / "out").mkdir()
            (other / "out" / "recording").write_bytes(b"data")
            report.git(other, "update-index", "--assume-unchanged", "scene")
            (other / "scene").write_text("hidden")
            (other / "notes").write_text("new")
            size, ignored, flags = report.inspect(child, "main")
            self.assertGreater(size, 4)
            self.assertEqual(ignored, 1)
            self.assertIn("special index flags", flags)
            self.assertIn("local changes", flags)
            self.assertNotIn("outside base", flags)
            self.assertEqual((other / "scene").read_text(), "hidden")
            report.git(other, "add", "notes")
            report.git(other, "-c", "user.name=Test", "-c", "user.email=test@example.invalid",
                       "-c", "commit.gpgsign=false", "commit", "-m", "local change")
            self.assertIn("check registration", report.inspect(child, "main")[2])
            _, child = report.registrations(root)
            self.assertIn("outside base", report.inspect(child, "main")[2])

    def test_nested_repository_is_counted_separately(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            nested = root / "other"
            nested.mkdir()
            (nested / ".git").write_text("gitdir: elsewhere")
            (nested / "duplicate").write_bytes(b"duplicate")
            (root / "kept").write_bytes(b"123")
            self.assertEqual(report.measure(root), (3, 0, 1))

    def test_does_not_follow_reparse_points_or_symlinks(self):
        self.assertTrue(report.linked(SimpleNamespace(st_mode=stat.S_IFDIR, st_file_attributes=1024)))
        self.assertTrue(report.linked(SimpleNamespace(st_mode=stat.S_IFLNK)))
        self.assertFalse(report.linked(SimpleNamespace(st_mode=stat.S_IFDIR)))
