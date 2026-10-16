"""Production error-applet lifecycle; only host acknowledgment is substituted."""
import ctypes as c
import struct
import sys

lib = c.CDLL(sys.argv[1])
Read = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.c_uint32, c.c_void_p, c.c_size_t)
Present = c.CFUNCTYPE(c.c_bool, c.c_void_p, c.c_uint32, c.c_int32,
                     c.POINTER(c.c_uint16), c.c_size_t)
memory = bytearray(0x8000)
calls = []
acknowledge = False

@Read
def read(_, address, output, size):
    if not 0x1000 <= address <= address + size <= 0x9000:
        return False
    if output:
        c.memmove(output, bytes(memory[address-0x1000:address-0x1000+size]), size)
    return True

@Read
def write(_, address, source, size):
    if not 0x1000 <= address <= address + size <= 0x9000:
        return False
    if source:
        memory[address-0x1000:address-0x1000+size] = c.string_at(source, size)
    return True

@Present
def present(_, kind, code, message, length):
    calls.append((kind, code & 0xffffffff,
                  c.string_at(message, length*2).decode('utf-16-le')))
    return acknowledge

lib.ctr_native_services_create.argtypes = [c.c_uint32]*3 + [c.c_uint64]
lib.ctr_native_services_create.restype = c.c_void_p
lib.ctr_native_services_destroy.argtypes = [c.c_void_p]
lib.ctr_native_services_set_error_presenter.argtypes = [c.c_void_p, c.c_void_p, Present]
lib.ctr_native_services_set_error_presenter.restype = c.c_bool
lib.ctr_native_services_dispatch.argtypes = [c.c_void_p, c.c_uint32,
    c.POINTER(c.c_uint32), c.c_size_t, c.c_void_p, Read, Read, c.c_uint32]
runtime = lib.ctr_native_services_create(2, 1, 0, 123)
assert runtime

def dispatch(request):
    words = (c.c_uint32*64)(*request)
    result = lib.ctr_native_services_dispatch(runtime, 2, words, 64,
                                              None, read, write, 0x1100)
    return result, list(words)

def receive(command=0xD0080, size=0x1000):
    struct.pack_into('<II', memory, 0x100, (size << 14)|2, 0x4000)
    return dispatch([command, 0x300, size])

try:
    assert dispatch([0x20080, 0x300, 0])[0] == 0
    assert dispatch([0x30040, 0])[0] == 0
    receive()  # Consume the initial application wakeup, if pending.
    assert dispatch([0x180040, 0x406])[0] == 0
    payload = bytearray(0xF80)
    struct.pack_into('<II', payload, 0, 1, 0xC9411002)
    message = 'Wireless communication is unavailable.'.encode('utf-16-le')
    payload[12:12+len(message)] = message
    payload[0xF70:0xF74] = bytes([255])*4
    memory[0x1000:0x1F80] = payload
    start = [0x1E0084, 0x406, 0xF80, 0, 0, 0x3E00002, 0x2000]
    assert dispatch(start)[0] < 0  # No host presenter: never fake acknowledgment.
    assert lib.ctr_native_services_set_error_presenter(runtime, None, present)
    for slot, invalid in [(1, 0x401), (2, 0xF7F), (3, 0x10),
                          (4, 123), (5, 2), (6, 0xFFFFF000)]:
        bad = list(start)
        bad[slot] = invalid
        assert dispatch(bad)[0] < 0 and not calls
    assert dispatch(start)[0] < 0  # Host failure leaves lifecycle retryable.
    assert receive()[1][1] == 0xC8A0CFFC
    acknowledge = True
    memory[0x1000] = 5  # Never silently accept an EULA.
    before = len(calls)
    assert dispatch(start)[0] < 0 and len(calls) == before
    memory[0x1000] = 1
    assert dispatch(start)[1][:2] == [0x1E0040, 0]
    assert calls[-1] == (1, 0xC9411002, 'Wireless communication is unavailable.')
    assert dispatch(start)[0] < 0  # Cannot overwrite a pending response.
    struct.pack_into('<II', memory, 0x100, 2, 0x4000)
    assert dispatch([0xD0080, 0x300, 0x1000])[0] < 0  # Must retain response.
    payload[0xF70:0xF74] = bytes(4)
    for command, size in [(0xE0080, 16), (0xE0080, 0x1000), (0xD0080, 0x1000)]:
        result, words = receive(command, size)
        assert result == 0 and words[1:5] == [0, 0x406, 10, min(size, 0xF80)]
        assert words[6:9] == [0, (size << 14)|2, 0x4000]
        assert memory[0x3000:0x3000+min(size, 0xF80)] == payload[:size]
        if size > 0xF80:
            assert memory[0x3F80:0x4000] == bytes(0x80)
    assert receive()[1][1] == 0xC8A0CFFC
    assert dispatch([0x90040, 0x406])[1][2] == 0
    print('production error applet acknowledgment/exit/glance/EULA rejection passed')
finally:
    lib.ctr_native_services_destroy(runtime)
