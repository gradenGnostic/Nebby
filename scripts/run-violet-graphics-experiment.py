#!/usr/bin/env python3
"""Run the isolated, version-guarded original-Switch resolution experiment."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path)
    parser.add_argument('--mode', choices=('trace', 'supersample-125'), default='trace')
    parser.add_argument('--seconds', type=int, default=600)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    if not 1 <= args.seconds <= 3600:
        parser.error('--seconds must be between 1 and 3600')
    workspace = Path(__file__).resolve().parent.parent
    root = args.root
    if root is None:
        root = Path(json.loads((workspace / 'data/configs/violet-graphics-experiment.json').read_text())['root'])
    root = root.resolve(strict=True)
    # Reuse every existing identity/isolation guard, without changing that launcher.
    subprocess.run([sys.executable, str(workspace / 'scripts/run-violet-update.py'),
                    '--root', str(root), '--check'], check=True)
    if args.check:
        return
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('NEMO_', 'SUYU_RECOMP_'))}
    env.update(NEMO_CPU_BACKEND='hybrid', SUYU_RECOMP_STRICT='0',
               NEMO_VIOLET_GRAPHICS_EXPERIMENT='trace' if args.mode == 'supersample-125' else args.mode)
    if args.mode == 'supersample-125':
        env['NEMO_RENDER_PERCENT'] = '125'
    runtime = root / 'runtime/nemo'
    print(f'Violet resolution experiment: {args.mode}; native Switch 2 unverified.', flush=True)
    os.execve(runtime, [str(runtime), '--launch', str(root / 'updated'),
                       '--seconds', str(args.seconds)], env)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        print(f'Violet graphics experiment: {error}', file=sys.stderr)
        sys.exit(1)
