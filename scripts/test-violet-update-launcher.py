#!/usr/bin/env python3
"""Exercise update identity and save-isolation checks with authored inputs."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

LAUNCHER = Path(__file__).with_name('run-violet-update.py')


class UpdateLauncherTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name) / 'update'
        (self.root / 'runtime/user').mkdir(parents=True)
        (self.root / 'updated/exefs').mkdir(parents=True)
        (self.root / 'runtime/nemo').write_bytes(b'authored runtime identity')
        (self.root / 'updated/exefs/main').write_bytes(b'authored executable')
        control = bytearray(0x4000)
        control[0x3060:0x3065] = b'4.0.0'
        (self.root / 'updated/exefs/control.nacp').write_bytes(control)
        self.manifest = {
            'title_id': '01008F6008C5E000', 'version': '4.0.0',
            'runtime_sha256': hashlib.sha256(b'authored runtime identity').hexdigest(),
            'code_files': {
                'exefs/main': hashlib.sha256(b'authored executable').hexdigest(),
                'exefs/control.nacp': hashlib.sha256(control).hexdigest(),
            }, 'resource_files': {},
        }

    def check(self):
        (self.root / 'launch-manifest.json').write_text(json.dumps(self.manifest))
        return subprocess.run([sys.executable, str(LAUNCHER), '--root', str(self.root),
                               '--check'], capture_output=True, text=True)

    def test_valid_prepared_inputs(self):
        self.assertEqual(self.check().returncode, 0)

    def test_rejects_changed_executable(self):
        (self.root / 'updated/exefs/main').write_bytes(b'other game revision')
        self.assertIn('Prepared input changed', self.check().stderr)

    def test_rejects_base_runtime_replacement(self):
        (self.root / 'runtime/nemo').write_bytes(b'base compiled code')
        self.assertIn('incompatible compiled image', self.check().stderr)

    def test_rejects_original_user_symlink(self):
        user = self.root / 'runtime/user'
        user.rmdir()
        original = Path(self.temp.name) / 'original-save'
        original.mkdir()
        user.symlink_to(original, target_is_directory=True)
        self.assertIn('copied user directory required', self.check().stderr)

    def test_rejects_escaping_manifest_entry(self):
        outside = self.root / 'outside'
        outside.write_bytes(b'outside')
        self.manifest['code_files']['../outside'] = hashlib.sha256(b'outside').hexdigest()
        self.assertIn('escapes', self.check().stderr)

    def test_rejects_runtime_parent_symlink(self):
        runtime = self.root / 'runtime'
        outside = Path(self.temp.name) / 'original-runtime'
        runtime.rename(outside)
        runtime.symlink_to(outside, target_is_directory=True)
        self.assertIn('copied user directory required', self.check().stderr)

    def test_rejects_other_title(self):
        self.manifest['title_id'] = 'other title'
        self.assertNotEqual(self.check().returncode, 0)


if __name__ == '__main__':
    unittest.main()
