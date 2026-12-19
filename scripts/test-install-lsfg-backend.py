#!/usr/bin/env python3
"""Fixture-only importer checks; no Vulkan or GPU execution."""

import importlib.util
import json
from pathlib import Path
import struct
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location("installer", Path(__file__).with_name("install-lsfg-backend.py"))
installer = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(installer)


class ImportBackend(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "extracted"
        self.data = self.root / "persistent data"

    def fixture(self, version):
        for name, (layer, lib, disable, elf_class, machine) in installer.LAYERS[version].items():
            manifest = self.source / installer.MANIFEST_DIR / name
            manifest.parent.mkdir(parents=True, exist_ok=True)
            manifest.write_text(json.dumps({"file_format_version": "1.0.0", "layer": {
                "name": layer, "library_path": lib if version == "v1" else "../../../lib/" + lib,
                "type": "GLOBAL", "implementation_version": version[1:],
                "disable_environment": {disable: "1", "ANOTHER_DISABLE": "yes"},
            }}))
            library = self.source / "lib" / lib
            library.parent.mkdir(exist_ok=True)
            header = bytearray(64)
            header[:7] = b"\x7fELF" + bytes((elf_class, 1, 1))
            struct.pack_into("<HH", header, 16, 3, machine)
            library.write_bytes(header)

    def test_imports_only_layers_and_preserves_disable(self):
        for version in installer.LAYERS:
            with self.subTest(version=version):
                self.fixture(version)
                (self.source / "Lossless.dll").write_bytes(b"private")
                (self.source / "shader-cache.bin").write_bytes(b"private")
                receipt_path = installer.install(self.source, data_root=self.data)
                receipt = json.loads(receipt_path.read_text())
                self.assertEqual(receipt["version"], version)
                self.assertEqual(receipt["validation"]["gpu"], "not_performed")
                for layer in receipt["layers"]:
                    document = json.loads(Path(layer["manifest"]).read_text())["layer"]
                    self.assertEqual(document["disable_environment"]["ANOTHER_DISABLE"], "yes")
                    self.assertTrue(Path(document["library_path"]).is_absolute())
                    self.assertTrue(Path(document["library_path"]).is_file())
                self.assertFalse(list(receipt_path.parent.rglob("*.dll")))
                self.assertFalse(list(receipt_path.parent.rglob("*.bin")))
                for name in (self.source / installer.MANIFEST_DIR).glob("*.json"):
                    name.unlink()

    def test_rejects_mismatched_version(self):
        self.fixture("v1")
        with self.assertRaises(ValueError):
            installer.install(self.source, "v2", data_root=self.data)
        self.assertFalse(self.data.exists())

    def test_rejects_invalid_library_without_partial_install(self):
        self.fixture("v1")
        (self.source / "lib/liblsfg-vk.so").write_bytes(b"not ELF")
        with self.assertRaises(ValueError):
            installer.install(self.source, data_root=self.data)
        self.assertFalse(self.data.exists())

    def test_rejects_library_symlink_outside_source(self):
        self.fixture("v1")
        library = self.source / "lib/liblsfg-vk.so"
        external = self.root / "external.so"
        library.rename(external)
        library.symlink_to(external)
        with self.assertRaises(ValueError):
            installer.install(self.source, data_root=self.data)

    def test_rejects_changed_layer_name_or_disable_switch(self):
        self.fixture("v1")
        manifest = next((self.source / installer.MANIFEST_DIR).glob("*.json"))
        document = json.loads(manifest.read_text())
        document["layer"]["disable_environment"] = {}
        manifest.write_text(json.dumps(document))
        with self.assertRaises(ValueError):
            installer.install(self.source, data_root=self.data)

    def test_preserves_notices_and_existing_install(self):
        self.fixture("v1")
        (self.source / "LICENSE.md").write_text("fixture license")
        receipt = installer.install(self.source, data_root=self.data)
        self.assertEqual((receipt.parent / "notices/LICENSE.md").read_text(), "fixture license")
        with self.assertRaises(ValueError):
            installer.install(self.source, data_root=self.data)


if __name__ == "__main__":
    unittest.main()
