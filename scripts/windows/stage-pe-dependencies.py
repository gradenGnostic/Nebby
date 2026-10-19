#!/usr/bin/env python3
"""Stage PE binaries and their non-system DLL closure for a private Windows test.

Does not package game dumps, generated code, saves, or compiler toolchains.
Keep the SDK's package licenses alongside any subsequently distributed bundle.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess

SYSTEM_DLLS = set("""advapi32 avrt bcrypt bcryptprimitives cfgmgr32 comctl32 comdlg32
crypt32 cryptbase cryptsp dbghelp dnsapi dwmapi dxgi gdi32 hid imm32 iphlpapi
kernel32 kernelbase mpr msimg32 msvcrt ncrypt netapi32 normaliz ntdll ole32
oleaut32 opengl32 powrprof propsys psapi rpcrt4 secur32 setupapi shell32 shlwapi
ucrtbase user32 userenv usp10 uxtheme version winhttp wininet winmm winspool
wintrust ws2_32 wtsapi32 d3d11 d3d12 d3dcompiler_47 dinput8 dsound xinput1_4
""".split())


def is_system(name):
    name = name.lower()
    return (name.startswith(("api-ms-win-", "ext-ms-win-")) or
            name.removesuffix(".dll") in SYSTEM_DLLS)


def imports(binary, objdump):
    result = subprocess.run([str(objdump), "-p", str(binary)], check=True,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            text=True)
    return re.findall(r"DLL Name:\s*(\S+)", result.stdout)


def resolve(binaries, search, objdump):
    # Explicit SDK paths take priority over stale DLL copies beside old builds.
    directories = list(dict.fromkeys(search + [p.parent for p in binaries]))
    available = {}
    for directory in directories:
        for path in directory.glob("*"):
            if path.is_file() and path.suffix.lower() == ".dll":
                available.setdefault(path.name.lower(), path)
    selected = {p.name.lower(): p for p in binaries}
    if len(selected) != len(binaries):
        raise RuntimeError("Root PE binaries have conflicting case-insensitive filenames")
    pending = list(binaries)
    while pending:
        binary = pending.pop()
        for name in imports(binary, objdump):
            key = name.lower()
            if key in selected or is_system(name):
                continue
            dependency = available.get(key)
            if dependency is None:
                raise RuntimeError(f"{binary.name}: unresolved dependency {name}")
            selected[key] = dependency
            pending.append(dependency)
    return selected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--objdump", type=Path, required=True)
    parser.add_argument("--search", type=Path, action="append", default=[])
    parser.add_argument("--destination", type=Path, required=True)
    parser.add_argument("binaries", type=Path, nargs="+")
    args = parser.parse_args()
    if args.destination.exists():
        parser.error("destination must be new; existing bundles are preserved")
    for path in args.binaries:
        if not path.is_file() or path.suffix.lower() not in (".exe", ".dll"):
            parser.error(f"not an existing PE binary: {path}")
    selected = resolve(args.binaries, args.search, args.objdump)
    args.destination.mkdir(parents=True)
    for path in selected.values():
        shutil.copy2(path, args.destination / path.name)
    (args.destination / "dll-sources.json").write_text(json.dumps(
        {path.name: str(path.resolve()) for path in selected.values()}, indent=2) + "\n")
    print(f"PE dependency closure staged: {len(selected)} files")


if __name__ == "__main__":
    main()
