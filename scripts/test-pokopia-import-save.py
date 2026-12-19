import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('save_import', Path(__file__).with_name('pokopia_import_save.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class SaveImportTests(unittest.TestCase):
    def test_new_profile_uid_and_source_preserved(self):
        with tempfile.TemporaryDirectory() as t:
            root = Path(t)
            source = root / 'emulator'
            for name in ('G00/CMNDAT.BIN', 'G00/SCSHDAT.BIN', 'G00/STGDAT01.BIN', 'S00/SYDAT.BIN'):
                p = source / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b'synthetic test fixture')
            account = root / 'account.uid'
            account.write_bytes(struct.pack('<QQ', 1, 2))
            dst = root / 'profile'
            hashes = module.import_save(source, account, dst)
            self.assertEqual(len(hashes), 4)
            target = dst / 'save/00000000000000020000000000000001'
            self.assertEqual((target / 'G00/STGDAT01.BIN').read_bytes(), b'synthetic test fixture')
            self.assertEqual((source / 'G00/STGDAT01.BIN').read_bytes(), b'synthetic test fixture')
            self.assertNotEqual((source / 'G00/STGDAT01.BIN').stat().st_ino, (target / 'G00/STGDAT01.BIN').stat().st_ino)
            with self.assertRaises(FileExistsError):
                module.import_save(source, account, dst)

    def test_incomplete_source_rejected(self):
        with tempfile.TemporaryDirectory() as t:
            root = Path(t)
            account = root / 'uid'
            account.write_bytes(bytes(16))
            with self.assertRaises(ValueError):
                module.import_save(root / 'missing', account, root / 'dest')
            self.assertFalse((root / 'dest').exists())


if __name__ == '__main__':
    unittest.main()
