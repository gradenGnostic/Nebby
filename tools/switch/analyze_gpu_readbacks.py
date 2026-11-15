#!/usr/bin/env python3
"""Validate synchronized deko RGBA8 dumps and emit local diagnostic PNGs.

Nonblack statistics alone never establish that an image is game graphics.
Only use dumps from builds with byte-correct DkCopyBuf pitch and synchronization.
"""
import argparse
import re
from pathlib import Path

from PIL import Image

RECORD = re.compile(
    r"NEBBY_READBACK stage=(\w+) call=(\d+) size=(\d+)x(\d+) "
    r"stride=(\d+) format=RGBA8 linear=1 bytes=(\d+) "
    r"rgb_nonblack=(\d+) changed=(\d+) fnv=([0-9a-f]+)"
)


def fnv1a(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return value


def analyze(root):
    log = root / "backend-deko3d.txt"
    if not log.exists():
        log = root / "deko3d.txt"
    checked = 0
    for record in RECORD.finditer(log.read_text(errors="replace")):
        stage, call, width, height, stride, size, nonblack, changed, checksum = record.groups()
        call, width, height, stride, size, nonblack, changed = map(
            int, (call, width, height, stride, size, nonblack, changed))
        name = f"readback-{call:04d}-{stage}.rgba"
        path = root / ("backend-" + name)
        if not path.exists():
            path = root / name
        data = path.read_bytes()
        if stride != width * 4 or size != stride * height or len(data) != size:
            raise ValueError(f"{path}: invalid extent/pitch/length")
        actual_nonblack = sum(bool(data[i] | data[i+1] | data[i+2]) for i in range(0, size, 4))
        actual_changed = sum(byte != 0xCD for byte in data)
        if (actual_nonblack, actual_changed, fnv1a(data)) != (nonblack, changed, int(checksum, 16)):
            raise ValueError(f"{path}: readback statistics/checksum mismatch")
        image = Image.frombytes("RGBA", (width, height), data)
        image.convert("RGB").save(path.with_suffix(".png"))
        # Real imagery can naturally contain 0xCD too. This count is a
        # diagnostic hint, never by itself evidence of an unwritten buffer.
        print(f"{path.name}: {width}x{height} rgb_nonblack={nonblack}/{width*height} "
              f"bytes_equal_CD={size-changed}/{size} fnv={checksum}")
        checked += 1
    if not checked:
        raise ValueError(f"{log}: no readback records")
    return checked


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    args = parser.parse_args()
    print(f"Validated {analyze(args.run)} dumps; inspect PNGs visually.")
