# Moon native ABI4 diagnostic

This is a Horizon/libnx host for the **existing** generated Moon C image. Its
console is an execution diagnostic, not game graphics. It stops at the first
unported 3DS SVC, generated unwind, unsupported instruction, missing entry, or
guest memory fault. It does not implement a 3DS kernel or fabricate successful
service results. In particular, `Host.interpret` logs and stops immediately.

## Assets

From the repository root:

```sh
python3 tools/switch/stage_moon.py '/path/to/main.fully-decrypted.cxi'
```

The default output is the gitignored `build/switch/assets/pokemon_moon`;
`--output DIR` changes it. `--profile FILE` selects the host validation profile.
Copy the three output files to `sdmc:/switch/nebby/pokemon_moon/`.
Only decompressed ExeFS `.code`, segment metadata, and a manifest are staged.
RomFS, the full CXI, and saves are not copied or modified. The current code image
is 5,713,920 bytes. The harness independently checks its compiled-in Moon
program ID and code SHA-256, exact file sizes, mapping permissions, alignment,
overlap, allocation limits, and entry/stack coverage before executing.

The staging parser follows `workspace/tools/external/3dsrecomp/src/rom.rs`:
bare NCCH, encryption flags, program ID, ExeFS `.code`, backwards LZSS, and
SHA-256 of the complete decompressed code buffer. Region layout follows
`runtime/src/process/image.rs`: segment file offsets advance by mapped pages,
copy lengths use real segment sizes, BSS follows the data pages, and the stack
uses the exheader size (minimum 16 KiB) and profile stack top.

`segments.bin` is little endian, with no native structure padding:

| Offset | Contents |
|---|---|
| 0 | 8 bytes `NBYMOON1` |
| 8 | u32 version = 1 |
| 12 | u32 segment count (4–5) |
| 16 | u64 program ID |
| 24 | u32 entry |
| 28 | u32 stack top |
| 32 | u32 complete `code.bin` byte length |
| 36 | u32 reserved = 0 |
| 40 | 32 raw SHA-256 bytes |
| 72 | Records: six u32 values each: guest address, mapped size, code offset, copy size, permissions, reserved = 0 |

Permissions are read=1, write=2, execute=4. Zero-fill regions have copy size 0.
Guest mappings are limited to `[0x00100000, 0x10000000)` and a combined 64 MiB.
Code/rodata are read-only in the generated ABI4 page tables.
The primary TLS pointer and zeroed writable 4 KiB page at `0x1ff82000` match
the existing native process owner's thread layout. This narrow diagnostic does
not install the full native kernel's shared pages or physical-memory regions;
a fault there is an incomplete bootstrap boundary, not a GPU failure.

## Linking

Compile `main.c` and `input.c` with `-D__SWITCH__`, the libnx include directory,
and the existing generated `code/` include directory. Use `-Wno-unused-function`
when enabling `-Werror`: the unmodified generated `recomp.h` defines a static
VFP helper that is unused by the host. Link libnx/libm and **all** existing
generated C objects, `entries.c`, and `code/hand/native_input.c` from:

```
data/builds/0004000000175E00/recomp/35dcbae1554b911e0402c196fbce12f2f394075f01ee5c1bc3d24fdcca1ecb0f/code/
```

The full static tables are required: 188,195 main entries and 115 module
descriptors. Main lookup uses binary search and verifies table ordering before
execution. Module lookup uses the existing relocation base pointers, only when
nonzero; there is no simulated module loader. No interpreter or alternate
recompiler should be linked. Stack, registers, VFP state, and the 4 KiB page
tables use the generated ABI4 `Context` directly.

## Evidence and boundaries

Logs go to `svcOutputDebugString`, the diagnostic console, and append to
`sdmc:/switch/nebby/moon-native.log`. The application never writes a save.

- `MOON_ASSETS_VALID`: exact profile identity/hash validated on-device.
- `MOON_NATIVE_BEGIN`: reports real linked main/module counts and initial PC/SP.
- `MOON_DISPATCH`: increments immediately before invoking a generated `Code`
  pointer. This counts outer host dispatch calls, **not guest instructions** or
  internal direct generated calls. `lookups` counts actual host lookup attempts,
  including generated indirect calls.
- `MOON_RETURN`: reports the actual ABI exit, PC, and remaining budget.
- `MOON_STOP kind=unsupported-native-service`: real SVC number, known name when
  available, resume PC, argument registers, and actual counters. `MOON_SVC_SITE`
  records the SVC instruction site based on ARM/Thumb state. No SVC is handled.
- `MOON_LOOKUP_MISS`: exact unresolved generated address.
- Other `MOON_STOP` kinds distinguish memory access faults (with address/width),
  unsupported opcodes (with address/opcode), unwind, diagnostic budget, and exit.
  Fault logs include the last outer entry and ABI PC; generated code need not
  update r15 for every instruction, so a memory-fault PC is not an instruction
  trace. `MOON_REGS` adds SP/LR, Thumb state, and generated call depth.

The first SVC can only be established from execution logs. A first
`GetSystemInfo`/`GetProcessInfo` would mean the native 3DS process/kernel service
port is the next blocker, not successful game startup. Continuing requires real
kernel/process/service implementations with correct guest semantics. The
harness intentionally stops before that work. A maximum of 100 generated
100,000-budget slices also prevents endless diagnostic execution.

Input uses libnx PadState and the existing `pc_input_*` interface: 3DS HID button
bits A/B/Select/Start/Right/Left/Up/Down/R/L/X/Y, normalized left-stick axes,
GFL2 vector bits Left=1, Right=2, Up=4, Down=8, and 20/5 repeat cadence. The
existing hand override remains responsible for conversion to GFL2 button masks.
Snapshots occur per diagnostic slice; a future gameplay host must schedule them
per gameplay tick. Press + to leave the stopped diagnostic.

Both host source files have been compiled with the actual staged devkitA64 and
libnx headers. That compilation is not evidence of Switch hardware execution;
the on-device log is required for an execution claim.

## Verified emulator execution

Ryubing 1.3.3 (OpenGL) executed the diagnostic against the owned Moon image.
Observed markers, in order: `MOON_ASSETS_VALID`, `MOON_MAP` for all five
segments, `MOON_TLS`, `MOON_NATIVE_BEGIN` (188,195 entries / 115 modules),
`MOON_DISPATCH count=1 pc=00100000`, then `MOON_RETURN exit=1 budget=3078` and
`MOON_STOP kind=unsupported-native-service svc=0x21` at `pc=00105560`. The
`MOON_SVC_SITE` and register values identify the actual guest instruction site.
The cosmetic window screenshot is
`build/switch/logs/pokemon_moon-20261113-150500/window-45.png`.

**ABI continuation semantics:** an ABI-4 generated function can return with
`EXIT_NONE` after `RETURN_TO`, and `EXIT_BUDGET` can return at a mid-function
label. Both mean "resume at `r15`", not failure. The harness dispatches the
containing generated function for those addresses (the entry table includes
those labels). `EXIT_UNWIND` and unknown exit codes remain fatal diagnostics.
This matches the desktop runtime's `execute_slice` behavior for `Stop::Left`.
