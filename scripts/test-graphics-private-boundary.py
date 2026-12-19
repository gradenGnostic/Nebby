#!/usr/bin/env python3
"""Guard against accidentally staging either proprietary LS payload (no git writes)."""
import pathlib
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class PrivateBoundary(unittest.TestCase):
    def test_payload_names_ignored_even_when_nested(self):
        for name in ("Lossless.dll", "lsfg-vk.dll", "LOSSLESS.DLL", "LSFG-VK.DLL"):
            result = subprocess.run(["git", "check-ignore", "--no-index", f"local/private/nested/{name}"], cwd=ROOT, capture_output=True)
            self.assertEqual(result.returncode, 0, name)

    def test_no_proprietary_payload_in_index(self):
        paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
        self.assertFalse([p for p in paths if pathlib.PurePosixPath(p).name.lower() in ("lossless.dll", "lsfg-vk.dll")])

    def test_local_configs_ignored(self):
        for path in ("configs/graphics.json", "hardware-validation.local.json", "data/configs/settings.json"):
            self.assertEqual(subprocess.run(["git", "check-ignore", "--no-index", path], cwd=ROOT, capture_output=True).returncode, 0)


if __name__ == "__main__":
    unittest.main()
