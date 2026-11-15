#!/usr/bin/env python3
"""Validate Switch NRO segments plus the associated AArch64 ELF."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def validate_nro(path):
    data = Path(path).read_bytes()
    if len(data) < 0x80 or data[0x10:0x14] != b"NRO0":
        raise ValueError("Not an NRO0 image")
    version, size, flags = struct.unpack_from("<III", data, 0x14)
    if not 0x80 <= size <= len(data):
        raise ValueError("Invalid NRO size")
    segments = []
    end = 0
    for i, name in enumerate(("text", "ro", "data")):
        offset, length = struct.unpack_from("<II", data, 0x20 + i * 8)
        if offset < end or offset + length > size or offset % 0x1000:
            raise ValueError(f"Invalid {name} segment")
        end = offset + length
        segments.append(dict(name=name, offset=offset, size=length))
    assets = []
    if len(data) > size:
        if len(data) < size + 0x38 or data[size:size + 4] != b"ASET":
            raise ValueError("Unexpected/truncated NRO asset header")
        asset_end = 0x38
        for i, name in enumerate(("icon", "nacp", "romfs")):
            offset, length = struct.unpack_from("<QQ", data, size + 8 + i * 16)
            if not length:
                continue
            if offset < asset_end or size + offset + length > len(data):
                raise ValueError(f"Invalid {name} asset extent")
            if name == "nacp" and length != 0x4000:
                raise ValueError("Invalid NACP asset size")
            asset_end = offset + length
            assets.append(dict(name=name, offset=offset, size=length))
    return dict(format="NRO0", version=version, size=size, file_size=len(data),
                flags=flags, segments=segments, assets=assets, sha256=hashlib.sha256(data).hexdigest())


def validate_elf(path):
    data = Path(path).read_bytes()
    if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H", data, 18)[0] != 183:
        raise ValueError("Expected little-endian ELF64 AArch64")
    phoff = struct.unpack_from("<Q", data, 32)[0]
    phsize, count = struct.unpack_from("<HH", data, 54)
    if phsize != 56 or phoff + phsize * count > len(data):
        raise ValueError("Invalid ELF program headers")
    for i in range(count):
        kind, _, offset, _, _, length = struct.unpack_from("<IIQQQQ", data, phoff + phsize * i)
        if kind == 3:
            raise ValueError("Unexpected dynamic interpreter (Linux/Android binary)")
        if kind == 2:
            for d in range(offset, offset + length, 16):
                tag = struct.unpack_from("<q", data, d)[0]
                if tag == 0:
                    break
                if tag == 1:
                    raise ValueError("Unexpected DT_NEEDED: NRO must be statically composed")
    return dict(machine="AArch64", elf_class=64, dynamic_dependencies=[])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("nro", type=Path)
    p.add_argument("--elf", type=Path)
    a = p.parse_args()
    report = validate_nro(a.nro)
    if a.elf:
        report["elf"] = validate_elf(a.elf)
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
