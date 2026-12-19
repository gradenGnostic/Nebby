#!/usr/bin/env python3
"""Import extracted lsfg-vk layers into Nebby's private data directory."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile


ROOT = Path(__file__).resolve().parents[1]
MANIFEST_DIR = Path("share/vulkan/implicit_layer.d")
LAYERS = {
    "v1": {
        "VkLayer_LS_frame_generation.json":
            ("VK_LAYER_LS_frame_generation", "liblsfg-vk.so", "DISABLE_LSFG", 2, 62),
    },
    "v2": {
        "VkLayer_LSFGVK_frame_generation.json":
            ("VK_LAYER_LSFGVK_frame_generation", "liblsfg-vk-layer.so", "DISABLE_LSFGVK", 2, 62),
        "VkLayer_LSFGVK_frame_generation.x86.json":
            ("VK_LAYER_LSFGVK_frame_generation_x86", "liblsfg-vk-layer.x86.so", "DISABLE_LSFGVK", 1, 3),
    },
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def contained_file(root, path):
    resolved = path.resolve(strict=True)
    if not resolved.is_relative_to(root) or not resolved.is_file():
        raise ValueError(f"File must be inside extracted backend: {path}")
    return resolved


def validate_library(path, elf_class, machine):
    with path.open("rb") as stream:
        header = stream.read(64)
    size = 64 if elf_class == 2 else 52
    if (len(header) < size or header[:4] != b"\x7fELF"
            or header[4:7] != bytes((elf_class, 1, 1))
            or struct.unpack_from("<HH", header, 16) != (3, machine)):
        raise ValueError(f"Expected little-endian ELF shared library (class {elf_class}, machine {machine}): {path}")


def install(source, version=None, *, data_root=None, notices=(), release=None):
    source = Path(source).resolve(strict=True)
    available = {p.name for p in (source / MANIFEST_DIR).glob("*.json")}
    detected = [key for key, layers in LAYERS.items() if available.intersection(layers)]
    if len(detected) != 1 or (version is not None and version != detected[0]):
        raise ValueError("Cannot identify one matching backend version from manifests")
    version = detected[0]
    specs = LAYERS[version]
    if not available or available - specs.keys():
        raise ValueError("Unexpected layer manifest in extracted backend")
    destination = ((Path(data_root) if data_root is not None else ROOT / "data")
                   / "graphics/lsfg-vk" / version).resolve()
    if destination.exists():
        raise ValueError(f"Destination already exists; preserve or remove it explicitly: {destination}")

    # Validate the complete input before writing anything. Never load a library.
    entries = []
    for name in sorted(available):
        layer_name, library_name, disable, elf_class, machine = specs[name]
        manifest = contained_file(source, source / MANIFEST_DIR / name)
        document = json.loads(manifest.read_text())
        layer = document.get("layer", {})
        if (not document.get("file_format_version") or layer.get("name") != layer_name
                or layer.get("type") != "GLOBAL"
                or str(layer.get("implementation_version")) != version[1:]
                or layer.get("disable_environment", {}).get(disable) != "1"):
            raise ValueError(f"Invalid layer manifest: {manifest}")
        library_path = layer.get("library_path")
        if not isinstance(library_path, str) or Path(library_path).name != library_name:
            raise ValueError(f"Unexpected library_path in {manifest}")
        # Bare sonames in v1 resolve from the extraction's lib/, never the host.
        library = (source / "lib" / library_name if library_path == library_name
                   else manifest.parent / library_path)
        library = contained_file(source, library)
        validate_library(library, elf_class, machine)
        layer["library_path"] = str(destination / "lib" / library_name)
        entries.append((name, manifest, library, document))

    notice_files = [Path(p).resolve(strict=True) for p in notices]
    notice_files += [source / name for name in ("LICENSE", "LICENSE.md", "LICENSE.txt", "NOTICE", "NOTICE.md")
                     if (source / name).is_file()]
    if len({p.name for p in notice_files}) != len(notice_files):
        raise ValueError("Duplicate notice filenames")
    for notice in notice_files:
        if not notice.is_file() or notice.suffix.lower() not in ("", ".md", ".txt"):
            raise ValueError(f"Expected a text license/notice: {notice}")

    destination.parent.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=f".{version}-", dir=destination.parent))
    try:
        receipt = {
            "schema_version": 1, "backend": "lsfg-vk", "version": version,
            "release": release, "source_directory": str(source),
            "install_directory": str(destination),
            "validation": {"manifest_and_elf_headers": "passed", "gpu": "not_performed"},
            "layers": [], "files": {},
        }
        for name, manifest, library, document in entries:
            library_rel = Path("lib") / library.name
            manifest_rel = MANIFEST_DIR / name
            (staging / library_rel).parent.mkdir(parents=True, exist_ok=True)
            (staging / manifest_rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(library, staging / library_rel)
            (staging / manifest_rel).write_text(json.dumps(document, indent=2) + "\n")
            receipt["layers"].append({
                "name": document["layer"]["name"], "manifest": str(destination / manifest_rel),
                "library": document["layer"]["library_path"],
                "disable_environment": document["layer"]["disable_environment"],
                "source_manifest_sha256": digest(manifest),
            })
        for notice in notice_files:
            (staging / "notices").mkdir(exist_ok=True)
            shutil.copyfile(notice, staging / "notices" / notice.name)
        for path in sorted(staging.rglob("*")):
            if path.is_file():
                receipt["files"][str(path.relative_to(staging))] = digest(path)
        (staging / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
        os.rename(staging, destination)
    finally:
        if staging.exists():
            shutil.rmtree(staging)
    return destination / "receipt.json"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Extracted backend prefix containing lib/ and share/")
    parser.add_argument("--version", choices=LAYERS, help="Expected major version; otherwise inferred")
    parser.add_argument("--release", help="Optional supplied release identifier (not independently verified)")
    parser.add_argument("--notice", action="append", default=[], type=Path, help="Additional text license/notice to retain")
    args = parser.parse_args()
    try:
        receipt = install(args.source, args.version, notices=args.notice, release=args.release)
    except (ValueError, OSError, TypeError, AttributeError) as error:
        parser.exit(1, f"lsfg-vk import failed: {error}\n")
    print(receipt)


if __name__ == "__main__":
    main()
