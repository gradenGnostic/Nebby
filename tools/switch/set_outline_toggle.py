#!/usr/bin/env python3
"""Read or set Moon's one-byte outline debug toggle over Sphaira FTP.

Only touches sdmc:/switch/nebby/MOON_DISABLE_OUTLINES. The running app reads it
at startup, so restart Moon after changing it. No save/game/system files.
"""
import argparse
import io
from ftplib import FTP, error_perm

PATH = "/switch/nebby/MOON_DISABLE_OUTLINES"


def connect(host, port):
    ftp = FTP()
    ftp.connect(host, port, timeout=30)
    ftp.login()
    return ftp


def read(ftp):
    data = bytearray()
    try:
        ftp.retrbinary("RETR " + PATH, data.extend)
    except error_perm as error:
        if str(error).startswith("550"):
            return None
        raise
    return bytes(data)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--host", default="192.168.1.73")
    p.add_argument("--port", type=int, default=5000)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("--get", action="store_true")
    group.add_argument("--set", choices=("0", "1"), dest="value")
    a = p.parse_args()
    ftp = connect(a.host, a.port)
    try:
        current = read(ftp)
        print("current", current)
        if a.value is None:
            return
        if current is not None and not (current.startswith(b"0") or current.startswith(b"1")):
            raise SystemExit("refusing to overwrite an unrecognized toggle file")
        payload = (a.value + "\n").encode()
        ftp.storbinary("STOR " + PATH, io.BytesIO(payload))
        check = read(ftp)
        if check != payload:
            raise SystemExit(f"readback mismatch: {check!r} != {payload!r}")
        print("set", check)
    finally:
        ftp.quit()


if __name__ == "__main__":
    main()
