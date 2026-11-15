#!/usr/bin/env python3
"""Install the persistent Moon shader pack over Sphaira FTP with a backup.

The packed file is a build artifact containing every captured/compiled stage.
Run this after deploying a Moon NRO so the app always sees the full pack.
"""
import argparse
import hashlib
import io
from pathlib import Path
from ftplib import FTP

ROOT = Path(__file__).resolve().parents[2]
LOCAL = ROOT / "platform/switch/shaders/deko3d_moon_v28_69.pack"
REMOTE = "/switch/oot3dre/shadercache/deko3d.pack"


def remote_hash(ftp, path):
    h = hashlib.sha256()
    size = [0]

    def receive(chunk):
        h.update(chunk)
        size[0] += len(chunk)

    ftp.retrbinary("RETR " + path, receive, blocksize=262144)
    return size[0], h.hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host", default="192.168.1.73")
    p.add_argument("--port", type=int, default=5000)
    p.add_argument("--backup", default=REMOTE + ".previous")
    p.add_argument("--pack", type=Path, default=LOCAL)
    a = p.parse_args()
    data = a.pack.read_bytes()
    expected = (len(data), hashlib.sha256(data).hexdigest())
    ftp = FTP()
    ftp.connect(a.host, a.port, timeout=45)
    ftp.login()
    try:
        current = remote_hash(ftp, REMOTE)
        if current == expected:
            print("already installed", expected)
            return
        ftp.storbinary("STOR " + REMOTE + ".new", io.BytesIO(data), blocksize=262144)
        assert remote_hash(ftp, REMOTE + ".new") == expected, "readback mismatch"
        # Never activate if the old pack could not be safely preserved.
        backup_dir, backup_name = a.backup.rsplit('/', 1)
        if backup_name in [name.rsplit('/', 1)[-1] for name in ftp.nlst(backup_dir)]:
            raise RuntimeError("Backup already exists; choose a fresh --backup path")
        ftp.rename(REMOTE, a.backup)
        try:
            ftp.rename(REMOTE + ".new", REMOTE)
        except Exception:
            ftp.rename(a.backup, REMOTE)
            raise
        assert remote_hash(ftp, REMOTE) == expected, "activation readback mismatch"
        print("installed", expected, "backup", a.backup)
    finally:
        ftp.quit()


if __name__ == "__main__":
    main()
