#!/usr/bin/env python3
"""Rebuild the owned shared colour/depth shader; no game data is required."""
from pathlib import Path
import struct
import subprocess
import tempfile


def main():
    here = Path(__file__).resolve().parent
    root = here.parents[2]
    target = root / 'workspace/pokopia/source/runtime/color_depth_spv.h'
    with tempfile.TemporaryDirectory(prefix='nebby-depth-shader-') as temporary:
        binary = Path(temporary) / 'color_depth.spv'
        subprocess.run(['glslangValidator', '-V', '--target-env', 'vulkan1.1',
                        str(here / 'shaders/color_depth.comp'), '-o', str(binary)], check=True)
        subprocess.run(['spirv-val', '--target-env', 'vulkan1.1', str(binary)], check=True)
        data = binary.read_bytes()
    words = struct.unpack('<' + 'I' * (len(data) // 4), data)
    lines = ['// SPDX-License-Identifier: MIT',
             '// Generated from platform/android/pokopia/shaders/color_depth.comp (owned shader).',
             '#pragma once', 'static const uint32_t colour_depth_spv[]={']
    lines += ['    ' + ','.join(hex(word) + 'u' for word in words[i:i + 8]) + ','
              for i in range(0, len(words), 8)]
    lines += ['};', '']
    target.write_text('\n'.join(lines))
    print(target)


if __name__ == '__main__':
    main()
