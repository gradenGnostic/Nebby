#!/usr/bin/env python3
"""Cross-compile existing user-generated Moon ABI-4 C, never regenerate it.

The initial NRO is native execution bring-up, NOT a complete playable port.
It stops at unsupported runtime boundaries instead of fabricating service results.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build/switch"
DEFAULT_CODE = ROOT / "data/builds/0004000000175E00/recomp/35dcbae1554b911e0402c196fbce12f2f394075f01ee5c1bc3d24fdcca1ecb0f/code"


def sdk_environment():
    sdk = Path(os.environ.get("DEVKITPRO", OUT / "sdk/opt/devkitpro")).resolve()
    if not (sdk / "devkitA64/bin/aarch64-none-elf-gcc").is_file():
        raise RuntimeError("Missing devkitA64; run python3 tools/switch/bootstrap_toolchain.py")
    # GCC specs and upstream Makefiles split DEVKITPRO on whitespace.
    link = Path("/tmp/opencode/nebby-devkitpro")
    if (link.exists() or link.is_symlink()) and link.resolve() != sdk:
        raise RuntimeError(f"{link} points at another SDK; will not overwrite it")
    if not link.exists():
        link.symlink_to(sdk, target_is_directory=True)
    env = dict(os.environ, DEVKITPRO=str(link), DEVKITA64=str(link / "devkitA64"))
    env["PATH"] = str(link / "tools/bin") + os.pathsep + env["PATH"]
    return link, env


def run(args, env, log):
    result = subprocess.run([str(x) for x in args], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    with log.open("ab") as f:
        f.write(("\n$ " + " ".join(map(str, args)) + "\n").encode())
        f.write(result.stdout)
    if result.returncode:
        sys.stderr.buffer.write(result.stdout[-12000:])
        raise RuntimeError(f"Command failed ({result.returncode}); see {log}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--code-dir", type=Path, default=Path(os.environ.get("CODE_DIR", DEFAULT_CODE)))
    p.add_argument("--jobs", type=int, default=2, choices=(1, 2))
    p.add_argument("--compile-only", action="store_true")
    p.add_argument("--archive", help="Archive filename under build/switch (default librecomp_moon_switch.a)")
    p.add_argument("--optimization", default="0", choices=("0", "1", "2"),
                   help="Bring-up defaults to O0 for fast cross-builds; use O2 for performance testing")
    a = p.parse_args()
    code = a.code_dir.resolve()
    sources = sorted(code.glob("code[0-9]*.c")) + [code / "entries.c", code / "hand/native_input.c"]
    if not sources or not all(s.is_file() for s in sources) or not (code / "recomp.h").is_file():
        p.error(f"Complete local generated Moon code missing: {code}")
    sdk, env = sdk_environment()
    cc = sdk / "devkitA64/bin/aarch64-none-elf-gcc"
    ar = sdk / "devkitA64/bin/aarch64-none-elf-ar"
    objects = OUT / f"moon-objects-O{a.optimization}"
    logs = OUT / "logs"
    objects.mkdir(parents=True, exist_ok=True)
    logs.mkdir(parents=True, exist_ok=True)
    flags = [f"-O{a.optimization}", "-ffp-contract=off", "-fno-math-errno", "-ffunction-sections",
             "-fdata-sections", "-fPIE", "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft",
             "-D__SWITCH__", "-std=gnu11", "-I" + str(code)]
    headers_hash = hashlib.sha256()
    for h in sorted(code.glob("*.h")):
        headers_hash.update(h.read_bytes())
    contract = headers_hash.hexdigest() + str(flags) + subprocess.check_output([cc, "--version"]).decode()

    def compile_one(src):
        obj = objects / (src.stem + ".o")
        stamp = obj.with_suffix(".sha256")
        digest = hashlib.sha256(src.read_bytes() + contract.encode()).hexdigest()
        if not obj.exists() or not stamp.exists() or stamp.read_text() != digest:
            print(f"Compile {src.name}", flush=True)
            run([cc, *flags, "-c", src, "-o", obj], env, logs / ("compile-" + src.stem + ".log"))
            stamp.write_text(digest)
        return obj

    print(f"Existing generated sources: {len(sources)}; ARM64/newlib, {a.jobs} compiler workers", flush=True)
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        objs = list(pool.map(compile_one, sources))
    archive = OUT / (a.archive or "librecomp_moon_switch.a")
    # Recreate only our own archive, never touch desktop/Android outputs.
    archive.unlink(missing_ok=True)
    run([ar, "rcs", archive, *objs], env, logs / "moon-archive.log")
    (OUT / "moon-build-manifest.json").write_text(json.dumps(dict(
        generated_code_directory=str(code), target="aarch64-none-elf", abi=4,
        source_count=len(sources), compiler=subprocess.check_output([cc, "--version"]).decode(),
        flags=flags, generated_headers_sha256=headers_hash.hexdigest(),
        sources={str(src.relative_to(code)): hashlib.sha256(src.read_bytes()).hexdigest() for src in sources},
        archive_sha256=hashlib.file_digest(archive.open("rb"), "sha256").hexdigest(),
        scope="Native execution bring-up, not a completed game runtime"), indent=2))
    print(f"Native ARM64 generated archive: {archive} ({archive.stat().st_size} bytes)", flush=True)
    if a.compile_only:
        return
    main_src = ROOT / "platform/switch/moon/main.c"
    if not main_src.is_file():
        raise RuntimeError("Moon platform composition source missing; not emitting a placeholder NRO")
    platform_objs = []
    for src in [main_src, main_src.with_name("input.c")]:
        obj = OUT / ("moon-" + src.stem + ".o")
        run([cc, *flags, "-Wall", "-Wextra", "-I" + str(sdk / "libnx/include"),
             "-c", src, "-o", obj], env, logs / "moon-build.log")
        platform_objs.append(obj)
    elf = OUT / "pokemon_moon_diagnostic.elf"
    run([cc, "-specs=" + str(sdk / "libnx/switch.specs"), "-march=armv8-a+crc+crypto", "-mtp=soft", "-fPIE",
         *platform_objs, archive, "-L" + str(sdk / "libnx/lib"), "-lnx", "-lm",
         "-Wl,-Map," + str(OUT / "pokemon_moon_diagnostic.map"), "-o", elf], env, logs / "moon-build.log")
    nacp = OUT / "pokemon_moon_diagnostic.nacp"
    run([sdk / "tools/bin/nacptool", "--create", "Nebby Moon - Runtime Bring-up", "Nebby", "0.1.0", nacp], env, logs / "moon-build.log")
    nro = OUT / "pokemon_moon_diagnostic.nro"
    run([sdk / "tools/bin/elf2nro", elf, nro, "--nacp=" + str(nacp)], env, logs / "moon-build.log")
    run([sys.executable, ROOT / "tools/switch/validate_nro.py", nro, "--elf", elf], env, logs / "moon-validation.log")
    print(f"Produced {nro}; execution bring-up only, not game rendering")


if __name__ == "__main__":
    main()
