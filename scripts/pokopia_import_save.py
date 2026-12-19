#!/usr/bin/env python3
"""Copy an unpacked Pokopia emulator save into a NEW standalone runtime profile.

The source is never modified. Runtime transaction scratch and existing profiles
are deliberately not imported. Game-derived save bytes stay outside the repo.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct


def import_save(source: Path, account: Path, destination: Path) -> dict[str, str]:
    source, destination = source.resolve(), destination.resolve()
    if source == destination or source in destination.parents:
        raise ValueError('Destination profile must be outside the source save')
    uid_bytes = account.read_bytes()
    if len(uid_bytes) != 16:
        raise ValueError('account.uid must contain exactly 16 bytes')
    required = ('G00/CMNDAT.BIN', 'G00/SCSHDAT.BIN', 'G00/STGDAT01.BIN', 'S00/SYDAT.BIN')
    for name in required:
        if not (source / name).is_file() or not (source / name).stat().st_size:
            raise ValueError(f'Not a complete gameplay save: missing {name}')
    if any(p.is_symlink() for name in ('G00', 'S00') for p in [source / name, *(source / name).rglob('*')]):
        raise ValueError('Save symlinks are not supported')
    lo, hi = struct.unpack('<QQ', uid_bytes)
    uid = f'{hi:016x}{lo:016x}'
    # Fail rather than merging with old save-tx recovery state or a newer save.
    destination.mkdir(parents=True, exist_ok=False)
    try:
        (destination / 'account.uid').write_bytes(uid_bytes)
        target = destination / 'save' / uid
        target.mkdir(parents=True)
        hashes = {}
        for name in ('G00', 'S00'):
            shutil.copytree(source / name, target / name)
        for original in sorted(source.rglob('*')):
            rel = original.relative_to(source)
            if rel.parts[0] not in ('G00', 'S00') or not original.is_file():
                continue
            digest = hashlib.sha256(original.read_bytes()).hexdigest()
            if hashlib.sha256((target / rel).read_bytes()).hexdigest() != digest:
                raise OSError(f'Copy verification failed: {rel}')
            hashes[str(rel)] = digest
        return hashes
    except BaseException:
        shutil.rmtree(destination)
        raise


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--account', required=True, type=Path)
    parser.add_argument('--destination', required=True, type=Path)
    args = parser.parse_args()
    for name, digest in import_save(args.source, args.account, args.destination).items():
        print(digest, name)
