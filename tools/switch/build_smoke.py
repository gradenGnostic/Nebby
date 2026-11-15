#!/usr/bin/env python3
"""Build a minimal no-assets libnx NRO to isolate emulator loader failures."""
import sys
from build_moon import ROOT, OUT, sdk_environment, run


def main():
    sdk, env = sdk_environment()
    log = OUT / "logs/smoke-build.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    cc = sdk / "devkitA64/bin/aarch64-none-elf-gcc"
    elf = OUT / "nebby_libnx_smoke.elf"
    nro = elf.with_suffix(".nro")
    run([cc, "-O2", "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft", "-fPIE",
         "-D__SWITCH__", "-I" + str(sdk / "libnx/include"),
         "-specs=" + str(sdk / "libnx/switch.specs"), ROOT / "platform/switch/smoke/main.c",
         "-L" + str(sdk / "libnx/lib"), "-lnx", "-o", elf], env, log)
    nacp = elf.with_suffix(".nacp")
    run([sdk / "tools/bin/nacptool", "--create", "Nebby libnx Smoke", "Nebby", "0.1.0", nacp], env, log)
    run([sdk / "tools/bin/elf2nro", elf, nro, "--nacp=" + str(nacp)], env, log)
    run([sys.executable, ROOT / "tools/switch/validate_nro.py", nro, "--elf", elf], env, log)
    print(nro)


if __name__ == "__main__":
    main()
