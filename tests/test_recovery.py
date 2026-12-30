"""Small offline checks for the private recovery entry points."""
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

import Restore73
import RestoreWorld as world


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_part_order_and_integrity(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as package:
            package.writestr("game/test.txt", b"local test")
        data = buf.getvalue()
        pieces = []
        for part, raw in enumerate((data[:20], data[20:])):
            path = self.root / f"part{part}"
            path.write_bytes(raw)
            pieces.append((path.name, hashlib.sha256(raw).hexdigest()))
        index = {"groups": {"sample.zip": pieces}}
        Restore73.restore(index, self.root / "valid", self.root, {"sample.zip"})
        self.assertEqual((self.root / "valid/game/test.txt").read_bytes(), b"local test")
        (self.root / "part1").write_bytes(b"incorrect")
        with self.assertRaisesRegex(ValueError, "Damaged part"):
            Restore73.restore(index, self.root / "corrupt", self.root, {"sample.zip"})
        self.assertFalse((self.root / "corrupt/game/test.txt").exists())

    def test_never_overwrite_existing_profile(self):
        path = self.root / "SYS-DATA"
        path.write_bytes(b"profile")
        with self.assertRaises(FileExistsError):
            world.restore(self.root)
        self.assertEqual(path.read_bytes(), b"profile")
        with self.assertRaises(ValueError):
            world.restore(self.root / "unused", "windows", runtime=path)

    def test_paths_and_independent_copy(self):
        for name in ("", "..", "../save", "/save", "D:/save", r"..\save", "save:stream"):
            with self.assertRaises(ValueError):
                world.child(self.root, name)
        path = self.root / "source"
        path.write_bytes(b"template")
        world.stage(path, self.root, "new/save", world.digest(path))
        (self.root / "new/save").write_bytes(b"progress")
        self.assertEqual(path.read_bytes(), b"template")
        with self.assertRaises(ValueError):
            world.stage(path, self.root, "bad/save", "0" * 64)

    def test_migration_uses_one_private_repository(self):
        for name in ("Archive73.json", "Recovery78.json"):
            version = json.loads((world.HERE / name).read_bytes())
            self.assertEqual(version["repository"], "Ulises-Estrad/World-iOS")
            for chunks in version["groups"].values():
                for asset, checksum in chunks:
                    self.assertGreater(version["ids"][asset], 0)
                    self.assertRegex(checksum, r"^[0-9a-f]{64}$")
        self.assertIn("World78.zip", version["groups"])
        self.assertIn("Runtime78.zip", version["groups"])
        self.assertRegex(version["runtime_sha256"], r"^[0-9a-f]{64}$")
