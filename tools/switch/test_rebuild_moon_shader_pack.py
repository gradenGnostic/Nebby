import struct
import tempfile
from pathlib import Path
import unittest

from build_moon_shaders import text_key, write_pack
from rebuild_moon_shader_pack import parse_pack, validate_dksh, collect_sources


def dksh():
    data = bytearray(512)
    struct.pack_into('<6I', data, 0, 0x48534b44, 24, 256, 256, 24, 1)
    return bytes(data)


class RebuildTests(unittest.TestCase):
    def test_pack_roundtrip_and_reject_corruption(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d)/'test.pack'
            entries = {123: (0, dksh()), 456: (1, dksh())}
            write_pack(p, entries)
            data = p.read_bytes()
            self.assertEqual(parse_pack(data), entries)
            bad = bytearray(data)
            struct.pack_into('<Q', bad, 40, 123)
            with self.assertRaises(ValueError):
                parse_pack(bad)
            with self.assertRaises(ValueError):
                parse_pack(data[:-1])
            bad = bytearray(data)
            first_offset = struct.unpack_from('<I', bad, 24)[0]
            struct.pack_into('<I', bad, 48, first_offset)
            with self.assertRaises(ValueError):
                parse_pack(bad)

    def test_scratch_limit(self):
        blob = bytearray(dksh())
        struct.pack_into('<I', blob, 44, 8193)
        with self.assertRaises(ValueError):
            validate_dksh(blob)

    def test_source_coverage_and_filename_identity(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            source = b'#version 430\nvoid main() {}\n'
            key = int(text_key(0, source), 16)
            baseline = {key: (0, dksh())}
            with self.assertRaises(ValueError):
                collect_sources([root], baseline)
            p = root/f'vert_{key:016x}.glsl'
            p.write_bytes(source)
            self.assertEqual(collect_sources([root], baseline)[key][:2], (0, source))
            p.write_bytes(source+b'// changed')
            with self.assertRaises(ValueError):
                collect_sources([root], baseline)


if __name__ == '__main__':
    unittest.main()
