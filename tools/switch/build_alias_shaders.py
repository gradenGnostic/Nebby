#!/usr/bin/env python3
"""Compile two generic GPU alias stages; no game capture or app launch."""
import hashlib
from pathlib import Path
import struct
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
output = Path(sys.argv[1])
uam = Path(sys.argv[2])
header = ['#pragma once', '#include <cstdint>', 'namespace Nebby::SwitchPica {']
for name,stage in [('depth_alias','vert'),('depth_alias','frag'),('stage_preview','frag')]:
    source = root / f'platform/switch/shaders/{name}.{stage}'
    binary = output / f'{name}.{stage}.dksh'
    subprocess.run([str(uam), '-s', stage, '-o', str(binary), str(source)], check=True)
    data = binary.read_bytes()
    assert data[:4] == b'DKSH'
    offset, count = struct.unpack_from('<II', data, 16)
    assert count and struct.unpack_from('<I', data, offset + 20)[0] <= 8192
    header.append(f'inline constexpr uint8_t {name}_{stage}[] = {{')
    header.extend(','.join(str(x) for x in data[i:i+24])+',' for i in range(0,len(data),24))
    header.append('};')
    print(stage, len(data), hashlib.sha256(data).hexdigest())
header.append('}')
(output / 'nebby_depth_alias_dksh.h').write_text('\n'.join(header)+'\n')
