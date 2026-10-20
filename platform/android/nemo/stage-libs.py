#!/usr/bin/env python3
"""Stage and validate the complete ARM64 Nemo shared-library dependency closure."""
import pathlib
import re
import shutil
import subprocess
import sys

root, build, ndk = map(pathlib.Path, sys.argv[1:])
readelf = ndk / 'toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf'
strip = readelf.with_name('llvm-strip')
stage = root / 'platform/android/_deps/nemo-libs/arm64-v8a'
stage.mkdir(parents=True, exist_ok=True)
system = {'libc.so', 'libm.so', 'libdl.so', 'liblog.so', 'libandroid.so',
          'libvulkan.so', 'libEGL.so', 'libGLESv1_CM.so', 'libGLESv2.so', 'libOpenSLES.so',
          'libaaudio.so', 'libjnigraphics.so', 'libz.so', 'libmediandk.so'}
# AGP packages the same NDK STL used by Moon's native build.
system.add('libc++_shared.so')
candidates = {}
for parent in [build, root / 'runtimes/nemo/source/external/deps/cpm']:
    for p in parent.rglob('*.so'):
        if parent == build or 'android-aarch64' in str(p):
            candidates.setdefault(p.name, []).append(p)
queue = ['libnemo.so', 'libSDL3.so']
seen = set()
while queue:
    name = queue.pop()
    if name in seen or name in system:
        continue
    seen.add(name)
    paths = candidates.get(name, [])
    if not paths:
        raise SystemExit(f'Missing Android shared dependency: {name}')
    source = paths[0]
    header = subprocess.check_output([readelf, '-h', source], text=True)
    if 'AArch64' not in header:
        raise SystemExit(f'Wrong architecture: {source}')
    dynamic = subprocess.check_output([readelf, '-d', source], text=True)
    queue.extend(re.findall(r'\(NEEDED\).*?\[(.*?)\]', dynamic))
    shutil.copyfile(source, stage / name)
    subprocess.run([strip, '--strip-unneeded', stage / name], check=True)
# Remove obsolete dependencies left by earlier builds.
for p in stage.glob('*.so'):
    if p.name not in seen:
        p.unlink()
print('Staged Nemo libraries: ' + ', '.join(sorted(seen)))
