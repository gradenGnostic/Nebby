#!/usr/bin/env python3
"""Launch the locally prepared Violet update without replacing the base install."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import sys

GRAPHICS_KEYS = {'NEMO_RENDER_PERCENT', 'NEMO_TEXTURE_MIP_BIAS', 'NEMO_SCALING_FILTER',
                 'NEMO_ANTIALIASING', 'NEMO_ANISOTROPY', 'NEMO_VSYNC', 'NEMO_SHADER_CACHE'}


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--verify-resources', action='store_true')
    parser.add_argument('--trace-platform', action='store_true')
    parser.add_argument('--static-manifest', type=Path,
                        help='Load an already compiled, matching no-JIT CPU bundle')
    parser.add_argument('--gpu-counters', action='store_true',
                        help='Enable actual draw/submission counters for verification')
    parser.add_argument('--static-slice-blocks', type=int, choices=(1,16,32,64,128), default=32,
                        help='Bound native dispatch slices; experimental larger slices require a matching bundle')
    parser.add_argument('--graphics-option', nargs=2, action='append', default=[])
    parser.add_argument('--mouse-look', action='store_true')
    parser.add_argument('--mouse-sensitivity', type=float, default=0.0025)
    parser.add_argument('--mouse-invert-y', action='store_true')
    parser.add_argument('--seconds', type=int)
    args = parser.parse_args()
    if args.static_slice_blocks!=32 and not args.static_manifest:
        parser.error('--static-slice-blocks requires a precompiled static manifest')
    if args.seconds is not None and not 1 <= args.seconds <= 3600:
        parser.error('--seconds must be between 1 and 3600')
    if any(key not in GRAPHICS_KEYS for key, value in args.graphics_option):
        parser.error('Unsupported Violet graphics option')
    if not math.isfinite(args.mouse_sensitivity) or args.mouse_sensitivity <= 0:
        parser.error('--mouse-sensitivity must be positive and finite')
    workspace = Path(__file__).resolve().parent.parent
    root = args.root
    if root is None:
        config = json.loads((workspace / 'data/configs/violet-update.json').read_text())
        root = Path(config['root'])
    root = root.resolve(strict=True)
    manifest = json.loads((root / 'launch-manifest.json').read_text())
    if manifest['title_id'] != '01008F6008C5E000' or manifest['version'] != '4.0.0':
        raise ValueError('Expected the prepared Violet 4.0.0 manifest')
    runtime = root / 'runtime/nemo'
    user = root / 'runtime/user'
    if (not runtime.is_file() or runtime.is_symlink() or not user.is_dir()
            or user.is_symlink() or not runtime.resolve().is_relative_to(root)
            or not user.resolve().is_relative_to(root)):
        raise ValueError('Separate update runtime and copied user directory required')
    if digest(runtime) != manifest['runtime_sha256']:
        raise ValueError('Update runtime changed; refusing an incompatible compiled image')
    files = dict(manifest['code_files'])
    if args.verify_resources:
        files.update(manifest['resource_files'])
    for relative, expected in files.items():
        path = root / 'updated' / relative
        if not path.resolve(strict=True).is_relative_to(root / 'updated'):
            raise ValueError('Input escapes the prepared update directory')
        if digest(path) != expected:
            raise ValueError(f'Prepared input changed: {relative}; rebuild before launching')
    control = (root / 'updated/exefs/control.nacp').read_bytes()
    if len(control) != 0x4000 or control[0x3060:0x3070].split(b'\0')[0] != b'4.0.0':
        raise ValueError('Missing or incompatible update control metadata')
    static_library = None
    if args.static_manifest:
        from nemo_static_title import validate
        static_library = validate(args.static_manifest, root / 'updated/exefs')
        static_metadata=json.loads(args.static_manifest.read_text())
        optimization=static_metadata.get('optimization',{})
        if not isinstance(optimization,dict) or type(optimization.get('max_slice_blocks',32)) is not int:
            raise ValueError('Malformed static slice capability')
        if args.static_slice_blocks>optimization.get('max_slice_blocks',32):
            raise ValueError('Static bundle does not support the requested slice bound; rebuild it offline')
        # Runtime patches would invalidate precompiled instructions. Keep the
        # normal modded/hybrid profile separate instead of ignoring a mismatch.
        mods = user / 'load/01008F6008C5E000'
        if mods.exists() and any(mods.iterdir()):
            raise ValueError('Static profile contains runtime mods; use a clean copied profile')
    print('Violet 4.0.0: verified update code; standard Switch profile.', flush=True)
    if static_library:
        print('CPU: precompiled static bundle; runtime compilation and JIT disabled.', flush=True)
    if args.check:
        return
    # Never inherit a base-title Wonder bundle, address patch, or CPU experiment.
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(('NEMO_', 'SUYU_RECOMP_'))}
    env.update(NEMO_CPU_BACKEND='hybrid', SUYU_RECOMP_STRICT='0')
    env.update(dict(args.graphics_option))
    if args.gpu_counters:
        env['NEMO_GPU_COUNTERS'] = '1'
    if args.mouse_look:
        env.update(NEMO_VIOLET_CAMERA_PROBE='1', NEMO_VIOLET_CAMERA_PROBE_SET='native-mouse',
                   NEMO_MOUSE_RADIANS_PER_COUNT=str(args.mouse_sensitivity),
                   NEMO_MOUSE_INVERT_Y='1' if args.mouse_invert_y else '0',
                   NEMO_VIOLET_MOUSE_REASON3_TEST='0')
    if static_library:
        env.update(NEMO_CPU_BACKEND='wonder-static', SUYU_RECOMP_STRICT='1',
                   NEMO_WONDER_BUNDLE=str(static_library),
                   NEMO_WONDER_SLICE_BLOCKS=str(args.static_slice_blocks),
                   SUYU_RECOMP_CHAIN_BUDGET=str(args.static_slice_blocks))
    if args.trace_platform:
        env['NEMO_TRACE_PLATFORM'] = '1'
    command = [str(runtime), '--launch', str(root / 'updated')]
    if static_library:
        command.append('--strict')
    if args.seconds:
        command += ['--seconds', str(args.seconds)]
    os.execve(runtime, command, env)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        print(f'Violet update: {error}', file=sys.stderr)
        sys.exit(1)
