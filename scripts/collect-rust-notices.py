#!/usr/bin/env python3
"""Collect Cargo dependency notices without exposing developer source paths.

Run once with all shipped Rust product manifests. Missing notices stay explicit;
this inventory is not a substitute for GPL corresponding-source requirements.
"""
import argparse
import json
import pathlib
import shutil
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("stage", type=pathlib.Path)
parser.add_argument("manifests", nargs="+", type=pathlib.Path)
args = parser.parse_args()
output = args.stage.resolve() / "licenses" / "rust-dependencies"
output.mkdir(parents=True, exist_ok=True)
packages = {}
failed = []
for manifest in args.manifests:
    command = ["cargo", "metadata", "--offline", "--filter-platform", "x86_64-unknown-linux-gnu", "--format-version", "1", "--manifest-path", str(manifest.resolve())]
    result = subprocess.run(command, capture_output=True, text=True)
    if result.returncode:
        failed.append(manifest.parent.name)
        print(f"REVIEW metadata unavailable: {manifest.parent.name}; {result.stderr.splitlines()[0] if result.stderr else 'Cargo failed'}")
        continue
    metadata = json.loads(result.stdout)
    for package in metadata["packages"]:
        packages[(package["name"], package["version"])] = package
records = []
for (name, version), package in sorted(packages.items()):
    root = pathlib.Path(package["manifest_path"]).parent
    notices = []
    for path in root.iterdir():
        if path.is_file() and path.name.upper().startswith(("LICENSE", "COPYING", "NOTICE", "COPYRIGHT")):
            notices.append(path)
    if package.get("license_file"):
        path = root / package["license_file"]
        if path.is_file() and path not in notices:
            notices.append(path)
    target = output / f"{name}-{version}"
    target.mkdir(exist_ok=True)
    for path in notices:
        shutil.copy2(path, target / path.name)
    records.append({"name": name, "version": version, "license": package.get("license"), "notices": [path.name for path in notices], "source_kind": "registry" if package.get("source", "") and package["source"].startswith("registry+") else "git-or-local"})
(output / "inventory.json").write_text(json.dumps(records, indent=2) + "\n")
missing = [f"{record['name']} {record['version']}" for record in records if not record["notices"]]
print(f"RUST_NOTICE_AUDIT packages={len(records)} missing={len(missing)} unresolved_manifests={len(failed)}")
for name in missing:
    print(f"REVIEW {name}")
raise SystemExit(bool(missing or failed))
