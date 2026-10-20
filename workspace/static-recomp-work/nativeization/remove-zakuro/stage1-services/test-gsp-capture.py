"""Exercise production GSP capture state, including pending guest swaps."""
import ctypes as c
import struct
import sys

lib = c.CDLL(sys.argv[1])
Read = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.c_uint32, c.c_void_p, c.c_size_t)
Action = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.c_uint32, c.c_uint32,
                    c.POINTER(c.c_uint32), c.c_size_t)
memory = bytearray(4096)
actions = []

@Read
def read(_, address, output, size):
    if not 0x1000 <= address <= address + size <= 0x2000:
        return False
    if output:
        c.memmove(output, bytes(memory[address-0x1000:address-0x1000+size]), size)
    return True

@Read
def write(_, address, source, size):
    if not 0x1000 <= address <= address + size <= 0x2000:
        return False
    if source:
        memory[address-0x1000:address-0x1000+size] = c.string_at(source, size)
    return True

@Action
def action(_, kind, selector, data, size):
    actions.append(kind)
    return True  # Only the platform sink is substituted, never the CTR service.

lib.ctr_native_gsp_create.restype = c.c_void_p
lib.ctr_native_gsp_destroy.argtypes = [c.c_void_p]
lib.ctr_native_gsp_has_gpu_right.argtypes = [c.c_void_p]
lib.ctr_native_gsp_has_gpu_right.restype = c.c_bool
lib.ctr_native_gsp_dispatch.argtypes = [c.c_void_p, c.POINTER(c.c_uint32),
    c.c_size_t, c.c_uint32, c.c_uint32, c.c_void_p, Read, Read, Action,
    c.POINTER(c.c_uint32)]
runtime = lib.ctr_native_gsp_create()
assert runtime

def dispatch(request, mapped=0, tick=0):
    words = (c.c_uint32 * 64)(*request)
    signal = c.c_uint32()
    result = lib.ctr_native_gsp_dispatch(runtime, words, 64, mapped, tick,
                                         None, read, write, action, c.byref(signal))
    return result, list(words)

try:
    assert not lib.ctr_native_gsp_has_gpu_right(runtime)
    assert dispatch([0x160042, 0, 0, 0xffff8001])[1][:2] == [0x160040, 0]
    assert lib.ctr_native_gsp_has_gpu_right(runtime)
    assert dispatch([0x50200, 0, 0, 0x14001000, 0x14002000, 720, 1, 0, 0])[0] == 0
    assert dispatch([0x50200, 1, 0, 0x14003000, 0, 720, 1, 0, 0])[0] == 0
    result, words = dispatch([0x180000])
    assert result == 0 and words[:10] == [0x180240, 0,
        0x14001000, 0x14002000, 1, 720, 0x14003000, 0, 1, 720]
    assert dispatch([0x190000])[1][:2] == [0x190040, 0]
    assert actions[-1] == 5
    assert dispatch([0x170000])[1][:2] == [0x170040, 0]
    assert not lib.ctr_native_gsp_has_gpu_right(runtime)
    assert dispatch([0x170000])[1][:2] == [0x170040, 0]
    assert dispatch([0x180000])[1][2:6] == [0x14001000, 0x14002000, 1, 720]
    assert dispatch([0x160042, 0, 0, 0xffff8001])[1][:2] == [0x160040, 0]
    assert lib.ctr_native_gsp_has_gpu_right(runtime)
    assert dispatch([0x50200, 0, 0, 0x14009000, 0, 480, 2, 0, 0])[0] == 0
    assert dispatch([0x1A0000])[1][:2] == [0x1A0040, 0]
    assert 6 in actions
    assert dispatch([0x180000])[1][2:6] == [0x14001000, 0x14002000, 1, 720]
    assert dispatch([0x130042, 0, 0, 99])[0] >= 0
    struct.pack_into('<I7I', memory, 0x200, 0x101,
                     0, 0, 0, 0, 0, 0, 0)
    struct.pack_into('<7I', memory, 0x220,
                     1, 0x14004000, 0x14005000, 960, 0, 1, 0)
    result, words = dispatch([0x180000], mapped=0x1000)
    assert result == 0 and words[2:6] == [0x14004000, 0x14005000, 0, 960]
    assert memory[0x201] == 1  # Import does not consume the pending swap.
    assert dispatch([], mapped=0x1000, tick=1)[0] == 0
    assert memory[0x201] == 0
    assert dispatch([0x180000], mapped=0x1000)[1][2:6] == words[2:6]
    struct.pack_into('<I', memory, 0x200, 0x102)
    assert dispatch([0x180000], mapped=0x1000)[0] < 0
    print('production GSP capture current/pending/consumed/invalid tests passed')
finally:
    lib.ctr_native_gsp_destroy(runtime)
