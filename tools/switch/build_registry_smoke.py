#!/usr/bin/env python3
"""Build/run the static C-ABI registry against the real CTR memory service."""
from pathlib import Path
import subprocess
import sys
from build_moon import ROOT, OUT, sdk_environment, run

# The registry source is shared with the runtime adaptation.
REGISTRY = ROOT / "platform/switch/static_modules"
SMOKE = ROOT / "platform/switch/registry_smoke"


def main():
    sdk, env = sdk_environment()
    out = OUT / "registry-smoke"
    out.mkdir(parents=True, exist_ok=True)
    log = OUT / "logs/registry-smoke.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    cc = sdk / "devkitA64/bin/aarch64-none-elf-gcc"
    cxx = sdk / "devkitA64/bin/aarch64-none-elf-g++"
    flags = ["-O2", "-fPIE", "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft",
             "-D__SWITCH__", "-I" + str(sdk / "libnx/include"), "-I" + str(REGISTRY)]
    registry = out / "static_modules.o"
    run([cc, "-std=c11", "-Wall", "-Wextra", "-Werror", *flags,
         "-c", REGISTRY / "static_modules.c", "-o", registry], env, log)
    smoke = out / "smoke.o"
    run([cxx, "-std=c++20", "-Wall", "-Wextra", *flags,
         "-c", SMOKE / "smoke.cpp", "-o", smoke], env, log)
    elf = OUT / "registry-smoke.elf"
    nro = elf.with_suffix(".nro")
    run([cxx, "-specs=" + str(sdk / "libnx/switch.specs"), *flags, smoke, registry,
         str(OUT / "services/libctr_native_memory.a"),
         "-L" + str(sdk / "libnx/lib"), "-lnx", "-lm",
         "-Wl,--gc-sections", "-Wl,--undefined=__nx_heap_size", "-o", elf], env, log)
    nacp = OUT / "registry-smoke.nacp"
    run([sdk / "tools/bin/nacptool", "--create", "Nebby Registry Smoke", "Nebby", "0.1.0", nacp], env, log)
    run([sdk / "tools/bin/elf2nro", elf, nro, "--nacp=" + str(nacp)], env, log)
    run([sys.executable, ROOT / "tools/switch/validate_nro.py", nro, "--elf", elf], env, log)
    print(nro)


if __name__ == "__main__":
    main()
