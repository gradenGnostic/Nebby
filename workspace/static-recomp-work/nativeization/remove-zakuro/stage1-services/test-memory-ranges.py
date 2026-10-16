"""Exercise production native mapping metadata, not a shadow Rust map."""
import ctypes as c
import sys

lib = c.CDLL(sys.argv[1])
class Mapping(c.Structure):
    _fields_ = [(name, c.c_uint32) for name in
                ("base", "size", "physical", "permission", "state")]

lib.ctr_native_memory_create.argtypes = [c.c_uint32, c.c_uint32]
lib.ctr_native_memory_create.restype = c.c_void_p
lib.ctr_native_memory_destroy.argtypes = [c.c_void_p]
lib.ctr_native_memory_allocate.argtypes = [c.c_void_p, c.c_uint32, c.c_uint32]
lib.ctr_native_memory_allocate.restype = c.c_uint32
lib.ctr_native_memory_map.argtypes = [c.c_void_p] + [c.c_uint32] * 5
lib.ctr_native_memory_map.restype = c.c_bool
lib.ctr_native_memory_unmap.argtypes = [c.c_void_p, c.c_uint32, c.c_uint32]
lib.ctr_native_memory_unmap.restype = c.c_bool
lib.ctr_native_memory_query.argtypes = [c.c_void_p, c.c_uint32, c.POINTER(Mapping)]
lib.ctr_native_memory_query.restype = c.c_bool

owner = lib.ctr_native_memory_create(0x8000000, 0x4000000)
assert owner
try:
    backing = lib.ctr_native_memory_allocate(owner, 1, 0x5000)
    assert backing
    assert lib.ctr_native_memory_map(owner, 0x8000000, backing, 0x5000, 3, 5)
    # Protect a middle page: both surviving tails must keep correct metadata.
    assert lib.ctr_native_memory_map(owner, 0x8001000, backing + 0x1000, 0x1000, 0, 8)
    for address, physical, permission in ((0x8000000, backing, 3),
            (0x8001000, backing + 0x1000, 0),
            (0x8002000, backing + 0x2000, 3)):
        result = Mapping()
        assert lib.ctr_native_memory_query(owner, address, c.byref(result))
        assert result.physical + address - result.base == physical
        assert result.permission == permission
    # A partial unmap must not leave the old encompassing mapping behind.
    assert lib.ctr_native_memory_unmap(owner, 0x8003000, 0x1000)
    result = Mapping()
    assert not lib.ctr_native_memory_query(owner, 0x8003000, c.byref(result))
    assert lib.ctr_native_memory_query(owner, 0x8004000, c.byref(result))
    assert result.physical == backing + 0x4000 and result.permission == 3
finally:
    lib.ctr_native_memory_destroy(owner)
print("native mapping split/protection/unmap: PASS")
