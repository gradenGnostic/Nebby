#!/usr/bin/env python3
"""Privately freeze the exact user-accepted v36; never build, deploy or launch.

Creates independent file copies plus a checked tar.gz outside build/. Refuses
to overwrite an existing freeze. Includes private generated code: DO NOT UPLOAD.
"""
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
from datetime import datetime, timezone

ROOT = Path(__file__).resolve().parents[2]
FINAL = 'Pokemon_Moon_Rendering_v36_CanonicalDepth'
NRO_SHA = '316a8d0504fcb2d469fe657692282e24c8d7f3cb111cedd7ce3e690509f80de9'
PACK_SHA = '2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024*1024), b''):
            h.update(block)
    return h.hexdigest()


def main():
    os.chdir(ROOT)
    out = ROOT/'preserved/switch/moon-v36-final-20261115'
    archive = out.with_suffix('.tar.gz')
    assert not out.exists() and not archive.exists(), 'Refusing to overwrite final preservation'
    assert shutil.disk_usage(ROOT).free > 12*1024**3, 'Insufficient safe archive headroom'
    nro = ROOT/'build/switch'/f'{FINAL}.nro'
    assert nro.stat().st_size == 156049920 and sha(nro) == NRO_SHA
    pack = ROOT/'platform/switch/shaders/deko3d_moon_v28_69.pack'
    assert sha(pack) == PACK_SHA
    verified = json.loads((ROOT/'build/switch/logs/rendering-v36-canonical-depth/verification-manifest.json').read_text())
    for path, digest in verified['source_hashes'].items():
        assert sha(ROOT/path) == digest, f'Final build input changed: {path}'
    out.mkdir(parents=True)
    copied = []
    def copy(src, relative):
        src = Path(src)
        assert src.exists(), f'Missing preservation input: {src}'
        dest = out/relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        if src.is_dir():
            shutil.copytree(src, dest, symlinks=True,
                            ignore=shutil.ignore_patterns('.git', '__pycache__'))
        else:
            shutil.copy2(src, dest)
        copied.append({'source': str(src.resolve()), 'snapshot': relative})
        print('FROZEN', relative, flush=True)

    for suffix in ['nro', 'elf', 'map', 'nacp']:
        copy(ROOT/'build/switch'/f'{FINAL}.{suffix}', f'artifacts/{FINAL}.{suffix}')
    copy(pack, 'accepted-shader-pack/deko3d.pack')
    copy(ROOT/'FINAL_MOON_V36.md', 'README.md')
    for path in ['FINAL_MOON_V36.md', 'RENDERERFIXED.MD', 'SWITCH_PORT.md',
                 'platform/switch', 'tools/switch', '.gitignore']:
        copy(ROOT/path, 'source/'+path)
    for path in ['librecomp_moon_switch_o2.a', 'moon-build-manifest.json',
                 'pica', 'services', 'runtime', 'logs', 'shader-coverage-v35-72']:
        copy(ROOT/'build/switch'/path, 'build-inputs/'+path)
    # The ABI target cache is redundant; preserve its actual source/config files.
    abi = ROOT/'build/switch/rust-experiment/abi-port'
    for src in sorted(abi.iterdir()):
        if src.name != 'target':
            copy(src, 'build-inputs/rust-abi/'+src.name)
    runtime = ROOT/'workspace/static-recomp-work/nativeization/remove-zakuro/runtime'
    for src in sorted(runtime.iterdir()):
        if src.name != 'target':
            copy(src, 'source/workspace/static-recomp-work/nativeization/remove-zakuro/runtime/'+src.name)
    for path in ['workspace/tools/external/3dsrecomp',
                 'workspace/tools/external/triaevum/tools/oot3d',
                 'workspace/tools/external/triaevum/runtime/three_ds_recomp',
                 'workspace/static-recomp-work/native-renderer/moon_adapter',
                 'workspace/static-recomp-work/native-filesystem/bridge',
                 'workspace/static-recomp-work/nativeization/stage1-gsp']:
        # These source trees are bounded; caches/build products are unnecessary.
        dest = out/'source'/path
        shutil.copytree(ROOT/path, dest, symlinks=True,
                        ignore=shutil.ignore_patterns('.git','target','build','__pycache__'))
        copied.append({'source': str((ROOT/path).resolve()), 'snapshot': 'source/'+path})
    generated = Path(json.loads((ROOT/'build/switch/moon-build-manifest.json').read_text())['generated_code_directory'])
    copy(generated, 'private-generated-guest-code')
    for name, source in [('TriAevum-Switch', '/tmp/nebby-switch-refs/TriAevum-Switch/runtime/three_ds_recomp'),
                         ('deko3d', '/tmp/nebby-switch-refs/deko3d'),
                         ('libuam', '/tmp/nebby-switch-refs/libuam')]:
        copy(Path(source), 'reference-sources/'+name)
    # fmt is used by the frontend; retain its actual pinned source too.
    copy(Path('/tmp/nebby-switch-refs/SwitchWakerHD/runtime/third_party/fmt'), 'reference-sources/fmt')
    sdk = Path('/tmp/opencode/nebby-devkitpro')
    for part in ['devkitA64', 'libnx', 'portlibs/switch', 'tools', 'cmake', 'licenses']:
        copy(sdk/part, 'sdk/'+part)

    # Preserve manifest-named direct source files independently, with their
    # expected hashes, even when located under a temporary source mirror.
    source_checks = []
    for manifest in [ROOT/'build/switch/pica/source-manifest.txt',
                     ROOT/'build/switch/services/source-manifest.txt']:
        for line in manifest.read_text().splitlines():
            m = re.fullmatch(r'([0-9a-f]{64})  (.+)', line)
            if not m:
                continue
            src = Path(m[2])
            actual = sha(src) if src.is_file() else None
            source_checks.append({'manifest': str(manifest), 'path': str(src),
                                  'expected': m[1], 'actual': actual, 'matches': actual == m[1]})
            assert actual == m[1], f'Manifest source no longer matches final build: {src}'
            dest = out/'manifest-source-files'/m[1]/src.name
            if not dest.exists():
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, dest)

    def command(args):
        r = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
        return {'command': args, 'returncode': r.returncode, 'stdout': r.stdout, 'stderr': r.stderr}
    metadata = {
        'state': 'FINAL USER-ACCEPTED, NO DARKNESS, GOOD-ENOUGH FPS; DO NOT REBUILD OR DEPLOY EXPERIMENTS',
        'accepted_quote': 'v36, it has good enough fps, and no darkness... this is it. RECORD SAVE EVERYTHING IN RELATION TO THIS NRO, THIS IS THE FINAL ONE.',
        'created_utc': datetime.now(timezone.utc).isoformat(),
        'nro_sha256': NRO_SHA, 'nro_bytes': 156049920, 'accepted_pack_sha256': PACK_SHA,
        'accepted_pack_stages': 69, 'local_72_pack_was_not_installed': True,
        'physical_evidence': 'User report; no screenshot or freshly collected success logs',
        'measured_sustained_30fps_claimed': False,
        'private_do_not_publish': True, 'no_build_or_deployment_performed': True,
        'original_inputs': copied, 'manifest_source_checks': source_checks,
        'environment': [command(['git','rev-parse','HEAD']), command(['git','status','--short']),
                        command([str(sdk/'devkitA64/bin/aarch64-none-elf-gcc'),'--version']),
                        command(['rustc','+nightly-2026-08-21','-Vv']),
                        command(['git','-C','/tmp/nebby-switch-refs/TriAevum-Switch','rev-parse','HEAD'])],
        'limitations': ['Exact binary preserved; no fresh reproducibility rebuild attempted.',
                        'Same-storage copies are not an off-device disaster-recovery backup.',
                        'Source and generated archives may contain private game-derived material.'],
    }
    (out/'FREEZE_MANIFEST.json').write_text(json.dumps(metadata, indent=2)+'\n')
    # Full per-file hash manifest, then verify those copied bytes independently.
    entries = []
    for path in sorted(out.rglob('*')):
        if path.is_symlink():
            continue
        if path.is_file():
            entries.append((str(path.relative_to(out)), sha(path)))
    (out/'SHA256SUMS').write_text(''.join(h+'  '+p+'\n' for p,h in entries))
    for p,h in entries:
        assert sha(out/p) == h, f'Frozen copy verification failed: {p}'
    assert sha(out/'artifacts'/f'{FINAL}.nro') == NRO_SHA
    assert sha(out/'accepted-shader-pack/deko3d.pack') == PACK_SHA
    print('ALL FROZEN FILE HASHES VERIFIED', len(entries), flush=True)
    # Single-worker, low-memory compression. Full independent copy, no hardlinks.
    with archive.open('xb') as raw, gzip.GzipFile(fileobj=raw, mode='wb', compresslevel=1, mtime=0) as compressed:
        with tarfile.open(fileobj=compressed, mode='w|', dereference=False) as tar:
            tar.add(out, arcname=out.name, recursive=True)
    expected = dict(entries)
    expected['SHA256SUMS'] = sha(out/'SHA256SUMS')
    checked = set()
    with tarfile.open(archive, 'r|gz') as tar:
        for member in tar:
            if not member.isfile():
                continue
            relative = str(Path(member.name).relative_to(out.name))
            h = hashlib.sha256()
            f = tar.extractfile(member)
            for block in iter(lambda: f.read(1024*1024), b''):
                h.update(block)
            assert h.hexdigest() == expected[relative], member.name
            checked.add(relative)
    assert checked == set(expected)
    digest = sha(archive)
    archive.with_name(archive.name+'.sha256').write_text(digest+'  '+archive.name+'\n')
    report = {'bundle': str(out), 'archive': str(archive), 'archive_bytes': archive.stat().st_size,
              'archive_sha256': digest, 'verified_regular_files': len(expected),
              'nro_sha256': NRO_SHA, 'pack_sha256': PACK_SHA, 'all_copied_files_and_archive_members_verified': True}
    archive.with_name('moon-v36-final-20261115-VERIFIED.json').write_text(json.dumps(report, indent=2)+'\n')
    for path in out.rglob('*'):
        if path.is_file() and not path.is_symlink():
            path.chmod(path.stat().st_mode & ~0o222)
    archive.chmod(0o444)
    print(json.dumps(report, indent=2), flush=True)


if __name__ == '__main__':
    main()
