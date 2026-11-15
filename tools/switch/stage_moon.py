#!/usr/bin/env python3
"""Stage only Moon's validated ExeFS code for the Switch ABI4 diagnostic.

NCCH/ExeFS and backwards-LZSS semantics match 3dsrecomp/src/rom.rs;
segment offsets/BSS match native runtime process/image.rs. Never touches saves.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_PROFILE = ROOT / "workspace/static-recomp-work/nativeization/remove-zakuro/titles/moon.json"
MAX_CODE = 64 * 1024 * 1024


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def decompress(raw):
    if len(raw) < 8:
        raise ValueError("compressed code shorter than footer")
    size = len(raw)
    out_size = size + u32(raw, size - 4)
    footer = u32(raw, size - 8)
    footer_size, span = footer >> 24, footer & 0xFFFFFF
    if footer_size > size or span > size or out_size > MAX_CODE:
        raise ValueError("invalid compressed code extent")
    out = bytearray(out_size)
    out[:size] = raw
    index, stop, cursor = size - footer_size, size - span, out_size
    while index > stop:
        index -= 1
        control = raw[index]
        for _ in range(8):
            if index <= stop or index == 0 or cursor == 0:
                break
            if control & 0x80:
                if index < 2:
                    raise ValueError("truncated back reference")
                index -= 2
                pair = struct.unpack_from("<H", raw, index)[0]
                length, distance = (pair >> 12) + 3, (pair & 4095) + 2
                if cursor < length:
                    raise ValueError("back reference before start")
                for _ in range(length):
                    source = cursor + distance
                    if source >= out_size:
                        raise ValueError("back reference past end")
                    cursor -= 1
                    out[cursor] = out[source]
            else:
                index -= 1
                cursor -= 1
                out[cursor] = raw[index]
            control <<= 1
    return bytes(out)


def stage(cxi, profile_path, output):
    profile = json.loads(profile_path.read_text())
    with cxi.open("rb") as source:
        def read(offset, size):
            if size > MAX_CODE:
                raise ValueError("unreasonable input size")
            source.seek(offset)
            result = source.read(size)
            if len(result) != size:
                raise ValueError("truncated CXI")
            return result

        header = read(0, 0x200)
        if header[0x100:0x104] != b"NCCH":
            raise ValueError("expected bare decrypted NCCH/CXI")
        flags = header[0x188:0x190]
        if not flags[7] & 4 and flags[3] != 0:
            raise ValueError("CXI is encrypted")
        program_id = struct.unpack_from("<Q", header, 0x118)[0]
        if program_id != int(profile["program_id"], 16):
            raise ValueError("CXI program ID differs from title profile")
        ex = read(0x200, 0x400)
        exefs = u32(header, 0x1A0) * 0x200
        table = read(exefs, 0x200)
        code = None
        for i in range(10):
            item = table[i * 16:(i + 1) * 16]
            if item[:8].split(b"\0", 1)[0] == b".code":
                code = read(exefs + 0x200 + u32(item, 8), u32(item, 12))
                break
        if code is None:
            raise ValueError("ExeFS has no .code")
        if ex[0x0D] & 1:
            code = decompress(code)
    digest = hashlib.sha256(code).hexdigest()
    if digest != profile["code_sha256"].lower():
        raise ValueError(f"code SHA256 differs from AOT profile: {digest}")
    segments = []
    offset = 0
    for name, at, permissions in [("text", 0x10, 5), ("rodata", 0x20, 1), ("data", 0x30, 3)]:
        address, pages, size = struct.unpack_from("<III", ex, at)
        mapped = pages * 4096
        if size > mapped or offset + size > len(code):
            raise ValueError(f"invalid {name} code extent")
        if mapped:
            segments.append(dict(name=name, address=address, mapped_size=mapped,
                                 file_offset=offset, file_size=size, permissions=permissions))
        offset += mapped
    data_address, data_pages, data_size = struct.unpack_from("<III", ex, 0x30)
    bss_start = data_address + data_pages * 4096
    bss_end = data_address + data_size + u32(ex, 0x3C)
    align = lambda n: (n + 4095) & ~4095
    if bss_end > bss_start:
        segments.append(dict(name="bss", address=bss_start, mapped_size=align(bss_end - bss_start),
                             file_offset=0, file_size=0, permissions=3))
    stack_size = align(max(u32(ex, 0x1C), 0x4000))
    stack_top = profile["stack_top"]
    segments.append(dict(name="stack", address=stack_top - stack_size, mapped_size=stack_size,
                         file_offset=0, file_size=0, permissions=3))
    total = 0
    for i, seg in enumerate(segments):
        start, size = seg["address"], seg["mapped_size"]
        end = start + size
        if start < 0x100000 or start % 4096 or size % 4096 or end > 0x10000000:
            raise ValueError("segment outside diagnostic safe guest region")
        total += size
        for other in segments[:i]:
            if start < other["address"] + other["mapped_size"] and other["address"] < end:
                raise ValueError("overlapping segments")
    if total > MAX_CODE or not segments or segments[0]["permissions"] != 5:
        raise ValueError("invalid diagnostic image")
    entry = u32(ex, 0x10)
    # Fixed LE wire format (no C struct padding): 72-byte header, 24-byte records.
    metadata = struct.pack("<8sIIQIIII32s", b"NBYMOON1", 1, len(segments), program_id,
                           entry, stack_top, len(code), 0, bytes.fromhex(digest))
    for seg in segments:
        metadata += struct.pack("<6I", *(seg[k] for k in
                                ("address", "mapped_size", "file_offset", "file_size", "permissions")), 0)
    output.mkdir(parents=True, exist_ok=True)
    (output / "code.bin").write_bytes(code)
    (output / "segments.bin").write_bytes(metadata)
    manifest = dict(format="NBYMOON1", program_id=f"{program_id:016X}", code_sha256=digest,
                    code_bytes=len(code), entry=entry, stack_top=stack_top, segments=segments,
                    scope="First unsupported native boundary diagnostic; no RomFS or saves staged")
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"Staged {len(code):,} validated code bytes in {output}")
    print(f"program={program_id:016X} sha256={digest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cxi", type=Path)
    parser.add_argument("--profile", type=Path, default=DEFAULT_PROFILE)
    parser.add_argument("--output", type=Path, default=ROOT / "build/switch/assets/pokemon_moon")
    args = parser.parse_args()
    try:
        stage(args.cxi, args.profile, args.output)
    except (OSError, ValueError, KeyError, struct.error) as error:
        parser.exit(1, f"stage_moon: {error}\n")


if __name__ == "__main__":
    main()
