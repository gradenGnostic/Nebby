#!/usr/bin/env python3
"""Authored-input checks for FPS mod adaptation and isolated installation."""
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile

SCRIPTS = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('fps', SCRIPTS / 'run-violet-fps-mod.py')
fps = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fps)


class FpsModTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.workspace = Path(temp.name) / 'workspace'
        (self.workspace / 'scripts').mkdir(parents=True)
        (self.workspace / 'data/configs').mkdir(parents=True)
        for name in ('run-violet-fps-mod.py', 'run-violet-update.py'):
            shutil.copy2(SCRIPTS / name, self.workspace / 'scripts' / name)
        self.base = Path(temp.name) / 'base'
        (self.base / 'runtime/user').mkdir(parents=True)
        (self.base / 'runtime/nemo').write_bytes(b'authored rtld-only runtime')
        (self.base / 'runtime/user/save').write_bytes(b'original save')
        (self.base / 'updated/exefs').mkdir(parents=True)
        main = bytearray(0x60)
        main[:4] = b'NSO0'
        main[0x40:0x60] = bytes.fromhex(fps.BUILD_ID)
        (self.base / 'updated/exefs/main').write_bytes(main)
        control = bytearray(0x4000)
        control[0x3060:0x3065] = b'4.0.0'
        (self.base / 'updated/exefs/control.nacp').write_bytes(control)
        self.manifest = {
            'title_id': '01008F6008C5E000', 'version': '4.0.0',
            'runtime_sha256': hashlib.sha256((self.base / 'runtime/nemo').read_bytes()).hexdigest(),
            'code_files': {f'exefs/{p.name}': hashlib.sha256(p.read_bytes()).hexdigest()
                           for p in (self.base / 'updated/exefs').iterdir()},
            'resource_files': {},
        }
        (self.base / 'launch-manifest.json').write_text(json.dumps(self.manifest))
        (self.workspace / 'data/configs/violet-update.json').write_text(json.dumps({'root': str(self.base)}))
        self.lab = Path(temp.name) / 'experiment'
        self.archive = Path(temp.name) / 'mods.zip'
        self.text = '@nsobid-' + fps.BUILD_ID.rstrip('0') + '\n@flag offset_shift 0x100\n@enabled\n01760f6c 62da05f9\n@stop\n'
        self.zip()
        self.mod = self.lab / 'runtime/user/load/01008F6008C5E000/Nebby-Supplied-FPS'

    def zip(self):
        with zipfile.ZipFile(self.archive, 'w') as archive:
            archive.writestr(fps.PATCHES['dynamic'], self.text)

    def run_mod(self, *args):
        return subprocess.run([sys.executable, str(self.workspace / 'scripts/run-violet-fps-mod.py'),
                               '--archive', str(self.archive), '--root', str(self.lab),
                               '--check', *args], capture_output=True, text=True)

    def test_prepare_preserves_original_and_installs_supplied_patch(self):
        self.assertEqual(self.run_mod().returncode, 0)
        self.assertEqual(self.text, (self.mod / 'exefs/main.pchtxt').read_text())
        self.assertEqual((self.base / 'runtime/user/save').read_bytes(), b'original save')
        self.assertFalse((self.base / 'runtime/user/load').exists())
        with zipfile.ZipFile(self.archive) as archive:
            self.assertEqual(archive.read(fps.PATCHES['dynamic']).decode(), self.text)

    def test_off_removes_only_our_patch(self):
        self.assertEqual(self.run_mod().returncode, 0)
        self.assertEqual(self.run_mod('--mode', 'off').returncode, 0)
        self.assertFalse(self.mod.exists())

    def test_refuses_other_patch_identity_before_removing_working_patch(self):
        self.assertEqual(self.run_mod().returncode, 0)
        before = (self.mod / 'exefs/main.pchtxt').read_bytes()
        self.text = self.text.replace(fps.BUILD_ID.rstrip('0'), 'AAAAAAAA')
        self.zip()
        self.assertIn('Unexpected patch identity', self.run_mod().stderr)
        self.assertEqual((self.mod / 'exefs/main.pchtxt').read_bytes(), before)

    def test_refuses_other_mods(self):
        self.assertEqual(self.run_mod().returncode, 0)
        (self.mod.parent / 'OtherFPS').mkdir()
        self.assertIn('Other mods present', self.run_mod().stderr)

    def test_refuses_other_build(self):
        path = self.base / 'updated/exefs/main'
        raw = bytearray(path.read_bytes()); raw[0x40] ^= 1; path.write_bytes(raw)
        self.manifest['code_files']['exefs/main'] = hashlib.sha256(raw).hexdigest()
        (self.base / 'launch-manifest.json').write_text(json.dumps(self.manifest))
        self.assertIn('requires the verified', self.run_mod().stderr)

    def test_refuses_alternate_compiled_runtime(self):
        self.assertEqual(self.run_mod().returncode, 0)
        (self.lab / 'runtime/nemo').write_bytes(b'other compiled image')
        manifest = dict(self.manifest)
        manifest['runtime_sha256'] = hashlib.sha256(b'other compiled image').hexdigest()
        (self.lab / 'launch-manifest.json').write_text(json.dumps(manifest))
        self.assertIn('rtld-only runtime', self.run_mod().stderr)

    def test_accepts_explicit_graphics_and_rejects_probe_injection(self):
        self.assertEqual(self.run_mod('--graphics-option', 'NEMO_RENDER_PERCENT', '125').returncode, 0)
        self.assertIn('Unsupported Violet graphics option',
                      self.run_mod('--graphics-option', 'NEMO_VIOLET_CAMERA_PROBE', '1').stderr)

    def test_explicit_mouse_options_and_invalid_sensitivity(self):
        self.assertEqual(self.run_mod('--mouse-look', '--mouse-sensitivity', '0.004', '--mouse-invert-y').returncode, 0)
        self.assertNotEqual(self.run_mod('--mouse-look', '--mouse-sensitivity', 'nan').returncode, 0)
        self.assertNotEqual(self.run_mod('--mouse-sensitivity', '-1').returncode, 0)

    def test_refuses_escaping_mod_path(self):
        self.assertEqual(self.run_mod('--mode', 'off').returncode, 0)
        outside = self.workspace / 'external-load'; outside.mkdir()
        (self.lab / 'runtime/user/load').symlink_to(outside, target_is_directory=True)
        self.assertIn('linked mod directory', self.run_mod().stderr)
        self.assertEqual(list(outside.iterdir()), [])


if __name__ == '__main__':
    unittest.main()
