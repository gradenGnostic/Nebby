#!/usr/bin/env python3
"""Run the supplied Violet FPS patch in an isolated rtld-only runtime."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

PATCHES = {
    'dynamic': '[Dynamic FPS Violet v4.0.0][ASM] Final Release/exefs/3.0.1-4.0.0.pchtxt',
}
GRAPHICS_KEYS = {'NEMO_RENDER_PERCENT', 'NEMO_TEXTURE_MIP_BIAS', 'NEMO_SCALING_FILTER',
                 'NEMO_ANTIALIASING', 'NEMO_ANISOTROPY', 'NEMO_VSYNC', 'NEMO_SHADER_CACHE'}
BUILD_ID = '709BFD66115298640155FCC4979DBA151C7CC79A'.ljust(64, '0')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=('dynamic', 'off'), default='dynamic')
    parser.add_argument('--mouse-look', action='store_true')
    parser.add_argument('--mouse-sensitivity', type=float, default=0.0025)
    parser.add_argument('--mouse-invert-y', action='store_true')
    parser.add_argument('--update-root', type=Path)
    parser.add_argument('--graphics-option', nargs=2, action='append', default=[], metavar=('KEY', 'VALUE'))
    parser.add_argument('--archive', type=Path, default=Path('/home/granddijay/Downloads/pokemon_violet_01008f6008c5e000_mods_.zip'))
    parser.add_argument('--root', type=Path, default=Path('/mnt/samsung/nemo-violet-fps-lab/20261022'))
    parser.add_argument('--check', action='store_true', help='Prepare and validate the selected mod without launching')
    parser.add_argument('--seconds', type=int)
    args = parser.parse_args()
    if args.seconds is not None and not 1 <= args.seconds <= 3600:
        parser.error('--seconds must be between 1 and 3600')
    if not math.isfinite(args.mouse_sensitivity) or args.mouse_sensitivity <= 0:
        parser.error('--mouse-sensitivity must be positive and finite')
    workspace = Path(__file__).resolve().parent.parent
    original = (args.update_root or Path(json.loads((workspace / 'data/configs/violet-update.json').read_text())['root'])).resolve(strict=True)
    if any(key not in GRAPHICS_KEYS for key, value in args.graphics_option):
        raise ValueError('Unsupported Violet graphics option')
    root = args.root.resolve()
    if root == original or root.is_relative_to(original) or original.is_relative_to(root):
        raise ValueError('FPS experiment must be separate from the working update')
    guard = workspace / 'scripts/run-violet-update.py'
    subprocess.run([sys.executable, str(guard), '--root', str(original), '--check'], check=True)
    root.mkdir(parents=True, exist_ok=True)
    if not (root / 'launch-manifest.json').exists():
        if (root / 'runtime').exists() or (root / 'updated').exists():
            raise ValueError('Incomplete experiment directory; refusing to overwrite it')
        shutil.copytree(original / 'updated', root / 'updated', copy_function=os.link)
        shutil.copytree(original / 'runtime', root / 'runtime')
        shutil.copy2(original / 'launch-manifest.json', root / 'launch-manifest.json')
    subprocess.run([sys.executable, str(guard), '--root', str(root), '--check'], check=True)
    expected_runtime = json.loads((original / 'launch-manifest.json').read_text())['runtime_sha256']
    actual_runtime = json.loads((root / 'launch-manifest.json').read_text())['runtime_sha256']
    if actual_runtime != expected_runtime:
        raise ValueError('FPS mods require the preserved rtld-only runtime, without main AOT')
    with (root / 'updated/exefs/main').open('rb') as stream:
        header = stream.read(0x60)
    if header[:4] != b'NSO0' or header[0x40:0x60].hex().upper() != BUILD_ID:
        raise ValueError('Supplied patch requires the verified 3.0.1/4.0.0 main Build ID')
    load = root / 'runtime/user/load/01008F6008C5E000'
    mod = load / 'Nebby-Supplied-FPS'
    if (load.is_symlink() or mod.is_symlink()
            or not load.resolve().is_relative_to(root / 'runtime/user')):
        raise ValueError('Refusing linked mod directory')
    if load.exists() and any(p.name != mod.name for p in load.iterdir()):
        raise ValueError('Other mods present in the isolated title; refusing to combine FPS patches')
    patch = None
    if args.mode != 'off':
        with zipfile.ZipFile(args.archive) as archive:
            patch = archive.read(PATCHES[args.mode])
        text = patch.decode('utf-8-sig')
        if '@nsobid-' + BUILD_ID.rstrip('0') not in text or '@flag offset_shift 0x100' not in text:
            raise ValueError('Unexpected patch identity or offset convention')
    if mod.exists():
        shutil.rmtree(mod)
    if patch is not None:
        (mod / 'exefs').mkdir(parents=True)
        (mod / 'exefs/main.pchtxt').write_bytes(patch)
    (root / 'fps-mod.json').write_text(json.dumps({
        'mode': args.mode, 'build_id': BUILD_ID,
        'patch_sha256': hashlib.sha256(patch).hexdigest() if patch else None,
        'source_member': PATCHES.get(args.mode),
    }, indent=2) + '\n')
    print(f'Violet FPS mod: {args.mode}; isolated save; original Switch graphics.', flush=True)
    if args.check:
        return
    env = {k: v for k, v in os.environ.items() if not k.startswith(('NEMO_', 'SUYU_RECOMP_'))}
    env.update(dict(args.graphics_option))
    if args.mouse_look:
        env.update(NEMO_VIOLET_CAMERA_PROBE='1', NEMO_VIOLET_CAMERA_PROBE_SET='native-mouse',
                   NEMO_MOUSE_RADIANS_PER_COUNT=str(args.mouse_sensitivity),
                   NEMO_MOUSE_INVERT_Y='1' if args.mouse_invert_y else '0',
                   NEMO_VIOLET_MOUSE_REASON3_TEST='0')
    env.update(NEMO_CPU_BACKEND='hybrid', SUYU_RECOMP_STRICT='0', NEMO_ALLOW_DEBUG_ATTACH='1')
    runtime = root / 'runtime/nemo'
    command = [str(runtime), '--launch', str(root / 'updated')]
    if args.seconds is not None:
        command += ['--seconds', str(args.seconds)]
    os.execve(runtime, command, env)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print(f'Violet FPS mod: {error}', file=sys.stderr)
        sys.exit(1)
