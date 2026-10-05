#!/usr/bin/env python3
"""Read-only public-package gate. User-generated game executables stay private."""
import pathlib, subprocess, sys, tomllib

root=pathlib.Path(sys.argv[1]).resolve()
errors=[]
for path in root.rglob("*"):
    if not path.is_file():continue
    relative=path.relative_to(root)
    if path.name == "Cargo.toml":
        manifest = tomllib.loads(path.read_text())
        build = manifest.get("package", {}).get("build")
        if isinstance(build, str) and not (path.parent / build).is_file():
            errors.append(f"Missing declared Cargo build source: {relative.parent / build}")
    if any(part.endswith("-target") or part in {"savedata", "saves", "profiles", "cache", "logs", "target", "source_imports", "source_overlays"} for part in relative.parts):
        errors.append(f"Private data or build cache: {relative}")
    if path.name in {"main", "librecomp.a", "nebby-recomp.json", "library.json"} or path.suffix.lower() in {".keys", ".env"}:
        errors.append(f"Private game/save/config artifact: {relative}")
    if path.suffix.lower() in {".3ds",".cxi",".cci",".cia",".cro",".crs"}:
        errors.append(f"Retail container/module: {relative}")
    if "source_imports" in relative.parts or "source_overlays" in relative.parts:
        errors.append(f"Unrelated reconstructed game source: {relative}")
    with path.open("rb") as stream:
        elf=stream.read(4)==b"\x7fELF"
    if elf or path.suffix.lower() == ".a":
        symbols=subprocess.run(["nm","--defined-only",str(path)],capture_output=True,text=True)
        if any(line.split()[-1:] in (["recomp_entries"],["recomp_entry_count"]) for line in symbols.stdout.splitlines()):
            errors.append(f"Translated retail game executable/library: {relative}")
for error in errors:print(f"FAIL {error}")
print(f"STAGE_AUDIT errors={len(errors)}")
sys.exit(bool(errors))
