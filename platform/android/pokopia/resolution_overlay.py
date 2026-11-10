"""Version-checked Android-only overlays; preserve the owned generated source.
Site analysis: drakolordx7/pokopia-recomp pkp_play.cpp (GPL-3.0-or-later).
"""
from pathlib import Path
BUILD='76a489f3bd3642fa5e18bd83d32c98bacc5f7d0e'
def prepare(project,out):
 if (project/'exefs/main').read_bytes()[64:84].hex()!=BUILD:raise RuntimeError('Resolution hooks require verified Pokopia2.0.1 build')
 root=out/'game-overlay';root.mkdir(exist_ok=True)
 results={}
 proto='\n#include "cpu.h"\nvoid pokopia_resolution_context(Cpu*,int);\nvoid pokopia_resolution_replay(Cpu*);\nvoid pokopia_resolution_copy(Cpu*);\nvoid pokopia_resolution_params(Cpu*);\nvoid pokopia_quality_lod(Cpu*,int);\nvoid pokopia_quality_view(Cpu*);\nvoid pokopia_quality_cell(Cpu*);\n'
 for name in ['main_0012.c','main_0047.c','main_0061.c','main_0125.c','main_0167.c','main_0210.c','main_0246.c']:
  original=project/'generated/main'/name;s=original.read_text()
  def edit(old,new):
   nonlocal s
   if s.count(old)!=1:raise RuntimeError('Resolution site changed: '+name+' '+old[:60])
   s=s.replace(old,new,1)
  if name=='main_0125.c':
   for addr in ['1129980','1129990','11299c0','11299d0']:
    edit('void f_700'+addr+'(Cpu *c) {','void pokopia_original_'+addr+'(Cpu *c) {')
   if 'x0 = (uint32_t)(0x780ull);' not in s or 'x0 = (uint32_t)(0x438ull);' not in s:raise RuntimeError('Resolution getter constants changed')
  if name=='main_0012.c':edit('void f_700022d1e0(Cpu *c) {','void f_700022d1e0(Cpu *c) {\n    pokopia_resolution_params(c);')
  if name=='main_0167.c':
   for addr,multi in [('17b509c',0),('17b5240',1)]:
    edit('void f_700'+addr+'(Cpu *c) {','void f_700'+addr+'(Cpu *c) {\n    pokopia_resolution_context(c,'+str(multi)+');')
   edit('L_70017b6c98:;','L_70017b6c98:;\n    pokopia_resolution_replay(c);')
  if name=='main_0047.c':
   line=next(l for l in s.splitlines() if 'c->x[30] = 0x700073d828ull;' in l)
   edit(line,line.replace('f_70010f48d8(c);','pokopia_resolution_copy(c); f_70010f48d8(c);'))
  if name=='main_0210.c':edit('void f_7001f12114(Cpu *c) {','void f_7001f12114(Cpu *c) {\n    pokopia_quality_view(c);')
  if name=='main_0246.c':
   start=s.index('void f_700234fc20(Cpu *c) {');end=s.index('\nvoid ',start+1)
   body=s[start:end]
   threshold='    FP_SETS(3, fromint_s(c, (uint32_t)c->x[0], 32, 0, 0));\n    F.nz = cmp_s(c, VSF32(2), VSF32(3));'
   if body.count(threshold)!=1:raise RuntimeError('Placement cell distance threshold changed')
   body=body.replace(threshold,threshold.replace('    F.nz', '    pokopia_quality_cell(c);\n    F.nz'))
   s=s[:start]+body+s[end:]
  if name=='main_0061.c':
   # Verified2.0.1 placed-object LOD thresholds, pkp_quality.cpp obj/objb.
   # Modify only transient SIMD registers, never persistent model/save data.
   start=s.index('void f_70008f3660(Cpu *c) {');end=s.index('\nvoid ',start+1)
   body=s[start:end]
   threshold='    fp_op_s(c, FOP_MUL, 11, 1, 0);'
   if body.count(threshold)!=1:raise RuntimeError('Placed-object LOD threshold changed')
   body=body.replace(threshold,threshold+'\n    pokopia_quality_lod(c,11);')
   line=next(l for l in body.splitlines() if 'c->x[30] = 0x70008f3ff4ull;' in l)
   if 'f_70008f4c20(c);' not in line:raise RuntimeError('Batched-object LOD call changed')
   body=body.replace(line,line.replace('f_70008f4c20(c);','pokopia_quality_lod(c,0); f_70008f4c20(c);'))
   s=s[:start]+body+s[end:]
  s=proto+s;dest=root/name
  if not dest.exists() or dest.read_text()!=s:
   temp=dest.with_suffix('.tmp');temp.write_text(s);temp.replace(dest)
  results[original]=dest
 return results
