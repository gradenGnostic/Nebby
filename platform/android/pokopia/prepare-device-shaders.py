#!/usr/bin/env python3
"""Prepare captured, owned device shaders on the build host (no game rebuild).

Run with the game stopped; this never touches saves or game assets. Shader
inputs and outputs remain in the ignored workspace and private application data.
"""
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[3]
ANDROID = ROOT / 'workspace/pokopia/android'
PACKAGE = 'com.nebby.moon.debug'
REMOTE = 'files/pokopia/runtime/shader-cache'

def run(args, **kw):
    return subprocess.run(args, check=True, **kw)

def main():
    active = subprocess.run(['adb','shell','pidof',PACKAGE+':pokopia'],capture_output=True,text=True)
    if active.stdout.strip():
        raise SystemExit('Exit Pokopia before preparing/deploying its shader cache.')
    with tempfile.TemporaryDirectory(dir=ANDROID, prefix='shader-device-') as tmp:
        tmp = Path(tmp)
        archive = tmp/'inputs.tar'
        with archive.open('wb') as out:
            run(['adb','shell','-T','run-as',PACKAGE,'tar','-cf','-','-C',REMOTE,'in'],stdout=out)
        cache = ANDROID/'device-prepared-shaders'
        cache.mkdir(exist_ok=True)
        with tarfile.open(archive) as source:
            source.extractall(cache, filter='data')
        # Reuse already prepared host variants without importing device-modified
        # (coarsened) binaries over the host's original shader modules.
        for source in (ANDROID/'mali-shader-cache').iterdir():
            if source.is_file() and source.name.endswith(('.spv','.res.json','.use')):
                destination = cache/source.name
                if not destination.exists(): shutil.copy2(source,destination)
        env = dict(os.environ, TOTK_XLATE=str(ROOT/'workspace/pokopia/build/totk_xlate'),
                   TOTK_SHADER_CACHE=str(cache))
        run([str(ANDROID/'prepare-shaders'),str(cache/'in')],env=env)
        coarsened = ANDROID/'device-coarsened-shaders'
        run(['python3',str(Path(__file__).with_name('coarsen-shaders.py')),str(cache),
             '--cross',str(ANDROID/'spirv-cross-build/spirv-cross'),'--output',str(coarsened)])
        deploy = tmp/'compiled.tar'
        with tarfile.open(deploy,'w') as target:
            for source in sorted(cache.iterdir()):
                if source.is_file() and source.name.endswith(('.spv','.res.json','.use')):
                    replacement = coarsened/source.name
                    target.add(replacement if replacement.exists() else source,arcname=source.name)
        with deploy.open('rb') as source:
            run(['adb','shell','-T','run-as',PACKAGE,'tar','-xf','-','-C',REMOTE],stdin=source)
        print('Prepared gameplay shader cache deployed; relaunch Pokopia through Nebby.')

if __name__ == '__main__': main()
