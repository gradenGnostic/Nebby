#!/usr/bin/env python3
import sys
from pathlib import Path
from build_moon import ROOT, OUT, sdk_environment, run
def main():
    sdk, env = sdk_environment()
    log = OUT / "logs/deko-probe-build.log"; log.parent.mkdir(parents=True, exist_ok=True)
    cxx = sdk / "devkitA64/bin/aarch64-none-elf-g++"
    flags = ["-O2","-std=c++20","-fPIE","-march=armv8-a+crc+crypto","-mtune=cortex-a57","-mtp=soft",
             "-D__SWITCH__","-I"+str(sdk/"libnx/include"),"-Wl,--undefined=__nx_heap_size"]
    elf = OUT / "deko_probe.elf"; nro = OUT / "deko_probe.nro"
    run([cxx,*flags,"-specs="+str(sdk/"libnx/switch.specs"),ROOT/"platform/switch/fs_probe/deko_probe.cpp",
         "-L"+str(sdk/"libnx/lib"),"-Wl,--start-group","-lnx","-ldeko3d","-lm","-Wl,--end-group","-o",elf],env,log)
    nacp = OUT/"deko_probe.nacp"
    run([sdk/"tools/bin/nacptool","--create","Nebby Deko Probe","Nebby","0.1.0",nacp],env,log)
    run([sdk/"tools/bin/elf2nro",elf,nro,"--nacp="+str(nacp)],env,log)
    run([sys.executable,ROOT/"tools/switch/validate_nro.py",nro,"--elf",elf],env,log)
    print(nro)
if __name__=="__main__": main()
