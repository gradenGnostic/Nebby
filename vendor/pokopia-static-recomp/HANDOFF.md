# Pokopia native — HANDOFF (read this first)

**Status: the statically recompiled Pokémon Pokopia runs as native x86-64 Linux code, boots through Horizon,
initialises NVN2/Vulkan, translates real game shaders, and renders a genuine game frame — the Ditto loading
screen.** Everything below is verified by running the executable unless marked "(hypothesis)".

The project is moving to a stronger PC. This file is the entry point; `POKOPIA_STATIC_RECOMP.md` in the same
folder has the full engineering history (phases A–E, every fix with its evidence).

---

## 1. What is in this archive

```
README-HANDOFF.md            this file (package root)
pokopia-static-recomp/       the project: DKB fork + runtime patches + tools + shader translator source
build/                       the workspace build: dkb (!), objects, libtotkrt.a, shader cache, logs
generated/                   the full lift, 331 C chunks (main/subsdk0/sdk)
decomp/                      decompressed main/sdk sections used by the analysis tools
romfs/                       romfs.bin (6.8 GB) + index.json — the game data the runtime reads
libs/                        empty libopus/libvpx archives the link needs
exefs/                       the game's ExeFS (main, main.npdm, rtld, sdk, subsdk0) — update 655360
dotnet10/                    .NET 10 SDK, needed only to rebuild the shader translator
refs/pokopia-native/         xFractals' Pokopia-native reference checkout (update 327680 — offsets differ!)

After extracting, the workspace root is the directory that holds `build/`, `generated/`, `romfs/`, ...
and the project lives in `pokopia-static-recomp/`.
```

Large paths and what they cost:

| Path | Size | What it is |
|---|---|---|
| `generated/` | 807 MB | the full lift: 331 C chunks for main/subsdk0/sdk (200,431 functions) |
| `build/obj/` | 279 MB | compiled objects (422) — **do not lose this**, it saves a 48-minute compile |
| `build/dkb` | 205 MB | the native executable |
| `romfs/romfs.bin` | 6.8 GB | the game's RomFS packed into the flat image the runtime reads (+ index.json) |
| `decomp/` | 67 MB | decompressed main/sdk text/rodata/data (used by the analysis tools) |
| `dotnet10/` | 624 MB | .NET 10.0.403 SDK (only needed to rebuild `totk_xlate`) |

**The game files are yours; do not redistribute this archive.** It contains game-derived data (RomFS, ExeFS,
generated C from the game's code, shader caches).

---

## 2. Reproduce on the new PC (5 minutes)

The workspace is self-contained: the executable is already linked. Run it from its build directory:

```sh
cd build

# SDL3 is linked dynamically; point the loader at the copy shipped in the archive
export LD_LIBRARY_PATH=".:$HOME/Nemo/external/deps/cpm/sdl3/3.4.8-d57c3b685c-linux-amd64/lib"
# (or install libsdl3 and drop LD_LIBRARY_PATH)

./dkb \
  --exefs  ../exefs \
  --romfs  ../romfs \
  --seconds 120 --shot /tmp/frame.png
```

`--seconds N --shot FILE` runs until the world clock passes N seconds of game time and writes the presented
frame. Without `--seconds` it runs until killed. `--shot` alone is not valid.

Requirements: Linux x86-64, Vulkan loader + a driver, SDL3, `libvulkan`, `libzstd`. On this laptop it ran on
**llvmpipe** because the HD 4600 reports Vulkan 1.2 and the runtime's window path wants 1.3; on the new machine
with a modern GPU the Intel-version gate should stop mattering and it will use the real GPU.

If SDL3 is not found: `libSDL3.so.0` is a symlink in the archive's build dir; recreate it with
`ln -sf /path/to/libSDL3.so libSDL3.so.0` in `pokopia-static/build`.

---

## 3. Rebuilding (runtime only — never the game code unless you must)

The 331 game chunks are already compiled. All the port work lives in `pokopia-static-recomp/runtime/`; the
build driver is `tools/build_game.py`.

```sh
cd pokopia-static-recomp
W="/path/to/pokopia-static"
export CPATH="$HOME/Nemo/external/deps/cpm/sdl3/3.4.8-d57c3b685c-linux-amd64/include:$HOME/Nemo/external/deps/cpm/vulkanheaders/v1.4.345/include"
export LIBRARY_PATH="$W/libs:$HOME/Nemo/external/deps/cpm/sdl3/3.4.8-d57c3b685c-linux-amd64/lib"

python3 tools/build_game.py --version pokopia \
  --gen "$W/generated" --out "$W/build" --expected tools/data/expected-pokopia.json \
  --exefs ../exefs --romfs ../romfs \
  --skip-runtime audio_mixer.c,ov_codec.c,ov_media.c,ov_movie.c,menu.cpp,menu_sdl.cpp \
  --jobs 2
```

That compiles only changed runtime files and relinks (about 5 s). Notes:

* `--skip-runtime` list is required on this port: `menu.cpp` uses C23 `#embed` (needs clang 19), `audio_mixer.c`
  needs libopus headers, `ov_*` need libvpx. The runtime supplies honest "not available" stubs for the symbols
  those files would define (`runtime/pokopia_headless_stubs.c`).
* The host has **no `lld`**; `tools/build_game.py` falls back to `ld` when `ld.lld` is absent.
* `libopus`/`libvpx` flags are satisfied by empty archives in `pokopia-static/libs/` (the files that would use
  them are not built).
* If you install clang 19 + libopus + libvpx on the new machine, remove those skips and the stubs for full
  audio/menu support.

### Rebuilding the shader translator (only if you change its sources)

```sh
export DOTNET_ROOT="/path/to/dotnet10"; export PATH="$DOTNET_ROOT:$PATH"
cd pokopia-static-recomp
python3 tools/build_xlate.py          # NativeAOT, ~60 s
cp build/xlate/totk_xlate build/xlate/totk_xlate.id "$W/build/"
python3 tools/xlate_smoke.py          # must print "spirv-val exit 0"
```

The runtime looks for `totk_xlate` next to `dkb`. Translator identity is `ed590c1caf8ab8d0`; the shader cache
in `build/shader-cache/` is keyed by it (11 real Pokopia shaders, all `spirv-val` clean).

---

## 4. What works (verified by running the executable)

* **CPU**: 200,431 functions lifted (main 149,722, sdk 47,977, subsdk0 2,732), 0 unsupported instructions.
  No Dynarmic, no ScarletNX — pure static AOT x86-64.
* **Horizon**: `nn::init::Start` → `nnosInitialize` → rtld links all modules → `nnMain`; 67 guest threads;
  real SVC/IPC traffic.
* **Filesystem**: `nn::fs` implemented on the host; RomFS mounted (36 files, 7,246,052,973 bytes, SHA-256
  verified); save data mounted and the profile created (`save:/G00/CMNDAT.BIN` absent on first boot is normal).
* **Services**: `sm:`, `aud:u`, `hwopus`, `bsd:s`, `ssl:s`, `nifm:u`, `bcat:u`, `stpl:u`, `hid`; CMIF **domains**
  (ConvertCurrentObjectToDomain, domain request parsing/routing, domain response serialisation, object ids).
* **Audio**: silent output device paced at 48 kHz (the game's own 10 ms event wait paces it), Opus decoder stub
  that returns silence; the audio thread no longer spins.
* **NVN2**: device init, proc lookup, command buffers, program/state/texture binds, draws, windows, queue sync
  (`nvnQueueWaitSync`, `nvnCommandBufferFenceSync` added). 453k calls, 180 distinct procs, 0 unimplemented.
* **Shaders**: `totk_xlate` (Ryujinx-derived, .NET 10 NativeAOT) translates real Pokopia shaders; 11 cached
  SPIR-V binaries, all validate.
* **Rendering**: the game renders — first the fullscreen boot/post chain, then the **Ditto loading screen**
  (genuine game frame, captured from the native executable's window, title "DKB Recomp").
* **Draw accounting**: every startup draw is a 6-vertex fullscreen quad; the scene draws arrive later.

## 5. What is not finished

1. **The 3D scene/menu path is not reached yet.** The Ditto loading screen is a real frame; the world/menu
   draws were not observed before the session ended. Continue running and watch the per-frame draw counts
   (`TOTK_TRACE=gfx` prints `frame N: ... draws X/Y`); a jump from 3–6 draws to dozens means the scene started.
2. **Memory headroom.** The game asks for a 9 GiB application pool and touches 4.2–5.3 GiB of guest RAM; on the
   8 GiB laptop the host ran out (RSS 6.85 GiB, one OOM kill) and frames stopped intermittently. On the new
   machine with ≥16 GiB this disappears. Do not shrink the guest pool below 8 GiB — the game leaves `nnMain`.
3. **Ampere lowering gaps** still reported on some programs (uniform shift mode, dependency barrier mode,
   texture dimension query mode, float-to-integer conversion mode, integer carry/third source, local scalar
   spill mode, funnel shift immediate, constant LEA carry, unsupported opcode). Fix them only if a shader the
   scene needs fails; the log names the reason and the offset.
4. **Intel HD 4600** was rejected by the Vulkan 1.3 gate (llvmpipe used instead). If you want that laptop
   supported later, audit the real feature requirements in `runtime/vk_*.c` — but do not block on it.
5. **Performance**: llvmpipe cost ~0.8 core and guest threads ~1 core at 1920x1080; on a real GPU this changes
   completely.

## 6. Debugging toolkit (all env-gated, bounded)

| Env | Effect |
|---|---|
| `TOTK_TRACE=gfx,ipc,fs,svc,host,perf,sched` | per-subsystem tracing; `gfx` prints one line per frame with draws/passes/clears |
| `TOTK_DUMP=<frame>` + `TOTK_DUMP_DIR=<dir>` | dumps every render target used in that frame (stats always, PNG for small targets); `TOTK_DUMP_LOG=<from>` logs passes for frames from..frame-1 |
| `TOTK_FNPROF=1` | guest function-call histogram, 10 s windows |
| `TOTK_PCSAMPLE=1` | 5 ms guest-PC sampler into the same histogram |
| `TOTK_WATCHDOG=1` | every 10 s: every guest thread's state, wait kind, current function, and backtrace |
| `TOTK_FSLOG=1` | bounded host filesystem call trace (`open`, `mount_save`, `save_exists` + results) |
| `TOTK_DUMP_IPC=1`, `TOTK_DUMP_IMPORTS=1`, `TOTK_DUMP_GOT=<off>` | raw CMIF domain traffic, import table, GOT slot resolution |
| `TOTK_APP_POOL=<bytes>` | application pool advertised to the guest (default 9 GiB; < 8 GiB makes the game exit) |
| `TOTK_RENDER_SCALE=25|50|game` | scene render scale (the game's resolution patch is TotK-only, so this mostly affects the upscale) |
| `TOTK_INPUT_SCRIPT=<file>` | inject pad input: untimed `<tick> A [hold]` lines for boot, `@<ms> A` timed by world clock |

Crash reports print the lifted function, all guest registers and the guest frame chain; host crashes print the
runtime function (`in host function ...`) thanks to the crash handler in `runtime/main.c`.

## 7. Where things live / gotchas

* Module layout (from DKB `layout.json`): `main` @ `0x7000000000` size `0x3d20000`, `subsdk0` @ `0x7003e00000`,
  `sdk` @ `0x7004000000`. Guest addresses are host addresses (`runtime/cpu.h`).
* The RomFS path passed with `--romfs` must be the folder holding `romfs.bin` + `index.json`
  (`pokopia-static/romfs/`). The build also bakes it in; pass `--romfs` to the build if you move it.
* `--exefs` must point at the folder with `main`, `main.npdm`, `rtld`, `sdk`, `subsdk0`.
* Never regenerate the 331 game chunks unless a lifter/ABI bug is proven: `recomp/gen.py --exefs ... --out ...`
  takes ~6 minutes and 807 MB; the compile is ~50 minutes.
* The runtime's own `--selftest`, `--probe-*` modes exist for isolated tests (`dnb --probe-ipc`, `--probe-kernel`,
  `--probe-loader`, …) — useful before running the game.
* Eglantine (`~/poke`, not in this archive) is the behavioural oracle: `eden-cli -g "<title>/exefs/main"`. It
  renders the same game on this hardware at 12–20 fps and is the reference for any divergence.
* xFractals' repo in `refs/` targets update **327680**; ours is **655360**. Never copy offsets/hashes from it
  without revalidating against our ExeFS.

## 8. Suggested next steps on the stronger PC

1. Run the existing `dkb` with a real GPU (`TOTK_TRACE=gfx`), confirm the Ditto loading frame and watch the
   draw counters. With ≥16 GiB, the memory stalls disappear.
2. Log what happens after the loading screen: title/menu or 3D world. If draws stay at 3–6 fullscreen quads,
   use `TOTK_DUMP` on a late frame and compare the pass chain with Eglantine.
3. Fix any Ampere lowering gap that the scene's shaders hit (the log names the instruction and the offset;
   `runtime/nvn2_lower.cpp`).
4. Performance: with a real GPU the llvmpipe bottleneck is gone; measure frames/s and the guest thread split
   (`TOTK_TRACE=sched`).
5. Optional: build clang 19 + libopus + libvpx and drop `--skip-runtime`/`pokopia_headless_stubs.c` to get
   real audio and the in-game menu overlay.

---

*Everything in this handoff was produced by running the executable described here; the Ditto loading frame was
captured from its window ("DKB Recomp"). Nothing was emulated by Dynarmic or ScarletNX at any point.*

## RTX 2060 SUPER investigation (2026-11-02, subsequent session)

The original handoff's memory-based explanation for the stall remains unproven. On this
machine the original executable can stop presenting at frame 21, and a relink with only
additional lowering diagnostics reached hundreds of frames and the corrupted Ditto.
Repeat runs stop at different states. Do not equate a black frame or successful lowering
with successful initialization.

Hardware verified with `lscpu`, `free`, `nvidia-smi`, and `vulkaninfo --summary`:
Intel i3-13100F (4 cores / 8 threads), 16 GiB RAM, NVIDIA RTX 2060 SUPER 8 GiB,
proprietary driver 615.78.08, Vulkan device API 1.4.351. Each game log explicitly
reports `vk: using gpu 0: NVIDIA GeForce RTX 2060 SUPER`. No llvmpipe was selected.

### Changes in this session

* `nvn2_lower.cpp`: failure diagnostics include original code address, content hash,
  SPH type / compute versus graphics stage, instruction and code-relative offsets,
  failing PC, opcode and all four native instruction words. The existing content
  cache bounds failure reporting to one failure per distinct stage.
* Ampere lowering: uniform MOV uses the existing UR mapping, including UR22-27 and
  URZ; scalar 32-bit local loads accept both captured cache policies; scalar F16
  F2I accepts bit 60 as high-half selection. Unsupported variants still fail.
  F16 selection was checked against Mesa NAK's `SM70Encoder::set_swizzle` and
  `OpF2I::encode`; see `runtime/third_party/eglantine/README.md` for the source link.
* `vk_exec_draw.c` `ubo_info`: inline constants (bank 1) now come from the program
  bound for the requested stage, consistent with `shader_for`. Previously a
  separately bound VS could get no inline constants when the last program was FS.
  This is a binding correction; a causal link to Ditto is not yet established.
* Kernel watchdog logs scheduling state, object, core, LR, and guest frames for
  sleeping / host-blocked threads too. Previously `wkind == W_NONE` hid these stacks.
* `tools/dkb_lower_test.cpp` still groups errors by reason after the diagnostic
  format change. `tests/ampere_variants.cpp` checks register-bank edges, URZ,
  rejection, predicate preservation, load offset, and F16 low/high selection.

### Build and verification

Workspace root is the parent of this checkout. Its original `build/build.ninja`
still embeds the old `/media/granddijay/external hdd/pokopia-static` paths.
This session did not regenerate or recompile guest chunks and did not replace the
original objects or `build/dkb`. Changed runtime objects were compiled separately
and relinked against the preserved link inputs.

Current experimental executable: `../build/dkb-fixed-v3`. Reproduce its runtime-only
build using `python3 ../build/evidence/rebuild_runtime.py`. This compiles three runtime
sources and uses the original link input list; it preserves generated objects.
`../build/evidence/preserved-objects.sha256` records original object contents.

Focused test:

```sh
clang++ -std=c++20 -O1 -I runtime/third_party/eglantine tests/ampere_variants.cpp -o ../build/evidence/ampere_variants
../build/evidence/ampere_variants
```

It passes. Offline replay of the same 7,986 actual captured stages improves from
6,714 to 6,792 successfully lowered stages (48 local-load, 25 uniform-MOV, 5 F2I).
The 78 newly supported shaders all translate through the existing `totk_xlate`
and all validate with `spirv-val --target-env vulkan1.3`.
This does **not** prove that all those shaders have been used in Vulkan pipelines.

`dkb-fixed-v3 --probe-kernel --exefs ../exefs --romfs ../romfs` passes (run in build).
`--selftest` fails one `MapPhysicalMemory beyond the pool is not LimitReached`
check in both the untouched original and patched executable; not a new regression.
The installed Vulkan layer list lacks Khronos validation, so runtime counters of
zero validation errors are not evidence of a validation-layer-clean run.

### Evidence and current blocker

All evidence is under workspace `build/evidence/` (game-derived shader captures
must stay local):

* `diagnostic.log`, `shaders/`: 7,986 captured stages with instruction diagnostics.
* `shots/f00590.png`: directly read back genuine corrupted Ditto, before the fixes.
* `lowering-original.txt`, `lowering-fixed.txt`, `fixed-shader-jobs.json`,
  `fixed-spv/`, `spirv-validation.txt`: offline checks described above.
* `baseline.log`, `fixed.log`, `v2.log`, `v3.log`: actual NVIDIA runs. The latter
  experimented with `TOTK_ASYNC_PREEMPT=2` (no asynchronous interruption, priority
  inheritance retained); it also stops early. This setting is not adopted as a fix.
* `gdb-stacks.log`: debugger-parent launch (attaching to an unrelated process was
  rejected by Yama) catches the busy worker in `f_7001fef800` at host PC `0x7409182`,
  called by `f_7001ff7040`, `f_7002043680`, `f_7002043fe0`, `f_7001fd9000`.
  The main thread is reacquiring a virtual core after a 100-us sleep from
  `main+0x17c12b8`, called via `main+0x17c23e8` and `main+0x17924f8`.
* `kernel-probe.txt`, `selftest.txt`, `selftest-original.txt`: probe results.

Without the debugger, repeated watchdog samples place main in the 1-ms polling
loop at `main+0x8832b0`, through `main+0xbfbf18`, and a worker in the 100-us loop
at `main+0x231c04`, through `main+0xbfc1b0`. The latter polls a word at an object's
offset `0x84820`; its setter is `f_7000231bb8`, called by `f_7000bfc890`.
`f_7001fef800` first acquires bit `0x800000` at another object's offset `0x2c0`,
returning failure if already held. These are concrete investigation sites, not
proof yet of a broken kernel primitive. Kernel `interrupt` lines originate from
the existing asynchronous preemption path, not an exception report.

Next: capture the busy worker's actual lock word, object pointers, core owners
and waiters together in a debugger; trace which job owns/clears that bit and who
must call the `0x84820` flag setter. Check core-affinity handling: `NCORE` and
GetInfo advertise six cores, while CreateThread still rejects core IDs above 2
and default thread masks are still 7. Establish whether that mismatch affects
this game's worker setup before attributing the stall to it. Separately capture
the loading pass after progress resumes to assess inline-constant binding and
texture/sampling corruption. Late-frame dumps at 100/300 remain empty when the
guest stops at frame 20/21; do not treat empty dump directories as GPU evidence.

Success levels 1-5 remain unverified. No genuine gameplay frame or controllable
gameplay was reached. Only startup draws (including six-vertex draws) have been
observed; geometry count alone cannot prove that they are fullscreen or 3D.

## Resumed filesystem and boot investigation (2026-11-02, current session)

Preserved all incoming changes and original generated objects. Read both handoffs,
AGENTS.md and original attachment before editing. The interrupted filesystem additions
were GetSaveDataSize/GetSaveDataSizeMax/GetFreeSpaceSize overrides, plat_fs_space on
Linux/Windows, and capacity probe assertions. Prior evidence/migration.log actually
ends in GetSaveDataSize -> fsp-srv unimplemented, rather than a generic loading stall.

Current executable: workspace build/dkb-fs-v6 (original dkb and dkb-fixed-v3 preserved).
Build from workspace root: `python3 build/evidence/rebuild_runtime.py`.
It recompiles only runtime sources, links preserved original input objects and writes
build/evidence/fs-v6-build.txt when redirected; never regenerate guest code.

Changes and results so far:
* Retained the incoming expandable host-volume save capacity policy (half the volume,
  16-KiB aligned data and journal), removed an unused free-output argument. This is
  **not validated console quota emulation**: NACP declared data/journal/max sizes are
  not available in this workspace. Do not describe this policy as matching console
  quotas or as reserving space for retained backups. GetFreeSpaceSize now validates
  paths but queries their mounted root even for nonexistent descendants; rejects
  traversal; read-only saves report no writable space; other host volumes clamp at
  INT64_MAX. Linux rejects multiplication overflow. Windows implementation passes
  x86_64-w64-mingw32-gcc syntax checking (not a Windows runtime test).
* --probe-fs assumed >=64 RomFS files and a subfolder. Fixed sampling for 36 root
  files and added mount-root directory recognition in romfs_entry_type (the file
  normalizer still rejects empty relative file paths). All 155 checks pass, including
  save capacity, nonexistent child paths, traversal, crash recovery and backups.
  Evidence: fs-v5-probe.txt. Probe uses a temporary profile, deletes only that profile.
* First actual v4 NVIDIA run gets past previous fsp-srv failure and terminates at
  nvnTexturePoolRegisterImage (frame 657). Implemented it through existing descriptor
  registration: vk_exec_draw resolves storage images through the same slot table.
  Added NVN probe invocation and handle-index check. NVN probe has 1/960 failures,
  the pre-existing device ABI 231.16 expectation (also 1/959 in dkb-fixed-v3).
* v5 gets 25 draws/frame and compute dispatches, then guest SDK abort at
  nn::time::GetDeviceLocationName (sdk+0x556528). Added the missing override using
  existing ClockSnapshot location_name, null validation and exactly 0x24 output
  bytes. Existing zone policy uses a standard-offset IANA name, not full host DST
  zone identity. Added snapshot/output-bound checks in ov_probe.c. Full service
  probe stops earlier on pre-existing missing Opus override; not a passing test.
* Ampere immediate USHF: captured @UP1 encoding `3f091899 00000002 0801160e
  000fe400` now uses existing save/load/restore uniform-predicate machinery and
  shared UR0-27/URZ mapping. Tests cover guarded shift, second register bank and
  unsupported operands. Mesa NAK OpShf encoding cited in third_party/eglantine/README.md.
  Three synthetic fixtures (guarded, inverted, second bank) lower, translate and pass
  spirv-val --target-env vulkan1.3; `python3 build/evidence/validate_ushf.py` reproduces.
  Offline 7,986 real stages still yield 6,792 successful stages: the 10 uniform-shift
  failures now reach later unsupported instructions, NOT 10 newly complete shaders.
  Evidence lowering-v6.txt and ushf-spirv.txt. No failures silently discarded.

**Direct progress evidence:** v6 passes Ditto and displays the first-boot language
selection, with English highlighted. Actual window capture evidence/fs-v6-window.png.
Rendering remains badly corrupted (texture block/alpha patterns); no world/gameplay
verified. v6 has 70 draws/frame at that menu. A real KEY_E press via temporary Linux
uinput keyboard successfully opens English confirmation (fs-v6-confirm.png).
Current run is still running with 180-second wall timeout; inspect fs-v6.log for
final state. Confirm English and continue through actual setup using real input.
`build/evidence/press_confirm` creates a temporary uinput keyboard, presses/releases
E (mapped to A), destroys device. Only use while the game window has focus.

Run from build:
```
env LD_LIBRARY_PATH=. TOTK_TRACE=gfx TOTK_FSLOG=1 TOTK_WATCHDOG=1 \
  TOTK_SHOTS=100-5000:100 TOTK_SHOTS_DIR=evidence/next-shots TOTK_SHOTS_FULL=1 \
  TOTK_DUMP=500 TOTK_DUMP_DIR=evidence/next-dump \
  timeout --signal=TERM --kill-after=10s 180s ./dkb-fs-v6 \
  --exefs ../exefs --romfs ../romfs --seconds 120 --shot evidence/next-frame.png
```
Important: TOTK_SHOTS must be lo-hi:step (a bare number silently disables it).
Current v6 erroneously used bare 100, but has a real GPU frame-500 dump and actual
KDE window captures. `spectacle -a -b -n -o evidence/name.png` captures active game.
The frame-500 GPU dump still shows corrupted Ditto. No full-screen quad counts prove
3D geometry. GPU logs verify NVIDIA RTX 2060 SUPER; no Dynarmic/ScarletNX used.

### User supplied save import

Imported /home/granddijay/Downloads/pokopia-save-all(2).zip into workspace
build/profile-imported with the existing account.uid. Both archive save copies
are byte-identical; installed G00/{CMNDAT,SCSHDAT,STGDAT01}.BIN and S00/SYDAT.BIN,
verified bytes and recorded SHA-256 in build/evidence/save-import.json. Did not
import emulator .yuzu_save_size metadata. Original baked-in profile at
/home/granddijay/pokopia-static-recomp/build/profile-pokopia remains untouched;
full tar backup path recorded in that JSON. No game was running during import.
New launcher: build/launch-pokopia.sh (explicit --profile profile-imported,
no automatic inputs or time limit). Imported save gameplay not yet verified.
Prior setup run returned success for all three new capacity API calls; see setup.log.

### Graphics investigation after user imported-save run

User supplied screenshot and runtime log prove large scene draws (8730/3717/13572
vertices) in shadow and five-color/depth scene passes at frame 1420. Do not call
these UI fullscreen quads. Clean world rendering/control remains unverified.

Found Switch 2 GOB addressing mismatch against local Eglantine at
641faa9edbdba006ee643624c8807348f4de4648 (source paths in third_party/eglantine README):
Switch 2 exchanges x[4]/y[1] address bits (offset bits5/6). Implemented independently
in tex_deswizzle.c for both addressing and optimized copies. RT_NATIVE_TILING=1
selects it; build_game.py enables it for pokopia/dkb only; old layout defaults off.
Both variants pass tests/native_tiling.c: all 2048 addresses across four GOBs,
bijectivity, read and write copies. Compile with -I runtime -I toolchain/vma,
-ffunction-sections -fdata-sections -Wl,--gc-sections and -DRT_NATIVE_TILING=0 or 1.
Direct v7 GPU screenshot scene-v7-shots/f01200.png now shows a clean Pokopia title
screen (photo, logo and text). This is strong evidence for the corruption fix.
v7 stalls after frame1454 during scene transition; wall timeout dumps core. Earlier
frame1800 dump is empty because not reached. Do not claim a clean 3D scene yet.

TXQ 0xb6f mask7/second destination is now lowered into scratch then scattered to
its two native register groups. Focused ampere_variants checks captured encoding,
nonadjacent third destination, pair alignment and rejection. Offline stages improve
6792 -> 7432 /7986, 640 newly full shaders translate, BUT all 640 initially fail
spirv-val: OpCompositeExtract index2 from vec2. Found translator lower-dimensional
texture query bug. Added patch0014 to zero-fill absent spatial dimensions, consistent
with Eglantine EmitImageQueryDimensions; vendor sources untouched. Translator rebuild
is IN PROGRESS (evidence/xlate-v8-build.txt). Must replace build/totk_xlate + .id only
after successful build, retranslate and validate all 640 before v8 runtime verification.
Old translator backed up as evidence/totk_xlate-before-v8(.id).

Current runtime build script outputs dkb-gfx-v8; launcher still points to v6 pending
verification. Original/generated objects remain untouched. Baseline imported-save run:
scene-baseline.log, scene-baseline-dump, scene-baseline-shots. New layout title evidence:
scene-v7-shots/f01200.png. Validation script currently records failures in
v8-spirv-validation.txt; overwrite only after rerunning with the new translator.

### Recorder crash diagnosed; v9 pending actual run

Translator rebuilt successfully with patch0014 (NuGetAudit=false avoided restore
stall); identity 90c23762bdd0d2a1, copied beside native executable. Old executable/id
remain in evidence/totk_xlate-before-v8*. All 640 new captured shader binaries now
pass spirv-val (v8-fixed-spirv-validation.txt), shader smoke also passes.

v7 and v8 were actual SIGSEGVs, NOT timeout stalls: systemd-coredump identifies the
Vulkan recorder thread in libnvidia-glcore. The first GDB run passed all SIGSEGVs
(including real crash) and a conditional GDB attempt was too slow; neither supplied
the needed live crash stack. Extracted v8.core (sparse, truncated by systemd size
limit, excludes recorder stack). Registers show R15=NULL at driver dereference.
Recovered recorder packet ring from retained static data with ring-core.gdb:
packet16 op47 R_PushTpl, set0, valid template/layout, **data=NULL**. Later template
packets have valid pointers. Evidence/ring-core.txt records it.

Concrete cause in bind_resources: d0[1] was set only while iterating bindings at
lo[1]. With VS-only bindings, lo[1]==n_bindings, so it remained0 and descriptor
bytes for set0 became0. rec_push_tpl then copied zero bytes and passed NULL.
Replaced boundary calculation with vk_pipe_descriptor_ranges in vk.h, computing
prefix counts for empty sets as well. tests/descriptor_ranges.c passes VS-only,
FS-only, mixed descriptor arrays, compute and empty cases. No Vulkan ABI changes.
Current rebuild outputs dkb-gfx-v9, actual scene verification pending.
