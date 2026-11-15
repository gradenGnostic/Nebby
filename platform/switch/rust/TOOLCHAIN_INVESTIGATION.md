# Rust `std` on Switch: isolated investigation

**Follow-up:** `README.md`, `build_probe.py`, `switch_libc.rs`, and the probe
sources implement the subsequent isolated 64-bit ABI adaptation. The result
below documents the original, unadapted experiment; use the follow-up's
`abi-port/` reports for current parity and build evidence.

## Result

The existing `pokemon3ds-runtime` **type-checks and compiles to an AArch64
static archive** using Rust `nightly-2026-08-21`, an experimental Unix/newlib
Switch target, and a one-constant libc patch. **This is not a usable runtime
toolchain:** the selected libc definitions have demonstrated ABI mismatches
against the installed Switch SDK. No final executable link or hardware run was
performed.

The investigation used one Cargo build job. Existing runtime, 3dsrecomp, and
installed Rust toolchain sources were not patched. All experimental sources,
targets, build products, and logs are in `build/switch/rust-experiment/`.

## Compile experiment

The target JSON was generated from:

```sh
rustc +nightly-2026-08-21 -Z unstable-options --print target-spec-json \
  --target aarch64-nintendo-switch-freestanding
```

Only `"target-family": ["unix"]` and `"env": "newlib"` were added. This
selects std's Unix allocator, filesystem, pthread synchronization, and TLS
implementations and avoids `restricted_std` through the existing
Nintendo/newlib condition. It does not supply native Switch implementations.

The initial runtime check then fails with one std error: libc lacks `AT_FDCWD`
at `std/src/sys/fs/unix.rs:1911`. An isolated copy of libc 0.2.189 adds
`pub const AT_FDCWD: c_int = -2;`, matching devkitA64's
`sys/_default_fcntl.h`. This fixes compilation, not ABI compatibility.

From the repository root, the successful commands were:

```sh
export CARGO_BUILD_JOBS=1
export CARGO_TARGET_DIR="$PWD/build/switch/rust-experiment/target"
target="$PWD/build/switch/rust-experiment/aarch64-nintendo-switch-newlib.json"
libc="$PWD/build/switch/rust-experiment/libc-0.2.189"
runtime=workspace/static-recomp-work/nativeization/remove-zakuro/runtime/Cargo.toml

cargo +nightly-2026-08-21 check --manifest-path "$runtime" \
  --target "$target" -Z json-target-spec -Z build-std=std,panic_abort \
  --config "patch.crates-io.libc.path=\"$libc\""

cargo +nightly-2026-08-21 rustc --lib --crate-type staticlib \
  --manifest-path "$runtime" --target "$target" \
  -Z json-target-spec -Z build-std=std,panic_abort \
  --config "patch.crates-io.libc.path=\"$libc\""
```

These direct reproduction commands can add a `[[patch.unused]]` entry to the
runtime's Cargo.lock, because its ordinary dependency graph does not use libc
but the build-std graph does. That generated entry was removed after the
experiment. A reusable build driver should stage the runtime manifest/lockfile
and use absolute dependency paths rather than modify its original lockfile.

Evidence:

- `runtime-unix-newlib-check.log`: the single `AT_FDCWD` error.
- `runtime-unix-newlib-patched-check.log`: successful check of the actual
  `recomp3ds`, `recomp-abi`, and `pokemon3ds-runtime` crates.
- `runtime-staticlib-build.log`: successful actual static archive compilation.
- `target/aarch64-nintendo-switch-newlib/debug/libpokemon3ds_runtime.a`:
  experimental archive; must not be shipped as a validated runtime.

`--crate-type staticlib` must be a **Cargo** option to `cargo rustc`, not placed
after `--`; otherwise Cargo does not prepare the dependency rlibs correctly.

## Measured ABI blocker

libc 0.2.189's `src/unix/newlib/mod.rs` selects `horizon` before checking
`target_arch = "aarch64"`. The selected file explicitly identifies itself as
“ARMv6K Nintendo 3DS C Newlib definitions.” Using the other aarch64 module
alone would not constitute an audited Switch port either.

The experiment compiled matching C and Rust constant tables and extracted
their `.nebby_abi` ELF sections. The C side used the installed SDK at
`/tmp/opencode/nebby-devkitpro`, including libnx's header override directory.
The Rust side used the experimentally selected libc. Thus these are measured
target layouts, not assumptions based on host sizes.

| ABI field | devkitA64/libnx C | experimental Rust libc |
| --- | ---: | ---: |
| `sizeof(dev_t)` | 2 | 4 |
| `sizeof(ino_t)` | 2 | 4 |
| `sizeof(blkcnt_t)` | 8 | 4 |
| `sizeof(blksize_t)` | 8 | 4 |
| `sizeof(stat)` | 104 | 104 |
| `offsetof(stat, st_size)` | 16 | 24 |
| `offsetof(stat, st_atim)` | 24 | 32 |
| `offsetof(stat, st_blocks)` | 80 | 84 |
| `sizeof(sa_family_t)` | 1 | 2 |
| `sizeof(sockaddr)` | 16 | 28 |
| `offsetof(sockaddr, sa_family)` | 1 | 0 |
| `sizeof(pthread_mutex_t)` | 12 | 40 |
| `sizeof(pthread_cond_t)` | 16 | 48 |
| `sizeof(pthread_attr_t)` | 24 | 56 |
| `AF_INET6` | 28 | 23 |

In particular, checking only `sizeof(stat)` would miss invalid field offsets.
Filesystem metadata, synchronization initialization, thread attributes, and
networking cannot be trusted with these definitions.

Sources/results: `abi.c`, `abi-probe/`, `abi-c.o`, `abi-rust.o`, and
`abi-comparison.txt` under the experiment directory.

## Native services and linking

`runtime-undefined-symbols.log` records `nm -u` on the actual runtime archive.
`native-symbols-absent-from-sdk.txt` subtracts symbols defined by that archive,
libnx, and devkitA64's top-level static libraries. Missing symbols include
`getrandom`, `sysconf`, `fchmodat`, `pread`, `pwrite`, `pipe`, and the
`dlopen`/`dlsym`/`dlerror`/`dlclose` family. There are also unused-capability
and unwinding symbols. This is an archive inventory, **not** proof that every
listed symbol is required by a final garbage-collected executable.

The runtime's `recomp-abi` dependency explicitly enables `load`, bringing in
libloading. Removing dynamic platform-service loading and supplying static
bindings is separate integration work. A libc ABI correction does not resolve
this requirement.

## Reusable toolchain requirement

The next real deliverable is a pinned **Switch/libnx std port**, comprising:

1. A target spec and libc bindings audited against the pinned devkitA64/libnx
   ABI, including stat/dirent, socket types/constants, pthread types,
   attributes, initializers, and errno/TLS behavior.
2. Matching std adaptations or deliberate unsupported-operation behavior for
   absent POSIX functions, plus Switch entropy/time/thread/TLS support.
   Adding declarations or successful archive compilation is insufficient.
3. A static runtime/service bridge that avoids the current dynamic-loader
   dependency on Switch.
4. A C++/libnx final-link smoke executable that exercises Rust allocation,
   HashMap/TLS, Mutex/Condvar, thread creation/join, filesystem metadata and
   directory reading, followed by hardware validation.

This is a bounded platform/toolchain port, not a target-JSON-only fix.

## External references investigated

- Upstream target documentation describes the built-in target as a pure-Rust
  freestanding tier-3 target, not a libnx/newlib std distribution:
  <https://doc.rust-lang.org/rustc/platform-support/aarch64-nintendo-switch-freestanding.html>
- `aarch64-switch-rs/nx` provides its own Rust OS support rather than a drop-in
  std-backed libnx runtime: <https://github.com/aarch64-switch-rs/nx>.
- FlashNX describes a hybrid C++/Rust std-via-newlib build and additional
  hardware failures in TLS/HashMap, pthread-backed JPEG workers, and directory
  reading: <https://github.com/Jonathan8520/FlashNX/blob/main/DEVELOPMENT.md>.
  It is useful integration evidence, not validation of the ABI used here.

No independently validated maintained drop-in libnx std toolchain was
established during this investigation.
