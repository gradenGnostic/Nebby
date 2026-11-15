# SPDX-License-Identifier: MIT OR Apache-2.0
"""One signature schema compiled against SDK declarations and Rust libc items."""
STRUCTS = set("stat dirent timespec timeval sockaddr msghdr iovec pollfd".split())
SCALARS = {"int": "libc::c_int", "char": "libc::c_char", "void": "libc::c_void"}


def ctype(kind):
    for prefix in ["mut ", "const "]:
        if kind.startswith(prefix):
            return ("const " if prefix == "const " else "") + ctype(kind[len(prefix):]) + " *"
    return "struct " + kind if kind in STRUCTS else kind


def rtype(kind):
    for prefix in ["mut ", "const "]:
        if kind.startswith(prefix):
            return "*" + prefix + rtype(kind[len(prefix):])
    if kind == "start_fn":
        return 'extern "C" fn(*mut libc::c_void) -> *mut libc::c_void'
    if kind == "dtor_fn":
        return 'Option<unsafe extern "C" fn(*mut libc::c_void)>'
    return SCALARS.get(kind, "libc::" + kind)


def schema():
    entries = []
    def add(name, result, *args):
        entries.append((name, result, args))
    add("stat", "int", "const char", "mut stat")
    add("fstat", "int", "int", "mut stat")
    add("lseek", "off_t", "int", "off_t", "int")
    add("read", "ssize_t", "int", "mut void", "size_t")
    add("write", "ssize_t", "int", "const void", "size_t")
    add("close", "int", "int")
    add("open", "int", "const char", "int", "...")
    add("ioctl", "int", "int", "int", "...")
    add("fcntl", "int", "int", "int", "...")
    add("opendir", "mut DIR", "const char")
    add("readdir", "mut dirent", "mut DIR")
    add("closedir", "int", "mut DIR")
    add("clock_gettime", "int", "clockid_t", "mut timespec")
    add("gettimeofday", "int", "mut timeval", "mut void")
    add("nanosleep", "int", "const timespec", "mut timespec")
    add("pthread_self", "pthread_t")
    add("pthread_create", "int", "mut pthread_t", "const pthread_attr_t", "start_fn", "mut void")
    add("pthread_join", "int", "pthread_t", "mut mut void")
    add("pthread_detach", "int", "pthread_t")
    add("pthread_attr_getstacksize", "int", "const pthread_attr_t", "mut size_t")
    add("pthread_attr_setstacksize", "int", "mut pthread_attr_t", "size_t")
    add("pthread_attr_setdetachstate", "int", "mut pthread_attr_t", "int")
    add("pthread_key_create", "int", "mut pthread_key_t", "dtor_fn")
    add("pthread_key_delete", "int", "pthread_key_t")
    add("pthread_getspecific", "mut void", "pthread_key_t")
    add("pthread_setspecific", "int", "pthread_key_t", "const void")
    for name in ["attr", "mutexattr", "condattr"]:
        for action in ["init", "destroy"]:
            add(f"pthread_{name}_{action}", "int", f"mut pthread_{name}_t")
    add("pthread_mutexattr_settype", "int", "mut pthread_mutexattr_t", "int")
    add("pthread_condattr_setclock", "int", "mut pthread_condattr_t", "clockid_t")
    for name in ["mutex", "cond", "rwlock"]:
        add(f"pthread_{name}_init", "int", f"mut pthread_{name}_t", f"const pthread_{name}attr_t")
        add(f"pthread_{name}_destroy", "int", f"mut pthread_{name}_t")
    for action in ["lock", "trylock", "unlock"]:
        add("pthread_mutex_" + action, "int", "mut pthread_mutex_t")
    for action in ["signal", "broadcast"]:
        add("pthread_cond_" + action, "int", "mut pthread_cond_t")
    add("pthread_cond_wait", "int", "mut pthread_cond_t", "mut pthread_mutex_t")
    add("pthread_cond_timedwait", "int", "mut pthread_cond_t", "mut pthread_mutex_t", "const timespec")
    add("connect", "int", "int", "const sockaddr", "socklen_t")
    add("poll", "int", "mut pollfd", "nfds_t", "int")
    # libc currently does not expose newlib recvmsg/sendmsg; no invented binding.
    return entries


def sources():
    c = "typedef void *(*start_fn)(void *);\ntypedef void (*dtor_fn)(void *);\n"
    rust = "\n"
    for name, result, args in schema():
        c += f"typedef {ctype(result)} (*audit_{name})({', '.join(map(ctype, args)) or 'void'});\n"
        c += f'_Static_assert(__builtin_types_compatible_p(__typeof__(&{name}), audit_{name}), "signature {name}");\n'
        rust_args = [rtype(arg) if arg != "..." else "..." for arg in args]
        rust += f'const _: unsafe extern "C" fn({", ".join(rust_args)}) -> {rtype(result)} = libc::{name};\n'
    return c, rust
