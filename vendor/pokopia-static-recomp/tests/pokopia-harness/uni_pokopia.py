#!/usr/bin/env python3
"""Unicorn reference for one generated Pokopia function (same initial state as harness.c)."""
import sys
from unicorn import *
from unicorn.arm64_const import *

TEXT_BASE = 0x7000000000
STACK_BASE = 0x7FF0000000
STACK_SIZE = 0x100000


def fnv(b):
    h = 0xCBF29CE484222325
    for x in b:
        h ^= x
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def main():
    text, entry, seed = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3], 0)
    data = open(text, 'rb').read()
    uc = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    uc.ctl_set_cpu_model(UC_CPU_ARM64_MAX)
    uc.mem_map(TEXT_BASE, (len(data) + 0xFFF) & ~0xFFF)
    uc.mem_write(TEXT_BASE, data)
    import os
    d = os.environ.get('POKOPIA_DECOMP', '.')
    for ext, off in (('rodata', 0x274a000), ('data', 0x322a000)):
        blob = open(f'{d}/main.{ext}', 'rb').read()
        uc.mem_map(TEXT_BASE + off, (len(blob) + 0xFFF) & ~0xFFF)
        uc.mem_write(TEXT_BASE + off, blob)
    bss_off = (0x322a000 + 0x2a1ec0 + 0xFFF) & ~0xFFF
    uc.mem_map(TEXT_BASE + bss_off, (0x854140 + 0xFFF) & ~0xFFF)
    uc.mem_map(STACK_BASE, STACK_SIZE)

    stack = bytearray()
    for a in range(0, STACK_SIZE, 8):
        stack += ((a ^ (seed * 0x9E3779B97F4A7C15)) & 0xFFFFFFFFFFFFFFFF).to_bytes(8, 'little')
    uc.mem_write(STACK_BASE, bytes(stack))

    for i in range(8):
        uc.reg_write(UC_ARM64_REG_X0 + i, (seed * 0x100000001B3 + i * 0x0101010101010101) & 0xFFFFFFFFFFFFFFFF)
    for i in range(8, 30):
        uc.reg_write(UC_ARM64_REG_X0 + i, 0x1000 + i)
    uc.reg_write(UC_ARM64_REG_X30, 0)
    uc.reg_write(UC_ARM64_REG_SP, STACK_BASE + STACK_SIZE - 0x100)
    uc.reg_write(UC_ARM64_REG_NZCV, 0)

    # stop at the function's RET: the address of the first `ret` at or after the entry
    from capstone import Cs, CS_ARCH_ARM64, CS_MODE_LITTLE_ENDIAN
    md = Cs(CS_ARCH_ARM64, CS_MODE_LITTLE_ENDIAN)
    off = entry - TEXT_BASE
    until = None
    for insn in md.disasm(data[off:off + 256], entry):
        if insn.mnemonic in ('ret', 'retab', 'retaa'):
            until = insn.address
            break
    uc.emu_start(entry, until if until else 0, count=1000)

    for i in range(31):
        print(f"x{i}=0x{uc.reg_read(UC_ARM64_REG_X0 + i):016x}")
    print(f"sp=0x{uc.reg_read(UC_ARM64_REG_SP):016x}")
    nz = uc.reg_read(UC_ARM64_REG_NZCV)
    print(f"nzcv=0x{nz & 0xF0000000:016x}")
    print(f"stack_hash=0x{fnv(bytes(uc.mem_read(STACK_BASE, STACK_SIZE))):016x}")


main()
