#!/usr/bin/env python3
"""Union all available Moon captures into a pack; never launch or upload."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

from build_moon_shaders import text_key, write_pack
from rebuild_moon_shader_pack import parse_pack, validate_dksh


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--baseline', type=Path, required=True)
    p.add_argument('--root', type=Path, action='append', required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--converter', type=Path, required=True)
    p.add_argument('--uam', type=Path, required=True)
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=False)
    entries = parse_pack(a.baseline.read_bytes())
    original = dict(entries)
    sources, canonical, inventory = {}, {}, []
    for root in a.root:
        for path in sorted(root.rglob('*')):
            if not path.is_file():
                continue
            match = re.fullmatch(r'(vert|frag)_([0-9a-fA-F]{16})\.glsl', path.name)
            translated = path.name.endswith(('.vert.glsl', '.frag.glsl')) or match
            if path.suffix not in ('.vert', '.frag') and not translated:
                continue
            stage = (0 if match[1] == 'vert' else 1) if match else (0 if '.vert' in path.name else 1)
            data = path.read_bytes()
            digest = hashlib.sha256(data).hexdigest()
            if not translated:
                identity = (stage, digest)
                if identity not in canonical:
                    target = a.output/f'canonical-{stage}-{digest}.glsl'
                    r = subprocess.run([str(a.converter), str(path), str(target), 'vert' if stage == 0 else 'frag'], capture_output=True, timeout=30)
                    if r.returncode:
                        raise RuntimeError(f'translation failed: {path}: {r.stderr!r}')
                    canonical[identity] = target.read_bytes()
                data = canonical[identity]
            key = int(text_key(stage, data), 16)
            if match and key != int(match[2], 16):
                raise ValueError(f'filename identity mismatch: {path}')
            if key in sources and sources[key][:2] != (stage, data):
                raise ValueError(f'key collision: {path}')
            sources.setdefault(key, (stage, data, path))
            inventory.append(dict(path=str(path), stage=stage, key=f'{key:016x}', source_sha256=digest))
    added = []
    for key, (stage, data, path) in sorted(sources.items()):
        if key in entries:
            if entries[key][0] != stage:
                raise ValueError('baseline stage mismatch')
            continue
        name = f"{'vert' if stage == 0 else 'frag'}_{key:016x}"
        source = a.output/(name+'.glsl')
        source.write_bytes(data)
        binary = a.output/(name+'.dksh')
        r = subprocess.run([str(a.uam), '-s', 'vert' if stage == 0 else 'frag', '-o', str(binary), str(source)], capture_output=True, timeout=60)
        (a.output/(name+'.log')).write_bytes(r.stdout+r.stderr)
        if r.returncode:
            raise RuntimeError(f'compilation failed: {name}')
        blob = binary.read_bytes()
        validate_dksh(blob)
        entries[key] = (stage, blob)
        added.append(dict(key=f'{key:016x}', stage=stage, source=str(path), bytes=len(blob), sha256=hashlib.sha256(blob).hexdigest()))
    assert all(entries[k] == v for k, v in original.items())
    pack = a.output/'deko3d.pack'
    write_pack(pack, entries)
    assert parse_pack(pack.read_bytes()) == entries
    r = subprocess.run([str(a.converter), '--check-pack', str(pack)], capture_output=True, text=True, timeout=30)
    assert r.returncode == 0 and int(r.stdout.strip()) == len(entries)
    manifest = dict(scanned_source_files=len(inventory), unique_captured_stages=len(sources), baseline_entries=len(original),
                    output_entries=len(entries), added=added, uncovered_capture_keys=[], previous_payloads_unchanged=True,
                    pack_bytes=pack.stat().st_size, pack_sha256=hashlib.sha256(pack.read_bytes()).hexdigest(),
                    coverage='All supplied captures only, not all possible gameplay', inventory=inventory)
    (a.output/'manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    print(json.dumps({k:v for k,v in manifest.items() if k != 'inventory'}, indent=2))


if __name__ == '__main__':
    main()
