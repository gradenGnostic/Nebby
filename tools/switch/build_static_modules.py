#!/usr/bin/env python3
"""Build/test a strict static C-ABI module registry, not service placeholders."""
from build_moon import ROOT, OUT, sdk_environment, run
import os


def main():
    sdk, env = sdk_environment()
    src = ROOT / "platform/switch/static_modules"
    dst = OUT / "static-modules"
    dst.mkdir(parents=True, exist_ok=True)
    log = OUT / "logs/static-modules-build.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    test = dst / "host-test"
    run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror", "-O2",
         src / "static_modules.c", src / "test.c", "-o", test], env, log)
    run([test], env, log)
    obj = dst / "static_modules.o"
    run([sdk / "devkitA64/bin/aarch64-none-elf-gcc", "-std=c11", "-Wall", "-Wextra", "-Werror",
         "-O2", "-fPIE", "-mtp=soft", "-D__SWITCH__", "-c", src / "static_modules.c", "-o", obj], env, log)
    run([sdk / "devkitA64/bin/aarch64-none-elf-ar", "rcs", dst / "libdl.a", obj], env, log)
    print(f"Host registry tests passed; Switch static loader ABI: {dst / 'libdl.a'}")


if __name__ == "__main__":
    main()
