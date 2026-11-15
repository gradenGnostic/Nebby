#!/usr/bin/env python3
"""Inspect bounded Switch CPU draw evidence (not GPU image readbacks).

This tool never launches a game, opens FTP or edits captured files. Binary
uniform files must be the std140-packed blocks, not native C++ structs.
"""
import argparse
import json
from pathlib import Path
import struct


def analyze(directory):
    directory = Path(directory)
    draws = []
    for path in sorted(directory.glob("draw-*.fragment-packed")):
        stem = path.name.removesuffix(".fragment-packed")
        fragment = path.read_bytes()
        vertex = (directory / (stem + ".vertex-packed")).read_bytes()
        if len(fragment) != 6112 or len(vertex) != 1616:
            raise ValueError(f"{stem}: expected packed blocks of 6112/1616 bytes, got {len(fragment)}/{len(vertex)}")
        shader = (directory / (stem + ".frag")).read_text()
        vec = lambda offset: list(struct.unpack_from("<4f", fragment, offset))
        draws.append({
            "draw": stem,
            "lighting_shader": "pica_diffuse_sum" in shader,
            "global_ambient": vec(2080), "light0_diffuse": vec(1440),
            "light0_ambient": vec(1568), "light0_position": vec(1696),
            "depth_scale": struct.unpack_from("<f", fragment, 116)[0],
            "depth_offset": struct.unpack_from("<f", fragment, 120)[0],
            "vertex_boolean_mask": struct.unpack_from("<I", vertex)[0],
            "textures": [{"file": p.name, "bytes": len(data),
                          "all_zero": bool(data) and not any(data),
                          "all_ff": bool(data) and data.count(255) == len(data)}
                         for p in sorted(directory.glob(stem + ".texture-*"))
                         for data in [p.read_bytes()]],
        })
    if not draws:
        raise ValueError("No packed draw evidence found; absence is not evidence of correct rendering")
    return {"kind": "CPU-side draw inputs, not GPU contents or visual proof", "draws": draws}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    print(json.dumps(analyze(args.directory), indent=2))
