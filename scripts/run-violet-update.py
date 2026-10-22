#!/usr/bin/env python3
"""Launch the locally prepared Violet update without replacing the base install."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import sys


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--verify-resources', action='store_true')
    parser.add_argument('--trace-platform', action='store_true')
    parser.add_argument('--seconds', type=int)
    args = parser.parse_args()
    if args.seconds is not None and not 1 <= args.seconds <= 3600:
        parser.error('--seconds must be between 1 and 3600')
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
    print('Violet 4.0.0: verified update code; standard Switch profile.', flush=True)
    if args.check:
        return
    # Never inherit a base-title Wonder bundle, address patch, or CPU experiment.
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(('NEMO_', 'SUYU_RECOMP_'))}
    env.update(NEMO_CPU_BACKEND='hybrid', SUYU_RECOMP_STRICT='0')
    if args.trace_platform:
        env['NEMO_TRACE_PLATFORM'] = '1'
    command = [str(runtime), '--launch', str(root / 'updated')]
    if args.seconds:
        command += ['--seconds', str(args.seconds)]
    os.execve(runtime, command, env)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        print(f'Violet update: {error}', file=sys.stderr)
        sys.exit(1)
