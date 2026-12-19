#!/usr/bin/env python3
import os, struct, subprocess, sys
from pathlib import Path

def align(n,a=0x200): return (n+a-1)//a*a
def u32(b,o): return struct.unpack_from('<I',b,o)[0]
def u64(b,o): return struct.unpack_from('<Q',b,o)[0]

def main(src, overlay, out):
    src=Path(src); overlay=Path(overlay); out=Path(out)
    out.parent.mkdir(parents=True,exist_ok=True)
    if out.exists(): out.unlink()
    subprocess.run(['cp','--reflink=always',str(src),str(out)],check=True)
    with open(out,'r+b') as f:
        f.seek(0); hdr=f.read(0x200)
        romfs_off=u32(hdr,0x1b0)*0x200
        f.seek(romfs_off); ivfc=f.read(0x1000)
        if ivfc[:4]!=b'IVFC': raise ValueError('not IVFC')
        lv3=romfs_off+0x1000
        f.seek(lv3); h=f.read(0x28)
        dirmeta_off,dirmeta_size=u32(h,0xc),u32(h,0x10)
        filemeta_off,filemeta_size=u32(h,0x1c),u32(h,0x20)
        filedata_off=u32(h,0x24)
        dirmeta_abs=lv3+dirmeta_off
        filemeta_abs=lv3+filemeta_off
        f.seek(dirmeta_abs); dm=f.read(dirmeta_size)
        f.seek(filemeta_abs); fm=bytearray(f.read(filemeta_size))
        entries={}
        def walk(doff,prefix):
            rec=dm[doff:doff+0x18]; child=u32(rec,8); file=u32(rec,12)
            off=child
            while off!=0xffffffff:
                rr=dm[off:off+0x18]; n=u32(rr,0x14); name=dm[off+0x18:off+0x18+n].decode('utf-16le')
                walk(off,prefix+name+'/'); off=u32(rr,4)
            off=file
            while off!=0xffffffff:
                rr=fm[off:off+0x20]; n=u32(rr,0x1c); name=fm[off+0x20:off+0x20+n].decode('utf-16le')
                entries[prefix+name]=off; off=u32(rr,4)
        walk(0,'')
        print('romfs',hex(romfs_off),'lv3',hex(lv3),'files',len(entries))
        data_abs=lv3+filedata_off
        end=align(os.path.getsize(out),0x200)
        changes=0
        for path in sorted(overlay.rglob('*')):
            if not path.is_file(): continue
            rel=path.relative_to(overlay).as_posix()
            if rel not in entries:
                print('MISSING',rel); continue
            data=path.read_bytes(); rec=entries[rel]
            old_off=u64(fm,rec+8); old_size=u64(fm,rec+16)
            f.seek(end); f.write(data)
            new_off=end-data_abs
            struct.pack_into('<Q',fm,rec+8,new_off)
            struct.pack_into('<Q',fm,rec+16,len(data))
            print(rel,'old',old_off,old_size,'new',new_off,len(data))
            end=align(end+len(data),0x200); changes+=1
        f.seek(filemeta_abs); f.write(fm)
        new_size=os.path.getsize(out)
        f.seek(0); hdr=bytearray(f.read(0x200))
        struct.pack_into('<I',hdr,0x104,(new_size+0x1ff)//0x200)
        struct.pack_into('<I',hdr,0x1b4,(new_size-romfs_off+0x1ff)//0x200)
        f.seek(0); f.write(hdr); f.flush(); os.fsync(f.fileno())
    print('patched',changes,'files ->',out,'size',os.path.getsize(out))

if __name__=='__main__':
    if len(sys.argv)!=4:
        print('usage: patch_cxi.py <src.cxi> <overlay-root> <out.cxi>'); raise SystemExit(2)
    main(*sys.argv[1:])
