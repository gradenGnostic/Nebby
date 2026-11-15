#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
"""Stage an ABI-audited experimental libc/std and build a no-assets libnx NRO.

Never edits installed toolchains or original runtime manifests/lockfiles.
All compilations are serial. Requires the pinned Rust nightly plus rust-src.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
from signatures import sources as signature_sources, schema as signature_schema

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
NIGHTLY = "nightly-2026-08-21"
SWITCH = 'all(target_os = "horizon", target_pointer_width = "64")'
NOT_SWITCH = f"#[cfg(not({SWITCH}))]"
HEADERS = """#define _GNU_SOURCE 1
#include <switch.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/_iovec.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netdb.h>
#include <dirent.h>
#include <pthread.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
"""
TYPES = {
    "dev_t": [], "ino_t": [], "blkcnt_t": [], "blksize_t": [],
    "off_t": [], "time_t": [], "suseconds_t": [], "clockid_t": [],
    "pthread_t": [], "pthread_key_t": [], "uid_t": [], "gid_t": [],
    "mode_t": [], "nlink_t": [], "sa_family_t": [], "socklen_t": [],
    "stat": "st_dev st_ino st_mode st_nlink st_uid st_gid st_rdev st_size st_atim st_mtim st_ctim st_blksize st_blocks st_spare4".split(),
    "timespec": ["tv_sec", "tv_nsec"], "timeval": ["tv_sec", "tv_usec"],
    "dirent": ["d_ino", "d_type", "d_name"],
    "sockaddr": ["sa_len", "sa_family", "sa_data"],
    "sockaddr_storage": ["ss_len", "ss_family"],
    "sockaddr_in": ["sin_len", "sin_family", "sin_port", "sin_addr", "sin_zero"],
    "sockaddr_in6": ["sin6_family", "sin6_port", "sin6_flowinfo", "sin6_addr", "sin6_scope_id"],
    "iovec": ["iov_base", "iov_len"],
    "msghdr": "msg_name msg_namelen msg_iov msg_iovlen msg_control msg_controllen msg_flags".split(),
    "hostent": "h_name h_aliases h_addrtype h_length h_addr_list".split(),
    "addrinfo": "ai_flags ai_family ai_socktype ai_protocol ai_addrlen ai_canonname ai_addr ai_next".split(),
    "pollfd": ["fd", "events", "revents"], "fd_set": [],
    "pthread_mutex_t": [], "pthread_mutexattr_t": [],
    "pthread_cond_t": [], "pthread_condattr_t": [],
    "pthread_rwlock_t": [], "pthread_rwlockattr_t": [],
    "pthread_attr_t": ["stackaddr", "stacksize", "schedparam", "detachstate"],
}
CONSTANTS = """AT_FDCWD AF_UNSPEC AF_UNIX AF_INET AF_INET6 FIONBIO SOL_SOCKET
SOCK_STREAM SOCK_DGRAM SOCK_CLOEXEC SO_ERROR SO_TYPE SO_REUSEADDR SO_KEEPALIVE
SO_BROADCAST SO_LINGER SO_SNDBUF SO_RCVBUF SO_SNDTIMEO SO_RCVTIMEO
MSG_OOB MSG_PEEK MSG_DONTROUTE MSG_WAITALL MSG_DONTWAIT MSG_NOSIGNAL
POLLIN POLLPRI POLLOUT POLLERR POLLHUP POLLNVAL POLLRDNORM POLLWRNORM
POLLRDBAND POLLWRBAND FD_SETSIZE CLOCK_REALTIME CLOCK_MONOTONIC CLOCK_BOOTTIME
PTHREAD_MUTEX_NORMAL PTHREAD_MUTEX_RECURSIVE PTHREAD_MUTEX_ERRORCHECK
O_RDONLY O_WRONLY O_RDWR O_APPEND O_CREAT O_TRUNC O_EXCL O_SYNC O_NONBLOCK O_CLOEXEC
SHUT_RD SHUT_WR SHUT_RDWR TCP_NODELAY TCP_MAXSEG TCP_KEEPIDLE TCP_KEEPINTVL TCP_KEEPCNT
IP_TOS IP_TTL IP_MULTICAST_IF IP_MULTICAST_TTL IP_MULTICAST_LOOP IP_ADD_MEMBERSHIP IP_DROP_MEMBERSHIP
IPV6_UNICAST_HOPS IPV6_MULTICAST_IF IPV6_MULTICAST_HOPS IPV6_MULTICAST_LOOP
IPV6_V6ONLY IPV6_JOIN_GROUP IPV6_LEAVE_GROUP EAI_AGAIN EAI_FAIL EAI_SYSTEM
DT_UNKNOWN DT_DIR DT_REG DT_LNK EINTR EAGAIN EINVAL ETIMEDOUT EBUSY ENOENT
_SC_PAGESIZE _SC_NPROCESSORS_ONLN""".split()


def run(command, *, log, env=None, cwd=ROOT):
    command = [str(x) for x in command]
    with log.open("a") as output:
        output.write("$ " + repr(command) + "\n")
        output.flush()
        subprocess.run(command, cwd=cwd, env=env, stdout=output, stderr=subprocess.STDOUT, check=True)


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"libc source drift: expected one occurrence: {old!r}")
    return text.replace(old, new)


def patch_libc(source, destination, constant_values):
    if source.resolve() == destination.resolve():
        raise RuntimeError("libc source must be outside the staging destination")
    pinned = {
        "src/unix/newlib/mod.rs": "6bbe0874c5d6f53ea2d9f2a7cb1b27bdb27b9b02704160e6133ea6e559ad66cd",
        "src/unix/newlib/horizon/mod.rs": "329f41f1703f318ea8999c2a9f48b953381e9a4fc388670ce69444ad7a32b122",
    }
    for relative, expected in pinned.items():
        if hashlib.sha256((source / relative).read_bytes()).hexdigest() != expected:
            raise RuntimeError(f"libc source not the audited 0.2.189: {relative}")
    if destination.exists():
        shutil.rmtree(destination)
    shutil.copytree(source, destination)
    path = destination / "src/unix/newlib/mod.rs"
    text = path.read_text()
    for name, old, new in [
        ("blkcnt_t", "i32", "c_long"), ("blksize_t", "i32", "c_long"),
        ("pthread_t", "c_ulong", "*mut c_void"), ("suseconds_t", "i32", "c_long"),
    ]:
        declaration = f"pub type {name} = {old};"
        text = replace_once(text, declaration,
            f"{NOT_SWITCH}\n{declaration}\n#[cfg({SWITCH})]\npub type {name} = {new};")
    text = replace_once(text, 'if #[cfg(any(target_os = "espidf"))] {',
        f'if #[cfg({SWITCH})] {{\n        pub type dev_t = c_short;\n        pub type ino_t = c_ushort;\n        pub type off_t = c_long;\n    }} else if #[cfg(any(target_os = "espidf"))] {{')
    text = replace_once(text, 'if #[cfg(target_os = "horizon")] {\n        pub type sa_family_t',
        f'if #[cfg({SWITCH})] {{\n        pub type sa_family_t = u8;\n    }} else if #[cfg(target_os = "horizon")] {{\n        pub type sa_family_t')
    sizes = dict(ATTR=24, MUTEX=12, MUTEXATTR=4, COND=16, CONDATTR=8, RWLOCK=16, RWLOCKATTR=0)
    size_branch = f'if #[cfg({SWITCH})] {{\n        const __PTHREAD_INITIALIZER_BYTE: u8 = 0;\n'
    size_branch += ''.join(f'        pub const __SIZEOF_PTHREAD_{name}_T: usize = {size};\n' for name, size in sizes.items())
    size_branch += '        pub const __SIZEOF_PTHREAD_BARRIER_T: usize = 20;\n    } else if #[cfg(target_os = "espidf")] {\n        const __PTHREAD_INITIALIZER_BYTE'
    text = replace_once(text, 'if #[cfg(target_os = "espidf")] {\n        const __PTHREAD_INITIALIZER_BYTE', size_branch)
    for name in ["pthread_attr_t", "pthread_mutex_t", "pthread_mutexattr_t", "pthread_cond_t", "pthread_condattr_t", "pthread_rwlock_t", "pthread_rwlockattr_t", "fd_set"]:
        text = replace_once(text, f"    pub struct {name} {{", f"    {NOT_SWITCH}\n    pub struct {name} {{")
    for name in ["PTHREAD_MUTEX_INITIALIZER", "PTHREAD_COND_INITIALIZER", "PTHREAD_RWLOCK_INITIALIZER"]:
        text = replace_once(text, f"pub const {name}:", f"{NOT_SWITCH}\npub const {name}:")
    text += f'\n#[cfg({SWITCH})]\nmod switch;\n#[cfg({SWITCH})]\npub use self::switch::*;\n'
    declaration = '    pub fn ioctl(fd: c_int, request: c_ulong, ...) -> c_int;'
    text = replace_once(text, declaration, f'    {NOT_SWITCH}\n{declaration}\n    #[cfg({SWITCH})]\n    pub fn ioctl(fd: c_int, request: c_int, ...) -> c_int;')
    path.write_text(text)
    horizon = destination / "src/unix/newlib/horizon/mod.rs"
    text = horizon.read_text()
    for name in ["hostent", "pollfd", "sockaddr", "sockaddr_storage", "sockaddr_in", "sockaddr_in6"]:
        text = replace_once(text, f"    pub struct {name} {{", f"    {NOT_SWITCH}\n    pub struct {name} {{")
    horizon.write_text(text)
    overlay = (HERE / "switch_libc.rs").read_text()
    overlay += '\ns! { pub struct fd_set { pub(crate) fds_bits: [c_ulong; 1] } }\n'
    # Every overridden constant is compiled from SDK headers. Existing definitions
    # remain intact for 3DS and every other target. Keep their declared Rust type.
    for name, value in constant_values.items():
        if name.startswith("_SC_"):
            # These now live in libc's newlib namespace; verify rather than
            # duplicate the re-export or break _SC_PAGE_SIZE's local alias.
            unistd = (destination / "src/new/newlib/unistd.rs").read_text()
            if not re.search(rf"pub const {name}: c_int = {value};", unistd):
                raise RuntimeError(f"SDK/libc sysconf constant mismatch: {name}")
            continue
        found_type = None
        for path in [destination / "src/unix/newlib/mod.rs", horizon, destination / "src/unix/mod.rs", destination / "src/new/newlib/unistd.rs"]:
            text = path.read_text()
            pattern = rf"(?m)^(\s*)pub const {name}: ([^=\n]+)= ([^;]+);"
            def substitute(match):
                nonlocal found_type
                found_type = match[2].strip()
                return f"{match[1]}{NOT_SWITCH}\n{match[0]}"
            text = re.sub(pattern, substitute, text)
            path.write_text(text)
        if found_type is None:
            found_type = "c_int"
        if name == "FIONBIO":
            found_type = "c_int"
        if name.startswith("POLL"):
            found_type = "c_short"
        overlay += f"pub const {name}: {found_type} = {value};\n"
    (destination / "src/unix/newlib/switch.rs").write_text(overlay)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=Path("/tmp/opencode/nebby-devkitpro"))
    parser.add_argument("--out", type=Path, default=ROOT / "build/switch/rust-experiment/abi-port")
    parser.add_argument("--libc-source", type=Path)
    args = parser.parse_args()
    out, sdk = args.out.resolve(), args.sdk.absolute()
    out.mkdir(parents=True, exist_ok=True)
    log = out / "build.log"
    log.write_text("")
    env = dict(os.environ, DEVKITPRO=str(sdk), DEVKITA64=str(sdk / "devkitA64"), CARGO_BUILD_JOBS="1")
    env["PATH"] = str(sdk / "devkitA64/bin") + ":" + str(sdk / "tools/bin") + ":" + env["PATH"]
    prefix = sdk / "devkitA64/bin/aarch64-none-elf-"
    cc, objcopy, ar = [str(prefix) + name for name in ["gcc", "objcopy", "ar"]]
    fingerprints = {}
    for relative in ["libnx/lib/libnx.a", "devkitA64/aarch64-none-elf/lib/pic/libsysbase.a",
                     "devkitA64/aarch64-none-elf/lib/pic/libpthread.a",
                     "devkitA64/aarch64-none-elf/lib/pic/libc.a",
                     "devkitA64/aarch64-none-elf/include/sys/_pthreadtypes.h",
                     "devkitA64/aarch64-none-elf/include/sys/_types.h",
                     "devkitA64/aarch64-none-elf/include/sys/stat.h",
                     "libnx/include/sys/socket.h", "libnx/include/netinet/in.h"]:
        fingerprints[relative] = hashlib.sha256((sdk / relative).read_bytes()).hexdigest()
    (out / "toolchain.json").write_text(json.dumps({
        "rustc": subprocess.check_output(["rustc", "+" + NIGHTLY, "-Vv"], text=True),
        "gcc": subprocess.check_output([cc, "--version"], text=True),
        "sdk_sha256": fingerprints,
    }, indent=2) + "\n")
    cflags = ["-O2", "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft", "-fPIE", "-D__SWITCH__", "-I" + str(sdk / "libnx/include")]
    source = args.libc_source or next((Path.home() / ".cargo/registry/src").glob("*/libc-0.2.189"))
    # Extract constants without executing target code.
    c = HEADERS + '\nconst uint64_t values[] __attribute__((section(".nebby_abi"))) = {\n'
    c += ",\n".join(f"(uint64_t)({name})" for name in CONSTANTS) + "\n};\n"
    (out / "constants.c").write_text(c)
    run([cc, *cflags, "-c", out / "constants.c", "-o", out / "constants.o"], log=log, env=env)
    run([objcopy, "--dump-section", f".nebby_abi={out}/constants.bin", out / "constants.o"], log=log, env=env)
    values = struct.unpack("<" + "Q" * len(CONSTANTS), (out / "constants.bin").read_bytes())
    constants = dict(zip(CONSTANTS, (v if v < 2**63 else v - 2**64 for v in values)))
    (out / "sdk-constants.json").write_text(json.dumps(constants, indent=2) + "\n")
    libc = out / "libc-0.2.189"
    patch_libc(source, libc, constants)
    spec = json.loads(subprocess.check_output(["rustc", "+" + NIGHTLY, "-Z", "unstable-options", "--print", "target-spec-json", "--target", "aarch64-nintendo-switch-freestanding"], env=env))
    spec.update({"target-family": ["unix"], "env": "newlib"})
    target = out / "aarch64-nintendo-switch-libnx.json"
    target.write_text(json.dumps(spec, indent=2) + "\n")
    env["CARGO_TARGET_DIR"] = str(out / "target")
    cargo = ["cargo", "+" + NIGHTLY]
    options = ["--target", target, "-Z", "json-target-spec", "-Z", "build-std=std,panic_abort", "--config", f'patch.crates-io.libc.path="{libc}"']
    # Build matching layout tables from one schema, including member sizes.
    c_expr, r_expr, labels = [], [], []
    for name, fields in TYPES.items():
        ctype = "struct " + name if fields or name in ["sockaddr_storage"] else name
        # fd_set and pthread types are typedefs despite having named fields.
        if name.startswith("pthread_") or name == "fd_set":
            ctype = name
        c_expr += [f"sizeof({ctype})", f"_Alignof({ctype})"]
        r_expr += [f"size_of::<libc::{name}>()", f"align_of::<libc::{name}>()"]
        labels += [f"sizeof({name})", f"alignof({name})"]
        for field in fields:
            c_expr += [f"offsetof({ctype}, {field})", f"sizeof((({ctype}*)0)->{field})"]
            r_expr += [f"offset_of!(libc::{name}, {field})", f"field_size!(libc::{name}, {field})"]
            labels += [f"offsetof({name},{field})", f"sizeof({name}.{field})"]
    c_expr += CONSTANTS
    r_expr += [f"libc::{name}" for name in CONSTANTS]
    labels += CONSTANTS
    c_signatures, rust_signatures = signature_sources()
    (out / "abi.c").write_text(HEADERS + c_signatures + '\nconst uint64_t nebby_abi[] __attribute__((section(".nebby_abi"))) = {\n' + ",\n".join(f"(uint64_t)({x})" for x in c_expr) + "\n};\n")
    run([cc, *cflags, "-c", out / "abi.c", "-o", out / "abi-c.o"], log=log, env=env)
    run([objcopy, "--dump-section", f".nebby_abi={out}/abi-c.bin", out / "abi-c.o"], log=log, env=env)
    probe = out / "probe"
    (probe / "src").mkdir(parents=True, exist_ok=True)
    (probe / "Cargo.toml").write_text(f'''[package]
name = "nebby-rust-runtime-probe"
version = "0.0.0"
edition = "2024"
[lib]
crate-type = ["staticlib"]
[dependencies]
libc = {{ path = {json.dumps(str(libc))} }}
[profile.dev]
panic = "abort"
debug = 0
[workspace]
''')
    rust = (HERE / "probe.rs").read_text() + rust_signatures
    rust += '''\nuse core::mem::{size_of, align_of, offset_of};
macro_rules! field_size { ($t:ty, $f:ident) => {{
    let v = core::mem::MaybeUninit::<$t>::uninit();
    let p = unsafe { core::ptr::addr_of!((*v.as_ptr()).$f) };
    const fn pointee_size<T>(_: *const T) -> usize { size_of::<T>() }
    pointee_size(p)
}}; }
'''
    rust += f'#[unsafe(no_mangle)]\n#[unsafe(link_section=".nebby_abi")]\npub static nebby_abi: [u64; {len(r_expr)}] = [\n'
    rust += ",\n".join(f"({x}) as u64" for x in r_expr) + "\n];\n"
    (probe / "src/lib.rs").write_text(rust)
    # Cargo can retain a path dependency fingerprint after a copytree replaces
    # registry files with their original timestamps. Force this package fresh.
    run([*cargo, "clean", "--manifest-path", probe / "Cargo.toml", "-p", "libc", "--target", target, "-Z", "json-target-spec"], log=log, env=env)
    run([*cargo, "build", "--manifest-path", probe / "Cargo.toml", *options], log=log, env=env)
    archive = out / "target" / target.stem / "debug/libnebby_rust_runtime_probe.a"
    members = subprocess.check_output([ar, "t", archive], text=True).splitlines()
    # The array may be in any codegen unit; extract sections from each probe unit.
    for member in members:
        if member.startswith("nebby_rust_runtime_probe") and member.endswith(".o"):
            obj = out / "abi-rust.o"
            obj.write_bytes(subprocess.check_output([ar, "p", archive, member]))
            binary = out / "abi-rust.bin"
            binary.unlink(missing_ok=True)
            run([objcopy, "--dump-section", f".nebby_abi={binary}", obj], log=log, env=env)
            if binary.exists():
                break
    expected, actual = [(out / f"abi-{name}.bin").read_bytes() for name in ["c", "rust"]]
    cv, rv = [struct.unpack("<" + "Q" * len(labels), data) for data in [expected, actual]]
    report = "field | SDK C | Rust | status\n" + "\n".join(f"{name} | {a} | {b} | {'PASS' if a == b else 'FAIL'}" for name, a, b in zip(labels, cv, rv)) + "\n"
    (out / "abi-comparison.txt").write_text(report)
    if expected != actual:
        raise RuntimeError("ABI mismatch: see " + str(out / "abi-comparison.txt"))
    print(f"ABI parity: {len(labels)} checks passed", flush=True)
    (out / "signature-audit.txt").write_text("SDK C and Rust libc compile-time signature assertions passed:\n" + "\n".join(name for name, _, _ in signature_schema()) + "\n")
    # Stage manifest + lockfile only; sources remain original read-only symlinks.
    runtime_original = ROOT / "workspace/static-recomp-work/nativeization/remove-zakuro/runtime"
    runtime = out / "runtime"
    runtime.mkdir(exist_ok=True)
    manifest = (runtime_original / "Cargo.toml").read_text()
    def absolute_dependency(match):
        return 'path = ' + json.dumps(str((runtime_original / match[1]).resolve()))
    manifest = re.sub(r'path = "([^"]+)"', absolute_dependency, manifest)
    (runtime / "Cargo.toml").write_text(manifest)
    shutil.copy2(runtime_original / "Cargo.lock", runtime / "Cargo.lock")
    if not (runtime / "src").exists():
        (runtime / "src").symlink_to(runtime_original / "src", target_is_directory=True)
    run([*cargo, "rustc", "--lib", "--crate-type", "staticlib", "--manifest-path", runtime / "Cargo.toml", *options], log=log, env=env)
    elf = ROOT / "build/switch/rust-runtime-probe.elf"
    nro = elf.with_suffix(".nro")
    run([cc, *cflags, "-specs=" + str(sdk / "libnx/switch.specs"), HERE / "probe_main.c", archive,
         "-L" + str(sdk / "libnx/lib"), "-Wl,--gc-sections", "-Wl,--undefined=__nx_heap_size",
         "-Wl,-Map=" + str(out / "probe.map"),
         "-Wl,--start-group", "-lnx", "-lpthread", "-lm", "-lc", "-Wl,--end-group", "-o", elf], log=log, env=env)
    for symbol in ["pthread_mutex_lock", "pthread_cond_timedwait", "__libc_cond_wait", "__syscall_cond_wait"]:
        run([str(prefix) + "objdump", "-d", "--disassemble=" + symbol, elf], log=log, env=env)
    # Ryubing 1.3.3 dereferences an absent NACP section while loading homebrew;
    # always attach NACP metadata rather than relying on the optional default.
    nacp = elf.with_suffix(".nacp")
    run([sdk / "tools/bin/nacptool", "--create", "Nebby Rust std Probe", "Nebby", "0.1.0", nacp], log=log, env=env)
    run([sdk / "tools/bin/elf2nro", elf, nro, "--nacp=" + str(nacp)], log=log, env=env)
    run(["python3", ROOT / "tools/switch/validate_nro.py", nro, "--elf", elf], log=log, env=env)
    print(f"Built {nro}; NOT executed. Logs: {log}")


if __name__ == "__main__":
    main()
