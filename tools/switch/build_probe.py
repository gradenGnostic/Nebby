#!/usr/bin/env python3
"""Build the libnx/deko3d diagnostic separately from the Moon NRO."""
from pathlib import Path
import shutil
import sys
from build_moon import ROOT, OUT, sdk_environment, run


def main():
    sdk, env = sdk_environment()
    dst = OUT / "probe"
    dst.mkdir(parents=True, exist_ok=True)
    src = ROOT / "platform/switch/probe"
    shutil.copy2(src / "Makefile", dst / "Makefile")
    shutil.copytree(src / "source", dst / "source", dirs_exist_ok=True)
    link = Path("/tmp/opencode/nebby-switch-probe")
    if link.is_symlink() and link.resolve() != dst:
        raise RuntimeError("Probe build symlink already points elsewhere")
    if not link.exists():
        link.symlink_to(dst, target_is_directory=True)
    env["PATH"] = str(sdk / "devkitA64/bin") + ":" + env["PATH"]
    logs = OUT / "logs"
    logs.mkdir(parents=True, exist_ok=True)
    run(["make", "-C", link, "CURDIR=" + str(link), "TOPDIR=" + str(link), "-j2"], env, logs / "probe-build.log")
    run([sys.executable, ROOT / "tools/switch/validate_nro.py", dst / "nebby_switch_probe.nro",
         "--elf", dst / "nebby_switch_probe.elf"], env, logs / "probe-validation.log")
    print(dst / "nebby_switch_probe.nro")


if __name__ == "__main__":
    main()
