#!/usr/bin/env python3
"""Precompiled launch guard tests using authored headers, never game data."""
import hashlib
import json
from pathlib import Path
import platform
import struct
import tempfile
import unittest
from unittest.mock import patch

from nemo_static_title import validate


class StaticTitleTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.exefs = self.root / 'exefs'
        self.exefs.mkdir()
        self.library = self.root / 'game.so'
        header = bytearray(64)
        header[:6] = b'\x7fELF\x02\x01'
        struct.pack_into('<H', header, 18, 183 if platform.machine().lower() in ('aarch64', 'arm64') else 62)
        self.library.write_bytes(header)
        modules = {}
        for i, name in enumerate(['rtld', 'main', 'sdk', 'subsdk0']):
            data = b'NSO0' + bytes(60) + bytes([i + 1]) * 32
            (self.exefs / name).write_bytes(data)
            modules[name] = {'sha256': hashlib.sha256(data).hexdigest(), 'build_id': data[64:96].hex()}
        self.manifest = self.root / 'static-title.json'
        self.data = {'format': 1, 'backend': 'wonder-static', 'library': str(self.library),
                     'library_sha256': hashlib.sha256(self.library.read_bytes()).hexdigest(),
                     'modules': modules}
        self.write()

    def write(self):
        self.manifest.write_text(json.dumps(self.data))

    def test_matching_complete_bundle(self):
        self.assertEqual(validate(self.manifest, self.exefs), self.library)

    def test_rejects_unavailable_fma(self):
        self.data['required_cpu_features']=['avx','fma'];self.write()
        with patch('nemo_static_title.native_cpu_features',return_value={'avx'}):
            with self.assertRaisesRegex(ValueError,'lacks required'):
                validate(self.manifest,self.exefs)

    def test_matching_fma(self):
        self.data['required_cpu_features']=['avx','fma'];self.write()
        with patch('nemo_static_title.platform.machine',return_value='x86_64'), patch('nemo_static_title.native_cpu_features',return_value={'avx','fma'}):
            self.assertEqual(validate(self.manifest,self.exefs),self.library)

    def test_invalid_feature_declaration(self):
        self.data['required_cpu_features']='fma';self.write()
        with self.assertRaisesRegex(ValueError,'feature declaration'):
            validate(self.manifest,self.exefs)

    def test_changed_module(self):
        with (self.exefs / 'main').open('ab') as stream:
            stream.write(b'changed')
        with self.assertRaisesRegex(ValueError, 'module changed'):
            validate(self.manifest, self.exefs)

    def test_missing_sdk_coverage(self):
        del self.data['modules']['sdk']
        self.write()
        with self.assertRaisesRegex(ValueError, 'every executable module'):
            validate(self.manifest, self.exefs)

    def test_new_executable_module(self):
        (self.exefs / 'subsdk1').write_bytes((self.exefs / 'sdk').read_bytes())
        with self.assertRaisesRegex(ValueError, 'every executable module'):
            validate(self.manifest, self.exefs)

    def test_changed_library(self):
        self.library.write_bytes(b'\x7fELFdifferent')
        with self.assertRaisesRegex(ValueError, 'library changed'):
            validate(self.manifest, self.exefs)

    def test_not_native_code(self):
        self.library.write_bytes(b'source code is not a compiled artifact')
        self.data['library_sha256'] = hashlib.sha256(self.library.read_bytes()).hexdigest()
        self.write()
        with self.assertRaisesRegex(ValueError, 'native ELF'):
            validate(self.manifest, self.exefs)

    def test_input_escape(self):
        outside = self.root / 'outside'
        (self.exefs / 'main').rename(outside)
        (self.exefs / 'main').symlink_to(outside)
        with self.assertRaisesRegex(ValueError, 'escapes ExeFS'):
            validate(self.manifest, self.exefs)

    def test_wrong_host_architecture(self):
        data = bytearray(self.library.read_bytes())
        struct.pack_into('<H', data, 18, 40)  # ARM32 is not the native 64-bit host.
        self.library.write_bytes(data)
        self.data['library_sha256'] = hashlib.sha256(data).hexdigest()
        self.write()
        with self.assertRaisesRegex(ValueError, 'architecture'):
            validate(self.manifest, self.exefs)

    def test_malformed_manifest(self):
        self.manifest.write_text('[]')
        with self.assertRaisesRegex(ValueError, 'manifest'):
            validate(self.manifest, self.exefs)

    def test_malformed_module_identity(self):
        self.data['modules']['sdk'] = {'sha256': 'short', 'build_id': None}
        self.write()
        with self.assertRaisesRegex(ValueError, 'identity'):
            validate(self.manifest, self.exefs)


if __name__ == '__main__':
    unittest.main()
