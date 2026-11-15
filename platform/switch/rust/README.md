# Isolated Switch Rust std experiment

Build from the repository root:

```sh
python3 platform/switch/rust/build_probe.py
```

Requirements: `nightly-2026-08-21` with `rust-src`, libc **0.2.189** in the
Cargo registry cache (or `--libc-source PATH`), and the SDK at
`/tmp/opencode/nebby-devkitpro` (or `--sdk PATH`). The script uses one compile
job and does not run an emulator.

Outputs:

- `build/switch/rust-runtime-probe.nro` and `.elf`
- `build/switch/rust-experiment/abi-port/build.log`
- `build/switch/rust-experiment/abi-port/abi-comparison.txt`
- `build/switch/rust-experiment/abi-port/signature-audit.txt`
- `build/switch/rust-experiment/abi-port/toolchain.json`
- The actual runtime archive under
  `build/switch/rust-experiment/abi-port/target/aarch64-nintendo-switch-libnx/debug/`

## What is adapted

`build_probe.py` verifies pinned upstream libc source hashes, copies the whole
crate including its license files, and applies changes **only to the copy**.
Every changed upstream definition is conditional on 64-bit Horizon; the
original 3DS and other platform branches remain intact. `switch_libc.rs` supplies
the 64-bit libnx layouts. The script also derives the audited constants from
compiled SDK headers instead of inheriting the 3DS values. The recorded SDK
hashes identify which header/library revision was used.

The adaptation covers:

- newlib filesystem scalar types, `stat` offsets, `dirent` and its member sizes;
- `off_t`, `time_t`, `suseconds_t`, `clockid_t`, `timespec`, `timeval`;
- pointer-valued `pthread_t`, key types, real mutex/condition/rwlock storage,
  attributes, alignment, initializers, and thread-attribute fields;
- BSD/libnx IPv4 socket layout, libnx's **length-byte-free IPv6** layout,
  socket storage, hostent/addrinfo, iovec/msghdr, pollfd, fd_set;
- selected filesystem, errno, pthread, clock, poll and socket constants;
- libnx `ioctl(int, int, ...)`, which differs from the inherited newlib
  declaration with an unsigned-long request parameter.

The C and Rust tables come from a shared explicit schema and compare sizes,
alignments, field offsets, field widths and constants. Function signatures
from `signatures.py` are independently asserted against SDK declarations in C
and against libc function items in Rust. `DIR` is deliberately opaque in Rust:
only pointers cross the boundary. SDK-declared signatures do not prove that
every function is implemented or works on a running Switch.

The implemented audit has **294 layout/constant comparisons and 49 paired
function-signature assertions**. All original measured mismatches are included
and pass, including stat's equal-size-but-wrong-offset failure and all measured
pthread sizes. Initializer values follow the SDK macros: normal mutex type 0,
zero lock words, and condition clock `CLOCK_REALTIME` (1) with a zero wait word.

The main runtime manifest and lockfile are staged with absolute dependency
paths and a read-only-by-convention source symlink. Original runtime manifests,
sources, 3dsrecomp, and installed Rust toolchains are not patched.

## What the NRO actually tests when run

The C/libnx entry point calls a Rust staticlib. It emits
`NEBBY_RUST_STD_PROBE` markers via `svcOutputDebugString` for:

1. allocation and a randomized HashMap, exercising std's pthread-backed TLS;
2. creating its own directory/file, write, stat length, readback, read_dir,
   unlink and directory removal;
3. Instant, exclusive Mutex locking/try_lock, and a 25 ms Condvar timed wait
   with a measured lower bound, followed by notify and relock operations;
4. `ALL PASS`, then a C `result=0` marker.

The file is only the probe's own
`sdmc:/switch/nebby-rust-std-probe/roundtrip.tmp`; directory entries are not
logged. The probe creates no extra threads. A panic hook logs assertions, and
filesystem errors produce `FAIL` rather than a fabricated success.

`probe_main.c` supplies a real entropy adapter using libnx's OS-seeded ChaCha
`randomGet`; invalid flags fail. Its limited `sysconf` implements only the
platform's 4096-byte page size; unsupported requests fail with EINVAL. Mutex
and condition functions resolve to devkitA64's `libsysbase` pthread
implementation and libnx locking services (selected by `switch.specs`), not
success-returning shims. `probe.map` records their defining archive members.

## Remaining scope

Building and NRO structural validation are not execution results. Parent-led
emulator/hardware execution must establish whether all PASS markers appear.
This is not a claim that the full runtime composition is usable.

Not validated by this probe: thread creation/join and contention between
threads, TLS destructors on thread exit, network traffic and std socket
initialization semantics, unsupported POSIX filesystem operations, process
creation, signals, unwinding/backtraces, termios, and the complete libc API.
The inherited `PTHREAD_STACK_MIN` has no corresponding SDK macro and remains
outside the audited constants. `msghdr` has a verified layout, but missing
upstream newlib sendmsg/recvmsg Rust declarations were not invented.

The original runtime still requests `recomp-abi`'s `load` feature. Its dynamic
platform-service binding must be replaced separately for full static Switch
composition; building an archive does not resolve that integration.

See `TOOLCHAIN_INVESTIGATION.md` for the earlier unadapted ABI measurements.
