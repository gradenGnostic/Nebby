#!/usr/bin/env python3
"""Incremental NDK ARM64 build of Pokopia's owned generated C and runtime."""
import argparse,concurrent.futures,hashlib,json,os,subprocess,sys
from pathlib import Path
import port
import resolution_overlay
R=port.ROOT;P=port.PROJECT;A=port.OUT
sys.path.insert(0,str(R/'scripts'))
from pokopia_optimizations import generated_optimization
NDK=Path(os.environ.get('ANDROID_NDK_HOME','/opt/android-sdk/ndk/29.0.14206865'))
BIN=NDK/'toolchains/llvm/prebuilt/linux-x86_64/bin'
SDL=R/'platform/android/_deps/nemo-sdl3'
ZSTD=Path('/usr/include')  # zstd.h header; the ARM64 static library is staged below

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def build(kind,jobs):
 port.prepare()
 overlays=resolution_overlay.prepare(P,A)
 # The ABI closure is identical across all generated chunks. Keep its cache
 # independent from runtime graphics/lifecycle changes.
 headers=[A/'runtime'/n for n in ['cpu.h','simd.h','simd_fp.h','simd_aes.h'] if (A/'runtime'/n).exists()]
 gh=hashlib.sha256(''.join(sha(p) for p in headers).encode()).hexdigest()
 rh=hashlib.sha256(''.join(sha(p) for p in sorted(p for p in (A/'runtime').rglob('*') if p.suffix in ('.h','.inc'))).encode()).hexdigest()
 sources=[]
 if kind in ['game','all']:sources += [(overlays.get(s,s),True) for m in ['main','sdk','subsdk0'] for s in sorted((P/'generated'/m).glob('*.c'))]
 if kind=='resolution':sources += [(s,True) for s in overlays.values()]
 if kind in ['runtime','all']:
  for recipe in json.loads((P/'project.json').read_text())['recipes']:
   if not recipe['generated']:
    src=recipe['source'];s=A/'runtime'/src.removeprefix('source/runtime/') if src.startswith('source/runtime/') else P/src
    sources.append((s,False))
  sources += [(R/'platform/android/pokopia/fiber_arm64.S',False),(R/'platform/android/pokopia/entry.cpp',False),(R/'platform/android/pokopia/android_resolution.c',False),(A/'runtime/bc_decode.c',False)]
  sources += [(A/'runtime'/name,False) for name in ['legacy_device.c','legacy_sync.c','legacy_render.c']]
 def compile_one(item):
  src,game=item;cpp=src.suffix=='.cpp';compiler=BIN/('aarch64-linux-android29-clang++' if cpp else 'aarch64-linux-android29-clang')
  obj=A/'obj'/('game' if game else 'runtime')/(src.stem+'.o');stamp=obj.with_suffix('.json');obj.parent.mkdir(parents=True,exist_ok=True)
  flags=['-O1' if game else '-O2','-gline-tables-only','-fPIC','-fno-strict-aliasing','-Wno-return-type','-Wno-unused-label','-mllvm','-dag-maps-huge-region=500', '-I'+str(A/'runtime'),'-I'+str(A/'include'),'-I'+str(P/'generated'),'-I'+str(P/'build'),'-I'+str(SDL/'include'),'-I'+str(P/'source/toolchain/vma'),'-I'+str(A/'runtime/third_party/imgui'),'-I'+str(A/'runtime/third_party/eglantine'),'-I'+str(ZSTD),'-DRT_NATIVE_TILING=1']
  if game:flags+=['-fvisibility=hidden']
  if game:
   selected=generated_optimization(P,'android',src)
   if selected:flags=[f for f in flags if f not in ('-O1','-O2','-O3','-Os')]+[selected]
  if cpp:flags+=['-std=c++20']
  if src.name=='main.c':flags+=['-Dmain=pokopia_main']
  sig=hashlib.sha256(json.dumps([sha(src),gh if game else rh,[f for f in flags if not (game and f == '-I'+str(A/'include'))],str(compiler)]).encode()).hexdigest()
  if obj.exists() and stamp.exists() and json.loads(stamp.read_text()).get('signature')==sig:return
  log=obj.with_suffix('.log');tmp=obj.with_suffix('.tmp.o')
  with log.open('w') as f:
   result=subprocess.run([str(compiler),*flags,'-c',str(src),'-o',str(tmp)],stdout=f,stderr=f)
  if result.returncode:raise RuntimeError(str(src)+'\n'+log.read_text()[:5000])
  tmp.replace(obj);stamp.write_text(json.dumps({'signature':sig,'sha256':sha(obj)}));print('ARM64 '+str(src.relative_to(R)),flush=True)
 failures=[]
 with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
  for future in [pool.submit(compile_one,item) for item in sources]:
   try:future.result()
   except Exception as e:failures.append(str(e));print(e,file=sys.stderr,flush=True)
 print(f'{kind}: {len(sources)} inputs, {len(failures)} failures',flush=True)
 if failures:sys.exit(1)

def link():
 objects=sorted((A/'obj/game').glob('*.o'))+sorted((A/'obj/runtime').glob('*.o'))
 expected=sum(len(list((P/'generated'/m).glob('*.c'))) for m in ['main','sdk','subsdk0'])
 if len(list((A/'obj/game').glob('*.o')))!=expected:raise RuntimeError('Finish ARM64 generated-code build before linking')
 rsp=A/'link.rsp';rsp.write_text('\n'.join('"'+str(o)+'"' for o in objects))
 stage=R/'platform/android/_deps/pokopia-libs/arm64-v8a';stage.mkdir(parents=True,exist_ok=True)
 out=stage/'libpokopia.so';tmp=out.with_suffix('.new.so')
 # The current test device is API36. New Vulkan loader entry points are
 # available there even when the stock GPU itself only supports Vulkan1.1.
 vk=BIN.parent/'sysroot/usr/lib/aarch64-linux-android/35/libvulkan.so'
 zstd=R/'platform/android/_deps/nemo-build-arm64-v8a/_deps/zstd-build/lib/libzstd.a'
 subprocess.run([str(BIN/'aarch64-linux-android29-clang++'),'-shared','-Wl,--no-undefined','-Wl,-z,max-page-size=16384','-Wl,-soname,libpokopia.so','@'+str(rsp),str(R/'platform/android/_deps/nemo-libs/arm64-v8a/libSDL3.so'),str(A/'opus-build/.libs/libopus.a'),str(zstd),str(vk),'-llog','-landroid','-ldl','-lm','-o',str(tmp)],check=True)
 tmp.replace(out);print('ARM64 linked: '+str(out),flush=True)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('kind',choices=['game','runtime','all','resolution','link']);p.add_argument('--jobs',type=int,default=2);a=p.parse_args()
 if a.kind=='link':link()
 else:build(a.kind,a.jobs)
