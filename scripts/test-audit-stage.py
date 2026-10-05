#!/usr/bin/env python3
"""Public package guard regression tests; uses synthetic data only."""
import pathlib
import subprocess
import tempfile
import unittest

AUDIT = pathlib.Path(__file__).with_name("audit-stage.py")

class PackageGateTests(unittest.TestCase):
    def check_files(self, files):
        with tempfile.TemporaryDirectory(prefix="nebby-package-gate-") as directory:
            root = pathlib.Path(directory)
            for relative in files:
                path = root / relative
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"synthetic fixture, not game content")
            return subprocess.run(["python3", str(AUDIT), str(root)], capture_output=True, text=True)

    def test_clean_source_and_notices_pass(self):
        result = self.check_files(["README.md", "licenses/LICENSE", "workspace/runtime/bridge.cpp"])
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_private_artifacts_fail(self):
        for artifact in ["data/profiles/alola/saves/main", "data/config/library.json", "cache/recomp/librecomp.a", "game.cxi", "game.3ds", "keys.keys", "workspace/target/runtime", "workspace/moon-target/runtime", "logs/run.log"]:
            with self.subTest(artifact=artifact):
                result = self.check_files([artifact])
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertIn("FAIL", result.stdout)

if __name__ == "__main__":
    unittest.main()
