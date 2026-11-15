# Nebby Switch diagnostic probe

Isolated homebrew **diagnostic**, target `nebby_switch_probe.nro`. This exercises
libnx and the real deko3d C API with original GLSL shaders and no game assets.

## Milestones and evidence

- **A:** `PROBE BOOT` proves execution reached `main` after libnx's default
  runtime/service initialization. `PROBE A_HEAP` records a real checked 4096-byte
  allocation and write. Kernel `svcGetInfo` queries report the process heap
  region address/size and total/used memory, including query result codes on
  failure. `PROBE A_READY` follows successful RomFS mounting and HID setup.
- **B:** `PROBE B_READY` follows GPU resource creation and checked shader loads.
  A 1280×720 double-buffered deko3d swapchain shows a smoothly interpolated RGB
  triangle on a dark background. The vertex shader uses `gl_VertexID`.
  `PROBE B_PRESENT` records the first and every 120th actual returned present
  call, with the acquired image slot; memory queries repeat every 120 presents.
  These are application present-call counts, not display scanout measurements
  or proof of rendered pixels. Verify the triangle visually or in a capture.
- `PROBE INPUT` records button edges. `PROBE TOUCH` records contact-count changes
  and periodic coordinates while held. Plus exits; `PROBE EXIT` records the
  final count, status, and exit reason. Debug-library validation messages use
  `PROBE DEKO`; fatal validation exits immediately after logging.

All markers go to `svcOutputDebugString`. After SD setup, they also append to
`sdmc:/switch/nebby/logs/probe.log`, flushed per line. The earliest BOOT marker
is debug-only. Missing/unwritable SD storage is reported through debug output;
it does not prevent graphics diagnostics. No console framebuffer is used.

Default execution is **3600 presents**, making emulator automation finite
(roughly sixty seconds at 60 Hz, not a wall-clock timeout). Launch arguments
`--frames N` override this; `--frames 0` runs until Plus or applet exit.
Bad arguments fail with a diagnostic. An emulator stall inside a GPU call still
requires an external harness timeout.

## Build

Requires devkitA64, libnx, debug deko3d (`libdeko3dd`), Switch tools, and `uam`.
The Makefile uses standard libnx rules and normal whitespace-free path
expectations. In this repository use a whitespace-free **symlink invocation**
so GNU make never receives the physical checkout path containing spaces:

```sh
ln -sfn "/media/granddijay/external hdd/nebby" /tmp/opencode/nebby-switch
export DEVKITPRO=/tmp/opencode/nebby-switch/build/switch/sdk/opt/devkitpro
export DEVKITA64="$DEVKITPRO/devkitA64"
export PATH="$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH"
python3 tools/switch/build_probe.py
```

Explicit `CURDIR="$PWD"` and `TOPDIR="$PWD"` preserve the logical symlink path
instead of allowing make to discover the physical pathname with spaces. The
recursive recipe explicitly sets its child `CURDIR` to the build directory. Do not
pass the physical checkout or SDK path to make. `UAM=/path/to/uam` may override
the shader compiler. The Python wrapper copies sources into ignored
`build/switch/probe/` and builds there, leaving the source directory free of
outputs. Direct Makefile builds put outputs beside the Makefile instead.
`make clean` removes only that target's outputs. The application bounds its
libnx heap to 64 MiB rather than allocating the whole application memory budget.

The first verified emulator run (600 presents, before extending the limit)
reached `A_READY`, `B_READY`, and `EXIT status=0` in Ryubing 1.3.3 with saved
OpenGL configuration. Returned present calls alone are not visual verification;
consult the captured windows and emulator logs under `build/switch/logs/`.

## References

The API workflow was checked against devkitPro's `switch-examples` example
`graphics/deko3d/deko_basic` and deko3d's `Primer.md`. Application source and
shaders are independently written; the small Makefile uses the standard libnx
recursive build conventions. No nontrivial sample source or sample shader is
copied or bundled.
