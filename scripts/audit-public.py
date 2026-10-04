#!/usr/bin/env python3
"""Read-only tracked-source release gate; never scans private user data."""
import pathlib, re, subprocess, sys
root=pathlib.Path(__file__).resolve().parent.parent
tracked=subprocess.check_output(["git","-C",str(root),"ls-files","-z"]).decode().split("\0")
problems=[]
for name in filter(None,tracked):
    path=root/name
    if path.suffix.lower() in {".cxi",".3ds",".cci",".cia",".zip",".keys",".a",".so"}:
        problems.append(f"Forbidden public artifact: {name}")
    if path.is_file() and path.stat().st_size<2_000_000:
        text=path.read_bytes().decode("utf-8",errors="ignore")
        if re.search(r"/home/[A-Za-z0-9_.-]+/",text):
            problems.append(f"Developer absolute path: {name}")
for name in ("README.md","LICENSE","THIRD_PARTY_NOTICES.md","assets/ATTRIBUTION.md"):
    if not(root/name).is_file():problems.append(f"Missing release document: {name}")
if "assets/nebby.png" in tracked or "assets/nebby-original.jpg" in tracked:
    problems.append("Legacy branding rights unresolved: verify permission or replace assets before public release")
for problem in problems:print(problem)
print(f"PUBLIC_AUDIT errors={len(problems)}")
sys.exit(bool(problems))
