#!/usr/bin/env python3
"""Read final ARM64 ELF entry-table bytes, proving dispatcher uses wrappers.

Checking just nm symbols isn't enough: a linked but unused wrapper would not
install a camera mod. Verify both primary and continuation entry pointers.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from build_modern_camera import CAMERA_SYMBOLS


def verify(path):
    data=Path(path).read_bytes()
    assert data[:6]==b'\x7fELF\x02\x01', 'expected little-endian ELF64'
    assert struct.unpack_from('<H',data,18)[0]==183, 'expected AArch64'
    shoff=struct.unpack_from('<Q',data,40)[0]
    entsize,count=struct.unpack_from('<HH',data,58)
    sections=[struct.unpack_from('<IIQQQQIIQQ',data,shoff+i*entsize) for i in range(count)]
    symbols={}
    for sec in sections:
        if sec[1]!=2:continue
        strings=sections[sec[6]]
        names=data[strings[4]:strings[4]+strings[5]]
        for off in range(sec[4],sec[4]+sec[5],sec[9]):
            n,info,other,idx,value,size=struct.unpack_from('<IBBHQQ',data,off)
            name=names[n:names.find(b'\0',n)].decode()
            symbols[name]=(value,size,idx)
    def table(name):
        address,size,idx=symbols[name];sec=sections[idx]
        offset=sec[4]+address-sec[3]
        assert size%16==0
        return [struct.unpack_from('<I4xQ',data,offset+i) for i in range(0,size,16)]
    checks=[]
    for symbol in CAMERA_SYMBOLS:
        primary=int(symbol.split('_')[-1],16)
        entries=table('m040_entries' if symbol.startswith('m040_') else 'recomp_entries')
        wrapper=symbols['__wrap_'+symbol][0];original=symbols[symbol][0]
        assert wrapper!=original
        pointers=dict(entries)
        assert pointers[primary]==wrapper, f'{symbol}: primary dispatch bypasses mod'
        assert all(p!=original for a,p in entries), f'{symbol}: continuation bypasses mod'
        routed=[a for a,p in entries if p==wrapper]
        assert routed
        checks.append({'symbol':symbol,'primary':hex(primary),'wrapper':hex(wrapper),
                       'original':hex(original),'entries_and_continuations_routed':len(routed)})
    return {'elf_sha256':hashlib.sha256(data).hexdigest(),'all_nine_wrappers_dispatch_verified':True,'checks':checks}


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('elf');args=parser.parse_args()
    print(json.dumps(verify(args.elf),indent=2))
