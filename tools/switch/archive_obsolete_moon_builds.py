#!/usr/bin/env python3
"""Archive obsolete Moon app folders before deleting only their known files.

Never touches game/save/config/log folders. Dry-run unless --execute is supplied.
The good v29, historical v14, v32 control and active v33 are excluded.
"""
import argparse
from ftplib import FTP
import hashlib
import json
from pathlib import Path
import re


def eligible(name):
    match = re.fullmatch(r'Pokemon_Moon_Rendering_v(\d+)', name)
    return (bool(match) and int(match[1]) not in (14, 29, 32, 33)) or name in {
        'Pokemon_Moon_Performance_v30', 'Pokemon_Moon_Performance_v31'}


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1024*1024), b''):
            h.update(chunk)
    return h.hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--backup-dir', required=True, type=Path)
    p.add_argument('--execute', action='store_true')
    a = p.parse_args()
    a.backup_dir.mkdir(parents=True, exist_ok=False)
    ftp = FTP()
    ftp.connect('192.168.1.73', 5000, timeout=60)
    ftp.login()
    record = dict(authorized_scope='obsolete Moon renderer app folders only',
                  execute=a.execute, folders=[], freed_bytes=0)
    manifest = a.backup_dir/'manifest.json'

    def persist():
        manifest.write_text(json.dumps(record, indent=2)+'\n')

    try:
        names = [n.rsplit('/', 1)[-1] for n in ftp.nlst('/switch')]
        for name in sorted(n for n in names if eligible(n)):
            root = '/switch/'+name
            files = [n.rsplit('/', 1)[-1] for n in ftp.nlst(root)]
            allowed = {name+'.nro.disabled', 'README.md', 'SHA256SUMS'}
            if not files or not set(files) <= allowed:
                raise RuntimeError(f'Unexpected/active file in {root}: {files}; preserving folder')
            folder = dict(remote=root, files=[], deleted=False)
            record['folders'].append(folder)
            ftp.voidcmd('TYPE I')
            for filename in files:
                folder['files'].append(dict(name=filename, bytes=ftp.size(root+'/'+filename)))
            persist()
            print(root, sum(f['bytes'] for f in folder['files']), flush=True)
            if not a.execute:
                continue
            dest = a.backup_dir/name
            dest.mkdir()
            # Archive and verify EVERY file in this folder before any delete.
            for info in folder['files']:
                path = dest/info['name']
                h = hashlib.sha256()
                with path.open('wb') as out:
                    def receive(chunk):
                        out.write(chunk)
                        h.update(chunk)
                    ftp.retrbinary('RETR '+root+'/'+info['name'], receive, blocksize=262144)
                assert path.stat().st_size == info['bytes'] and sha(path) == h.hexdigest()
                info.update(local=str(path), sha256=h.hexdigest(), archive_verified=True)
                # Reuse matching existing local NRO evidence instead of keeping
                # another ~150 MiB duplicate. A mismatch preserves the new copy.
                existing = Path('build/switch')/info['name'].removesuffix('.disabled')
                if info['name'].endswith('.nro.disabled') and existing.is_file() and sha(existing)==h.hexdigest():
                    assert existing.stat().st_size == info['bytes']
                    info['local'] = str(existing.resolve())
                    path.unlink()
                persist()
            for info in folder['files']:
                archived = Path(info['local'])
                assert archived.is_file() and sha(archived)==info['sha256']
            for info in folder['files']:
                ftp.delete(root+'/'+info['name'])
                info['remote_deleted'] = True
                record['freed_bytes'] += info['bytes']
                persist()
            ftp.rmd(root)
            folder['deleted'] = True
            persist()
        record['final_switch_listing'] = ftp.nlst('/switch')
        record['completed'] = True
        persist()
        print('COMPLETE', record['freed_bytes'], 'bytes freed;', manifest, flush=True)
    finally:
        persist()
        ftp.quit()


if __name__ == '__main__':
    main()
