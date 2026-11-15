#!/usr/bin/env python3
"""Extract the official devkitPro toolchain without root or a Docker daemon.

Pinned linux/amd64 image; verifies every blob against its OCI SHA-256 digest.
Only opt/devkitpro is extracted, never system files. No Nintendo SDK is used.
"""
import argparse
import hashlib
import json
from pathlib import Path
import tarfile
import urllib.request

IMAGE = "devkitpro/devkita64"
MANIFEST = "sha256:82575ea78651b530b2e232bb3799cfd1fe331514e053d5f724bb4b28191fb79d"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path,
                        default=Path(__file__).resolve().parents[2] / "build/switch/sdk")
    args = parser.parse_args()
    root = args.directory.resolve()
    root.mkdir(parents=True, exist_ok=True)
    token = json.load(urllib.request.urlopen(
        f"https://auth.docker.io/token?service=registry.docker.io&scope=repository:{IMAGE}:pull"))["token"]

    def request(path):
        return urllib.request.Request(f"https://registry-1.docker.io/v2/{IMAGE}/{path}",
            headers={"Authorization": "Bearer " + token,
                     "Accept": "application/vnd.oci.image.manifest.v1+json"})

    raw = urllib.request.urlopen(request("manifests/" + MANIFEST)).read()
    assert hashlib.sha256(raw).hexdigest() == MANIFEST.split(":")[1]
    manifest = json.loads(raw)
    (root / "image-manifest.json").write_bytes(raw)
    # Base OS and apt layer contain no devkitPro files. Retain setup + SDK layers.
    for layer in manifest["layers"][2:]:
        digest = layer["digest"].split(":")[1]
        archive = root / (digest + ".tar.gz")
        if not archive.exists():
            print(f"Downloading official toolchain layer ({layer['size']} bytes)", flush=True)
            with urllib.request.urlopen(request("blobs/" + layer["digest"])) as src, archive.open("wb") as dst:
                while data := src.read(1024 * 1024):
                    dst.write(data)
        with archive.open("rb") as f:
            actual = hashlib.file_digest(f, "sha256").hexdigest()
        if actual != digest:
            raise RuntimeError(f"Blob checksum mismatch: {archive}; remove and retry")
        with tarfile.open(archive) as tar:
            members = [m for m in tar if m.name.startswith("opt/devkitpro/")]
            tar.extractall(root, members=members, filter="tar")
        archive.unlink()
    print(root / "opt/devkitpro")


if __name__ == "__main__":
    main()
