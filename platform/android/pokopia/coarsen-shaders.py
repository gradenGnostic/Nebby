#!/usr/bin/env python3
"""Build-time workgroup coarsening; never drops a logical invocation.

Independent workgroups run two logical invocations per physical lane. The FFT
shape additionally schedules both halves of each uniform barrier phase before
advancing, preserving the original shared-memory dependencies and arithmetic.
Only recognized, checked shapes are accepted; all original modules are retained.
"""
import argparse,json,re,struct,subprocess
from pathlib import Path

def convert(s):
 m=re.search(r'layout\(local_size_x = (\d+), local_size_y = (\d+), local_size_z = (\d+)\) in;',s)
 if not m:raise ValueError('missing literal local size')
 dims=list(map(int,m.groups()))
 if dims==[32,32,1]:
  if re.search(r'\b(shared|barrier|subgroup\w*|gl_LocalInvocationIndex|gl_GlobalInvocationID|gl_WorkGroupSize)\b',s):raise ValueError('independent coarsening cannot preserve cross-lane operations')
  s=s.replace(m.group(),m.group().replace('local_size_y = 32','local_size_y = 16'))
  s=s.replace('gl_LocalInvocationID','nebby_logical_local')
  s=s.replace('void main()','uvec3 nebby_logical_local;\nvoid nebby_original_main()')
  return s+'''\nvoid main() {
    for(uint nebby_half=0u;nebby_half<2u;nebby_half++) {
        nebby_logical_local=gl_LocalInvocationID+uvec3(0u,nebby_half*16u,0u);
        nebby_original_main();
    }
}\n'''
 if dims!=[1024,1,1]:raise ValueError('unsupported oversized local dimensions')
 # Recognize the uniform ten-phase radix-2 FFT shape. Preserve all original
 # arithmetic, shared indexing, resource accesses and barrier scopes.
 if s.count('barrier();')!=2 or s.count('shared uint ')!=1 or 'subgroup' in s:raise ValueError('unrecognized barrier shape')
 head,body=s.split('void main()\n{',1);body=body.rsplit('}',1)[0]
 prefix,loop=body.split('    barrier();',1)
 match=re.fullmatch(r'\s*int (_\d+) = 0;\s*int (_\d+);\s*do\s*\{(.*)\s*\} while \(!\(uint\(\2\) >= (\d+)u\)\);(.*)',loop,re.S)
 if not match:raise ValueError('unrecognized uniform loop')
 counter,next_counter,iteration,steps,suffix=match.groups()
 calc,tail=iteration.split('        barrier();',1)
 if not re.fullmatch(r'\s*'+re.escape(next_counter)+r' = (_\d+) \+ 1;\s*'+re.escape(counter)+' = '+re.escape(next_counter)+r';\s*',tail):raise ValueError('unrecognized loop induction')
 # Only these immutable values cross the original barriers. Check the exact
 # definitions and regenerate them for each logical lane in later phases.
 cross=re.findall(r'    float (_\d+) = (uintBitsToFloat\(gl_(?:LocalInvocationID\.x|WorkGroupID\.[xy])\));',prefix)
 if len(cross)!=3:raise ValueError('unrecognized phase live state')
 live='\n'.join('        float '+name+' = '+expr+';' for name,expr in cross)
 calc=calc.replace('= '+counter+';','= nebby_step;')
 out=head.replace(m.group(),m.group().replace('local_size_x = 1024','local_size_x = 512'))
 out+='''void main() {
    for(uint nebby_half=0u;nebby_half<2u;nebby_half++) {
'''+prefix+'''    }
    barrier();
    for(int nebby_step=0;nebby_step<'''+steps+''';nebby_step++) {
        for(uint nebby_half=0u;nebby_half<2u;nebby_half++) {
'''+live+'\n'+calc+'''        }
        barrier();
    }
    for(uint nebby_half=0u;nebby_half<2u;nebby_half++) {
'''+live+'\n'+suffix+'''    }
}
'''
 return out.replace('gl_LocalInvocationID.x','(gl_LocalInvocationID.x+nebby_half*512u)')

def main():
 a=argparse.ArgumentParser();a.add_argument('cache',type=Path);a.add_argument('--cross',type=Path,required=True);a.add_argument('--output',type=Path,required=True);args=a.parse_args();args.output.mkdir(parents=True,exist_ok=True)
 records=[]
 for p in sorted(args.cache.glob('*.spv')):
  w=struct.unpack('<%dI'%(p.stat().st_size//4),p.read_bytes());at=5;oversized=False
  while at<len(w):
   n=w[at]>>16;op=w[at]&65535
   if not n:raise ValueError('invalid SPIR-V')
   if op==16 and n==6 and w[at+2]==17:oversized=w[at+3]*w[at+4]*w[at+5]>512
   at+=n
  if not oversized:continue
  original=args.output/(p.stem+'.original.comp');fixed=args.output/(p.stem+'.comp');out=args.output/p.name
  subprocess.run([str(args.cross),str(p),'--vulkan-semantics','--output',str(original)],check=True)
  fixed.write_text(convert(original.read_text()))
  subprocess.run(['glslangValidator','-V','--target-env','vulkan1.1',str(fixed),'-o',str(out)],check=True)
  subprocess.run(['spirv-val','--target-env','vulkan1.1',str(out)],check=True)
  records.append({'original':str(p),'coarsened':str(out)})
 (args.output/'manifest.json').write_text(json.dumps(records,indent=2));print('COARSENED_VALIDATED_MODULES='+str(len(records)))
if __name__=='__main__':main()
