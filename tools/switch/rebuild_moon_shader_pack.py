#!/usr/bin/env python3
"""Recompile every packed stage from locally captured translated GLSL.

No game/app launch, no FTP writes, and no reuse of old DKSH payloads. The old
pack is only a coverage requirement and a binary-comparison reference.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess

from build_moon_shaders import text_key, write_pack


def digest(data):
    return hashlib.sha256(data).hexdigest()


def parse_pack(data):
    if len(data) < 16:
        raise ValueError("truncated pack")
    magic, version, count, reserved = struct.unpack_from('<IIII', data)
    end = 16 + 24 * count
    if magic != 0x31504b44 or version != 1 or reserved or not count or end > len(data):
        raise ValueError("invalid pack header/table")
    entries, ranges = {}, []
    for i in range(count):
        key, off, size, stage, reserved = struct.unpack_from('<QIIII', data, 16+24*i)
        if key in entries or stage not in (0, 1) or reserved or off < end or off % 256 or size < 24 or off+size > len(data):
            raise ValueError("invalid/duplicate entry")
        blob = data[off:off+size]
        validate_dksh(blob)
        entries[key] = (stage, blob)
        ranges.append((off, off+size))
    ranges.sort()
    if any(a[1] > b[0] for a, b in zip(ranges, ranges[1:])):
        raise ValueError("overlapping payloads")
    return entries


def validate_dksh(blob):
    if len(blob) < 24 or blob[:4] != b'DKSH':
        raise ValueError("invalid DKSH magic/header")
    _, header, control, code, programs_off, count = struct.unpack_from('<6I', blob)
    if header < 24 or control < header or control+code != len(blob) or not code or count != 1 or programs_off < header or programs_off+24 > control:
        raise ValueError("invalid DKSH extents/program count")
    scratch = struct.unpack_from('<I', blob, programs_off+20)[0]
    if scratch > 8192:
        raise ValueError("scratch exceeds pinned backend limit")
    return scratch


def collect_sources(roots, baseline):
    sources = {}
    for root in roots:
        for path in sorted(root.rglob('*.glsl')):
            data = path.read_bytes()
            named = re.fullmatch(r'(vert|frag)_([0-9a-fA-F]{16})\.glsl', path.name)
            for stage in (0, 1):
                key = int(text_key(stage, data), 16)
                required = key in baseline and baseline[key][0] == stage
                captured = named and stage == (0 if named[1] == 'vert' else 1)
                if captured and key != int(named[2], 16):
                    raise ValueError(f"source filename/key mismatch: {path}")
                if not (required or captured):
                    continue
                if key in sources and sources[key][0:2] != (stage, data):
                    raise ValueError(f"source key collision: {key:016x}")
                sources.setdefault(key, (stage, data, path))
    missing = baseline.keys()-sources.keys()
    if missing:
        raise ValueError("missing source coverage: " + ', '.join(f'{k:016x}' for k in sorted(missing)))
    return sources


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--baseline', required=True, type=Path)
    p.add_argument('--source-root', required=True, action='append', type=Path)
    p.add_argument('--uam', required=True, type=Path)
    p.add_argument('--output-dir', required=True, type=Path)
    p.add_argument('--validator', required=True, type=Path)
    a = p.parse_args()
    if a.output_dir.exists():
        raise RuntimeError('Use a fresh output directory; preserving earlier evidence')
    baseline_bytes = a.baseline.read_bytes()
    baseline = parse_pack(baseline_bytes)
    sources = collect_sources(a.source_root, baseline)
    a.output_dir.mkdir(parents=True)
    entries, records = {}, []
    for key, (stage, source, original) in sorted(sources.items()):
        name = f"{'vert' if stage == 0 else 'frag'}_{key:016x}"
        glsl = a.output_dir/(name+'.glsl')
        glsl.write_bytes(source)
        binary = a.output_dir/(name+'.dksh')
        result = subprocess.run([str(a.uam), '-s', 'vert' if stage == 0 else 'frag', '-o', str(binary), str(glsl)], capture_output=True, timeout=60)
        (a.output_dir/(name+'.log')).write_bytes(result.stdout+result.stderr)
        if result.returncode:
            raise RuntimeError(f'Compile failed: {name}; no pack activated')
        blob = binary.read_bytes()
        scratch = validate_dksh(blob)
        entries[key] = (stage, blob)
        records.append(dict(key=f'{key:016x}', stage=stage, original_source=str(original), source_sha256=digest(source),
                            dksh_sha256=digest(blob), bytes=len(blob), scratch=scratch,
                            existed=key in baseline, unchanged_from_baseline=baseline.get(key)==(stage,blob)))
    pack = a.output_dir/'deko3d.pack'
    write_pack(pack, entries)
    if parse_pack(pack.read_bytes()) != entries:
        raise RuntimeError('pack roundtrip mismatch')
    result = subprocess.run([str(a.validator), '--check-pack', str(pack)], capture_output=True, text=True, timeout=30)
    if result.returncode or result.stdout.strip() != str(len(entries)):
        raise RuntimeError(f'pinned donor rejected pack: {result.stdout} {result.stderr}')
    manifest = dict(baseline_sha256=digest(baseline_bytes), baseline_entries=len(baseline), output_entries=len(entries),
                    compiler=str(a.uam), compiler_sha256=digest(a.uam.read_bytes()),
                    recompiled=len(records), unchanged=sum(r['unchanged_from_baseline'] for r in records),
                    added=sum(not r['existed'] for r in records), pack_sha256=digest(pack.read_bytes()),
                    pack_bytes=pack.stat().st_size, donor_validated=True, stages=records)
    (a.output_dir/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(json.dumps({k:v for k,v in manifest.items() if k!='stages'}, indent=2))


if __name__ == '__main__':
    main()
