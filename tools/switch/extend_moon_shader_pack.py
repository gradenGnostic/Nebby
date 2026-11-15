import argparse, hashlib, json, struct, subprocess
from pathlib import Path

def parse(d):
    magic,ver,count,res=struct.unpack_from('<IIII',d,0)
    assert magic==0x31504B44 and ver==1 and count and res==0
    entries={}
    for i in range(count):
        key,off,size,stage,r=struct.unpack_from('<QIIII',d,16+24*i)
        assert r==0 and stage in (0,1) and off+size<=len(d)
        entries[key]=(stage,d[off:off+size])
    return entries

def write(path,entries):
    table=bytearray();blobs=bytearray();start=16+24*len(entries)
    for key,(stage,blob) in sorted(entries.items()):
        blobs.extend(b'\0'*(-(start+len(blobs))%256))
        table.extend(struct.pack('<QIIII',key,start+len(blobs),len(blob),stage,0));blobs.extend(blob)
    path.write_bytes(struct.pack('<IIII',0x31504B44,1,len(entries),0)+table+blobs)

p=argparse.ArgumentParser();p.add_argument('base',type=Path);p.add_argument('missing',type=Path);p.add_argument('uam',type=Path);p.add_argument('output',type=Path);p.add_argument('--converter',type=Path)
a=p.parse_args()
base=parse(a.base.read_bytes());added=[];skipped=[];failed=[]
for f in sorted(a.missing.glob('*.glsl')):
    stage=0 if f.name.startswith('vert_') else 1 if f.name.startswith('frag_') else None
    if stage is None: failed.append({'file':f.name,'error':'unknown stage'});continue
    key=int(f.stem.split('_',1)[1],16)
    if key in base: skipped.append(f.name);continue
    binary=Path('/tmp/opencode')/(f.name+'.dksh');binary.unlink(missing_ok=True)
    r=subprocess.run([str(a.uam),'-s','vert' if stage==0 else 'frag','-o',str(binary),str(f)],capture_output=True,text=True)
    if r.returncode or not binary.is_file() or binary.read_bytes()[:4]!=b'DKSH':
        failed.append({'file':f.name,'returncode':r.returncode,'log':(r.stdout+r.stderr)[-1000:]});continue
    blob=binary.read_bytes();po,pc=struct.unpack_from('<II',blob,16);scratch=struct.unpack_from('<I',blob,po+20)[0]
    if not pc or scratch>8192: failed.append({'file':f.name,'error':'invalid DKSH'});continue
    base[key]=(stage,blob);added.append({'file':f.name,'key':f'{key:016x}','stage':stage,'bytes':len(blob),'sha256':hashlib.sha256(blob).hexdigest(),'scratch':scratch})
write(a.output,base)
manifest={'base':str(a.base),'base_entries':30,'output':str(a.output),'output_entries':len(base),'added':added,'skipped':skipped,'failed':failed,'output_sha256':hashlib.sha256(a.output.read_bytes()).hexdigest()}
Path(str(a.output)+'.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps({k:v for k,v in manifest.items() if k not in ('added','skipped','failed')},indent=2));print('added',len(added),'skipped',len(skipped),'failed',len(failed))
for x in failed[:5]:print('FAILED',x)
raise SystemExit(1 if failed else 0)
