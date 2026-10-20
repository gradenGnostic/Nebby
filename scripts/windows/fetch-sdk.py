#!/usr/bin/env python3
"""Pinned, checksum-verified MSYS2 DLL/header SDK for Linux cross-builds.

Only developer build artifacts are extracted under ignored data/windows-port.
Package license directories are retained. No game content is involved.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import subprocess
import tarfile
import urllib.request

BASE = "https://repo.msys2.org/mingw/mingw64/"
ROOT = Path(__file__).resolve().parents[2] / "data/windows-port"
CACHE = ROOT / "sdk-cache"
DEST = ROOT / "sdk"
ROOTS = ["SDL2", "glew", "libzip", "zlib", "bzip2", "tinyxml2", "spdlog",
         "fmt", "nlohmann-json", "shaderc", "vulkan-loader", "vulkan-headers"]


def unpack(path):
    decoded = subprocess.run(["zstd", "-dc", str(path)], check=True,
                             stdout=subprocess.PIPE).stdout
    return tarfile.open(fileobj=io.BytesIO(decoded), mode="r:")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-tools", action="store_true",
                        help="also stage Windows-native GCC/CMake/Ninja/pkgconf/Python")
    parser.add_argument("--destination", type=Path, default=DEST,
                        help="isolated SDK extraction directory")
    parser.add_argument("--lock-file", type=Path, default=CACHE / "sdk-lock.json")
    options = parser.parse_args()
    CACHE.mkdir(parents=True, exist_ok=True)
    destination = options.destination
    destination.mkdir(parents=True, exist_ok=True)
    database = CACHE / "mingw64.db"
    if not database.exists():
        urllib.request.urlretrieve(BASE + database.name, database)
    packages, providers = {}, {}
    with unpack(database) as archive:
        for member in archive:
            if not member.name.endswith("/desc"):
                continue
            text = archive.extractfile(member).read().decode()
            fields = {}
            for block in text.strip().split("\n\n"):
                lines = block.splitlines()
                fields[lines[0].strip("%")] = lines[1:]
            name = fields["NAME"][0]
            packages[name.lower()] = fields
            for provided in fields.get("PROVIDES", []):
                providers.setdefault(re.split(r"[<>=]", provided)[0].lower(), name.lower())
    selected = {}

    def select(request):
        key = re.split(r"[<>=]", request)[0].lower()
        if key not in packages:
            key = providers.get(key, key)
        if key in selected:
            return
        if key not in packages:
            raise RuntimeError(f"Unresolved SDK dependency: {request}")
        record = packages[key]
        selected[key] = record
        for dependency in record.get("DEPENDS", []):
            select(dependency)

    roots = ROOTS + (["gcc", "cmake", "ninja", "pkgconf", "python"] if options.build_tools else [])
    for name in roots:
        select("mingw-w64-x86_64-" + name)
    lock = [{key: record[key] for key in ("NAME", "VERSION", "FILENAME", "SHA256SUM")}
            for _, record in sorted(selected.items())]
    options.lock_file.parent.mkdir(parents=True, exist_ok=True)
    options.lock_file.write_text(json.dumps(lock, indent=2) + "\n")
    for record in lock:
        name = record["FILENAME"][0]
        path = CACHE / name
        if not path.exists():
            urllib.request.urlretrieve(BASE + name, path)
        if hashlib.sha256(path.read_bytes()).hexdigest() != record["SHA256SUM"][0]:
            raise RuntimeError(f"SDK checksum mismatch: {name}")
        print(name, flush=True)
        with unpack(path) as archive:
            members = [m for m in archive if m.name.startswith("mingw64/")]
            archive.extractall(destination, members=members, filter="data")
    print(f"SDK ready: {len(lock)} packages; licenses retained under {destination}")


if __name__ == "__main__":
    main()
