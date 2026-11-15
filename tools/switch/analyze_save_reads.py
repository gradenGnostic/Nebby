#!/usr/bin/env python3
"""Compare bounded hardware save-read hashes against a local reference save.

Read-only; neither prints save contents nor uploads them. The game's own save
validation is NOT inferred from matching read bytes.
"""
import argparse
import json
from pathlib import Path
import re

READ = re.compile(
    r'NATIVE_SAVE_READ path="([^"]+)" handle=[0-9a-f]+ offset=(\d+) '
    r'requested=(\d+) bounded=(\d+) returned=(\d+) status=(-?\d+) '
    r'dst=[0-9a-f]+ fnv=([0-9a-f]{16})')


def fnv(data):
    value = 0xcbf29ce484222325
    for byte in data:
        value = ((value ^ byte) * 0x100000001b3) & 0xffffffffffffffff
    return value


def analyze(log, reference, guest_path="savedata/0004000000175E00/main"):
    records = []
    for match in READ.finditer(log):
        path, offset, requested, bounded, returned, status, checksum = match.groups()
        if path != guest_path:
            continue
        offset, requested, bounded, returned, status = map(
            int, (offset, requested, bounded, returned, status))
        expected = reference[offset:offset + returned]
        records.append(dict(offset=offset, requested=requested, bounded=bounded,
                            returned=returned, status=status,
                            matches=(status == 0 and returned <= bounded <= requested
                                     and len(expected) == returned
                                     and fnv(expected) == int(checksum, 16))))
    if not records:
        raise ValueError("No diagnostic reads for the selected save path")
    return records


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("reference_save", type=Path)
    args = parser.parse_args()
    records = analyze(args.log.read_text(errors="replace"), args.reference_save.read_bytes())
    print(json.dumps(dict(reads=records, all_match=all(r["matches"] for r in records)), indent=2))
    return 0 if all(r["matches"] for r in records) else 1


if __name__ == "__main__":
    raise SystemExit(main())
