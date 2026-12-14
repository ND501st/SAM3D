"""Local test fixtures for the read-only cabin checkout check."""
import hashlib
from pathlib import Path
import tempfile
import unittest

import check_cabin_checkout as check


class CabinCheckoutTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.fbx = Path(directory.name) / "test.fbx"
        self.asset = self.fbx.with_suffix(".uasset")

    def test_empty_and_pointer_are_not_media(self):
        self.assertEqual(check.file_state(self.fbx, ""), "missing")
        self.fbx.write_bytes(check.LFS + b"\n")
        self.assertEqual(check.file_state(self.fbx, ""), "pointer")
        self.fbx.write_bytes(b"")
        self.assertEqual(check.file_state(self.fbx, "bad"), "different")

    def test_matching_source_then_local_edit(self):
        self.fbx.write_bytes(b"example")
        expected = hashlib.sha256(b"example").hexdigest()
        self.assertEqual(check.file_state(self.fbx, expected), "verified")
        self.fbx.write_bytes(b"edited")
        self.assertEqual(check.file_state(self.fbx, expected), "different")

    def test_import_must_match_even_if_metadata_is_repeated(self):
        self.fbx.write_bytes(b"example")
        md5 = hashlib.md5(b"example", usedforsecurity=False).hexdigest().encode()
        entry = b'[{ "FileMD5" : "' + md5 + b'" }]'
        self.asset.write_bytes(entry + entry)
        self.assertTrue(check.matches_import(self.fbx, self.asset))
        self.asset.write_bytes(entry + entry.replace(md5, b"a" * 32))
        self.assertFalse(check.matches_import(self.fbx, self.asset))
        self.asset.write_bytes(b"no source data")
        self.assertFalse(check.matches_import(self.fbx, self.asset))


if __name__ == "__main__":
    unittest.main()
