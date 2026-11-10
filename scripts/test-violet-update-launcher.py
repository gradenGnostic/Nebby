#!/usr/bin/env python3
"""Exercise update identity and save-isolation checks with authored inputs."""
import hashlib
import json
from pathlib import Path
import platform
import struct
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

    def check(self, *extra):
        (self.root / 'launch-manifest.json').write_text(json.dumps(self.manifest))
        return subprocess.run([sys.executable, str(LAUNCHER), '--root', str(self.root),
                               '--check', *extra], capture_output=True, text=True)

    def static_manifest(self):
        data = b'NSO0' + bytes(60) + bytes([7]) * 32
        (self.root / 'updated/exefs/main').write_bytes(data)
        self.manifest['code_files']['exefs/main'] = hashlib.sha256(data).hexdigest()
        library = self.root / 'native.so'
        header = bytearray(64)
        header[:6] = b'\x7fELF\x02\x01'
        struct.pack_into('<H', header, 18, 183 if platform.machine().lower() in ('aarch64', 'arm64') else 62)
        library.write_bytes(header)
        path = self.root / 'static-title.json'
        path.write_text(json.dumps({
            'format': 1, 'backend': 'wonder-static', 'library': str(library),
            'library_sha256': hashlib.sha256(library.read_bytes()).hexdigest(),
            'modules': {'main': {'build_id': data[64:96].hex(),
                                 'sha256': hashlib.sha256(data).hexdigest()}},
        }))
        return path

    def test_precompiled_static_profile(self):
        result = self.check('--static-manifest', str(self.static_manifest()))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('JIT disabled', result.stdout)

    def test_old_bundle_rejects_larger_slice(self):
        result=self.check('--static-manifest',str(self.static_manifest()),'--static-slice-blocks','128')
        self.assertNotEqual(result.returncode,0)
        self.assertIn('does not support',result.stderr)

    def test_declared_larger_slice(self):
        path=self.static_manifest();data=json.loads(path.read_text())
        data['optimization']={'max_slice_blocks':128};path.write_text(json.dumps(data))
        result=self.check('--static-manifest',str(path),'--static-slice-blocks','128')
        self.assertEqual(result.returncode,0,result.stderr)

    def test_hybrid_rejects_static_slice(self):
        result=self.check('--static-slice-blocks','128')
        self.assertNotEqual(result.returncode,0)
        self.assertIn('requires a precompiled static manifest',result.stderr)

    def test_static_refuses_runtime_mods(self):
        manifest = self.static_manifest()
        (self.root / 'runtime/user/load/01008F6008C5E000/FPS-patch').mkdir(parents=True)
        result = self.check('--static-manifest', str(manifest))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('runtime mods', result.stderr)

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
