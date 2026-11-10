# Pokémon Pokopia — DKB Recomp static port (status)

Source: `github.com/Lucas-blip-png/dkb-pc-recomp`, branch `bananza`, commit `75d5e7b`
("Log the first NVN 2 push constant calls"), cloned to `~/pokopia-static-recomp`.
Eglantine (`~/poke`, `c35cd34`) stays the correctness reference. Nemo is not involved.

Game input: the user's own extracted update, `Pokopia_v2.0.1a/updates/655360/exefs`
(`main` = NSO0 module `Megaoasis`, plus `rtld`, `sdk`, `subsdk0`, `main.npdm`).

## Phase A — the lifter works on Pokopia (verified 2026-11-02)

Dependencies only: `python3 -m pip install --user numpy lz4` (DKB's `recomp/nso.py` needs
`lz4.block`, `gen.py` needs numpy). No Windows toolchain, no MSYS2.

```sh
EXEFS="/media/granddijay/external hdd/Pokopia_extracted/Pokopia_v2.0.1a/updates/655360/exefs"
python3 recomp/gen.py --exefs "$EXEFS" --out /tmp/opencode/gen-pokopia2 \
        --modules main --limit 5000 --jobs 2
```

Output of that run:

```
main: 149722 functions (147961 seeds, 4 rounds), 12 chunks, discovery 3.9s
emitted 12/12 chunks, 17s
main: 5000 functions, 12 chunks, 35 MB of C, 326 jump tables, 5 all-label fallbacks,
      108 br via dispatch, 4808 traps (0 unsupported)
total 22s
```

* **149,722 functions** discovered in Pokopia's `main` (the module has 10,298,656 instructions,
  41,194,624 bytes of text — matching the earlier census).
* **0 unsupported instructions** for the 5,000 functions emitted: DKB's lifter covers everything they
  use, including the Switch 2 ISA this project cares about.
* 326 jump tables resolved, 108 branches through the runtime dispatch table, 4,808 traps
  (`TRAP_*`: SVC-backed exits and redirections, not silent no-ops).

## Native compilation (verified)

```sh
clang -c -O1 -std=gnu11 -I runtime -I /tmp/opencode/gen-pokopia2 \
      /tmp/opencode/gen-pokopia2/main/main_0000.c -o /tmp/opencode/pokopia_main_0000.o
```

* `main_0000.o` — 995,736 bytes, 17.5 s
* `main_0005.o` — 784,144 bytes, 15.8 s

So real Pokopia ARM64 code is translated by DKB's lifter and compiled to native x86-64 objects with
the stock system clang on Linux — no on-demand LLVM, no ScarletNX.

## What that implies for the rest

* Full `main` (149,722 functions) at the measured throughput: roughly 350 chunks and ~1.6 GB of C,
  ~1.5 h of clang at `-j2` — a bounded, resumable job, not a blocker.
* Function addresses are `0x7000000000`-based (`f_70000002a0`, …), i.e. DKB already lays a Switch 2
  title out at the console's module base.
* The runtime side is the real work: DKB's Linux runtime is explicitly "in progress", and its
  documented renderer requirements (Vulkan 1.3 + `VK_EXT_external_memory_host`) do not hold on this
  HP (ANV 1.2.318 on Haswell), so Phase D/E will need either the Eglantine-derived path or a
  feature-fallback renderer.

## Reproduction

Everything above is in this file; generated C lives under `/tmp/opencode/gen-pokopia2` (game-derived,
kept out of any repository).

## Phase B — DKB's Linux runtime builds here (verified 2026-11-02)

Workspace: `/media/granddijay/external hdd/pokopia-static/` (the external HDD reports 40 GB free;
the root filesystem is left at ~9 GB). Generated C, objects and the runtime archive all live there.

```sh
W="/media/granddijay/external hdd/pokopia-static"
export CPATH="$HOME/Nemo/external/deps/cpm/sdl3/3.4.8-d57c3b685c-linux-amd64/include:$HOME/Nemo/external/deps/cpm/vulkanheaders/v1.4.345/include"
export LIBRARY_PATH="$HOME/Nemo/external/deps/cpm/sdl3/3.4.8-d57c3b685c-linux-amd64/lib"

python3 recomp/gen.py --exefs "$EXEFS" --out "$W/generated" \
        --modules main,subsdk0,sdk --limit 120 --jobs 2

python3 tools/build_game.py --make-runtime-lib --version pokopia \
        --gen "$W/generated" --out "$W/build" \
        --expected tools/data/expected-pokopia.json \
        --skip-runtime audio_mixer.c,gfx_window_sdl.c,input.c,input_sdl.c,ov_codec.c,ov_media.c,ov_movie.c,linux.c,menu.cpp,menu_sdl.cpp
```

Result: **84 runtime objects, `libtotkrt.a` 18,681,282 bytes**, built with the system clang 18 and
lld, linking symbols `rt_dispatch`, `rt_dispatch_init`, `rt_boot`, `rt_frame_presented`.

### Port fixes needed on this host (all local to the fork)

1. `runtime/sha256.c` — clang 18 rejects `__builtin_cpu_supports("sha")`; gated to the exact scalar
   path for clang < 19.
2. `runtime/ui/menu.cpp` — uses `#embed` (C23, clang 19+); skipped for the headless build.
3. `tools/build_game.py` — `on_path()` always answers a path, so the linker driver looked for
   `/usr/bin/llvm-ar` which this host does not have (it ships `llvm-ar-18`); the archive step now
   discovers the tool with `shutil.which`.
4. Host headers: SDL3 and Vulkan 1.4 headers are not installed system-wide; both are taken from the
   Nemo build's CPM caches through `CPATH`/`LIBRARY_PATH`.
5. `tools/data/expected-pokopia.json` — ExeFS SHA-256 hashes for this title/update, needed by the
   build's content check (hashes only, no game data).

### Headless scope

Skipped for now (all graphics/audio/gamepad front-end files): `audio_mixer.c`, `gfx_window_sdl.c`,
`input.c`, `input_sdl.c`, `ov_codec.c`, `ov_media.c`, `ov_movie.c`, `platform/linux.c`, `menu.cpp`,
`menu_sdl.cpp`. Everything CPU/Horizon-side (`dispatch`, `memory`, `kernel`, `svc`, `ipc`, `nvn_*`,
`vk_*`) compiled.

### Next: Milestone B

Link a small host harness against `libtotkrt.a` plus one generated module object
(`main_0000.o` from the 5,000-function set) and call one `f_<addr>(Cpu*)`, comparing registers,
stack and memory against Unicorn. The runtime exposes `rt_dispatch(Cpu*)`, `rt_dispatch_init()` and
the documented `Cpu` layout (sp at 256, pc at 264, nzcv at 272, v at 512), so the harness is a small
C file rather than a runtime change.

## Phase C — real Pokopia code executes natively in the DKB Linux runtime (verified 2026-11-02)

Harness: `tests/pokopia-harness/` (`harness.c`, `stubs.c`, `table.c`, `uni_pokopia.py`, `run.sh`).

Model (from `runtime/cpu.h`): *guest addresses are host addresses*, so the harness maps the guest module
image at its real base and runs the generated C directly.

* text at `0x7000000000` (41,194,624 B, `main.text`), rodata at `+0x274a000`, data at `+0x322a000`,
  bss after data — the same offsets DKB's `layout.json` gives (`main` base `0x7000000000`).
* guest stack at `0x7ff0000000`, 1 MiB, deterministic fill so both sides start from identical bytes.
* `Cpu` filled: `x0..x7` from the seed, `x8..x29` fixed, `sp` = top − 0x100, `pc` = entry,
  `nzcv` = 0, `tpidr`/`tpidrro` set.
* symbol lookup table generated from `nm main_0000_fs.o`; functions in other chunks are stubs that
  abort (the tested functions never call them); `rt_dispatch`/`rt_svc`/`rt_brk`/`rt_udf`/`rt_spin_gate`
  are aborting stubs for the same reason — they are *not* silent successes.

Reference: Unicorn 2.1.4 with `UC_CPU_ARM64_MAX`, same memory maps, same registers, stopping at the
function's `ret`.

### Result

40 real Pokopia functions from the first generated chunk, 2 seeds each, comparing x0–x30, SP, NZCV
and an FNV-1a hash of the whole 1 MiB stack:

```
PASS=80 FAIL=0
```

Function addresses tested (sample): `0x7000003128` (`mov w0,#0x1041; movk w0,#0x8010,lsl#16; ret`
→ `0x80101041` both sides), `0x700000311c` (`adrp/add` → `0x70027c177c`), `0x70000043e4`
(`mov w0,#0x4f`). Full list generated by the sweep in `tests/pokopia-harness`.

### What this proves and what it does not

Proven: DKB's lifter output for this title executes correctly as native x86-64 on this machine —
register results, flags and stack contents match an independent ARM64 emulator bit for bit.

Not proven yet: functions that touch game globals or the real dispatch table (they need the game's
startup initialisation), and every path that calls `rt_svc`/`rt_dispatch`, i.e. anything that talks to
Horizon. Those are Phase F's subject.

### Reproduce

```sh
D="/media/granddijay/external hdd/pokopia-static/decomp"
tests/pokopia-harness/run.sh "$D" 0x7000003128 3
```

## Phase B/C/D — full lift, full compile, linked executable, first boot (2026-11-02)

### Generation (all modules, no --limit)

```
main:    149722 functions   277 chunks   682 MB of C   6121 jump tables   6771 br via dispatch  100270 traps (0 unsupported)
subsdk0:   2732 functions     4 chunks    13 MB of C     87 jump tables    863 br via dispatch    2287 traps (0 unsupported)
sdk:      47977 functions    50 chunks   138 MB of C    669 jump tables  11948 br via dispatch   39935 traps (0 unsupported)
```

### Compilation (clang 18, -O1, -ffunction-sections, -j2)

```
compile: 2917.8 s, peak 403.0 MiB per process
  main     278 objects  215.2 MiB
  subsdk0    5 objects    2.9 MiB
  sdk       51 objects   41.0 MiB
  runtime   88 objects   17.7 MiB
objects verified: 422, recompiled after a hash mismatch: 0
```

### Link

`/media/granddijay/external hdd/pokopia-static/build/dkb` — 214,852,288 bytes, `.text` 173.9 MiB,
linked by the system `ld` (this host has no `lld`), against the runtime archive plus the generated
module objects and tables.

Host-side port fixes needed for the link: no `lld` on the host (fall back to `ld`), `-lopus`/`-lvpx`
absent (empty archives satisfy the flags because the mixer and the movie path are not built), and
`ui/menu.cpp` needs clang 19's `#embed`. `runtime/pokopia_headless_stubs.c` supplies honest
"not available" implementations for the excluded UI/audio/movie symbols (the menu never opens, audio
renders silence with one warning, the movie path reports nothing).

### First boot — real game code runs, then stops in `nn::aoc`

```
[host] vk: gpu 0: Intel(R) HD Graphics 4600 (HSW GT2) (api 1.2.318)
[host] vk: gpu 0 skipped: Vulkan below 1.3
[host] vk: using gpu 1: llvmpipe (LLVM 20.1.2) (api 1.4.318)
[host] loaded main at 0x7000000000: 288140 relocations, 947 imports
[host] loaded subsdk0 at 0x7003e00000: 2224 relocations, 357 imports
[host] loaded sdk at 0x7004000000: 36612 relocations, 8 imports
[host] boot: ENTER nn::init::Start at sdk+0x118e90, main thread 0x1001
[host] ENTER nnosInitialize / RETURN nnosInitialize
[host] boot: rtld callback: modules linked
[host] ENTER nninitInitializeSdkModule
...
FATAL: access violation (0xb) at host 0x9c2c2dd, reading address 0
  in lifted function f_70041c1cc0 = sdk+0x1c1cc0 (_ZN2nn3aoc17CountAddOnContentEv+0)
  pc 0x70041c2380  lr sdk+0x1c1cd8
  guest frames: main+0x1783124, main+0x17828e8, main+0x177e200, main+0x177e0fc,
                main+0x22dab0, main+0xba418c, main+0xba3bd8, main+0xa46d8 (nnMain+0xa8)
```

Pokopia's own recompiled code executes through `nnMain` (eight guest frames deep) inside the DKB
runtime. The stop is a null dereference in the `aoc` (add-on content) path, not a CPU or loader fault.

Log: `/tmp/opencode/dkb-boot3.log`.

### Next

Implement `nn::aoc::CountAddOnContent`/`IAddOnContentLocationResolver` behavior for a title with no
DLC in the DKB runtime (Eglantine returns what for this call can be checked against `~/poke`), then
continue the boot.

## Phase D — boot through Horizon: services, audio, codec (2026-11-02, second pass)

The linked executable now boots far past `nnMain`. Each step below was found by running it and fixing the earliest
concrete divergence; all fixes are in `runtime/` and relink in ~5 s (the 331 game chunks are reused).

### Fixed, in boot order

| Step | Symptom | Fix |
|---|---|---|
| AOC | null read in `nn::aoc::CountAddOnContent` (sdk+0x1c1cc0) | `ov_aoc_count` host override: the host already reports no add-on content from `ListAddOnContent`, so the count is 0 (`runtime/ov_system.c`) |
| fs | `sm: service "fsp-srv" is not implemented` from `nn::fs::SetAllocator` | `ov_set_allocator` override: this runtime owns the host files at the `nn::fs` API level, so the client proxy is never needed (`runtime/fs_host.c`) |
| NVN2 sync | `NVN nvnQueueWaitSync is not implemented` | implemented as `SyncWait` without a timeout on the sync's fence (`runtime/nvn_api_core.c`) |
| NVN2 sync | `NVN nvnCommandBufferFenceSync is not implemented` | fenced at the newest submitted fence value, `QueueFenceSync`'s rule (`runtime/nvn_api_cmd.c`) |
| audio out | `nn::audio::OpenDefaultAudioOut` → SDK abort; with a plain failure the game's cleanup waits forever on its buffer event | `nn::audio` output implemented host-side as a silent device: Open/Start/Stop/Append/GetReleased/Close and the three getters (`runtime/ov_system.c`). Buffers are released immediately; nothing is audible |
| hwopus | `sm: service "hwopus" is not implemented` | `hwopus` service added (`runtime/audren.c`, registered in `runtime/ipc.c`): decoder session, work-buffer size, silent decode |
| CMIF domains | `ipc: hwopus control command 0 is not implemented (domains are not served)` | `ConvertCurrentObjectToDomain` (control 0), domain-header request parsing with object routing and `CloseVirtualHandle`, domain out-header + object ids in responses, `kern_handle_detach` (`runtime/kernel.c`) |

### Where it stops now

```
[host] ipc: opened service hwopus
[host] ipc: hwopus converted to a domain session
[host] ipc: hwopus domain req type 6 cmd 9 obj 0 data 16 | ...      (GetWorkBufferSize from nn::codec::opus::hw::server)
FATAL: svc #0x26 unknown at sdk+0x180d64: Break (the SDK aborted)
  guest frame 4: sdk+0x2d1d48 (GetHardwareOpusDecoderManagerByHipc)
  guest frame 5: sdk+0x2d521c (GetHardwareOpusMultiStreamDecoderWorkBufferSize)
```

The CMIF domain *request* parsing is exercised (the SDK's `sf` client converts the session and then addresses the
session with a domain header), but the SDK rejects the domain response and aborts in its own client code. The
remaining work is to match the SDK 20 response framing exactly: where the 16-byte domain out header sits relative to
the `SFCO` data payload header, the `data_size` word in the CMIF command header, and the position of the object-id
array. DKB's existing framing was only ever exercised with zero-data responses (`aud:u` cmd 2 returns a handle), so
the data-carrying layout is the part to validate against a reference.

### Verified along the way

* Vulkan device selection and capability probe run (llvmpipe; the HD 4600 is refused by the runtime's Vulkan 1.3 gate).
* NVN2 procs are queried by the game (35 Switch 2 names are unknown and return NULL, as on a device without them).
* The Ampere→Maxwell lowering runs on the game's real shaders: `nvn2_lower` reports the specific instructions it does
  not yet handle (`native local scalar spill mode`, `native funnel shift immediate mode`, `native uniform shift mode`,
  `unsupported native opcode`, `native constant LEA carry mode`).
* The Vulkan replay engine records and replays command buffers, the ASTC compute decoder builds, and the texture
  alias/VRAM-pressure paths run.
* `nn::os` thread pool (33 guest threads), TLS, IPC, RomFS (36 files, 6.75 GiB image) all working.

## Phase D/E — CMIF domains, audio/codec services, the shader translator, and the render loop (2026-11-02, third pass)

### CMIF domain responses — the exact framing

The SDK 20 `sf` client walks responses exactly as libnx `sf/hipc.h` + `sf/cmif.h` describe, and Eglantine's
`IPC::ResponseBuilder` confirms the layout. `runtime/ipc.c` now serializes:

```
HipcHeader (2 words: type | num_send_statics<<16 | ... , num_data_words | has_special<<31)
special header + copy/move handles (when any)
statics (8 bytes each)
pad to 16
CmifDomainOutHeader (16 bytes: num_out_objects, 0, 0, 0)      [domain responses only]
CmifOutHeader (16 bytes: "SFCO", 0, result, 0)
params
domain object ids (after the params, where the client reads them)
```

`num_data_words` counts from the first data word to the end. Domain **requests** are parsed the same way: the domain
header (`{command|count|size, object_id, pad, pad}`) sits at the aligned data start, the `SFCI` header after it, and the
object id routes the call (id 1 is the session itself; new objects are ids 2+). `ConvertCurrentObjectToDomain`
(control 0) replies with the root object id `1`, as hardware does; `CloseVirtualHandle` drops an object.

Fix history: DKB's original serializer did not emit the domain header at all, counted `num_data_words` with an extra 16
words, and control 0 returned no object id.

### Horizon services the boot needed after CMIF was correct

| Service | What Pokopia does with it | Host implementation |
|---|---|---|
| `hwopus` | opens a decoder, asks `GetWorkBufferSizeForMultiStreamExEx` (cmd 9) — a **u32**, not u64 | work sizes + a decoder object; decode writes silence (`runtime/audren.c`) |
| `nn::audio` out | opens the default output, waits on its buffer event | silent device: Open/Start/Append/GetReleased (returns the buffer object!)/Close + getters; `SampleFormat` must be 2 (0 aborts in `GetSampleByteSize`) |
| `bsd:s` | socket layer init | registration succeeds, every socket call reports ENETUNREACH |
| `ssl:s` | TLS contexts/connections | objects exist, nothing negotiates |
| `nifm:u` | connection status | "not connected" |
| `bcat:u`, `stpl:u` | news/telemetry | accepted, nothing reported |
| `hid` | Switch 2 hid client init | the game's input comes from the host `nn::hid` overrides |
| Nmouse / Jcms / `GetNpadState` | mouse and Joy-Con-2 mouse, singular pad state | host overrides (no device connected) |
| `nn::friends::GetFriendInvitationNotificationEvent` | builds through `nn::am` | a valid, never-signalled system event |
| `nn::streamplay` | asks for streaming memory, creates "individual displays" | no streaming: 0 bytes, no displays (the caller null-checks) |

`nn::os::SystemEventType` layout used to build events host-side: `EventType` at +0 (waiter list at +8 points at the
object itself), type tag at +0x28 (1 = regular, 2 = inter-process; `TimedWaitSystemEvent` aborts on anything else).

### The shader translator now exists

```
dotnet-install.sh --channel 10.0 --install-dir "/media/granddijay/external hdd/dotnet10"
python3 tools/build_xlate.py            # NativeAOT, 62 s
  -> build/xlate/totk_xlate (3.5 MB), identity ed590c1caf8ab8d0
python3 tools/xlate_smoke.py            # ok: SPIR-V, spirv-val exit 0
cp build/xlate/totk_xlate build/xlate/totk_xlate.id  <build dir>
```

The runtime now reports `gfx_shader: translator identity ed590c1caf8ab8d0 (totk_xlate.id)` and no longer logs
"translator not found"; `shader failures 0` in the boot summary.

### Where it stands

The native executable runs Pokopia's own main loop:

```
[host] ENTER nnMain
[host] frame step: world clock starts at present 1, 8.58 s after the guest started (the player at 0.0 0.0 0.0)
boot: frames 698 presented (nvn calls 453632, distinct 180, unimplemented 0, validation errors 0,
      shader failures 0, draws skipped 0)
```

RomFS reads during the world load: 5311 `rom:/motor_asset_re/...fdata` files. The window is **black**: frames carry
a clear only (`frame 1: ... draws 0/1 ...` — one draw, skipped for "no bound program"; frames after that have none).

Current limits seen in the log:

* `vk: a draw without a bound program is skipped` — the game's first draw has no program bound in the replay.
* `vk: a draw with a program that has no vertex stage is skipped`.
* Ampere lowering gaps still reported on many programs: `native uniform shift mode`, `native dependency barrier
  mode`, `native texture dimension query mode`, `native float-to-integer conversion mode`,
  `native integer carry/third source`, `native local scalar spill mode`, `native funnel shift immediate mode`,
  `native constant LEA carry mode`, `unsupported native opcode`.

Host memory: the guest pool is 9 GiB by default (`TOTK_APP_POOL`); the world load touches ~4.2 GiB of guest RAM plus
~2.2 GiB of host anonymous memory (llvmpipe + pipelines), which is at the edge of this 8 GiB machine (an earlier run
was OOM-killed at 6.4 GiB RSS). A pool below 8 GiB makes the game leave `nnMain` immediately.

### NVN2 per-stage program binding (the draw blocker)

The first frames recorded `draws 0/3`: every draw was skipped. Two causes were logged:

* `vk: draw without a program (no bind op before it)`
* `vk: program N has no vertex stage (stages 1, bound bits 0x2)`

NVN binds a program *for the stage bits it carries* (`nvnCommandBufferBindProgram(cmd, program, stages)`; bit 0 = VS,
bit 1 = FS, ...). Pokopia binds a vertex program and a fragment program separately, so DKB's single `ex->prog` (the
program of the newest bind) lost the vertex program whenever the fragment program was bound afterwards.

`VkExec` now keeps `stage_prog[6]`, `OP_BIND_PROGRAM` fills the entries for its stage bits, and `shader_for` looks the
stage up in `stage_prog[stage]` (falling back to `ex->prog`). `prepare_draw` also promotes `stage_prog[VS]` into
`ex->prog` so the shader memo (which keys on `ex->prog->serial`) stays valid.

After this fix the replay records real draws:

```
[host] frame 442: submits 12 passes 3 draws 3/3 clears 2 copies 0 dispatches 0; present 0x247ffb000 1920x1080/0x38 written 1
```

(3 draws recorded of 3 attempted, 0 skipped, 0 validation errors, shader failures 0.)

### Remaining: the presented frame is black

The draws execute (no Vulkan validation errors, pipelines built, 8 shaders prewarmed, 2 stage libraries), but the
presented image is black and the game's present loop stops around frame 442. Host RSS is ~6.2 GiB (4.2 GiB guest
shmem + 2.2 GiB anonymous: llvmpipe, pipelines, translator), which makes the 8 GiB machine swap heavily and slows the
boot to a crawl; one run was OOM-killed at 6.4 GiB.

Next steps, in order:

1. Find why the present loop stops at ~frame 442 while the process keeps running (watchdog: which thread waits on
   what; the guest may be waiting for a resource or a service).
2. Check whether the three draws write into the presented image at all: capture the render target after the draws
   (`TOTK_DUMP`/`TOTK_DUMP_BUF`, or a frame capture inside `vk_exec`), not just the swapchain.
3. Keep the memory footprint under control (render scale, GPL, pipeline cache) so runs finish.

## Black-frame investigation (2026-11-02, fourth pass)

### What the renderer is actually asked to draw

`runtime/nvn_api_cmd.c` now logs the first draws of a run with their geometry and call site. Every draw in the
startup frames is a fullscreen quad:

```
[host] nvn: DrawElementsBaseVertex prim 4 first 1 count 6 base 0 from main+0x17b9cc0
[host] nvn: DrawArrays prim 4 first 0 count 6 base 0 from main+0x17b6940
```

`prim 4` is `NVN_DRAW_TRIANGLES` and `count 6` is two triangles — a fullscreen quad. There is no 3D geometry in the
command stream at all: the game is running a fullscreen post-processing chain (one draw per pass, 3-5 passes per
frame), not a scene.

### Frame-dump evidence (`TOTK_DUMP=10`, `TOTK_DUMP_DIR=…`)

```
pass 0000: 256x256 rg16f, 1 draw, prog 5 (vs 0e099825… fs a0ea7381…)
  content: min 5.4e-05 0 0 1  max 1 0.986 0 1  distinct 55491   <- a colour ramp / LUT
pass 0006/0007/0008: 2x1 rgba32f LUT, 1920x1080 r11g11b10f, 1920x1080 rgba8srgb
  HDR target after its draw: min 0 0 0 1 max 0 0 0 1 distinct 1  (black)
  final sRGB target:         min 0.0117647 … max 0.0117647 distinct 1  (uniform 3/255)
```

The 256x256 pass proves the shader → Vulkan → image path is correct: a real, structured image (green→red→black
gradient, the game's colour/LUT texture) comes out of the translated SPIR-V. The presented chain is a fullscreen
composite whose HDR input is empty, so the swapchain gets a uniform near-black image.

### Conclusion so far

The black screen is not a lost-pixels/presentation bug: the composite is doing exactly what the guest asks, and the
guest is not submitting any scene geometry. The game is in its load/boot presentation (fullscreen passes only, asset
streaming behind them) and has not started its 3D render path.

Supporting measurements: ~5,300 `rom:/LD_C0_R.BIN` opens and the fdata assets are read once at about 88 s in; after
that the process is CPU-busy with no I/O (rchar stops growing, read_bytes delta 0). Frame times are 0.5-1.7 s with
2-140 ms of replay, i.e. the time is guest CPU work, not the GPU. RSS 4.2 GiB guest shmem + 1.9 GiB anonymous.

### Next

1. Find which guest job is between "assets loaded" and "scene drawn" (the threads that matter wait on
   `nn::os::WaitLightEvent` from `main+0x1fd90bc`; five worker pools are parked there).
2. Test whether the transition needs a service answer we stub (the game only calls bsd/ssl/nifm/bcat/stpl once, at
   init, so it is not polling them).
3. Reduce host memory pressure (4.2 GiB guest + 1.9 GiB anon on an 8 GiB machine) so runs are not 5-10x slower than
   Eglantine; the guest pool must stay >= 8 GiB or the game leaves `nnMain` immediately.

## Boot-stall investigation: the audio spin and the growth curve (2026-11-02, fifth pass)

### The audio device was spinning at ~1M iterations a second

A function-entry histogram (`TOTK_FNPROF=1`, `runtime/main.c`) showed the guest executing ~180M lifted calls per
10 s window, with the top entries being `InternalCriticalSection::Enter/Leave`, `LockMutex/UnlockMutex`, `memset` and
`SignalEvent` — the game's audio thread reappending buffers as fast as the host released them, because the silent
device released every buffer immediately.

`runtime/ov_system.c` now paces the device: `SetAudioOutBufferInfo` records each buffer's size, `AppendAudioOutBuffer`
schedules it at `bytes / 4 / 48000` seconds from the last scheduled buffer, and `GetReleasedAudioOutBuffer` returns a
buffer only when its time has come. The game's own 10 ms wait on the audio event paces the loop.

Measured effect: **1.37M guest calls per 10 s instead of ~180M** (130x fewer), and the top of the histogram becomes
`SleepThread` rather than the audio callback. The boot no longer burns a core on silent audio.

### The guest is progressing, not stuck

With the audio fix, per-frame draw counts and pass counts grow over a run:

```
frame  18: draws 3/3, passes 3
frame 178: draws 5/5, passes 4
frame 273: draws 5/5, passes 4   (6/6 seen later)
```

and the guest heap keeps growing (RssShmem 4.2 GiB early -> 5.3 GiB at frame ~45 of a later run). All draws are still
6-vertex fullscreen quads, so the growth is the game's load/boot presentation, not a scene.

### The stall correlates with host memory, not with a fixed frame

When frames stop (e.g. frame 45 of one run, 442 of another), the process keeps running with 2.5-3 cores busy
(llvmpipe ~0.8 core, guest threads ~1 core) and RSS near 6.8 GiB (5.3 GiB guest shmem + 1.4 GiB anonymous) on a
7.8 GiB host. Major faults on the process are 0 and swap-in is ~1 MiB/s, so the stop is not a fault storm; the guest
simply runs out of headroom before the load finishes.

### Measured limits

* guest pool must stay >= 8 GiB (a 6 GiB pool makes the game leave `nnMain` immediately),
* guest pages touched: 4.2 -> 5.3 GiB over a run, peak host RSS 6.85 GiB,
* llvmpipe: ~47 s CPU per 60 s wall (4 threads), guest threads ~63 s per 60 s,
* render scale has no effect on the guest's own 1920x1080 targets (the game's resolution patch is TotK-only).

## First genuine frame (2026-11-02, final state)

The native executable renders the game's **Ditto loading screen**: a purple Ditto on the dark loading background,
captured from the running `dkb` window ("DKB Recomp") on the HP ProOne. This is the first genuine game-generated
frame produced by the statically recompiled x86-64 build: no Dynarmic, no ScarletNX, no Eglantine in the path.

What it took, in order (all earlier sections have the details): full lift + compile + link; AOC and `nn::fs`; NVN2
sync procs; CMIF domains; the silent but *paced* audio device; the service set (hwopus/bsd/ssl/nifm/bcat/stpl/hid)
and Nmouse/Jcms/pad-state overrides; the Linux shader translator (`totk_xlate`, identity `ed590c1caf8ab8d0`);
per-stage NVN program binding; and the Ampere lowering that produces the loading screen's shaders.

Not yet reached: the title screen/menu and the 3D world draws (every observed draw is a 6-vertex fullscreen quad;
the loading screen itself is one of those quads with the Ditto drawn into the scene target). Continue from
`HANDOFF.md` on the stronger machine.
