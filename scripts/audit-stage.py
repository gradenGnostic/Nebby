#!/usr/bin/env python3
"""Read-only public-package gate. User-generated game executables stay private."""
import pathlib, subprocess, sys

root=pathlib.Path(sys.argv[1]).resolve()
errors=[]
for path in root.rglob("*"):
    if not path.is_file():continue
    relative=path.relative_to(root)
    if path.suffix.lower() in {".3ds",".cxi",".cci",".cia",".cro",".crs"}:
        errors.append(f"Retail container/module: {relative}")
    if "source_imports" in relative.parts or "source_overlays" in relative.parts:
        errors.append(f"Unrelated reconstructed game source: {relative}")
    with path.open("rb") as stream:
        elf=stream.read(4)==b"\x7fELF"
    if elf:
        symbols=subprocess.run(["nm","--defined-only",str(path)],capture_output=True,text=True)
        if any(line.split()[-1:] in (["recomp_entries"],["recomp_entry_count"]) for line in symbols.stdout.splitlines()):
            errors.append(f"Translated retail game executable/library: {relative}")
for error in errors:print(f"FAIL {error}")
print(f"STAGE_AUDIT errors={len(errors)}")
sys.exit(bool(errors))
