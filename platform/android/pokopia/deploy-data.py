#!/usr/bin/env python3
"""Stream owned inputs into Nebby's private storage, without a second device copy."""
from pathlib import Path
import subprocess,time,hashlib,json
R=Path(__file__).resolve().parents[3];P=R/'workspace/pokopia';package='com.nebby.moon.debug'
def adb(*args,**kwargs):return subprocess.run(['adb',*args],check=True,**kwargs)
items=[(f,'exefs/'+f.name) for f in (P/'exefs').iterdir() if f.is_file()]
items += [(f,'romfs/'+f.name) for f in (P/'romfs').iterdir() if f.is_file()]
items += [(P/'build/romfs-index.bin','runtime/romfs-index.bin')]
items += [(f,'profile/'+str(f.relative_to(P/'profiles/default'))) for f in (P/'profiles/default').rglob('*') if f.is_file()]
for src,dst in items:
 target='files/pokopia/'+dst
 adb('shell','run-as',package,'mkdir','-p',str(Path(target).parent))
 probe=subprocess.run(['adb','shell','run-as',package,'stat','-c','%s',target],capture_output=True,text=True)
 # Avoid replacing an existing save, and resume data transfers by size. Full
 # ExeFS/RomFS hashes are verified separately before boot.
 if probe.returncode==0 and (dst.startswith('profile/') or probe.stdout.strip()==str(src.stat().st_size)):
  print('EXISTING '+dst,flush=True);continue
 start=time.monotonic()
 # Quote the remote sh command explicitly; adb transmits a command string.
 with src.open('rb') as inp:
  adb('shell','-T',"run-as "+package+" sh -c 'cat > "+target+".partial'",stdin=inp)
 adb('shell','run-as',package,'mv',target+'.partial',target)
 print(f'COPIED {dst}: {src.stat().st_size} bytes, {time.monotonic()-start:.1f}s',flush=True)
